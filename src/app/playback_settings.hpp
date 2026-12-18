#pragma once

#include <QSettings>
#include <QString>

#include <array>

namespace cadence {

/// Playback and appearance settings that survive a restart.
///
/// All `QSettings` keys of the player live here, so the controller only deals with values and
/// the key names cannot drift apart between loading and saving.
struct PlaybackSettings {
    // audio
    qreal volume = 0.8;
    bool muted = false;
    int replayGainMode = 2; // 0 off, 1 track, 2 album
    qreal replayGainPreamp = 0.0;
    bool eqEnabled = false;
    qreal eqPreamp = 0.0;
    std::array<qreal, 10> eqBands{};
    QString eqPreset;
    bool crossfadeEnabled = false;
    qreal crossfadeSeconds = 3.0;
    // queue
    bool shuffle = false;
    int repeatMode = 0; // 0 off, 1 all, 2 one
    // appearance / desktop
    int theme = 0;
    int appIcon = 0;
    qreal uiScale = 1.0;
    bool autoScan = true;
    bool closeToTray = false;
    bool notifications = true;

    /// Reads and clamps every value, so a hand-edited or damaged settings file cannot put the
    /// player into an invalid state.
    [[nodiscard]] static PlaybackSettings load();
    void save() const;
};

} // namespace cadence
