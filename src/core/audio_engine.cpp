#include "audio_engine.hpp"

#include "audio_device.hpp"
#include "crossfade.hpp"
#include "decoder.hpp"
#include "equalizer.hpp"
#include "frame_ring.hpp"
#include "logging.hpp"
#include "segment_table.hpp"
#include "spectrum.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <limits>
#include <mutex>
#include <stop_token>
#include <thread>
#include <variant>

namespace cadence {

using namespace std::chrono_literals;

namespace {

struct CmdLoad {
    TrackUid uid = 0;
    std::string path;
    bool autoplay = false;
    std::int64_t startMs = 0;
};
struct CmdSetNext {
    TrackUid uid = 0;
    std::string path;
};
struct CmdClearNext {};
struct CmdPlay {};
struct CmdPause {};
struct CmdStop {};
struct CmdSeek {
    std::int64_t ms = 0;
};
struct CmdDevice {
    int index = -1;
};
struct CmdRefreshDevices {};
using Command = std::variant<CmdLoad, CmdSetNext, CmdClearNext, CmdPlay, CmdPause, CmdStop, CmdSeek,
                             CmdDevice, CmdRefreshDevices>;

// ~10.9 s @ 48 kHz — enough for 6 s crossfade + gapless headroom
constexpr std::size_t kRingFrames = 1U << 19;
constexpr std::size_t kFadeFrames = 480;  // 10 ms click-free pause/resume
constexpr std::size_t kWriteChunk = 8192; // do not decode below this many writable frames
constexpr int kMaxCrossfadeMs = 6000;

} // namespace

struct AudioEngine::Impl {
    // --- lock-free plumbing ---
    FrameRing ring{kRingFrames};
    // Commands are produced by the UI thread only and drained by the decode thread. A deque
    // guarded by a mutex replaces the fixed-size lock-free queue: enqueue never waits or drops
    // a command, even if the decode thread is blocked in a slow open (network mount).
    std::mutex commandMutex;
    std::deque<Command> commands;
    // Events are rare (errors, queue end) and posted from the decode thread (or during
    // construction). A short mutex-guarded deque never blocks the decode thread on a full queue
    // and never drops an event; the audio callback never touches it.
    std::mutex eventMutex;
    std::deque<EngineEvent> events;

    // --- atomics shared with the audio callback ---
    std::atomic<PlayState> state{PlayState::Stopped};
    std::atomic<float> volume{1.0F};
    std::atomic<bool> muted{false};
    std::atomic<float> level{0.0F};
    SpectrumAnalyzer spectrum;
    std::atomic<bool> flushReq{false};
    std::atomic<bool> flushAck{false};
    std::atomic<bool> fadeInReq{false};
    std::atomic<bool> deviceLost{false};
    // ReplayGain: precomputed linear multiplier (includes mode + preamp + peak protection)
    std::atomic<float> rgLinear{1.0F};
    std::atomic<float> rgAppliedDb{0.0F};

    // --- ReplayGain source values (UI / control thread writes, decode may read) ---
    std::atomic<std::uint8_t> rgMode{static_cast<std::uint8_t>(ReplayGainMode::Album)};
    std::atomic<float> rgPreampDb{0.0F};
    std::atomic<float> rgTrackGainDb{std::numeric_limits<float>::quiet_NaN()};
    std::atomic<float> rgTrackPeak{std::numeric_limits<float>::quiet_NaN()};
    std::atomic<float> rgAlbumGainDb{std::numeric_limits<float>::quiet_NaN()};
    std::atomic<float> rgAlbumPeak{std::numeric_limits<float>::quiet_NaN()};

    // --- callback-local state ---
    float gain = 0.0F;
    bool lastPlaying = false;

    void recomputeReplayGain() {
        const auto mode = static_cast<ReplayGainMode>(rgMode.load(std::memory_order_relaxed));
        const float preamp = rgPreampDb.load(std::memory_order_relaxed);
        float gainDb = 0.0F;
        float peak = std::numeric_limits<float>::quiet_NaN();

        if (mode != ReplayGainMode::Off) {
            const float trackG = rgTrackGainDb.load(std::memory_order_relaxed);
            const float albumG = rgAlbumGainDb.load(std::memory_order_relaxed);
            const float trackP = rgTrackPeak.load(std::memory_order_relaxed);
            const float albumP = rgAlbumPeak.load(std::memory_order_relaxed);

            if (mode == ReplayGainMode::Album) {
                if (!std::isnan(albumG)) {
                    gainDb = albumG;
                    peak = albumP;
                } else if (!std::isnan(trackG)) {
                    gainDb = trackG;
                    peak = trackP;
                }
            } else { // Track
                if (!std::isnan(trackG)) {
                    gainDb = trackG;
                    peak = trackP;
                } else if (!std::isnan(albumG)) {
                    gainDb = albumG;
                    peak = albumP;
                }
            }
        }

        const float totalDb = gainDb + preamp;
        float linear = std::pow(10.0F, totalDb / 20.0F);
        float appliedDb = totalDb;

        // Peak protection: avoid clipping when true peak is known. The UI shows the
        // gain that is actually applied, not the tag value before limiting.
        if (!std::isnan(peak) && peak > 0.0F && linear * peak > 1.0F) {
            linear = 1.0F / peak;
            appliedDb = 20.0F * std::log10(std::max(linear, 1.0e-8F));
        }

        rgLinear.store(linear, std::memory_order_relaxed);
        rgAppliedDb.store(appliedDb, std::memory_order_relaxed);
    }

    // --- equalizer (process in callback after read, before volume) ---
    Equalizer eq;

    // --- segment table (decode thread writes, UI reads) ---
    SegmentTable segments;

    // --- output device ---
    DeviceOutput device;
    int requestedDevice = -1;

    // --- decode-thread state ---
    std::unique_ptr<Decoder> current;
    TrackUid currentUid = 0;
    TrackUid nextUid = 0;
    std::string nextPath;
    std::vector<float> pending;
    std::size_t pendingOff = 0;
    bool draining = false; // decoder exhausted, waiting for ring to run dry

    // --- crossfade (decode-thread owned; 0 ms = off) ---
    std::atomic<int> crossfadeMs{0};
    std::unique_ptr<Decoder> xfadeNext; // B while still finishing A
    TrackUid xfadeNextUid = 0;
    std::string xfadeNextPath;
    std::int64_t trackFramesProduced = 0; // frames written for current track
    std::int64_t trackDurationFrames = 0;
    bool inCrossfade = false;
    std::int64_t xfadeTotalFrames = 0;
    std::int64_t xfadeDoneFrames = 0;
    std::vector<float> xfadeA;
    std::vector<float> xfadeB;
    std::size_t xfadeAOff = 0;
    std::size_t xfadeBOff = 0;
    bool xfadeAEof = false;
    bool xfadeBEof = false;
    // Lookahead for exact crossfades: while a follower is scheduled, the last frames of the
    // current track are held back until its decoder really reports EOF. This keeps the fade
    // anchored to the audible end even when the container duration is wrong or missing.
    std::vector<float> tail;
    std::size_t tailOff = 0;
    bool tailEof = false;

    void resetCrossfade() {
        xfadeNext.reset();
        xfadeNextUid = 0;
        xfadeNextPath.clear();
        inCrossfade = false;
        xfadeTotalFrames = 0;
        xfadeDoneFrames = 0;
        xfadeA.clear();
        xfadeB.clear();
        xfadeAOff = 0;
        xfadeBOff = 0;
        xfadeAEof = false;
        xfadeBEof = false;
        tail.clear();
        tailOff = 0;
        tailEof = false;
    }

    [[nodiscard]] int effectiveCrossfadeFrames() const {
        const int ms = crossfadeMs.load(std::memory_order_relaxed);
        if (ms <= 0)
            return 0;
        return static_cast<int>((static_cast<std::int64_t>(ms) * kSampleRate) / 1000);
    }

    static void dropConsumed(std::vector<float>& buf, std::size_t& offset) {
        if (offset == 0)
            return;
        if (offset >= buf.size()) {
            buf.clear();
            offset = 0;
            return;
        }
        if (offset >= 16384) { // compact rarely, not on every packet
            buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(offset));
            offset = 0;
        }
    }

    [[nodiscard]] static std::size_t framesAvailable(const std::vector<float>& buf, std::size_t offset) {
        return (buf.size() - offset) / kChannels;
    }

    std::jthread worker;
    std::mutex cvMutex;
    std::condition_variable cv;

    Impl() {
        device.setRenderCallback([this](float* out, std::size_t frames) { onAudio(out, frames); });
        device.setLostCallback([this] { deviceLost.store(true, std::memory_order_release); });
        if (!device.available()) {
            postError(EngineError::AudioBackendUnavailable);
        } else if (!device.start(-1)) {
            postError(EngineError::OutputDeviceOpen);
        }
        spectrum.start();
        worker = std::jthread([this](const std::stop_token& st) { run(st); });
    }

    ~Impl() {
        worker.request_stop();
        cv.notify_all();
        if (worker.joinable())
            worker.join();
        device.stop();
        spectrum.stop();
    }

    void post(EngineEvent e) {
        const std::lock_guard lk(eventMutex);
        events.push_back(std::move(e));
    }
    void postError(EngineError code, TrackUid uid = 0, std::string detail = {}) {
        post({EngineEvent::Kind::Error, uid, code, std::move(detail)});
    }
    void wake() { cv.notify_one(); }
    void send(const Command& c) {
        {
            const std::lock_guard lk(commandMutex);
            commands.push_back(c);
        }
        wake();
    }

    // ---------------------------------------------------------- audio thread
    void onAudio(float* out, std::size_t frames) noexcept {
        if (flushReq.exchange(false, std::memory_order_acq_rel)) {
            ring.discardAll();
            fadeInReq.store(true, std::memory_order_release);
            flushAck.store(true, std::memory_order_release);
        }
        const bool playing = state.load(std::memory_order_relaxed) == PlayState::Playing;
        std::size_t got = 0;
        if (playing) {
            got = ring.read(out, frames);
        } else if (lastPlaying) { // fade-out, keeps consuming for 10 ms
            got = ring.read(out, std::min(frames, kFadeFrames));
            for (std::size_t i = 0; i < got; ++i) {
                const float g = (got > 1) ? 1.0F - static_cast<float>(i) / static_cast<float>(got - 1) : 0.0F;
                out[i * 2] *= g;
                out[i * 2 + 1] *= g;
            }
        }
        if (got > 0 && fadeInReq.exchange(false, std::memory_order_acq_rel)) {
            const auto n = std::min(got, kFadeFrames);
            for (std::size_t i = 0; i < n; ++i) {
                const float g = static_cast<float>(i + 1) / static_cast<float>(n);
                out[i * 2] *= g;
                out[i * 2 + 1] *= g;
            }
        }
        lastPlaying = playing;
        if (got < frames)
            std::memset(out + got * 2, 0, (frames - got) * 2 * sizeof(float));

        // 10-band graphic EQ (before volume / ReplayGain)
        if (got > 0)
            eq.process(out, got);

        // volume (perceptual curve) × ReplayGain, with per-block ramp to avoid zipper noise
        const float v = volume.load(std::memory_order_relaxed);
        const float rg = rgLinear.load(std::memory_order_relaxed);
        const float target = muted.load(std::memory_order_relaxed) ? 0.0F : (v * v * rg);
        const float step = (target - gain) / static_cast<float>(frames);
        float peak = 0.0F;
        for (std::size_t i = 0; i < frames; ++i) {
            gain += step;
            const float l = std::clamp(out[i * 2] * gain, -1.0F, 1.0F);
            const float r = std::clamp(out[i * 2 + 1] * gain, -1.0F, 1.0F);
            out[i * 2] = l;
            out[i * 2 + 1] = r;
            // Meter what is actually audible, not the pre-clamp signal.
            peak = std::max({peak, std::abs(l), std::abs(r)});
        }
        gain = target;
        // peak hold with decay so the UI can sample at its own rate
        const float prev = level.load(std::memory_order_relaxed);
        level.store(std::max(peak, prev * 0.92F), std::memory_order_relaxed);

        // Visualizer: hand what is actually audible (after volume / ReplayGain) to the analysis
        // thread. Only a memcpy into a small queue happens here, no FFT.
        if (got > 0)
            spectrum.feed(out, got);
    }

    // ---------------------------------------------------------------- devices
    bool startDevice(int index, bool postFailure = true) {
        requestedDevice = index;
        // Stop first: resetState() writes the banks the running callback still reads.
        device.stop();
        gain = 0.0F;
        lastPlaying = false;
        eq.resetState();
        if (!device.start(index)) {
            if (postFailure)
                postError(EngineError::OutputDeviceOpen);
            state.store(PlayState::Paused);
            return false;
        }
        fadeInReq.store(true, std::memory_order_release);
        return true;
    }

    /// Recovers a stalled device without ever discarding from the producer while the callback runs.
    void restartDevice() {
        log(LogLevel::Warning, "restarting output device");
        device.stop();     // joins the callback
        ring.discardAll(); // safe: no consumer anymore
        pending.clear();
        pendingOff = 0;
        eq.resetState();
        if (!startDevice(requestedDevice, false)) {
            postError(EngineError::OutputDeviceStart);
            state.store(PlayState::Paused);
        }
    }

    // ----------------------------------------------------------- decode thread
    void run(const std::stop_token& st) {
        while (!st.stop_requested()) {
            drainCommands();
            const bool worked = pump();
            if (!worked) {
                std::unique_lock lk(cvMutex);
                cv.wait_for(lk, 4ms);
            }
        }
    }

    void flushRing() {
        pending.clear();
        pendingOff = 0;
        if (!device.running()) { // callback stopped: producer may drop safely
            ring.discardAll();
            return;
        }
        flushAck.store(false, std::memory_order_release);
        flushReq.store(true, std::memory_order_release);
        for (int i = 0; i < 500 && !flushAck.load(std::memory_order_acquire); ++i)
            std::this_thread::sleep_for(1ms);
        if (!flushAck.load(std::memory_order_acquire)) {
            log(LogLevel::Error, "audio callback did not acknowledge flush within 500 ms");
            postError(EngineError::DeviceStalled, 0, "flush acknowledgement timeout (500 ms)");
            restartDevice();
        }
    }

    void pushSegment(TrackUid uid, const std::string& path, std::int64_t durFrames,
                     std::int64_t startOffsetFrames) {
        // Signed arithmetic: a load/seek at an offset puts the track's 0:00 behind the current
        // write counter, and the snapshot needs that difference to report the right position.
        // An unsigned subtraction underflowed here and pinned the display to 0:00.
        segments.push(uid, path, static_cast<std::int64_t>(ring.writeCount()) - startOffsetFrames, durFrames);
    }

    bool openCurrent(TrackUid uid, const std::string& path, std::int64_t startFrames) {
        auto dec = Decoder::open(path);
        if (!dec) {
            logf(LogLevel::Error, "cannot open '{}': {}", path, dec.error().detail);
            postError(dec.error().code, uid, dec.error().detail);
            return false;
        }
        // A failed seek leaves the decoder at 0:00, so the segment offset has to be reset as
        // well - otherwise the position display runs ahead of the audio.
        if (startFrames > 0 && !(*dec)->seek(startFrames))
            startFrames = 0;
        current = std::move(*dec);
        currentUid = uid;
        trackDurationFrames = current->durationFrames();
        trackFramesProduced = startFrames;
        resetCrossfade();
        pushSegment(uid, path, trackDurationFrames, startFrames);
        return true;
    }

    void drainCommands() {
        std::deque<Command> local;
        {
            const std::lock_guard lk(commandMutex);
            local.swap(commands);
        }
        for (const auto& cmd : local) {
            // get_if instead of std::visit: GCC 14's -O2 visitor inlining reports false
            // "may be used uninitialized" warnings for the variant payload.
            if (const auto* load = std::get_if<CmdLoad>(&cmd))
                handle(*load);
            else if (const auto* setNext = std::get_if<CmdSetNext>(&cmd))
                handle(*setNext);
            else if (const auto* clearNext = std::get_if<CmdClearNext>(&cmd))
                handle(*clearNext);
            else if (const auto* play = std::get_if<CmdPlay>(&cmd))
                handle(*play);
            else if (const auto* pause = std::get_if<CmdPause>(&cmd))
                handle(*pause);
            else if (const auto* stop = std::get_if<CmdStop>(&cmd))
                handle(*stop);
            else if (const auto* seek = std::get_if<CmdSeek>(&cmd))
                handle(*seek);
            else if (const auto* dev = std::get_if<CmdDevice>(&cmd))
                handle(*dev);
            else if (const auto* refresh = std::get_if<CmdRefreshDevices>(&cmd))
                handle(*refresh);
        }
    }

    void handle(const CmdLoad& c) {
        flushRing();
        segments.clear();
        current.reset();
        draining = false;
        nextUid = 0;
        nextPath.clear();
        resetCrossfade();
        const auto startMs = std::max<std::int64_t>(0, c.startMs);
        if (!openCurrent(c.uid, c.path, startMs * kSampleRate / 1000)) {
            state.store(PlayState::Stopped);
            return;
        }
        state.store(c.autoplay ? PlayState::Playing : PlayState::Paused);
    }
    void handle(const CmdSetNext& c) {
        nextUid = c.uid;
        nextPath = c.path;
        // A crossfade that is already mixing must not be torn down: dropping its carry buffers
        // would punch a hole into the audio. The staged track is committed once the mix ends and
        // the controller then preloads the newly requested follower.
    }
    void handle(const CmdClearNext&) {
        nextUid = 0;
        nextPath.clear();
        if (!inCrossfade)
            resetCrossfade();
    }
    void handle(const CmdPlay&) {
        if (current || ring.readable() > 0 || draining) {
            if (state.load(std::memory_order_relaxed) != PlayState::Playing)
                fadeInReq.store(true, std::memory_order_release);
            state.store(PlayState::Playing);
        }
    }
    void handle(const CmdPause&) {
        if (state.load() == PlayState::Playing)
            state.store(PlayState::Paused);
    }
    void handle(const CmdStop&) {
        state.store(PlayState::Stopped);
        flushRing();
        segments.clear();
        current.reset();
        draining = false;
        nextUid = 0;
        nextPath.clear();
        resetCrossfade();
    }
    void handle(const CmdSeek& c) {
        const auto seg = segments.at(ring.readCount());
        if (!seg)
            return;
        std::int64_t target = std::max<std::int64_t>(0, c.ms) * kSampleRate / 1000;
        if (seg->durationFrames > 0)
            target = std::min(target, std::max<std::int64_t>(0, seg->durationFrames - 1));
        flushRing();
        segments.clear();
        draining = false;
        resetCrossfade();
        if (current && currentUid == seg->uid && current->seek(target)) {
            trackFramesProduced = target;
            trackDurationFrames = seg->durationFrames;
            pushSegment(seg->uid, seg->path, seg->durationFrames, target);
        } else {
            current.reset();
            if (!openCurrent(seg->uid, seg->path, target))
                state.store(PlayState::Stopped);
        }
    }
    void handle(const CmdDevice& c) { startDevice(c.index); }
    void handle(const CmdRefreshDevices&) { device.refresh(); }

    /// Fills the ring from the decoder. Returns true if any work was done.
    bool pump() {
        const auto playState = state.load();
        segments.prune(ring.readCount());

        if (deviceLost.exchange(false, std::memory_order_acq_rel)) {
            postError(EngineError::DeviceLost);
            restartDevice();
            return true;
        }

        // gapless: a "next" track arrived after the previous decoder already ran dry
        if (!current && draining && nextUid != 0) {
            draining = false;
            if (!advanceToNext())
                return true;
        }

        if (pendingOff < pending.size()) {
            const std::size_t frames = (pending.size() - pendingOff) / kChannels;
            const auto n = ring.write(pending.data() + pendingOff, frames);
            pendingOff += n * kChannels;
            if (pendingOff >= pending.size()) {
                pending.clear();
                pendingOff = 0;
            }
            return n > 0;
        }

        if (current) {
            if (ring.writable() < kWriteChunk)
                return false;
            pending.clear();
            pendingOff = 0;

            const int xfWant = effectiveCrossfadeFrames();
            if (!inCrossfade) {
                const bool holdTail = xfWant > 0 && nextUid != 0;
                const auto tailAvail = framesAvailable(tail, tailOff);

                // Frames held back earlier but no longer wanted (next cleared, crossfade off)
                // must reach the ring in order before new audio.
                if (!holdTail && tailAvail > 0) {
                    pending.assign(tail.begin() + static_cast<std::ptrdiff_t>(tailOff), tail.end());
                    tail.clear();
                    tailOff = 0;
                    tailEof = false;
                    trackFramesProduced += static_cast<std::int64_t>(tailAvail);
                    return true;
                }

                if (holdTail) {
                    if (!tailEof) {
                        const auto before = tail.size();
                        const auto st = current->readInto(tail);
                        if (st == Decoder::Status::Error) {
                            logf(LogLevel::Error, "decode error: {}", current->lastError());
                            postError(current->lastErrorCode(), currentUid, current->lastError());
                            tailEof = true;
                        } else if (st == Decoder::Status::Eof && tail.size() == before) {
                            tailEof = true;
                        }
                    }
                    const auto avail = framesAvailable(tail, tailOff);
                    const auto window = static_cast<std::size_t>(xfWant);
                    if (!tailEof) {
                        if (avail > window) {
                            const auto emit = avail - window;
                            pending.assign(tail.begin() + static_cast<std::ptrdiff_t>(tailOff),
                                           tail.begin() + static_cast<std::ptrdiff_t>(tailOff) +
                                               static_cast<std::ptrdiff_t>(emit * kChannels));
                            tailOff += emit * kChannels;
                            dropConsumed(tail, tailOff);
                            trackFramesProduced += static_cast<std::int64_t>(emit);
                            return true;
                        }
                        return true; // keep filling the tail
                    }
                    if (avail == 0) {
                        // The track ended without any audio left for a fade.
                        current.reset();
                        resetCrossfade();
                        if (nextUid != 0)
                            advanceToNext();
                        else
                            draining = true;
                        return true;
                    }
                    // Actual end of A: mix its remaining tail with the start of B.
                    const auto failedUid = std::exchange(nextUid, 0);
                    const auto failedPath = std::exchange(nextPath, {});
                    auto dec = Decoder::open(failedPath);
                    if (!dec) {
                        logf(LogLevel::Error, "decode open error: {}", dec.error().detail);
                        postError(dec.error().code, failedUid, dec.error().detail);
                        pending.assign(tail.begin() + static_cast<std::ptrdiff_t>(tailOff), tail.end());
                        tail.clear();
                        tailOff = 0;
                        tailEof = false;
                        trackFramesProduced += static_cast<std::int64_t>(avail);
                        current.reset();
                        draining = true; // queue ends after the tail, same as a failed advance
                        resetCrossfade();
                        return true;
                    }
                    xfadeNext = std::move(*dec);
                    xfadeNextUid = failedUid;
                    xfadeNextPath = failedPath;
                    xfadeA.assign(tail.begin() + static_cast<std::ptrdiff_t>(tailOff), tail.end());
                    xfadeAOff = 0;
                    xfadeAEof = true; // all remaining frames of A are in xfadeA
                    tail.clear();
                    tailOff = 0;
                    tailEof = false;
                    xfadeB.clear();
                    xfadeBOff = 0;
                    xfadeBEof = false;
                    xfadeDoneFrames = 0;
                    xfadeTotalFrames = static_cast<std::int64_t>(avail);
                    const auto nextDur = xfadeNext->durationFrames();
                    if (nextDur > 0)
                        xfadeTotalFrames =
                            std::min(xfadeTotalFrames, std::max<std::int64_t>(1, nextDur * 2 / 5));
                    xfadeTotalFrames = std::min(xfadeTotalFrames, static_cast<std::int64_t>(xfWant));
                    xfadeTotalFrames = std::max<std::int64_t>(1, xfadeTotalFrames);
                    inCrossfade = true;
                    return true;
                }

                const auto status = current->readInto(pending);
                if (status == Decoder::Status::Error) {
                    const auto msg = current->lastError();
                    logf(LogLevel::Error, "decode error: {}", msg);
                    postError(current->lastErrorCode(), currentUid, msg);
                    current.reset();
                    resetCrossfade();
                    draining = true;
                    return true;
                }
                if (!pending.empty())
                    trackFramesProduced += static_cast<std::int64_t>(pending.size() / kChannels);
                if (status == Decoder::Status::Eof && pending.empty()) {
                    current.reset();
                    resetCrossfade();
                    if (nextUid != 0)
                        advanceToNext();
                    else
                        draining = true;
                }
                return true;
            }

            if (inCrossfade && xfadeNext) {
                dropConsumed(xfadeA, xfadeAOff);
                dropConsumed(xfadeB, xfadeBOff);
                if (!xfadeAEof) {
                    const auto before = xfadeA.size();
                    const auto st = current->readInto(xfadeA);
                    if (st == Decoder::Status::Error) {
                        logf(LogLevel::Error, "decode error during crossfade: {}", current->lastError());
                        postError(current->lastErrorCode(), currentUid, current->lastError());
                        xfadeAEof = true;
                    } else if (st == Decoder::Status::Eof && xfadeA.size() == before) {
                        xfadeAEof = true;
                    }
                }
                if (!xfadeBEof) {
                    const auto before = xfadeB.size();
                    const auto st = xfadeNext->readInto(xfadeB);
                    if (st == Decoder::Status::Error) {
                        logf(LogLevel::Error, "decode error during crossfade into '{}': {}", xfadeNextPath,
                             xfadeNext->lastError());
                        postError(xfadeNext->lastErrorCode(), xfadeNextUid, xfadeNext->lastError());
                        xfadeBEof = true;
                    } else if (st == Decoder::Status::Eof && xfadeB.size() == before) {
                        xfadeBEof = true;
                    }
                }

                const auto availA = framesAvailable(xfadeA, xfadeAOff);
                const auto availB = framesAvailable(xfadeB, xfadeBOff);
                const auto remaining =
                    static_cast<std::size_t>(std::max<std::int64_t>(0, xfadeTotalFrames - xfadeDoneFrames));
                std::size_t n = std::min({availA, availB, remaining});
                const float* left = n > 0 ? xfadeA.data() + xfadeAOff : nullptr;
                const float* right = n > 0 ? xfadeB.data() + xfadeBOff : nullptr;
                // If one side ended early, fade against silence instead of stalling.
                if (n == 0 && remaining > 0) {
                    if (xfadeAEof && availB > 0) {
                        n = std::min(availB, remaining);
                        left = nullptr;
                    } else if (xfadeBEof && availA > 0) {
                        n = std::min(availA, remaining);
                        right = nullptr;
                    }
                }
                if (n > 0) {
                    pending.resize(n * kChannels);
                    mixEqualPower(left, right, pending.data(), n, xfadeDoneFrames, xfadeTotalFrames);
                    pendingOff = 0;
                    xfadeDoneFrames += static_cast<std::int64_t>(n);
                    trackFramesProduced += static_cast<std::int64_t>(n);
                    if (left)
                        xfadeAOff += n * kChannels;
                    if (right)
                        xfadeBOff += n * kChannels;
                }

                const bool aExhausted = xfadeAEof && framesAvailable(xfadeA, xfadeAOff) == 0;
                if (aExhausted || xfadeDoneFrames >= xfadeTotalFrames) {
                    // Frames of B that were decoded but not mixed yet must keep playing after the
                    // promotion; dropping them caused audible skips at the end of every crossfade.
                    std::vector<float> leftover;
                    if (const auto rest = framesAvailable(xfadeB, xfadeBOff); rest > 0)
                        leftover.assign(xfadeB.begin() + static_cast<std::ptrdiff_t>(xfadeBOff),
                                        xfadeB.end());
                    current = std::move(xfadeNext);
                    currentUid = xfadeNextUid;
                    trackDurationFrames = current ? current->durationFrames() : 0;
                    trackFramesProduced = xfadeDoneFrames;
                    // Mixed frames still sit in `pending`; they advance writeCount only when flushed.
                    // B's first frame therefore starts at writeCount + pendingFrames - doneFrames.
                    const auto pendingFrames = static_cast<std::int64_t>(pending.size() / kChannels);
                    pushSegment(currentUid, xfadeNextPath, trackDurationFrames,
                                xfadeDoneFrames - pendingFrames);
                    resetCrossfade();
                    if (!leftover.empty()) {
                        trackFramesProduced += static_cast<std::int64_t>(leftover.size() / kChannels);
                        // Append: `pending` may already hold the mixed frames from this round.
                        pending.insert(pending.end(), leftover.begin(), leftover.end());
                        pendingOff = 0;
                    }
                }
                return true;
            }
        }

        if (draining && pending.empty() && playState == PlayState::Playing && ring.readable() == 0) {
            draining = false;
            state.store(PlayState::Stopped);
            segments.clear();
            post({EngineEvent::Kind::QueueEnded, 0, EngineError::None, {}});
            return true;
        }
        return false;
    }

    bool advanceToNext() {
        const auto uid = std::exchange(nextUid, 0);
        const auto path = std::exchange(nextPath, {});
        resetCrossfade();
        if (!openCurrent(uid, path, 0)) {
            // could not open: behave as if the queue ended after what is already buffered
            draining = true;
            return false;
        }
        return true;
    }
};

// ------------------------------------------------------------------ public API
AudioEngine::AudioEngine() : d_(std::make_unique<Impl>()) {}
AudioEngine::~AudioEngine() = default;

void AudioEngine::load(TrackUid uid, std::string path, bool autoplay, std::int64_t startMs) {
    d_->send(CmdLoad{uid, std::move(path), autoplay, startMs});
}
void AudioEngine::setNext(TrackUid uid, std::string path) {
    d_->send(CmdSetNext{uid, std::move(path)});
}
void AudioEngine::clearNext() {
    d_->send(CmdClearNext{});
}
void AudioEngine::play() {
    d_->send(CmdPlay{});
}
void AudioEngine::pause() {
    d_->send(CmdPause{});
}
void AudioEngine::stop() {
    d_->send(CmdStop{});
}
void AudioEngine::seekMs(std::int64_t ms) {
    d_->send(CmdSeek{ms});
}
void AudioEngine::setDevice(int index) {
    d_->send(CmdDevice{index});
}
void AudioEngine::refreshDevices() {
    d_->send(CmdRefreshDevices{});
}
void AudioEngine::setVolume(float v) {
    d_->volume.store(std::clamp(v, 0.0F, 1.0F));
}
void AudioEngine::setMuted(bool m) {
    d_->muted.store(m);
}

void AudioEngine::setReplayGainMode(ReplayGainMode mode) {
    d_->rgMode.store(static_cast<std::uint8_t>(mode), std::memory_order_relaxed);
    d_->recomputeReplayGain();
}

void AudioEngine::setReplayGainPreamp(float db) {
    d_->rgPreampDb.store(std::clamp(db, -15.0F, 15.0F), std::memory_order_relaxed);
    d_->recomputeReplayGain();
}

void AudioEngine::setTrackReplayGain(float trackGainDb, float trackPeak, float albumGainDb, float albumPeak) {
    d_->rgTrackGainDb.store(trackGainDb, std::memory_order_relaxed);
    d_->rgTrackPeak.store(trackPeak, std::memory_order_relaxed);
    d_->rgAlbumGainDb.store(albumGainDb, std::memory_order_relaxed);
    d_->rgAlbumPeak.store(albumPeak, std::memory_order_relaxed);
    d_->recomputeReplayGain();
}

void AudioEngine::setCrossfadeMs(int ms) {
    d_->crossfadeMs.store(std::clamp(ms, 0, kMaxCrossfadeMs), std::memory_order_relaxed);
}
int AudioEngine::crossfadeMs() const {
    return d_->crossfadeMs.load(std::memory_order_relaxed);
}

void AudioEngine::setEqEnabled(bool on) {
    d_->eq.setEnabled(on);
}
void AudioEngine::setEqPreamp(float db) {
    d_->eq.setPreampDb(db);
}
void AudioEngine::setEqBand(int band, float db) {
    d_->eq.setBandDb(band, db);
}
bool AudioEngine::applyEqPreset(const std::string& name) {
    return d_->eq.applyPreset(name);
}
void AudioEngine::setEqGains(const std::array<float, 11>& gains) {
    d_->eq.setGainsDb(gains);
}
bool AudioEngine::eqEnabled() const {
    return d_->eq.enabled();
}
std::array<float, 11> AudioEngine::eqGains() const {
    return d_->eq.gainsDb();
}
std::vector<std::string> AudioEngine::eqPresetNames() {
    return Equalizer::presetNames();
}

std::vector<AudioDevice> AudioEngine::devices() const {
    return d_->device.devices();
}

Snapshot AudioEngine::snapshot() const {
    Snapshot s;
    s.state = d_->state.load();
    s.volume = d_->volume.load();
    s.muted = d_->muted.load();
    s.level = d_->level.load(std::memory_order_relaxed);
    s.spectrum = d_->spectrum.bands();
    s.appliedRgDb = d_->rgAppliedDb.load(std::memory_order_relaxed);
    const auto readCount = d_->ring.readCount();
    if (const auto seg = d_->segments.at(readCount)) {
        const std::int64_t played =
            std::max<std::int64_t>(0, static_cast<std::int64_t>(readCount) - seg->startAbs);
        const std::int64_t clamped = seg->durationFrames > 0 ? std::min(played, seg->durationFrames) : played;
        s.track = seg->uid;
        s.positionMs = clamped * 1000 / kSampleRate;
        s.durationMs = seg->durationFrames * 1000 / kSampleRate;
    }
    return s;
}

std::optional<EngineEvent> AudioEngine::pollEvent() {
    const std::lock_guard lk(d_->eventMutex);
    if (d_->events.empty())
        return std::nullopt;
    EngineEvent e = std::move(d_->events.front());
    d_->events.pop_front();
    return e;
}

} // namespace cadence
