#include "audio_engine.hpp"
#include "metadata.hpp"
#include "test_wav.hpp"
#include "types.hpp"
#include "wait_until.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>

using namespace cadence;
using namespace std::chrono_literals;

namespace {

/// Drains pending engine events and checks whether the engine reports `uid`.
bool waitTrack(AudioEngine& e, TrackUid uid) {
    return testutil::waitUntil([&e, uid] {
        while (e.pollEvent()) {
        }
        return e.snapshot().track == uid;
    });
}

bool waitForState(AudioEngine& e, PlayState state) {
    return testutil::waitUntil([&e, state] {
        while (e.pollEvent()) {
        }
        return e.snapshot().state == state;
    });
}

} // namespace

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
    const bool seen = waitTrack(e, 42);
    const auto s = e.snapshot();
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(seen);
    REQUIRE(s.durationMs > 0);
}

TEST_CASE("AudioEngine reports the start offset of a paused load") {
    AudioEngine e;
    const auto path = test::writeSineWav(3);
    // Restoring the queue loads paused at the saved position; the UI must show it immediately.
    e.load(5, path.string(), /*autoplay=*/false, 1500);
    const bool seen = waitTrack(e, 5);
    const auto s = e.snapshot();
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(seen);
    REQUIRE(s.state == PlayState::Paused);
    REQUIRE(s.positionMs >= 1400);
    REQUIRE(s.positionMs <= 1600);
}

TEST_CASE("AudioEngine setNext does not restart an already scheduled crossfade") {
    AudioEngine e;
    e.setCrossfadeMs(2000);
    const auto a = test::writeSineWav(4);
    const auto b = test::writeSineWav(4, 660);
    e.load(1, a.string(), true);
    const bool loaded = waitTrack(e, 1);
    REQUIRE(loaded);

    e.setNext(2, b.string());
    // Prove a negative: nothing may happen inside the crossfade window.
    std::this_thread::sleep_for(150ms);
    const auto first = e.snapshot();
    REQUIRE(first.track == 1);

    // A repeated setNext (e.g. the UI resending the queue) keeps the scheduled hand-over intact.
    e.setNext(2, b.string());
    std::this_thread::sleep_for(150ms);
    const auto s = e.snapshot();
    e.stop();
    std::filesystem::remove(a);
    std::filesystem::remove(b);
    REQUIRE(s.track == 1);
    REQUIRE(s.state == PlayState::Playing);
}

TEST_CASE("AudioEngine crossfade mixes the last frames of A with the start of B") {
    AudioEngine e;
    e.setCrossfadeMs(500);
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    e.load(1, a.string(), true);
    REQUIRE(waitTrack(e, 1));
    e.setNext(2, b.string());
    // The fade starts before A ends (500 ms window on a 1 s track), so the snapshot switches
    // to track 2 while audio is still playing and without waiting for A's nominal end.
    const bool switched = waitTrack(e, 2);
    const auto s = e.snapshot();
    e.stop();
    std::filesystem::remove(a);
    std::filesystem::remove(b);
    REQUIRE(switched);
    REQUIRE(s.state == PlayState::Playing);
}

TEST_CASE("AudioEngine pause, play and seek update the snapshot") {
    AudioEngine e;
    const auto path = test::writeSineWav(2);
    e.load(7, path.string(), true);
    REQUIRE(waitTrack(e, 7));

    e.pause();
    REQUIRE(waitForState(e, PlayState::Paused));

    e.play();
    REQUIRE(waitForState(e, PlayState::Playing));

    e.seekMs(500);
    const bool sought = testutil::waitUntil([&e] {
        while (e.pollEvent()) {
        }
        const auto ms = e.snapshot().positionMs;
        return ms >= 400 && ms <= 700;
    });
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(sought);
}

TEST_CASE("AudioEngine keeps playing while EQ presets are switched") {
    AudioEngine e;
    const auto path = test::writeSineWav(4);
    e.load(11, path.string(), true);
    REQUIRE(waitTrack(e, 11));
    REQUIRE(testutil::waitUntil([&e] { return e.snapshot().level > 0.05F; }));

    // Switching presets (which also enables the EQ) must not stop the output: the audible
    // level has to stay alive and the state has to stay Playing.
    for (const char* preset : {"Rock", "Flat", "Bass Boost", "Treble Boost", "Flat", "Rock"}) {
        REQUIRE(e.applyEqPreset(preset));
        e.setEqEnabled(true);
        const bool alive = testutil::waitUntil([&e] {
            const auto s = e.snapshot();
            return s.state == PlayState::Playing && s.level > 0.05F;
        });
        REQUIRE(alive);
    }

    const auto s = e.snapshot();
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(s.state == PlayState::Playing);
}

TEST_CASE("AudioEngine publishes spectrum bands while playing") {
    AudioEngine e;
    const auto path = test::writeSineWav(2, 440);
    e.load(9, path.string(), true);
    REQUIRE(waitTrack(e, 9));

    const bool shown = testutil::waitUntil([&e] {
        float total = 0.0F;
        for (const float v : e.snapshot().spectrum)
            total += v;
        return total > 0.2F;
    });
    e.stop();
    std::filesystem::remove(path);
    REQUIRE(shown);
}

TEST_CASE("AudioEngine setNext advances to the follow-up track") {
    AudioEngine e;
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    e.load(1, a.string(), true);
    REQUIRE(waitTrack(e, 1));
    e.setNext(2, b.string());
    e.seekMs(800);
    const bool advanced = waitTrack(e, 2);
    e.stop();
    std::filesystem::remove(a);
    std::filesystem::remove(b);
    REQUIRE(advanced);
}

TEST_CASE("AudioEngine reports a stable error code for unreadable files") {
    AudioEngine e;
    e.load(77, "/nonexistent/cadence-missing-file.flac", /*autoplay=*/false);
    EngineError code = EngineError::None;
    std::string detail;
    const bool saw = testutil::waitUntil([&] {
        while (auto ev = e.pollEvent()) {
            if (ev->kind == EngineEvent::Kind::Error && ev->track == 77) {
                code = ev->code;
                detail = ev->detail;
                return true;
            }
        }
        return false;
    });
    e.stop();
    REQUIRE(saw);
    REQUIRE(code == EngineError::DecodeOpen);
    REQUIRE_FALSE(detail.empty());
}
