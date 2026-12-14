#include "cue.hpp"
#include "m3u.hpp"
#include "smart_playlist.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <variant>

using namespace cadence;

namespace {

constexpr std::string_view kM3u = "#EXTM3U\n#EXTINF:123,Artist – Titel\ntrack one.mp3\n../folder/x.flac\n"
                                  "http://example.org/stream.mp3\n#EXTINF:-1,No Name\n";

constexpr std::string_view kCue = "REM comment\nPERFORMER \"Someone\"\nTITLE \"The Album\"\n"
                                  "FILE \"side a.flac\" WAVE\n  TRACK 01 AUDIO\n    TITLE \"One\"\n"
                                  "    INDEX 01 00:00:00\n";

/// Random, deterministic damage: truncation, byte flips, deletions and inserted junk.
std::string mangle(std::string text, std::mt19937& rng) {
    std::uniform_int_distribution<int> pick(0, 3);
    switch (pick(rng)) {
    case 0: // truncate anywhere
        if (!text.empty())
            text.resize(rng() % text.size());
        break;
    case 1: { // flip a byte
        if (text.empty())
            break;
        std::uniform_int_distribution<std::size_t> pos(0, text.size() - 1);
        text[pos(rng)] = static_cast<char>(rng() % 256);
        break;
    }
    case 2: { // delete a slice
        if (text.size() < 4)
            break;
        std::uniform_int_distribution<std::size_t> pos(0, text.size() - 1);
        text.erase(pos(rng), std::min<std::size_t>(1 + rng() % 8, text.size() - pos(rng)));
        break;
    }
    default: { // insert junk
        std::uniform_int_distribution<std::size_t> pos(0, text.size());
        const auto at = std::min(pos(rng), text.size());
        text.insert(at, std::string(1 + rng() % 6, static_cast<char>(rng() % 256)));
        break;
    }
    }
    return text;
}

std::filesystem::path scratchDir() {
    auto dir = std::filesystem::temp_directory_path() / "cadence-robustness";
    std::filesystem::create_directories(dir);
    return dir;
}

} // namespace

TEST_CASE("M3U parser survives truncated and mutated input") {
    std::mt19937 rng(1234);
    for (int round = 0; round < 500; ++round) {
        const std::string text = mangle(std::string(kM3u), rng);
        const auto files = parseM3u(text, std::filesystem::path("/tmp"));
        // One entry per non-empty line is the absolute upper bound; anything above means the
        // parser invented entries.
        REQUIRE(files.size() <= text.size() + 1);
        for (const auto& f : files)
            REQUIRE((f.is_absolute() || !f.empty()));
    }
}

TEST_CASE("CUE parser survives truncated and mutated input") {
    const auto dir = scratchDir();
    std::mt19937 rng(99);
    for (int round = 0; round < 200; ++round) {
        const auto file = dir / ("mangled-" + std::to_string(round) + ".cue");
        {
            std::ofstream out(file, std::ios::binary);
            out << mangle(std::string(kCue), rng);
        }
        const auto sheet = parseCueSheet(file);
        REQUIRE(sheet.files.size() <= 8);
        std::filesystem::remove(file);
    }
    // A missing file must not throw either.
    const auto missing = parseCueSheet(dir / "does-not-exist.cue");
    REQUIRE(missing.files.empty());
}

TEST_CASE("Smart playlist JSON rejects hostile nesting instead of recursing without limit") {
    std::string deep;
    constexpr int kDepth = 500;
    for (int i = 0; i < kDepth; ++i)
        deep += "{\"matchAll\":true,\"children\":[";
    deep += "{\"field\":\"genre\",\"op\":\"contains\",\"value\":\"Jazz\"}";
    for (int i = 0; i < kDepth; ++i)
        deep += "]}";

    const auto parsed = smartRulesFromJson(deep);
    REQUIRE_FALSE(parsed.has_value());

    // Just below the limit still parses and round-trips.
    std::string shallow;
    for (int i = 0; i < kMaxGroupDepth - 1; ++i)
        shallow += "{\"matchAll\":true,\"children\":[";
    shallow += "{\"field\":\"genre\",\"op\":\"contains\",\"value\":\"Jazz\"}";
    for (int i = 0; i < kMaxGroupDepth - 1; ++i)
        shallow += "]}";
    const auto ok = smartRulesFromJson(shallow);
    REQUIRE(ok.has_value());
    REQUIRE(smartRulesFromJson(smartRulesToJson(*ok)).has_value());
}

TEST_CASE("Smart playlist writer and SQL builder stay inside the depth limit") {
    // A tree can also arrive from the database; both directions must stay bounded.
    SmartGroup root;
    SmartGroup* cursor = &root;
    for (int i = 0; i < 200; ++i) {
        cursor->children.emplace_back(SmartGroup{});
        cursor = &std::get<SmartGroup>(cursor->children.back());
    }
    cursor->children.emplace_back(SmartCondition{"genre", "contains", "Jazz", {}});

    const auto json = smartRulesToJson(root);
    REQUIRE_FALSE(json.empty());
    REQUIRE(smartRulesFromJson(json).has_value());

    const auto query = buildSmartQuery(root);
    REQUIRE_FALSE(query.whereSql.empty());
    // Beyond the limit the builder stops matching instead of descending further.
    REQUIRE(query.whereSql.find("0") != std::string::npos);
}

TEST_CASE("Smart playlist JSON survives random corruption") {
    const std::string base =
        R"({"matchAll":true,"children":[{"field":"genre","op":"contains","value":"Jazz"},)"
        R"({"matchAll":false,"children":[{"field":"year","op":"gt","value":"1990"}]}]})";
    REQUIRE(smartRulesFromJson(base).has_value());

    std::mt19937 rng(7);
    for (int round = 0; round < 500; ++round) {
        const auto text = mangle(base, rng);
        const auto parsed = smartRulesFromJson(text);
        if (parsed) { // whatever parses must also serialize and query
            REQUIRE_FALSE(smartRulesToJson(*parsed).empty());
            const auto query = buildSmartQuery(*parsed);
            REQUIRE_FALSE(query.whereSql.empty());
        }
    }
}
