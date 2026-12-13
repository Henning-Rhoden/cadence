#pragma once
#include "types.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cadence {

/// Qt-free audio engine.
///
/// Threads:
///   * UI thread      – calls the control methods below (single producer of the command queue)
///                      and polls snapshot()/pollEvent().
///   * decode thread  – owns decoders, handles commands, feeds the lock-free ring buffer.
///   * audio callback – real-time; only reads the ring buffer + atomics. No locks, no allocation.
class AudioEngine {
  public:
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // ---- control (UI thread only) ----
    void load(TrackUid uid, std::string path, bool autoplay, std::int64_t startMs = 0);
    /// Preload the follow-up track for gapless playback.
    void setNext(TrackUid uid, std::string path);
    void clearNext();
    void play();
    void pause();
    void stop();
    void seekMs(std::int64_t ms);
    void setDevice(int index); // -1 = system default
    /// Asks the decode thread to re-enumerate output devices (hotplug).
    void refreshDevices();

    // ---- thread-safe ----
    void setVolume(float v); // 0..1
    void setMuted(bool m);
    /// ReplayGain mode: Off / Track / Album (Album falls back to Track if missing).
    void setReplayGainMode(ReplayGainMode mode);
    /// Extra preamp in dB applied on top of ReplayGain (−15 … +15 typical).
    void setReplayGainPreamp(float db);
    /// Gains for the track that is about to play / is playing (NaN = tag missing).
    void setTrackReplayGain(float trackGainDb, float trackPeak, float albumGainDb, float albumPeak);

    // ---- equalizer (UI thread) ----
    void setEqEnabled(bool on);
    void setEqPreamp(float db);
    void setEqBand(int band, float db);
    bool applyEqPreset(const std::string& name);
    void setEqGains(const std::array<float, 11>& gains); // [0]=preamp, [1..10]=bands
    [[nodiscard]] bool eqEnabled() const;
    [[nodiscard]] std::array<float, 11> eqGains() const;
    [[nodiscard]] static std::vector<std::string> eqPresetNames();

    /// Crossfade duration in milliseconds (0 = off). Clamped to 0…6000. Equal-power curve.
    void setCrossfadeMs(int ms);
    [[nodiscard]] int crossfadeMs() const;

    [[nodiscard]] std::vector<AudioDevice> devices() const;
    [[nodiscard]] Snapshot snapshot() const;
    [[nodiscard]] std::optional<EngineEvent> pollEvent(); // UI thread only

  private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

} // namespace cadence
