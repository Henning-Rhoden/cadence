#include "player_controller.hpp"

#include "metadata.hpp"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>
#include <filesystem>
#include <utility>

#include "logging.hpp"

namespace fs = std::filesystem;

namespace cadence {

namespace {
std::string localPath(const QUrl& u) {
    return (u.isLocalFile() ? u.toLocalFile() : u.toString()).toStdString();
}
} // namespace

// ---------------------------------------------------------------- polling
void PlayerController::setPathsRating(const QStringList& paths, int rating) {
    rating = std::clamp(rating, 0, 5);
    int changed = 0;
    bool touched = false;
    for (const auto& path : paths) {
        if (path.isEmpty())
            continue;
        touched = true;
        if (library_.setRating(path, rating))
            ++changed;
        queue_.setRatingForPath(path.toStdString(), rating);
        if (path == path_)
            currentRating_ = rating;
    }
    if (!touched)
        return;
    emit trackChanged();
    if (changed > 0)
        emit notify(rating > 0 ? tr("Bewertung für %1 Titel: %2 ★").arg(changed).arg(rating)
                               : tr("Bewertung für %1 Titel entfernt").arg(changed));
}

QVariantMap PlayerController::trackInfo(const QString& path) const {
    QVariantMap out;
    const LibraryDb* database = db();
    if (path.isEmpty() || !database)
        return out;
    auto rec = database->trackByPath(path.toStdString());
    if (!rec)
        return out;
    out.insert(QStringLiteral("title"), QString::fromStdString(rec->title));
    out.insert(QStringLiteral("artist"), QString::fromStdString(rec->artist));
    out.insert(QStringLiteral("album"), QString::fromStdString(rec->album));
    out.insert(QStringLiteral("albumArtist"), QString::fromStdString(rec->albumArtist));
    out.insert(QStringLiteral("genre"), QString::fromStdString(rec->genre));
    out.insert(QStringLiteral("year"), rec->year);
    out.insert(QStringLiteral("track"), rec->track);
    out.insert(QStringLiteral("disc"), rec->disc);
    out.insert(QStringLiteral("bitrate"), rec->bitrate);
    out.insert(QStringLiteral("sampleRate"), rec->sampleRate);
    out.insert(QStringLiteral("channels"), rec->channels);
    out.insert(QStringLiteral("format"), QString::fromStdString(rec->format));
    out.insert(QStringLiteral("durationMs"), QVariant::fromValue<qint64>(rec->durationMs));
    out.insert(QStringLiteral("rating"), rec->rating);
    out.insert(QStringLiteral("playCount"), rec->playCount);
    out.insert(QStringLiteral("lastPlayedMs"), QVariant::fromValue<qint64>(rec->lastPlayedMs));
    out.insert(QStringLiteral("comment"), QString::fromStdString(rec->comment));
    out.insert(QStringLiteral("path"), QString::fromStdString(rec->path));
    return out;
}
QVariantList PlayerController::findDuplicates() const {
    QVariantList out;
    const LibraryDb* database = db();
    if (!database)
        return out;
    for (const auto& group : database->duplicateTracks()) {
        if (group.size() < 2)
            continue;
        QVariantMap g;
        g.insert(QStringLiteral("title"), QString::fromStdString(group.front().title));
        g.insert(QStringLiteral("artist"), QString::fromStdString(group.front().artist));
        g.insert(QStringLiteral("count"), static_cast<int>(group.size()));
        QVariantList tracks;
        for (const auto& rec : group) {
            QVariantMap t;
            t.insert(QStringLiteral("path"), QString::fromStdString(rec.path));
            t.insert(QStringLiteral("title"), QString::fromStdString(rec.title));
            t.insert(QStringLiteral("artist"), QString::fromStdString(rec.artist));
            t.insert(QStringLiteral("album"), QString::fromStdString(rec.album));
            t.insert(QStringLiteral("durationMs"), QVariant::fromValue<qint64>(rec.durationMs));
            t.insert(QStringLiteral("bitrate"), rec.bitrate);
            t.insert(QStringLiteral("format"), QString::fromStdString(rec.format));
            std::error_code ec;
            const auto size = fs::file_size(rec.path, ec);
            t.insert(QStringLiteral("sizeBytes"),
                     QVariant::fromValue<qint64>(ec ? 0 : static_cast<qint64>(size)));
            tracks.append(t);
        }
        g.insert(QStringLiteral("tracks"), tracks);
        out.append(g);
    }
    return out;
}

int PlayerController::removeLibraryPaths(const QStringList& paths) {
    const int removed = library_.removePaths(paths);
    if (removed > 0)
        emit notify(removed == 1 ? tr("1 Titel aus der Bibliothek entfernt")
                                 : tr("%1 Titel aus der Bibliothek entfernt").arg(removed));
    return removed;
}

void PlayerController::enqueueStream(const QString& title, const QString& subtitle, const QString& url) {
    const QUrl u(url);
    if (!u.isValid() || (u.scheme() != QLatin1String("http") && u.scheme() != QLatin1String("https")))
        return;
    TrackRecord rec;
    rec.path = url.toStdString();
    rec.title = title.toStdString();
    rec.artist = subtitle.toStdString();
    rec.album = tr("Stream").toStdString();
    queue_.append(rec);
    preloadNext();
    scheduleStateSave();
    emit notify(tr("Stream eingereiht: %1").arg(title));
}

void PlayerController::addFolder(const QUrl& folder) {
    library_.addRoot(folder);
}

void PlayerController::removeLibraryRoot(const QString& folder) {
    if (folder.isEmpty())
        return;
    // QML passes a native path string. Going through QUrl(QString) would treat
    // %, # and ? as URL syntax and fail to match the stored root.
    const QUrl url = folder.startsWith(QLatin1String("file://"), Qt::CaseInsensitive)
                         ? QUrl(folder)
                         : QUrl::fromLocalFile(folder);
    library_.removeRoot(url);
}

void PlayerController::rescanLibrary() {
    library_.rescan();
}

void PlayerController::startImport(std::vector<std::string> paths, bool playFirst) {
    if (importWatcher_.isRunning()) {
        emit notify(tr("Ein Import läuft bereits – bitte kurz warten"));
        return;
    }
    if (paths.empty())
        return;
    importPlayFirst_ = playFirst;
    importWatcher_.setFuture(QtConcurrent::run([paths = std::move(paths)] {
        std::vector<TrackRecord> out;
        out.reserve(paths.size());
        for (const auto& p : paths)
            if (auto rec = readTrackRecord(p))
                out.push_back(std::move(*rec));
        return out;
    }));
}

void PlayerController::addPaths(const std::vector<fs::path>& paths, bool playFirst) {
    std::vector<std::string> supported;
    supported.reserve(paths.size());
    for (const auto& p : paths)
        if (isSupportedAudioFile(p))
            supported.push_back(p.string());
    startImport(std::move(supported), playFirst);
}

void PlayerController::openFiles(const QList<QUrl>& files) {
    std::vector<fs::path> paths;
    paths.reserve(static_cast<std::size_t>(files.size()));
    bool addedFolder = false;
    for (const auto& u : files) {
        if (!u.isLocalFile()) {
            emit notify(tr("Nur lokale Dateien und Ordner werden unterstützt"));
            continue;
        }
        if (QFileInfo(u.toLocalFile()).isDir()) {
            library_.addRoot(u);
            addedFolder = true;
            continue;
        }
        paths.emplace_back(localPath(u));
    }
    if (!paths.empty())
        addPaths(paths, true);
    else if (addedFolder)
        emit notify(tr("Ordner wird eingelesen"));
}
int PlayerController::trackRating() const {
    return currentRating_;
}

void PlayerController::setTrackRating(int rating) {
    if (path_.isEmpty())
        return;
    setPathRating(path_, rating);
}

void PlayerController::setPathRating(const QString& path, int rating) {
    rating = std::clamp(rating, 0, 5);
    library_.setRating(path, rating);
    queue_.setRatingForPath(path.toStdString(), rating);
    if (path == path_)
        currentRating_ = rating;
    emit trackChanged();
    emit notify(rating > 0 ? tr("Bewertung: %1 ★").arg(rating) : tr("Bewertung entfernt"));
}

void PlayerController::revealInFolder(const QString& path) {
    const QFileInfo info(path);
    const QDir dir = info.absoluteDir();
    if (dir.exists())
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir.absolutePath()));
}

void PlayerController::onTagsRecordWritten(const TrackRecord& rec) {
    // Every cover URL carries this counter, so rows re-request images after a tag write.
    ++coverVersion_;
    emit coverVersionChanged();
    // Library model owns the UI-thread DB connection: writes the row and refreshes loaded rows.
    library_.updateTags(rec);
    // Queue and the open playlist cache their own TrackRecord copies.
    queue_.updateTagsForPath(rec);
    playlistTracks_.updateTagsForPath(rec);
    // Currently playing track: refresh title/artist/album/cover binding.
    if (path_ != QString::fromStdString(rec.path))
        return;
    title_ = QString::fromStdString(rec.title);
    artist_ = QString::fromStdString(rec.artist);
    album_ = QString::fromStdString(rec.album);
    currentRating_ = rec.rating;
    // "?t=" is stripped by CoverProvider; it only forces QML to re-request the image.
    coverSource_ = QStringLiteral("image://cover/") + QString::fromUtf8(QUrl::toPercentEncoding(path_)) +
                   QStringLiteral("?t=%1").arg(QDateTime::currentMSecsSinceEpoch());
    emit trackChanged();
}

} // namespace cadence
