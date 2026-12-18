#include "m3u.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("parseM3u resolves relative paths, skips comments and URLs") {
    const std::string text =
        "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:12,A - B\r\nsong.flac\r\n\r\n/abs/other.mp3\r\nhttp://x/y.mp3\r\n";
    const auto items = parseM3u(text, "/music/list");
    REQUIRE(items.size() == 2);
    REQUIRE(items[0] == std::filesystem::path("/music/list/song.flac"));
    REQUIRE(items[1] == std::filesystem::path("/abs/other.mp3"));
}

TEST_CASE("parseM3u handles file URIs and case-insensitive schemes") {
    const std::string text =
        "file:///music/a%20b.flac\nfile://localhost/music/c.mp3\nHTTPS://example/x.mp3\n";
    const auto items = parseM3u(text, "/ignored");
    REQUIRE(items.size() == 2);
    REQUIRE(items[0] == std::filesystem::path("/music/a b.flac"));
    REQUIRE(items[1] == std::filesystem::path("/music/c.mp3"));
}

TEST_CASE("writeM3u produces extended M3U") {
    TrackRecord t;
    t.path = "/m/a.ogg";
    t.title = "Title";
    t.artist = "Artist";
    t.durationMs = 183000;
    const auto s = writeM3u({t});
    REQUIRE(s == "#EXTM3U\n#EXTINF:183,Artist - Title\n/m/a.ogg\n");
}

TEST_CASE("writeM3u flattens embedded newlines so one track stays one entry") {
    TrackRecord t;
    t.path = "/m/a\nb.ogg";
    t.title = "Ti\ntle";
    t.artist = "Ar\rtist";
    t.durationMs = 1000;
    const auto s = writeM3u({t});
    REQUIRE(s.find("/m/a b.ogg") != std::string::npos);
    REQUIRE(s.find("Ar tist - Ti tle") != std::string::npos);
    REQUIRE(parseM3u(s, "/").size() == 1);
}

TEST_CASE("parseM3u skips non-file schemes regardless of case") {
    const auto items = parseM3u("FTP://x/a.mp3\nfile://localhost/music/z.flac\n", "/");
    REQUIRE(items.size() == 1);
    REQUIRE(items[0] == std::filesystem::path("/music/z.flac"));
}

TEST_CASE("parseM3u handles long schemes and rejects empty file URIs and NUL") {
    std::string text = "streaming+proto://host/x.mp3\nfile://\nfile:///\n/music/ok.flac\n/music/a";
    text.push_back('\0');
    text += "b.flac\n";
    const auto items = parseM3u(text, "/");
    REQUIRE(items.size() == 1);
    REQUIRE(items[0] == std::filesystem::path("/music/ok.flac"));
}
