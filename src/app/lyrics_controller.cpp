#include "lyrics_controller.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <QVariantMap>

#include <algorithm>

namespace cadence {

LyricsController::LyricsController(QObject* parent) : QObject(parent) {}

void LyricsController::setTrack(const QString& title, const QString& artist, const QString& album,
                                qint64 durationMs, const QString& path) {
    if (title == title_ && artist == artist_ && album == album_ && path == path_ && durationMs == durationMs_)
        return;
    title_ = title;
    artist_ = artist;
    album_ = album;
    durationMs_ = durationMs;
    path_ = path;
    trackTitle_ = title;
    clear();
    if (title.isEmpty() && path.isEmpty())
        return;
    loadLocal(path);
    if (hasLyrics()) {
        emit lyricsChanged();
        return;
    }
    fetchOnline();
}

void LyricsController::clear() {
    if (auto* stale = reply_) {
        reply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    ++generation_;
    lines_.clear();
    plainText_.clear();
    source_.clear();
    loading_ = false;
    emit lyricsChanged();
}

void LyricsController::loadLocal(const QString& path) {
    if (path.isEmpty())
        return;
    const QFileInfo info(path);
    const QStringList candidates = {info.dir().filePath(info.completeBaseName() + QStringLiteral(".lrc")),
                                    info.dir().filePath(info.completeBaseName() + QStringLiteral(".LRC")),
                                    info.dir().filePath(info.completeBaseName() + QStringLiteral(".txt")),
                                    info.dir().filePath(info.completeBaseName() + QStringLiteral(".TXT"))};
    for (const auto& candidate : candidates) {
        QFile f(candidate);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const auto bytes = readBounded(&f, kMaxLyricsBytes);
        if (!bytes)
            continue;
        parse(QString::fromUtf8(*bytes), true, QFileInfo(candidate).fileName());
        if (hasLyrics())
            return;
    }
}

void LyricsController::fetchOnline() {
    if (title_.isEmpty())
        return;
    loading_ = true;
    emit lyricsChanged();
    QUrl url(QStringLiteral("https://lrclib.net/api/get"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), title_);
    q.addQueryItem(QStringLiteral("artist_name"), artist_);
    if (!album_.isEmpty())
        q.addQueryItem(QStringLiteral("album_name"), album_);
    if (durationMs_ > 0)
        q.addQueryItem(QStringLiteral("duration"), QString::number(durationMs_ / 1000));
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
        if (requestReply->error() != QNetworkReply::NoError) {
            finishLoading();
            return;
        }
        const auto body = readBounded(requestReply, kMaxJsonBytes);
        if (!body) {
            finishLoading();
            return;
        }
        const auto doc = QJsonDocument::fromJson(*body);
        const auto obj = doc.object();
        const QString synced = obj.value(QStringLiteral("syncedLyrics")).toString();
        const QString plain = obj.value(QStringLiteral("plainLyrics")).toString();
        if (!synced.isEmpty())
            applyPayload(synced, QStringLiteral("LRCLIB"), true);
        else if (!plain.isEmpty())
            applyPayload(plain, QStringLiteral("LRCLIB"), false);
        finishLoading();
    });
}

void LyricsController::finishLoading() {
    loading_ = false;
    emit lyricsChanged();
}

void LyricsController::applyPayload(const QString& payload, const QString& source, bool syncedOnly) {
    parse(payload, syncedOnly, source);
}

void LyricsController::parse(const QString& payload, bool preferSynced, const QString& source) {
    lines_.clear();
    plainText_.clear();
    if (payload.trimmed().isEmpty())
        return;
    static const QRegularExpression stamp(QStringLiteral("\\[(\\d{1,2}):(\\d{2})(?:[.:](\\d{1,3}))?\\]"));
    static const QRegularExpression metaTag(
        QStringLiteral("^\\[(ar|ti|al|by|offset|length|re|ve|au|tool|id):[^\\]]*\\]$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression offsetTag(QStringLiteral("^\\[offset:([+-]?\\d+)\\]$"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression inlineStamp(QStringLiteral("<\\d{1,2}:\\d{2}(?:[.:]\\d{1,3})?>"));
    struct Line {
        qint64 timeMs;
        QString text;
    };
    std::vector<Line> parsed;
    const QStringList rows = payload.split(u'\n');
    qint64 offsetMs = 0;
    for (const auto& raw : rows) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        const auto om = offsetTag.match(line);
        if (om.hasMatch()) {
            bool ok = false;
            const qint64 v = om.captured(1).toLongLong(&ok);
            if (ok)
                offsetMs = v;
            continue;
        }
        if (metaTag.match(line).hasMatch())
            continue;
        auto it = stamp.globalMatch(line);
        QList<qint64> times;
        qsizetype last = 0;
        while (it.hasNext()) {
            const auto m = it.next();
            qint64 ms = m.captured(1).toLongLong() * 60000 + m.captured(2).toLongLong() * 1000;
            const QString frac = m.captured(3);
            if (!frac.isEmpty())
                ms += frac.toLongLong() * (frac.size() == 1 ? 100 : frac.size() == 2 ? 10 : 1);
            times << ms;
            last = m.capturedEnd();
        }
        if (times.isEmpty())
            continue;
        QString text = line.mid(last);
        text.remove(inlineStamp);
        text = text.trimmed();
        if (text.isEmpty())
            continue;
        for (const auto t : times)
            parsed.push_back({std::max<qint64>(0, t + offsetMs), text});
    }
    if (!parsed.empty() && preferSynced) {
        std::ranges::sort(parsed, [](const Line& a, const Line& b) { return a.timeMs < b.timeMs; });
        for (const auto& l : parsed) {
            QVariantMap m;
            m.insert(QStringLiteral("timeMs"), QVariant::fromValue<qint64>(l.timeMs));
            m.insert(QStringLiteral("text"), l.text);
            lines_.append(m);
        }
    }
    if (lines_.isEmpty()) {
        // Plain lyrics, or an LRC without timestamps: strip timestamps and metadata tags.
        plainText_.clear();
        for (const auto& raw : rows) {
            QString line = raw.trimmed();
            if (line.isEmpty() || metaTag.match(line).hasMatch() || offsetTag.match(line).hasMatch())
                continue;
            line.remove(stamp);
            line.remove(inlineStamp);
            if (!line.trimmed().isEmpty())
                plainText_ += line.trimmed() + u'\n';
        }
        plainText_ = plainText_.trimmed();
    }
    source_ = source;
    trackTitle_ = title_;
}

} // namespace cadence
