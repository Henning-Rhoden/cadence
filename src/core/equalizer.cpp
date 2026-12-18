#include "equalizer.hpp"

#include "types.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>
#include <thread>

namespace cadence {

Biquad Biquad::peaking(float sampleRate, float freq, float gainDb, float Q) noexcept {
    Biquad b;
    if (std::fabs(gainDb) < 0.01F || freq <= 0.f || sampleRate <= 0.f) {
        // unity
        return b;
    }
    const float A = std::pow(10.0F, gainDb / 40.0F);
    const float w0 = 2.0F * std::numbers::pi_v<float> * freq / sampleRate;
    const float cosw = std::cos(w0);
    const float sinw = std::sin(w0);
    const float alpha = sinw / (2.0F * std::max(Q, 0.1F));

    const float b0 = 1.0F + alpha * A;
    const float b1 = -2.0F * cosw;
    const float b2 = 1.0F - alpha * A;
    const float a0 = 1.0F + alpha / A;
    const float a1 = -2.0F * cosw;
    const float a2 = 1.0F - alpha / A;

    b.b0 = b0 / a0;
    b.b1 = b1 / a0;
    b.b2 = b2 / a0;
    b.a1 = a1 / a0;
    b.a2 = a2 / a0;
    return b;
}

namespace {

constexpr float kQ = 1.41F; // ~1-octave graphic bands
constexpr std::uint32_t kNewFlag = 1U << 2;
constexpr std::uint32_t kSlotMask = 0x3U;

struct Preset {
    const char* name;
    std::array<float, kEqBands> bands; // dB
    float preamp;
};

// Presets are deliberate audible curves, not near-flat trims: the previous table was so gentle
// (Jazz and Classical stayed within 2 dB of flat) that switching to those presets sounded like
// nothing happened. The preamp gives back the headroom the boosts take.
constexpr Preset kPresets[] = {
    {"Flat", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0},
    {"Pop", {2, 2, 1, 2, 3, 3, 1, 0, 2, 3}, -1},
    {"Bass Boost", {8, 7, 5, 3, 1, 0, 0, 0, 0, 0}, -3},
    {"Treble Boost", {0, 0, 0, 0, 0, 2, 4, 6, 7, 8}, -3},
    {"Vocal", {-6, -5, -2, 3, 5, 5, 4, 2, -1, -3}, -2},
    {"Rock", {6, 5, 3, 0, -3, 1, 3, 5, 6, 5}, -3},
    {"Electronic", {7, 6, 2, 0, -3, 1, 3, 5, 7, 8}, -3},
    {"Classical", {0, 0, 0, 0, -1, -2, -3, -4, -5, -6}, 2},
    {"Soft", {4, 3, 1, 0, -2, -2, 0, 2, 3, 4}, -2},
    {"Loudness", {8, 6, 1, -3, -5, -4, 0, 4, 7, 8}, -3},
    {"Acoustic", {4, 3, 2, 1, 1, 2, 3, 3, 2, 2}, -2},
    {"Metal", {6, 4, 0, -4, -3, 2, 5, 7, 8, 6}, -3},
    {"Jazz", {5, 4, 2, 0, 2, 1, -1, -2, -3, -3}, -2},
};

} // namespace

Equalizer::Equalizer() {
    bandDb_.fill(0.0F);
    // All three slots start flat: front_ is already valid for the first audio block.
    rebuild(0);
    rebuild(1);
    rebuild(2);
}

void Equalizer::setEnabled(bool on) noexcept {
    if (enabled_.exchange(on, std::memory_order_relaxed) == on)
        return;
    // Switching the EQ on or off changes the signal path. Clear the filter memory on the next
    // audio block so stale state from before the toggle cannot produce a click.
    resetPending_.store(true, std::memory_order_relaxed);
}

void Equalizer::publish() noexcept {
    // Writer side of the triple buffer: fill the private back slot, then hand it to the middle
    // slot and take whatever middle held as the new back slot. The audio thread never reads a
    // slot the writer owns, so no bank can be overwritten while it is in use.
    rebuild(back_);
    const auto old =
        middle_.exchange(static_cast<std::uint32_t>(back_) | kNewFlag, std::memory_order_acq_rel);
    back_ = static_cast<int>(old & kSlotMask);
}

void Equalizer::adoptLatest() noexcept {
    // Reader side: swap only when a new bank is flagged. The exchanged middle value becomes the
    // next front slot; the writer will not touch it until the next publisher exchange.
    const auto middle = middle_.load(std::memory_order_acquire);
    if ((middle & kNewFlag) == 0)
        return;
    const auto old = middle_.exchange(static_cast<std::uint32_t>(front_), std::memory_order_acq_rel);
    front_ = static_cast<int>(old & kSlotMask);
}

void Equalizer::setPreampDb(float db) noexcept {
    preampDb_ = std::clamp(db, -12.0F, 12.0F);
    publish();
}

void Equalizer::setBandDb(int band, float db) noexcept {
    if (band < 0 || band >= kEqBands)
        return;
    bandDb_[static_cast<std::size_t>(band)] = std::clamp(db, -12.0F, 12.0F);
    publish();
}

float Equalizer::bandDb(int band) const noexcept {
    if (band < 0 || band >= kEqBands)
        return 0.0F;
    return bandDb_[static_cast<std::size_t>(band)];
}

bool Equalizer::applyPreset(std::string_view name) {
    for (const auto& p : kPresets) {
        if (name == p.name) {
            bandDb_ = p.bands;
            preampDb_ = p.preamp;
            publish();
            return true;
        }
    }
    return false;
}

std::vector<std::string> Equalizer::presetNames() {
    std::vector<std::string> out;
    out.reserve(std::size(kPresets));
    for (const auto& p : kPresets)
        out.emplace_back(p.name);
    return out;
}

std::array<float, kEqBands + 1> Equalizer::gainsDb() const noexcept {
    std::array<float, kEqBands + 1> g{};
    g[0] = preampDb_;
    for (int i = 0; i < kEqBands; ++i)
        g[static_cast<std::size_t>(i + 1)] = bandDb_[static_cast<std::size_t>(i)];
    return g;
}

void Equalizer::setGainsDb(const std::array<float, kEqBands + 1>& gains) noexcept {
    preampDb_ = std::clamp(gains[0], -12.0F, 12.0F);
    for (int i = 0; i < kEqBands; ++i)
        bandDb_[static_cast<std::size_t>(i)] =
            std::clamp(gains[static_cast<std::size_t>(i + 1)], -12.0F, 12.0F);
    publish();
}

void Equalizer::rebuild(int slot) noexcept {
    auto& bank = banks_[static_cast<std::size_t>(slot)];
    // This slot is writer-private: filter state lives in the audio thread, so no live sample
    // memory is ever touched here.
    for (int i = 0; i < kEqBands; ++i) {
        const float f = kEqFrequencies[static_cast<std::size_t>(i)];
        const float g = bandDb_[static_cast<std::size_t>(i)];
        const auto c = Biquad::peaking(static_cast<float>(kSampleRate), f, g, kQ);
        auto& L = bank.left[static_cast<std::size_t>(i)];
        auto& R = bank.right[static_cast<std::size_t>(i)];
        L.b0 = c.b0;
        L.b1 = c.b1;
        L.b2 = c.b2;
        L.a1 = c.a1;
        L.a2 = c.a2;
        R.b0 = c.b0;
        R.b1 = c.b1;
        R.b2 = c.b2;
        R.a1 = c.a1;
        R.a2 = c.a2;
    }
    bank.preampLinear = std::pow(10.0F, preampDb_ / 20.0F);
}

void Equalizer::process(float* interleaved, std::size_t frames) noexcept {
    if (!enabled_.load(std::memory_order_relaxed))
        return;
    if (!interleaved || frames == 0)
        return;

    adoptLatest();
    if (resetPending_.exchange(false, std::memory_order_acquire))
        resetState();
    const Bank& bank = banks_[static_cast<std::size_t>(front_)];
    const float preamp = bank.preampLinear;

    for (std::size_t i = 0; i < frames; ++i) {
        float L = interleaved[i * 2] * preamp;
        float R = interleaved[i * 2 + 1] * preamp;
        for (int b = 0; b < kEqBands; ++b) {
            const auto idx = static_cast<std::size_t>(b);
            const auto& cl = bank.left[idx];
            const auto& cr = bank.right[idx];
            const float yl = cl.b0 * L + z1L_[idx];
            z1L_[idx] = cl.b1 * L - cl.a1 * yl + z2L_[idx];
            z2L_[idx] = cl.b2 * L - cl.a2 * yl;
            L = yl;
            const float yr = cr.b0 * R + z1R_[idx];
            z1R_[idx] = cr.b1 * R - cr.a1 * yr + z2R_[idx];
            z2R_[idx] = cr.b2 * R - cr.a2 * yr;
            R = yr;
        }
        interleaved[i * 2] = L;
        interleaved[i * 2 + 1] = R;
    }
}

void Equalizer::resetState() noexcept {
    z1L_.fill(0.0F);
    z2L_.fill(0.0F);
    z1R_.fill(0.0F);
    z2R_.fill(0.0F);
}

} // namespace cadence
