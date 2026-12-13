#include "queue_navigator.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace cadence;

namespace {
const std::vector<TrackUid> kUids{1, 2, 3};
}

TEST_CASE("Navigator walks linearly and wraps with repeat-all") {
    QueueNavigator nav(42);
    REQUIRE(nav.nextRow(kUids, 0, 0) == 0);
    REQUIRE(nav.nextRow(kUids, 1, 0) == 1);
    REQUIRE(nav.nextRow(kUids, 2, 0) == 2);
    REQUIRE(nav.nextRow(kUids, 3, 0) == -1);
    REQUIRE(nav.nextRow(kUids, 3, 1) == 0);
}

TEST_CASE("Navigator handles repeat-one and empty queues") {
    QueueNavigator nav(1);
    REQUIRE(nav.nextRow(kUids, 1, 2) == -1);
    REQUIRE(nav.nextRow({}, 0, 0) == -1);
    REQUIRE(nav.previousRow({}, 0, 0) == -1);
}

TEST_CASE("Navigator shuffle plays every track once before repeating") {
    QueueNavigator nav(7);
    nav.setShuffle(true, 1);
    std::vector<TrackUid> seen;
    TrackUid current = 1;
    for (int i = 0; i < 2; ++i) {
        const int row = nav.nextRow(kUids, current, 0);
        REQUIRE(row >= 0);
        current = kUids[static_cast<std::size_t>(row)];
        seen.push_back(current);
        nav.markPlayed(current);
    }
    REQUIRE(seen.size() == 2);
    REQUIRE(seen[0] != seen[1]);
    REQUIRE(nav.nextRow(kUids, current, 0) == -1); // all played, repeat off
}

TEST_CASE("Navigator shuffle wraps with repeat-all and keeps one track playable") {
    QueueNavigator nav(3);
    nav.setShuffle(true, 1);
    nav.markPlayed(2);
    nav.markPlayed(3);
    REQUIRE(nav.nextRow(kUids, 3, 1) >= 0); // pool reset, one candidate

    QueueNavigator single(3);
    single.setShuffle(true, 9);
    const std::vector<TrackUid> one{9};
    REQUIRE(single.nextRow(one, 9, 1) == 0);
}

TEST_CASE("Navigator previous uses history and falls back to the queue order") {
    QueueNavigator nav(5);
    nav.noteChange(1, 2);
    nav.noteChange(2, 3);
    REQUIRE(nav.hasHistory());
    REQUIRE(nav.previousRow(kUids, 3, 0) == 1); // history: 2
    REQUIRE(nav.previousRow(kUids, 2, 0) == 0); // history: 1
    REQUIRE(nav.previousRow(kUids, 1, 0) == -1);
    REQUIRE(nav.previousRow(kUids, 1, 1) == 2);
}

TEST_CASE("Navigator history is capped") {
    QueueNavigator nav(1);
    std::vector<TrackUid> uids;
    uids.reserve(QueueNavigator::kMaxHistory + 50);
    for (std::size_t i = 1; i <= QueueNavigator::kMaxHistory + 40; ++i)
        uids.push_back(static_cast<TrackUid>(i));
    for (std::size_t i = 1; i + 1 < uids.size(); ++i)
        nav.noteChange(uids[i - 1], uids[i]);
    int steps = 0;
    TrackUid current = uids.back();
    while (nav.hasHistory()) {
        const int row = nav.previousRow(uids, current, 0);
        REQUIRE(row >= 0);
        current = uids[static_cast<std::size_t>(row)];
        ++steps;
        REQUIRE(steps <= static_cast<int>(QueueNavigator::kMaxHistory));
    }
    REQUIRE(steps == static_cast<int>(QueueNavigator::kMaxHistory));
}

TEST_CASE("Navigator ignores the current track when recording history") {
    QueueNavigator nav(5);
    REQUIRE_FALSE(nav.hasHistory());
    nav.noteChange(0, 0);
    REQUIRE_FALSE(nav.hasHistory());
    REQUIRE(nav.previousRow(kUids, 0, 0) == -1);
    nav.noteChange(0, 2);
    REQUIRE_FALSE(nav.hasPlayed(1));
    REQUIRE(nav.hasPlayed(2));
}
