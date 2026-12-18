#include "net_util.hpp"
#include "online_metadata.hpp"

#include <QBuffer>
#include <QByteArray>

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("OnlineMetadata escapes Lucene query special characters") {
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("AC/DC")) == QStringLiteral("AC\\/DC"));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("Say \"Hello\"")) ==
            QStringLiteral("Say \\\"Hello\\\""));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("Back\\slash")) ==
            QStringLiteral("Back\\\\slash"));
    REQUIRE(OnlineMetadata::escapeQueryTerm(QStringLiteral("plain")) == QStringLiteral("plain"));
}

TEST_CASE("readBounded accepts data up to the limit and rejects larger data") {
    const QByteArray exact(1024, 'x');
    QBuffer exactBuffer;
    exactBuffer.setData(exact);
    REQUIRE(exactBuffer.open(QIODevice::ReadOnly));
    const auto ok = readBounded(&exactBuffer, 1024);
    REQUIRE(ok.has_value());
    REQUIRE(*ok == exact);

    const QByteArray oneMore(1025, 'x');
    QBuffer bigBuffer;
    bigBuffer.setData(oneMore);
    REQUIRE(bigBuffer.open(QIODevice::ReadOnly));
    REQUIRE_FALSE(readBounded(&bigBuffer, 1024).has_value());

    QBuffer emptyBuffer;
    REQUIRE(emptyBuffer.open(QIODevice::ReadOnly));
    const auto empty = readBounded(&emptyBuffer, 16);
    REQUIRE(empty.has_value());
    REQUIRE(empty->isEmpty());
    REQUIRE_FALSE(readBounded(nullptr, 16).has_value());
}
