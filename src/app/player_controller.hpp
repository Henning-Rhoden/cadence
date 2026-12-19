#pragma once
#include "audio_engine.hpp"
#include "device_manager.hpp"
#include "library_model.hpp"
#include "lyrics_controller.hpp"
#include "online_metadata.hpp"
#include "playlist_model.hpp"
#include "podcast_controller.hpp"
#include "queue_model.hpp"
#include "queue_navigator.hpp"
#include "radio_controller.hpp"
#include "scrobbler.hpp"
#include "sleep_timer.hpp"
#include "tag_editor.hpp"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

class QQmlEngine;
class QJSEngine;

namespace cadence {

/// UI-facing facade (QML singleton "Player"). Owns the engine, queue, library and playlists.
/// The audio thread is never touched directly: commands go out via the engine's lock-free queue,
/// state comes back as a snapshot polled by a timer.
class PlayerController : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Player)
    QML_SINGLETON

    Q_PROPERTY(int state READ state NOTIFY stateChanged) // 0 stopped, 1 playing, 2 paused
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool hasTrack READ hasTrack NOTIFY trackChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY positionChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(qreal level READ level NOTIFY levelChanged)
    // 32 smoothed bands (0..1) for the Now Playing visualizer.
    Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY spectrumChanged)
    Q_PROPERTY(int replayGainMode READ replayGainMode WRITE setReplayGainMode NOTIFY replayGainChanged)
    // 0 = off, 1 = track, 2 = album
    Q_PROPERTY(
        qreal replayGainPreamp READ replayGainPreamp WRITE setReplayGainPreamp NOTIFY replayGainChanged)
    Q_PROPERTY(qreal appliedReplayGainDb READ appliedReplayGainDb NOTIFY replayGainChanged)
    Q_PROPERTY(bool eqEnabled READ eqEnabled WRITE setEqEnabled NOTIFY eqChanged)
    Q_PROPERTY(qreal eqPreamp READ eqPreamp WRITE setEqPreamp NOTIFY eqChanged)
    Q_PROPERTY(QStringList eqPresets READ eqPresets NOTIFY eqChanged)
    // Name of the preset whose curve is currently applied; empty after a manual band change.
    Q_PROPERTY(QString eqPreset READ eqPreset NOTIFY eqChanged)
    Q_PROPERTY(int trackRating READ trackRating WRITE setTrackRating NOTIFY trackChanged)
    Q_PROPERTY(bool crossfadeEnabled READ crossfadeEnabled WRITE setCrossfadeEnabled NOTIFY crossfadeChanged)
    Q_PROPERTY(qreal crossfadeSeconds READ crossfadeSeconds WRITE setCrossfadeSeconds NOTIFY crossfadeChanged)
    Q_PROPERTY(QString title READ title NOTIFY trackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY trackChanged)
    Q_PROPERTY(QString album READ album NOTIFY trackChanged)
    Q_PROPERTY(QString path READ path NOTIFY trackChanged)
    Q_PROPERTY(QString coverSource READ coverSource NOTIFY trackChanged)
    // Bumped after every tag write so list/queue covers re-request their image.
    Q_PROPERTY(int coverVersion READ coverVersion NOTIFY coverVersionChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(
        int repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged) // 0 off, 1 all, 2 one
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int deviceIndex READ deviceIndex WRITE setDeviceIndex NOTIFY deviceIndexChanged)
    Q_PROPERTY(QObject* queue READ queueObject CONSTANT)
    Q_PROPERTY(QVariantList upNext READ upNext NOTIFY upNextChanged)
    Q_PROPERTY(QObject* library READ libraryObject CONSTANT)
    Q_PROPERTY(QObject* playlists READ playlistsObject CONSTANT)
    Q_PROPERTY(QObject* playlistTracks READ playlistTracksObject CONSTANT)
    /// Async tag loading/writing (QML: Player.tags).
    Q_PROPERTY(QObject* tags READ tagsObject CONSTANT)
    Q_PROPERTY(QObject* lyrics READ lyricsObject CONSTANT)
    Q_PROPERTY(QObject* online READ onlineObject CONSTANT)
    Q_PROPERTY(QObject* radio READ radioObject CONSTANT)
    Q_PROPERTY(QObject* podcasts READ podcastsObject CONSTANT)
    Q_PROPERTY(QObject* scrobbler READ scrobblerObject CONSTANT)
    Q_PROPERTY(qint64 currentPlaylistId READ currentPlaylistId NOTIFY currentPlaylistChanged)
    Q_PROPERTY(int sleepMinutes READ sleepMinutes WRITE setSleepMinutes NOTIFY sleepTimerChanged)
    Q_PROPERTY(int sleepRemainingSeconds READ sleepRemainingSeconds NOTIFY sleepTimerChanged)
    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY appearanceChanged)
    Q_PROPERTY(int appIcon READ appIcon WRITE setAppIcon NOTIFY appIconChanged)
    Q_PROPERTY(QString appIconSource READ appIconSource NOTIFY appIconChanged)
    Q_PROPERTY(QStringList appIconSources READ appIconSources CONSTANT)
    Q_PROPERTY(qreal uiScale READ uiScale WRITE setUiScale NOTIFY appearanceChanged)
    Q_PROPERTY(bool autoScan READ autoScan WRITE setAutoScan NOTIFY settingsChanged)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY settingsChanged)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY
                   settingsChanged)
    Q_PROPERTY(bool trayAvailable READ trayAvailable WRITE setTrayAvailable NOTIFY settingsChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool mprisAvailable READ mprisAvailable CONSTANT)
    Q_PROPERTY(QStringList features READ features CONSTANT)
    Q_PROPERTY(int startPage READ startPage CONSTANT)        // CADENCE_START_PAGE (0–7) for smoke tests
    Q_PROPERTY(bool hasStartPage READ hasStartPage CONSTANT) // CADENCE_START_PAGE was set (even to 0)
    Q_PROPERTY(bool aboutOnStart READ aboutOnStart CONSTANT) // CADENCE_SHOW_ABOUT for docs screenshots
    Q_PROPERTY(bool shortcutsOnStart READ shortcutsOnStart CONSTANT) // CADENCE_SHOW_SHORTCUTS

  public:
    explicit PlayerController(QObject* parent = nullptr);
    ~PlayerController() override;
    static PlayerController* create(QQmlEngine* qml, QJSEngine*);

    int state() const { return static_cast<int>(snap_.state); }
    bool playing() const { return snap_.state == PlayState::Playing; }
    bool hasTrack() const { return currentUid_ != 0; }
    qint64 positionMs() const { return snap_.positionMs; }
    qint64 durationMs() const { return snap_.durationMs > 0 ? snap_.durationMs : fallbackDuration_; }
    qreal progress() const { return durationMs() > 0 ? qreal(snap_.positionMs) / qreal(durationMs()) : 0.0; }
    qreal volume() const { return volume_; }
    void setVolume(qreal v);
    bool muted() const { return muted_; }
    void setMuted(bool m);
    qreal level() const { return level_; }
    QVariantList spectrum() const { return spectrum_; }
    int replayGainMode() const { return rgMode_; }
    void setReplayGainMode(int mode);
    qreal replayGainPreamp() const { return rgPreamp_; }
    void setReplayGainPreamp(qreal db);
    qreal appliedReplayGainDb() const { return appliedRgDb_; }
    bool eqEnabled() const { return eqEnabled_; }
    void setEqEnabled(bool on);
    qreal eqPreamp() const { return eqPreamp_; }
    void setEqPreamp(qreal db);
    QStringList eqPresets() const;
    QString eqPreset() const { return eqPreset_; }
    Q_INVOKABLE qreal eqBand(int band) const;
    Q_INVOKABLE void setEqBand(int band, qreal db);
    Q_INVOKABLE void applyEqPreset(const QString& name);
    Q_INVOKABLE void resetEq();
    /// Saves the current curve as a named custom preset (overwrites a preset with the same name).
    Q_INVOKABLE bool saveEqPreset(const QString& name);
    Q_INVOKABLE void deleteEqPreset(const QString& name);
    Q_INVOKABLE bool isCustomEqPreset(const QString& name) const;
    QString title() const { return title_; }
    QString artist() const { return artist_; }
    QString album() const { return album_; }
    QString path() const { return path_; }
    QString coverSource() const { return coverSource_; }
    int coverVersion() const { return coverVersion_; }
    bool shuffle() const { return shuffle_; }
    void setShuffle(bool s);
    int repeatMode() const { return repeat_; }
    void setRepeatMode(int m);
    QStringList devices() const { return devices_.devices(); }
    int deviceIndex() const { return devices_.deviceIndex(); }
    void setDeviceIndex(int i) { devices_.setDeviceIndex(i); }
    QObject* queueObject() { return &queue_; }
    [[nodiscard]] QVariantList upNext() const;
    QObject* libraryObject() { return &library_; }
    QObject* playlistsObject() { return &playlists_; }
    QObject* playlistTracksObject() { return &playlistTracks_; }
    QObject* tagsObject() { return &tags_; }
    QObject* lyricsObject() { return &lyrics_; }
    QObject* onlineObject() { return &online_; }
    QObject* radioObject() { return &radio_; }
    QObject* podcastsObject() { return &podcasts_; }
    QObject* scrobblerObject() { return &scrobbler_; }
    qint64 currentPlaylistId() const { return playlistId_; }
    /// Opens the folder that contains `path` in the desktop file manager (proper URL encoding).
    Q_INVOKABLE void revealInFolder(const QString& path);
    QString version() const;
    bool mprisAvailable() const;
    QStringList features() const;
    int startPage() const { return startPage_; }
    bool hasStartPage() const { return startPageSet_; }
    bool aboutOnStart() const { return aboutOnStart_; }
    bool shortcutsOnStart() const { return shortcutsOnStart_; }
    int sleepMinutes() const { return sleepTimer_.minutes(); }
    void setSleepMinutes(int minutes);
    int sleepRemainingSeconds() const { return sleepTimer_.remainingSeconds(); }
    int theme() const { return theme_; }
    void setTheme(int theme);
    int appIcon() const { return appIcon_; }
    void setAppIcon(int icon);
    QString appIconSource() const;
    QStringList appIconSources() const;
    qreal uiScale() const { return uiScale_; }
    void setUiScale(qreal scale);
    bool autoScan() const { return autoScan_; }
    void setAutoScan(bool on);
    bool closeToTray() const { return closeToTray_; }
    void setCloseToTray(bool on);
    bool notificationsEnabled() const { return notifications_; }
    void setNotificationsEnabled(bool on);
    bool trayAvailable() const { return trayAvailable_; }
    void setTrayAvailable(bool on);
    QueueModel& queue() { return queue_; }
    [[nodiscard]] TrackUid currentUid() const { return currentUid_; }

    // ---- transport ----
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seekFraction(qreal f);
    Q_INVOKABLE void seekMs(qint64 ms);
    Q_INVOKABLE void toggleMute() { setMuted(!muted_); }
    Q_INVOKABLE void cycleRepeat() { setRepeatMode((repeat_ + 1) % 3); }
    Q_INVOKABLE void refreshDevices() { devices_.refresh(); }

    // ---- queue / library ----
    Q_INVOKABLE void playQueueIndex(int row);
    Q_INVOKABLE void playLibraryRow(int row); // replaces queue with the filtered library, starts at row
    Q_INVOKABLE void playLibraryFolder(const QString& folder);
    Q_INVOKABLE void enqueueLibraryRow(int row);
    Q_INVOKABLE void enqueueAllLibrary();
    Q_INVOKABLE void enqueuePaths(const QStringList& paths);
    Q_INVOKABLE void playNextPath(const QString& path);
    Q_INVOKABLE void setPathsRating(const QStringList& paths, int rating);
    Q_INVOKABLE QVariantMap trackInfo(const QString& path) const;
    /// Groups of tracks that share title and artist (for the duplicate dialog).
    Q_INVOKABLE QVariantList findDuplicates() const;
    /// Removes library rows for the given paths. The files on disk are never touched.
    Q_INVOKABLE int removeLibraryPaths(const QStringList& paths);
    /// Resumable stream (podcast episode): progress is stored per URL.
    Q_INVOKABLE void playStream(const QString& title, const QString& subtitle, const QString& url);
    /// Live radio stream: no podcast progress, no resume, not restored on the next start.
    Q_INVOKABLE void playRadioStream(const QString& title, const QString& subtitle, const QString& url);
    Q_INVOKABLE void enqueueStream(const QString& title, const QString& subtitle, const QString& url);
    Q_INVOKABLE void addFolder(const QUrl& folder);
    Q_INVOKABLE void removeLibraryRoot(const QString& folder);
    Q_INVOKABLE void rescanLibrary();
    Q_INVOKABLE void openFiles(const QList<QUrl>& files);
    Q_INVOKABLE void importPlaylist(const QUrl& file);
    Q_INVOKABLE bool exportQueue(const QUrl& file);
    Q_INVOKABLE bool exportPlaylist(qint64 id, const QUrl& file);
    Q_INVOKABLE void duplicatePlaylist(qint64 id);
    Q_INVOKABLE void removeQueueRow(int row);
    Q_INVOKABLE void clearQueue();
    Q_INVOKABLE static QString formatTime(qint64 ms);

    // ---- playlists ----
    Q_INVOKABLE QString playlistName(qint64 id) const;
    Q_INVOKABLE qint64 createPlaylist(const QString& name);
    Q_INVOKABLE void renamePlaylist(qint64 id, const QString& name);
    Q_INVOKABLE void deletePlaylist(qint64 id);
    Q_INVOKABLE void openPlaylist(qint64 id);
    Q_INVOKABLE void playPlaylist(qint64 id);
    Q_INVOKABLE void playPlaylistRow(qint64 id, int row);
    Q_INVOKABLE void playPlaylistPath(qint64 id, const QString& path);
    Q_INVOKABLE void enqueuePlaylist(qint64 id);
    Q_INVOKABLE void saveQueueAsPlaylist(const QString& name);
    Q_INVOKABLE void removePlaylistItem(qint64 id, int row);
    Q_INVOKABLE void movePlaylistItem(qint64 id, int from, int to);
    Q_INVOKABLE void addLibraryRowToPlaylist(int row, qint64 id);
    Q_INVOKABLE void addQueueRowToPlaylist(int row, qint64 id);
    Q_INVOKABLE void addPathsToPlaylist(const QStringList& paths, qint64 id);
    Q_INVOKABLE qint64 createPlaylistAndAdd(const QString& name, const QStringList& paths);

    // ---- smart playlists ----
    Q_INVOKABLE QVariantList smartPlaylists() const;
    Q_INVOKABLE qint64 createSmartPlaylist(const QString& name, const QString& rulesJson, int limit = 0,
                                           const QString& sortField = QStringLiteral("title"),
                                           bool sortDesc = false);
    Q_INVOKABLE bool updateSmartPlaylist(qint64 id, const QString& name, const QString& rulesJson, int limit,
                                         const QString& sortField, bool sortDesc);
    Q_INVOKABLE bool deleteSmartPlaylist(qint64 id);
    Q_INVOKABLE void playSmartPlaylist(qint64 id);
    Q_INVOKABLE void enqueueSmartPlaylist(qint64 id);
    Q_INVOKABLE QString smartPlaylistTemplate(const QString& key) const;
    Q_INVOKABLE QVariantMap smartPlaylistInfo(qint64 id) const;
    Q_INVOKABLE bool exportSmartPlaylist(qint64 id, const QUrl& file);
    Q_INVOKABLE bool exportSmartPlaylists(const QUrl& file);
    Q_INVOKABLE int importSmartPlaylists(const QUrl& file);
    Q_INVOKABLE int trackRating() const;
    Q_INVOKABLE void setTrackRating(int rating);
    /// Whether MPRIS/next actually has a target under the current repeat/shuffle mode.
    Q_INVOKABLE bool canGoNext() const;
    Q_INVOKABLE bool canGoPrevious() const;
    Q_INVOKABLE void setPathRating(const QString& path, int rating);

    bool crossfadeEnabled() const { return crossfadeEnabled_; }
    void setCrossfadeEnabled(bool on);
    qreal crossfadeSeconds() const { return crossfadeSeconds_; }
    void setCrossfadeSeconds(qreal sec);

  signals:
    void stateChanged();
    void trackChanged();
    void coverVersionChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void levelChanged();
    void spectrumChanged();
    void replayGainChanged();
    void eqChanged();
    void crossfadeChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void devicesChanged();
    void deviceIndexChanged();
    void currentPlaylistChanged();
    void upNextChanged();
    void smartPlaylistsChanged();
    void sleepTimerChanged();
    void appearanceChanged();
    void appIconChanged();
    void settingsChanged();
    void notify(const QString& message); // toast in the UI
    void seeked(qint64 positionUs);      // for MPRIS

  private slots:
    void tick();
    void applySeek();

  private:
    void loadIndex(int row, bool autoplay, bool recordHistory = true, qint64 startMs = 0);
    void onTrackAdvanced(TrackUid uid);
    void onQueueEnded();
    void updateMetaFor(const TrackRecord* rec);
    /// Writes the playback position of a podcast/stream URL into the podcast progress store.
    void updatePodcastProgress(bool finalize);
    /// Builds a queue record for a stream URL; returns false when the URL is not http(s).
    bool makeStreamRecord(const QString& title, const QString& subtitle, const QString& url, bool live,
                          TrackRecord& out) const;
    /// Shared implementation of playStream/playRadioStream (live = radio, no resume).
    void startStream(const QString& title, const QString& subtitle, const QString& url, bool live);
    const TrackRecord* currentRecord() const;
    bool currentIsLiveStream() const;
    /// Called when the engine drops a live stream: retries up to kStreamRetries times.
    void handleLiveStreamLost();
    void reconnectLiveStream();
    void finalizeCurrent();
    void loadCustomEqPresets();
    void saveCustomEqPresets() const;
    void applyReplayGainFrom(const TrackRecord* rec);
    void preloadNext();
    int computeNext();
    /// Queue contents, order or current row changed: rewrite the stored queue on the next tick.
    void scheduleStateSave();
    /// Only PlaybackSettings values changed: skip the queue serialization.
    void scheduleSettingsSave();
    /// Periodic position save while playing: touch only `queue/positionMs`.
    void schedulePositionSave();
    std::vector<TrackRecord> recordsForPaths(const QStringList& paths) const;
    void handleEvents();
    /// Loads every playback/appearance value from QSettings (keys live in PlaybackSettings).
    void loadSettings();
    /// Reads tags for dropped paths off the UI thread, then enqueues or queues them.
    void requestPaths(const QStringList& paths, bool playNext);
    void processNextPathRequest();
    /// Slot for the finished tag read started by processNextPathRequest().
    void onPathRecordsReady();
    /// A pending library playback request (row / folder / enqueue all).
    enum class LibraryPlayAction : std::uint8_t { PlayRow, PlayFolder, Enqueue };
    struct LibraryPlayRequest {
        LibraryPlayAction action = LibraryPlayAction::PlayRow;
        std::string startPath;
    };
    /// Runs the current library query off the UI thread, then plays or enqueues the result.
    void requestLibraryPlay(LibraryPlayAction action, std::string startPath);
    void launchLibraryPlay();
    void applyLibraryPlay(const std::vector<TrackRecord>& rows, const LibraryPlayRequest& request);
    void addPaths(const std::vector<std::filesystem::path>& paths, bool playFirst);
    void startImport(std::vector<std::string> paths, bool playFirst);
    void refreshPlaylists();
    void saveSettings() const;
    /// Writes the queue, the current row and the playback position to QSettings.
    void saveQueueState() const;
    /// Writes only the playback position to QSettings.
    void saveQueuePosition() const;
    /// Restores that state on the next start; pauses at the saved position instead of autoplaying.
    void restoreQueueState();
    LibraryDb* db() { return library_.db(); }
    const LibraryDb* db() const { return library_.db(); }
    bool withDb(const std::function<void(LibraryDb&)>& fn);
    /// Records a play if the current track has been heard for ≥ 50 % of its duration.
    void maybeRecordPlay();
    /// Applies a freshly read TrackRecord after a tag write (DB, models, queue, now playing).
    void onTagsRecordWritten(const TrackRecord& rec);

    AudioEngine engine_;
    DeviceManager devices_;
    QueueModel queue_;
    LibraryModel library_;
    PlaylistModel playlists_;
    PlaylistTracksModel playlistTracks_;
    TagEditor tags_;
    LyricsController lyrics_;
    OnlineMetadata online_;
    RadioController radio_;
    PodcastController podcasts_;
    Scrobbler scrobbler_;
    QueueNavigator navigator_;
    QTimer timer_;
    QTimer seekTimer_;
    QTimer stateSaveTimer_;
    QTimer streamReconnectTimer_;
    QElapsedTimer streamStableTimer_;
    int streamReconnectAttempts_ = 0;
    bool stateSaveQueued_ = false;
    bool settingsSaveQueued_ = false;
    bool positionSaveQueued_ = false;
    SleepTimer sleepTimer_;
    QFutureWatcher<std::vector<TrackRecord>> importWatcher_;
    QFutureWatcher<std::vector<std::optional<TrackRecord>>> pathWatcher_;
    QFutureWatcher<std::vector<TrackRecord>> libraryPlayWatcher_;
    /// The request whose query is running, and the newest request that arrived meanwhile.
    LibraryPlayRequest libraryPlayRequest_;
    std::optional<LibraryPlayRequest> pendingLibraryPlay_;
    bool libraryPlayActive_ = false;
    /// Requests that arrived while a tag read was running, in order.
    std::vector<std::pair<QStringList, bool>> pendingPathRequests_;
    bool pathRequestPlayNext_ = false;

    Snapshot snap_;
    TrackUid currentUid_ = 0;
    TrackUid expectUid_ = 0;      // a load was issued; ignore stale snapshots until the engine confirms it
    bool restorePending_ = false; // the pending load is a paused session restore, never autoplay
    QElapsedTimer expectTimer_;
    int nextRow_ = -1;
    qint64 fallbackDuration_ = 0;
    int currentRating_ = 0;
    bool playCounted_ = false;
    bool playCountAttempted_ = false;

    qreal volume_ = 0.8;
    bool muted_ = false;
    qreal level_ = 0;
    QVariantList spectrum_;
    std::array<float, kSpectrumBands> spectrumPrev_{};
    int rgMode_ = 2; // Album by default
    qreal rgPreamp_ = 0.0;
    qreal appliedRgDb_ = 0.0;
    bool eqEnabled_ = false;
    bool crossfadeEnabled_ = false;
    qreal crossfadeSeconds_ = 3.0;
    qreal eqPreamp_ = 0.0;
    std::array<float, 10> eqBands_{};
    QString eqPreset_;
    struct CustomEqPreset {
        QString name;
        qreal preamp = 0.0;
        std::array<qreal, 10> bands{};
    };
    std::vector<CustomEqPreset> customEqPresets_;
    QString title_, artist_, album_, path_, coverSource_;
    int coverVersion_ = 0;
    bool shuffle_ = false;
    int repeat_ = 0;
    int startPage_ = 0;
    bool startPageSet_ = false;
    bool aboutOnStart_ = false;
    bool shortcutsOnStart_ = false;
    int theme_ = 0;
    int appIcon_ = 0;
    qreal uiScale_ = 1.0;
    bool autoScan_ = true;
    bool closeToTray_ = false;
    bool notifications_ = true;
    bool trayAvailable_ = false;
    qint64 playlistId_ = 0;
    qint64 pendingSeekMs_ = 0;
    bool seekPending_ = false;
    bool bulkLoading_ = false;
    bool importPlayFirst_ = false;
    QElapsedTimer seekGuard_;
    /// Last 5-second bucket written to the podcast progress store for the current stream.
    qint64 podcastBucket_ = -1;
    /// Live streams retry this many times before stopping; a stable playback resets the count.
    static constexpr int kStreamRetries = 3;
    static constexpr int kStreamRetryDelayMs = 2000;
    static constexpr int kStreamStableMs = 10000;
};

} // namespace cadence
