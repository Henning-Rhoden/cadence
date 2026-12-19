#include "queue_model.hpp"

#include <algorithm>

namespace cadence {

QVariant QueueModel::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || !valid(idx.row()))
        return {};
    const auto& e = items_[static_cast<size_t>(idx.row())];
    switch (role) {
    case UidRole:
        return QVariant::fromValue<qulonglong>(e.uid);
    case TitleRole:
        return QString::fromStdString(e.rec.title);
    case ArtistRole:
        return QString::fromStdString(e.rec.artist);
    case AlbumRole:
        return QString::fromStdString(e.rec.album);
    case DurationRole:
        return QVariant::fromValue<qint64>(e.rec.durationMs);
    case PathRole:
        return QString::fromStdString(e.rec.path);
    case CurrentRole:
        return idx.row() == current_;
    case RatingRole:
        return e.rec.rating;
    default:
        return {};
    }
}

QHash<int, QByteArray> QueueModel::roleNames() const {
    return {{UidRole, "uid"},           {TitleRole, "title"},       {ArtistRole, "artist"},
            {AlbumRole, "album"},       {DurationRole, "duration"}, {PathRole, "path"},
            {CurrentRole, "isCurrent"}, {RatingRole, "rating"}};
}

qint64 QueueModel::totalDurationMs() const {
    qint64 t = 0;
    for (const auto& e : items_)
        t += e.rec.durationMs;
    return t;
}

qint64 QueueModel::remainingDurationMs(qint64 positionMs) const {
    if (items_.empty())
        return 0;
    if (!valid(current_))
        return totalDurationMs();
    qint64 t = 0;
    for (int i = current_; i < count(); ++i)
        t += items_[static_cast<size_t>(i)].rec.durationMs;
    const qint64 position =
        std::clamp<qint64>(positionMs, 0, items_[static_cast<size_t>(current_)].rec.durationMs);
    return std::max<qint64>(0, t - position);
}

TrackUid QueueModel::append(const TrackRecord& rec) {
    const int row = count();
    beginInsertRows({}, row, row);
    items_.push_back({nextUid_++, rec});
    endInsertRows();
    emit countChanged();
    return items_.back().uid;
}

void QueueModel::appendBatch(const std::vector<TrackRecord>& records) {
    if (records.empty())
        return;
    const int first = count();
    beginInsertRows({}, first, first + static_cast<int>(records.size()) - 1);
    items_.reserve(items_.size() + records.size());
    for (const auto& rec : records)
        items_.push_back({nextUid_++, rec});
    endInsertRows();
    emit countChanged();
}

void QueueModel::insertBatch(int row, const std::vector<TrackRecord>& records) {
    if (records.empty())
        return;
    row = std::clamp(row, 0, count());
    beginInsertRows({}, row, row + static_cast<int>(records.size()) - 1);
    std::vector<Entry> added;
    added.reserve(records.size());
    for (const auto& rec : records)
        added.push_back({nextUid_++, rec});
    items_.insert(items_.begin() + row, std::make_move_iterator(added.begin()),
                  std::make_move_iterator(added.end()));
    endInsertRows();
    if (currentUid_ != 0)
        setCurrent(indexOfUid(currentUid_));
    emit countChanged();
}

std::vector<TrackUid> QueueModel::uids() const {
    std::vector<TrackUid> out;
    out.reserve(items_.size());
    for (const auto& e : items_)
        out.push_back(e.uid);
    return out;
}

void QueueModel::removeAt(int row) {
    if (!valid(row))
        return;
    beginRemoveRows({}, row, row);
    items_.erase(items_.begin() + row);
    endRemoveRows();
    if (currentUid_ != 0 && indexOfUid(currentUid_) < 0)
        setCurrentUid(0);
    else
        setCurrent(indexOfUid(currentUid_));
    emit countChanged();
}

void QueueModel::move(int from, int to) {
    if (!valid(from) || !valid(to) || from == to)
        return;
    if (!beginMoveRows({}, from, from, {}, to > from ? to + 1 : to))
        return;
    auto e = std::move(items_[static_cast<size_t>(from)]);
    items_.erase(items_.begin() + from);
    items_.insert(items_.begin() + to, std::move(e));
    endMoveRows();
    setCurrent(indexOfUid(currentUid_));
    emit orderChanged();
}

void QueueModel::clear() {
    if (items_.empty())
        return;
    beginResetModel();
    items_.clear();
    endResetModel();
    setCurrentUid(0);
    emit countChanged();
}

int QueueModel::indexOfUid(TrackUid uid) const {
    const auto it = std::ranges::find(items_, uid, &Entry::uid);
    return it == items_.end() ? -1 : static_cast<int>(it - items_.begin());
}

void QueueModel::setCurrentUid(TrackUid uid) {
    currentUid_ = uid;
    setCurrent(indexOfUid(uid));
}

void QueueModel::setCurrent(int row) {
    if (row == current_)
        return;
    const int old = current_;
    current_ = row;
    for (int r : {old, row})
        if (valid(r))
            emit dataChanged(index(r), index(r), {CurrentRole});
    emit currentIndexChanged();
}

std::vector<TrackRecord> QueueModel::allRecords() const {
    std::vector<TrackRecord> out;
    out.reserve(items_.size());
    for (const auto& e : items_)
        out.push_back(e.rec);
    return out;
}

void QueueModel::setRatingForPath(const std::string& path, int rating) {
    rating = std::clamp(rating, 0, 5);
    for (int i = 0; i < count(); ++i) {
        auto& e = items_[static_cast<size_t>(i)];
        if (e.rec.path == path) {
            e.rec.rating = rating;
            const auto idx = index(i);
            emit dataChanged(idx, idx, {RatingRole});
        }
    }
}

void QueueModel::updateTagsForPath(const TrackRecord& rec) {
    if (rec.path.empty())
        return;
    for (int i = 0; i < count(); ++i) {
        auto& e = items_[static_cast<size_t>(i)];
        if (e.rec.path != rec.path)
            continue;
        const int rating = e.rec.rating;
        const int playCount = e.rec.playCount;
        const auto lastPlayed = e.rec.lastPlayedMs;
        const auto added = e.rec.addedMs;
        const bool durationChanged = e.rec.durationMs != rec.durationMs;
        e.rec = rec;
        e.rec.rating = rating;
        e.rec.playCount = playCount;
        e.rec.lastPlayedMs = lastPlayed;
        e.rec.addedMs = added;
        const auto idx = index(i);
        emit dataChanged(idx, idx, {TitleRole, ArtistRole, AlbumRole, DurationRole, PathRole, RatingRole});
        if (durationChanged)
            emit countChanged();
    }
}

} // namespace cadence
