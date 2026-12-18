#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cadence {

inline constexpr int kEqBands = 10;
inline constexpr std::array<float, kEqBands> kEqFrequencies = {31.f,   62.f,   125.f,  250.f,  500.f,
                                                               1000.f, 2000.f, 4000.f, 8000.f, 16000.f};

/// Direct-form-I peaking biquad coefficients. Allocation-free.
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    /// RBJ Audio EQ Cookbook – peaking EQ.
    static Biquad peaking(float sampleRate, float freq, float gainDb, float Q) noexcept;
};

/// 10-band graphic equalizer + preamp.
///
/// Lock-free triple buffer (single writer = control thread, single reader = audio callback):
/// the writer only ever touches its private back slot and then exchanges it with the shared
/// middle slot; the reader only ever reads its private front slot. Filter state is audio-private
/// and deliberately not stored in the coefficient banks, so no memory the writer may reuse is
/// read after a swap. That removes the data race the previous "pick a free bank by looking at
/// two atomics" scheme had (TSan: rebuild vs. Biquad::process).
class Equalizer {
  public:
    Equalizer();

    void setEnabled(bool on) noexcept;
    [[nodiscard]] bool enabled() const noexcept { return enabled_.load(std::memory_order_relaxed); }

    void setPreampDb(float db) noexcept;
    [[nodiscard]] float preampDb() const noexcept { return preampDb_; }

    void setBandDb(int band, float db) noexcept;
    [[nodiscard]] float bandDb(int band) const noexcept;

    /// Apply a named preset (or "Flat"). Returns false if unknown.
    bool applyPreset(std::string_view name);
    [[nodiscard]] static std::vector<std::string> presetNames();

    /// Snapshot of current gains for UI / persistence (preamp + 10 bands).
    [[nodiscard]] std::array<float, kEqBands + 1> gainsDb() const noexcept;
    void setGainsDb(const std::array<float, kEqBands + 1>& gains) noexcept;

    /// Real-time path: process interleaved stereo frames in-place.
    void process(float* interleaved, std::size_t frames) noexcept;

    /// Clear filter memory. Only call while the audio callback is not running (seek, device
    /// restart, tests).
    void resetState() noexcept;

  private:
    struct Bank {
        std::array<Biquad, kEqBands> left{};
        std::array<Biquad, kEqBands> right{};
        float preampLinear = 1.0F;
    };

    void rebuild(int slot) noexcept;
    /// Rebuilds the private back slot and publishes it through the triple buffer.
    void publish() noexcept;
    /// Audio thread: takes the newest published bank when the middle slot is flagged.
    void adoptLatest() noexcept;

    std::array<float, kEqBands> bandDb_{};
    float preampDb_ = 0.0F;
    std::atomic<bool> enabled_{false};
    // Set on every enable/disable toggle; the audio thread clears its filter memory once.
    std::atomic<bool> resetPending_{false};

    std::array<Bank, 3> banks_{};
    std::atomic<std::uint32_t> middle_{0}; // slot index | kNewFlag
    int back_ = 1;                         // writer-private
    int front_ = 2;                        // reader-private

    // Audio-private filter memory, one z1/z2 pair per band and channel.
    std::array<float, kEqBands> z1L_{}, z2L_{}, z1R_{}, z2R_{};
};

} // namespace cadence
