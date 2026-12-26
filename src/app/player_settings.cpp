#include "player_controller.hpp"

#include "app_icon.hpp"
#include "playback_settings.hpp"
#include "session_state.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

void PlayerController::saveQueuePosition() const {
    // Live streams have no meaningful position and are not saved (see session::saveQueue).
    if (currentIsLiveStream())
        return;
    QSettings s;
    const qint64 position =
        seekGuard_.isValid() && seekGuard_.elapsed() < 400 ? pendingSeekMs_ : snap_.positionMs;
    session::saveQueuePosition(s, position);
}

void PlayerController::restoreQueueState() {
    // Deterministic runs (tests, screenshots) opt out with CADENCE_NO_QUEUE_RESTORE.
#ifdef CADENCE_ENABLE_TEST_HOOKS
    if (qEnvironmentVariableIsSet("CADENCE_NO_QUEUE_RESTORE"))
        return;
#endif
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
    restorePending_ = true;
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
    loadCustomEqPresets();
    eqPreset_ = s.eqPreset.trimmed();
    if (!eqPreset_.isEmpty()) {
        bool valid = false;
        for (const auto& name : AudioEngine::eqPresetNames())
            if (QString::fromStdString(name).compare(eqPreset_, Qt::CaseInsensitive) == 0) {
                valid = true;
                break;
            }
        if (!valid && !isCustomEqPreset(eqPreset_))
            eqPreset_.clear();
    }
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
    s.eqPreset = eqPreset_;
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
    stateSaveQueued_ = true;
    if (!stateSaveTimer_.isActive())
        stateSaveTimer_.start();
}

void PlayerController::scheduleSettingsSave() {
    settingsSaveQueued_ = true;
    if (!stateSaveTimer_.isActive())
        stateSaveTimer_.start();
}

void PlayerController::schedulePositionSave() {
    positionSaveQueued_ = true;
    if (!stateSaveTimer_.isActive())
        stateSaveTimer_.start();
}

void PlayerController::setSleepMinutes(int minutes) {
    const int previous = sleepTimer_.minutes();
    sleepTimer_.setMinutes(minutes);
    if (minutes > 0 && minutes != previous)
        emit notify(tr("Sleep-Timer: %1 Minuten").arg(minutes));
}

void PlayerController::setTheme(int theme) {
    theme = std::clamp(theme, 0, 2);
    if (theme == theme_)
        return;
    theme_ = theme;
    emit appearanceChanged();
    scheduleSettingsSave();
}

void PlayerController::setAppIcon(int icon) {
    icon = std::clamp(icon, 0, kAppIconCount - 1);
    if (icon == appIcon_)
        return;
    appIcon_ = icon;
    emit appIconChanged();
    scheduleSettingsSave();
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
    scheduleSettingsSave();
}

void PlayerController::setAutoScan(bool on) {
    if (on == autoScan_)
        return;
    autoScan_ = on;
    emit settingsChanged();
    scheduleSettingsSave();
}

void PlayerController::setCloseToTray(bool on) {
    if (on == closeToTray_)
        return;
    closeToTray_ = on;
    emit settingsChanged();
    scheduleSettingsSave();
}

void PlayerController::setNotificationsEnabled(bool on) {
    if (on == notifications_)
        return;
    notifications_ = on;
    emit settingsChanged();
    scheduleSettingsSave();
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
    scheduleSettingsSave();
}

void PlayerController::setReplayGainPreamp(qreal db) {
    db = std::clamp(db, -15.0, 15.0);
    if (qFuzzyCompare(db, rgPreamp_))
        return;
    rgPreamp_ = db;
    engine_.setReplayGainPreamp(static_cast<float>(rgPreamp_));
    emit replayGainChanged();
    scheduleSettingsSave();
}

void PlayerController::setEqEnabled(bool on) {
    if (on == eqEnabled_)
        return;
    eqEnabled_ = on;
    engine_.setEqEnabled(on);
    emit eqChanged();
    scheduleSettingsSave();
}

void PlayerController::setEqPreamp(qreal db) {
    db = std::clamp(db, -12.0, 12.0);
    if (qFuzzyCompare(db, eqPreamp_))
        return;
    eqPreamp_ = db;
    eqPreset_.clear();
    engine_.setEqPreamp(static_cast<float>(db));
    emit eqChanged();
    scheduleSettingsSave();
}

QStringList PlayerController::eqPresets() const {
    QStringList out;
    for (const auto& n : AudioEngine::eqPresetNames())
        out << QString::fromStdString(n);
    for (const auto& preset : customEqPresets_)
        out << preset.name;
    return out;
}

void PlayerController::loadCustomEqPresets() {
    customEqPresets_.clear();
    QSettings s;
    const auto doc = QJsonDocument::fromJson(s.value(QStringLiteral("eq/customPresets")).toByteArray());
    for (const auto& value : doc.array()) {
        if (customEqPresets_.size() >= 30)
            break;
        const auto o = value.toObject();
        CustomEqPreset preset;
        preset.name = o.value(QStringLiteral("name")).toString().trimmed();
        if (preset.name.isEmpty() || preset.name.size() > 40)
            continue;
        const bool builtinConflict = std::ranges::any_of(AudioEngine::eqPresetNames(), [&](const auto& n) {
            return QString::fromStdString(n).compare(preset.name, Qt::CaseInsensitive) == 0;
        });
        const bool duplicate = std::ranges::any_of(customEqPresets_, [&](const CustomEqPreset& existing) {
            return existing.name.compare(preset.name, Qt::CaseInsensitive) == 0;
        });
        if (builtinConflict || duplicate)
            continue;
        preset.preamp = std::clamp(o.value(QStringLiteral("preamp")).toDouble(), -12.0, 12.0);
        const auto bands = o.value(QStringLiteral("bands")).toArray();
        for (int i = 0; i < 10; ++i)
            preset.bands[static_cast<std::size_t>(i)] =
                std::clamp(i < bands.size() ? bands.at(i).toDouble() : 0.0, -12.0, 12.0);
        customEqPresets_.push_back(preset);
    }
}

void PlayerController::saveCustomEqPresets() const {
    QJsonArray arr;
    for (const auto& preset : customEqPresets_) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), preset.name);
        o.insert(QStringLiteral("preamp"), preset.preamp);
        QJsonArray bands;
        for (const qreal db : preset.bands)
            bands.append(db);
        o.insert(QStringLiteral("bands"), bands);
        arr.append(o);
    }
    QSettings().setValue(QStringLiteral("eq/customPresets"),
                         QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

bool PlayerController::isCustomEqPreset(const QString& name) const {
    return std::ranges::any_of(customEqPresets_, [&name](const CustomEqPreset& preset) {
        return preset.name.compare(name, Qt::CaseInsensitive) == 0;
    });
}

bool PlayerController::saveEqPreset(const QString& rawName) {
    const QString name = rawName.trimmed();
    if (name.isEmpty() || name.size() > 40)
        return false;
    for (const auto& builtin : AudioEngine::eqPresetNames())
        if (QString::fromStdString(builtin).compare(name, Qt::CaseInsensitive) == 0)
            return false;
    auto it = std::ranges::find_if(customEqPresets_, [&name](const CustomEqPreset& preset) {
        return preset.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    if (it == customEqPresets_.end()) {
        if (customEqPresets_.size() >= 30)
            return false;
        customEqPresets_.push_back(CustomEqPreset{});
        it = std::prev(customEqPresets_.end());
    }
    it->name = name;
    it->preamp = eqPreamp_;
    for (int i = 0; i < 10; ++i)
        it->bands[static_cast<std::size_t>(i)] = static_cast<qreal>(eqBands_[static_cast<std::size_t>(i)]);
    saveCustomEqPresets();
    eqPreset_ = name;
    scheduleSettingsSave();
    emit eqChanged();
    return true;
}

void PlayerController::deleteEqPreset(const QString& name) {
    const auto it = std::ranges::find_if(customEqPresets_, [&name](const CustomEqPreset& preset) {
        return preset.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    if (it == customEqPresets_.end())
        return;
    const bool wasActive = eqPreset_.compare(name, Qt::CaseInsensitive) == 0;
    customEqPresets_.erase(it);
    saveCustomEqPresets();
    if (wasActive) {
        eqPreset_.clear();
        scheduleSettingsSave();
    }
    emit eqChanged();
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
    scheduleSettingsSave();
}

void PlayerController::applyEqPreset(const QString& name) {
    if (!engine_.applyEqPreset(name.toStdString())) {
        const auto it = std::ranges::find_if(customEqPresets_, [&name](const CustomEqPreset& preset) {
            return preset.name.compare(name, Qt::CaseInsensitive) == 0;
        });
        if (it == customEqPresets_.end())
            return;
        std::array<float, 11> gains{};
        gains[0] = static_cast<float>(it->preamp);
        for (int i = 0; i < 10; ++i)
            gains[static_cast<std::size_t>(i + 1)] =
                static_cast<float>(it->bands[static_cast<std::size_t>(i)]);
        engine_.setEqGains(gains);
    }
    const auto g = engine_.eqGains();
    eqPreamp_ = static_cast<qreal>(g[0]);
    for (int i = 0; i < 10; ++i)
        eqBands_[static_cast<std::size_t>(i)] = g[static_cast<std::size_t>(i + 1)];
    if (!eqEnabled_) {
        eqEnabled_ = true;
        engine_.setEqEnabled(true);
    }
    eqPreset_ = name;
    if (const auto custom = std::ranges::find_if(customEqPresets_,
                                                 [&name](const CustomEqPreset& preset) {
                                                     return preset.name.compare(name, Qt::CaseInsensitive) ==
                                                            0;
                                                 });
        custom != customEqPresets_.end())
        eqPreset_ = custom->name;
    emit eqChanged();
    scheduleSettingsSave();
}

void PlayerController::resetEq() {
    applyEqPreset(QStringLiteral("Flat"));
    setEqEnabled(false);
    eqPreset_.clear();
    emit eqChanged();
}
// ------------------------------------------------------------ queue / library
void PlayerController::setCrossfadeEnabled(bool on) {
    if (on == crossfadeEnabled_)
        return;
    crossfadeEnabled_ = on;
    engine_.setCrossfadeMs(on ? static_cast<int>(crossfadeSeconds_ * 1000.0) : 0);
    emit crossfadeChanged();
    scheduleSettingsSave();
}

void PlayerController::setCrossfadeSeconds(qreal sec) {
    sec = std::clamp(sec, 0.5, 6.0);
    if (qFuzzyCompare(sec, crossfadeSeconds_))
        return;
    crossfadeSeconds_ = sec;
    if (crossfadeEnabled_)
        engine_.setCrossfadeMs(static_cast<int>(crossfadeSeconds_ * 1000.0));
    emit crossfadeChanged();
    scheduleSettingsSave();
}

} // namespace cadence
