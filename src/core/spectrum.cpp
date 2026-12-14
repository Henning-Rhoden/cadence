#include "spectrum.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>
#include <thread>

namespace cadence {

namespace {
constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kMinHz = 40.0F;
constexpr float kMaxHz = 16000.0F;
constexpr float kFloorDb = -72.0F;
constexpr float kCeilDb = -6.0F;
constexpr float kRelease = 0.82F;   // per analysis step (~50 steps/s)
constexpr std::uint32_t kHop = 960; // analyze ~every 20 ms at 48 kHz

float bandEdge(int band) {
    const float t = static_cast<float>(band) / static_cast<float>(kSpectrumBands);
    return kMinHz * std::pow(kMaxHz / kMinHz, t);
}
} // namespace

SpectrumAnalyzer::SpectrumAnalyzer() : scratch_(kInputFrames * 2), input_(kInputFrames * 2) {
    for (std::size_t i = 0; i < kWindow; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kWindow - 1);
        window_[i] = 0.5F - 0.5F * std::cos(2.0F * kPi * t);
    }

    // Map every FFT bin below Nyquist to the band that contains its frequency.
    binBand_.fill(-1);
    for (std::size_t bin = 1; bin < kWindow / 2; ++bin) {
        const float hz =
            static_cast<float>(bin) * static_cast<float>(kSampleRate) / static_cast<float>(kWindow);
        if (hz < kMinHz || hz > kMaxHz)
            continue;
        int band = 0;
        while (band + 1 < kSpectrumBands && hz >= bandEdge(band + 1))
            ++band;
        binBand_[bin] = static_cast<std::int16_t>(band);
    }

    for (auto& p : published_)
        p.store(0.0F, std::memory_order_relaxed);
}

SpectrumAnalyzer::~SpectrumAnalyzer() {
    stop();
}

void SpectrumAnalyzer::start() {
    if (worker_.joinable())
        return;
    worker_ = std::jthread([this](const std::stop_token& st) { run(st); });
}

void SpectrumAnalyzer::stop() {
    if (!worker_.joinable())
        return;
    worker_.request_stop();
    worker_.join();
}

void SpectrumAnalyzer::feed(const float* interleaved, std::size_t frames) noexcept {
    if (!interleaved || frames == 0)
        return;
    const auto head = inHead_.load(std::memory_order_relaxed);
    const auto tail = inTail_.load(std::memory_order_acquire);
    const auto usedFrames = static_cast<std::size_t>(head - tail) / 2;
    if (usedFrames >= kInputFrames)
        return; // worker is behind: drop, the visualizer must never stall the output
    frames = std::min(frames, kInputFrames - usedFrames);
    const std::size_t start = static_cast<std::size_t>(head) & (kInputMask * 2);
    const std::size_t samples = frames * 2;
    const std::size_t first = std::min(samples, kInputFrames * 2 - start);
    std::memcpy(input_.data() + start, interleaved, first * sizeof(float));
    if (samples > first)
        std::memcpy(input_.data(), interleaved + first, (samples - first) * sizeof(float));
    inHead_.store(head + samples, std::memory_order_release);
}

std::size_t SpectrumAnalyzer::drain() noexcept {
    const auto tail = inTail_.load(std::memory_order_relaxed);
    const auto head = inHead_.load(std::memory_order_acquire);
    const auto samples = static_cast<std::size_t>(head - tail);
    if (samples == 0)
        return 0;
    const std::size_t start = static_cast<std::size_t>(tail) & (kInputMask * 2);
    const std::size_t first = std::min(samples, kInputFrames * 2 - start);
    std::memcpy(scratch_.data(), input_.data() + start, first * sizeof(float));
    if (samples > first)
        std::memcpy(scratch_.data() + first, input_.data(), (samples - first) * sizeof(float));
    inTail_.store(tail + samples, std::memory_order_release);
    return samples / 2;
}

void SpectrumAnalyzer::run(const std::stop_token& st) noexcept {
    while (!st.stop_requested()) {
        const auto frames = drain();
        if (frames > 0) {
            consume(scratch_.data(), frames);
            publish();
        } else {
            idle();
            publish();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void SpectrumAnalyzer::consume(const float* interleaved, std::size_t frames) noexcept {
    for (std::size_t i = 0; i < frames; ++i) {
        history_[write_] = 0.5F * (interleaved[i * 2] + interleaved[i * 2 + 1]);
        write_ = (write_ + 1) % kWindow;
    }
    pending_ += static_cast<std::uint32_t>(frames);
    if (pending_ >= kHop) {
        pending_ = 0;
        analyze();
    }
}

void SpectrumAnalyzer::push(const float* interleaved, std::size_t frames) noexcept {
    if (!interleaved || frames == 0)
        return;
    consume(interleaved, frames);
}

void SpectrumAnalyzer::idle() noexcept {
    for (auto& v : smoothed_)
        v *= kRelease;
}

void SpectrumAnalyzer::publish() noexcept {
    for (int i = 0; i < kSpectrumBands; ++i)
        published_[static_cast<std::size_t>(i)].store(smoothed_[static_cast<std::size_t>(i)],
                                                      std::memory_order_relaxed);
}

std::array<float, kSpectrumBands> SpectrumAnalyzer::bands() const noexcept {
    std::array<float, kSpectrumBands> out{};
    for (int i = 0; i < kSpectrumBands; ++i)
        out[static_cast<std::size_t>(i)] =
            published_[static_cast<std::size_t>(i)].load(std::memory_order_relaxed);
    return out;
}

void SpectrumAnalyzer::analyze() noexcept {
    // Oldest sample first: write_ points at the next slot to be overwritten.
    for (std::size_t i = 0; i < kWindow; ++i) {
        const std::size_t idx = (write_ + i) % kWindow;
        re_[i] = history_[idx] * window_[i];
        im_[i] = 0.0F;
    }

    // Iterative radix-2 Cooley-Tukey FFT.
    for (std::size_t i = 1, j = 0; i < kWindow; ++i) {
        std::size_t bit = kWindow >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re_[i], re_[j]);
            std::swap(im_[i], im_[j]);
        }
    }
    for (std::size_t len = 2; len <= kWindow; len <<= 1) {
        const float angle = -2.0F * kPi / static_cast<float>(len);
        const float wRe = std::cos(angle);
        const float wIm = std::sin(angle);
        for (std::size_t i = 0; i < kWindow; i += len) {
            float curRe = 1.0F;
            float curIm = 0.0F;
            for (std::size_t k = 0; k < len / 2; ++k) {
                const std::size_t a = i + k;
                const std::size_t b = a + len / 2;
                const float tRe = re_[b] * curRe - im_[b] * curIm;
                const float tIm = re_[b] * curIm + im_[b] * curRe;
                re_[b] = re_[a] - tRe;
                im_[b] = im_[a] - tIm;
                re_[a] += tRe;
                im_[a] += tIm;
                const float nextRe = curRe * wRe - curIm * wIm;
                curIm = curRe * wIm + curIm * wRe;
                curRe = nextRe;
            }
        }
    }

    std::array<float, kSpectrumBands> target{};
    for (std::size_t bin = 1; bin < kWindow / 2; ++bin) {
        const int band = binBand_[bin];
        if (band < 0)
            continue;
        const float mag =
            std::sqrt(re_[bin] * re_[bin] + im_[bin] * im_[bin]) * 2.0F / static_cast<float>(kWindow);
        const float db = 20.0F * std::log10(mag + 1.0e-9F);
        const float norm = std::clamp((db - kFloorDb) / (kCeilDb - kFloorDb), 0.0F, 1.0F);
        auto& slot = target[static_cast<std::size_t>(band)];
        slot = std::max(slot, norm);
    }

    for (std::size_t i = 0; i < kSpectrumBands; ++i) {
        float v = target[i];
        // Lift the low end a little: the spectrum falls off naturally towards the treble.
        v *= 1.0F + 0.35F * (1.0F - static_cast<float>(i) / static_cast<float>(kSpectrumBands));
        auto& s = smoothed_[i];
        s = v > s ? v : s * kRelease;
    }
}

} // namespace cadence
