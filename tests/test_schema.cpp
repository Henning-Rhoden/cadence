#include "library_db.hpp"
#include "metadata.hpp"

#include <catch2/catch_test_macros.hpp>

#include <sqlite3.h>

#include <filesystem>
#include <string>

using namespace cadence;

namespace {

std::filesystem::path scratchDb(const std::string& name) {
    auto dir = std::filesystem::temp_directory_path() / "cadence-schema-tests";
    std::filesystem::create_directories(dir);
    auto file = dir / name;
    std::filesystem::remove(file);
    std::filesystem::remove(file.string() + "-wal");
    std::filesystem::remove(file.string() + "-shm");
    return file;
}

int readVersion(const std::filesystem::path& file) {
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(file.string().c_str(), &raw) == SQLITE_OK);
    sqlite3_stmt* st = nullptr;
    REQUIRE(sqlite3_prepare_v2(raw, "PRAGMA user_version", -1, &st, nullptr) == SQLITE_OK);
    REQUIRE(sqlite3_step(st) == SQLITE_ROW);
    const int version = sqlite3_column_int(st, 0);
    sqlite3_finalize(st);
    sqlite3_close(raw);
    return version;
}

void writeVersion(const std::filesystem::path& file, int version) {
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(file.string().c_str(), &raw) == SQLITE_OK);
    const std::string sql = "PRAGMA user_version=" + std::to_string(version);
    REQUIRE(sqlite3_exec(raw, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(raw);
}

bool hasIndex(const std::filesystem::path& file, const std::string& name) {
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(file.string().c_str(), &raw) == SQLITE_OK);
    sqlite3_stmt* st = nullptr;
    REQUIRE(sqlite3_prepare_v2(raw, "SELECT 1 FROM sqlite_master WHERE type='index' AND name=?1", -1, &st,
                               nullptr) == SQLITE_OK);
    sqlite3_bind_text(st, 1, name.c_str(), static_cast<int>(name.size()), SQLITE_TRANSIENT);
    const bool found = sqlite3_step(st) == SQLITE_ROW;
    sqlite3_finalize(st);
    sqlite3_close(raw);
    return found;
}

TrackRecord sample(const std::string& path) {
    TrackRecord r;
    r.path = path;
    r.title = "Schema";
    r.artist = "Tester";
    r.album = "Version";
    r.durationMs = 1000;
    return r;
}

} // namespace

TEST_CASE("LibraryDb stamps the schema version it migrates to") {
    const auto file = scratchDb("version.db");
    {
        auto db = LibraryDb::open(file);
        REQUIRE(db.has_value());
        REQUIRE(readVersion(file) == 6);
        REQUIRE(hasIndex(file, "idx_tracks_album_artist_title"));
        REQUIRE(db->upsert(sample("/music/a.flac"), 1, "/music") > 0);
    }
    // A second open must not run the migration again and must keep the data.
    {
        auto db = LibraryDb::open(file);
        REQUIRE(db.has_value());
        REQUIRE(readVersion(file) == 6);
        REQUIRE(db->count() == 1);
    }
}

TEST_CASE("A database with a lost user_version is migrated again without data loss") {
    const auto file = scratchDb("lost-version.db");
    {
        auto db = LibraryDb::open(file);
        REQUIRE(db.has_value());
        REQUIRE(db->upsert(sample("/music/b.flac"), 1, "/music") > 0);
        REQUIRE(db->setRating("/music/b.flac", 4));
    }
    // Simulates a database written before user_version was used (or a damaged header).
    writeVersion(file, 0);
    {
        auto db = LibraryDb::open(file);
        REQUIRE(db.has_value());
        REQUIRE(readVersion(file) == 6);
        REQUIRE(db->count() == 1);
        const auto rec = db->trackByPath("/music/b.flac");
        REQUIRE(rec.has_value());
        // Library-managed values survive a re-migration.
        REQUIRE(rec->rating == 4);
    }
}
