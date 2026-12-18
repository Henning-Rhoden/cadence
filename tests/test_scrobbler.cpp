#include "scrobbler.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

TEST_CASE("Scrobbler payload carries duration_ms in additional_info") {
    const auto body =
        Scrobbler::buildPayload(QStringLiteral("single"), QStringLiteral("Song"), QStringLiteral("Artist"),
                                QStringLiteral("Album"), 245000, 1700000000);
    REQUIRE(body.value(QStringLiteral("listen_type")).toString() == QStringLiteral("single"));
    const auto payload = body.value(QStringLiteral("payload")).toArray();
    REQUIRE(payload.size() == 1);
    const auto listen = payload.at(0).toObject();
    REQUIRE(listen.value(QStringLiteral("listened_at")).toInteger() == 1700000000);
    const auto track = listen.value(QStringLiteral("track_metadata")).toObject();
    REQUIRE(track.value(QStringLiteral("track_name")).toString() == QStringLiteral("Song"));
    REQUIRE(track.value(QStringLiteral("artist_name")).toString() == QStringLiteral("Artist"));
    REQUIRE(track.value(QStringLiteral("release_name")).toString() == QStringLiteral("Album"));
    const auto info = track.value(QStringLiteral("additional_info")).toObject();
    REQUIRE(info.value(QStringLiteral("duration_ms")).toInteger() == 245000);
}

TEST_CASE("Scrobbler playing_now omits listened_at and unknown duration") {
    const auto body = Scrobbler::buildPayload(QStringLiteral("playing_now"), QStringLiteral("Song"),
                                              QStringLiteral("Artist"), QString(), 0, 1700000000);
    const auto listen = body.value(QStringLiteral("payload")).toArray().at(0).toObject();
    REQUIRE_FALSE(listen.contains(QStringLiteral("listened_at")));
    const auto track = listen.value(QStringLiteral("track_metadata")).toObject();
    REQUIRE_FALSE(track.contains(QStringLiteral("release_name")));
    const auto info = track.value(QStringLiteral("additional_info")).toObject();
    REQUIRE_FALSE(info.contains(QStringLiteral("duration_ms")));
}
