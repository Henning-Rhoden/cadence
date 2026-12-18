#include "podcast_controller.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>
#include <QXmlStreamReader>

namespace cadence {

namespace {
/// Removes HTML tags while respecting quoted attributes, so a `>` inside an attribute value
/// (for example `<a title="a > b">`) does not cut the tag in the wrong place.
QString stripTags(const QString& html) {
    QString out;
    out.reserve(html.size());
    bool inTag = false;
    QChar quote;
    for (const QChar c : html) {
        if (!inTag) {
            if (c == u'<') {
                inTag = true;
                quote = QChar();
            } else {
                out += c;
            }
            continue;
        }
        if (!quote.isNull()) {
            if (c == quote)
                quote = QChar();
        } else if (c == u'"' || c == u'\'') {
            quote = c;
        } else if (c == u'>') {
            inTag = false;
        }
    }
    return out;
}

QString plain(const QString& html) {
    QString out = stripTags(html);
    // Numeric entities first (&#39; / &#x27;), then named ones, &amp; last so "&amp;lt;"
    // does not turn into a tag by accident.
    const QRegularExpression numeric(QStringLiteral("&#(x?[0-9A-Fa-f]+);"));
    QString decoded;
    qsizetype last = 0;
    auto it = numeric.globalMatch(out);
    while (it.hasNext()) {
        const auto match = it.next();
        decoded += out.mid(last, match.capturedStart() - last);
        const QString digits = match.captured(1);
        bool ok = false;
        const uint code = digits.startsWith(u'x', Qt::CaseInsensitive) ? digits.mid(1).toUInt(&ok, 16)
                                                                       : digits.toUInt(&ok, 10);
        if (ok && code > 0 && code <= 0x10FFFF) {
            const auto cp = static_cast<char32_t>(code);
            decoded += QString::fromUcs4(&cp, 1);
        } else {
            decoded += match.captured(0);
        }
        last = match.capturedEnd();
    }
    decoded += out.mid(last);
    out = decoded;
    out.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    out.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    out.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    out.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    out.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    out.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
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
    req.setTransferTimeout(15000);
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
        const auto body = readBounded(requestReply, kMaxJsonBytes);
        if (!body) {
            error_ = tr("Antwort der Podcast-Suche ist zu groß");
            emit resultsChanged();
            return;
        }
        const auto arr = QJsonDocument::fromJson(*body).object().value(QStringLiteral("results")).toArray();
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
    if (auto* stale = feedReply_) {
        feedReply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    if (feedUrl.isEmpty()) {
        setLoading(false);
        return;
    }
    const QUrl url(feedUrl);
    if (!url.isValid() || (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))) {
        setLoading(false);
        emit failed(tr("Ungültige Feed-Adresse"));
        return;
    }
    setLoading(true);
    currentTitle_ = title;
    episodes_.clear();
    emit episodesChanged();
    QNetworkRequest req{url};
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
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
        if (!declaredSizeWithin(requestReply, kMaxFeedBytes)) {
            emit failed(tr("Podcast-Feed ist zu groß"));
            return;
        }
        const auto body = readBounded(requestReply, kMaxFeedBytes);
        if (!body) {
            emit failed(tr("Podcast-Feed ist zu groß"));
            return;
        }
        parseFeed(*body);
        emit episodesChanged();
    });
}

void PodcastController::parseFeed(const QByteArray& data) {
    episodes_.clear();
    QXmlStreamReader xml(data);
    QVariantMap current;
    bool inItem = false;
    QString field;
    int fieldDepth = 0;
    int depth = 0;
    auto isField = [](const QString& name) {
        return name == QLatin1String("title") || name == QLatin1String("pubdate") ||
               name == QLatin1String("published") || name == QLatin1String("updated") ||
               name == QLatin1String("duration") || name == QLatin1String("description") ||
               name == QLatin1String("summary") || name == QLatin1String("content") ||
               name == QLatin1String("link");
    };
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            ++depth;
            const QString name = xml.name().toString().toLower();
            if (name == QLatin1String("item") || name == QLatin1String("entry")) {
                inItem = true;
                current.clear();
                field.clear();
                fieldDepth = 0;
                continue;
            }
            if (!inItem)
                continue;
            if (name == QLatin1String("enclosure")) {
                const auto attrs = xml.attributes();
                current.insert(QStringLiteral("url"), attrs.value(QStringLiteral("url")).toString());
                current.insert(QStringLiteral("type"), attrs.value(QStringLiteral("type")).toString());
                current.insert(QStringLiteral("size"), attrs.value(QStringLiteral("length")).toString());
                continue;
            }
            if (name == QLatin1String("link")) {
                const auto attrs = xml.attributes();
                const QString href = attrs.value(QStringLiteral("href")).toString();
                if (!href.isEmpty()) {
                    // Atom: <link rel="enclosure" href="..."/> is the audio URL; an alternate
                    // link is only a fallback when no enclosure has been seen yet.
                    const bool enclosure =
                        attrs.value(QStringLiteral("rel")).toString() == QLatin1String("enclosure");
                    if (enclosure || current.value(QStringLiteral("url")).toString().isEmpty()) {
                        current.insert(QStringLiteral("url"), href);
                        if (!attrs.value(QStringLiteral("type")).toString().isEmpty())
                            current.insert(QStringLiteral("type"),
                                           attrs.value(QStringLiteral("type")).toString());
                        if (!attrs.value(QStringLiteral("length")).toString().isEmpty())
                            current.insert(QStringLiteral("size"),
                                           attrs.value(QStringLiteral("length")).toString());
                    }
                    continue;
                }
            }
            if (field.isEmpty() && isField(name)) {
                field = name;
                fieldDepth = depth;
            }
        } else if (xml.isEndElement()) {
            const QString name = xml.name().toString().toLower();
            if (name == QLatin1String("item") || name == QLatin1String("entry")) {
                if (!current.value(QStringLiteral("url")).toString().isEmpty())
                    episodes_.append(current);
                inItem = false;
                current.clear();
                field.clear();
                fieldDepth = 0;
            } else if (!field.isEmpty() && depth == fieldDepth) {
                field.clear();
                fieldDepth = 0;
            }
            --depth;
        } else if (xml.isCharacters() && !xml.isWhitespace() && inItem && !field.isEmpty()) {
            const QString text = xml.text().toString();
            if (field == QLatin1String("title"))
                current.insert(QStringLiteral("title"),
                               current.value(QStringLiteral("title")).toString() + text);
            else if (field == QLatin1String("pubdate") || field == QLatin1String("published") ||
                     field == QLatin1String("updated"))
                current.insert(QStringLiteral("date"),
                               current.value(QStringLiteral("date")).toString() + text);
            else if (field == QLatin1String("duration"))
                current.insert(QStringLiteral("duration"),
                               current.value(QStringLiteral("duration")).toString() + text);
            else if (field == QLatin1String("description") || field == QLatin1String("summary") ||
                     field == QLatin1String("content"))
                current.insert(QStringLiteral("description"),
                               current.value(QStringLiteral("description")).toString() + text);
            else if (field == QLatin1String("link") &&
                     current.value(QStringLiteral("url")).toString().isEmpty())
                current.insert(QStringLiteral("url"), text.trimmed());
        }
    }
    for (auto& episode : episodes_) {
        auto m = episode.toMap();
        m.insert(QStringLiteral("podcast"), currentTitle_);
        m.insert(QStringLiteral("description"), plain(m.value(QStringLiteral("description")).toString()));
        episode = m;
    }
}

} // namespace cadence
