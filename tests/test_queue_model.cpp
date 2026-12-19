#include "queue_model.hpp"

#include <QCoreApplication>

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    return new QCoreApplication(argc, argv);
}

TrackRecord rec(const char* title, const char* path, std::int64_t ms = 1000) {
    TrackRecord t;
    t.title = title;
    t.path = path;
    t.durationMs = ms;
    return t;
}
} // namespace

TEST_CASE("QueueModel append, current uid and bulk insert") {
    ensureApp();
    QueueModel q;
    REQUIRE(q.count() == 0);
    const auto a = q.append(rec("A", "/a.flac", 1000));
    const auto b = q.append(rec("B", "/b.flac", 2000));
    REQUIRE(q.count() == 2);
    REQUIRE(a != b);
    REQUIRE(q.uidAt(0) == a);
    REQUIRE(q.totalDurationMs() == 3000);
    q.setCurrentUid(b);
    REQUIRE(q.currentIndex() == 1);
    REQUIRE(q.indexOfUid(a) == 0);

    q.appendBatch({rec("C", "/c.flac", 500), rec("D", "/d.flac", 500)});
    REQUIRE(q.count() == 4);
    REQUIRE(q.totalDurationMs() == 4000);
}

TEST_CASE("QueueModel remaining duration counts from the current entry") {
    ensureApp();
    QueueModel q;
    REQUIRE(q.remainingDurationMs() == 0);
    q.append(rec("A", "/a.flac", 1000));
    const auto b = q.append(rec("B", "/b.flac", 2000));
    q.append(rec("C", "/c.flac", 3000));
    REQUIRE(q.remainingDurationMs() == 6000);
    q.setCurrentUid(b);
    REQUIRE(q.remainingDurationMs() == 5000);
    REQUIRE(q.remainingDurationMs(500) == 4500);
    REQUIRE(q.remainingDurationMs(999999) == 3000);
}

TEST_CASE("QueueModel remaining duration without current entry and clamped positions") {
    ensureApp();
    QueueModel q;
    REQUIRE(q.remainingDurationMs() == 0);
    REQUIRE(q.remainingDurationMs(5000) == 0);
    const auto a = q.append(rec("A", "/a.flac", 1000));
    const auto b = q.append(rec("B", "/b.flac", 2000));
    REQUIRE(q.remainingDurationMs() == 3000);
    REQUIRE(q.remainingDurationMs(500) == 3000);
    q.setCurrentUid(a);
    REQUIRE(q.remainingDurationMs(-400) == 3000);
    REQUIRE(q.remainingDurationMs(400) == 2600);
    REQUIRE(q.remainingDurationMs(999999) == 2000);
    q.setCurrentUid(b);
    REQUIRE(q.remainingDurationMs(0) == 2000);
    REQUIRE(q.remainingDurationMs(500) == 1500);
    REQUIRE(q.remainingDurationMs(5000) == 0);
    q.clear();
    REQUIRE(q.remainingDurationMs() == 0);
}

TEST_CASE("QueueModel move and remove keep the current uid") {
    ensureApp();
    QueueModel q;
    q.append(rec("A", "/a.flac"));
    const auto b = q.append(rec("B", "/b.flac"));
    const auto c = q.append(rec("C", "/c.flac"));
    q.setCurrentUid(b);
    q.move(2, 0); // C, A, B
    REQUIRE(q.uidAt(0) == c);
    REQUIRE(q.uidAt(2) == b);
    REQUIRE(q.currentIndex() == 2);
    q.removeAt(0);
    REQUIRE(q.count() == 2);
    REQUIRE(q.uidAt(1) == b);
    REQUIRE(q.currentIndex() == 1);
    q.removeAt(1);
    REQUIRE(q.indexOfUid(b) == -1);
    REQUIRE(q.currentIndex() == -1);
}

TEST_CASE("QueueModel setRatingForPath updates every matching row") {
    ensureApp();
    QueueModel q;
    q.append(rec("A", "/same.flac"));
    q.append(rec("B", "/other.flac"));
    q.append(rec("A2", "/same.flac"));
    q.setRatingForPath("/same.flac", 5);
    REQUIRE(q.record(0)->rating == 5);
    REQUIRE(q.record(1)->rating == 0);
    REQUIRE(q.record(2)->rating == 5);
    q.setRatingForPath("/same.flac", 99);
    REQUIRE(q.record(0)->rating == 5);
    q.clear();
    REQUIRE(q.count() == 0);
}
