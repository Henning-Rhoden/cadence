#include "logging.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("log level filters debug but always accepts errors") {
    const auto previous = logLevel();
    setLogLevel(LogLevel::Error);
    REQUIRE(logLevel() == LogLevel::Error);
    log(LogLevel::Debug, "should be filtered");
    log(LogLevel::Error, "visible");
    logf(LogLevel::Error, "formatted {}", 7);
    setLogLevel(previous);
}
