#include "player_controller.hpp"

#include "cue.hpp"
#include "engine_errors.hpp"
#include "m3u.hpp"
#include "metadata.hpp"
#include "playback_settings.hpp"
#include "session_state.hpp"
#include "smart_playlist.hpp"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>
#include <filesystem>
#include <utility>

#include "logging.hpp"

namespace fs = std::filesystem;

namespace cadence {

namespace {
fs::path dataDbPath() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return fs::path(QDir(dir).filePath(QStringLiteral("library.db")).toStdString());
}
std::string localPath(const QUrl& u) {
    return (u.isLocalFile() ? u.toLocalFile() : u.toString()).toStdString();
}
} // namespace

PlayerController* PlayerController::create(QQmlEngine* qml, QJSEngine*) {
    return new PlayerController(qml); // parented to the QML engine -> destroyed with it
}

PlayerController::PlayerController(QObject* parent)
    : QObject(parent), devices_(engine_, this), queue_(this), library_(dataDbPath(), this), playlists_(this),
      playlistTracks_(this), tags_(this), lyrics_(this), online_(this), radio_(this), podcasts_(this),
      scrobbler_(this), timer_(this), seekTimer_(this), stateSaveTimer_(this), sleepTimer_(this),
      importWatcher_(this), pathWatcher_(this) {
#ifdef CADENCE_ENABLE_TEST_HOOKS
    // 0 Playback, 1 Queue, 2 Library, 3 Playlists, 4 Smart Playlists, 5 Radio, 6 Podcasts, 7 Settings.
    startPage_ = std::clamp(qEnvironmentVariableIntValue("CADENCE_START_PAGE"), 0, 7);
    aboutOnStart_ = qEnvironmentVariableIsSet("CADENCE_SHOW_ABOUT");
    shortcutsOnStart_ = qEnvironmentVariableIsSet("CADENCE_SHOW_SHORTCUTS");
#endif
    loadSettings();
    if (qEnvironmentVariableIsSet("CADENCE_THEME"))
        theme_ = std::clamp(qEnvironmentVariableIntValue("CADENCE_THEME"), 0, 2);
    if (qEnvironmentVariableIsSet("CADENCE_UI_SCALE"))
        uiScale_ = std::clamp(qEnvironmentVariable("CADENCE_UI_SCALE").toDouble(), 0.8, 1.4);
    navigator_.setShuffle(shuffle_, 0);

    refreshPlaylists();
    if (const int pid = qEnvironmentVariableIntValue("CADENCE_OPEN_PLAYLIST"); pid > 0)
        openPlaylist(pid);
    if (const QString scanRoot = qEnvironmentVariable("CADENCE_SCAN_ROOT"); !scanRoot.isEmpty())
        library_.addRoot(QUrl::fromLocalFile(scanRoot));

        // Catch files that were added/removed while the app was closed. Tests and screenshot
        // runs can opt out with CADENCE_NO_AUTO_SCAN.
#ifdef CADENCE_ENABLE_TEST_HOOKS
    const bool skipAutoScan = qEnvironmentVariableIsSet("CADENCE_NO_AUTO_SCAN");
#else
    const bool skipAutoScan = false;
#endif
    if (!skipAutoScan && autoScan_ && !library_.roots().isEmpty())
        library_.rescan();

    restoreQueueState();

    connect(&scrobbler_, &Scrobbler::notify, this, &PlayerController::notify);
    connect(&tags_, &TagEditor::recordWritten, this, &PlayerController::onTagsRecordWritten);
    connect(&tags_, &TagEditor::saveFinished, this, [this](bool ok, int written, const QString&) {
        if (ok)
            emit notify(tr("%1 Titel aktualisiert").arg(written));
    });
    connect(&library_, &LibraryModel::errorOccurred, this, &PlayerController::notify);
    connect(&library_, &LibraryModel::scanFinished, this, [this](int added, int removed) {
        const QString msg =
            removed > 0
                ? tr("Bibliothek aktualisiert: %1 neu oder geändert, %2 entfernt").arg(added).arg(removed)
                : tr("Bibliothek aktualisiert: %1 neu oder geändert").arg(added);
        emit notify(msg);
    });
    // queue edits can change what "next" is -> keep the gapless preload correct
    connect(&queue_, &QAbstractItemModel::rowsInserted, this, &PlayerController::preloadNext);
    connect(&queue_, &QAbstractItemModel::rowsRemoved, this, &PlayerController::preloadNext);
    connect(&queue_, &QAbstractItemModel::rowsMoved, this, &PlayerController::preloadNext);
    connect(&queue_, &QAbstractItemModel::modelReset, this, &PlayerController::preloadNext);
    connect(&queue_, &QueueModel::countChanged, this, &PlayerController::upNextChanged);
    connect(&queue_, &QueueModel::currentIndexChanged, this, &PlayerController::upNextChanged);
    connect(&queue_, &QueueModel::orderChanged, this, &PlayerController::upNextChanged);

    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(16);
    connect(&timer_, &QTimer::timeout, this, &PlayerController::tick);
    timer_.start();

    seekTimer_.setSingleShot(true);
    seekTimer_.setInterval(25);
    connect(&seekTimer_, &QTimer::timeout, this, &PlayerController::applySeek);

    connect(&devices_, &DeviceManager::devicesChanged, this, &PlayerController::devicesChanged);
    connect(&devices_, &DeviceManager::deviceIndexChanged, this, &PlayerController::deviceIndexChanged);
    connect(&devices_, &DeviceManager::notify, this, &PlayerController::notify);

    stateSaveTimer_.setSingleShot(true);
    stateSaveTimer_.setInterval(1200);
    connect(&stateSaveTimer_, &QTimer::timeout, this, [this] {
        saveQueueState();
        saveSettings();
    });
    connect(&queue_, &QueueModel::countChanged, this, &PlayerController::scheduleStateSave);
    connect(&queue_, &QueueModel::currentIndexChanged, this, &PlayerController::scheduleStateSave);
    connect(&queue_, &QueueModel::orderChanged, this, &PlayerController::scheduleStateSave);
    connect(this, &PlayerController::trackChanged, this, &PlayerController::scheduleStateSave);

    connect(&sleepTimer_, &SleepTimer::changed, this, &PlayerController::sleepTimerChanged);
    connect(&sleepTimer_, &SleepTimer::expired, this, [this] {
        stop();
        emit notify(tr("Sleep-Timer: Wiedergabe gestoppt"));
    });

    connect(&pathWatcher_, &QFutureWatcher<std::vector<std::optional<TrackRecord>>>::finished, this,
            &PlayerController::onPathRecordsReady);

    connect(&importWatcher_, &QFutureWatcher<std::vector<TrackRecord>>::finished, this, [this] {
        auto records = importWatcher_.result();
        const int firstRow = queue_.count();
        if (!records.empty()) {
            bulkLoading_ = true;
            queue_.appendBatch(records);
            bulkLoading_ = false;
        }
        const bool playFirst = importPlayFirst_;
        importPlayFirst_ = false;
        if (records.empty()) {
            emit notify(tr("Keine unterstützten Audiodateien gefunden"));
        } else if (playFirst) {
            loadIndex(firstRow, true);
        } else {
            // rowsInserted fired while bulkLoading_ was set, so the gapless preload was skipped.
            preloadNext();
            emit notify(tr("%1 Titel hinzugefügt").arg(static_cast<int>(records.size())));
        }
    });
}

PlayerController::~PlayerController() {
    saveQueueState();
    saveSettings();
}
QString PlayerController::version() const {
    return QStringLiteral(CADENCE_VERSION);
}
QStringList PlayerController::features() const {
    return {
        tr("Gapless-Engine ohne Lücken"),
        tr("FLAC, MP3, WAV, AAC, OGG/Opus, AIFF, WMA, APE, DSD"),
        tr("Schnelle Volltextsuche (FTS5)"),
        tr("Album- & Künstler-Drilldown"),
        tr("Root-Filter und Mehrfachauswahl"),
        tr("Batch-Tags mit Fortschritt"),
        tr("Tag-Schreiben ohne Datenverlust (atomar)"),
        tr("Playlists anlegen & per Drag ordnen"),
        tr("M3U und CUE als Playlist importieren"),
        tr("Warteschlange per Drag umsortieren"),
        tr("Cover aus Tags oder cover.jpg"),
        tr("Online-Metadaten & Cover (MusicBrainz)"),
        tr("Lyrics lokal oder über LRCLIB"),
        tr("Internetradio über Radio-Browser"),
        tr("Podcasts per iTunes-Suche und RSS/Atom"),
        tr("ListenBrainz-Scrobbling (Token im Schlüsselbund)"),
        tr("Scrobbles offline speichern und nachsenden"),
        tr("MPRIS & Media-Tasten"),
        tr("Geräte-Hotplug mit Recovery"),
        tr("Frei belegbare Tastenkürzel"),
        tr("Als Nächstes rechts im Blick"),
        tr("Crossfade mit Equal-Power"),
        tr("10-Band-Equalizer & ReplayGain"),
        tr("Smart Playlists mit Regel-Editor"),
        tr("Queue überlebt den Neustart"),
        tr("Rekursiver Ordner-Watcher"),
        tr("Sleep-Timer, Tray & Benachrichtigungen"),
        tr("Dunkel, Hell und Kontrast"),
        tr("Große Bibliotheken bleiben flüssig"),
        tr("Lokal, ohne Konto & Cloud"),
    };
}
bool PlayerController::withDb(const std::function<void(LibraryDb&)>& fn) {
    LibraryDb* database = db();
    if (!database) {
        emit notify(tr("Playlist-Datenbank nicht verfügbar"));
        return false;
    }
    fn(*database);
    return true;
}

// ---------------------------------------------------------------- polling
void PlayerController::setPathsRating(const QStringList& paths, int rating) {
    rating = std::clamp(rating, 0, 5);
    int changed = 0;
    for (const auto& path : paths) {
        if (path.isEmpty())
            continue;
        if (library_.setRating(path, rating))
            ++changed;
        queue_.setRatingForPath(path.toStdString(), rating);
        if (path == path_)
            currentRating_ = rating;
    }
    if (changed == 0)
        return;
    emit trackChanged();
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
    const QUrl url = folder.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)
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
    // "?t=" is stripped by CoverProvider; it only forces QML to re-request the image.
    coverSource_ = QStringLiteral("image://cover/") + QString::fromUtf8(QUrl::toPercentEncoding(path_)) +
                   QStringLiteral("?t=%1").arg(QDateTime::currentMSecsSinceEpoch());
    emit trackChanged();
}

} // namespace cadence
