#include "session_state.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace cadence::session {

namespace {
constexpr auto kItems = "queue/items";
constexpr auto kCurrentRow = "queue/currentRow";
constexpr auto kPosition = "queue/positionMs";
} // namespace

void clearQueue(QSettings& settings) {
    settings.remove(QString::fromLatin1(kItems));
    settings.remove(QString::fromLatin1(kCurrentRow));
    settings.remove(QString::fromLatin1(kPosition));
}

void saveQueue(QSettings& settings, const std::vector<TrackRecord>& tracks, int currentRow,
               qint64 positionMs) {
    // Live radio streams are not restored: they are not resumeable and would connect to the
    // network as soon as the app starts. Podcast episodes (liveStream == false) stay saved.
    std::vector<TrackRecord> kept;
    kept.reserve(tracks.size());
    int keptRow = -1;
    for (int i = 0; i < static_cast<int>(tracks.size()); ++i) {
        if (tracks[static_cast<std::size_t>(i)].liveStream)
            continue;
        if (i == currentRow)
            keptRow = static_cast<int>(kept.size());
        kept.push_back(tracks[static_cast<std::size_t>(i)]);
    }
    if (kept.empty()) {
        clearQueue(settings);
        return;
    }
    QJsonArray items;
    for (const auto& rec : kept) {
        QJsonObject item;
        item.insert(QStringLiteral("path"), QString::fromStdString(rec.path));
        item.insert(QStringLiteral("title"), QString::fromStdString(rec.title));
        item.insert(QStringLiteral("artist"), QString::fromStdString(rec.artist));
        item.insert(QStringLiteral("album"), QString::fromStdString(rec.album));
        item.insert(QStringLiteral("durationMs"), static_cast<double>(rec.durationMs));
        items.append(item);
    }
    settings.setValue(QString::fromLatin1(kItems),
                      QString::fromUtf8(QJsonDocument(items).toJson(QJsonDocument::Compact)));
    // loadQueue validates against the restored track count.
    settings.setValue(QString::fromLatin1(kCurrentRow), keptRow);
    settings.setValue(QString::fromLatin1(kPosition), keptRow >= 0 ? std::max<qint64>(0, positionMs) : 0);
}

void saveQueuePosition(QSettings& settings, qint64 positionMs) {
    settings.setValue(QString::fromLatin1(kPosition), std::max<qint64>(0, positionMs));
}

std::optional<RestoredQueue> loadQueue(QSettings& settings) {
    const QString raw = settings.value(QString::fromLatin1(kItems)).toString();
    if (raw.isEmpty())
        return std::nullopt;
    const auto doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isArray())
        return std::nullopt;

    RestoredQueue state;
    state.tracks.reserve(static_cast<std::size_t>(doc.array().size()));
    for (const auto& value : doc.array()) {
        const auto item = value.toObject();
        TrackRecord rec;
        rec.path = item.value(QStringLiteral("path")).toString().toStdString();
        if (rec.path.empty())
            continue;
        rec.title = item.value(QStringLiteral("title")).toString().toStdString();
        rec.artist = item.value(QStringLiteral("artist")).toString().toStdString();
        rec.album = item.value(QStringLiteral("album")).toString().toStdString();
        rec.durationMs = static_cast<std::int64_t>(item.value(QStringLiteral("durationMs")).toDouble());
        state.tracks.push_back(std::move(rec));
    }
    if (state.tracks.empty())
        return std::nullopt;

    const int savedRow = settings.value(QString::fromLatin1(kCurrentRow), -1).toInt();
    state.currentRow = (savedRow >= 0 && savedRow < static_cast<int>(state.tracks.size())) ? savedRow : -1;
    state.positionMs = std::max<qint64>(0, settings.value(QString::fromLatin1(kPosition), 0).toLongLong());
    return state;
}

} // namespace cadence::session
