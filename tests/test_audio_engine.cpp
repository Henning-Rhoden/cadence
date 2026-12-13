#include "audio_engine.hpp"
#include "metadata.hpp"
#include "test_wav.hpp"
#include "types.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <thread>

using namespace cadence;
using namespace std::chrono_literals;

TEST_CASE("AudioEngine clamps volume, mute, crossfade and equalizer") {
    AudioEngine e;
    e.setVolume(1.5F);
    REQUIRE(e.snapshot().volume == Catch::Approx(1.0F));
    e.setVolume(-2.0F);
    REQUIRE(e.snapshot().volume == Catch::Approx(0.0F));
    e.setVolume(0.4F);
    REQUIRE(e.snapshot().volume == Catch::Approx(0.4F));

    e.setMuted(true);
    REQUIRE(e.snapshot().muted);
    e.setMuted(false);
    REQUIRE_FALSE(e.snapshot().muted);

    e.setCrossfadeMs(-10);
    REQUIRE(e.crossfadeMs() == 0);
    e.setCrossfadeMs(99999);
    REQUIRE(e.crossfadeMs() == 6000);
    e.setCrossfadeMs(1500);
    REQUIRE(e.crossfadeMs() == 1500);

    REQUIRE_FALSE(e.eqEnabled());
    e.setEqEnabled(true);
    REQUIRE(e.eqEnabled());
    REQUIRE(e.applyEqPreset("Rock"));
    REQUIRE_FALSE(e.applyEqPreset("nope"));
    const auto g = e.eqGains();
    REQUIRE(g.size() == 11);
    REQUIRE(g[1] != 0.0F); // Rock boosts bass
}

TEST_CASE("AudioEngine ReplayGain peak protection matches the applied readout") {
    AudioEngine e;
    e.setReplayGainMode(ReplayGainMode::Off);
    e.setReplayGainPreamp(0.0F);
    e.setTrackReplayGain(-6.0F, 1.0F, -7.0F, 1.0F);
    REQUIRE(e.snapshot().appliedRgDb == Catch::Approx(0.0F).margin(0.05F));

    e.setReplayGainMode(ReplayGainMode::Track);
    // +6 dB (linear 2) with peak 0.8 would clip → limited to 1/0.8.
    e.setTrackReplayGain(6.0F, 0.8F, kRgMissing, kRgMissing);
    const float expected = 20.0F * std::log10(1.0F / 0.8F);
    REQUIRE(e.snapshot().appliedRgDb == Catch::Approx(expected).margin(0.05F));
}

TEST_CASE("AudioEngine loads a WAV and reports the track in the snapshot") {
    AudioEngine e;
    const auto path = test::writeSineWav(1);
    e.load(42, path.string(), true);
    bool seen = false;
    for (int i = 0; i < 80; ++i) {
        std::this_thread::sleep_for(25ms);
        const auto s = e.snapshot();
        if (s.track == 42) {
            seen = true;
            REQUIRE(s.durationMs > 0);
            break;
        }
        while (e.pollEvent()) {
        }
    }
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(seen);
}

namespace {
bool waitTrack(AudioEngine& e, TrackUid uid, int tries = 80) {
    for (int i = 0; i < tries; ++i) {
        while (e.pollEvent()) {
        }
        if (e.snapshot().track == uid)
            return true;
        std::this_thread::sleep_for(25ms);
    }
    return false;
}
} // namespace

TEST_CASE("AudioEngine reports the start offset of a paused load") {
    AudioEngine e;
    const auto path = test::writeSineWav(3);
    // Restoring the queue loads paused at the saved position; the UI must show it immediately.
    e.load(5, path.string(), /*autoplay=*/false, 1500);
    REQUIRE(waitTrack(e, 5));
    const auto s = e.snapshot();
    REQUIRE(s.state == PlayState::Paused);
    REQUIRE(s.positionMs >= 1400);
    REQUIRE(s.positionMs <= 1600);
    e.stop();
    std::filesystem::remove(path);
}

TEST_CASE("AudioEngine setNext does not restart an already scheduled crossfade") {
    AudioEngine e;
    e.setCrossfadeMs(2000);
    const auto a = test::writeSineWav(4);
    const auto b = test::writeSineWav(4, 660);
    e.load(1, a.string(), true);
    REQUIRE(waitTrack(e, 1));

    e.setNext(2, b.string());
    std::this_thread::sleep_for(150ms);
    REQUIRE(e.snapshot().track == 1); // the follow-up must not start early

    // A repeated setNext (e.g. the UI resending the queue) keeps the scheduled hand-over intact.
    e.setNext(2, b.string());
    std::this_thread::sleep_for(150ms);
    REQUIRE(e.snapshot().track == 1);
    REQUIRE(e.snapshot().state == PlayState::Playing);

    e.stop();
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("AudioEngine pause, play and seek update the snapshot") {
    AudioEngine e;
    const auto path = test::writeSineWav(2);
    e.load(7, path.string(), true);
    REQUIRE(waitTrack(e, 7));
    e.pause();
    bool paused = false;
    for (int i = 0; i < 40; ++i) {
        if (e.snapshot().state == PlayState::Paused) {
            paused = true;
            break;
        }
        std::this_thread::sleep_for(20ms);
    }
    REQUIRE(paused);
    e.play();
    bool playing = false;
    for (int i = 0; i < 40; ++i) {
        if (e.snapshot().state == PlayState::Playing) {
            playing = true;
            break;
        }
        std::this_thread::sleep_for(20ms);
    }
    REQUIRE(playing);
    e.seekMs(500);
    bool sought = false;
    for (int i = 0; i < 40; ++i) {
        const auto ms = e.snapshot().positionMs;
        if (ms >= 400 && ms <= 700) {
            sought = true;
            break;
        }
        std::this_thread::sleep_for(20ms);
    }
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(sought);
}

TEST_CASE("AudioEngine publishes spectrum bands while playing") {
    AudioEngine e;
    const auto path = test::writeSineWav(2, 440);
    e.load(9, path.string(), true);
    REQUIRE(waitTrack(e, 9));

    float total = 0.0F;
    for (int i = 0; i < 80 && total <= 0.2F; ++i) {
        std::this_thread::sleep_for(25ms);
        const auto s = e.snapshot();
        total = 0.0F;
        for (const float v : s.spectrum)
            total += v;
    }
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(total > 0.2F);
}

TEST_CASE("AudioEngine setNext advances to the follow-up track") {
    AudioEngine e;
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    e.load(1, a.string(), true);
    REQUIRE(waitTrack(e, 1));
    e.setNext(2, b.string());
    e.seekMs(800);
    bool advanced = false;
    for (int i = 0; i < 120; ++i) {
        while (auto ev = e.pollEvent()) {
            if (ev->kind == EngineEvent::Kind::QueueEnded)
                break;
        }
        if (e.snapshot().track == 2) {
            advanced = true;
            break;
        }
        std::this_thread::sleep_for(25ms);
    }
    e.stop();
    std::filesystem::remove(a);
    std::filesystem::remove(b);
    REQUIRE(advanced);
}

TEST_CASE("AudioEngine reports a stable error code for unreadable files") {
    AudioEngine e;
    e.load(77, "/nonexistent/cadence-missing-file.flac", /*autoplay=*/false);
    bool saw = false;
    for (int i = 0; i < 80 && !saw; ++i) {
        while (auto ev = e.pollEvent()) {
            if (ev->kind == EngineEvent::Kind::Error && ev->track == 77) {
                saw = true;
                REQUIRE(ev->code == EngineError::DecodeOpen);
                REQUIRE_FALSE(ev->detail.empty());
            }
        }
        if (!saw)
            std::this_thread::sleep_for(25ms);
    }
    e.stop();
    REQUIRE(saw);
}
