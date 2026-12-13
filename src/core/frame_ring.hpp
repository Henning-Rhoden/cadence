#pragma once
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace cadence {

/// Lock-free single-producer / single-consumer ring buffer of interleaved stereo float frames.
/// Counters are monotonic 64-bit values (never wrap in practice), which also gives us a
/// sample-accurate play clock: readCount() == number of frames consumed (or dropped) so far.
///
/// Thread rules:
///   * write()          – producer (decode thread) only.
///   * read()/discardAll() – consumer (audio callback) only.
/// discardAll() must never be called from the producer while the consumer can run; the engine
/// stops the device before dropping from the decode thread.
class FrameRing {
  public:
    static constexpr std::size_t kChannels = 2;

    explicit FrameRing(std::size_t capacityFrames)
        : cap_(std::bit_ceil(std::max<std::size_t>(capacityFrames, 2))), mask_(cap_ - 1),
          buf_(cap_ * kChannels) {}

    [[nodiscard]] std::size_t capacity() const noexcept { return cap_; }

    // --- producer side ---
    [[nodiscard]] std::size_t writable() const noexcept {
        return cap_ - static_cast<std::size_t>(head_.load(std::memory_order_relaxed) -
                                               tail_.load(std::memory_order_acquire));
    }

    /// Convenience overload: takes the whole interleaved buffer.
    std::size_t write(std::span<const float> samples) noexcept {
        return write(samples.data(), samples.size() / kChannels);
    }

    std::size_t write(const float* src, std::size_t frames) noexcept {
        const auto head = head_.load(std::memory_order_relaxed);
        frames = std::min(frames, writable());
        if (frames == 0)
            return 0;
        const auto start = static_cast<std::size_t>(head & mask_);
        const auto first = std::min(frames, cap_ - start);
        std::memcpy(buf_.data() + start * kChannels, src, first * kChannels * sizeof(float));
        if (frames > first)
            std::memcpy(buf_.data(), src + first * kChannels, (frames - first) * kChannels * sizeof(float));
        head_.store(head + frames, std::memory_order_release);
        return frames;
    }

    // --- consumer side (audio callback) ---
    [[nodiscard]] std::size_t readable() const noexcept {
        return static_cast<std::size_t>(head_.load(std::memory_order_acquire) -
                                        tail_.load(std::memory_order_relaxed));
    }

    /// Convenience overload: fills as much of the interleaved buffer as is available.
    std::size_t read(std::span<float> samples) noexcept {
        return read(samples.data(), samples.size() / kChannels);
    }

    std::size_t read(float* dst, std::size_t frames) noexcept {
        const auto tail = tail_.load(std::memory_order_relaxed);
        frames = std::min(frames, readable());
        if (frames == 0)
            return 0;
        const auto start = static_cast<std::size_t>(tail & mask_);
        const auto first = std::min(frames, cap_ - start);
        std::memcpy(dst, buf_.data() + start * kChannels, first * kChannels * sizeof(float));
        if (frames > first)
            std::memcpy(dst + first * kChannels, buf_.data(), (frames - first) * kChannels * sizeof(float));
        tail_.store(tail + frames, std::memory_order_release);
        return frames;
    }

    /// Consumer only: discard everything currently buffered.
    std::size_t discardAll() noexcept {
        const auto head = head_.load(std::memory_order_acquire);
        const auto dropped = static_cast<std::size_t>(head - tail_.load(std::memory_order_relaxed));
        tail_.store(head, std::memory_order_release);
        return dropped;
    }

    [[nodiscard]] std::uint64_t readCount() const noexcept { return tail_.load(std::memory_order_acquire); }
    [[nodiscard]] std::uint64_t writeCount() const noexcept { return head_.load(std::memory_order_acquire); }

  private:
    std::size_t cap_;
    std::size_t mask_;
    std::vector<float> buf_;
    alignas(64) std::atomic<std::uint64_t> head_{0};
    alignas(64) std::atomic<std::uint64_t> tail_{0};
};

} // namespace cadence
