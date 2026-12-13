#include "frame_ring.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <numeric>
#include <span>
#include <thread>
#include <vector>

using cadence::FrameRing;

TEST_CASE("FrameRing basic write/read keeps order and counters") {
    FrameRing ring(8);
    REQUIRE(ring.capacity() == 8);
    std::vector<float> in(2 * 5);
    std::iota(in.begin(), in.end(), 1.0F);
    REQUIRE(ring.write(in.data(), 5) == 5);
    REQUIRE(ring.readable() == 5);
    std::vector<float> out(2 * 5);
    REQUIRE(ring.read(out.data(), 5) == 5);
    REQUIRE(out == in);
    REQUIRE(ring.readCount() == 5);
    REQUIRE(ring.writeCount() == 5);
}

TEST_CASE("FrameRing span overloads match the pointer API") {
    FrameRing ring(8);
    const std::array<float, 8> in{1, -1, 2, -2, 3, -3, 4, -4};
    REQUIRE(ring.write(std::span<const float>(in)) == 4);
    std::array<float, 8> out{};
    REQUIRE(ring.read(std::span<float>(out)) == 4);
    REQUIRE(out == in);
    REQUIRE(ring.readable() == 0);
}

TEST_CASE("FrameRing never overfills and wraps correctly") {
    FrameRing ring(4);
    std::vector<float> in(2 * 6, 1.0F);
    REQUIRE(ring.write(in.data(), 6) == 4);
    std::vector<float> out(2 * 3);
    REQUIRE(ring.read(out.data(), 3) == 3);
    REQUIRE(ring.writable() == 3);
    REQUIRE(ring.write(in.data(), 6) == 3);
}

TEST_CASE("FrameRing dropAll advances the read clock") {
    FrameRing ring(16);
    std::vector<float> in(2 * 10, 0.5F);
    ring.write(in.data(), 10);
    REQUIRE(ring.discardAll() == 10);
    REQUIRE(ring.readable() == 0);
    REQUIRE(ring.readCount() == ring.writeCount());
}

TEST_CASE("FrameRing SPSC stress keeps sample order") {
    FrameRing ring(1024);
    constexpr std::size_t kTotal = 200000;
    std::thread producer([&] {
        std::size_t next = 0;
        std::vector<float> buf(2 * 64);
        while (next < kTotal) {
            const auto n = std::min<std::size_t>(64, kTotal - next);
            for (std::size_t i = 0; i < n; ++i)
                buf[2 * i] = buf[2 * i + 1] = static_cast<float>(next + i);
            std::size_t done = 0;
            while (done < n) {
                const auto w = ring.write(buf.data() + 2 * done, n - done);
                done += w;
                if (w == 0)
                    std::this_thread::yield();
            }
            next += n;
        }
    });
    std::size_t expect = 0;
    bool ordered = true;
    std::vector<float> buf(2 * 64);
    while (expect < kTotal) {
        const auto n = ring.read(buf.data(), 64);
        for (std::size_t i = 0; i < n; ++i)
            if (buf[2 * i] != static_cast<float>(expect + i))
                ordered = false;
        expect += n;
    }
    producer.join();
    REQUIRE(ordered);
    REQUIRE(ring.readCount() == kTotal);
}
