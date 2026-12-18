#include "online_metadata.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("OnlineMetadata escapes Lucene query special characters") {
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("AC/DC")) == QStringLiteral("AC/DC"));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("Say \"Hello\"")) ==
            QStringLiteral("Say \\\"Hello\\\""));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("Back\\slash")) ==
            QStringLiteral("Back\\\\slash"));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("plain")) == QStringLiteral("plain"));
}
