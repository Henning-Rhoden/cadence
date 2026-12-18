#include "scrobbler.hpp"

#include "logging.hpp"
#include "types.hpp"

#include <QDateTime>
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
} // namespace

Scrobbler::Scrobbler(QObject* parent) : QObject(parent) {
    QSettings s;
    enabled_ = s.value(QStringLiteral("scrobble/enabled"), false).toBool();
    loadToken();
}

void Scrobbler::loadToken() {
    auto* job = new QKeychain::ReadPasswordJob(kKeychainService, this);
    job->setAutoDelete(true);
    job->setKey(kKeychainKey);
    connect(job, &QKeychain::Job::finished, this, [this, job] {
        QSettings s;
        const QString legacy = s.value(QStringLiteral("scrobble/token")).toString();
        if (job->error() == QKeychain::NoError) {
            token_ = job->textData();
            if (token_.isEmpty() && !legacy.isEmpty()) {
                token_ = legacy;
                storeToken(token_);
            }
            if (!legacy.isEmpty())
                s.remove(QStringLiteral("scrobble/token"));
            emit settingsChanged();
            return;
        }
        if (job->error() == QKeychain::EntryNotFound) {
            if (!legacy.isEmpty()) {
                token_ = legacy;
                storeToken(token_);
                s.remove(QStringLiteral("scrobble/token"));
                emit settingsChanged();
            }
            return;
        }
        // No keychain backend (headless session, missing secret service): keep working with
        // the plain QSettings fallback instead of silently dropping the token.
        logf(LogLevel::Warning, "keychain unavailable ({}); using QSettings fallback",
             job->errorString().toStdString());
        token_ = legacy;
        emit settingsChanged();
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
    });
    job->start();
}

void Scrobbler::setEnabled(bool on) {
    if (enabled_ == on)
        return;
    enabled_ = on;
    QSettings().setValue(QStringLiteral("scrobble/enabled"), enabled_);
    emit settingsChanged();
}

void Scrobbler::setToken(const QString& token) {
    const QString clean = token.trimmed();
    if (clean == token_)
        return;
    token_ = clean;
    storeToken(token_);
    emit settingsChanged();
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

QJsonObject Scrobbler::buildPayload(const QString& type, const QString& title, const QString& artist,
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
    if (type == QLatin1String("single"))
        listen.insert(QStringLiteral("listened_at"), listenedAtSecs);

    QJsonObject body;
    body.insert(QStringLiteral("listen_type"), type);
    body.insert(QStringLiteral("payload"), QJsonArray{listen});
    return body;
}

QNetworkRequest Scrobbler::request() const {
    QNetworkRequest req(QUrl(QStringLiteral("https://api.listenbrainz.org/1/submit-listens")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setRawHeader("Authorization", "Token " + token_.toUtf8());
    req.setTransferTimeout(15000);
    return req;
}

void Scrobbler::submit(const QString& type, const QString& title, const QString& artist, const QString& album,
                       qint64 durationMs) {
    const QJsonObject body =
        buildPayload(type, title, artist, album, durationMs, QDateTime::currentSecsSinceEpoch());
    auto* reply = net_.post(request(), QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, type] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            status_ = type == QLatin1String("playing_now") ? tr("Sende gerade …") : tr("Zuletzt gescrobbelt");
        } else {
            status_ = tr("ListenBrainz: %1").arg(reply->errorString());
        }
        emit statusChanged();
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
    req.setTransferTimeout(15000);
    auto* reply = net_.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            status_ = tr("Token ungültig oder Dienst nicht erreichbar");
        } else {
            const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
            const QString user = obj.value(QStringLiteral("user_name")).toString();
            status_ = user.isEmpty() ? tr("Token gültig") : tr("Verbunden als %1").arg(user);
        }
        emit statusChanged();
    });
}

} // namespace cadence
