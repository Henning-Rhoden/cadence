#include "scrobbler.hpp"

#include "logging.hpp"
#include "net_util.hpp"
#include "types.hpp"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <QVariantMap>

#include <qtkeychain/keychain.h>

namespace cadence {

namespace {
const QString kKeychainService = QStringLiteral("Cadence");
const QString kKeychainKey = QStringLiteral("listenbrainz-token");
const QString kPendingKey = QStringLiteral("scrobble/pending");
constexpr int kRetryIntervalMs = 10 * 60 * 1000;

/// The fallback token sits in plain text in the QSettings file; keep that file readable only
/// by its owner. QSettings may recreate the file on later writes, so this is called again
/// whenever the fallback is written.
void restrictSettingsFile(QSettings& settings) {
    const QString path = settings.fileName();
    if (path.isEmpty() || !QFile::exists(path))
        return;
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}
} // namespace

Scrobbler::Scrobbler(QObject* parent) : QObject(parent), retryTimer_(this) {
    QSettings s;
    enabled_ = s.value(QStringLiteral("scrobble/enabled"), false).toBool();
    loadPending();
    retryTimer_.setSingleShot(true);
    retryTimer_.setInterval(kRetryIntervalMs);
    connect(&retryTimer_, &QTimer::timeout, this, &Scrobbler::flushPending);
    loadToken();
}

void Scrobbler::loadPending() {
    const auto doc = QJsonDocument::fromJson(QSettings().value(kPendingKey).toByteArray());
    const QJsonArray stored = doc.array();
    pending_ = QJsonArray();
    const qsizetype start = stored.size() > kMaxPending ? stored.size() - kMaxPending : 0;
    for (qsizetype i = start; i < stored.size(); ++i)
        pending_.append(stored.at(i));
}

void Scrobbler::savePending() const {
    QSettings s;
    if (pending_.isEmpty())
        s.remove(kPendingKey);
    else
        s.setValue(kPendingKey, QJsonDocument(pending_).toJson(QJsonDocument::Compact));
}

void Scrobbler::loadToken() {
    auto* job = new QKeychain::ReadPasswordJob(kKeychainService, this);
    job->setAutoDelete(true);
    job->setKey(kKeychainKey);
    connect(job, &QKeychain::Job::finished, this, [this, job] {
        QSettings s;
        const QString legacy = s.value(QStringLiteral("scrobble/token")).toString();
        if (job->error() == QKeychain::NoError) {
            secureStorage_ = true;
            token_ = job->textData();
            if (token_.isEmpty() && !legacy.isEmpty()) {
                token_ = legacy;
                storeToken(token_);
            }
            if (!legacy.isEmpty())
                s.remove(QStringLiteral("scrobble/token"));
            emit settingsChanged();
            scheduleFlush();
            return;
        }
        if (job->error() == QKeychain::EntryNotFound) {
            secureStorage_ = true;
            if (!legacy.isEmpty()) {
                token_ = legacy;
                storeToken(token_);
                s.remove(QStringLiteral("scrobble/token"));
                emit settingsChanged();
                scheduleFlush();
            }
            return;
        }
        // No keychain backend (headless session, missing secret service): keep working with
        // the plain QSettings fallback instead of silently dropping the token.
        logf(LogLevel::Warning, "keychain unavailable ({}); using QSettings fallback",
             job->errorString().toStdString());
        secureStorage_ = false;
        token_ = legacy;
        s.sync();
        restrictSettingsFile(s);
        emit settingsChanged();
        scheduleFlush();
    });
    job->start();
}

void Scrobbler::storeToken(const QString& token) {
    if (token.isEmpty()) {
        QSettings().remove(QStringLiteral("scrobble/token"));
        auto* job = new QKeychain::DeletePasswordJob(kKeychainService, this);
        job->setAutoDelete(true);
        job->setKey(kKeychainKey);
        connect(job, &QKeychain::Job::finished, this, [](QKeychain::Job* j) {
            if (j->error() != QKeychain::NoError && j->error() != QKeychain::EntryNotFound)
                logf(LogLevel::Warning, "keychain delete failed: {}", j->errorString().toStdString());
        });
        job->start();
        return;
    }
    auto* job = new QKeychain::WritePasswordJob(kKeychainService, this);
    job->setAutoDelete(true);
    job->setKey(kKeychainKey);
    job->setTextData(token);
    connect(job, &QKeychain::Job::finished, this, [token](QKeychain::Job* j) {
        QSettings s;
        if (j->error() == QKeychain::NoError) {
            s.remove(QStringLiteral("scrobble/token"));
            return;
        }
        logf(LogLevel::Warning, "keychain write failed ({}); using QSettings fallback",
             j->errorString().toStdString());
        s.setValue(QStringLiteral("scrobble/token"), token);
        s.sync();
        restrictSettingsFile(s);
    });
    job->start();
}

void Scrobbler::setEnabled(bool on) {
    if (enabled_ == on)
        return;
    enabled_ = on;
    QSettings().setValue(QStringLiteral("scrobble/enabled"), enabled_);
    emit settingsChanged();
    scheduleFlush();
}

void Scrobbler::setToken(const QString& token) {
    const QString clean = token.trimmed();
    if (clean == token_)
        return;
    token_ = clean;
    storeToken(token_);
    emit settingsChanged();
    scheduleFlush();
}

void Scrobbler::setTrack(const QString& title, const QString& artist, const QString& album) {
    title_ = title;
    artist_ = artist;
    album_ = album;
    if (!configured() || title.isEmpty())
        return;
    submit(QStringLiteral("playing_now"), title, artist, album, 0);
}

void Scrobbler::submitListen(const QString& title, const QString& artist, const QString& album,
                             qint64 durationMs) {
    if (!configured() || title.isEmpty())
        return;
    submit(QStringLiteral("single"), title, artist, album, durationMs);
}

QJsonObject Scrobbler::buildListen(const QString& type, const QString& title, const QString& artist,
                                   const QString& album, qint64 durationMs, qint64 listenedAtSecs) {
    QJsonObject track;
    track.insert(QStringLiteral("artist_name"), artist);
    track.insert(QStringLiteral("track_name"), title);
    if (!album.isEmpty())
        track.insert(QStringLiteral("release_name"), album);
    QJsonObject info;
    info.insert(QStringLiteral("media_player"), QStringLiteral("Cadence"));
    info.insert(QStringLiteral("submission_client"), QStringLiteral("Cadence"));
    if (durationMs > 0)
        info.insert(QStringLiteral("duration_ms"), durationMs);
    track.insert(QStringLiteral("additional_info"), info);

    QJsonObject listen;
    listen.insert(QStringLiteral("track_metadata"), track);
    if (type != QLatin1String("playing_now") && listenedAtSecs > 0)
        listen.insert(QStringLiteral("listened_at"), listenedAtSecs);
    return listen;
}

QJsonObject Scrobbler::buildPayload(const QString& type, const QString& title, const QString& artist,
                                    const QString& album, qint64 durationMs, qint64 listenedAtSecs) {
    QJsonObject body;
    body.insert(QStringLiteral("listen_type"), type);
    body.insert(QStringLiteral("payload"),
                QJsonArray{buildListen(type, title, artist, album, durationMs, listenedAtSecs)});
    return body;
}

QJsonArray Scrobbler::appendPending(const QJsonArray& pending, const QJsonObject& listen, int maxItems) {
    QJsonArray out = pending;
    out.append(listen);
    if (maxItems < 1)
        return {};
    while (out.size() > maxItems)
        out.removeFirst();
    return out;
}

QJsonArray Scrobbler::removeSentBatch(const QJsonArray& pending, const QJsonArray& sent) {
    // While a flush is in flight the queue can only append and drop from the front. The part
    // of the acknowledged batch that is still queued is therefore a prefix of `pending` and a
    // suffix of `sent`; find the longest such overlap and keep everything after it.
    qsizetype acknowledged = 0;
    for (qsizetype keep = std::min(pending.size(), sent.size()); keep > 0; --keep) {
        bool matches = true;
        const qsizetype sentStart = sent.size() - keep;
        for (qsizetype i = 0; i < keep; ++i) {
            if (pending.at(i) != sent.at(sentStart + i)) {
                matches = false;
                break;
            }
        }
        if (matches) {
            acknowledged = keep;
            break;
        }
    }
    QJsonArray remaining;
    for (qsizetype i = acknowledged; i < pending.size(); ++i)
        remaining.append(pending.at(i));
    return remaining;
}

QJsonObject Scrobbler::buildPendingPayload(const QJsonArray& pending) {
    QJsonObject body;
    body.insert(QStringLiteral("listen_type"), QStringLiteral("imported"));
    body.insert(QStringLiteral("payload"), pending);
    return body;
}

QNetworkRequest Scrobbler::request() const {
    QNetworkRequest req(QUrl(QStringLiteral("https://api.listenbrainz.org/1/submit-listens")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setRawHeader("Authorization", "Token " + token_.toUtf8());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    return req;
}

void Scrobbler::submit(const QString& type, const QString& title, const QString& artist, const QString& album,
                       qint64 durationMs) {
    const qint64 listenedAt = QDateTime::currentSecsSinceEpoch();
    postListen(type, buildListen(type, title, artist, album, durationMs, listenedAt));
}

void Scrobbler::postListen(const QString& type, const QJsonObject& listen) {
    QJsonObject body;
    body.insert(QStringLiteral("listen_type"), type);
    body.insert(QStringLiteral("payload"), QJsonArray{listen});
    auto* reply = net_.post(request(), QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, type, listen] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            status_ = type == QLatin1String("playing_now") ? tr("Sende gerade …") : tr("Zuletzt gescrobbelt");
            emit statusChanged();
            if (type != QLatin1String("playing_now") && !pending_.isEmpty())
                flushPending();
            return;
        }
        if (type == QLatin1String("single")) {
            // Keep the listen (including its original timestamp) and retry later.
            enqueuePending(listen);
            status_ = tr("Scrobble gespeichert – wird später gesendet (%1)").arg(pending_.size());
            emit statusChanged();
            if (!retryTimer_.isActive())
                retryTimer_.start();
            return;
        }
        status_ = tr("ListenBrainz: %1").arg(reply->errorString());
        emit statusChanged();
    });
}

void Scrobbler::enqueuePending(const QJsonObject& listen) {
    pending_ = appendPending(pending_, listen, kMaxPending);
    savePending();
}

void Scrobbler::scheduleFlush() {
    if (!configured() || pending_.isEmpty())
        return;
    flushPending();
    if (!pending_.isEmpty() && !retryTimer_.isActive())
        retryTimer_.start();
}

void Scrobbler::flushPending() {
    if (flushing_ || pending_.isEmpty() || !configured())
        return;
    flushing_ = true;
    const QJsonArray sent = pending_;
    auto* reply =
        net_.post(request(), QJsonDocument(buildPendingPayload(sent)).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, sent] {
        reply->deleteLater();
        flushing_ = false;
        if (reply->error() == QNetworkReply::NoError) {
            // Keep listens that were queued while this request was in flight; the cap may
            // already have evicted some of the acknowledged batch from the front.
            const qsizetype before = pending_.size();
            pending_ = removeSentBatch(pending_, sent);
            savePending();
            const int removed = static_cast<int>(before - pending_.size());
            status_ = tr("%1 gescrobbelte Titel nachgesendet").arg(removed);
            emit statusChanged();
            return;
        }
        status_ = tr("ListenBrainz: %1 (%2 gespeichert)").arg(reply->errorString()).arg(pending_.size());
        emit statusChanged();
        if (!pending_.isEmpty() && configured() && !retryTimer_.isActive())
            retryTimer_.start();
    });
}

void Scrobbler::validateToken() {
    if (token_.isEmpty()) {
        status_ = tr("Kein Token gesetzt");
        emit statusChanged();
        return;
    }
    QNetworkRequest req(QUrl(QStringLiteral("https://api.listenbrainz.org/1/validate-token")));
    req.setRawHeader("Authorization", "Token " + token_.toUtf8());
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    const QString requestedToken = token_;
    auto* reply = net_.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, requestedToken] {
        reply->deleteLater();
        if (token_ != requestedToken)
            return; // stale validation result after the token changed
        if (reply->error() != QNetworkReply::NoError) {
            status_ = tr("Token ungültig oder Dienst nicht erreichbar");
        } else if (const auto body = readBounded(reply, kMaxJsonBytes)) {
            const auto validation = parseTokenValidation(*body);
            if (!validation.valid)
                status_ = tr("Token ungültig");
            else
                status_ = validation.userName.isEmpty() ? tr("Token gültig")
                                                        : tr("Verbunden als %1").arg(validation.userName);
        } else {
            status_ = tr("Token ungültig oder Dienst nicht erreichbar");
        }
        emit statusChanged();
    });
}

Scrobbler::TokenValidation Scrobbler::parseTokenValidation(const QByteArray& body) {
    const auto obj = QJsonDocument::fromJson(body).object();
    TokenValidation result;
    result.valid = obj.value(QStringLiteral("valid")).toBool(false);
    if (result.valid)
        result.userName = obj.value(QStringLiteral("user_name")).toString();
    return result;
}

} // namespace cadence
