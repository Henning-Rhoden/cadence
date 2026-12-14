#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

// One User-Agent for every network request (Qt and FFmpeg). Defined by the build from the
// project version so it cannot fall behind the release again.
#ifndef CADENCE_VERSION
#define CADENCE_VERSION "0.0"
#endif

namespace cadence {

using TrackUid = std::uint64_t; // unique id of a queue entry (0 = none)

inline constexpr std::string_view kUserAgent = "Cadence/" CADENCE_VERSION " (local music player)";

inline constexpr int kSampleRate = 48000; // engine-internal format: f32, stereo, 48 kHz
inline constexpr int kChannels = 2;

/// Number of bands the visualizer exposes (log-spaced, 40 Hz … 16 kHz).
inline constexpr int kSpectrumBands = 32;

enum class PlayState : std::uint8_t { Stopped, Playing, Paused };

/// How ReplayGain tags are applied in the output path.
enum class ReplayGainMode : std::uint8_t { Off = 0, Track = 1, Album = 2 };

/// Immutable state snapshot pulled by the UI thread (engine -> UI).
struct Snapshot {
    PlayState state = PlayState::Stopped;
    TrackUid track = 0;
    std::int64_t positionMs = 0;
    std::int64_t durationMs = 0;
    float volume = 1.0F;
    bool muted = false;
    float level = 0.0F;                           // recent peak 0..1
    float appliedRgDb = 0.0F;                     // effective ReplayGain in dB (0 when off / missing)
    std::array<float, kSpectrumBands> spectrum{}; // smoothed bands 0..1 for the visualizer
};

/// Stable identifiers for everything the engine can report to the UI. The message catalog lives
/// in the Qt layer (PlayerController::describeEngineError); the engine itself never contains
/// user-facing sentences. `detail` carries the technical FFmpeg/OS text for logs and tooltips.
enum class EngineError : std::uint8_t {
    None = 0,
    CommandQueueFull,
    AudioBackendUnavailable,
    OutputDeviceOpen,
    OutputDeviceStart,
    DeviceLost,
    DeviceStalled, // flush acknowledgement timed out
    DecodeOpen,
    DecodeStreamInfo,
    NoAudioStream,
    CodecInit,
    ResamplerInit,
    ReadError,
    DemuxerStall,
};

/// Event emitted by the engine thread (engine -> UI), polled lock-free.
struct EngineEvent {
    enum class Kind : std::uint8_t { Error, QueueEnded };
    Kind kind = Kind::Error;
    TrackUid track = 0;
    EngineError code = EngineError::None;
    std::string detail; // technical detail, never a full user sentence
};

struct AudioDevice {
    std::string name;
    bool isDefault = false;
};

} // namespace cadence
