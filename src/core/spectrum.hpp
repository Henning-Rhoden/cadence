#pragma once
#include "types.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace cadence {

/// Real-time spectrum analyzer for the visualizer.
///
/// Thread rules:
///   * feed()                  – audio callback only. Writes into a small SPSC queue; no FFT, no
///                               allocation, no locks. Frames are dropped when the worker is
///                               behind, because a visualizer must never stall the output.
///   * push()/idle()/publish() – synchronous path for tests and tools (no worker running).
///   * bands()                 – UI thread; reads the last published values.
///
/// A 1024-point Hann window is folded into log-spaced bands with fast attack and slow release,
/// so the display follows transients but never flickers. The FFT itself runs on the analysis
/// thread started by start(), not in the audio callback.
class SpectrumAnalyzer {
  public:
    static constexpr std::size_t kWindow = 1024;

    SpectrumAnalyzer();
    ~SpectrumAnalyzer();
    SpectrumAnalyzer(const SpectrumAnalyzer&) = delete;
    SpectrumAnalyzer& operator=(const SpectrumAnalyzer&) = delete;

    /// Audio callback: queues interleaved stereo frames for the analysis thread.
    void feed(const float* interleaved, std::size_t frames) noexcept;

    /// Synchronous path: folds and analyzes on the calling thread (tests, offline tools).
    void push(const float* interleaved, std::size_t frames) noexcept;
    /// Synchronous path: decays all bands and publishes the result.
    void idle() noexcept;
    /// Synchronous path: makes the current bands visible to bands().
    void publish() noexcept;

    /// Starts the analysis thread that consumes feed(). Idempotent.
    void start();
    /// Stops (and joins) the analysis thread. Idempotent.
    void stop();

    [[nodiscard]] std::array<float, kSpectrumBands> bands() const noexcept;

  private:
    /// Interleaved stereo frames waiting for the analysis thread.
    static constexpr std::size_t kInputFrames = 8192; // ~170 ms @ 48 kHz
    static_assert((kInputFrames & (kInputFrames - 1)) == 0, "ring frame count must be a power of two");
    /// The ring holds interleaved samples (two per frame); masks index samples, not frames.
    static constexpr std::size_t kInputSamples = kInputFrames * 2;
    static constexpr std::size_t kSampleMask = kInputSamples - 1;

    void analyze() noexcept;
    void run(const std::stop_token& st) noexcept;
    /// Folds interleaved frames into the mono history and analyzes at hop boundaries.
    void consume(const float* interleaved, std::size_t frames) noexcept;
    /// Moves everything from the input queue into a scratch buffer. Returns frame count.
    std::size_t drain() noexcept;

    std::array<float, kWindow> window_{};
    std::array<float, kWindow> history_{};
    std::array<float, kWindow> re_{};
    std::array<float, kWindow> im_{};
    std::array<std::int16_t, kWindow / 2> binBand_{};
    std::array<float, kSpectrumBands> smoothed_{};
    std::array<std::atomic<float>, kSpectrumBands> published_{};
    std::size_t write_ = 0;
    std::uint32_t pending_ = 0;

    std::vector<float> scratch_; // worker-private, sized once
    std::vector<float> input_;   // SPSC ring, interleaved stereo
    alignas(64) std::atomic<std::uint64_t> inHead_{0};
    alignas(64) std::atomic<std::uint64_t> inTail_{0};

    std::jthread worker_;
};

} // namespace cadence
