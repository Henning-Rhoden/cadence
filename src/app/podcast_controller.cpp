#include "podcast_controller.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QDateTime>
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

#include <algorithm>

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
        if (ok && code > 0 && code <= 0x10FFFF && !(code >= 0xD800 && code <= 0xDFFF)) {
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

bool isHttpUrl(const QString& value) {
    const QUrl url(value.trimmed());
    return url.isValid() && !url.host().isEmpty() &&
           (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"));
}

/// Parses "HH:MM:SS", "MM:SS" or plain seconds (RSS feeds use all three) into milliseconds.
qint64 parseDurationMs(const QString& text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return 0;
    const auto parts = trimmed.split(u':');
    if (parts.size() == 1) {
        bool ok = false;
        const double seconds = trimmed.toDouble(&ok);
        return ok && seconds >= 0.0 ? qRound64(seconds * 1000.0) : 0;
    }
    if (parts.size() > 3)
        return 0;
    qint64 total = 0;
    for (const auto& part : parts) {
        bool ok = false;
        const qint64 value = part.trimmed().toLongLong(&ok);
        if (!ok || value < 0)
            return 0;
        total = total * 60 + value;
    }
    return total * 1000;
}
} // namespace

PodcastController::PodcastController(QObject* parent) : QObject(parent) {
    loadSubscriptions();
    loadProgress();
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
            const QString feed = o.value(QStringLiteral("feedUrl")).toString().trimmed();
            if (!isHttpUrl(feed))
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
    const QVariantList stored =
        QJsonDocument::fromJson(s.value(QStringLiteral("podcasts/subscriptions")).toByteArray())
            .array()
            .toVariantList();
    subscriptions_.clear();
    for (const auto& value : stored) {
        const QVariantMap podcast = value.toMap();
        if (!isHttpUrl(podcast.value(QStringLiteral("feedUrl")).toString()))
            continue;
        subscriptions_.append(podcast);
    }
    if (subscriptions_.size() != stored.size())
        saveSubscriptions();
    else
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
    const QString feed = podcast.value(QStringLiteral("feedUrl")).toString().trimmed();
    if (!isHttpUrl(feed))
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
    const QUrl url(feedUrl.trimmed());
    if (!isHttpUrl(feedUrl)) {
        setLoading(false);
        error_ = tr("Ungültige Feed-Adresse");
        emit resultsChanged();
        emit failed(error_);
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
            error_ = tr("Podcast-Feed konnte nicht geladen werden");
            emit resultsChanged();
            emit failed(error_);
            return;
        }
        if (!declaredSizeWithin(requestReply, kMaxFeedBytes)) {
            error_ = tr("Podcast-Feed ist zu groß");
            emit resultsChanged();
            emit failed(error_);
            return;
        }
        const auto body = readBounded(requestReply, kMaxFeedBytes);
        if (!body) {
            error_ = tr("Podcast-Feed ist zu groß");
            emit resultsChanged();
            emit failed(error_);
            return;
        }
        parseFeed(*body); // emits episodesChanged() itself
    });
}

void PodcastController::loadProgress() {
    progress_.clear();
    QSettings s;
    const auto obj =
        QJsonDocument::fromJson(s.value(QStringLiteral("podcasts/progress")).toByteArray()).object();
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (it.key().isEmpty())
            continue;
        const auto o = it.value().toObject();
        Progress p;
        p.positionMs =
            std::max<qint64>(0, static_cast<qint64>(o.value(QStringLiteral("positionMs")).toDouble()));
        p.durationMs =
            std::max<qint64>(0, static_cast<qint64>(o.value(QStringLiteral("durationMs")).toDouble()));
        p.done = o.value(QStringLiteral("done")).toBool();
        p.updatedAtMs = static_cast<qint64>(o.value(QStringLiteral("updatedAtMs")).toDouble());
        progress_.insert(it.key(), p);
    }
}

void PodcastController::saveProgress() const {
    QJsonObject obj;
    for (auto it = progress_.cbegin(); it != progress_.cend(); ++it) {
        QJsonObject o;
        o.insert(QStringLiteral("positionMs"), static_cast<double>(it.value().positionMs));
        o.insert(QStringLiteral("durationMs"), static_cast<double>(it.value().durationMs));
        o.insert(QStringLiteral("done"), it.value().done);
        o.insert(QStringLiteral("updatedAtMs"), static_cast<double>(it.value().updatedAtMs));
        obj.insert(it.key(), o);
    }
    QSettings().setValue(QStringLiteral("podcasts/progress"),
                         QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void PodcastController::pruneProgress() {
    constexpr qsizetype kMaxEntries = 500;
    if (progress_.size() <= kMaxEntries)
        return;
    QStringList keys = progress_.keys();
    std::sort(keys.begin(), keys.end(), [this](const QString& a, const QString& b) {
        return progress_.value(a).updatedAtMs < progress_.value(b).updatedAtMs;
    });
    for (qsizetype i = 0; i < keys.size() - kMaxEntries; ++i)
        progress_.remove(keys.at(i));
}

qint64 PodcastController::resumePositionFor(const QString& url) const {
    const auto it = progress_.constFind(url);
    if (it == progress_.constEnd() || it->done || it->positionMs <= 0)
        return 0;
    if (it->durationMs > 0 && it->positionMs >= it->durationMs - 5000)
        return 0; // practically finished: restart from the top
    return it->positionMs;
}

bool PodcastController::isEpisodeDone(const QString& url) const {
    const auto it = progress_.constFind(url);
    return it != progress_.constEnd() && it->done;
}

void PodcastController::updateEpisodeInList(const QString& url) {
    bool touched = false;
    for (auto& value : episodes_) {
        auto m = value.toMap();
        if (m.value(QStringLiteral("url")).toString() != url)
            continue;
        const auto it = progress_.constFind(url);
        const bool done = it != progress_.constEnd() && it->done;
        const qint64 pos = it != progress_.constEnd() ? it->positionMs : 0;
        const qint64 dur = it != progress_.constEnd() && it->durationMs > 0
                               ? it->durationMs
                               : m.value(QStringLiteral("durationMs")).toLongLong();
        m.insert(QStringLiteral("done"), done);
        m.insert(QStringLiteral("progressMs"), pos);
        m.insert(QStringLiteral("progressFraction"),
                 !done && dur > 0 && pos > 0
                     ? std::min(1.0, static_cast<double>(pos) / static_cast<double>(dur))
                     : 0.0);
        value = m;
        touched = true;
    }
    if (touched)
        emit episodesChanged();
}

void PodcastController::enrichEpisodes() {
    for (auto& value : episodes_) {
        auto m = value.toMap();
        if (m.value(QStringLiteral("durationMs")).toLongLong() <= 0)
            m.insert(QStringLiteral("durationMs"),
                     parseDurationMs(m.value(QStringLiteral("duration")).toString()));
        const QString url = m.value(QStringLiteral("url")).toString();
        const auto it = progress_.constFind(url);
        const bool done = it != progress_.constEnd() && it->done;
        const qint64 pos = it != progress_.constEnd() ? it->positionMs : 0;
        const qint64 dur = it != progress_.constEnd() && it->durationMs > 0
                               ? it->durationMs
                               : m.value(QStringLiteral("durationMs")).toLongLong();
        m.insert(QStringLiteral("done"), done);
        m.insert(QStringLiteral("progressMs"), pos);
        m.insert(QStringLiteral("progressFraction"),
                 !done && dur > 0 && pos > 0
                     ? std::min(1.0, static_cast<double>(pos) / static_cast<double>(dur))
                     : 0.0);
        value = m;
    }
}

void PodcastController::recordProgress(const QString& url, qint64 positionMs, qint64 durationMs) {
    if (url.isEmpty() || !(url.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                           url.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)))
        return;
    positionMs = std::max<qint64>(0, positionMs);
    durationMs = std::max<qint64>(0, durationMs);
    auto& p = progress_[url];
    bool changed = false;
    if (durationMs > 0 && p.durationMs != durationMs) {
        // Keep a known, longer duration when a stream reports 0 or a rounded value first.
        if (p.durationMs <= 0 || qAbs(p.durationMs - durationMs) > 1000) {
            p.durationMs = durationMs;
            changed = true;
        }
    }
    const qint64 effectiveDuration = durationMs > 0 ? durationMs : p.durationMs;
    const bool done = effectiveDuration > 0 && positionMs >= effectiveDuration * 95 / 100;
    if (done) {
        if (!p.done) {
            p.done = true;
            changed = true;
        }
        if (p.positionMs != 0) {
            p.positionMs = 0;
            changed = true;
        }
    } else {
        if (p.done) {
            p.done = false;
            changed = true;
        }
        if (p.positionMs != positionMs && (p.positionMs == 0 || qAbs(p.positionMs - positionMs) >= 1000)) {
            p.positionMs = positionMs;
            changed = true;
        }
    }
    if (!changed)
        return;
    p.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    pruneProgress();
    saveProgress();
    updateEpisodeInList(url);
}

void PodcastController::setEpisodeDone(const QString& url, bool done) {
    if (url.isEmpty())
        return;
    bool known = progress_.contains(url);
    if (!known) {
        for (const auto& episode : episodes_) {
            if (episode.toMap().value(QStringLiteral("url")).toString() == url) {
                known = true;
                break;
            }
        }
    }
    if (!known)
        return;
    auto& p = progress_[url];
    p.done = done;
    if (done)
        p.positionMs = 0;
    p.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    pruneProgress();
    saveProgress();
    updateEpisodeInList(url);
}

void PodcastController::clearEpisodeProgress(const QString& url) {
    if (url.isEmpty() || progress_.remove(url) == 0)
        return;
    saveProgress();
    updateEpisodeInList(url);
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
                const QString url = attrs.value(QStringLiteral("url")).toString().trimmed();
                // Never hand a file:// or other local URL from an untrusted feed to the player.
                if (isHttpUrl(url)) {
                    current.insert(QStringLiteral("url"), url);
                    current.insert(QStringLiteral("type"), attrs.value(QStringLiteral("type")).toString());
                    current.insert(QStringLiteral("size"), attrs.value(QStringLiteral("length")).toString());
                }
                continue;
            }
            if (name == QLatin1String("link")) {
                const auto attrs = xml.attributes();
                const QString href = attrs.value(QStringLiteral("href")).toString().trimmed();
                if (!href.isEmpty()) {
                    // Atom: <link rel="enclosure" href="..."/> is the audio URL; an alternate
                    // link is only a fallback when no enclosure has been seen yet.
                    const bool enclosure =
                        attrs.value(QStringLiteral("rel")).toString() == QLatin1String("enclosure");
                    if (isHttpUrl(href) &&
                        (enclosure || current.value(QStringLiteral("url")).toString().isEmpty())) {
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
                if (isHttpUrl(current.value(QStringLiteral("url")).toString()))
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
                     current.value(QStringLiteral("url")).toString().isEmpty()) {
                const QString link = text.trimmed();
                if (isHttpUrl(link))
                    current.insert(QStringLiteral("url"), link);
            }
        }
    }
    for (auto& episode : episodes_) {
        auto m = episode.toMap();
        m.insert(QStringLiteral("podcast"), currentTitle_);
        m.insert(QStringLiteral("description"), plain(m.value(QStringLiteral("description")).toString()));
        episode = m;
    }
    enrichEpisodes();
    emit episodesChanged();
}

} // namespace cadence
