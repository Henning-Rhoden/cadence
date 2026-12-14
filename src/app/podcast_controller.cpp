#include "podcast_controller.hpp"

#include "types.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>
#include <QUrlQuery>
#include <QXmlStreamReader>

namespace cadence {

namespace {
QString plain(const QString& html) {
    QString out = html;
    out.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    out.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    out.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    out.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    out.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    out.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    out.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    return out.simplified();
}
} // namespace

PodcastController::PodcastController(QObject* parent) : QObject(parent) {
    loadSubscriptions();
}

void PodcastController::setLoading(bool on) {
    if (loading_ == on)
        return;
    loading_ = on;
    emit loadingChanged();
}

void PodcastController::clear() {
    if (auto* stale = searchReply_) {
        searchReply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    ++generation_;
    results_.clear();
    error_.clear();
    setLoading(false);
    emit resultsChanged();
}

void PodcastController::search(const QString& query) {
    if (query.trimmed().isEmpty())
        return;
    clear();
    setLoading(true);
    QUrl url(QStringLiteral("https://itunes.apple.com/search"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("media"), QStringLiteral("podcast"));
    q.addQueryItem(QStringLiteral("entity"), QStringLiteral("podcast"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("30"));
    q.addQueryItem(QStringLiteral("term"), query.trimmed());
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    const quint64 gen = generation_;
    auto* requestReply = net_.get(req);
    searchReply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this, [this, requestReply, gen] {
        if (searchReply_ != requestReply)
            return; // a newer request owns the member, leave this stale reply to its aborter
        searchReply_ = nullptr;
        requestReply->deleteLater();
        if (gen != generation_)
            return;
        setLoading(false);
        if (requestReply->error() != QNetworkReply::NoError) {
            error_ = tr("Podcast-Suche nicht erreichbar");
            emit resultsChanged();
            return;
        }
        const auto arr = QJsonDocument::fromJson(requestReply->readAll())
                             .object()
                             .value(QStringLiteral("results"))
                             .toArray();
        results_.clear();
        for (const auto& value : arr) {
            const auto o = value.toObject();
            const QString feed = o.value(QStringLiteral("feedUrl")).toString();
            if (feed.isEmpty())
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("id"), o.value(QStringLiteral("collectionId")).toVariant());
            m.insert(QStringLiteral("title"), o.value(QStringLiteral("collectionName")).toString());
            m.insert(QStringLiteral("author"), o.value(QStringLiteral("artistName")).toString());
            m.insert(QStringLiteral("feedUrl"), feed);
            m.insert(QStringLiteral("artwork"), o.value(QStringLiteral("artworkUrl600")).toString().isEmpty()
                                                    ? o.value(QStringLiteral("artworkUrl100")).toString()
                                                    : o.value(QStringLiteral("artworkUrl600")).toString());
            m.insert(QStringLiteral("episodeCount"), o.value(QStringLiteral("trackCount")).toInt());
            results_.append(m);
        }
        if (results_.isEmpty())
            error_ = tr("Keine Podcasts gefunden");
        emit resultsChanged();
    });
}

void PodcastController::loadSubscriptions() {
    QSettings s;
    subscriptions_ = QJsonDocument::fromJson(s.value(QStringLiteral("podcasts/subscriptions")).toByteArray())
                         .array()
                         .toVariantList();
    emit subscriptionsChanged();
}

void PodcastController::saveSubscriptions() {
    QSettings().setValue(
        QStringLiteral("podcasts/subscriptions"),
        QJsonDocument(QJsonArray::fromVariantList(subscriptions_)).toJson(QJsonDocument::Compact));
    emit subscriptionsChanged();
}

bool PodcastController::isSubscribed(const QVariantMap& podcast) const {
    const QString feed = podcast.value(QStringLiteral("feedUrl")).toString();
    for (const auto& value : subscriptions_)
        if (value.toMap().value(QStringLiteral("feedUrl")).toString() == feed)
            return true;
    return false;
}

void PodcastController::toggleSubscription(const QVariantMap& podcast) {
    const QString feed = podcast.value(QStringLiteral("feedUrl")).toString();
    if (feed.isEmpty())
        return;
    for (int i = 0; i < subscriptions_.size(); ++i) {
        if (subscriptions_[i].toMap().value(QStringLiteral("feedUrl")).toString() == feed) {
            subscriptions_.removeAt(i);
            saveSubscriptions();
            return;
        }
    }
    subscriptions_.append(podcast);
    saveSubscriptions();
}

void PodcastController::openFeed(const QVariantMap& podcast) {
    openFeedUrl(podcast.value(QStringLiteral("feedUrl")).toString(),
                podcast.value(QStringLiteral("title")).toString());
}

void PodcastController::openFeedUrl(const QString& feedUrl, const QString& title) {
    if (feedUrl.isEmpty())
        return;
    if (auto* stale = feedReply_) {
        feedReply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    setLoading(true);
    currentTitle_ = title;
    episodes_.clear();
    emit episodesChanged();
    QNetworkRequest req{QUrl(feedUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto* requestReply = net_.get(req);
    feedReply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this, [this, requestReply] {
        if (feedReply_ != requestReply)
            return; // a newer feed owns the member, leave this stale reply to its aborter
        feedReply_ = nullptr;
        requestReply->deleteLater();
        setLoading(false);
        if (requestReply->error() != QNetworkReply::NoError) {
            emit failed(tr("Podcast-Feed konnte nicht geladen werden"));
            return;
        }
        parseFeed(requestReply->readAll());
        emit episodesChanged();
    });
}

void PodcastController::parseFeed(const QByteArray& data) {
    episodes_.clear();
    QXmlStreamReader xml(data);
    QVariantMap current;
    bool inItem = false;
    QString field;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            field = xml.name().toString().toLower();
            if (field == QLatin1String("item")) {
                inItem = true;
                current.clear();
            } else if (inItem && field == QLatin1String("enclosure")) {
                const auto attrs = xml.attributes();
                current.insert(QStringLiteral("url"), attrs.value(QStringLiteral("url")).toString());
                current.insert(QStringLiteral("type"), attrs.value(QStringLiteral("type")).toString());
                current.insert(QStringLiteral("size"), attrs.value(QStringLiteral("length")).toString());
            }
        } else if (xml.isEndElement()) {
            if (xml.name().toString().toLower() == QLatin1String("item")) {
                if (!current.value(QStringLiteral("url")).toString().isEmpty())
                    episodes_.append(current);
                inItem = false;
                current.clear();
            }
            field.clear();
        } else if (xml.isCharacters() && !xml.isWhitespace() && inItem) {
            const QString text = xml.text().toString();
            if (field == QLatin1String("title"))
                current.insert(QStringLiteral("title"),
                               current.value(QStringLiteral("title")).toString() + text);
            else if (field == QLatin1String("pubdate"))
                current.insert(QStringLiteral("date"),
                               current.value(QStringLiteral("date")).toString() + text);
            else if (field == QLatin1String("duration"))
                current.insert(QStringLiteral("duration"),
                               current.value(QStringLiteral("duration")).toString() + text);
            else if (field == QLatin1String("description") || field == QLatin1String("summary"))
                current.insert(QStringLiteral("description"),
                               current.value(QStringLiteral("description")).toString() + text);
        }
    }
    for (int i = 0; i < episodes_.size(); ++i) {
        auto m = episodes_[i].toMap();
        m.insert(QStringLiteral("podcast"), currentTitle_);
        m.insert(QStringLiteral("description"), plain(m.value(QStringLiteral("description")).toString()));
        episodes_[i] = m;
    }
}

} // namespace cadence
