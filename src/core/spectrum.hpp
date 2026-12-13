#pragma once
#include "types.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace cadence {

/// Real-time spectrum analyzer for the visualizer.
///
/// Thread rules:
///   * push()/idle()/publish() – audio callback only. No allocation, no locks.
///   * bands()                 – UI thread; reads the last published values.
///
/// A 1024-point Hann window is folded into log-spaced bands with fast attack and slow release,
/// so the display follows transients but never flickers.
class SpectrumAnalyzer {
  public:
    static constexpr std::size_t kWindow = 1024;

    SpectrumAnalyzer();

    /// Feeds interleaved stereo frames (post volume/ReplayGain, i.e. what is audible).
    void push(const float* interleaved, std::size_t frames) noexcept;
    /// Decays all bands while no audio is produced (pause/stop).
    void idle() noexcept;
    /// Makes the current bands visible to bands().
    void publish() noexcept;

    [[nodiscard]] std::array<float, kSpectrumBands> bands() const noexcept;

  private:
    void analyze() noexcept;

    std::array<float, kWindow> window_{};
    std::array<float, kWindow> history_{};
    std::array<float, kWindow> re_{};
    std::array<float, kWindow> im_{};
    std::array<std::int16_t, kWindow / 2> binBand_{};
    std::array<float, kSpectrumBands> smoothed_{};
    std::array<std::atomic<float>, kSpectrumBands> published_{};
    std::size_t write_ = 0;
    std::uint32_t pending_ = 0;
};

} // namespace cadence
