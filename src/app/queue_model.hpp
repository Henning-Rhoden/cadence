#pragma once
#include "metadata.hpp"
#include "types.hpp"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include <vector>

namespace cadence {

/// Playback queue. Every entry gets a unique, never reused id (TrackUid) that is also what the
/// audio engine reports back, so UI and engine never disagree about "which entry is playing".
class QueueModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("owned by Player")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY countChanged)

  public:
    enum Roles : std::uint16_t {
        UidRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        DurationRole,
        PathRole,
        CurrentRole,
        RatingRole
    };

    explicit QueueModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex& idx, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(items_.size()); }
    int currentIndex() const { return current_; }
    qint64 totalDurationMs() const;
    /// Plays from the current entry to the end, minus the position inside the current track.
    Q_INVOKABLE qint64 remainingDurationMs(qint64 positionMs = 0) const;

    TrackUid append(const TrackRecord& rec);
    /// Appends many rows with a single model reset notification (fast bulk import).
    void appendBatch(const std::vector<TrackRecord>& records);
    /// Inserts records at `row` (used for "play next").
    void insertBatch(int row, const std::vector<TrackRecord>& records);
    [[nodiscard]] std::vector<TrackUid> uids() const;
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void clear();

    int indexOfUid(TrackUid uid) const;
    void setCurrentUid(TrackUid uid);
    const TrackRecord* record(int row) const {
        return valid(row) ? &items_[static_cast<size_t>(row)].rec : nullptr;
    }
    TrackUid uidAt(int row) const { return valid(row) ? items_[static_cast<size_t>(row)].uid : 0; }
    std::vector<TrackRecord> allRecords() const;
    void setRatingForPath(const std::string& path, int rating);
    void updateTagsForPath(const TrackRecord& rec);

  signals:
    void countChanged();
    void currentIndexChanged();
    void orderChanged(); // move() only; count/current signals cover the rest

  private:
    struct Entry {
        TrackUid uid;
        TrackRecord rec;
    };
    bool valid(int r) const { return r >= 0 && r < count(); }
    void setCurrent(int row);

    std::vector<Entry> items_;
    TrackUid nextUid_ = 1;
    TrackUid currentUid_ = 0;
    int current_ = -1;
};

} // namespace cadence
