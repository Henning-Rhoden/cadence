#include "scrobbler.hpp"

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

namespace cadence {

Scrobbler::Scrobbler(QObject* parent) : QObject(parent) {
    QSettings s;
    enabled_ = s.value(QStringLiteral("scrobble/enabled"), false).toBool();
    token_ = s.value(QStringLiteral("scrobble/token")).toString();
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
    QSettings().setValue(QStringLiteral("scrobble/token"), token_);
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

QNetworkRequest Scrobbler::request() const {
    QNetworkRequest req(QUrl(QStringLiteral("https://api.listenbrainz.org/1/submit-listens")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setRawHeader("Authorization", "Token " + token_.toUtf8());
    return req;
}

void Scrobbler::submit(const QString& type, const QString& title, const QString& artist, const QString& album,
                       qint64) {
    QJsonObject track;
    track.insert(QStringLiteral("artist_name"), artist);
    track.insert(QStringLiteral("track_name"), title);
    if (!album.isEmpty())
        track.insert(QStringLiteral("release_name"), album);
    QJsonObject info;
    info.insert(QStringLiteral("media_player"), QStringLiteral("Cadence"));
    info.insert(QStringLiteral("submission_client"), QStringLiteral("Cadence"));
    track.insert(QStringLiteral("additional_info"), info);

    QJsonObject listen;
    listen.insert(QStringLiteral("track_metadata"), track);
    if (type == QLatin1String("single"))
        listen.insert(QStringLiteral("listened_at"), QDateTime::currentSecsSinceEpoch());

    QJsonObject body;
    body.insert(QStringLiteral("listen_type"), type);
    body.insert(QStringLiteral("payload"), QJsonArray{listen});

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
