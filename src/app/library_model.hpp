#pragma once
#include "library_db.hpp"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace cadence {

/// Paginated library view (songs / albums / artists) + background folder scanner + roots.
class LibraryModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("owned by Player")
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scanned READ scanned NOTIFY scannedChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(int view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QStringList roots READ roots NOTIFY rootsChanged)
    Q_PROPERTY(bool canFetchMore READ canFetchMoreRows NOTIFY countChanged)
    Q_PROPERTY(int sortKey READ sortKey WRITE setSortKey NOTIFY sortChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY sortChanged)
    Q_PROPERTY(bool drilldown READ drilldown NOTIFY drilldownChanged)
    Q_PROPERTY(QString drilldownTitle READ drilldownTitle NOTIFY drilldownChanged)
    Q_PROPERTY(QString drilldownSubtitle READ drilldownSubtitle NOTIFY drilldownChanged)
    Q_PROPERTY(qint64 drilldownDurationMs READ drilldownDurationMs NOTIFY drilldownChanged)
    Q_PROPERTY(QString rootFilter READ rootFilter WRITE setRootFilter NOTIFY rootFilterChanged)

  public:
    enum Roles : std::uint16_t {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        DurationRole,
        PathRole,
        CountRole,
        GroupRole,
        RatingRole
    };
    enum View : std::uint8_t { Songs = 0, Albums = 1, Artists = 2 };
    Q_ENUM(View)

    explicit LibraryModel(const std::filesystem::path& dbFile, QObject* parent = nullptr);
    ~LibraryModel() override;

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex& idx, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex& parent) const override;
    void fetchMore(const QModelIndex& parent) override;

    int count() const { return static_cast<int>(rows_.size()); }
    int totalCount() const { return totalCount_; }
    bool canFetchMoreRows() const { return !loadedAll_ && count() < totalCount_; }
    QString query() const { return query_; }
    void setQuery(const QString& q);
    bool scanning() const { return scanning_; }
    int scanned() const { return scanned_; }
    int view() const { return view_; }
    void setView(int v);
    int sortKey() const { return sortKey_; }
    void setSortKey(int key);
    bool sortDescending() const { return sortDesc_; }
    void setSortDescending(bool desc);
    QStringList roots() const { return roots_; }
    bool drilldown() const { return drilldown_ != NoDrilldown; }
    QString drilldownTitle() const { return drilldownTitle_; }
    QString drilldownSubtitle() const { return drilldownSubtitle_; }
    qint64 drilldownDurationMs() const;
    QString rootFilter() const { return rootFilter_; }
    void setRootFilter(const QString& root);

    Q_INVOKABLE void addRoot(const QUrl& folder);
    Q_INVOKABLE void removeRoot(const QUrl& folder);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE void openAlbum(const QString& album, const QString& albumArtist);
    Q_INVOKABLE void openArtist(const QString& artist);
    Q_INVOKABLE void closeDrilldown();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool setRating(const QString& path, int rating);
    /// Writes tag fields into the library DB and refreshes any loaded row for this path.
    bool updateTags(const TrackRecord& rec);

    /// UI-thread database connection shared with PlayerController (one connection per thread).
    LibraryDb* db() { return db_ ? &*db_ : nullptr; }
    const LibraryDb* db() const { return db_ ? &*db_ : nullptr; }

    const TrackRecord* record(int row) const;
    /// Every row matching the current query (not just the loaded pages).
    [[nodiscard]] std::vector<TrackRecord> allMatching() const;
    /// Paths of the currently loaded song rows (for "select all" in the UI).
    Q_INVOKABLE QStringList loadedPaths() const;

  signals:
    void queryChanged();
    void scanningChanged();
    void scannedChanged();
    void countChanged();
    void totalCountChanged();
    void viewChanged();
    void sortChanged();
    void rootsChanged();
    void drilldownChanged();
    void rootFilterChanged();
    void scanFinished(int added, int removed);
    void errorOccurred(const QString& message);

  private:
    struct Row {
        TrackRecord rec;
        AlbumInfo album;
        ArtistInfo artist;
    };
    static constexpr int kPageSize = 300;
    enum DrilldownKind : std::uint8_t { NoDrilldown = 0, AlbumDrilldown, ArtistDrilldown };

    [[nodiscard]] TrackSort sortMode() const;
    bool loadPage(int offset);
    void reload();
    void startScan(const std::string& root);
    void finishScan(int added, int removed, int seen, bool cancelled);
    /// Removes roots rows, tracks and watches. Never called while a scan on that root runs.
    void dropRoot(const std::string& root);
    void rebuildRoots();
    void watchRootAsync(const std::string& root);
    void applyWatches(const QStringList& dirs);
    static QStringList collectWatchDirs(const std::string& root);
    std::string absoluteRoot(const QUrl& folder, bool mustExist = true) const;

    std::filesystem::path dbFile_;
    std::optional<LibraryDb> db_; // UI-thread connection
    std::vector<Row> rows_;
    QString query_;
    QString rootFilter_;
    DrilldownKind drilldown_ = NoDrilldown;
    QString drilldownTitle_;
    QString drilldownSubtitle_;
    int view_ = Songs;
    int sortKey_ = 0;
    bool sortDesc_ = false;
    int totalCount_ = 0;
    bool loadedAll_ = false;
    bool scanning_ = false;
    int scanned_ = 0;
    std::jthread scanner_;
    std::deque<std::string> scanQueue_;
    std::string scanningRoot_;
    /// Root whose removal waits for the running scan to stop.
    std::string pendingRootRemoval_;
    QStringList roots_;
    QFileSystemWatcher watcher_;
    QTimer watchDebounce_;
    std::string pendingWatchRoot_;
    QFutureWatcher<QStringList> watchWatcher_;
    std::deque<std::string> pendingWatchRoots_;
};

} // namespace cadence
