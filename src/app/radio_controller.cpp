#include "radio_controller.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrlQuery>
#include <QVariantMap>

namespace cadence {

namespace {

struct CountryAlias {
    const char* name;
    const char* code;
};

// Radio-Browser expects English country names or ISO country codes. German input is mapped
// to the code so "Deutschland", "Österreich" or "Türkei" work without an extra list download.
constexpr CountryAlias kCountryAliases[] = {
    {"deutschland", "DE"},
    {"germany", "DE"},
    {"österreich", "AT"},
    {"oesterreich", "AT"},
    {"austria", "AT"},
    {"schweiz", "CH"},
    {"switzerland", "CH"},
    {"frankreich", "FR"},
    {"france", "FR"},
    {"italien", "IT"},
    {"italy", "IT"},
    {"spanien", "ES"},
    {"spain", "ES"},
    {"portugal", "PT"},
    {"niederlande", "NL"},
    {"netherlands", "NL"},
    {"belgien", "BE"},
    {"belgium", "BE"},
    {"luxemburg", "LU"},
    {"luxembourg", "LU"},
    {"dänemark", "DK"},
    {"daenemark", "DK"},
    {"denmark", "DK"},
    {"schweden", "SE"},
    {"sweden", "SE"},
    {"norwegen", "NO"},
    {"norway", "NO"},
    {"finnland", "FI"},
    {"finland", "FI"},
    {"island", "IS"},
    {"iceland", "IS"},
    {"irland", "IE"},
    {"ireland", "IE"},
    {"großbritannien", "GB"},
    {"grossbritannien", "GB"},
    {"england", "GB"},
    {"vereinigtes königreich", "GB"},
    {"united kingdom", "GB"},
    {"uk", "GB"},
    {"polen", "PL"},
    {"poland", "PL"},
    {"tschechien", "CZ"},
    {"czechia", "CZ"},
    {"czech republic", "CZ"},
    {"slowakei", "SK"},
    {"slovakia", "SK"},
    {"slowenien", "SI"},
    {"slovenia", "SI"},
    {"kroatien", "HR"},
    {"croatia", "HR"},
    {"ungarn", "HU"},
    {"hungary", "HU"},
    {"rumänien", "RO"},
    {"rumanien", "RO"},
    {"romania", "RO"},
    {"griechenland", "GR"},
    {"greece", "GR"},
    {"türkei", "TR"},
    {"tuerkei", "TR"},
    {"turkey", "TR"},
    {"usa", "US"},
};

QString countryCodeFor(const QString& country) {
    const QString trimmed = country.trimmed();
    if (trimmed.size() == 2) {
        bool ok = false;
        for (const QChar ch : trimmed) {
            if (!ch.isLetter()) {
                ok = false;
                break;
            }
            ok = true;
        }
        if (ok) {
            static const QStringList kKnownCodes{"AD", "AE", "AR", "AT", "AU", "BE", "BG", "BR", "CA", "CH",
                                                 "CL", "CN", "CO", "CZ", "DE", "DK", "EE", "ES", "FI", "FR",
                                                 "GB", "GR", "HR", "HU", "IE", "IL", "IN", "IS", "IT", "JP",
                                                 "KR", "LT", "LU", "LV", "MX", "NL", "NO", "NZ", "PL", "PT",
                                                 "RO", "RS", "RU", "SE", "SI", "SK", "TR", "UA", "US", "ZA"};
            const QString upper = trimmed.toUpper();
            if (kKnownCodes.contains(upper))
                return upper;
        }
    }
    const QString folded = trimmed.toLower();
    for (const auto& alias : kCountryAliases)
        if (folded == QString::fromUtf8(alias.name))
            return QString::fromLatin1(alias.code);
    return {};
}

bool isHttpStream(const QString& stream) {
    const QUrl url(stream);
    return url.isValid() && !url.host().isEmpty() &&
           (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"));
}

} // namespace

RadioController::RadioController(QObject* parent) : QObject(parent) {
    loadFavorites();
}

QStringList RadioController::searchHosts() {
    return {QStringLiteral("all.api.radio-browser.info"), QStringLiteral("de1.api.radio-browser.info"),
            QStringLiteral("de2.api.radio-browser.info")};
}

QUrl RadioController::buildSearchUrl(const QString& host, const QString& query, const QString& tag,
                                     const QString& country) {
    QUrl url(QStringLiteral("https://%1/json/stations/search").arg(host));
    QUrlQuery q;
    const QString name = query.trimmed();
    if (!name.isEmpty())
        q.addQueryItem(QStringLiteral("name"), name);
    // Radio-Browser tags are stored in lower case and its tag filter is case-sensitive.
    const QString genre = tag.trimmed().toLower();
    if (!genre.isEmpty())
        q.addQueryItem(QStringLiteral("tag"), genre);
    const QString land = country.trimmed();
    if (!land.isEmpty()) {
        const QString code = countryCodeFor(land);
        if (!code.isEmpty())
            q.addQueryItem(QStringLiteral("countrycode"), code);
        else
            q.addQueryItem(QStringLiteral("country"), land);
    }
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("40"));
    q.addQueryItem(QStringLiteral("hidebroken"), QStringLiteral("true"));
    q.addQueryItem(QStringLiteral("order"), QStringLiteral("clickcount"));
    q.addQueryItem(QStringLiteral("reverse"), QStringLiteral("true"));
    url.setQuery(q);
    return url;
}

void RadioController::setLoading(bool on) {
    if (loading_ == on)
        return;
    loading_ = on;
    emit loadingChanged();
}

void RadioController::setError(const QString& message) {
    if (error_ == message)
        return;
    error_ = message;
    emit errorChanged();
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
    setError({});
    setLoading(false);
    emit stationsChanged();
}

void RadioController::search(const QString& query, const QString& tag, const QString& country) {
    const QString name = query.trimmed();
    const QString genre = tag.trimmed();
    const QString land = country.trimmed();
    if (name.isEmpty() && genre.isEmpty() && land.isEmpty()) {
        clear();
        return;
    }
    clear();
    setLoading(true);
    startRequest(generation_, name, genre, land, 0);
}

void RadioController::startRequest(quint64 generation, const QString& query, const QString& tag,
                                   const QString& country, int hostIndex) {
    const QStringList hosts = searchHosts();
    if (hostIndex >= hosts.size()) {
        setLoading(false);
        setError(tr("Radio-Browser nicht erreichbar"));
        emit stationsChanged();
        emit failed(error_);
        return;
    }
    QNetworkRequest req(buildSearchUrl(hosts.at(hostIndex), query, tag, country));
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    auto* requestReply = net_.get(req);
    reply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this,
            [this, requestReply, generation, query, tag, country, hostIndex] {
                if (reply_ != requestReply)
                    return; // a newer request owns the member, leave this stale reply to its aborter
                reply_ = nullptr;
                requestReply->deleteLater();
                if (generation != generation_)
                    return;
                if (requestReply->error() != QNetworkReply::NoError) {
                    if (hostIndex + 1 < searchHosts().size()) {
                        startRequest(generation, query, tag, country, hostIndex + 1);
                        return;
                    }
                    setLoading(false);
                    setError(tr("Radio-Browser nicht erreichbar"));
                    emit stationsChanged();
                    emit failed(error_);
                    return;
                }
                const auto body = readBounded(requestReply, kMaxJsonBytes);
                if (!body) {
                    setLoading(false);
                    setError(tr("Antwort von Radio-Browser ist zu groß"));
                    emit stationsChanged();
                    emit failed(error_);
                    return;
                }
                QJsonParseError parseError{};
                const QJsonDocument doc = QJsonDocument::fromJson(*body, &parseError);
                if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
                    if (hostIndex + 1 < searchHosts().size()) {
                        startRequest(generation, query, tag, country, hostIndex + 1);
                        return;
                    }
                    setLoading(false);
                    setError(tr("Ungültige Antwort von Radio-Browser"));
                    emit stationsChanged();
                    emit failed(error_);
                    return;
                }
                for (const auto& value : doc.array()) {
                    const auto o = value.toObject();
                    QString stream = o.value(QStringLiteral("url_resolved")).toString().trimmed();
                    if (stream.isEmpty())
                        stream = o.value(QStringLiteral("url")).toString().trimmed();
                    if (!isHttpStream(stream))
                        continue;
                    QVariantMap m;
                    m.insert(QStringLiteral("id"), o.value(QStringLiteral("stationuuid")).toString());
                    m.insert(QStringLiteral("name"), o.value(QStringLiteral("name")).toString().trimmed());
                    m.insert(QStringLiteral("url"), stream);
                    m.insert(QStringLiteral("country"), o.value(QStringLiteral("country")).toString());
                    m.insert(QStringLiteral("tags"), o.value(QStringLiteral("tags")).toString());
                    m.insert(QStringLiteral("favicon"), o.value(QStringLiteral("favicon")).toString());
                    m.insert(QStringLiteral("bitrate"), o.value(QStringLiteral("bitrate")).toInt());
                    m.insert(QStringLiteral("codec"), o.value(QStringLiteral("codec")).toString());
                    stations_.append(m);
                }
                setLoading(false);
                if (stations_.isEmpty())
                    setError(tr("Keine Sender gefunden"));
                emit stationsChanged();
            });
}

void RadioController::loadFavorites() {
    QSettings s;
    const auto doc = QJsonDocument::fromJson(s.value(QStringLiteral("radio/favorites")).toByteArray());
    const QVariantList stored = doc.array().toVariantList();
    favorites_.clear();
    for (const auto& value : stored) {
        QVariantMap station = value.toMap();
        const QString url = station.value(QStringLiteral("url")).toString().trimmed();
        if (!isHttpStream(url))
            continue;
        station.insert(QStringLiteral("url"), url);
        favorites_.append(station);
    }
    constexpr qsizetype kMaxFavorites = 200;
    while (favorites_.size() > kMaxFavorites)
        favorites_.removeFirst();
    if (favorites_.size() != stored.size())
        saveFavorites();
    else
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
    const QString url = station.value(QStringLiteral("url")).toString().trimmed();
    if (!isHttpStream(url))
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
    QVariantMap favourite = station;
    favourite.insert(QStringLiteral("url"), url);
    favorites_.append(favourite);
    saveFavorites();
}

} // namespace cadence
