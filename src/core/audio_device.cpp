#include "audio_device.hpp"

#include "logging.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace cadence {

struct DeviceOutput::Impl {
    ma_context context{};
    ma_device device{};
    bool contextOk = false;
    bool deviceInit = false;
    std::atomic<bool> running{false};
    std::atomic<bool> stopping{false};
    int requestedIndex = -1;

    // Device lifecycle (context + init/start/stop) and the published device list are guarded
    // separately: opening a device can take tens of milliseconds and must not stall the UI poll.
    mutable std::mutex mutex;
    mutable std::mutex listMutex;
    std::vector<ma_device_info> infos;
    std::vector<AudioDevice> list;

    std::atomic<std::shared_ptr<RenderFn>> render;
    std::atomic<std::shared_ptr<LostFn>> lost;

    ~Impl() {
        stopLocked();
        if (contextOk)
            ma_context_uninit(&context);
    }

    static void dataCallback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        const auto fn = self ? self->render.load(std::memory_order_acquire) : nullptr;
        if (fn && *fn)
            (*fn)(static_cast<float*>(out), frames);
        else
            std::memset(out, 0, frames * kChannels * sizeof(float));
    }

    static void notificationCallback(const ma_device_notification* n) {
        auto* self = static_cast<Impl*>(n->pDevice ? n->pDevice->pUserData : nullptr);
        if (!self)
            return;
        const auto lost = self->lost.load(std::memory_order_acquire);
        if (!lost || !*lost || self->stopping.load(std::memory_order_acquire))
            return;
        switch (n->type) {
        case ma_device_notification_type_stopped:
        case ma_device_notification_type_interruption_began:
        case ma_device_notification_type_interruption_ended:
            log(LogLevel::Warning, "audio device stopped or interrupted");
            (*lost)();
            break;
        case ma_device_notification_type_rerouted:
            log(LogLevel::Info, "audio device rerouted");
            (*lost)();
            break;
        default:
            break;
        }
    }

    void enumerateLocked() {
        std::vector<ma_device_info> newInfos;
        std::vector<AudioDevice> newList;
        if (contextOk) {
            ma_device_info* playback = nullptr;
            ma_uint32 count = 0;
            if (ma_context_get_devices(&context, &playback, &count, nullptr, nullptr) != MA_SUCCESS) {
                log(LogLevel::Warning, "could not enumerate playback devices");
            } else {
                for (ma_uint32 i = 0; i < count; ++i) {
                    newInfos.push_back(playback[i]);
                    newList.push_back({playback[i].name, playback[i].isDefault != 0});
                }
            }
        }
        {
            std::lock_guard lock(listMutex);
            infos = std::move(newInfos);
            list = std::move(newList);
        }
    }

    void stopLocked() {
        if (!deviceInit) {
            running.store(false);
            return;
        }
        stopping.store(true, std::memory_order_release);
        ma_device_uninit(&device); // joins the callback
        deviceInit = false;
        running.store(false);
        stopping.store(false, std::memory_order_release);
    }

    bool startLocked(int index) {
        if (!contextOk)
            return false;
        stopLocked();
        enumerateLocked();
        requestedIndex = index;

        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = kChannels;
        cfg.sampleRate = kSampleRate;
        cfg.periodSizeInMilliseconds = 10;
        cfg.dataCallback = &Impl::dataCallback;
        cfg.notificationCallback = &Impl::notificationCallback;
        cfg.pUserData = this;
        if (index >= 0 && static_cast<std::size_t>(index) < infos.size())
            cfg.playback.pDeviceID = &infos[static_cast<std::size_t>(index)].id;

        if (ma_device_init(&context, &cfg, &device) != MA_SUCCESS) {
            logf(LogLevel::Error, "could not open output device (index {})", index);
            return false;
        }
        deviceInit = true;
        running.store(true, std::memory_order_release);
        if (ma_device_start(&device) != MA_SUCCESS) {
            log(LogLevel::Error, "could not start output device");
            stopLocked();
            return false;
        }
        return true;
    }
};

DeviceOutput::DeviceOutput() : d_(std::make_unique<Impl>()) {
    // Tests and headless CI can force miniaudio's real-time null backend with
    // CADENCE_AUDIO_BACKEND=null instead of requiring sound hardware.
    const char* backend = std::getenv("CADENCE_AUDIO_BACKEND");
    const ma_backend nullBackend = ma_backend_null;
    const ma_result result = (backend && std::strcmp(backend, "null") == 0)
                                 ? ma_context_init(&nullBackend, 1, nullptr, &d_->context)
                                 : ma_context_init(nullptr, 0, nullptr, &d_->context);
    if (result == MA_SUCCESS) {
        d_->contextOk = true;
        d_->enumerateLocked();
    } else {
        log(LogLevel::Error, "audio backend could not be initialised");
    }
}

DeviceOutput::~DeviceOutput() = default;

bool DeviceOutput::available() const {
    return d_->contextOk;
}

void DeviceOutput::setRenderCallback(RenderFn fn) {
    d_->render.store(std::make_shared<RenderFn>(std::move(fn)), std::memory_order_release);
}

void DeviceOutput::setLostCallback(LostFn fn) {
    d_->lost.store(std::make_shared<LostFn>(std::move(fn)), std::memory_order_release);
}

void DeviceOutput::refresh() {
    std::lock_guard lock(d_->mutex);
    d_->enumerateLocked();
}

std::vector<AudioDevice> DeviceOutput::devices() const {
    std::lock_guard lock(d_->listMutex);
    return d_->list;
}

bool DeviceOutput::start(int index) {
    std::lock_guard lock(d_->mutex);
    return d_->startLocked(index);
}

void DeviceOutput::stop() {
    std::lock_guard lock(d_->mutex);
    d_->stopLocked();
}

bool DeviceOutput::running() const {
    return d_->running.load(std::memory_order_acquire);
}

} // namespace cadence
