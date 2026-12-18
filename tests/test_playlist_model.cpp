#include "playlist_model.hpp"

#include <QCoreApplication>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <random>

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

std::filesystem::path tempDb() {
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
           ("cadence_test_plmodel_" + std::to_string(stamp) + "_" + std::to_string(rd()) + ".db");
}
} // namespace

TEST_CASE("PlaylistTracksModel keeps original order for filtered rows") {
    ensureApp();

    auto make = [](const char* path, const char* title, int durationMs) {
        TrackRecord rec;
        rec.path = path;
        rec.title = title;
        rec.artist = "Band";
        rec.album = "Album";
        rec.durationMs = durationMs;
        return rec;
    };
    PlaylistTracksModel tracks;
    tracks.setRows(7, {make("/m/alpha.flac", "Alpha", 1000), make("/m/beta.flac", "Beta", 2000),
                       make("/m/alpha-two.flac", "Alpha Two", 3000)});

    tracks.setFilter("alpha");
    REQUIRE(tracks.count() == 2);
    REQUIRE(tracks.totalDurationMs() == 4000);
    REQUIRE(tracks.record(0)->path == "/m/alpha.flac");
    REQUIRE(tracks.record(1)->path == "/m/alpha-two.flac");
    REQUIRE(tracks.data(tracks.index(0, 0), PlaylistTracksModel::TitleRole).toString() == "Alpha");
    REQUIRE(tracks.data(tracks.index(1, 0), PlaylistTracksModel::TitleRole).toString() == "Alpha Two");

    // A filtered visible row must still resolve to its original playlist entry, not row 0.
    tracks.setFilter("two");
    REQUIRE(tracks.count() == 1);
    REQUIRE(tracks.record(0)->path == "/m/alpha-two.flac");
    REQUIRE(tracks.record(0)->title == "Alpha Two");

    tracks.setFilter("missing");
    REQUIRE(tracks.count() == 0);
    REQUIRE(tracks.totalDurationMs() == 0);
    REQUIRE(tracks.record(0) == nullptr);

    tracks.setFilter("");
    REQUIRE(tracks.count() == 3);
    REQUIRE(tracks.record(1)->path == "/m/beta.flac");

    // Reloading the same playlist (e.g. after a move or remove) must keep the filter.
    tracks.setFilter("alpha");
    REQUIRE(tracks.count() == 2);
    tracks.setRows(7, {make("/m/alpha-two.flac", "Alpha Two", 3000), make("/m/beta.flac", "Beta", 2000),
                       make("/m/alpha.flac", "Alpha", 1000)});
    REQUIRE(tracks.filter() == "alpha");
    REQUIRE(tracks.count() == 2);
    REQUIRE(tracks.record(0)->path == "/m/alpha-two.flac");
    REQUIRE(tracks.record(1)->path == "/m/alpha.flac");

    // Switching to a different playlist clears the filter.
    tracks.setRows(8, {make("/m/gamma.flac", "Gamma", 500)});
    REQUIRE(tracks.filter().isEmpty());
    REQUIRE(tracks.count() == 1);
}

TEST_CASE("PlaylistModel reloads names and PlaylistTracksModel sums duration") {
    ensureApp();
    const auto file = tempDb();
    auto db = LibraryDb::open(file);
    REQUIRE(db);

    TrackRecord t;
    t.path = "/m/a.flac";
    t.title = "Song";
    t.artist = "Band";
    t.album = "LP";
    t.durationMs = 120000;
    REQUIRE(db->upsert(t, 1, "/m") > 0);
    const auto id = db->createPlaylist("Mix");
    REQUIRE(id > 0);
    REQUIRE(db->addToPlaylist(id, {t}));

    PlaylistModel lists;
    lists.reload(&*db);
    REQUIRE(lists.count() == 1);
    REQUIRE(lists.at(0)->name == "Mix");
    REQUIRE(lists.at(0)->trackCount == 1);
    REQUIRE(lists.coverPath(id).toStdString() == "/m/a.flac");

    PlaylistTracksModel tracks;
    tracks.setRows(id, db->playlistTracks(id));
    REQUIRE(tracks.count() == 1);
    REQUIRE(tracks.playlistId() == id);
    REQUIRE(tracks.totalDurationMs() == 120000);
    REQUIRE(tracks.record(0)->title == "Song");

    TrackRecord u = t;
    u.path = "/m/b.flac";
    u.title = "Another";
    u.artist = "Other";
    u.durationMs = 30000;
    tracks.setRows(id, {t, u});
    REQUIRE(tracks.count() == 2);
    tracks.setFilter("another");
    REQUIRE(tracks.count() == 1);
    REQUIRE(tracks.totalDurationMs() == 30000);
    REQUIRE(tracks.record(0)->title == "Another");
    tracks.setFilter("");
    REQUIRE(tracks.count() == 2);

    tracks.clear();
    REQUIRE(tracks.count() == 0);
    REQUIRE(tracks.playlistId() == 0);

    std::error_code ec;
    std::filesystem::remove(file, ec);
    std::filesystem::remove(file.string() + "-wal", ec);
    std::filesystem::remove(file.string() + "-shm", ec);
}
