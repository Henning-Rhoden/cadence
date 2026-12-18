#include "sleep_timer.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>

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

void waitMs(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}
} // namespace

TEST_CASE("SleepTimer emits countdown ticks and restarts for the same duration") {
    ensureApp();
    SleepTimer timer;
    int changed = 0;
    QObject::connect(&timer, &SleepTimer::changed, [&changed] { ++changed; });

    timer.setMinutes(1);
    REQUIRE(timer.minutes() == 1);
    REQUIRE(changed == 1);
    REQUIRE(timer.remainingSeconds() >= 59);

    // One timer tick must notify the UI even while the countdown is still running.
    waitMs(1150);
    REQUIRE(changed >= 2);
    REQUIRE(timer.remainingSeconds() <= 60);

    // Selecting the same duration again restarts the full countdown.
    timer.setMinutes(1);
    REQUIRE(changed >= 3);
    REQUIRE(timer.remainingSeconds() >= 59);

    timer.setMinutes(0);
    REQUIRE(timer.minutes() == 0);
    REQUIRE(timer.remainingSeconds() == 0);
    const int afterStop = changed;
    timer.setMinutes(0);
    REQUIRE(changed == afterStop);
}
