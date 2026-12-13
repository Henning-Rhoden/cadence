#include "segment_table.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("SegmentTable maps read counters to the audible segment") {
    SegmentTable table;
    REQUIRE_FALSE(table.at(0).has_value());

    table.push(1, "/a.flac", 0, 48000);
    table.push(2, "/b.flac", 48000, 24000);

    REQUIRE(table.size() == 2);
    REQUIRE(table.at(0)->uid == 1);
    REQUIRE(table.at(47999)->uid == 1);
    REQUIRE(table.at(48000)->uid == 2);
    REQUIRE(table.at(100000)->uid == 2);
}

TEST_CASE("SegmentTable keeps at least one segment and prunes old ones") {
    SegmentTable table;
    table.push(1, "/a.flac", 0, 48000);
    table.push(2, "/b.flac", 48000, 24000);
    table.push(3, "/c.flac", 72000, 24000);

    table.prune(48000);
    REQUIRE(table.size() == 2);
    REQUIRE(table.at(48000)->uid == 2);

    table.prune(100000);
    REQUIRE(table.size() == 1);
    REQUIRE(table.at(100000)->uid == 3);

    table.clear();
    REQUIRE(table.size() == 0);
    REQUIRE_FALSE(table.at(0).has_value());
}
