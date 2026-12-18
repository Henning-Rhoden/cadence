#include "player_controller.hpp"

#include "app_icon.hpp"
#include "playback_settings.hpp"
#include "session_state.hpp"

#include <QDateTime>
#include <QSettings>

#include <algorithm>

namespace cadence {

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
void PlayerController::loadSettings() {
    const auto s = PlaybackSettings::load();
    volume_ = s.volume;
    muted_ = s.muted;
    rgMode_ = s.replayGainMode;
    rgPreamp_ = s.replayGainPreamp;
    eqEnabled_ = s.eqEnabled;
    eqPreamp_ = s.eqPreamp;
    for (int i = 0; i < 10; ++i)
        eqBands_[static_cast<std::size_t>(i)] = static_cast<float>(s.eqBands[static_cast<std::size_t>(i)]);
    crossfadeEnabled_ = s.crossfadeEnabled;
    crossfadeSeconds_ = s.crossfadeSeconds;
    shuffle_ = s.shuffle;
    repeat_ = s.repeatMode;
    theme_ = s.theme;
    appIcon_ = s.appIcon;
    uiScale_ = s.uiScale;
    autoScan_ = s.autoScan;
    closeToTray_ = s.closeToTray;
    notifications_ = s.notifications;

    engine_.setVolume(static_cast<float>(volume_));
    engine_.setMuted(muted_);
    engine_.setReplayGainMode(static_cast<ReplayGainMode>(rgMode_));
    engine_.setReplayGainPreamp(static_cast<float>(rgPreamp_));
    engine_.setEqEnabled(eqEnabled_);
    engine_.setCrossfadeMs(crossfadeEnabled_ ? static_cast<int>(crossfadeSeconds_ * 1000.0) : 0);
    std::array<float, 11> gains{};
    gains[0] = static_cast<float>(eqPreamp_);
    for (int i = 0; i < 10; ++i)
        gains[static_cast<std::size_t>(i + 1)] = eqBands_[static_cast<std::size_t>(i)];
    engine_.setEqGains(gains);
}

void PlayerController::saveSettings() const {
    PlaybackSettings s;
    s.volume = volume_;
    s.muted = muted_;
    s.replayGainMode = rgMode_;
    s.replayGainPreamp = rgPreamp_;
    s.eqEnabled = eqEnabled_;
    s.eqPreamp = eqPreamp_;
    for (int i = 0; i < 10; ++i)
        s.eqBands[static_cast<std::size_t>(i)] = static_cast<qreal>(eqBands_[static_cast<std::size_t>(i)]);
    s.crossfadeEnabled = crossfadeEnabled_;
    s.crossfadeSeconds = crossfadeSeconds_;
    s.shuffle = shuffle_;
    s.repeatMode = repeat_;
    s.theme = theme_;
    s.appIcon = appIcon_;
    s.uiScale = uiScale_;
    s.autoScan = autoScan_;
    s.closeToTray = closeToTray_;
    s.notifications = notifications_;
    s.save();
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

void PlayerController::setAppIcon(int icon) {
    icon = std::clamp(icon, 0, kAppIconCount - 1);
    if (icon == appIcon_)
        return;
    appIcon_ = icon;
    emit appIconChanged();
    scheduleStateSave();
}

QString PlayerController::appIconSource() const {
    return appIconResource(appIcon_);
}

QStringList PlayerController::appIconSources() const {
    return appIconResources();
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
    eqPreset_.clear();
    engine_.setEqPreamp(static_cast<float>(db));
    emit eqChanged();
    scheduleStateSave();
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
    eqPreset_.clear();
    engine_.setEqBand(band, static_cast<float>(db));
    emit eqChanged();
    scheduleStateSave();
}

void PlayerController::applyEqPreset(const QString& name) {
    if (!engine_.applyEqPreset(name.toStdString()))
        return;
    const auto g = engine_.eqGains();
    eqPreamp_ = static_cast<qreal>(g[0]);
    for (int i = 0; i < 10; ++i)
        eqBands_[static_cast<std::size_t>(i)] = g[static_cast<std::size_t>(i + 1)];
    if (!eqEnabled_) {
        eqEnabled_ = true;
        engine_.setEqEnabled(true);
    }
    eqPreset_ = name;
    emit eqChanged();
    scheduleStateSave();
}

void PlayerController::resetEq() {
    applyEqPreset(QStringLiteral("Flat"));
    setEqEnabled(false);
    eqPreset_.clear();
    emit eqChanged();
}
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
    scheduleStateSave();
}

} // namespace cadence
