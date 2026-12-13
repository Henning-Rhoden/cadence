#include "cue.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>

using namespace cadence;
namespace fs = std::filesystem;

namespace {
fs::path tempCueDir() {
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return fs::temp_directory_path() /
           ("cadence_test_cue_" + std::to_string(stamp) + "_" + std::to_string(rd()));
}

void writeText(const fs::path& file, const std::string& text) {
    std::ofstream out(file, std::ios::binary);
    out << text;
}
} // namespace

TEST_CASE("parseCueSheet resolves quoted and unquoted FILE entries once") {
    const auto dir = tempCueDir();
    fs::create_directories(dir);
    const auto cue = dir / "album.cue";
    writeText(cue, "\xEF\xBB\xBF"
                   "PERFORMER \"The Band\"\r\n"
                   "TITLE \"Live & Loud\"\r\n"
                   "FILE \"disc one.flac\" WAVE\r\n"
                   "  TRACK 01 AUDIO\r\n"
                   "    TITLE \"Track title must not become the album\"\r\n"
                   "    INDEX 01 00:00:00\r\n"
                   "FILE disc-two.mp3 MP3\r\n"
                   "  TRACK 02 AUDIO\r\n"
                   "    INDEX 01 00:00:00\r\n"
                   "FILE \"disc one.flac\" WAVE\r\n");

    const auto sheet = parseCueSheet(cue);
    REQUIRE(sheet.title == "Live & Loud");
    REQUIRE(sheet.files.size() == 2);
    REQUIRE(sheet.files[0] == dir / "disc one.flac");
    REQUIRE(sheet.files[1] == dir / "disc-two.mp3");

    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST_CASE("parseCueSheet ignores track titles and handles missing sheets") {
    const auto dir = tempCueDir();
    fs::create_directories(dir);
    const auto cue = dir / "tracks.cue";
    writeText(cue, "FILE \"one.wav\" WAVE\n"
                   "  TRACK 01 AUDIO\n"
                   "    TITLE \"Only a track\"\n");
    const auto sheet = parseCueSheet(cue);
    REQUIRE(sheet.title.empty());
    REQUIRE(sheet.files.size() == 1);
    REQUIRE(sheet.files[0] == dir / "one.wav");

    REQUIRE(parseCueSheet(dir / "missing.cue").files.empty());

    std::error_code ec;
    fs::remove_all(dir, ec);
}
