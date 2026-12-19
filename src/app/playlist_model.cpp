#include "playlist_model.hpp"

#include <QString>

#include <utility>

namespace cadence {

QVariant PlaylistModel::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || idx.row() < 0 || idx.row() >= count())
        return {};
    const auto& p = items_[static_cast<std::size_t>(idx.row())];
    switch (role) {
    case IdRole:
        return QVariant::fromValue<qint64>(p.id);
    case NameRole:
        return QString::fromStdString(p.name);
    case TrackCountRole:
        return p.trackCount;
    case DurationRole:
        return QVariant::fromValue<qint64>(p.durationMs);
    case PathRole:
        return QString::fromStdString(p.coverPath);
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
    return {{IdRole, "playlistId"},
            {NameRole, "name"},
            {TrackCountRole, "trackCount"},
            {DurationRole, "duration"},
            {PathRole, "path"}};
}

const PlaylistInfo* PlaylistModel::at(int row) const {
    if (row < 0 || row >= count())
        return nullptr;
    return &items_[static_cast<std::size_t>(row)];
}

qint64 PlaylistModel::playlistIdAt(int row) const {
    const auto* p = at(row);
    return p ? p->id : -1;
}

QString PlaylistModel::coverPath(qint64 id) const {
    for (const auto& p : items_)
        if (p.id == id)
            return QString::fromStdString(p.coverPath);
    return {};
}

void PlaylistModel::reload(LibraryDb* db) {
    beginResetModel();
    items_ = db ? db->playlists() : std::vector<PlaylistInfo>{};
    endResetModel();
    ++revision_;
    emit countChanged();
    emit revisionChanged();
}

QVariant PlaylistTracksModel::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || idx.row() < 0 || idx.row() >= count())
        return {};
    const auto& r = items_[static_cast<std::size_t>(visible_[static_cast<std::size_t>(idx.row())])];
    switch (role) {
    case TitleRole:
        return QString::fromStdString(r.title);
    case SubtitleRole:
        return QString::fromStdString(r.artist) +
               (r.album.empty() ? QString{} : QStringLiteral("  ·  ") + QString::fromStdString(r.album));
    case DurationRole:
        return QVariant::fromValue<qint64>(r.durationMs);
    case PathRole:
        return QString::fromStdString(r.path);
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistTracksModel::roleNames() const {
    return {{TitleRole, "title"}, {SubtitleRole, "subtitle"}, {DurationRole, "duration"}, {PathRole, "path"}};
}

const TrackRecord* PlaylistTracksModel::record(int row) const {
    if (row < 0 || row >= count())
        return nullptr;
    return &items_[static_cast<std::size_t>(visible_[static_cast<std::size_t>(row)])];
}

int PlaylistTracksModel::sourceRow(int row) const {
    if (row < 0 || row >= count())
        return -1;
    return visible_[static_cast<std::size_t>(row)];
}

void PlaylistTracksModel::setFilter(const QString& filter) {
    if (filter == filter_)
        return;
    filter_ = filter;
    beginResetModel();
    rebuildVisible();
    endResetModel();
    emit filterChanged();
    emit countChanged();
}

void PlaylistTracksModel::rebuildVisible() {
    visible_.clear();
    totalMs_ = 0;
    const QString needle = filter_.trimmed().toLower();
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const auto& r = items_[i];
        if (!needle.isEmpty()) {
            const QString hay = QString::fromStdString(r.title + " " + r.artist + " " + r.album).toLower();
            if (!hay.contains(needle))
                continue;
        }
        visible_.push_back(static_cast<int>(i));
        totalMs_ += r.durationMs;
    }
}

void PlaylistTracksModel::setRows(std::int64_t playlistId, std::vector<TrackRecord> rows) {
    // Reloading the same playlist (after a move or remove) keeps the active filter; only a real
    // playlist switch clears it. `playlistId_` starts at -1, so the first load never resets.
    const bool playlistSwitched = playlistId != playlistId_;
    const bool resetFilter = playlistSwitched && !filter_.isEmpty();
    if (resetFilter)
        filter_.clear();
    beginResetModel();
    playlistId_ = playlistId;
    items_ = std::move(rows);
    rebuildVisible();
    endResetModel();
    if (resetFilter)
        emit filterChanged();
    emit countChanged();
    emit playlistChanged();
}

void PlaylistTracksModel::updateTagsForPath(const TrackRecord& rec) {
    if (rec.path.empty())
        return;
    bool changed = false;
    for (auto& e : items_) {
        if (e.path != rec.path)
            continue;
        const int rating = e.rating;
        const int playCount = e.playCount;
        const auto lastPlayed = e.lastPlayedMs;
        const auto added = e.addedMs;
        e = rec;
        e.rating = rating;
        e.playCount = playCount;
        e.lastPlayedMs = lastPlayed;
        e.addedMs = added;
        changed = true;
    }
    if (!changed)
        return;
    beginResetModel();
    rebuildVisible();
    endResetModel();
    emit countChanged();
    emit playlistChanged();
}

void PlaylistTracksModel::clear() {
    setRows(0, {});
}

} // namespace cadence
