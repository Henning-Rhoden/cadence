#include "library_model.hpp"

#include "logging.hpp"

#include <QMetaObject>
#include <QSettings>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace fs = std::filesystem;

namespace cadence {

namespace {
constexpr int kMaxWatchDirs = LibraryWatcher::kMaxWatchDirs;
} // namespace

LibraryModel::LibraryModel(const fs::path& dbFile, QObject* parent)
    : QAbstractListModel(parent), dbFile_(dbFile) {
    connect(&watcher_, &LibraryWatcher::rootChanged, this,
            [this](const QString& root) { startScan(root.toStdString()); });

#ifdef CADENCE_ENABLE_TEST_HOOKS
    view_ = std::clamp(qEnvironmentVariableIntValue("CADENCE_LIBRARY_VIEW"), 0, 3);
#endif
    {
        QSettings settings;
        sortKey_ = std::clamp(settings.value(QStringLiteral("library/sortKey"), 0).toInt(), 0, 7);
        sortDesc_ = settings.value(QStringLiteral("library/sortDescending"), false).toBool();
    }

    auto db = LibraryDb::open(dbFile);
    if (db) {
        db_.emplace(std::move(*db));
        rebuildRoots();
        // Restore watchers for roots persisted from the previous session off the UI thread.
        for (const auto& root : roots_)
            watcher_.watchRootAsync(root.toStdString());
    } else {
        QMetaObject::invokeMethod(
            this, [this, e = QString::fromStdString(db.error())] { emit errorOccurred(e); },
            Qt::QueuedConnection);
    }
    reload();
}

LibraryModel::~LibraryModel() {
    scanner_.request_stop();
    if (scanner_.joinable())
        scanner_.join();
}

QVariant LibraryModel::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || idx.row() < 0 || idx.row() >= count())
        return {};
    const auto& row = rows_[static_cast<std::size_t>(idx.row())];
    if (view_ == Folders && row.isFolderRow) {
        switch (role) {
        case TitleRole: {
            const QString p = QString::fromStdString(row.folder.path);
            const QString name = QString::fromStdString(fs::path(row.folder.path).filename().string());
            return name.isEmpty() ? p : name;
        }
        case SubtitleRole:
            return QString::fromStdString(row.folder.path);
        case DurationRole:
            return QVariant::fromValue<qint64>(0);
        case PathRole:
            return QString::fromStdString(row.folder.path);
        case IdRole:
            return QVariant::fromValue<qint64>(-1);
        case CountRole:
            return row.folder.trackCount;
        case GroupRole:
            return true;
        case CoverRole:
            return QString::fromStdString(row.folder.coverPath);
        default:
            return {};
        }
    }
    switch (view_) {
    case Albums:
        switch (role) {
        case TitleRole:
            return QString::fromStdString(row.album.album);
        case SubtitleRole:
            return QString::fromStdString(row.album.artist);
        case DurationRole:
            return QVariant::fromValue<qint64>(row.album.durationMs);
        case PathRole:
            return QString::fromStdString(row.album.coverPath);
        case IdRole:
            return QVariant::fromValue<qint64>(-1);
        case CountRole:
            return row.album.trackCount;
        case GroupRole:
            return true;
        case CoverRole:
            return QString::fromStdString(row.album.coverPath);
        default:
            return {};
        }
    case Artists:
        switch (role) {
        case TitleRole:
            return QString::fromStdString(row.artist.artist);
        case SubtitleRole: {
            // One sentence with two numbers: parts glued together in C++ cannot be translated
            // properly, and the separator has to be translatable too.
            const QString albums = row.artist.albumCount == 1
                                       ? tr("1 Album", "artist subtitle")
                                       : tr("%n Alben", "artist subtitle", row.artist.albumCount);
            const QString tracks = row.artist.trackCount == 1
                                       ? tr("1 Titel", "artist subtitle")
                                       : tr("%n Titel", "artist subtitle", row.artist.trackCount);
            return tr("%1 · %2", "artist subtitle, e.g. 3 Alben · 42 Titel").arg(albums, tracks);
        }
        case DurationRole:
            return QVariant::fromValue<qint64>(row.artist.durationMs);
        case PathRole:
            return QString::fromStdString(row.artist.coverPath);
        case IdRole:
            return QVariant::fromValue<qint64>(-1);
        case CountRole:
            return row.artist.trackCount;
        case GroupRole:
            return true;
        case CoverRole:
            return QString::fromStdString(row.artist.coverPath);
        default:
            return {};
        }
    default:
        switch (role) {
        case IdRole:
            return QVariant::fromValue<qint64>(row.rec.id);
        case TitleRole:
            return QString::fromStdString(row.rec.title);
        case SubtitleRole:
            return QString::fromStdString(row.rec.artist +
                                          (row.rec.album.empty() ? std::string{} : "  ·  " + row.rec.album));
        case DurationRole:
            return QVariant::fromValue<qint64>(row.rec.durationMs);
        case PathRole:
            return QString::fromStdString(row.rec.path);
        case CountRole:
            return 0;
        case GroupRole:
            return false;
        case RatingRole:
            return row.rec.rating;
        case CoverRole:
            return QString::fromStdString(row.rec.path);
        default:
            return {};
        }
    }
}

QHash<int, QByteArray> LibraryModel::roleNames() const {
    return {{IdRole, "trackId"},        {TitleRole, "title"},   {SubtitleRole, "subtitle"},
            {DurationRole, "duration"}, {PathRole, "path"},     {CountRole, "trackCount"},
            {GroupRole, "isGroup"},     {RatingRole, "rating"}, {CoverRole, "cover"}};
}

bool LibraryModel::canFetchMore(const QModelIndex& parent) const {
    return !parent.isValid() && canFetchMoreRows();
}

void LibraryModel::fetchMore(const QModelIndex& parent) {
    if (parent.isValid() || !db_ || !canFetchMoreRows())
        return;
    if (drilldown_ || view_ == Folders)
        return;
    const int offset = count();
    const std::string needle = query_.trimmed().toStdString();
    const std::string root = rootFilter_.toStdString();
    std::vector<Row> more;
    switch (view_) {
    case Albums:
        for (auto& album : db_->albums(needle, kPageSize, offset, root)) {
            Row row;
            row.album = std::move(album);
            more.push_back(std::move(row));
        }
        break;
    case Artists:
        for (auto& artist : db_->artists(needle, kPageSize, offset, root)) {
            Row row;
            row.artist = std::move(artist);
            more.push_back(std::move(row));
        }
        break;
    default:
        for (auto& rec : db_->search(query_.toStdString(), kPageSize, offset, sortMode(), sortDesc_, root))
            more.push_back({std::move(rec), {}, {}, {}, false});
        break;
    }
    if (more.empty()) {
        loadedAll_ = true;
        return;
    }
    const int first = count();
    beginInsertRows({}, first, first + static_cast<int>(more.size()) - 1);
    for (auto& row : more)
        rows_.push_back(std::move(row));
    endInsertRows();
    if (count() >= totalCount_)
        loadedAll_ = true;
    emit countChanged();
}

void LibraryModel::reload() {
    beginResetModel();
    rows_.clear();
    loadedAll_ = false;
    totalCount_ = 0;
    const std::string root = rootFilter_.toStdString();
    if (db_ && drilldown_ != NoDrilldown) {
        const std::string needle = query_.trimmed().toStdString();
        std::vector<TrackRecord> tracks;
        if (drilldown_ == AlbumDrilldown)
            tracks = db_->albumTracks(drilldownTitle_.toStdString(), drilldownSubtitle_.toStdString(), needle,
                                      root);
        else
            tracks = db_->artistTracks(drilldownTitle_.toStdString(), needle, root);
        totalCount_ = static_cast<int>(tracks.size());
        rows_.reserve(tracks.size());
        for (auto& rec : tracks)
            rows_.push_back({std::move(rec), {}, {}, {}, false});
        loadedAll_ = true;
    } else if (db_) {
        switch (view_) {
        case Albums: {
            // Filtering and paging happen in SQL; the whole table never enters the UI thread.
            const std::string needle = query_.trimmed().toStdString();
            totalCount_ = static_cast<int>(db_->countAlbums(needle, root));
            auto page = db_->albums(needle, kPageSize, 0, root);
            rows_.reserve(page.size());
            for (auto& album : page) {
                Row row;
                row.album = std::move(album);
                rows_.push_back(std::move(row));
            }
            loadedAll_ = count() >= totalCount_;
            break;
        }
        case Artists: {
            const std::string needle = query_.trimmed().toStdString();
            totalCount_ = static_cast<int>(db_->countArtists(needle, root));
            auto page = db_->artists(needle, kPageSize, 0, root);
            rows_.reserve(page.size());
            for (auto& artist : page) {
                Row row;
                row.artist = std::move(artist);
                rows_.push_back(std::move(row));
            }
            loadedAll_ = count() >= totalCount_;
            break;
        }
        case Folders: {
            const QString needle = query_.trimmed();
            if (folderPath_.isEmpty()) {
                // Top level: the library roots act as folder cards. Search and root filter
                // apply here just like on every other library level.
                for (const auto& r : roots_) {
                    if (!root.empty() && r.toStdString() != root)
                        continue;
                    if (!needle.isEmpty() && !r.contains(needle, Qt::CaseInsensitive))
                        continue;
                    Row row;
                    row.folder = db_->folderInfo(r.toStdString());
                    row.folder.path = r.toStdString();
                    row.isFolderRow = true;
                    rows_.push_back(std::move(row));
                }
                totalCount_ = count();
                loadedAll_ = true;
            } else {
                const std::string dir = folderPath_.toStdString();
                for (auto& folder : db_->subfolders(dir)) {
                    if (!needle.isEmpty() &&
                        !QString::fromStdString(folder.path).contains(needle, Qt::CaseInsensitive))
                        continue;
                    Row row;
                    row.folder = std::move(folder);
                    row.isFolderRow = true;
                    rows_.push_back(std::move(row));
                }
                auto tracks =
                    db_->folderTracks(dir, needle.toStdString(), sortMode(), sortDesc_, false, root);
                totalCount_ = static_cast<int>(tracks.size());
                rows_.reserve(rows_.size() + tracks.size());
                for (auto& rec : tracks) {
                    Row row;
                    row.rec = std::move(rec);
                    rows_.push_back(std::move(row));
                }
                loadedAll_ = true;
            }
            break;
        }
        default: {
            totalCount_ = static_cast<int>(db_->countMatching(query_.toStdString(), root));
            auto page = db_->search(query_.toStdString(), kPageSize, 0, sortMode(), sortDesc_, root);
            rows_.reserve(page.size());
            for (auto& rec : page)
                rows_.push_back({std::move(rec), {}, {}, {}, false});
            loadedAll_ = count() >= totalCount_;
            break;
        }
        }
    }
    endResetModel();
    emit countChanged();
    emit totalCountChanged();
    emit drilldownChanged();
}

void LibraryModel::setQuery(const QString& q) {
    if (q == query_)
        return;
    query_ = q;
    emit queryChanged();
    reload();
}

void LibraryModel::setView(int v) {
    v = std::clamp(v, 0, 3);
    if (v == view_)
        return;
    view_ = v;
    if (drilldown_ != NoDrilldown) {
        drilldown_ = NoDrilldown;
        drilldownTitle_.clear();
        drilldownSubtitle_.clear();
        emit drilldownChanged();
    }
    if (v != Folders && !folderPath_.isEmpty()) {
        folderPath_.clear();
        emit folderChanged();
    }
    emit viewChanged();
    reload();
}

QString LibraryModel::folderTitle() const {
    if (folderPath_.isEmpty())
        return tr("Ordner");
    const QString name = QString::fromStdString(fs::path(folderPath_.toStdString()).filename().string());
    return name.isEmpty() ? folderPath_ : name;
}

void LibraryModel::enterFolder(const QString& path) {
    QString normalized = path;
    while (normalized.size() > 1 && normalized.endsWith(u'/'))
        normalized.chop(1);
    if (normalized == folderPath_ && view_ == Folders)
        return;
    folderPath_ = normalized;
    if (view_ != Folders) {
        view_ = Folders;
        emit viewChanged();
    }
    if (drilldown_ != NoDrilldown) {
        drilldown_ = NoDrilldown;
        drilldownTitle_.clear();
        drilldownSubtitle_.clear();
        emit drilldownChanged();
    }
    if (!query_.isEmpty()) {
        query_.clear();
        emit queryChanged();
    }
    emit folderChanged();
    reload();
}

void LibraryModel::leaveFolder() {
    if (folderPath_.isEmpty())
        return;
    const fs::path current(folderPath_.toStdString());
    const std::string parent = current.parent_path().string();
    QString next;
    if (!parent.empty()) {
        for (const auto& r : roots_) {
            const std::string root = r.toStdString();
            if (root == "/" || parent == root || parent.starts_with(root + "/")) {
                next = QString::fromStdString(parent);
                break;
            }
        }
    }
    enterFolder(next);
}

bool LibraryModel::openFolderRow(int row) {
    if (view_ != Folders || row < 0 || row >= count() || !rows_[static_cast<std::size_t>(row)].isFolderRow)
        return false;
    enterFolder(QString::fromStdString(rows_[static_cast<std::size_t>(row)].folder.path));
    return true;
}

int LibraryModel::removePaths(const QStringList& paths) {
    if (!db_ || paths.isEmpty())
        return 0;
    int removed = 0;
    if (!db_->begin())
        return 0;
    for (const auto& path : paths) {
        if (path.isEmpty())
            continue;
        if (db_->removeByPath(path.toStdString()))
            ++removed;
    }
    if (!db_->commit()) {
        db_->rollback();
        return 0;
    }
    if (removed > 0)
        reload();
    return removed;
}

void LibraryModel::setRootFilter(const QString& root) {
    if (root == rootFilter_)
        return;
    rootFilter_ = root;
    emit rootFilterChanged();
    reload();
}

void LibraryModel::openAlbum(const QString& album, const QString& albumArtist) {
    if (album.isEmpty())
        return;
    drilldown_ = AlbumDrilldown;
    drilldownTitle_ = album;
    drilldownSubtitle_ = albumArtist;
    query_.clear();
    if (view_ != Songs && !folderPath_.isEmpty()) {
        folderPath_.clear();
        emit folderChanged();
    }
    view_ = Songs;
    emit queryChanged();
    emit viewChanged();
    emit drilldownChanged();
    reload();
}

void LibraryModel::openArtist(const QString& artist) {
    if (artist.isEmpty())
        return;
    drilldown_ = ArtistDrilldown;
    drilldownTitle_ = artist;
    drilldownSubtitle_.clear();
    query_.clear();
    if (view_ != Songs && !folderPath_.isEmpty()) {
        folderPath_.clear();
        emit folderChanged();
    }
    view_ = Songs;
    emit queryChanged();
    emit viewChanged();
    emit drilldownChanged();
    reload();
}

void LibraryModel::closeDrilldown() {
    if (drilldown_ == NoDrilldown)
        return;
    drilldown_ = NoDrilldown;
    drilldownTitle_.clear();
    drilldownSubtitle_.clear();
    query_.clear();
    emit queryChanged();
    emit drilldownChanged();
    reload();
}

qint64 LibraryModel::drilldownDurationMs() const {
    if (drilldown_ == NoDrilldown)
        return 0;
    qint64 total = 0;
    for (const auto& row : rows_)
        total += row.rec.durationMs;
    return total;
}

void LibraryModel::refresh() {
    reload();
}

TrackSort LibraryModel::sortMode() const {
    switch (sortKey_) {
    case 1:
        return TrackSort::Artist;
    case 2:
        return TrackSort::Album;
    case 3:
        return TrackSort::Duration;
    case 4:
        return TrackSort::Added;
    case 5:
        return TrackSort::Rating;
    case 6:
        return TrackSort::PlayCount;
    case 7:
        return TrackSort::Year;
    default:
        return TrackSort::Title;
    }
}

void LibraryModel::setSortKey(int key) {
    key = std::clamp(key, 0, 7);
    if (key == sortKey_)
        return;
    sortKey_ = key;
    QSettings settings;
    settings.setValue(QStringLiteral("library/sortKey"), sortKey_);
    emit sortChanged();
    if (view_ == Songs || view_ == Folders)
        reload();
}

void LibraryModel::setSortDescending(bool desc) {
    if (desc == sortDesc_)
        return;
    sortDesc_ = desc;
    QSettings settings;
    settings.setValue(QStringLiteral("library/sortDescending"), sortDesc_);
    emit sortChanged();
    if (view_ == Songs || view_ == Folders)
        reload();
}

const TrackRecord* LibraryModel::record(int row) const {
    if (row < 0 || row >= count())
        return nullptr;
    const auto& r = rows_[static_cast<std::size_t>(row)];
    if (view_ == Songs)
        return &r.rec;
    if (view_ == Folders && !r.isFolderRow)
        return &r.rec;
    return nullptr;
}

namespace {
std::vector<TrackRecord> matchingRows(const LibraryDb& db, const LibraryModel::QuerySnapshot& q) {
    using Kind = LibraryModel::QuerySnapshot::Kind;
    switch (q.kind) {
    case Kind::Folder:
        if (q.folder.empty())
            return {};
        // Playing a folder queues its whole subtree, not only the tracks directly in it.
        return db.folderTracks(q.folder, q.trimmedQuery, q.sort, q.sortDesc, true, q.root);
    case Kind::AlbumDrilldown:
        return db.albumTracks(q.title, q.subtitle, q.trimmedQuery, q.root);
    case Kind::ArtistDrilldown:
        return db.artistTracks(q.title, q.trimmedQuery, q.root);
    case Kind::Songs:
        return db.search(q.query, -1, 0, q.sort, q.sortDesc, q.root);
    case Kind::None:
        break;
    }
    return {};
}
} // namespace

LibraryModel::QuerySnapshot LibraryModel::querySnapshot() const {
    QuerySnapshot q;
    q.query = query_.toStdString();
    q.trimmedQuery = query_.trimmed().toStdString();
    q.root = rootFilter_.toStdString();
    q.title = drilldownTitle_.toStdString();
    q.subtitle = drilldownSubtitle_.toStdString();
    q.folder = folderPath_.toStdString();
    q.sort = sortMode();
    q.sortDesc = sortDesc_;
    if (view_ == Folders)
        q.kind = QuerySnapshot::Kind::Folder;
    else if (view_ == Songs && drilldown_ == AlbumDrilldown)
        q.kind = QuerySnapshot::Kind::AlbumDrilldown;
    else if (view_ == Songs && drilldown_ == ArtistDrilldown)
        q.kind = QuerySnapshot::Kind::ArtistDrilldown;
    else if (view_ == Songs)
        q.kind = QuerySnapshot::Kind::Songs;
    return q;
}

std::vector<TrackRecord> LibraryModel::runQuery(const std::filesystem::path& dbFile,
                                                const QuerySnapshot& snapshot) {
    auto db = LibraryDb::open(dbFile);
    if (!db)
        return {};
    return matchingRows(*db, snapshot);
}

std::vector<TrackRecord> LibraryModel::allMatching() const {
    if (!db_ || (view_ != Songs && view_ != Folders))
        return {};
    return matchingRows(*db_, querySnapshot());
}

QStringList LibraryModel::loadedPaths() const {
    QStringList out;
    if (view_ != Songs && view_ != Folders)
        return out;
    out.reserve(count());
    for (const auto& row : rows_)
        if (!row.isFolderRow)
            out << QString::fromStdString(row.rec.path);
    return out;
}

std::string LibraryModel::absoluteRoot(const QUrl& folder, bool mustExist) const {
    // QML often passes a raw filesystem path into a QUrl parameter. QUrl(QString)
    // then treats # ? as URL syntax and percent-encodes %, so toString()/path()
    // each lose a different set of names. Rebuild the original path instead.
    QString local;
    if (folder.isLocalFile()) {
        local = folder.toLocalFile();
    } else if (folder.scheme().isEmpty()) {
        // Decode one layer only: QUrl encoded a literal '%' in a raw path as '%25',
        // while a proper URL's '%20' is decoded correctly in the next step.
        const auto decode = [](const QString& text) { return QUrl::fromPercentEncoding(text.toUtf8()); };
        local = decode(folder.path(QUrl::FullyEncoded));
        if (!folder.fragment().isEmpty())
            local += QLatin1Char('#') + decode(folder.fragment(QUrl::FullyEncoded));
        if (folder.hasQuery())
            local += QLatin1Char('?') + decode(folder.query(QUrl::FullyEncoded));
    } else {
        local = folder.toString();
    }
    if (local.isEmpty())
        return {};
    std::error_code ec;
    const auto p = fs::absolute(fs::path(local.toStdString()), ec).lexically_normal();
    if (ec)
        return {};
    if (mustExist && !fs::is_directory(p, ec))
        return {};
    return p.string();
}

void LibraryModel::addRoot(const QUrl& folder) {
    const auto root = absoluteRoot(folder);
    if (root.empty()) {
        emit errorOccurred(tr("Ordner ist nicht lesbar: %1").arg(folder.toString()));
        return;
    }
    if (db_) {
        if (!db_->addRoot(root))
            logf(LogLevel::Error, "could not persist root {}", root);
    }
    rebuildRoots();
    startScan(root);
}

void LibraryModel::removeRoot(const QUrl& folder) {
    // Removal must also work when the folder was unplugged or deleted.
    const auto root = absoluteRoot(folder, false);
    if (root.empty())
        return;
    // A running scan on this root would re-insert rows after the removal. Ask it to stop and
    // finish the removal in finishScan(), so the UI thread never waits for a directory walk of
    // a large (or disconnected) tree.
    if (scanning_ && scanningRoot_ == root) {
        if (std::ranges::find(pendingRootRemovals_, root) == pendingRootRemovals_.end())
            pendingRootRemovals_.push_back(root);
        scanner_.request_stop();
        return;
    }
    dropRoot(root);
}

void LibraryModel::dropRoot(const std::string& root) {
    std::erase(scanQueue_, root);
    if (rootFilter_.toStdString() == root)
        setRootFilter(QString());
    if (db_) {
        db_->removeRoot(root);
        db_->removeByRoot(root);
    }
    watcher_.removeRoot(root);
    rebuildRoots();
    reload();
}

void LibraryModel::rescan() {
    if (scanning_) {
        // Stop the current walk and run every root once from the front. This catches files
        // added after the walker passed them without scanning the current root twice.
        scanQueue_.clear();
        for (const auto& r : roots_)
            scanQueue_.push_back(r.toStdString());
        scanner_.request_stop();
        return;
    }
    for (const auto& r : roots_)
        startScan(r.toStdString());
}

void LibraryModel::cancelScan() {
    scanQueue_.clear();
    if (scanning_)
        scanner_.request_stop();
}

void LibraryModel::rebuildRoots() {
    QStringList list;
    if (db_)
        for (const auto& r : db_->roots())
            list << QString::fromStdString(r);
    if (list == roots_)
        return;
    roots_ = list;
    watcher_.setRoots(roots_);
    emit rootsChanged();
}

void LibraryModel::startScan(const std::string& root) {
    if (root.empty())
        return;
    if (scanning_) {
        if (std::ranges::find(scanQueue_, root) == scanQueue_.end())
            scanQueue_.push_back(root);
        return;
    }
    scanning_ = true;
    scanningRoot_ = root;
    scanned_ = 0;
    emit scanningChanged();
    emit scannedChanged();

    if (scanner_.joinable())
        scanner_.join();
    scanner_ = std::jthread([this, root](const std::stop_token& stop) {
        auto db = LibraryDb::open(dbFile_); // own connection for this thread
        if (!db) {
            log(LogLevel::Error, "scanner could not open the library database");
            QMetaObject::invokeMethod(
                this, [this, e = QString::fromStdString(db.error())] { emit errorOccurred(e); },
                Qt::QueuedConnection);
            QMetaObject::invokeMethod(this, [this] { finishScan(0, 0, 0, true); }, Qt::QueuedConnection);
            return;
        }
        db->addRoot(root);

        std::vector<std::string> keep;
        std::vector<fs::path> dirs{fs::path(root)};
        QStringList watchDirs;
        int added = 0;
        int seen = 0;
        bool complete = true;
        bool fatal = false;
        if (!db->begin()) {
            log(LogLevel::Error, "scanner could not start a transaction");
            complete = false;
            fatal = true;
        }

        while (!dirs.empty() && !stop.stop_requested() && !fatal) {
            const auto dir = std::move(dirs.back());
            dirs.pop_back();
            if (watchDirs.size() < kMaxWatchDirs)
                watchDirs << QString::fromStdString(dir.string());
            std::error_code ec;
            fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
            if (ec) {
                complete = false;
                continue;
            }
            for (const fs::directory_iterator end; it != end; it.increment(ec)) {
                if (ec) {
                    complete = false;
                    break;
                }
                std::error_code entryEc;
                const bool link = it->is_symlink(entryEc);
                if (entryEc)
                    continue;
                if (link) {
                    // Follow file symlinks below; never recurse into symlink dirs
                    // (a link back to a parent would otherwise scan until OOM).
                    std::error_code dirEc;
                    if (it->is_directory(dirEc))
                        continue;
                } else if (it->is_directory(entryEc)) {
                    dirs.push_back(it->path());
                    continue;
                }
                if (entryEc || !it->is_regular_file(entryEc) || !isSupportedAudioFile(it->path()))
                    continue;
                const auto path = fs::absolute(it->path(), entryEc).lexically_normal().string();
                if (entryEc) {
                    complete = false;
                    continue;
                }
                keep.push_back(path);
                ++seen;

                std::error_code timeEc;
                const auto writeTime = fs::last_write_time(path, timeEc);
                const auto mtime =
                    timeEc ? 0 : static_cast<std::int64_t>(writeTime.time_since_epoch().count());
                if (timeEc)
                    complete = false;

                if (db->mtimeOf(path) != mtime) {
                    if (auto rec = readTrackRecord(path)) {
                        if (db->upsert(*rec, mtime, root) >= 0)
                            ++added;
                        else
                            logf(LogLevel::Warning, "upsert failed: {}", path);
                    }
                }
                if (seen % 200 == 0) {
                    if (!db->commit()) {
                        log(LogLevel::Error, "scanner commit failed, aborting scan");
                        complete = false;
                        fatal = true;
                        break;
                    }
                    if (!db->begin()) {
                        log(LogLevel::Error, "scanner could not restart a transaction");
                        complete = false;
                        fatal = true;
                        break;
                    }
                    QMetaObject::invokeMethod(
                        this,
                        [this, seen] {
                            scanned_ = seen;
                            emit scannedChanged();
                        },
                        Qt::QueuedConnection);
                }
            }
        }
        if (!fatal && !db->commit()) {
            log(LogLevel::Warning, "scanner final commit failed");
            complete = false;
        }
        const bool cancelled = stop.stop_requested() || fatal;
        const int removed = (complete && !cancelled) ? db->removeMissing(root, keep) : 0;
        logf(LogLevel::Info, "scan '{}': {} files, {} added, {} removed", root, seen, added, removed);
        // Hand the collected directories to the UI thread in small batches so adding thousands
        // of watches never blocks the window in one go.
        for (int i = 0; i < watchDirs.size(); i += 1000) {
            const QStringList chunk = watchDirs.mid(i, 1000);
            QMetaObject::invokeMethod(
                this, [this, chunk] { watcher_.addWatches(chunk); }, Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(
            this, [this, added, removed, seen, cancelled] { finishScan(added, removed, seen, cancelled); },
            Qt::QueuedConnection);
    });
}

void LibraryModel::finishScan(int added, int removed, int seen, bool cancelled) {
    scanning_ = false;
    scanningRoot_.clear();
    scanned_ = seen;
    emit scanningChanged();
    emit scannedChanged();
    reload();
    if (!cancelled)
        emit scanFinished(added, removed);
    while (!pendingRootRemovals_.empty()) {
        const std::string root = std::move(pendingRootRemovals_.front());
        pendingRootRemovals_.pop_front();
        dropRoot(root);
    }
    if (!scanQueue_.empty()) {
        const auto next = scanQueue_.front();
        scanQueue_.pop_front();
        startScan(next);
    }
}

bool LibraryModel::setRating(const QString& path, int rating) {
    rating = std::clamp(rating, 0, 5);
    const auto p = path.toStdString();
    if (!db_ || !db_->setRating(p, rating))
        return false;
    // Update any loaded song rows so the UI refreshes without a full reload.
    for (int i = 0; i < count(); ++i) {
        auto& row = rows_[static_cast<std::size_t>(i)];
        if (row.rec.path == p) {
            row.rec.rating = rating;
            const auto idx = index(i);
            emit dataChanged(idx, idx, {RatingRole});
        }
    }
    return true;
}

bool LibraryModel::updateTags(const TrackRecord& rec) {
    if (!db_ || rec.path.empty())
        return false;
    if (!db_->updateTags(rec))
        return false;
    for (int i = 0; i < count(); ++i) {
        auto& row = rows_[static_cast<std::size_t>(i)];
        if (row.rec.path != rec.path)
            continue;
        // Preserve library-managed fields the tag write does not own.
        const int rating = row.rec.rating;
        const int playCount = row.rec.playCount;
        const auto lastPlayed = row.rec.lastPlayedMs;
        const auto added = row.rec.addedMs;
        const auto id = row.rec.id;
        row.rec = rec;
        row.rec.id = id;
        row.rec.rating = rating;
        row.rec.playCount = playCount;
        row.rec.lastPlayedMs = lastPlayed;
        row.rec.addedMs = added;
        const auto idx = index(i);
        emit dataChanged(idx, idx, {TitleRole, SubtitleRole, PathRole, DurationRole, RatingRole});
    }
    // Album/artist rows are SQL groups, not track rows: rebuild them so names, sort order
    // and covers follow a tag edit.
    if (view_ != Songs)
        reload();
    return true;
}

} // namespace cadence
