#pragma once
#include "types.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace cadence {

/// Owns the miniaudio context + playback device. All methods are thread-safe; start/stop/refresh
/// are called from the decode thread, devices() from the UI thread.
class DeviceOutput {
  public:
    using RenderFn = std::function<void(float* out, std::size_t frames)>;
    using LostFn = std::function<void()>;

    DeviceOutput();
    ~DeviceOutput();
    DeviceOutput(const DeviceOutput&) = delete;
    DeviceOutput& operator=(const DeviceOutput&) = delete;

    [[nodiscard]] bool available() const;
    void setRenderCallback(RenderFn fn);
    void setLostCallback(LostFn fn);

    /// Re-enumerates playback devices. Thread-safe; used for hotplug refresh.
    void refresh();
    [[nodiscard]] std::vector<AudioDevice> devices() const;

    /// Starts (or restarts) the device. `index` < 0 selects the system default.
    bool start(int index);
    void stop();
    [[nodiscard]] bool running() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

} // namespace cadence
