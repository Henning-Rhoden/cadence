#include "metadata.hpp"
#include "test_wav.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

using namespace cadence;

namespace {
const auto kDir = [] {
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
           ("cadence_test_cover_" + std::to_string(stamp) + "_" + std::to_string(rd()));
}();

struct Cleanup {
    ~Cleanup() {
        std::error_code ec;
        std::filesystem::remove_all(kDir, ec);
    }
} gCleanup;

// 1x1 PNG
const std::vector<unsigned char> kPng{
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00,
    0x00, 0x00, 0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x01,
    0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
void writeSineAiff(const std::filesystem::path& path) {
    constexpr std::uint32_t frames = 441; // 0.01 s at 44.1 kHz
    constexpr std::uint32_t dataBytes = frames * 4;
    std::ofstream f(path, std::ios::binary);
    auto w16 = [&](std::uint16_t v) {
        const unsigned char b[2] = {static_cast<unsigned char>(v >> 8), static_cast<unsigned char>(v)};
        f.write(reinterpret_cast<const char*>(b), 2);
    };
    auto w32 = [&](std::uint32_t v) {
        const unsigned char b[4] = {static_cast<unsigned char>(v >> 24), static_cast<unsigned char>(v >> 16),
                                    static_cast<unsigned char>(v >> 8), static_cast<unsigned char>(v)};
        f.write(reinterpret_cast<const char*>(b), 4);
    };
    f.write("FORM", 4);
    w32(46 + dataBytes);
    f.write("AIFF", 4);
    f.write("COMM", 4);
    w32(18);
    w16(2);
    w32(frames);
    w16(16);
    const unsigned char rate80[10] = {0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0};
    f.write(reinterpret_cast<const char*>(rate80), 10);
    f.write("SSND", 4);
    w32(8 + dataBytes);
    w32(0);
    w32(0);
    std::vector<char> silence(dataBytes, 0);
    f.write(silence.data(), static_cast<std::streamsize>(silence.size()));
}
} // namespace

TEST_CASE("readCoverBytes falls back to folder artwork") {
    std::filesystem::create_directories(kDir);
    const auto audio = kDir / "song.wav";
    {
        std::ofstream f(audio, std::ios::binary);
        f << "not a real wav";
    }
    REQUIRE(readCoverBytes(audio).empty());

    {
        std::ofstream f(kDir / "cover.png", std::ios::binary);
        f.write(reinterpret_cast<const char*>(kPng.data()), static_cast<std::streamsize>(kPng.size()));
    }
    const auto bytes = readCoverBytes(audio);
    REQUIRE(bytes == kPng);
    REQUIRE(coverCacheStamp(audio) != 0);
}

TEST_CASE("readCoverBytes finds Cover.JPG case-insensitively") {
    const auto dir = kDir / "case";
    std::filesystem::create_directories(dir);
    const auto audio = dir / "track.flac";
    {
        std::ofstream f(audio);
        f << "x";
    }
    {
        std::ofstream f(dir / "Cover.PNG", std::ios::binary);
        f.write(reinterpret_cast<const char*>(kPng.data()), static_cast<std::streamsize>(kPng.size()));
    }
    REQUIRE(readCoverBytes(audio) == kPng);
}

TEST_CASE("isSupportedAudioFile matches known extensions case-insensitively") {
    REQUIRE(isSupportedAudioFile("a.MP3"));
    REQUIRE(isSupportedAudioFile("a.flac"));
    REQUIRE(isSupportedAudioFile("a.opus"));
    REQUIRE(isSupportedAudioFile("a.m4a"));
    REQUIRE(isSupportedAudioFile("a.wv"));
    REQUIRE_FALSE(isSupportedAudioFile("a.txt"));
    REQUIRE_FALSE(isSupportedAudioFile("a.mp4"));
}

TEST_CASE("writeTrackTags writes fields and embeds a cover in WAV") {
    // Keep the WAV away from the shared temp directory: readCoverBytes() deliberately falls
    // back to folder artwork, so an unrelated cover.jpg there would hide cover removal.
    const auto tagDir = kDir / "wav-tags";
    std::filesystem::create_directories(tagDir);
    const auto audio = tagDir / "audio.wav";
    std::filesystem::rename(test::writeSineWav(1), audio);

    TagEditFields edit;
    edit.title = "Tag Title";
    edit.artist = "Tag Artist";
    edit.album = "Tag Album";
    edit.albumArtist = "Album Artist";
    edit.genre = "Electronic";
    edit.year = 2024;
    edit.track = 3;
    edit.disc = 1;
    edit.comment = "hello";
    edit.coverBytes = kPng;
    edit.coverMime = "image/png";
    edit.coverAction = TagEditFields::CoverAction::Replace;

    const auto written = writeTrackTags(audio, edit);
    REQUIRE(written.has_value());

    const auto rec = readTrackRecord(audio);
    REQUIRE(rec.has_value());
    REQUIRE(rec->title == "Tag Title");
    REQUIRE(rec->artist == "Tag Artist");
    REQUIRE(rec->album == "Tag Album");
    REQUIRE(rec->albumArtist == "Album Artist");
    REQUIRE(rec->genre == "Electronic");
    REQUIRE(rec->year == 2024);
    REQUIRE(rec->track == 3);
    REQUIRE(rec->disc == 1);
    REQUIRE(rec->comment == "hello");
    REQUIRE(readCoverBytes(audio) == kPng);

    TagEditFields removeCover;
    removeCover.coverAction = TagEditFields::CoverAction::Remove;
    REQUIRE(writeTrackTags(audio, removeCover).has_value());
    REQUIRE(readCoverBytes(audio).empty());

    std::filesystem::remove(audio);
}

TEST_CASE("writeTrackTags edits the target of a symlinked file and keeps the symlink") {
    const auto tagDir = kDir / "symlink-tags";
    std::filesystem::create_directories(tagDir);
    const auto audio = tagDir / "real.wav";
    const auto link = tagDir / "link.wav";
    std::filesystem::rename(test::writeSineWav(1), audio);
    std::error_code ec;
    std::filesystem::create_symlink(audio, link, ec);
    if (ec)
        return; // symlinks unavailable on this platform

    TagEditFields edit;
    edit.title = "Linked Title";
    REQUIRE(writeTrackTags(link, edit).has_value());
    REQUIRE(std::filesystem::is_symlink(std::filesystem::symlink_status(link)));
    const auto rec = readTrackRecord(audio);
    REQUIRE(rec.has_value());
    REQUIRE(rec->title == "Linked Title");
    const auto viaLink = readTrackRecord(link);
    REQUIRE(viaLink.has_value());
    REQUIRE(viaLink->title == "Linked Title");
    std::filesystem::remove(link, ec);
    std::filesystem::remove(audio, ec);
}

TEST_CASE("writeTrackTags embeds and removes a cover in AIFF") {
    // Own subfolder: the shared kDir holds cover.png from another test, and readCoverBytes()
    // falls back to folder artwork, which would hide the removed embedded cover.
    const auto tagDir = kDir / "aiff-tags";
    std::filesystem::create_directories(tagDir);
    const auto audio = tagDir / "cover.aiff";
    writeSineAiff(audio);

    TagEditFields replace;
    replace.coverBytes = kPng;
    replace.coverMime = "image/png";
    replace.coverAction = TagEditFields::CoverAction::Replace;
    REQUIRE(writeTrackTags(audio, replace).has_value());
    REQUIRE(readCoverBytes(audio) == kPng);

    TagEditFields remove;
    remove.coverAction = TagEditFields::CoverAction::Remove;
    REQUIRE(writeTrackTags(audio, remove).has_value());
    REQUIRE(readCoverBytes(audio).empty());
    // The atomic write must not leave its temporary sibling behind.
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(tagDir))
        if (entry.is_regular_file())
            ++files;
    REQUIRE(files == 1);
    std::filesystem::remove(audio);
}

TEST_CASE("writeTrackTags reports a stable error code for missing files") {
    const auto missing = kDir / "does-not-exist.flac";
    const auto result = writeTrackTags(missing, TagEditFields{});
    REQUIRE_FALSE(result.has_value());
    REQUIRE(result.error().code == TagWriteErrorCode::NotFound);
    REQUIRE_FALSE(result.error().detail.empty());
}

TEST_CASE("readTrackRecord falls back to the file name when tags are missing") {
    std::filesystem::create_directories(kDir);
    const auto audio = kDir / "My Song.wav";
    {
        std::ofstream f(audio);
        f << "x";
    }
    auto rec = readTrackRecord(audio);
    REQUIRE(rec.has_value());
    REQUIRE(rec->title == "My Song");
    REQUIRE(rec->format == "WAV");
    REQUIRE(rec->path.find("My Song.wav") != std::string::npos);
    REQUIRE(std::isnan(rec->rgTrackGain));
}
