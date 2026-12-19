#pragma once
#include "library_db.hpp"

#include <QAbstractListModel>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <vector>

namespace cadence {

/// All stored playlists (name, size, duration). Owned by Player; refreshed after every edit.
class PlaylistModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("owned by Player")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    /// Bumped on every reload, so QML text that reads a playlist by id re-evaluates even when
    /// the number of playlists did not change (rename, new cover track, …).
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

  public:
    enum Roles : std::uint16_t {
        IdRole = Qt::UserRole + 1,
        NameRole,
        TrackCountRole,
        DurationRole,
        PathRole
    };

    explicit PlaylistModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex& idx, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(items_.size()); }
    int revision() const { return revision_; }
    [[nodiscard]] const PlaylistInfo* at(int row) const;
    Q_INVOKABLE qint64 playlistIdAt(int row) const;
    Q_INVOKABLE QString coverPath(qint64 id) const;
    void reload(LibraryDb* db);

  signals:
    void countChanged();
    void revisionChanged();

  private:
    std::vector<PlaylistInfo> items_;
    int revision_ = 0;
};

/// Tracks of one opened playlist.
class PlaylistTracksModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("owned by Player")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY countChanged)
    Q_PROPERTY(qint64 playlistId READ playlistId NOTIFY playlistChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)

  public:
    enum Roles : std::uint16_t { TitleRole = Qt::UserRole + 1, SubtitleRole, DurationRole, PathRole };

    explicit PlaylistTracksModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex& idx, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(visible_.size()); }
    qint64 totalDurationMs() const { return totalMs_; }
    qint64 playlistId() const { return playlistId_; }
    QString filter() const { return filter_; }
    void setFilter(const QString& filter);
    [[nodiscard]] const TrackRecord* record(int row) const;
    Q_INVOKABLE int sourceRow(int row) const;
    void setRows(std::int64_t playlistId, std::vector<TrackRecord> rows);
    void updateTagsForPath(const TrackRecord& rec);
    void clear();

  signals:
    void countChanged();
    void playlistChanged();
    void filterChanged();

  private:
    void rebuildVisible();
    std::vector<TrackRecord> items_;
    std::vector<int> visible_;
    QString filter_;
    std::int64_t playlistId_ = 0;
    qint64 totalMs_ = 0;
};

} // namespace cadence
