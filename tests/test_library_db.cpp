#include "library_db.hpp"

#include <catch2/catch_test_macros.hpp>

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <random>
#include <utility>

using namespace cadence;

namespace {
const auto kFile = [] {
    // Unique per process: ctest -j runs the Catch2 test cases in parallel processes.
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
           ("cadence_test_lib_" + std::to_string(stamp) + "_" + std::to_string(rd()) + ".db");
}();

void resetDb() {
    std::error_code ec;
    std::filesystem::remove(kFile, ec);
}

struct TempDbCleanup {
    ~TempDbCleanup() {
        std::error_code ec;
        std::filesystem::remove(kFile, ec);
        std::filesystem::remove(kFile.string() + "-wal", ec);
        std::filesystem::remove(kFile.string() + "-shm", ec);
    }
} gCleanup;

SmartCondition smartCond(const char* field, const char* op, const char* value) {
    SmartCondition c;
    c.field = field;
    c.op = op;
    c.value = value;
    return c;
}
} // namespace

TEST_CASE("LibraryDb folder view lists subfolders and tracks") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());
    auto add = [&](const char* path, const char* title) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = "A";
        t.durationMs = 1000;
        REQUIRE(db->upsert(t, 1, "/m") > 0);
    };
    add("/m/a.flac", "Top A");
    add("/m/sub/b.flac", "Sub B");
    add("/m/sub/deep/c.flac", "Deep C");
    add("/m/sub/other.flac", "Sub A2");
    add("/m/sub2/d.flac", "Sub2 D");
    add("/other/e.flac", "Other E");

    const auto folders = db->subfolders("/m");
    REQUIRE(folders.size() == 2);
    REQUIRE(folders[0].path == "/m/sub");
    REQUIRE(folders[0].trackCount == 3);
    REQUIRE(folders[0].coverPath == "/m/sub/b.flac");
    REQUIRE(folders[1].path == "/m/sub2");
    REQUIRE(folders[1].trackCount == 1);

    const auto info = db->folderInfo("/m");
    REQUIRE(info.trackCount == 5);
    REQUIRE_FALSE(info.coverPath.empty());

    const auto direct = db->folderTracks("/m");
    REQUIRE(direct.size() == 1);
    REQUIRE(direct[0].path == "/m/a.flac");
    REQUIRE(db->countFolderTracks("/m") == 1);

    const auto all = db->folderTracks("/m", {}, TrackSort::Title, false, true);
    REQUIRE(all.size() == 5);
    REQUIRE(db->countFolderTracks("/m", {}, true) == 5);

    const auto filtered = db->folderTracks("/m", "Deep", TrackSort::Title, false, true);
    REQUIRE(filtered.size() == 1);
    REQUIRE(filtered[0].title == "Deep C");

    // Wildcard characters in the query and in folder names are matched literally.
    REQUIRE(db->folderTracks("/m", "%", TrackSort::Title, false, true).empty());
    REQUIRE(db->subfolders("/m/sub").size() == 1);
    REQUIRE(db->subfolders("/m/sub")[0].path == "/m/sub/deep");
    REQUIRE(db->folderTracks("/m/sub/deep").size() == 1);
}

TEST_CASE("LibraryDb duplicateTracks groups same title and artist case-insensitively") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());
    auto add = [&](const char* path, const char* title, const char* artist) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = artist;
        t.durationMs = 1000;
        REQUIRE(db->upsert(t, 1, "/m") > 0);
    };
    add("/m/1.flac", "Song", "Band");
    add("/m/2.mp3", " song ", "BAND");
    add("/m/3.flac", "Other", "Band");
    add("/m/4.flac", "Song", "Other Band");
    add("/m/5.flac", "", "");
    add("/m/6.flac", "", "");
    const auto groups = db->duplicateTracks();
    REQUIRE(groups.size() == 1);
    REQUIRE(groups[0].size() == 2);
    const std::vector<std::string> paths{groups[0][0].path, groups[0][1].path};
    REQUIRE(std::ranges::find(paths, "/m/1.flac") != paths.end());
    REQUIRE(std::ranges::find(paths, "/m/2.mp3") != paths.end());
}

TEST_CASE("LibraryDb upsert / FTS search / paging") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord a;
    a.path = "/m/a.flac";
    a.title = "Blue in Green";
    a.artist = "Miles Davis";
    a.album = "Kind of Blue";
    a.durationMs = 337000;
    a.genre = "Jazz";
    a.year = 1959;
    a.bitrate = 900;
    a.sampleRate = 44100;
    a.channels = 2;
    a.format = "FLAC";
    a.rgTrackGain = -6.5f;
    a.rgAlbumGain = -7.2f;

    TrackRecord b;
    b.path = "/m/b.flac";
    b.title = "So What";
    b.artist = "Miles Davis";
    b.album = "Kind of Blue";
    b.durationMs = 562000;
    b.genre = "Jazz";

    TrackRecord c;
    c.path = "/m/c.mp3";
    c.title = "100% Pure";
    c.artist = "Someone";
    c.album = "Percent_Album";
    c.durationMs = 1000;
    c.format = "MP3";

    REQUIRE(db->begin());
    const auto idA = db->upsert(a, 10, "/m");
    db->upsert(b, 11, "/m");
    db->upsert(c, 12, "/m");
    REQUIRE(db->commit());

    REQUIRE(db->count() == 3);
    REQUIRE(db->mtimeOf("/m/a.flac") == 10);
    REQUIRE_FALSE(db->mtimeOf("/nope").has_value());

    a.title = "Blue In Green (Remastered)";
    REQUIRE(db->upsert(a, 20, "/m") == idA); // update keeps id
    REQUIRE(db->count() == 3);

    REQUIRE(db->search("miles").size() == 2);
    REQUIRE(db->search("remaster").size() == 1);    // FTS prefix match
    REQUIRE(db->search("miles davis").size() == 2); // all tokens must match
    REQUIRE(db->search("").size() == 3);
    REQUIRE(db->search("100").size() == 1);
    REQUIRE(db->search("\"").size() == 0); // quotes cannot break out of the FTS query
    REQUIRE(db->countMatching("so what") == 1);

    // Genre searchable
    REQUIRE(db->search("jazz").size() >= 1);

    const auto page1 = db->search("", 2, 0);
    const auto page2 = db->search("", 2, 2);
    REQUIRE(page1.size() == 2);
    REQUIRE(page2.size() == 1);

    // Extended fields round-trip
    auto loaded = db->trackByPath("/m/a.flac");
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->genre == "Jazz");
    REQUIRE(loaded->year == 1959);
    REQUIRE(loaded->bitrate == 900);
    REQUIRE(loaded->sampleRate == 44100);
    REQUIRE(loaded->format == "FLAC");
    REQUIRE(std::fabs(loaded->rgTrackGain - (-6.5f)) < 0.01f);
    REQUIRE(loaded->rating == 0);
    REQUIRE(loaded->playCount == 0);

    REQUIRE(db->removeByPath("/m/c.mp3"));
    REQUIRE(db->count() == 2);
}

TEST_CASE("LibraryDb sort keys and direction") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    auto makeTrack = [](const char* path, const char* title, const char* artist, const char* album,
                        std::int64_t durationMs) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = artist;
        t.album = album;
        t.durationMs = durationMs;
        return t;
    };
    REQUIRE(db->begin());
    db->upsert(makeTrack("/m/z.flac", "Zulu", "Alpha", "First", 3000), 1, "/m");
    db->upsert(makeTrack("/m/a.flac", "Alpha", "Zulu", "Second", 1000), 2, "/m");
    db->upsert(makeTrack("/m/m.flac", "Mike", "Mike", "Third", 2000), 3, "/m");
    REQUIRE(db->commit());

    const auto byArtist = db->search("", 10, 0, TrackSort::Artist);
    REQUIRE(byArtist.size() == 3);
    REQUIRE(byArtist[0].artist == "Alpha");

    const auto byTitleDesc = db->search("", 10, 0, TrackSort::Title, true);
    REQUIRE(byTitleDesc[0].title == "Zulu");

    const auto byDuration = db->search("", 10, 0, TrackSort::Duration);
    REQUIRE(byDuration[0].durationMs == 1000);

    const auto added = db->search("", 10, 0, TrackSort::Added, true);
    REQUIRE(added[0].path == "/m/m.flac");
}

TEST_CASE("LibraryDb exact album drill-down, album artist search and root filter") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    auto make = [](const char* path, const char* title, const char* artist, const char* album,
                   const char* albumArtist, int track, int disc, const char* root) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = artist;
        t.album = album;
        t.albumArtist = albumArtist;
        t.track = track;
        t.disc = disc;
        t.durationMs = 60000 * track;
        return std::pair{t, root};
    };
    REQUIRE(db->begin());
    const auto a = make("/m/1.flac", "Third", "Guest", "Shared", "The Band", 3, 1, "/m");
    const auto b = make("/m/2.flac", "First", "Guest", "Shared", "The Band", 1, 1, "/m");
    const auto c = make("/m/3.flac", "Second", "Guest", "Shared", "The Band", 2, 2, "/m");
    const auto d = make("/n/4.flac", "Other", "Guest", "Shared", "The Band", 1, 1, "/n");
    db->upsert(a.first, 1, a.second);
    db->upsert(b.first, 2, b.second);
    db->upsert(c.first, 3, c.second);
    db->upsert(d.first, 4, d.second);
    REQUIRE(db->commit());

    // Exact ID-style drill-down: no LIKE leakage from a second root, disc/track order.
    const auto tracks = db->albumTracks("Shared", "The Band", {}, "/m");
    REQUIRE(tracks.size() == 3);
    REQUIRE(tracks[0].title == "First");
    REQUIRE(tracks[1].title == "Third");
    REQUIRE(tracks[2].title == "Second");
    REQUIRE(db->albumTracks("Shared", "The Band").size() == 4);

    // Album artist is part of the FTS index now.
    REQUIRE(db->search("the band").size() == 4);
    REQUIRE(db->countMatching("the band", "/m") == 3);
    REQUIRE(db->albums({}, -1, 0, "/m").size() == 1);
    REQUIRE(db->countAlbums({}, "/m") == 1);
    REQUIRE(db->artists({}, -1, 0, "/m").size() == 1);
    REQUIRE(db->countArtists({}, "/m") == 1);
}

TEST_CASE("LibraryDb rating and play count") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord t;
    t.path = "/m/t.flac";
    t.title = "Track";
    t.artist = "Artist";
    t.album = "Album";
    t.durationMs = 180000;
    REQUIRE(db->upsert(t, 1, "/m") > 0);

    REQUIRE(db->setRating("/m/t.flac", 4));
    REQUIRE(db->incrementPlayCount("/m/t.flac", 1'700'000'000'000));
    REQUIRE(db->incrementPlayCount("/m/t.flac", 1'700'000'100'000));

    auto loaded = db->trackByPath("/m/t.flac");
    REQUIRE(loaded);
    REQUIRE(loaded->rating == 4);
    REQUIRE(loaded->playCount == 2);
    REQUIRE(loaded->lastPlayedMs == 1'700'000'100'000);

    // upsert must not overwrite rating / play count
    t.title = "Track (Remaster)";
    REQUIRE(db->upsert(t, 2, "/m") > 0);
    loaded = db->trackByPath("/m/t.flac");
    REQUIRE(loaded->title == "Track (Remaster)");
    REQUIRE(loaded->rating == 4);
    REQUIRE(loaded->playCount == 2);
}

TEST_CASE("Smart rules mix text and numeric conditions in tree order") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord jazz;
    jazz.path = "/m/jazz.flac";
    jazz.title = "Jazz Long";
    jazz.genre = "Jazz";
    jazz.durationMs = 200000;
    TrackRecord pop;
    pop.path = "/m/pop.flac";
    pop.title = "Pop Short";
    pop.genre = "Pop";
    pop.durationMs = 10000;
    REQUIRE(db->upsert(jazz, 1, "/m") > 0);
    REQUIRE(db->upsert(pop, 2, "/m") > 0);

    auto makeGroup = [](bool numericFirst) {
        SmartGroup g;
        g.matchAll = true;
        SmartCondition c1;
        SmartCondition c2;
        if (numericFirst) {
            c1 = smartCond("duration_ms", "ge", "100000");
            c2 = smartCond("genre", "contains", "Jazz");
        } else {
            c1 = smartCond("genre", "contains", "Jazz");
            c2 = smartCond("duration_ms", "ge", "100000");
        }
        g.children.emplace_back(c1);
        g.children.emplace_back(c2);
        return g;
    };

    REQUIRE(db->evaluateSmartRules(makeGroup(true)).size() == 1);
    REQUIRE(db->evaluateSmartRules(makeGroup(false)).size() == 1);
}

TEST_CASE("Smart rules treat LIKE wildcards literally and reject bad numbers") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord percent;
    percent.path = "/m/percent.flac";
    percent.title = "100% Pure";
    TrackRecord plain;
    plain.path = "/m/plain.flac";
    plain.title = "1000 Pure";
    REQUIRE(db->upsert(percent, 1, "/m") > 0);
    REQUIRE(db->upsert(plain, 2, "/m") > 0);

    SmartGroup wildcard;
    wildcard.children.emplace_back(smartCond("title", "contains", "%"));
    const auto hits = db->evaluateSmartRules(wildcard);
    REQUIRE(hits.size() == 1);
    REQUIRE(hits[0].title == "100% Pure");

    SmartGroup broken;
    broken.children.emplace_back(smartCond("play_count", "ge", "viele"));
    REQUIRE(db->evaluateSmartRules(broken).empty());
}

TEST_CASE("FTS index is rebuilt when an old schema lacks the genre column") {
    resetDb();
    ::sqlite3* raw = nullptr;
    REQUIRE(::sqlite3_open(kFile.string().c_str(), &raw) == SQLITE_OK);
    const char* oldSchema = R"sql(
        CREATE TABLE tracks(
            id INTEGER PRIMARY KEY,
            path TEXT NOT NULL UNIQUE,
            title TEXT NOT NULL DEFAULT '',
            artist TEXT NOT NULL DEFAULT '',
            album TEXT NOT NULL DEFAULT '',
            duration_ms INTEGER NOT NULL DEFAULT 0,
            mtime INTEGER NOT NULL DEFAULT 0
        );
        CREATE VIRTUAL TABLE tracks_fts USING fts5(
            title, artist, album, content='tracks', content_rowid='id'
        );
        INSERT INTO tracks(id,path,title) VALUES(1,'/old/one.flac','Old One');
        INSERT INTO tracks_fts(rowid,title,artist,album) VALUES(1,'Old One','','');
    )sql";
    REQUIRE(::sqlite3_exec(raw, oldSchema, nullptr, nullptr, nullptr) == SQLITE_OK);
    ::sqlite3_close(raw);

    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord rec;
    rec.path = "/m/new.flac";
    rec.title = "New Jazz";
    rec.genre = "Jazz";
    REQUIRE(db->upsert(rec, 1, "/m") > 0);

    const auto hits = db->search("jazz");
    REQUIRE(hits.size() == 1);
    REQUIRE(hits[0].title == "New Jazz");
}

TEST_CASE("countSmartPlaylist applies limit and sort") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    auto make = [](const char* path, const char* title, int year) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.year = year;
        return t;
    };
    REQUIRE(db->upsert(make("/m/a.flac", "A", 2000), 1, "/m") > 0);
    REQUIRE(db->upsert(make("/m/b.flac", "B", 2010), 2, "/m") > 0);
    REQUIRE(db->upsert(make("/m/c.flac", "C", 2020), 3, "/m") > 0);

    SmartGroup all;
    const auto id = db->createSmartPlaylist("years", all, 2, "year", true);
    REQUIRE(id > 0);
    REQUIRE(db->countSmartPlaylist(id) == 2);
    const auto rows = db->evaluateSmartPlaylist(id);
    REQUIRE(rows.size() == 2);
    REQUIRE(rows[0].year == 2020);
    REQUIRE(rows[1].year == 2010);
}

TEST_CASE("playlistTracks join live rating and ReplayGain") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db.has_value());

    TrackRecord t;
    t.path = "/m/live.flac";
    t.title = "Live";
    t.artist = "Band";
    t.album = "Show";
    t.durationMs = 120000;
    t.rgTrackGain = -4.5f;
    t.albumArtist = "The Band";
    t.track = 3;
    t.disc = 2;
    t.comment = "Live recording";
    REQUIRE(db->upsert(t, 1, "/m") > 0);
    REQUIRE(db->setRating("/m/live.flac", 5));

    const auto pid = db->createPlaylist("Mix");
    REQUIRE(pid > 0);
    TrackRecord snap = t;
    snap.rating = 0;
    snap.rgTrackGain = kRgMissing;
    REQUIRE(db->addToPlaylist(pid, {snap}));

    const auto items = db->playlistTracks(pid);
    REQUIRE(items.size() == 1);
    REQUIRE(items[0].rating == 5);
    REQUIRE(std::fabs(items[0].rgTrackGain - (-4.5f)) < 0.01f);
    REQUIRE(items[0].albumArtist == "The Band");
    REQUIRE(items[0].track == 3);
    REQUIRE(items[0].disc == 2);
    REQUIRE(items[0].comment == "Live recording");
}

TEST_CASE("LibraryDb roots, removeByRoot and removeMissing") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    REQUIRE(db->addRoot("/music/a"));
    REQUIRE(db->addRoot("/music/b"));
    REQUIRE(db->roots().size() == 2);

    TrackRecord a;
    a.path = "/music/a/one.flac";
    a.title = "One";
    TrackRecord b;
    b.path = "/music/b/two.flac";
    b.title = "Two";
    REQUIRE(db->upsert(a, 1, "/music/a") > 0);
    REQUIRE(db->upsert(b, 1, "/music/b") > 0);
    REQUIRE(db->count() == 2);
    REQUIRE(db->removeByRoot("/music/a") == 1);
    REQUIRE(db->count() == 1);
    REQUIRE(db->removeRoot("/music/a"));

    TrackRecord gone;
    gone.path = "/music/b/gone.flac";
    gone.title = "Gone";
    REQUIRE(db->upsert(gone, 1, "/music/b") > 0);
    REQUIRE(db->count() == 2);
    // Nothing to delete when every file still exists.
    REQUIRE(db->removeMissing("/music/b", {"/music/b/two.flac", "/music/b/gone.flac"}) == 0);
    REQUIRE(db->removeMissing("/music/b", {"/music/b/two.flac"}) == 1);
    REQUIRE(db->trackByPath("/music/b/two.flac").has_value());
    REQUIRE_FALSE(db->trackByPath("/music/b/gone.flac").has_value());
}

TEST_CASE("LibraryDb album/artist paging filters in SQL") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    for (int i = 0; i < 5; ++i) {
        TrackRecord t;
        t.path = "/m/" + std::to_string(i) + ".flac";
        t.title = "T" + std::to_string(i);
        t.artist = "Art " + std::to_string(i);
        t.album = "Alb " + std::to_string(i);
        t.durationMs = 1000;
        REQUIRE(db->upsert(t, static_cast<std::int64_t>(i), "/m") > 0);
    }

    REQUIRE(db->countAlbums() == 5);
    const auto page = db->albums({}, 2, 2);
    REQUIRE(page.size() == 2);
    REQUIRE(page[0].album == "Alb 2"); // default order is album asc
    REQUIRE(page[1].album == "Alb 3");
    REQUIRE(db->albums({}, 10, 4).size() == 1);
    REQUIRE(db->albums("Alb 4").size() == 1);
    REQUIRE(db->countAlbums("Alb 4") == 1);
    REQUIRE(db->countAlbums("Alb") == 5);
    // LIKE wildcards in the query must be escaped, not interpreted.
    REQUIRE(db->countAlbums("%") == 0);

    REQUIRE(db->countArtists() == 5);
    REQUIRE(db->artists({}, 3, 0).size() == 3);
    REQUIRE(db->artists({}, 3, 3).size() == 2);
    REQUIRE(db->artists("Art 4").size() == 1);
    REQUIRE(db->countArtists("Art 4") == 1);
}

TEST_CASE("LibraryDb albums group by album artist, not track artist") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    auto make = [](const char* path, const char* title, const char* artist, const char* albumArtist,
                   const char* album) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = artist;
        t.albumArtist = albumArtist;
        t.album = album;
        t.durationMs = 1000;
        return t;
    };
    // Compilation: two guest artists, one album artist → a single album entry.
    REQUIRE(db->upsert(make("/m/1.flac", "A", "Guest One", "Various", "Mixtape"), 1, "/m") > 0);
    REQUIRE(db->upsert(make("/m/2.flac", "B", "Guest Two", "Various", "Mixtape"), 2, "/m") > 0);
    // No album artist: falls back to the track artist.
    REQUIRE(db->upsert(make("/m/3.flac", "C", "Solo", "", "Mixtape"), 3, "/m") > 0);

    const auto albums = db->albums();
    REQUIRE(albums.size() == 2);
    REQUIRE(albums[0].album == "Mixtape");
    REQUIRE(albums[0].artist == "Solo"); // sorted by album artist
    REQUIRE(albums[1].artist == "Various");
    REQUIRE(albums[1].trackCount == 2);
    REQUIRE(db->countAlbums() == 2);
    REQUIRE(db->albums("MIXTAPE").size() == 2);
    // Album artist is searchable too.
    REQUIRE(db->albums("Various").size() == 1);
    REQUIRE(db->countAlbums("Various") == 1);
}

TEST_CASE("LibraryDb albums, artists and playlist move/remove") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    auto make = [](const char* path, const char* title, const char* artist, const char* album, int ms) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.artist = artist;
        t.album = album;
        t.durationMs = ms;
        return t;
    };
    REQUIRE(db->upsert(make("/m/1.flac", "T1", "Art", "Alb", 1000), 1, "/m") > 0);
    REQUIRE(db->upsert(make("/m/2.flac", "T2", "Art", "Alb", 2000), 2, "/m") > 0);
    REQUIRE(db->upsert(make("/m/3.flac", "T3", "Other", "X", 3000), 3, "/m") > 0);

    const auto albums = db->albums();
    REQUIRE(albums.size() == 2);
    const auto artists = db->artists();
    REQUIRE(artists.size() == 2);

    const auto pid = db->createPlaylist("Order");
    REQUIRE(pid > 0);
    REQUIRE(db->addToPlaylist(pid, {make("/m/1.flac", "T1", "Art", "Alb", 1000),
                                    make("/m/2.flac", "T2", "Art", "Alb", 2000),
                                    make("/m/3.flac", "T3", "Other", "X", 3000)}));
    REQUIRE(db->movePlaylistItem(pid, 2, 0));
    auto items = db->playlistTracks(pid);
    REQUIRE(items.size() == 3);
    REQUIRE(items[0].title == "T3");
    REQUIRE(db->removePlaylistItem(pid, 0));
    items = db->playlistTracks(pid);
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].title == "T1");
    REQUIRE(db->renamePlaylist(pid, "Renamed"));
    REQUIRE(db->playlists()[0].name == "Renamed");
    REQUIRE(db->deletePlaylist(pid));
    REQUIRE(db->playlists().empty());
}

TEST_CASE("playlist item rewrite releases savepoint after a failed INSERT") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    TrackRecord t;
    t.path = "/m/a.flac";
    t.title = "A";
    t.durationMs = 1000;
    REQUIRE(db->upsert(t, 1, "/m") > 0);
    const auto pid = db->createPlaylist("P");
    REQUIRE(db->addToPlaylist(pid, {t, t}));

    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(kFile.string().c_str(), &raw) == SQLITE_OK);
    REQUIRE(sqlite3_exec(raw,
                         "CREATE TRIGGER fail_ins BEFORE INSERT ON playlist_items "
                         "BEGIN SELECT RAISE(ABORT, 'fail'); END;",
                         nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(raw);

    REQUIRE_FALSE(db->removePlaylistItem(pid, 0));
    // Leftover savepoint would make BEGIN fail with "cannot start a transaction".
    REQUIRE(db->begin());
    REQUIRE(db->commit());

    raw = nullptr;
    REQUIRE(sqlite3_open(kFile.string().c_str(), &raw) == SQLITE_OK);
    sqlite3_exec(raw, "DROP TRIGGER IF EXISTS fail_ins", nullptr, nullptr, nullptr);
    sqlite3_close(raw);
    REQUIRE(db->playlistTracks(pid).size() == 2);
}

TEST_CASE("LibraryDb upsert stores missing ReplayGain as NULL") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    TrackRecord t;
    t.path = "/m/rg.flac";
    t.title = "RG";
    t.rgTrackGain = kRgMissing;
    t.rgTrackPeak = kRgMissing;
    REQUIRE(db->upsert(t, 1, "/m") > 0);
    auto loaded = db->trackByPath("/m/rg.flac");
    REQUIRE(loaded);
    REQUIRE(std::isnan(loaded->rgTrackGain));
    REQUIRE(std::isnan(loaded->rgTrackPeak));
}

TEST_CASE("LibraryDb search sorts rating play count and year") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    auto make = [](const char* path, const char* title, int year) {
        TrackRecord t;
        t.path = path;
        t.title = title;
        t.year = year;
        return t;
    };
    REQUIRE(db->upsert(make("/m/a.flac", "A", 2000), 1, "/m") > 0);
    REQUIRE(db->upsert(make("/m/b.flac", "B", 2010), 2, "/m") > 0);
    REQUIRE(db->setRating("/m/a.flac", 5));
    REQUIRE(db->incrementPlayCount("/m/b.flac", 100));
    const auto byRating = db->search("", 10, 0, TrackSort::Rating, true);
    REQUIRE(byRating[0].title == "A");
    const auto byPlays = db->search("", 10, 0, TrackSort::PlayCount, true);
    REQUIRE(byPlays[0].title == "B");
    const auto byYear = db->search("", 10, 0, TrackSort::Year, true);
    REQUIRE(byYear[0].year == 2010);
    REQUIRE(db->countMatching("A") == 1);
    REQUIRE(db->setRating("/m/a.flac", 99));
    REQUIRE(db->trackByPath("/m/a.flac")->rating == 5);
}

TEST_CASE("LibraryDb report rating and play count updates only for existing tracks") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    TrackRecord t;
    t.path = "/m/track.flac";
    t.title = "Track";
    REQUIRE(db->upsert(t, 1, "/m") > 0);

    REQUIRE(db->setRating("/m/track.flac", 3));
    REQUIRE(db->setRating("/m/track.flac", 3)); // same value still matches the row
    REQUIRE_FALSE(db->setRating("/m/missing.flac", 3));
    REQUIRE(db->incrementPlayCount("/m/track.flac", 100));
    REQUIRE_FALSE(db->incrementPlayCount("/m/missing.flac", 100));
}

TEST_CASE("countMatching agrees with search on the LIKE fallback") {
    resetDb();
    auto db = LibraryDb::open(kFile);
    REQUIRE(db);
    TrackRecord t;
    t.path = "/m/space.flac";
    t.title = "Two Words";
    t.artist = "Band";
    REQUIRE(db->upsert(t, 1, "/m") > 0);
    // A whitespace-only query produces no FTS tokens, so both calls use the LIKE fallback.
    REQUIRE(db->search(" ").size() == 1);
    REQUIRE(db->countMatching(" ") == 1);
    REQUIRE(db->countMatching(" ", "/m") == 1);
    REQUIRE(db->search(" ", 10, 0, TrackSort::Title, false, "/m").size() == 1);
}
