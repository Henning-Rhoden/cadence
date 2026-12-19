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

TEST_CASE("Scrobbler pending queue keeps the newest listens within the limit") {
    QJsonArray pending;
    for (int i = 0; i < 5; ++i)
        pending = Scrobbler::appendPending(pending, QJsonObject{{"n", i}}, 3);
    REQUIRE(pending.size() == 3);
    REQUIRE(pending.at(0).toObject().value("n").toInt() == 2);
    REQUIRE(pending.at(2).toObject().value("n").toInt() == 4);
    REQUIRE(Scrobbler::appendPending(pending, QJsonObject{{"n", 9}}, 0).isEmpty());
}

TEST_CASE("Scrobbler validate-token response respects the valid flag") {
    const auto invalid =
        Scrobbler::parseTokenValidation(R"({"code":200,"message":"Token invalid.","valid":false})");
    REQUIRE_FALSE(invalid.valid);
    REQUIRE(invalid.userName.isEmpty());

    const auto valid = Scrobbler::parseTokenValidation(
        R"({"code":200,"message":"Token valid.","valid":true,"user_name":"henne"})");
    REQUIRE(valid.valid);
    REQUIRE(valid.userName == QStringLiteral("henne"));

    // A malformed or flag-less answer must never count as valid.
    REQUIRE_FALSE(Scrobbler::parseTokenValidation(R"({"user_name":"henne"})").valid);
    REQUIRE_FALSE(Scrobbler::parseTokenValidation("not json").valid);
}

TEST_CASE("Scrobbler builds an imported payload for queued listens") {
    const auto listen =
        Scrobbler::buildListen(QStringLiteral("single"), QStringLiteral("Song"), QStringLiteral("Artist"),
                               QStringLiteral("Album"), 120000, 1700000000);
    REQUIRE(listen.value(QStringLiteral("listened_at")).toInteger() == 1700000000);
    const auto body = Scrobbler::buildPendingPayload(QJsonArray{listen});
    REQUIRE(body.value(QStringLiteral("listen_type")).toString() == QStringLiteral("imported"));
    REQUIRE(body.value(QStringLiteral("payload")).toArray().size() == 1);
}
