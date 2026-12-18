#include "test_wav.hpp"
#include "waveform.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <filesystem>

using namespace cadence;

TEST_CASE("reducePeaks max-pools and normalises") {
    const auto r = reducePeaks({0.1F, 0.2F, 0.4F, 0.8F}, 2);
    REQUIRE(r.size() == 2);
    REQUIRE_THAT(r[1], Catch::Matchers::WithinAbs(1.0, 1e-6)); // loudest bucket -> 1
    REQUIRE(r[0] < r[1]);
}

TEST_CASE("reducePeaks handles empty input") {
    REQUIRE(reducePeaks({}, 10).empty());
    REQUIRE(computeWaveform("/does/not/exist.mp3", 100).empty());
}

TEST_CASE("computeWaveform ignores network streams") {
    // A live stream must not trigger a second, endless FFmpeg connection for the player bar.
    const auto peaks = computeWaveform("http://127.0.0.1:1/stream.mp3", 64);
    REQUIRE(peaks.empty());
}

TEST_CASE("computeWaveform decodes a real WAV into normalised buckets") {
    const auto path = test::writeSineWav(1);
    const auto peaks = computeWaveform(path.string(), 64);
    std::filesystem::remove(path);
    REQUIRE(peaks.size() == 64);
    REQUIRE(*std::max_element(peaks.begin(), peaks.end()) == Catch::Approx(1.0F).margin(1e-5F));
    REQUIRE(*std::min_element(peaks.begin(), peaks.end()) >= 0.0F);
}
