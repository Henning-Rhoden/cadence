#include "session_state.hpp"

#include <QSettings>
#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

using namespace cadence;

namespace {
TrackRecord rec(const char* path, const char* title, std::int64_t ms) {
    TrackRecord t;
    t.path = path;
    t.title = title;
    t.artist = "Artist";
    t.album = "Album";
    t.durationMs = ms;
    return t;
}
} // namespace

TEST_CASE("Session queue round-trips through QSettings") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QSettings settings(dir.filePath("session.ini"), QSettings::IniFormat);

    const std::vector<TrackRecord> tracks{rec("/m/1.flac", "One", 1000), rec("/m/2.flac", "Two", 2000)};
    session::saveQueue(settings, tracks, 1, 4321);
    settings.sync();

    auto loaded = session::loadQueue(settings);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->tracks.size() == 2);
    REQUIRE(loaded->tracks[0].path == "/m/1.flac");
    REQUIRE(loaded->tracks[1].title == "Two");
    REQUIRE(loaded->tracks[1].durationMs == 2000);
    REQUIRE(loaded->currentRow == 1);
    REQUIRE(loaded->positionMs == 4321);
}

TEST_CASE("Session queue clamps stale rows and ignores broken JSON") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QSettings settings(dir.filePath("session.ini"), QSettings::IniFormat);

    session::saveQueue(settings, {rec("/m/1.flac", "One", 1000)}, 99, -5);
    auto loaded = session::loadQueue(settings);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->currentRow == -1);
    REQUIRE(loaded->positionMs == 0);

    settings.setValue(QStringLiteral("queue/items"), QStringLiteral("{broken"));
    REQUIRE_FALSE(session::loadQueue(settings).has_value());

    // Empty queues remove the keys instead of storing "[]" forever.
    session::saveQueue(settings, {}, 0, 0);
    REQUIRE_FALSE(settings.contains(QStringLiteral("queue/items")));
    REQUIRE_FALSE(settings.contains(QStringLiteral("queue/currentRow")));
    REQUIRE_FALSE(settings.contains(QStringLiteral("queue/positionMs")));
    REQUIRE_FALSE(session::loadQueue(settings).has_value());
}

TEST_CASE("Session queue skips live radio streams but keeps podcast episodes") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QSettings settings(dir.filePath("session.ini"), QSettings::IniFormat);

    TrackRecord radio = rec("https://radio.example/stream", "Station", 0);
    radio.liveStream = true;
    TrackRecord episode = rec("https://podcast.example/ep1.mp3", "Episode", 120000);
    const std::vector<TrackRecord> tracks{rec("/m/1.flac", "One", 1000), radio, episode};
    session::saveQueue(settings, tracks, 1, 9999);
    settings.sync();

    auto loaded = session::loadQueue(settings);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->tracks.size() == 2);
    REQUIRE(loaded->tracks[0].path == "/m/1.flac");
    REQUIRE(loaded->tracks[1].path == "https://podcast.example/ep1.mp3");
    REQUIRE_FALSE(loaded->tracks[1].liveStream);
    // The live stream was the current row, so nothing is resumed.
    REQUIRE(loaded->currentRow == -1);
    REQUIRE(loaded->positionMs == 0);

    // A queue with only a live stream is removed completely.
    session::saveQueue(settings, {radio}, 0, 5000);
    REQUIRE_FALSE(settings.contains(QStringLiteral("queue/items")));
    REQUIRE_FALSE(session::loadQueue(settings).has_value());

    // A later row keeps its adjusted current index.
    session::saveQueue(settings, tracks, 2, 1234);
    auto podcast = session::loadQueue(settings);
    REQUIRE(podcast.has_value());
    REQUIRE(podcast->currentRow == 1);
    REQUIRE(podcast->positionMs == 1234);
}
