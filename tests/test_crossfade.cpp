#include "crossfade.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using cadence::mixEqualPower;

TEST_CASE("Equal-power mix keeps the gain curve on the unit circle") {
    constexpr std::size_t kFrames = 64;
    std::vector<float> one(2 * kFrames, 1.0F);
    std::vector<float> zero(2 * kFrames, 0.0F);
    std::vector<float> outA(2 * kFrames), outB(2 * kFrames);

    mixEqualPower(one.data(), zero.data(), outA.data(), kFrames, 0, 1000);
    mixEqualPower(zero.data(), one.data(), outB.data(), kFrames, 0, 1000);
    // The two sides are one fade-out and one fade-in of the same unity signal, so their squared
    // gains must add up to 1 at every frame.
    for (std::size_t i = 0; i < outA.size(); ++i)
        REQUIRE(outA[i] * outA[i] + outB[i] * outB[i] == Catch::Approx(1.0F).margin(1e-5F));
}

TEST_CASE("Equal-power mix fades a lone source to silence") {
    constexpr std::size_t kFrames = 4;
    std::vector<float> a(2 * kFrames, 1.0F);
    std::vector<float> out(2 * kFrames);

    mixEqualPower(a.data(), nullptr, out.data(), kFrames, 0, 100);
    REQUIRE(out[0] == Catch::Approx(1.0F));

    mixEqualPower(a.data(), nullptr, out.data(), kFrames, 50, 100);
    REQUIRE(out[0] == Catch::Approx(std::cos(0.7853981634F)).margin(1e-5F));

    mixEqualPower(a.data(), nullptr, out.data(), kFrames, 100, 100);
    REQUIRE(out[0] == Catch::Approx(0.0F).margin(1e-6F));
    // Positions beyond the fade clamp instead of over-rotating the curve.
    mixEqualPower(a.data(), nullptr, out.data(), kFrames, 500, 100);
    REQUIRE(out[0] == Catch::Approx(0.0F).margin(1e-6F));
}

TEST_CASE("Equal-power mix is chunk-position independent") {
    constexpr std::size_t kFrames = 32;
    std::vector<float> a(2 * kFrames), b(2 * kFrames), whole(2 * kFrames), chunked(2 * kFrames);
    for (std::size_t i = 0; i < a.size(); ++i) {
        a[i] = 0.5F;
        b[i] = -0.25F;
    }
    mixEqualPower(a.data(), b.data(), whole.data(), kFrames, 0, kFrames);
    mixEqualPower(a.data(), b.data(), chunked.data(), kFrames / 2, 0, kFrames);
    mixEqualPower(a.data() + kFrames, b.data() + kFrames, chunked.data() + kFrames, kFrames / 2, kFrames / 2,
                  kFrames);
    for (std::size_t i = 0; i < whole.size(); ++i)
        REQUIRE(chunked[i] == Catch::Approx(whole[i]).margin(1e-6F));
}

TEST_CASE("Equal-power mix tolerates a null output buffer") {
    std::vector<float> a(2, 1.0F);
    mixEqualPower(a.data(), a.data(), nullptr, 1, 0, 1); // must not crash
}
