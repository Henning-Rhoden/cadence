#include "player_controller.hpp"

#include "cue.hpp"
#include "m3u.hpp"
#include "metadata.hpp"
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
    : QObject(parent), queue_(this), library_(dataDbPath(), this), playlists_(this), playlistTracks_(this),
      tags_(this), lyrics_(this), online_(this), radio_(this), podcasts_(this), scrobbler_(this),
      timer_(this), seekTimer_(this), deviceTimer_(this), stateSaveTimer_(this), sleepTimer_(this),
      importWatcher_(this) {
    // 0 Playback, 1 Queue, 2 Library, 3 Playlists, 4 Smart Playlists.
    startPage_ = std::clamp(qEnvironmentVariableIntValue("CADENCE_START_PAGE"), 0, 7);
    aboutOnStart_ = qEnvironmentVariableIsSet("CADENCE_SHOW_ABOUT");
    QSettings s;
    volume_ = s.value("audio/volume", 0.8).toDouble();
    muted_ = s.value("audio/muted", false).toBool();
    rgMode_ = std::clamp(s.value("audio/replayGainMode", 2).toInt(), 0, 2);
    rgPreamp_ = s.value("audio/replayGainPreamp", 0.0).toDouble();
    eqEnabled_ = s.value("audio/eqEnabled", false).toBool();
    eqPreamp_ = s.value("audio/eqPreamp", 0.0).toDouble();
    for (int i = 0; i < 10; ++i)
        eqBands_[static_cast<std::size_t>(i)] =
            static_cast<float>(s.value(QStringLiteral("audio/eqBand%1").arg(i), 0.0).toDouble());
    shuffle_ = s.value("queue/shuffle", false).toBool();
    repeat_ = s.value("queue/repeat", 0).toInt();
    theme_ = std::clamp(s.value("appearance/theme", 0).toInt(), 0, 2);
    uiScale_ = std::clamp(s.value("appearance/scale", 1.0).toDouble(), 0.8, 1.4);
    if (qEnvironmentVariableIsSet("CADENCE_THEME"))
        theme_ = std::clamp(qEnvironmentVariableIntValue("CADENCE_THEME"), 0, 2);
    if (qEnvironmentVariableIsSet("CADENCE_UI_SCALE"))
        uiScale_ = std::clamp(qEnvironmentVariable("CADENCE_UI_SCALE").toDouble(), 0.8, 1.4);
    autoScan_ = s.value("library/autoScan", true).toBool();
    closeToTray_ = s.value("window/closeToTray", false).toBool();
    notifications_ = s.value("window/notifications", true).toBool();
    engine_.setVolume(static_cast<float>(volume_));
    engine_.setMuted(muted_);
    engine_.setReplayGainMode(static_cast<ReplayGainMode>(rgMode_));
    engine_.setReplayGainPreamp(static_cast<float>(rgPreamp_));
    engine_.setEqEnabled(eqEnabled_);
    crossfadeEnabled_ = s.value("audio/crossfadeEnabled", false).toBool();
    crossfadeSeconds_ = std::clamp(s.value("audio/crossfadeSeconds", 3.0).toDouble(), 0.5, 6.0);
    engine_.setCrossfadeMs(crossfadeEnabled_ ? static_cast<int>(crossfadeSeconds_ * 1000.0) : 0);
    {
        std::array<float, 11> g{};
        g[0] = static_cast<float>(eqPreamp_);
        for (int i = 0; i < 10; ++i)
            g[static_cast<std::size_t>(i + 1)] = eqBands_[static_cast<std::size_t>(i)];
        engine_.setEqGains(g);
    }
    navigator_.setShuffle(shuffle_, 0);

    auto db = LibraryDb::open(dataDbPath());
    if (db)
        playlistDb_.emplace(std::move(*db));
    else
        emit notify(tr("Playlist-Datenbank nicht verfügbar: %1").arg(QString::fromStdString(db.error())));
    refreshPlaylists();
    if (const int pid = qEnvironmentVariableIntValue("CADENCE_OPEN_PLAYLIST"); pid > 0)
        openPlaylist(pid);
    if (const QString scanRoot = qEnvironmentVariable("CADENCE_SCAN_ROOT"); !scanRoot.isEmpty())
        library_.addRoot(QUrl::fromLocalFile(scanRoot));

    // Catch files that were added/removed while the app was closed. Tests and screenshot
    // runs can opt out with CADENCE_NO_AUTO_SCAN.
    if (!qEnvironmentVariableIsSet("CADENCE_NO_AUTO_SCAN") && autoScan_ && !library_.roots().isEmpty())
        library_.rescan();

    syncDevices();
    restoreQueueState();

    connect(&scrobbler_, &Scrobbler::notify, this, &PlayerController::notify);
    connect(&tags_, &TagEditor::recordWritten, this, &PlayerController::onTagsRecordWritten);
    connect(&tags_, &TagEditor::saveFinished, this, [this](bool ok, int written, const QString&) {
        if (ok)
            emit notify(tr("%1 Titel aktualisiert").arg(written));
    });
    connect(&library_, &LibraryModel::errorOccurred, this, &PlayerController::notify);
    connect(&library_, &LibraryModel::scanFinished, this, [this](int added, int removed) {
        QString msg = tr("Bibliothek aktualisiert – %1 neu/aktualisiert").arg(added);
        if (removed > 0)
            msg += tr(", %1 entfernt").arg(removed);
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

    deviceTimer_.setInterval(500);
    connect(&deviceTimer_, &QTimer::timeout, this, &PlayerController::syncDevices);
    deviceTimer_.start();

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

    sleepTimer_.setInterval(1000);
    connect(&sleepTimer_, &QTimer::timeout, this, [this] {
        if (sleepMinutes_ <= 0 || QDateTime::currentMSecsSinceEpoch() < sleepDeadlineMs_)
            return;
        sleepMinutes_ = 0;
        sleepTimer_.stop();
        stop();
        emit sleepTimerChanged();
        emit notify(tr("Sleep-Timer: Wiedergabe gestoppt"));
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

void PlayerController::saveQueueState() const {
    QSettings s;
    // A seek issued in the last 400 ms is still optimistic in the UI; persist its target.
    const qint64 position =
        seekGuard_.isValid() && seekGuard_.elapsed() < 400 ? pendingSeekMs_ : snap_.positionMs;
    session::saveQueue(s, queue_.allRecords(), queue_.currentIndex(), position);
}

void PlayerController::restoreQueueState() {
    // Deterministic runs (tests, screenshots) opt out with CADENCE_NO_QUEUE_RESTORE.
    if (qEnvironmentVariableIsSet("CADENCE_NO_QUEUE_RESTORE"))
        return;
    QSettings s;
    auto state = session::loadQueue(s);
    if (!state)
        return;

    bulkLoading_ = true;
    queue_.appendBatch(state->tracks);
    bulkLoading_ = false;
    emit upNextChanged();

    if (state->currentRow < 0)
        return;
    const auto* rec = queue_.record(state->currentRow);
    if (!rec)
        return;
    const TrackUid uid = queue_.uidAt(state->currentRow);
    const std::string path = rec->path;
    const auto positionMs = state->positionMs;
    currentUid_ = uid;
    expectUid_ = uid;
    expectTimer_.start();
    queue_.setCurrentUid(uid);
    navigator_.markPlayed(uid);
    updateMetaFor(rec);
    // The engine reports Paused once the load is accepted; mirror it now so the first Play
    // resumes instead of reloading from zero.
    snap_.state = PlayState::Paused;
    snap_.positionMs = positionMs;
    engine_.load(uid, path, /*autoplay=*/false, positionMs);
    preloadNext();
}

QString PlayerController::version() const {
    return QStringLiteral(CADENCE_VERSION);
}

QVariantList PlayerController::upNext() const {
    QVariantList out;
    const int current = queue_.currentIndex();
    const int count = queue_.count();
    const auto appendRow = [&](int row) {
        const auto* rec = queue_.record(row);
        if (!rec)
            return;
        QVariantMap entry;
        entry.insert(QStringLiteral("title"), QString::fromStdString(rec->title));
        entry.insert(QStringLiteral("artist"), QString::fromStdString(rec->artist));
        entry.insert(QStringLiteral("album"), QString::fromStdString(rec->album));
        entry.insert(QStringLiteral("path"), QString::fromStdString(rec->path));
        entry.insert(QStringLiteral("durationMs"), QVariant::fromValue<qint64>(rec->durationMs));
        entry.insert(QStringLiteral("row"), row);
        out.append(entry);
    };
    // In shuffle mode the engine preloads one specific row; show that row first so the
    // list matches what will actually play.
    if (shuffle_ && nextRow_ >= 0 && nextRow_ < count)
        appendRow(nextRow_);
    const int start = current >= 0 ? current + 1 : 0;
    for (int row = start; row < count && out.size() < 3; ++row) {
        if (row == current || (shuffle_ && row == nextRow_))
            continue;
        appendRow(row);
    }
    return out;
}

void PlayerController::saveSettings() const {
    QSettings s;
    s.setValue("audio/volume", volume_);
    s.setValue("audio/muted", muted_);
    s.setValue("audio/replayGainMode", rgMode_);
    s.setValue("audio/replayGainPreamp", rgPreamp_);
    s.setValue("audio/eqEnabled", eqEnabled_);
    s.setValue("audio/crossfadeEnabled", crossfadeEnabled_);
    s.setValue("audio/crossfadeSeconds", crossfadeSeconds_);
    s.setValue("audio/eqPreamp", eqPreamp_);
    for (int i = 0; i < 10; ++i)
        s.setValue(QStringLiteral("audio/eqBand%1").arg(i),
                   static_cast<double>(eqBands_[static_cast<std::size_t>(i)]));
    s.setValue("queue/shuffle", shuffle_);
    s.setValue("queue/repeat", repeat_);
    s.setValue("appearance/theme", theme_);
    s.setValue("appearance/scale", uiScale_);
    s.setValue("library/autoScan", autoScan_);
    s.setValue("window/closeToTray", closeToTray_);
    s.setValue("window/notifications", notifications_);
}

void PlayerController::scheduleStateSave() {
    if (!stateSaveTimer_.isActive())
        stateSaveTimer_.start();
}

void PlayerController::setSleepMinutes(int minutes) {
    minutes = std::clamp(minutes, 0, 24 * 60);
    if (minutes == sleepMinutes_)
        return;
    sleepMinutes_ = minutes;
    if (minutes <= 0) {
        sleepTimer_.stop();
        sleepDeadlineMs_ = 0;
    } else {
        sleepDeadlineMs_ = QDateTime::currentMSecsSinceEpoch() + qint64(minutes) * 60 * 1000;
        sleepTimer_.start();
        emit notify(tr("Sleep-Timer: %1 Minuten").arg(minutes));
    }
    emit sleepTimerChanged();
}

int PlayerController::sleepRemainingSeconds() const {
    if (sleepMinutes_ <= 0)
        return 0;
    return static_cast<int>(std::max<qint64>(0, sleepDeadlineMs_ - QDateTime::currentMSecsSinceEpoch()) /
                            1000);
}

void PlayerController::setTheme(int theme) {
    theme = std::clamp(theme, 0, 2);
    if (theme == theme_)
        return;
    theme_ = theme;
    emit appearanceChanged();
    scheduleStateSave();
}

void PlayerController::setUiScale(qreal scale) {
    scale = std::clamp(scale, 0.8, 1.4);
    if (qFuzzyCompare(scale, uiScale_))
        return;
    uiScale_ = scale;
    emit appearanceChanged();
    scheduleStateSave();
}

void PlayerController::setAutoScan(bool on) {
    if (on == autoScan_)
        return;
    autoScan_ = on;
    emit settingsChanged();
    scheduleStateSave();
}

void PlayerController::setCloseToTray(bool on) {
    if (on == closeToTray_)
        return;
    closeToTray_ = on;
    emit settingsChanged();
    scheduleStateSave();
}

void PlayerController::setNotificationsEnabled(bool on) {
    if (on == notifications_)
        return;
    notifications_ = on;
    emit settingsChanged();
    scheduleStateSave();
}

void PlayerController::setTrayAvailable(bool on) {
    if (on == trayAvailable_)
        return;
    trayAvailable_ = on;
    emit settingsChanged();
}

bool PlayerController::withPlaylistDb(const std::function<void(LibraryDb&)>& fn) {
    if (!playlistDb_) {
        emit notify(tr("Playlist-Datenbank nicht verfügbar"));
        return false;
    }
    fn(*playlistDb_);
    return true;
}

// ---------------------------------------------------------------- polling
void PlayerController::tick() {
    handleEvents();
    Snapshot s = engine_.snapshot();

    if (expectUid_ != 0) {
        // Confirmed, or the load was lost / the engine never confirmed it: resynchronise instead
        // of freezing the UI on a load that will never arrive.
        const bool confirmed = s.track == expectUid_;
        const bool timedOut = expectTimer_.isValid() && expectTimer_.elapsed() > 3000;
        if (confirmed) {
            expectUid_ = 0;
            expectTimer_.invalidate();
        } else if (timedOut) {
            // The engine never confirmed the load. Do not leave the UI on a track that is not
            // playing: clear the optimistic state instead of freezing on stale metadata.
            logf(LogLevel::Warning, "engine did not confirm uid {} within 3 s", expectUid_);
            expectUid_ = 0;
            expectTimer_.invalidate();
            if (s.track == 0) {
                currentUid_ = 0;
                snap_.state = PlayState::Stopped;
                snap_.positionMs = 0;
                updateMetaFor(nullptr);
            }
        }
    } else if (s.track != 0 && s.track != currentUid_) {
        onTrackAdvanced(s.track); // gapless transition happened inside the engine
    }

    if (seekGuard_.isValid() && seekGuard_.elapsed() < 400)
        s.positionMs = pendingSeekMs_;
    if (durationMs() > 0)
        s.positionMs = std::min<std::int64_t>(s.positionMs, durationMs());

    const bool stateCh = s.state != snap_.state;
    const bool posCh = s.positionMs != snap_.positionMs;
    const bool durCh = s.durationMs != snap_.durationMs;
    const qreal prevLevel = level_;
    level_ = std::max<qreal>(static_cast<qreal>(s.level), level_ * 0.86);
    if (s.state != PlayState::Playing)
        level_ *= 0.8;
    if (level_ < 0.002)
        level_ = 0;
    const bool levelCh = std::abs(level_ - prevLevel) > 0.004;
    // Visualizer bands: only touch the QML side when a value actually moved, so a paused or
    // silent player does not re-evaluate the spectrum bindings 60 times per second.
    bool spectrumCh = spectrum_.isEmpty();
    for (int i = 0; i < kSpectrumBands; ++i) {
        const float v = s.spectrum[static_cast<std::size_t>(i)];
        if (std::abs(v - spectrumPrev_[static_cast<std::size_t>(i)]) > 0.01F)
            spectrumCh = true;
        spectrumPrev_[static_cast<std::size_t>(i)] = v;
    }
    if (spectrumCh) {
        QVariantList bands;
        bands.reserve(kSpectrumBands);
        for (const float v : s.spectrum)
            bands.append(static_cast<double>(v));
        spectrum_ = std::move(bands);
    }
    const qreal prevRg = appliedRgDb_;
    appliedRgDb_ = static_cast<qreal>(s.appliedRgDb);
    const bool rgCh = std::abs(appliedRgDb_ - prevRg) > 0.05;
    snap_ = s;
    // Periodic crash protection: a hard kill should not lose more than a few seconds of position.
    if (snap_.state == PlayState::Playing && snap_.positionMs > 0 && (snap_.positionMs % 10000) < 20)
        scheduleStateSave();
    if (stateCh)
        emit stateChanged();
    if (posCh)
        emit positionChanged();
    if (durCh)
        emit durationChanged();
    if (levelCh)
        emit levelChanged();
    if (spectrumCh)
        emit spectrumChanged();
    if (rgCh)
        emit replayGainChanged();

    const int interval =
        snap_.state == PlayState::Playing ? 16 : (snap_.state == PlayState::Paused ? 50 : 250);
    if (timer_.interval() != interval)
        timer_.setInterval(interval);
}

void PlayerController::applySeek() {
    if (!seekPending_)
        return;
    seekPending_ = false;
    engine_.seekMs(pendingSeekMs_);
    seekGuard_.start();
    emit seeked(pendingSeekMs_ * 1000);
}

QString PlayerController::describeEngineError(EngineError code, const std::string& detail) const {
    QString message;
    switch (code) {
    case EngineError::CommandQueueFull:
        message = tr("Der Player ist ausgelastet – der Befehl wurde nicht ausgeführt.");
        break;
    case EngineError::AudioBackendUnavailable:
        message = tr("Audio-Ausgabe ist auf diesem System nicht verfügbar.");
        break;
    case EngineError::OutputDeviceOpen:
        message = tr("Das Ausgabegerät konnte nicht geöffnet werden.");
        break;
    case EngineError::OutputDeviceStart:
        message = tr("Die Ausgabe konnte nicht gestartet werden.");
        break;
    case EngineError::DeviceLost:
        message = tr("Das Ausgabegerät wurde getrennt – die Ausgabe wird neu gestartet.");
        break;
    case EngineError::DeviceStalled:
        message = tr("Das Audio-Gerät reagiert nicht – die Ausgabe wird neu gestartet.");
        break;
    case EngineError::DecodeOpen:
        message = tr("Die Datei konnte nicht geöffnet werden.");
        break;
    case EngineError::DecodeStreamInfo:
        message = tr("Die Datei enthält keine lesbaren Audio-Informationen.");
        break;
    case EngineError::NoAudioStream:
        message = tr("Die Datei enthält keinen Audio-Stream.");
        break;
    case EngineError::CodecInit:
        message = tr("Der Audio-Codec konnte nicht initialisiert werden.");
        break;
    case EngineError::ResamplerInit:
        message = tr("Die Abtastrate konnte nicht umgerechnet werden.");
        break;
    case EngineError::ReadError:
        message = tr("Beim Lesen der Audiodaten ist ein Fehler aufgetreten.");
        break;
    case EngineError::DemuxerStall:
        message = tr("Die Datei liefert keine Daten mehr.");
        break;
    case EngineError::None:
        message = tr("Unbekannter Wiedergabefehler.");
        break;
    }
    if (!detail.empty())
        message += QStringLiteral(" (%1)").arg(QString::fromStdString(detail));
    return message;
}

void PlayerController::handleEvents() {
    while (auto ev = engine_.pollEvent()) {
        switch (ev->kind) {
        case EngineEvent::Kind::Error: {
            emit notify(describeEngineError(ev->code, ev->detail));
            // Device / flush errors use track 0 and must not abort an in-flight load.
            // Skip only when the track we just asked the engine to open cannot be decoded.
            if (ev->track != 0 && ev->track == expectUid_) {
                expectUid_ = 0;
                expectTimer_.invalidate();
                navigator_.markPlayed(ev->track);
                if (const int row = computeNext(); row >= 0)
                    loadIndex(row, true);
            }
            break;
        }
        case EngineEvent::Kind::QueueEnded:
            onQueueEnded();
            break;
        }
    }
}

// ------------------------------------------------------------ track changes
void PlayerController::applyReplayGainFrom(const TrackRecord* rec) {
    if (!rec) {
        engine_.setTrackReplayGain(kRgMissing, kRgMissing, kRgMissing, kRgMissing);
        return;
    }
    engine_.setTrackReplayGain(rec->rgTrackGain, rec->rgTrackPeak, rec->rgAlbumGain, rec->rgAlbumPeak);
}

void PlayerController::updateMetaFor(const TrackRecord* rec) {
    title_ = rec ? QString::fromStdString(rec->title) : QString();
    artist_ = rec ? QString::fromStdString(rec->artist) : QString();
    album_ = rec ? QString::fromStdString(rec->album) : QString();
    path_ = rec ? QString::fromStdString(rec->path) : QString();
    coverSource_ = rec ? QStringLiteral("image://cover/") + QString::fromUtf8(QUrl::toPercentEncoding(path_))
                       : QString();
    fallbackDuration_ = rec ? rec->durationMs : 0;
    currentRating_ = rec ? rec->rating : 0;
    playCounted_ = false;
    applyReplayGainFrom(rec);
    lyrics_.setTrack(title_, artist_, album_, fallbackDuration_, path_);
    scrobbler_.setTrack(title_, artist_, album_);
    emit trackChanged();
    emit durationChanged();
}

void PlayerController::maybeRecordPlay() {
    if (playCounted_ || path_.isEmpty() || durationMs() <= 0)
        return;
    // Count a play once the listener has heard at least half the track.
    if (snap_.positionMs * 2 < durationMs())
        return;
    const auto path = path_.toStdString();
    const auto nowMs = static_cast<std::int64_t>(QDateTime::currentMSecsSinceEpoch());
    // Reuse the already-open UI connection instead of running schema setup again.
    if (playlistDb_ && playlistDb_->incrementPlayCount(path, nowMs)) {
        playCounted_ = true;
        scrobbler_.submitListen(title_, artist_, album_, durationMs());
    }
}

void PlayerController::onTrackAdvanced(TrackUid uid) {
    maybeRecordPlay();
    // A seek issued just before gapless advance must not be applied to the new track.
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    navigator_.noteChange(currentUid_, uid);
    currentUid_ = uid;
    queue_.setCurrentUid(uid);
    updateMetaFor(queue_.record(queue_.indexOfUid(uid)));
    preloadNext();
}

void PlayerController::onQueueEnded() {
    maybeRecordPlay();
    const int cur = queue_.indexOfUid(currentUid_);
    if (repeat_ == 2 && cur >= 0) {
        loadIndex(cur, true, false);
        return;
    }
    const int nxt = computeNext();
    if (nxt >= 0) {
        loadIndex(nxt, true);
        return;
    }
    // really finished: rewind to the beginning of the last track, paused
    if (cur >= 0)
        loadIndex(cur, false, false);
    else {
        currentUid_ = 0;
        updateMetaFor(nullptr);
    }
    navigator_.reset();
}

int PlayerController::computeNext() {
    if (repeat_ == 2)
        return -1; // repeat-one is handled when the track ends
    return navigator_.nextRow(queue_.uids(), currentUid_, repeat_);
}

void PlayerController::preloadNext() {
    if (bulkLoading_ || currentUid_ == 0) {
        if (currentUid_ == 0)
            engine_.clearNext();
        return;
    }
    const auto uids = queue_.uids();
    const int n = static_cast<int>(uids.size());
    const int cur = queue_.indexOfUid(currentUid_);
    // keep the previously chosen shuffle target stable unless it became invalid
    const bool cachedOk = shuffle_ && nextRow_ >= 0 && nextRow_ < n && nextRow_ != cur &&
                          !navigator_.hasPlayed(uids[static_cast<std::size_t>(nextRow_)]);
    if (!cachedOk)
        nextRow_ = navigator_.nextRow(uids, currentUid_, repeat_);
    if (const auto* rec = queue_.record(nextRow_);
        rec && queue_.uidAt(nextRow_) != currentUid_ && queue_.uidAt(nextRow_) != 0)
        engine_.setNext(queue_.uidAt(nextRow_), rec->path);
    else
        engine_.clearNext();
    emit upNextChanged();
}

void PlayerController::loadIndex(int row, bool autoplay, bool recordHistory) {
    const auto* rec = queue_.record(row);
    if (!rec)
        return;
    const TrackUid uid = queue_.uidAt(row);
    // Count a play when the user leaves the current track after listening to ≥ 50 %.
    if (currentUid_ != 0 && currentUid_ != uid)
        maybeRecordPlay();
    if (recordHistory)
        navigator_.noteChange(currentUid_, uid);
    else
        navigator_.markPlayed(uid);
    currentUid_ = uid;
    expectUid_ = uid;
    expectTimer_.start();
    queue_.setCurrentUid(uid);
    updateMetaFor(rec);
    nextRow_ = -1;
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    engine_.load(uid, rec->path, autoplay);
    preloadNext();
}

// ---------------------------------------------------------------- transport
void PlayerController::togglePlay() {
    if (snap_.state == PlayState::Playing)
        pause();
    else
        play();
}

void PlayerController::play() {
    if (snap_.state == PlayState::Paused) {
        engine_.play();
        return;
    }
    if (snap_.state == PlayState::Playing)
        return;
    // Stopped: the engine dropped its decoder, so a bare CmdPlay would be a no-op.
    int row = currentUid_ != 0 ? queue_.indexOfUid(currentUid_) : -1;
    if (row < 0 && queue_.count() > 0)
        row = 0;
    if (row >= 0)
        loadIndex(row, true, false);
}

void PlayerController::pause() {
    engine_.pause();
}

void PlayerController::stop() {
    engine_.stop();
    // Do not let a still-pending load confirmation clear the retained track metadata after stop.
    expectUid_ = 0;
    expectTimer_.invalidate();
    navigator_.clearPlayed();
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    snap_.state = PlayState::Stopped;
    snap_.positionMs = 0;
    emit stateChanged();
    emit positionChanged();
}

void PlayerController::next() {
    const int row = computeNext();
    if (row >= 0) {
        loadIndex(row, true);
    } else if (repeat_ == 2 && queue_.indexOfUid(currentUid_) >= 0) {
        loadIndex(queue_.indexOfUid(currentUid_), true, false);
    } else {
        stop();
    }
}

void PlayerController::previous() {
    if (snap_.positionMs > 3000 || currentUid_ == 0) {
        seekMs(0);
        return;
    }
    const int row = navigator_.previousRow(queue_.uids(), currentUid_, repeat_);
    if (row < 0) {
        seekMs(0);
        return;
    }
    loadIndex(row, true, false); // history was already popped by previousRow()
}

void PlayerController::seekFraction(qreal f) {
    const qreal clamped = std::clamp(f, 0.0, 1.0);
    seekMs(static_cast<qint64>(clamped * static_cast<qreal>(durationMs())));
}

void PlayerController::seekMs(qint64 ms) {
    if (currentUid_ == 0)
        return;
    const qint64 max = durationMs();
    pendingSeekMs_ = std::clamp<qint64>(ms, 0, max > 0 ? max : std::max<qint64>(0, ms));
    snap_.positionMs = pendingSeekMs_; // optimistic update: slider feels instant
    emit positionChanged();
    seekPending_ = true;
    if (!seekTimer_.isActive())
        seekTimer_.start();
}

void PlayerController::setVolume(qreal v) {
    v = std::clamp(v, 0.0, 1.0);
    if (qFuzzyCompare(v, volume_))
        return;
    volume_ = v;
    engine_.setVolume(static_cast<float>(v));
    if (muted_ && v > 0)
        setMuted(false);
    emit volumeChanged();
    scheduleStateSave();
}

void PlayerController::setMuted(bool m) {
    if (m == muted_)
        return;
    muted_ = m;
    engine_.setMuted(m);
    emit mutedChanged();
    scheduleStateSave();
}

void PlayerController::setReplayGainMode(int mode) {
    mode = std::clamp(mode, 0, 2);
    if (mode == rgMode_)
        return;
    rgMode_ = mode;
    engine_.setReplayGainMode(static_cast<ReplayGainMode>(rgMode_));
    emit replayGainChanged();
    scheduleStateSave();
}

void PlayerController::setReplayGainPreamp(qreal db) {
    db = std::clamp(db, -15.0, 15.0);
    if (qFuzzyCompare(db, rgPreamp_))
        return;
    rgPreamp_ = db;
    engine_.setReplayGainPreamp(static_cast<float>(rgPreamp_));
    emit replayGainChanged();
    scheduleStateSave();
}

void PlayerController::setEqEnabled(bool on) {
    if (on == eqEnabled_)
        return;
    eqEnabled_ = on;
    engine_.setEqEnabled(on);
    emit eqChanged();
    scheduleStateSave();
}

void PlayerController::setEqPreamp(qreal db) {
    db = std::clamp(db, -12.0, 12.0);
    if (qFuzzyCompare(db, eqPreamp_))
        return;
    eqPreamp_ = db;
    engine_.setEqPreamp(static_cast<float>(db));
    emit eqChanged();
}

QStringList PlayerController::eqPresets() const {
    QStringList out;
    for (const auto& n : AudioEngine::eqPresetNames())
        out << QString::fromStdString(n);
    return out;
}

qreal PlayerController::eqBand(int band) const {
    if (band < 0 || band >= 10)
        return 0;
    return static_cast<qreal>(eqBands_[static_cast<std::size_t>(band)]);
}

void PlayerController::setEqBand(int band, qreal db) {
    if (band < 0 || band >= 10)
        return;
    db = std::clamp(db, -12.0, 12.0);
    eqBands_[static_cast<std::size_t>(band)] = static_cast<float>(db);
    engine_.setEqBand(band, static_cast<float>(db));
    emit eqChanged();
}

void PlayerController::applyEqPreset(const QString& name) {
    if (!engine_.applyEqPreset(name.toStdString()))
        return;
    const auto g = engine_.eqGains();
    eqPreamp_ = static_cast<qreal>(g[0]);
    for (int i = 0; i < 10; ++i)
        eqBands_[static_cast<std::size_t>(i)] = g[static_cast<std::size_t>(i + 1)];
    eqEnabled_ = true;
    engine_.setEqEnabled(true);
    emit eqChanged();
}

void PlayerController::resetEq() {
    applyEqPreset(QStringLiteral("Flat"));
    setEqEnabled(false);
}

void PlayerController::setShuffle(bool s) {
    if (s == shuffle_)
        return;
    shuffle_ = s;
    navigator_.setShuffle(s, currentUid_);
    nextRow_ = -1;
    emit shuffleChanged();
    emit upNextChanged();
    scheduleStateSave();
    preloadNext();
}

void PlayerController::setRepeatMode(int m) {
    m = std::clamp(m, 0, 2);
    if (m == repeat_)
        return;
    repeat_ = m;
    nextRow_ = -1;
    emit repeatModeChanged();
    emit upNextChanged();
    scheduleStateSave();
    preloadNext();
}

// ------------------------------------------------------------------ devices
void PlayerController::syncDevices() {
    QStringList names;
    std::vector<int> indices;
    names << tr("Systemstandard");
    indices.push_back(-1);
    const auto list = engine_.devices();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].isDefault)
            continue; // reachable through "Systemstandard", avoids duplicates
        names << QString::fromStdString(list[i].name);
        indices.push_back(static_cast<int>(i));
    }
    if (names == deviceNames_ && indices == deviceEngineIndices_)
        return;

    const QString selected = deviceIndex_ > 0 ? deviceNames_.value(deviceIndex_) : QString();
    const int previousMapped =
        (deviceIndex_ >= 0 && deviceIndex_ < static_cast<int>(deviceEngineIndices_.size()))
            ? deviceEngineIndices_[static_cast<std::size_t>(deviceIndex_)]
            : -1;
    deviceNames_ = names;
    deviceEngineIndices_ = std::move(indices);
    int idx = 0;
    if (!selected.isEmpty()) {
        const auto found = deviceNames_.indexOf(selected);
        if (found > 0)
            idx = static_cast<int>(found);
    }
    const int mapped = (idx >= 0 && idx < static_cast<int>(deviceEngineIndices_.size()))
                           ? deviceEngineIndices_[static_cast<std::size_t>(idx)]
                           : -1;
    const bool indexChanged = idx != deviceIndex_;
    if (indexChanged)
        deviceIndex_ = idx;
    // Never silently fall back to the system default while the chosen device still exists.
    if (mapped != previousMapped || indexChanged)
        engine_.setDevice(mapped);
    if (indexChanged)
        emit deviceIndexChanged();
    emit devicesChanged();
}

void PlayerController::refreshDevices() {
    engine_.refreshDevices();
    syncDevices();
}

void PlayerController::setDeviceIndex(int i) {
    if (i == deviceIndex_ || i < 0 || i >= deviceNames_.size())
        return;
    deviceIndex_ = i;
    engine_.setDevice(i < static_cast<int>(deviceEngineIndices_.size()) ? deviceEngineIndices_[i] : -1);
    emit deviceIndexChanged();
    emit notify(tr("Ausgabe: %1").arg(deviceNames_.value(i)));
}

// ------------------------------------------------------------ queue / library
void PlayerController::playQueueIndex(int row) {
    loadIndex(row, true);
}

void PlayerController::playLibraryRow(int row) {
    const auto* rec = library_.record(row);
    if (!rec)
        return;
    const std::string startPath = rec->path;
    auto rows = library_.allMatching();
    if (rows.empty())
        return;
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(rows);
    bulkLoading_ = false;
    int start = 0;
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].path == startPath) {
            start = static_cast<int>(i);
            break;
        }
    loadIndex(start, true, false);
}

void PlayerController::enqueueLibraryRow(int row) {
    if (const auto* r = library_.record(row)) {
        queue_.append(*r);
        emit notify(tr("Zur Warteschlange hinzugefügt: %1").arg(QString::fromStdString(r->title)));
    }
}

void PlayerController::enqueueAllLibrary() {
    auto rows = library_.allMatching();
    if (rows.empty())
        return;
    bulkLoading_ = true;
    queue_.appendBatch(rows);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(rows.size())));
}

std::vector<TrackRecord> PlayerController::recordsForPaths(const QStringList& paths) const {
    std::vector<TrackRecord> out;
    out.reserve(static_cast<std::size_t>(paths.size()));
    for (const auto& qpath : paths) {
        const auto path = qpath.toStdString();
        if (path.empty())
            continue;
        if (playlistDb_) {
            if (auto rec = playlistDb_->trackByPath(path)) {
                out.push_back(std::move(*rec));
                continue;
            }
        }
        if (auto rec = readTrackRecord(path))
            out.push_back(std::move(*rec));
    }
    return out;
}

void PlayerController::enqueuePaths(const QStringList& paths) {
    auto records = recordsForPaths(paths);
    if (records.empty())
        return;
    bulkLoading_ = true;
    queue_.appendBatch(records);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(records.size())));
}

void PlayerController::playNextPath(const QString& path) {
    auto records = recordsForPaths({path});
    if (records.empty())
        return;
    const int current = queue_.indexOfUid(currentUid_);
    if (currentUid_ == 0 || current < 0) {
        bulkLoading_ = true;
        queue_.appendBatch(records);
        bulkLoading_ = false;
        loadIndex(queue_.count() - static_cast<int>(records.size()), true);
    } else {
        bulkLoading_ = true;
        queue_.insertBatch(current + 1, records);
        bulkLoading_ = false;
        preloadNext();
        emit notify(tr("Als Nächstes: %1").arg(QString::fromStdString(records.front().title)));
    }
}

void PlayerController::setPathsRating(const QStringList& paths, int rating) {
    rating = std::clamp(rating, 0, 5);
    int changed = 0;
    for (const auto& path : paths) {
        if (path.isEmpty())
            continue;
        if (library_.setRating(path, rating))
            ++changed;
        if (playlistDb_)
            playlistDb_->setRating(path.toStdString(), rating);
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
    if (path.isEmpty() || !playlistDb_)
        return out;
    auto rec = playlistDb_->trackByPath(path.toStdString());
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

void PlayerController::playStream(const QString& title, const QString& subtitle, const QString& url) {
    const QUrl u(url);
    if (!u.isValid() || (u.scheme() != QLatin1String("http") && u.scheme() != QLatin1String("https"))) {
        emit notify(tr("Ungültige Stream-Adresse"));
        return;
    }
    TrackRecord rec;
    rec.path = url.toStdString();
    rec.title = title.toStdString();
    rec.artist = subtitle.toStdString();
    rec.album = tr("Stream").toStdString();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    queue_.append(rec);
    loadIndex(0, true, false);
    emit notify(tr("Stream: %1").arg(title));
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

void PlayerController::importPlaylist(const QUrl& file) {
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) {
        emit notify(tr("Playlist konnte nicht gelesen werden"));
        return;
    }
    const bool isCue = QFileInfo(f).suffix().compare(QLatin1String("cue"), Qt::CaseInsensitive) == 0;
    std::vector<fs::path> items;
    QString cueName;
    if (isCue) {
        const auto cue = parseCueSheet(file.toLocalFile().toStdString());
        cueName = QString::fromStdString(cue.title);
        items = cue.files;
    } else {
        items = parseM3u(f.readAll().toStdString(), fs::path(QFileInfo(f).absolutePath().toStdString()));
    }
    if (items.empty()) {
        emit notify(tr("Playlist enthält keine Titel"));
        return;
    }
    std::vector<TrackRecord> records;
    records.reserve(items.size());
    for (const auto& p : items) {
        if (auto rec = readTrackRecord(p.string()))
            records.push_back(std::move(*rec));
    }
    if (records.empty()) {
        emit notify(tr("Keine unterstützten Titel in der Playlist"));
        return;
    }
    QString name = cueName.trimmed();
    if (name.isEmpty())
        name = QFileInfo(file.toLocalFile()).completeBaseName().trimmed();
    if (name.isEmpty())
        name = tr("Importierte Playlist");
    std::int64_t id = -1;
    withPlaylistDb([&](LibraryDb& db) {
        id = db.createPlaylist(name.toStdString());
        if (id > 0)
            db.addToPlaylist(id, records);
    });
    if (id <= 0) {
        emit notify(tr("Playlist konnte nicht angelegt werden"));
        return;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Playlist importiert: %1 (%2 Titel)").arg(name).arg(static_cast<int>(records.size())));
}

bool PlayerController::exportQueue(const QUrl& file) {
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly)) {
        emit notify(tr("Export fehlgeschlagen"));
        return false;
    }
    const auto data = writeM3u(queue_.allRecords());
    if (f.write(data.c_str(), static_cast<qint64>(data.size())) != static_cast<qint64>(data.size()) ||
        !f.commit()) {
        emit notify(tr("Export unvollständig"));
        return false;
    }
    emit notify(tr("Warteschlange exportiert"));
    return true;
}

bool PlayerController::exportPlaylist(qint64 id, const QUrl& file) {
    std::vector<TrackRecord> tracks;
    if (!withPlaylistDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return false;
    if (tracks.empty()) {
        emit notify(tr("Die Playlist ist leer"));
        return false;
    }
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly)) {
        emit notify(tr("Export fehlgeschlagen"));
        return false;
    }
    const auto data = writeM3u(tracks);
    if (f.write(data.c_str(), static_cast<qint64>(data.size())) != static_cast<qint64>(data.size()) ||
        !f.commit()) {
        emit notify(tr("Export unvollständig"));
        return false;
    }
    emit notify(tr("Playlist exportiert"));
    return true;
}

void PlayerController::removeQueueRow(int row) {
    if (row < 0 || row >= queue_.count())
        return;
    const bool wasCurrent = queue_.uidAt(row) == currentUid_ && currentUid_ != 0;
    const bool wasPlaying = snap_.state == PlayState::Playing;
    TrackUid nextUid = 0;
    if (wasCurrent) {
        if (const int nxt = computeNext(); nxt >= 0 && nxt != row)
            nextUid = queue_.uidAt(nxt);
    }
    queue_.removeAt(row);
    if (!wasCurrent)
        return;
    if (nextUid != 0) {
        if (const int newRow = queue_.indexOfUid(nextUid); newRow >= 0) {
            loadIndex(newRow, wasPlaying, false);
            return;
        }
    }
    if (queue_.count() > 0) {
        loadIndex(std::min(row, queue_.count() - 1), wasPlaying, false);
        return;
    }
    stop();
    currentUid_ = 0;
    expectUid_ = 0;
    navigator_.reset();
    updateMetaFor(nullptr);
}

void PlayerController::clearQueue() {
    stop();
    queue_.clear();
    navigator_.reset();
    currentUid_ = 0;
    expectUid_ = 0;
    updateMetaFor(nullptr);
}

// ---------------------------------------------------------------- playlists
void PlayerController::refreshPlaylists() {
    playlists_.reload(playlistDb_ ? &*playlistDb_ : nullptr);
}

QString PlayerController::playlistName(qint64 id) const {
    for (int i = 0; i < playlists_.count(); ++i)
        if (const auto* p = playlists_.at(i); p && p->id == id)
            return QString::fromStdString(p->name);
    return {};
}

void PlayerController::createPlaylist(const QString& name) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Neue Playlist");
    std::int64_t id = -1;
    withPlaylistDb([&](LibraryDb& db) { id = db.createPlaylist(clean.toStdString()); });
    if (id < 0)
        return;
    refreshPlaylists();
    openPlaylist(id);
}

void PlayerController::renamePlaylist(qint64 id, const QString& name) {
    const QString clean = name.trimmed();
    if (clean.isEmpty() || id <= 0)
        return;
    withPlaylistDb([&](LibraryDb& db) { db.renamePlaylist(id, clean.toStdString()); });
    refreshPlaylists();
}

void PlayerController::deletePlaylist(qint64 id) {
    if (id <= 0)
        return;
    withPlaylistDb([&](LibraryDb& db) { db.deletePlaylist(id); });
    if (playlistId_ == id) {
        playlistId_ = 0;
        playlistTracks_.clear();
        emit currentPlaylistChanged();
    }
    refreshPlaylists();
}

void PlayerController::openPlaylist(qint64 id) {
    if (id <= 0) {
        playlistId_ = 0;
        playlistTracks_.clear();
        emit currentPlaylistChanged();
        return;
    }
    if (!withPlaylistDb([&](LibraryDb& db) { playlistTracks_.setRows(id, db.playlistTracks(id)); }))
        return;
    playlistId_ = id;
    emit currentPlaylistChanged();
}

void PlayerController::playPlaylist(qint64 id) {
    std::vector<TrackRecord> tracks;
    if (!withPlaylistDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (tracks.empty())
        return;
    playlistId_ = id;
    playlistTracks_.setRows(id, tracks);
    emit currentPlaylistChanged();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    loadIndex(0, true, false);
}

void PlayerController::playPlaylistRow(qint64 id, int row) {
    std::vector<TrackRecord> tracks;
    if (!withPlaylistDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (row < 0 || row >= static_cast<int>(tracks.size()))
        return;
    playlistId_ = id;
    playlistTracks_.setRows(id, tracks);
    emit currentPlaylistChanged();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    loadIndex(row, true, false);
}

void PlayerController::playPlaylistPath(qint64 id, const QString& path) {
    std::vector<TrackRecord> tracks;
    if (!withPlaylistDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    int row = -1;
    for (std::size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].path == path.toStdString()) {
            row = static_cast<int>(i);
            break;
        }
    if (row < 0)
        return;
    playPlaylistRow(id, row);
}

void PlayerController::enqueuePlaylist(qint64 id) {
    std::vector<TrackRecord> tracks;
    if (!withPlaylistDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (tracks.empty())
        return;
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(tracks.size())));
}

void PlayerController::saveQueueAsPlaylist(const QString& name) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Warteschlange");
    std::int64_t id = -1;
    const auto tracks = queue_.allRecords();
    if (tracks.empty()) {
        emit notify(tr("Die Warteschlange ist leer"));
        return;
    }
    withPlaylistDb([&](LibraryDb& db) { id = db.saveQueueAsPlaylist(clean.toStdString(), tracks); });
    if (id < 0) {
        emit notify(tr("Playlist konnte nicht gespeichert werden"));
        return;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Als Playlist gespeichert: %1").arg(clean));
}

void PlayerController::removePlaylistItem(qint64 id, int row) {
    withPlaylistDb([&](LibraryDb& db) { db.removePlaylistItem(id, row); });
    if (playlistId_ == id)
        openPlaylist(id);
    refreshPlaylists();
}

void PlayerController::movePlaylistItem(qint64 id, int from, int to) {
    withPlaylistDb([&](LibraryDb& db) { db.movePlaylistItem(id, from, to); });
    if (playlistId_ == id)
        openPlaylist(id);
    refreshPlaylists(); // the cover follows the first track
}

void PlayerController::addLibraryRowToPlaylist(int row, qint64 id) {
    const auto* rec = library_.record(row);
    if (!rec || id <= 0)
        return;
    withPlaylistDb([&](LibraryDb& db) { db.addToPlaylist(id, {*rec}); });
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
    emit notify(tr("Zu Playlist hinzugefügt: %1").arg(QString::fromStdString(rec->title)));
}

void PlayerController::addQueueRowToPlaylist(int row, qint64 id) {
    const auto* rec = queue_.record(row);
    if (!rec || id <= 0)
        return;
    withPlaylistDb([&](LibraryDb& db) { db.addToPlaylist(id, {*rec}); });
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
}

void PlayerController::addPathsToPlaylist(const QStringList& paths, qint64 id) {
    if (id <= 0)
        return;
    auto records = recordsForPaths(paths);
    if (records.empty())
        return;
    withPlaylistDb([&](LibraryDb& db) { db.addToPlaylist(id, records); });
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
    emit notify(tr("%1 Titel zur Playlist hinzugefügt").arg(static_cast<int>(records.size())));
}

qint64 PlayerController::createPlaylistAndAdd(const QString& name, const QStringList& paths) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Neue Playlist");
    auto records = recordsForPaths(paths);
    std::int64_t id = -1;
    withPlaylistDb([&](LibraryDb& db) {
        id = db.createPlaylist(clean.toStdString());
        if (id > 0 && !records.empty())
            db.addToPlaylist(id, records);
    });
    if (id <= 0) {
        emit notify(tr("Playlist konnte nicht angelegt werden"));
        return -1;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Playlist angelegt: %1").arg(clean));
    return id;
}

void PlayerController::duplicatePlaylist(qint64 id) {
    if (id <= 0)
        return;
    std::vector<TrackRecord> tracks;
    QString source;
    withPlaylistDb([&](LibraryDb& db) {
        tracks = db.playlistTracks(id);
        for (const auto& p : db.playlists())
            if (p.id == id)
                source = QString::fromStdString(p.name);
    });
    if (tracks.empty() && source.isEmpty())
        return;
    const QString name = tr("%1 (Kopie)").arg(source.isEmpty() ? tr("Playlist") : source);
    std::int64_t newId = -1;
    withPlaylistDb([&](LibraryDb& db) {
        newId = db.createPlaylist(name.toStdString());
        if (newId > 0 && !tracks.empty())
            db.addToPlaylist(newId, tracks);
    });
    refreshPlaylists();
    if (newId > 0)
        emit notify(tr("Playlist dupliziert: %1").arg(name));
}

QString PlayerController::formatTime(qint64 ms) {
    const qint64 s = std::max<qint64>(0, ms) / 1000;
    const qint64 h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'))
                 : QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QChar('0'));
}

QVariantList PlayerController::smartPlaylists() const {
    QVariantList out;
    if (!playlistDb_)
        return out;
    for (const auto& sp : playlistDb_->smartPlaylists()) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), QVariant::fromValue<qint64>(sp.id));
        m.insert(QStringLiteral("name"), QString::fromStdString(sp.name));
        m.insert(QStringLiteral("limit"), sp.limitCount);
        m.insert(QStringLiteral("sortField"), QString::fromStdString(sp.sortField));
        m.insert(QStringLiteral("sortDesc"), sp.sortDesc);
        m.insert(QStringLiteral("rulesJson"), QString::fromStdString(smartRulesToJson(sp.root)));
        out.push_back(m);
    }
    return out;
}

qint64 PlayerController::createSmartPlaylist(const QString& name, const QString& rulesJson, int limit,
                                             const QString& sortField, bool sortDesc) {
    const QString clean = name.trimmed();
    if (clean.isEmpty() || !playlistDb_)
        return -1;
    auto group = smartRulesFromJson(rulesJson.toStdString());
    if (!group)
        group = SmartGroup{};
    const auto id = playlistDb_->createSmartPlaylist(clean.toStdString(), *group, limit,
                                                     sortField.toStdString(), sortDesc);
    if (id > 0) {
        emit smartPlaylistsChanged();
        emit notify(tr("Smart Playlist angelegt: %1").arg(clean));
    }
    return id;
}

bool PlayerController::updateSmartPlaylist(qint64 id, const QString& name, const QString& rulesJson,
                                           int limit, const QString& sortField, bool sortDesc) {
    if (id <= 0 || !playlistDb_)
        return false;
    auto group = smartRulesFromJson(rulesJson.toStdString());
    if (!group)
        return false;
    const bool ok = playlistDb_->updateSmartPlaylist(id, name.trimmed().toStdString(), *group, limit,
                                                     sortField.toStdString(), sortDesc);
    if (ok)
        emit smartPlaylistsChanged();
    return ok;
}

bool PlayerController::deleteSmartPlaylist(qint64 id) {
    if (id <= 0 || !playlistDb_)
        return false;
    const bool ok = playlistDb_->deleteSmartPlaylist(id);
    if (ok) {
        emit smartPlaylistsChanged();
        emit notify(tr("Smart Playlist gelöscht"));
    }
    return ok;
}

void PlayerController::playSmartPlaylist(qint64 id) {
    if (!playlistDb_ || id <= 0)
        return;
    auto tracks = playlistDb_->evaluateSmartPlaylist(id);
    if (tracks.empty()) {
        emit notify(tr("Smart Playlist ist leer"));
        return;
    }
    bulkLoading_ = true;
    queue_.clear();
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    currentUid_ = 0;
    expectUid_ = 0;
    expectTimer_.invalidate();
    navigator_.reset();
    loadIndex(0, true, false);
    emit notify(tr("%1 Titel aus Smart Playlist").arg(static_cast<int>(tracks.size())));
}

void PlayerController::enqueueSmartPlaylist(qint64 id) {
    if (!playlistDb_ || id <= 0)
        return;
    auto tracks = playlistDb_->evaluateSmartPlaylist(id);
    if (tracks.empty()) {
        emit notify(tr("Smart Playlist ist leer"));
        return;
    }
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Queue hinzugefügt").arg(static_cast<int>(tracks.size())));
}

QString PlayerController::smartPlaylistTemplate(const QString& key) const {
    if (key == QLatin1String("recent"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"added_ms","op":"in_last_days","value":"30"}]})");
    if (key == QLatin1String("never"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"play_count","op":"eq","value":"0"}]})");
    if (key == QLatin1String("top_rated"))
        return QStringLiteral(R"({"matchAll":true,"children":[{"field":"rating","op":"ge","value":"4"}]})");
    if (key == QLatin1String("most_played"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"play_count","op":"ge","value":"3"}]})");
    if (key == QLatin1String("long"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"duration_ms","op":"ge","value":"360000"}]})");
    if (key == QLatin1String("jazz"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"genre","op":"contains","value":"Jazz"}]})");
    return QStringLiteral(R"({"matchAll":true,"children":[]})");
}

QVariantMap PlayerController::smartPlaylistInfo(qint64 id) const {
    QVariantMap m;
    if (!playlistDb_ || id <= 0)
        return m;
    auto def = playlistDb_->smartPlaylist(id);
    if (!def)
        return m;
    m.insert(QStringLiteral("id"), QVariant::fromValue<qint64>(def->id));
    m.insert(QStringLiteral("name"), QString::fromStdString(def->name));
    m.insert(QStringLiteral("limit"), def->limitCount);
    m.insert(QStringLiteral("sortField"), QString::fromStdString(def->sortField));
    m.insert(QStringLiteral("sortDesc"), def->sortDesc);
    m.insert(QStringLiteral("rulesJson"), QString::fromStdString(smartRulesToJson(def->root)));
    m.insert(QStringLiteral("trackCount"), static_cast<int>(playlistDb_->countSmartPlaylist(id)));
    return m;
}

int PlayerController::trackRating() const {
    return currentRating_;
}

bool PlayerController::canGoNext() const {
    if (repeat_ == 2)
        return currentUid_ != 0;
    if (queue_.count() == 0)
        return false;
    if (repeat_ == 1)
        return true;
    const int cur = queue_.indexOfUid(currentUid_);
    if (!shuffle_)
        return cur >= 0 && cur + 1 < queue_.count();
    for (const auto uid : queue_.uids())
        if (uid != currentUid_ && !navigator_.hasPlayed(uid))
            return true;
    return false;
}

bool PlayerController::canGoPrevious() const {
    if (currentUid_ == 0)
        return false;
    if (snap_.positionMs > 3000)
        return true;
    if (navigator_.hasHistory())
        return true;
    return repeat_ == 1 || queue_.indexOfUid(currentUid_) > 0;
}

void PlayerController::setTrackRating(int rating) {
    if (path_.isEmpty())
        return;
    setPathRating(path_, rating);
}

void PlayerController::setPathRating(const QString& path, int rating) {
    rating = std::clamp(rating, 0, 5);
    library_.setRating(path, rating);
    if (playlistDb_)
        playlistDb_->setRating(path.toStdString(), rating);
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
    // Library model: DB + loaded rows (no full rescan).
    library_.updateTags(rec);
    // Playlist DB connection shares the same file; keep it consistent when present.
    if (playlistDb_)
        playlistDb_->updateTags(rec);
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

void PlayerController::setCrossfadeEnabled(bool on) {
    if (on == crossfadeEnabled_)
        return;
    crossfadeEnabled_ = on;
    engine_.setCrossfadeMs(on ? static_cast<int>(crossfadeSeconds_ * 1000.0) : 0);
    emit crossfadeChanged();
    scheduleStateSave();
}

void PlayerController::setCrossfadeSeconds(qreal sec) {
    sec = std::clamp(sec, 0.5, 6.0);
    if (qFuzzyCompare(sec, crossfadeSeconds_))
        return;
    crossfadeSeconds_ = sec;
    if (crossfadeEnabled_)
        engine_.setCrossfadeMs(static_cast<int>(crossfadeSeconds_ * 1000.0));
    emit crossfadeChanged();
}

} // namespace cadence
