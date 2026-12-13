#include "spectrum.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace cadence;

namespace {
constexpr float kTwoPi = 6.283185307179586F;

std::vector<float> toneBlock(float hz, float amplitude, int frames, int offset) {
    std::vector<float> out(static_cast<std::size_t>(frames) * 2);
    for (int i = 0; i < frames; ++i) {
        const float v = amplitude * std::sin(kTwoPi * hz * static_cast<float>(offset + i) / kSampleRate);
        out[static_cast<std::size_t>(i) * 2] = v;
        out[static_cast<std::size_t>(i) * 2 + 1] = v;
    }
    return out;
}
} // namespace

TEST_CASE("SpectrumAnalyzer puts a 1 kHz tone in the middle bands") {
    SpectrumAnalyzer analyzer;
    constexpr int kBlock = 960;
    int offset = 0;
    for (int block = 0; block < 24; ++block) {
        const auto buf = toneBlock(1000.0F, 0.5F, kBlock, offset);
        analyzer.push(buf.data(), kBlock);
        analyzer.publish();
        offset += kBlock;
    }

    const auto bands = analyzer.bands();
    const int peak = static_cast<int>(std::max_element(bands.begin(), bands.end()) - bands.begin());
    // 1 kHz sits around band 17 on the log scale 40 Hz … 16 kHz.
    REQUIRE(peak >= 13);
    REQUIRE(peak <= 20);
    REQUIRE(bands[static_cast<std::size_t>(peak)] > 0.4F);
}

TEST_CASE("SpectrumAnalyzer keeps highs below lows for a bass tone") {
    SpectrumAnalyzer analyzer;
    constexpr int kBlock = 960;
    int offset = 0;
    for (int block = 0; block < 24; ++block) {
        const auto buf = toneBlock(80.0F, 0.5F, kBlock, offset);
        analyzer.push(buf.data(), kBlock);
        analyzer.publish();
        offset += kBlock;
    }

    const auto bands = analyzer.bands();
    REQUIRE(bands[0] > bands[kSpectrumBands - 1]);
}

TEST_CASE("SpectrumAnalyzer decays to zero in silence") {
    SpectrumAnalyzer analyzer;
    constexpr int kBlock = 960;
    const auto buf = toneBlock(1000.0F, 0.5F, kBlock, 0);
    for (int block = 0; block < 8; ++block) {
        analyzer.push(buf.data(), kBlock);
        analyzer.publish();
    }
    REQUIRE(analyzer.bands()[16] > 0.0F);

    for (int i = 0; i < 200; ++i) {
        analyzer.idle();
        analyzer.publish();
    }
    for (const float v : analyzer.bands())
        REQUIRE(v < 0.02F);
}
