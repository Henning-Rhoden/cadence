#include "equalizer.hpp"
#include "types.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <thread>
#include <vector>

using namespace cadence;

TEST_CASE("Flat equalizer is a unity passthrough") {
    Equalizer eq;
    eq.setEnabled(true);
    std::vector<float> buf(2 * 480, 0.25F);
    eq.process(buf.data(), 480);
    for (float v : buf)
        REQUIRE(v == Catch::Approx(0.25F).margin(1e-6F));
}

TEST_CASE("Disabled equalizer leaves samples untouched") {
    Equalizer eq;
    eq.setBandDb(5, 12.0F);
    eq.setEnabled(false);
    std::vector<float> buf(2 * 128, 0.5F);
    eq.process(buf.data(), 128);
    for (float v : buf)
        REQUIRE(v == Catch::Approx(0.5F));
}

TEST_CASE("Band boost raises energy at its centre frequency") {
    Equalizer eq;
    eq.setEnabled(true);
    eq.setBandDb(5, 12.0F); // 1 kHz
    constexpr int kFrames = 4800;
    std::vector<float> buf(2 * kFrames);
    double inEnergy = 0.0;
    for (int i = 0; i < kFrames; ++i) {
        const float x = std::sin(2.0F * 3.14159265358979323846F * 1000.0F * i / kSampleRate);
        buf[static_cast<std::size_t>(2 * i)] = x;
        buf[static_cast<std::size_t>(2 * i + 1)] = x;
        inEnergy += static_cast<double>(x) * static_cast<double>(x);
    }
    eq.process(buf.data(), kFrames);
    double outEnergy = 0.0;
    for (int i = 0; i < kFrames; ++i) {
        const double l = static_cast<double>(buf[static_cast<std::size_t>(2 * i)]);
        outEnergy += l * l;
    }
    REQUIRE(outEnergy > inEnergy * 2.0); // +12 dB is ~4x energy
}

TEST_CASE("Equalizer keeps processing across rapid coefficient bank switches") {
    Equalizer eq;
    eq.setEnabled(true);
    for (int round = 0; round < 64; ++round) {
        eq.setBandDb(round % kEqBands, static_cast<float>(round % 13) - 6.0F);
        eq.setPreampDb(static_cast<float>(round % 5) - 2.0F);
        std::vector<float> buf(2 * 32, 0.1F);
        eq.process(buf.data(), 32);
        for (float v : buf)
            REQUIRE(std::isfinite(v));
    }

    // The last published bank must be the one in effect: +12 dB at 1 kHz doubles+ the energy again.
    constexpr int kFrames = 2400;
    std::vector<float> buf(2 * kFrames);
    double inEnergy = 0.0;
    for (int i = 0; i < kFrames; ++i) {
        const float x = std::sin(2.0F * 3.14159265358979323846F * 1000.0F * i / kSampleRate);
        buf[static_cast<std::size_t>(2 * i)] = x;
        buf[static_cast<std::size_t>(2 * i + 1)] = x;
        inEnergy += static_cast<double>(x) * static_cast<double>(x);
    }
    std::array<float, kEqBands + 1> gains{};
    gains[6] = 12.0F; // 1 kHz is band index 5, stored at offset 1
    eq.setGainsDb(gains);
    eq.resetState();
    eq.process(buf.data(), kFrames);
    double outEnergy = 0.0;
    for (int i = 0; i < kFrames; ++i) {
        const double l = static_cast<double>(buf[static_cast<std::size_t>(2 * i)]);
        outEnergy += l * l;
    }
    REQUIRE(eq.bandDb(5) == Catch::Approx(12.0F));
    REQUIRE(std::isfinite(outEnergy));
    REQUIRE(outEnergy > inEnergy * 2.0);
}

TEST_CASE("Preset lookup is case sensitive and names are exposed") {
    Equalizer eq;
    REQUIRE(eq.applyPreset("Flat"));
    REQUIRE_FALSE(eq.applyPreset("flat"));
    REQUIRE(Equalizer::presetNames().size() == 12);
}

TEST_CASE("Equalizer presets expose updated slider values") {
    Equalizer eq;
    REQUIRE(eq.applyPreset("Rock"));
    auto gains = eq.gainsDb();
    REQUIRE(gains[0] == Catch::Approx(-1.0F)); // preamp
    REQUIRE(gains[1] == Catch::Approx(4.0F));  // 31 Hz
    REQUIRE(gains[5] == Catch::Approx(-1.0F)); // 500 Hz
    REQUIRE(gains[10] == Catch::Approx(3.0F)); // 16 kHz

    // Switching presets must replace every band, so the sliders cannot keep stale values.
    REQUIRE(eq.applyPreset("Treble Boost"));
    gains = eq.gainsDb();
    REQUIRE(gains[0] == Catch::Approx(-1.0F));
    REQUIRE(gains[1] == Catch::Approx(0.0F));
    REQUIRE(gains[10] == Catch::Approx(6.0F));

    REQUIRE(eq.applyPreset("Flat"));
    gains = eq.gainsDb();
    for (const float gain : gains)
        REQUIRE(gain == Catch::Approx(0.0F));
}

TEST_CASE("Equalizer clamps gains and setGainsDb round-trips") {
    Equalizer eq;
    eq.setBandDb(5, 99.0F);
    REQUIRE(eq.bandDb(5) == Catch::Approx(12.0F));
    eq.setBandDb(-1, 3.0F);
    eq.setBandDb(99, 3.0F);
    REQUIRE(eq.bandDb(99) == 0.0F);
    eq.setPreampDb(-40.0F);
    REQUIRE(eq.preampDb() == Catch::Approx(-12.0F));
    std::array<float, 11> g{};
    g[0] = 3.0F;
    g[3] = -4.0F;
    eq.setGainsDb(g);
    const auto out = eq.gainsDb();
    REQUIRE(out[0] == Catch::Approx(3.0F));
    REQUIRE(out[3] == Catch::Approx(-4.0F));
    eq.resetState();
    eq.setEnabled(true);
    std::vector<float> buf(2, 0.1F);
    eq.process(nullptr, 8);
    eq.process(buf.data(), 0);
    eq.process(buf.data(), 1);
}

TEST_CASE("Equalizer processes safely while another thread publishes new gains") {
    Equalizer eq;
    eq.setEnabled(true);
    std::atomic<bool> stop{false};
    std::atomic<int> rounds{0};

    // Control thread: publish coefficient updates as fast as possible (TSan exercises the banks).
    std::thread control([&] {
        std::array<float, kEqBands + 1> gains{};
        for (int i = 0; i < 4000; ++i) {
            gains[static_cast<std::size_t>(i % kEqBands) + 1] = static_cast<float>(i % 13) - 6.0F;
            gains[0] = static_cast<float>(i % 5) - 2.0F;
            eq.setGainsDb(gains);
            rounds.fetch_add(1);
        }
        stop.store(true);
    });

    // Audio side: keep rendering short blocks; every sample must stay finite.
    std::vector<float> buf(2 * 64);
    float phase = 0.0F;
    while (!stop.load()) {
        for (std::size_t i = 0; i < 64; ++i) {
            phase += 0.05F;
            if (phase > 6.2831853F)
                phase -= 6.2831853F;
            const float x = std::sin(phase) * 0.25F;
            buf[2 * i] = x;
            buf[2 * i + 1] = x;
        }
        eq.process(buf.data(), 64);
        for (float v : buf)
            REQUIRE(std::isfinite(v));
    }
    control.join();
    REQUIRE(rounds.load() == 4000);
}
