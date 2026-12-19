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
} // namespace

PlayerController* PlayerController::create(QQmlEngine* qml, QJSEngine*) {
    return new PlayerController(qml); // parented to the QML engine -> destroyed with it
}

PlayerController::PlayerController(QObject* parent)
    : QObject(parent), devices_(engine_, this), queue_(this), library_(dataDbPath(), this), playlists_(this),
      playlistTracks_(this), tags_(this), lyrics_(this), online_(this), radio_(this), podcasts_(this),
      scrobbler_(this), timer_(this), seekTimer_(this), stateSaveTimer_(this), sleepTimer_(this),
      importWatcher_(this), pathWatcher_(this), libraryPlayWatcher_(this) {
#ifdef CADENCE_ENABLE_TEST_HOOKS
    // 0 Playback, 1 Queue, 2 Library, 3 Playlists, 4 Smart Playlists, 5 Radio, 6 Podcasts, 7 Settings.
    startPageSet_ = qEnvironmentVariableIsSet("CADENCE_START_PAGE");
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
    bool scanRootAdded = false;
    if (const QString scanRoot = qEnvironmentVariable("CADENCE_SCAN_ROOT"); !scanRoot.isEmpty()) {
        library_.addRoot(QUrl::fromLocalFile(scanRoot));
        scanRootAdded = true;
    }

    // Catch files that were added/removed while the app was closed. Tests and screenshot
    // runs can opt out with CADENCE_NO_AUTO_SCAN.
#ifdef CADENCE_ENABLE_TEST_HOOKS
    const bool skipAutoScan = qEnvironmentVariableIsSet("CADENCE_NO_AUTO_SCAN");
#else
    const bool skipAutoScan = false;
#endif
    // addRoot() already starts a full scan of that root; a rescan right after would stop it and
    // walk the same tree twice.
    if (!scanRootAdded && !skipAutoScan && autoScan_ && !library_.roots().isEmpty())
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

    streamReconnectTimer_.setSingleShot(true);
    connect(&streamReconnectTimer_, &QTimer::timeout, this, &PlayerController::reconnectLiveStream);

    connect(&devices_, &DeviceManager::devicesChanged, this, &PlayerController::devicesChanged);
    connect(&devices_, &DeviceManager::deviceIndexChanged, this, &PlayerController::deviceIndexChanged);
    connect(&devices_, &DeviceManager::notify, this, &PlayerController::notify);

    stateSaveTimer_.setSingleShot(true);
    stateSaveTimer_.setInterval(1200);
    connect(&stateSaveTimer_, &QTimer::timeout, this, [this] {
        if (stateSaveQueued_)
            saveQueueState();
        else if (positionSaveQueued_)
            saveQueuePosition();
        if (stateSaveQueued_ || settingsSaveQueued_ || positionSaveQueued_)
            saveSettings();
        stateSaveQueued_ = false;
        settingsSaveQueued_ = false;
        positionSaveQueued_ = false;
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

    connect(&libraryPlayWatcher_, &QFutureWatcher<std::vector<TrackRecord>>::finished, this, [this] {
        libraryPlayActive_ = false;
        auto rows = libraryPlayWatcher_.result();
        if (pendingLibraryPlay_) {
            // A newer click arrived while this query ran; drop this result and run the new one.
            launchLibraryPlay();
            return;
        }
        applyLibraryPlay(rows, libraryPlayRequest_);
    });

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
bool PlayerController::mprisAvailable() const {
#ifdef CADENCE_HAS_MPRIS
    return true;
#else
    return false;
#endif
}
QStringList PlayerController::features() const {
    return {
        tr("Gapless-Engine ohne Lücken"),
        tr("FLAC, MP3, WAV, AAC, OGG/Opus, AIFF, WMA, APE, DSD"),
        tr("Schnelle Volltextsuche (FTS5)"),
        tr("Album- & Künstler-Drilldown"),
        tr("Ordneransicht mit Unterordnern und Ordner-Wiedergabe"),
        tr("Dubletten-Suche ohne Dateiänderung"),
        tr("Root-Filter und Mehrfachauswahl"),
        tr("Batch-Tags mit Fortschritt"),
        tr("Tag-Schreiben ohne Datenverlust (atomar)"),
        tr("Playlists anlegen & per Drag ordnen"),
        tr("M3U und CUE als Playlist importieren"),
        tr("Warteschlange per Drag umsortieren"),
        tr("Cover aus Tags oder cover.jpg"),
        tr("Online-Metadaten & Cover (MusicBrainz)"),
        tr("Lyrics lokal oder über LRCLIB"),
        tr("Internetradio (Name, Genre, Land) mit Favoriten"),
        tr("Podcasts per iTunes-Suche (mit Covern) und RSS/Atom"),
        tr("ListenBrainz-Scrobbling (Token im Schlüsselbund, sonst QSettings)"),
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
        tr("Dunkel, Hell und Kontrast, mitwachsende Sidebar"),
        tr("Große Bibliotheken bleiben flüssig"),
        tr("Bibliotheks-Wiedergabe lädt im Hintergrund"),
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

} // namespace cadence
