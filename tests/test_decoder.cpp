#include "decoder.hpp"
#include "test_wav.hpp"
#include "types.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace cadence;

namespace {
std::size_t decodeAll(Decoder& d) {
    std::vector<float> buf;
    while (d.readInto(buf) == Decoder::Status::Ok) {
    }
    return buf.size() / kChannels;
}
} // namespace

TEST_CASE("Decoder decodes WAV to 48 kHz stereo float with correct length") {
    const auto path = test::writeSineWav(2);
    auto dec = Decoder::open(path.string());
    REQUIRE(dec.has_value());
    REQUIRE(std::abs((*dec)->durationFrames() - 2 * kSampleRate) < 480);
    const auto frames = static_cast<std::int64_t>(decodeAll(**dec));
    REQUIRE(std::abs(frames - 2 * kSampleRate) < 480);
    std::filesystem::remove(path);
}

TEST_CASE("Decoder seek is sample accurate") {
    const auto path = test::writeSineWav(2);
    auto dec = Decoder::open(path.string());
    REQUIRE(dec.has_value());
    REQUIRE((*dec)->seek(kSampleRate)); // 1 s
    const auto frames = static_cast<std::int64_t>(decodeAll(**dec));
    REQUIRE(std::abs(frames - kSampleRate) < 480);
    std::filesystem::remove(path);
}

TEST_CASE("Decoder reports error for missing file") {
    REQUIRE_FALSE(Decoder::open("/does/not/exist.flac").has_value());
}

TEST_CASE("Decoder refuses a non-audio file") {
    const auto path = std::filesystem::temp_directory_path() / "cadence_not_audio.txt";
    {
        std::ofstream f(path);
        f << "hello";
    }
    REQUIRE_FALSE(Decoder::open(path.string()).has_value());
    std::filesystem::remove(path);
}

TEST_CASE("Decoder readInto returns Eof after the stream is drained") {
    const auto path = test::writeSineWav(1);
    auto dec = Decoder::open(path.string());
    REQUIRE(dec);
    decodeAll(**dec);
    std::vector<float> extra;
    REQUIRE((*dec)->readInto(extra) == Decoder::Status::Eof);
    REQUIRE(extra.empty());
    std::filesystem::remove(path);
}
