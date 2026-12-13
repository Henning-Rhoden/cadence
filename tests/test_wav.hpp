#pragma once
#include "types.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

namespace cadence::test {

inline std::filesystem::path writeSineWav(int seconds, int hz = 440) {
    static std::atomic<unsigned> counter{0};
    static const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    static const auto salt = std::random_device{}();
    const auto path = std::filesystem::temp_directory_path() /
                      ("cadence_test_sine_" + std::to_string(stamp) + "_" + std::to_string(salt) + "_" +
                       std::to_string(counter.fetch_add(1)) + ".wav");
    constexpr std::uint32_t rate = 44100;
    const auto sec = static_cast<std::uint32_t>(std::max(seconds, 1));
    const std::uint32_t frames = rate * sec;
    const std::uint32_t dataBytes = frames * 4;
    std::ofstream f(path, std::ios::binary);
    auto w32 = [&](std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto w16 = [&](std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF", 4);
    w32(36 + dataBytes);
    f.write("WAVEfmt ", 8);
    w32(16);
    w16(1);
    w16(2);
    w32(rate);
    w32(rate * 4);
    w16(4);
    w16(16);
    f.write("data", 4);
    w32(dataBytes);
    for (std::uint32_t i = 0; i < frames; ++i) {
        const auto s = static_cast<std::int16_t>(
            12000.0 * std::sin(2.0 * 3.14159265 * hz * i / static_cast<double>(rate)));
        w16(static_cast<std::uint16_t>(s));
        w16(static_cast<std::uint16_t>(s));
    }
    return path;
}

inline std::filesystem::path writeDummyAudio(const std::filesystem::path& dir, const std::string& name) {
    std::filesystem::create_directories(dir);
    const auto path = dir / name;
    std::ofstream f(path, std::ios::binary);
    f << "not a real audio file";
    return path;
}

} // namespace cadence::test
