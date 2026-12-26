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

TEST_CASE("Scrobbler removes only acknowledged listens from a full pending queue") {
    // Flush started with [a, b, c] and a new failed listen d arrived while the request was in
    // flight. The cap dropped a; only b and c were acknowledged, d must stay queued.
    const QJsonArray sent{QJsonObject{{"n", 0}}, QJsonObject{{"n", 1}}, QJsonObject{{"n", 2}}};
    const QJsonArray pending = Scrobbler::appendPending(sent, QJsonObject{{"n", 3}}, 3);
    REQUIRE(pending.size() == 3);
    REQUIRE(pending.at(0).toObject().value("n").toInt() == 1);
    REQUIRE(pending.at(2).toObject().value("n").toInt() == 3);
    const auto remaining = Scrobbler::removeSentBatch(pending, sent);
    REQUIRE(remaining.size() == 1);
    REQUIRE(remaining.at(0).toObject().value("n").toInt() == 3);

    // Without the cap drop, all sent entries are removed and the appended listen stays.
    const QJsonArray small{QJsonObject{{"n", 0}}, QJsonObject{{"n", 1}}};
    const QJsonArray withNew = Scrobbler::appendPending(small, QJsonObject{{"n", 2}}, 100);
    const auto kept = Scrobbler::removeSentBatch(withNew, small);
    REQUIRE(kept.size() == 1);
    REQUIRE(kept.at(0).toObject().value("n").toInt() == 2);

    // Identical listens are removed only as often as they were sent.
    const QJsonArray sameSent{QJsonObject{{"n", 7}}};
    const QJsonArray samePending{QJsonObject{{"n", 7}}, QJsonObject{{"n", 7}}};
    const auto oneLeft = Scrobbler::removeSentBatch(samePending, sameSent);
    REQUIRE(oneLeft.size() == 1);
    REQUIRE(Scrobbler::removeSentBatch({}, sameSent).isEmpty());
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
