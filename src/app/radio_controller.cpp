#include "radio_controller.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrlQuery>
#include <QVariantMap>

namespace cadence {

RadioController::RadioController(QObject* parent) : QObject(parent) {
    loadFavorites();
}

void RadioController::setLoading(bool on) {
    if (loading_ == on)
        return;
    loading_ = on;
    emit loadingChanged();
}

void RadioController::clear() {
    if (auto* stale = reply_) {
        reply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    ++generation_;
    stations_.clear();
    error_.clear();
    setLoading(false);
    emit stationsChanged();
}

void RadioController::search(const QString& query, const QString& tag) {
    if (query.trimmed().isEmpty() && tag.trimmed().isEmpty()) {
        clear();
        return;
    }
    clear();
    setLoading(true);
    QUrl url(QStringLiteral("https://de1.api.radio-browser.info/json/stations/search"));
    QUrlQuery q;
    if (!query.trimmed().isEmpty())
        q.addQueryItem(QStringLiteral("name"), query.trimmed());
    if (!tag.trimmed().isEmpty())
        q.addQueryItem(QStringLiteral("tag"), tag.trimmed());
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("40"));
    q.addQueryItem(QStringLiteral("hidebroken"), QStringLiteral("true"));
    q.addQueryItem(QStringLiteral("order"), QStringLiteral("clickcount"));
    q.addQueryItem(QStringLiteral("reverse"), QStringLiteral("true"));
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    const quint64 gen = generation_;
    auto* requestReply = net_.get(req);
    reply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this, [this, requestReply, gen] {
        if (reply_ != requestReply)
            return; // a newer request owns the member, leave this stale reply to its aborter
        reply_ = nullptr;
        requestReply->deleteLater();
        if (gen != generation_)
            return;
        setLoading(false);
        if (requestReply->error() != QNetworkReply::NoError) {
            error_ = tr("Radio-Browser nicht erreichbar");
            emit stationsChanged();
            emit failed(error_);
            return;
        }
        const auto body = readBounded(requestReply, kMaxJsonBytes);
        if (!body) {
            error_ = tr("Antwort von Radio-Browser ist zu groß");
            emit stationsChanged();
            emit failed(error_);
            return;
        }
        const auto arr = QJsonDocument::fromJson(*body).array();
        for (const auto& value : arr) {
            const auto o = value.toObject();
            const QString stream = o.value(QStringLiteral("url_resolved")).toString();
            if (stream.isEmpty())
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("id"), o.value(QStringLiteral("stationuuid")).toString());
            m.insert(QStringLiteral("name"), o.value(QStringLiteral("name")).toString());
            m.insert(QStringLiteral("url"), stream);
            m.insert(QStringLiteral("country"), o.value(QStringLiteral("country")).toString());
            m.insert(QStringLiteral("tags"), o.value(QStringLiteral("tags")).toString());
            m.insert(QStringLiteral("favicon"), o.value(QStringLiteral("favicon")).toString());
            m.insert(QStringLiteral("bitrate"), o.value(QStringLiteral("bitrate")).toInt());
            m.insert(QStringLiteral("codec"), o.value(QStringLiteral("codec")).toString());
            stations_.append(m);
        }
        if (stations_.isEmpty())
            error_ = tr("Keine Sender gefunden");
        emit stationsChanged();
    });
}

void RadioController::loadFavorites() {
    QSettings s;
    const auto doc = QJsonDocument::fromJson(s.value(QStringLiteral("radio/favorites")).toByteArray());
    favorites_ = doc.array().toVariantList();
    emit favoritesChanged();
}

void RadioController::saveFavorites() {
    QSettings().setValue(
        QStringLiteral("radio/favorites"),
        QJsonDocument(QJsonArray::fromVariantList(favorites_)).toJson(QJsonDocument::Compact));
    emit favoritesChanged();
}

bool RadioController::isFavorite(const QVariantMap& station) const {
    const QString url = station.value(QStringLiteral("url")).toString();
    for (const auto& value : favorites_)
        if (value.toMap().value(QStringLiteral("url")).toString() == url)
            return true;
    return false;
}

void RadioController::toggleFavorite(const QVariantMap& station) {
    const QString url = station.value(QStringLiteral("url")).toString();
    if (url.isEmpty())
        return;
    for (int i = 0; i < favorites_.size(); ++i) {
        if (favorites_[i].toMap().value(QStringLiteral("url")).toString() == url) {
            favorites_.removeAt(i);
            saveFavorites();
            return;
        }
    }
    constexpr qsizetype kMaxFavorites = 200;
    if (favorites_.size() >= kMaxFavorites)
        favorites_.removeFirst();
    favorites_.append(station);
    saveFavorites();
}

} // namespace cadence
