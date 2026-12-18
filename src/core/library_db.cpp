#include "library_db.hpp"

#include "logging.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <map>
#include <type_traits>
#include <utility>
#include <variant>

namespace cadence {

namespace {
struct Stmt {
    sqlite3_stmt* s = nullptr;
    Stmt(sqlite3* db, const char* sql) {
        if (sqlite3_prepare_v2(db, sql, -1, &s, nullptr) != SQLITE_OK) {
            logf(LogLevel::Error, "sqlite prepare failed: {}", sqlite3_errmsg(db));
            s = nullptr;
        }
    }
    ~Stmt() { sqlite3_finalize(s); }
    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

    [[nodiscard]] bool valid() const { return s != nullptr; }
    bool text(int i, const std::string& v) const {
        return s && sqlite3_bind_text(s, i, v.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
    }
    bool i64(int i, std::int64_t v) const { return s && sqlite3_bind_int64(s, i, v) == SQLITE_OK; }
    bool i32(int i, int v) const { return s && sqlite3_bind_int(s, i, v) == SQLITE_OK; }
    bool real(int i, double v) const { return s && sqlite3_bind_double(s, i, v) == SQLITE_OK; }
    bool real(int i, float v) const { return real(i, static_cast<double>(v)); }
    bool row() const { return s && sqlite3_step(s) == SQLITE_ROW; }
    bool done() const { return s && sqlite3_step(s) == SQLITE_DONE; }
    std::int64_t column64(int i) const { return sqlite3_column_int64(s, i); }
    int columnInt(int i) const { return sqlite3_column_int(s, i); }
    double columnReal(int i) const { return sqlite3_column_double(s, i); }
    std::string columnText(int i) const {
        const auto* p = sqlite3_column_text(s, i);
        return p ? reinterpret_cast<const char*>(p) : std::string{};
    }
    bool columnNull(int i) const { return s && sqlite3_column_type(s, i) == SQLITE_NULL; }
};

bool exec(sqlite3* db, const char* sql) {
    char* err = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        logf(LogLevel::Error, "sqlite error: {}", err ? err : "unknown");
        sqlite3_free(err);
        return false;
    }
    return true;
}

bool writePlaylistItems(sqlite3* db, std::int64_t id, const std::vector<TrackRecord>& items) {
    Stmt del(db, "DELETE FROM playlist_items WHERE playlist_id=?1");
    del.i64(1, id);
    if (!del.done())
        return false;
    Stmt ins(db, R"sql(
        INSERT INTO playlist_items(playlist_id,position,path,title,artist,album,duration_ms)
        VALUES(?1,?2,?3,?4,?5,?6,?7))sql");
    if (!ins.valid())
        return false;
    for (std::size_t i = 0; i < items.size(); ++i) {
        ins.i64(1, id);
        ins.i64(2, static_cast<std::int64_t>(i));
        ins.text(3, items[i].path);
        ins.text(4, items[i].title);
        ins.text(5, items[i].artist);
        ins.text(6, items[i].album);
        ins.i64(7, items[i].durationMs);
        if (!ins.done())
            return false;
        sqlite3_reset(ins.s);
    }
    return true;
}

bool hasColumn(sqlite3* db, const char* table, const char* column) {
    const std::string sql = std::string("PRAGMA table_info(") + table + ")";
    Stmt st(db, sql.c_str());
    if (!st.valid())
        return false;
    while (st.row())
        if (st.columnText(1) == column)
            return true;
    return false;
}

bool tableExists(sqlite3* db, const char* table) {
    Stmt st(db, "SELECT 1 FROM sqlite_master WHERE type IN ('table','view') AND name=?1");
    st.text(1, table);
    return st.row();
}

/// Turns a free-text query into a safe FTS5 prefix query. Every token is quoted and ANDed.
std::string ftsQuery(const std::string& query) {
    std::string out;
    std::size_t i = 0;
    while (i < query.size()) {
        while (i < query.size() && std::isspace(static_cast<unsigned char>(query[i])))
            ++i;
        const std::size_t start = i;
        while (i < query.size() && !std::isspace(static_cast<unsigned char>(query[i])))
            ++i;
        if (i == start)
            continue;
        if (!out.empty())
            out.push_back(' ');
        out.push_back('"');
        for (std::size_t k = start; k < i; ++k) {
            if (query[k] == '"')
                out.push_back('"'); // double quotes escape in FTS5
            out.push_back(query[k]);
        }
        out += "\"*";
    }
    return out;
}

std::string likePattern(const std::string& query) {
    std::string esc;
    for (char c : query) {
        if (c == '%' || c == '_' || c == '\\')
            esc.push_back('\\');
        esc.push_back(c);
    }
    return esc;
}

/// Trimmed, LIKE-escaped needle for the album/artist views. Empty result = no filter.
std::string likeEscapedTrimmed(const std::string& query) {
    const auto first = query.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = query.find_last_not_of(" \t\r\n");
    return likePattern(query.substr(first, last - first + 1));
}

std::string orderByClause(TrackSort sort, bool descending) {
    std::vector<std::string> keys;
    switch (sort) {
    case TrackSort::Artist:
        keys = {"t.artist COLLATE NOCASE", "t.album COLLATE NOCASE", "t.title COLLATE NOCASE"};
        break;
    case TrackSort::Album:
        keys = {"t.album COLLATE NOCASE", "t.artist COLLATE NOCASE", "t.title COLLATE NOCASE"};
        break;
    case TrackSort::Duration:
        keys = {"t.duration_ms", "t.title COLLATE NOCASE"};
        break;
    case TrackSort::Added:
        keys = {"t.added_ms", "t.id"};
        break;
    case TrackSort::Rating:
        keys = {"t.rating", "t.title COLLATE NOCASE"};
        break;
    case TrackSort::PlayCount:
        keys = {"t.play_count", "t.title COLLATE NOCASE"};
        break;
    case TrackSort::Year:
        keys = {"t.year", "t.album COLLATE NOCASE", "t.title COLLATE NOCASE"};
        break;
    default:
        keys = {"t.title COLLATE NOCASE", "t.artist COLLATE NOCASE"};
        break;
    }
    std::string order;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (i > 0)
            order += ", ";
        order += keys[i];
        order += descending ? " DESC" : " ASC";
    }
    order += ", t.id ASC";
    return order;
}

std::string normalizedDir(const std::string& dir) {
    std::string out = dir;
    while (out.size() > 1 && out.back() == '/')
        out.pop_back();
    return out;
}

std::string dirPrefix(const std::string& dir) {
    return dir == "/" ? std::string("/") : normalizedDir(dir) + "/";
}

std::string lowerTrimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    std::string out = text.substr(first, last - first + 1);
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

/// SQL fragment for the free-text search across the same columns as `search()`.
std::string searchLikeClause(const std::string& param) {
    const std::string p = "'%'||" + param + "||'%'";
    return "(t.title LIKE " + p + " ESCAPE '\\' OR t.artist LIKE " + p +
           " ESCAPE '\\' "
           "OR t.album LIKE " +
           p + " ESCAPE '\\' OR t.genre LIKE " + p +
           " ESCAPE '\\' "
           "OR t.album_artist LIKE " +
           p + " ESCAPE '\\' OR t.comment LIKE " + p + " ESCAPE '\\')";
}

float columnRg(const Stmt& st, int col) {
    if (st.columnNull(col))
        return kRgMissing;
    return static_cast<float>(st.columnReal(col));
}

/// Canonical track column order. `trackFromRow` below and every SELECT list are derived from
/// this, so a new column only has to be added in one place. Order must match the mapping in
/// `trackFromRow`.
constexpr std::array<std::string_view, 24> kTrackFields = {"id",
                                                           "path",
                                                           "title",
                                                           "artist",
                                                           "album",
                                                           "duration_ms",
                                                           "genre",
                                                           "year",
                                                           "bitrate",
                                                           "sample_rate",
                                                           "channels",
                                                           "format",
                                                           "rg_track_gain",
                                                           "rg_track_peak",
                                                           "rg_album_gain",
                                                           "rg_album_peak",
                                                           "rating",
                                                           "play_count",
                                                           "last_played_ms",
                                                           "added_ms",
                                                           "album_artist",
                                                           "track_num",
                                                           "disc_num",
                                                           "comment"};

static_assert(kTrackFields.size() == 24, "trackFromRow maps exactly 24 columns");

/// `t.id,t.path,…` – built once, used by every query that reads a full track row.
const std::string& trackSelect() {
    static const std::string sql = [] {
        std::string out;
        for (std::size_t i = 0; i < kTrackFields.size(); ++i) {
            if (i != 0)
                out.push_back(',');
            out += "t.";
            out += kTrackFields[i];
        }
        return out;
    }();
    return sql;
}

/// Maps one row in `trackSelect()` order.
TrackRecord trackFromRow(const Stmt& st, int base = 0) {
    TrackRecord r;
    r.id = st.column64(base + 0);
    r.path = st.columnText(base + 1);
    r.title = st.columnText(base + 2);
    r.artist = st.columnText(base + 3);
    r.album = st.columnText(base + 4);
    r.durationMs = st.column64(base + 5);
    r.genre = st.columnText(base + 6);
    r.year = st.columnInt(base + 7);
    r.bitrate = st.columnInt(base + 8);
    r.sampleRate = st.columnInt(base + 9);
    r.channels = st.columnInt(base + 10);
    r.format = st.columnText(base + 11);
    r.rgTrackGain = columnRg(st, base + 12);
    r.rgTrackPeak = columnRg(st, base + 13);
    r.rgAlbumGain = columnRg(st, base + 14);
    r.rgAlbumPeak = columnRg(st, base + 15);
    r.rating = st.columnInt(base + 16);
    r.playCount = st.columnInt(base + 17);
    r.lastPlayedMs = st.column64(base + 18);
    r.addedMs = st.column64(base + 19);
    r.albumArtist = st.columnText(base + 20);
    r.track = st.columnInt(base + 21);
    r.disc = st.columnInt(base + 22);
    r.comment = st.columnText(base + 23);
    return r;
}

bool addColumnIfMissing(sqlite3* db, const char* table, const char* column, const char* decl) {
    if (hasColumn(db, table, column))
        return true;
    std::string sql = std::string("ALTER TABLE ") + table + " ADD COLUMN " + column + " " + decl;
    return exec(db, sql.c_str());
}

/// Schema version of the library database. Bump this when the schema changes and extend
/// `migrateSchema` with the matching, idempotent step.
inline constexpr int kSchemaVersion = 6;

int readUserVersion(sqlite3* db) {
    Stmt st(db, "PRAGMA user_version");
    return st.row() ? st.columnInt(0) : 0;
}

/// Brings an old (or brand new) database to `kSchemaVersion`.
///
/// Every step is idempotent – `CREATE … IF NOT EXISTS` for tables, a column probe for the
/// `ALTER TABLE` steps – so a database written by an older build converges without a special
/// case. The version guard only skips the whole block once the schema is current. `fts` reports
/// whether FTS5 search is usable afterwards (the LIKE fallback is complete without it).
bool migrateSchema(sqlite3* db, bool& fts) {
    if (readUserVersion(db) >= kSchemaVersion && tableExists(db, "tracks")) {
        fts = tableExists(db, "tracks_fts");
        return true;
    }

    bool ok = true;
    if (!hasColumn(db, "tracks", "root"))
        ok = exec(db, "ALTER TABLE tracks ADD COLUMN root TEXT NOT NULL DEFAULT ''");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "genre", "TEXT NOT NULL DEFAULT ''");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "year", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "bitrate", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "sample_rate", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "channels", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "format", "TEXT NOT NULL DEFAULT ''");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "rg_track_gain", "REAL");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "rg_track_peak", "REAL");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "rg_album_gain", "REAL");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "rg_album_peak", "REAL");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "rating", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "play_count", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "last_played_ms", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "added_ms", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "album_artist", "TEXT NOT NULL DEFAULT ''");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "track_num", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "disc_num", "INTEGER NOT NULL DEFAULT 0");
    if (ok)
        ok = addColumnIfMissing(db, "tracks", "comment", "TEXT NOT NULL DEFAULT ''");

    // Indexes depend on the migrated columns, so they are created only after the ALTERs above.
    if (ok)
        ok = exec(db, R"sql(
            CREATE INDEX IF NOT EXISTS idx_tracks_artist ON tracks(artist, album, title);
            CREATE INDEX IF NOT EXISTS idx_tracks_root ON tracks(root);
            CREATE INDEX IF NOT EXISTS idx_tracks_genre ON tracks(genre);
            CREATE INDEX IF NOT EXISTS idx_tracks_rating ON tracks(rating);
            CREATE INDEX IF NOT EXISTS idx_tracks_album_artist_title
                ON tracks(album, COALESCE(NULLIF(album_artist,''), artist), title, path);
        )sql");

    if (ok) {
        bool existed = tableExists(db, "tracks_fts");
        // Older databases have a three-column FTS table. Triggers below reference `genre`,
        // so a stale schema would make trigger creation fail and silently kill search.
        if (existed) {
            Stmt cols(db, "PRAGMA table_info(tracks_fts)");
            bool hasGenre = false;
            bool hasAlbumArtist = false;
            while (cols.row()) {
                if (cols.columnText(1) == "genre")
                    hasGenre = true;
                if (cols.columnText(1) == "album_artist")
                    hasAlbumArtist = true;
            }
            if (!hasGenre || !hasAlbumArtist) {
                log(LogLevel::Info, "rebuilding FTS index with album artist column");
                sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_ai", nullptr, nullptr, nullptr);
                sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_ad", nullptr, nullptr, nullptr);
                sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_au", nullptr, nullptr, nullptr);
                sqlite3_exec(db, "DROP TABLE IF EXISTS tracks_fts", nullptr, nullptr, nullptr);
                existed = false;
            }
        }
        ok = exec(db, R"sql(
            CREATE VIRTUAL TABLE IF NOT EXISTS tracks_fts USING fts5(
                title, artist, album, album_artist, genre, comment,
                content='tracks', content_rowid='id',
                tokenize='unicode61 remove_diacritics 2'
            );
            CREATE TRIGGER IF NOT EXISTS tracks_ai AFTER INSERT ON tracks BEGIN
                INSERT INTO tracks_fts(rowid,title,artist,album,album_artist,genre,comment)
                VALUES (new.id,new.title,new.artist,new.album,new.album_artist,new.genre,new.comment);
            END;
            CREATE TRIGGER IF NOT EXISTS tracks_ad AFTER DELETE ON tracks BEGIN
                INSERT INTO tracks_fts(tracks_fts,rowid,title,artist,album,album_artist,genre,comment)
                VALUES ('delete',old.id,old.title,old.artist,old.album,old.album_artist,old.genre,old.comment);
            END;
            CREATE TRIGGER IF NOT EXISTS tracks_au AFTER UPDATE ON tracks BEGIN
                INSERT INTO tracks_fts(tracks_fts,rowid,title,artist,album,album_artist,genre,comment)
                VALUES ('delete',old.id,old.title,old.artist,old.album,old.album_artist,old.genre,old.comment);
                INSERT INTO tracks_fts(rowid,title,artist,album,album_artist,genre,comment)
                VALUES (new.id,new.title,new.artist,new.album,new.album_artist,new.genre,new.comment);
            END;
        )sql");
        if (ok) {
            fts = true;
            if (!existed)
                exec(db, "INSERT INTO tracks_fts(tracks_fts) VALUES('rebuild')");
        } else {
            log(LogLevel::Warning, "FTS5 unavailable, falling back to LIKE search");
            fts = false;
            ok = true; // the LIKE fallback is complete; a missing FTS5 module is not a schema error
            sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_ai", nullptr, nullptr, nullptr);
            sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_ad", nullptr, nullptr, nullptr);
            sqlite3_exec(db, "DROP TRIGGER IF EXISTS tracks_au", nullptr, nullptr, nullptr);
            sqlite3_exec(db, "DROP TABLE IF EXISTS tracks_fts", nullptr, nullptr, nullptr);
        }
    }

    if (ok) {
        const std::string sql = "PRAGMA user_version=" + std::to_string(kSchemaVersion);
        ok = exec(db, sql.c_str());
    }
    return ok;
}

} // namespace

std::expected<LibraryDb, std::string> LibraryDb::open(const std::filesystem::path& file) {
    // The schema uses INSERT ... RETURNING (SQLite 3.35+). Fail loudly instead of
    // silently failing every insert on an older runtime.
    if (sqlite3_libversion_number() < 3035000)
        return std::unexpected(std::string("SQLite 3.35 or newer required (found ") + sqlite3_libversion() +
                               ")");
    sqlite3* db = nullptr;
    const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
    if (sqlite3_open_v2(file.string().c_str(), &db, flags, nullptr) != SQLITE_OK) {
        std::string msg = db ? sqlite3_errmsg(db) : "sqlite3_open failed";
        sqlite3_close(db);
        return std::unexpected(std::move(msg));
    }
    sqlite3_busy_timeout(db, 5000);
    const char* schema = R"sql(
        PRAGMA journal_mode=WAL;
        PRAGMA synchronous=NORMAL;
        PRAGMA foreign_keys=ON;
        CREATE TABLE IF NOT EXISTS tracks(
            id INTEGER PRIMARY KEY,
            path TEXT NOT NULL UNIQUE,
            title TEXT NOT NULL COLLATE NOCASE,
            artist TEXT NOT NULL COLLATE NOCASE DEFAULT '',
            album TEXT NOT NULL COLLATE NOCASE DEFAULT '',
            duration_ms INTEGER NOT NULL DEFAULT 0,
            mtime INTEGER NOT NULL DEFAULT 0,
            root TEXT NOT NULL DEFAULT '',
            genre TEXT NOT NULL COLLATE NOCASE DEFAULT '',
            year INTEGER NOT NULL DEFAULT 0,
            bitrate INTEGER NOT NULL DEFAULT 0,
            sample_rate INTEGER NOT NULL DEFAULT 0,
            channels INTEGER NOT NULL DEFAULT 0,
            format TEXT NOT NULL DEFAULT '',
            rg_track_gain REAL,
            rg_track_peak REAL,
            rg_album_gain REAL,
            rg_album_peak REAL,
            rating INTEGER NOT NULL DEFAULT 0,
            play_count INTEGER NOT NULL DEFAULT 0,
            last_played_ms INTEGER NOT NULL DEFAULT 0,
            added_ms INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS roots(
            path TEXT PRIMARY KEY,
            added_ms INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS playlists(
            id INTEGER PRIMARY KEY,
            name TEXT NOT NULL,
            created_ms INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS playlist_items(
            playlist_id INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
            position INTEGER NOT NULL,
            path TEXT NOT NULL,
            title TEXT NOT NULL DEFAULT '',
            artist TEXT NOT NULL DEFAULT '',
            album TEXT NOT NULL DEFAULT '',
            duration_ms INTEGER NOT NULL DEFAULT 0,
            PRIMARY KEY(playlist_id, position)
        );
        CREATE TABLE IF NOT EXISTS smart_playlists(
            id INTEGER PRIMARY KEY,
            name TEXT NOT NULL,
            rules_json TEXT NOT NULL DEFAULT '{}',
            match_all INTEGER NOT NULL DEFAULT 1,
            limit_count INTEGER,
            sort_field TEXT,
            sort_desc INTEGER NOT NULL DEFAULT 0,
            created_ms INTEGER NOT NULL DEFAULT 0,
            updated_ms INTEGER NOT NULL DEFAULT 0
        );
    )sql";
    bool ok = exec(db, schema);

    // All schema steps run through one versioned, idempotent path (see migrateSchema).
    bool fts = false;
    if (ok)
        ok = migrateSchema(db, fts);

    if (!ok) {
        sqlite3_close(db);
        return std::unexpected("schema migration failed");
    }
    return LibraryDb(db, fts);
}

LibraryDb::~LibraryDb() {
    if (db_)
        sqlite3_close(db_);
}
LibraryDb::LibraryDb(LibraryDb&& o) noexcept : db_(std::exchange(o.db_, nullptr)), fts_(o.fts_) {}
LibraryDb& LibraryDb::operator=(LibraryDb&& o) noexcept {
    if (this != &o) {
        if (db_)
            sqlite3_close(db_);
        db_ = std::exchange(o.db_, nullptr);
        fts_ = o.fts_;
    }
    return *this;
}

bool LibraryDb::begin() {
    return exec(db_, "BEGIN");
}
bool LibraryDb::commit() {
    return exec(db_, "COMMIT");
}
void LibraryDb::rollback() {
    exec(db_, "ROLLBACK");
}

std::int64_t LibraryDb::upsert(const TrackRecord& r, std::int64_t mtime, const std::string& root) {
    // Preserve rating / play_count / last_played on conflict; set added_ms only on insert.
    Stmt st(db_, R"sql(
        INSERT INTO tracks(
            path,title,artist,album,duration_ms,mtime,root,
            genre,year,bitrate,sample_rate,channels,format,
            rg_track_gain,rg_track_peak,rg_album_gain,rg_album_peak,
            rating,play_count,last_played_ms,added_ms,
            album_artist,track_num,disc_num,comment)
        VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17,0,0,0,?18,?19,?20,?21,?22)
        ON CONFLICT(path) DO UPDATE SET
            title=excluded.title, artist=excluded.artist, album=excluded.album,
            duration_ms=excluded.duration_ms, mtime=excluded.mtime, root=excluded.root,
            genre=excluded.genre, year=excluded.year, bitrate=excluded.bitrate,
            sample_rate=excluded.sample_rate, channels=excluded.channels, format=excluded.format,
            rg_track_gain=excluded.rg_track_gain, rg_track_peak=excluded.rg_track_peak,
            rg_album_gain=excluded.rg_album_gain, rg_album_peak=excluded.rg_album_peak,
            album_artist=excluded.album_artist, track_num=excluded.track_num,
            disc_num=excluded.disc_num, comment=excluded.comment
        RETURNING id)sql");
    if (!st.valid())
        return -1;
    const auto nowMs = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    st.text(1, r.path);
    st.text(2, r.title);
    st.text(3, r.artist);
    st.text(4, r.album);
    st.i64(5, r.durationMs);
    st.i64(6, mtime);
    st.text(7, root);
    st.text(8, r.genre);
    st.i32(9, r.year);
    st.i32(10, r.bitrate);
    st.i32(11, r.sampleRate);
    st.i32(12, r.channels);
    st.text(13, r.format);
    if (std::isnan(r.rgTrackGain))
        sqlite3_bind_null(st.s, 14);
    else
        st.real(14, r.rgTrackGain);
    if (std::isnan(r.rgTrackPeak))
        sqlite3_bind_null(st.s, 15);
    else
        st.real(15, r.rgTrackPeak);
    if (std::isnan(r.rgAlbumGain))
        sqlite3_bind_null(st.s, 16);
    else
        st.real(16, r.rgAlbumGain);
    if (std::isnan(r.rgAlbumPeak))
        sqlite3_bind_null(st.s, 17);
    else
        st.real(17, r.rgAlbumPeak);
    st.i64(18, nowMs);
    st.text(19, r.albumArtist);
    st.i32(20, r.track);
    st.i32(21, r.disc);
    st.text(22, r.comment);
    return st.row() ? st.column64(0) : -1;
}

std::optional<std::int64_t> LibraryDb::mtimeOf(const std::string& path) const {
    Stmt st(db_, "SELECT mtime FROM tracks WHERE path=?1");
    st.text(1, path);
    if (st.row())
        return st.column64(0);
    return std::nullopt;
}

std::vector<TrackRecord> LibraryDb::search(const std::string& query, int limit, int offset, TrackSort sort,
                                           bool descending, const std::string& root) const {
    std::vector<TrackRecord> out;
    const std::string order = orderByClause(sort, descending);

    const std::string select = std::string("SELECT ") + trackSelect() + " FROM tracks t ";
    const bool rootFilter = !root.empty();
    const std::string match = fts_ ? ftsQuery(query) : std::string{};
    if (fts_ && !match.empty() && !query.empty()) {
        Stmt st(db_, (select + "JOIN tracks_fts f ON f.rowid = t.id WHERE tracks_fts MATCH ?1" +
                      (rootFilter ? " AND t.root=?4" : "") + " ORDER BY " + order + " LIMIT ?2 OFFSET ?3")
                         .c_str());
        if (!st.valid())
            return out;
        st.text(1, match);
        st.i32(2, limit);
        st.i32(3, offset);
        if (rootFilter)
            st.text(4, root);
        while (st.row())
            out.push_back(trackFromRow(st));
        return out;
    }
    if (query.empty()) {
        Stmt st(db_, (select + (rootFilter ? "WHERE t.root=?3 " : "") + "ORDER BY " + order +
                      " LIMIT ?1 OFFSET ?2")
                         .c_str());
        if (!st.valid())
            return out;
        st.i32(1, limit);
        st.i32(2, offset);
        if (rootFilter)
            st.text(3, root);
        while (st.row())
            out.push_back(trackFromRow(st));
        return out;
    }
    const std::string esc = likePattern(query);
    Stmt st(db_, (select +
                  "WHERE (t.title LIKE '%'||?1||'%' ESCAPE '\\' OR t.artist LIKE '%'||?1||'%' "
                  "ESCAPE '\\' OR t.album LIKE '%'||?1||'%' ESCAPE '\\' OR t.genre LIKE '%'||?1||'%' "
                  "ESCAPE '\\' OR t.album_artist LIKE '%'||?1||'%' ESCAPE '\\' "
                  "OR t.comment LIKE '%'||?1||'%' ESCAPE '\\')" +
                  (rootFilter ? " AND t.root=?4" : "") + " ORDER BY " + order + " LIMIT ?2 OFFSET ?3")
                     .c_str());
    if (!st.valid())
        return out;
    st.text(1, esc);
    st.i32(2, limit);
    st.i32(3, offset);
    if (rootFilter)
        st.text(4, root);
    while (st.row())
        out.push_back(trackFromRow(st));
    return out;
}

std::int64_t LibraryDb::countMatching(const std::string& query, const std::string& root) const {
    if (query.empty() && root.empty())
        return count();
    if (query.empty()) {
        Stmt st(db_, "SELECT COUNT(*) FROM tracks WHERE root=?1");
        st.text(1, root);
        return st.row() ? st.column64(0) : 0;
    }
    const std::string match = fts_ ? ftsQuery(query) : std::string{};
    if (fts_ && !match.empty()) {
        Stmt st(db_, (std::string("SELECT COUNT(*) FROM tracks_fts JOIN tracks t ON t.id=tracks_fts.rowid "
                                  "WHERE tracks_fts MATCH ?1") +
                      (root.empty() ? "" : " AND t.root=?2"))
                         .c_str());
        st.text(1, match);
        if (!root.empty())
            st.text(2, root);
        return st.row() ? st.column64(0) : 0;
    }
    Stmt st(db_, (std::string(R"sql(
        SELECT COUNT(*) FROM tracks
        WHERE (title LIKE '%'||?1||'%' ESCAPE '\' OR artist LIKE '%'||?1||'%' ESCAPE '\'
           OR album LIKE '%'||?1||'%' ESCAPE '\' OR genre LIKE '%'||?1||'%' ESCAPE '\'
           OR album_artist LIKE '%'||?1||'%' ESCAPE '\' OR comment LIKE '%'||?1||'%' ESCAPE '\'))sql") +
                  (root.empty() ? "" : " AND root=?2"))
                     .c_str());
    st.text(1, likePattern(query));
    if (!root.empty())
        st.text(2, root);
    return st.row() ? st.column64(0) : 0;
}

std::vector<TrackRecord> LibraryDb::albumTracks(const std::string& album, const std::string& albumArtist,
                                                const std::string& query, const std::string& root) const {
    std::string sql = std::string("SELECT ") + trackSelect() +
                      " FROM tracks t WHERE t.album=?1 COLLATE NOCASE AND "
                      "COALESCE(NULLIF(t.album_artist,''), t.artist)=?2 COLLATE NOCASE ";
    if (!root.empty())
        sql += "AND t.root=?4 ";
    if (!query.empty()) {
        sql += "AND (t.title LIKE '%'||?3||'%' ESCAPE '\\' OR t.artist LIKE '%'||?3||'%' ESCAPE '\\') ";
    }
    sql += "ORDER BY (t.disc_num=0), t.disc_num, (t.track_num=0), t.track_num, "
           "t.title COLLATE NOCASE, t.id";
    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return {};
    st.text(1, album);
    st.text(2, albumArtist);
    if (!query.empty())
        st.text(3, likePattern(query));
    if (!root.empty())
        st.text(4, root);
    std::vector<TrackRecord> out;
    while (st.row())
        out.push_back(trackFromRow(st));
    return out;
}

std::vector<TrackRecord> LibraryDb::artistTracks(const std::string& artist, const std::string& query,
                                                 const std::string& root) const {
    std::string sql =
        std::string("SELECT ") + trackSelect() + " FROM tracks t WHERE t.artist=?1 COLLATE NOCASE ";
    if (!root.empty())
        sql += "AND t.root=?3 ";
    if (!query.empty())
        sql += "AND (t.title LIKE '%'||?2||'%' ESCAPE '\\' OR t.album LIKE '%'||?2||'%' ESCAPE '\\') ";
    sql += "ORDER BY t.album COLLATE NOCASE, (t.disc_num=0), t.disc_num, (t.track_num=0), "
           "t.track_num, t.title COLLATE NOCASE, t.id";
    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return {};
    st.text(1, artist);
    if (!query.empty())
        st.text(2, likePattern(query));
    if (!root.empty())
        st.text(3, root);
    std::vector<TrackRecord> out;
    while (st.row())
        out.push_back(trackFromRow(st));
    return out;
}

std::vector<FolderInfo> LibraryDb::subfolders(const std::string& parent) const {
    std::vector<FolderInfo> out;
    const std::string dir = normalizedDir(parent);
    if (dir.empty())
        return out;
    const std::string prefix = dirPrefix(dir);
    Stmt st(db_, "SELECT path FROM tracks WHERE path LIKE ?1 ESCAPE '\\' ORDER BY path");
    if (!st.valid())
        return out;
    st.text(1, likePattern(prefix) + "%");
    std::map<std::string, FolderInfo> byPath;
    while (st.row()) {
        const std::string path = st.columnText(0);
        // LIKE ignores ASCII case; keep only paths that really live below this folder.
        if (!path.starts_with(prefix))
            continue;
        const std::string rest = path.substr(prefix.size());
        const auto slash = rest.find('/');
        if (slash == std::string::npos)
            continue; // a track directly in `dir`, not a subfolder
        const std::string child = prefix + rest.substr(0, slash);
        auto& info = byPath[child];
        info.path = child;
        ++info.trackCount;
        if (info.coverPath.empty())
            info.coverPath = path;
    }
    out.reserve(byPath.size());
    for (auto& [path, info] : byPath)
        out.push_back(std::move(info));
    std::ranges::sort(out, [](const FolderInfo& a, const FolderInfo& b) {
        return lowerTrimmed(a.path) < lowerTrimmed(b.path);
    });
    return out;
}

FolderInfo LibraryDb::folderInfo(const std::string& dir) const {
    FolderInfo info;
    const std::string normalized = normalizedDir(dir);
    info.path = normalized;
    if (normalized.empty())
        return info;
    const std::string prefix = dirPrefix(normalized);
    Stmt st(db_, "SELECT path FROM tracks WHERE path LIKE ?1 ESCAPE '\\' ORDER BY path COLLATE NOCASE, id");
    if (!st.valid())
        return info;
    st.text(1, likePattern(prefix) + "%");
    while (st.row()) {
        const std::string path = st.columnText(0);
        if (!path.starts_with(prefix))
            continue;
        if (info.coverPath.empty())
            info.coverPath = path;
        ++info.trackCount;
    }
    return info;
}

std::vector<TrackRecord> LibraryDb::folderTracks(const std::string& dir, const std::string& query,
                                                 TrackSort sort, bool descending, bool recursive,
                                                 const std::string& root) const {
    std::vector<TrackRecord> out;
    const std::string normalized = normalizedDir(dir);
    if (normalized.empty())
        return out;
    const std::string prefix = dirPrefix(normalized);
    std::string sql =
        std::string("SELECT ") + trackSelect() + " FROM tracks t WHERE t.path LIKE ?1 ESCAPE '\\'";
    int bind = 2;
    if (!recursive)
        sql += " AND t.path NOT LIKE ?" + std::to_string(bind++) + " ESCAPE '\\'";
    const std::string needle = likeEscapedTrimmed(query);
    if (!needle.empty())
        sql += " AND " + searchLikeClause("?" + std::to_string(bind++));
    if (!root.empty())
        sql += " AND t.root=?" + std::to_string(bind++);
    const int exactBind = bind++;
    sql += " AND substr(t.path,1,length(?" + std::to_string(exactBind) + "))=?" + std::to_string(exactBind);
    sql += " ORDER BY " + orderByClause(sort, descending);
    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return out;
    int next = 1;
    st.text(next++, likePattern(prefix) + "%");
    if (!recursive)
        st.text(next++, likePattern(prefix) + "%/%");
    if (!needle.empty())
        st.text(next++, needle);
    if (!root.empty())
        st.text(next++, root);
    st.text(exactBind, prefix);
    while (st.row()) {
        auto rec = trackFromRow(st);
        if (!rec.path.starts_with(prefix))
            continue;
        out.push_back(std::move(rec));
    }
    return out;
}

std::int64_t LibraryDb::countFolderTracks(const std::string& dir, const std::string& query, bool recursive,
                                          const std::string& root) const {
    const std::string normalized = normalizedDir(dir);
    if (normalized.empty())
        return 0;
    const std::string prefix = dirPrefix(normalized);
    std::string sql = "SELECT COUNT(*) FROM tracks t WHERE t.path LIKE ?1 ESCAPE '\\'";
    int bind = 2;
    if (!recursive)
        sql += " AND t.path NOT LIKE ?" + std::to_string(bind++) + " ESCAPE '\\'";
    const std::string needle = likeEscapedTrimmed(query);
    if (!needle.empty())
        sql += " AND " + searchLikeClause("?" + std::to_string(bind++));
    if (!root.empty())
        sql += " AND t.root=?" + std::to_string(bind++);
    const int exactBind = bind++;
    sql += " AND substr(t.path,1,length(?" + std::to_string(exactBind) + "))=?" + std::to_string(exactBind);
    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return 0;
    int next = 1;
    st.text(next++, likePattern(prefix) + "%");
    if (!recursive)
        st.text(next++, likePattern(prefix) + "%/%");
    if (!needle.empty())
        st.text(next++, needle);
    if (!root.empty())
        st.text(next++, root);
    st.text(exactBind, prefix);
    return st.row() ? st.column64(0) : 0;
}

std::vector<std::vector<TrackRecord>> LibraryDb::duplicateTracks() const {
    // Pass 1: read only id, title and artist. The grouping key matches lowerTrimmed(), which
    // SQLite's lower()/trim() cannot reproduce exactly (tabs, Unicode), so it is built here.
    Stmt keys(db_, "SELECT id, title, artist FROM tracks WHERE trim(title) <> '' "
                   "ORDER BY path COLLATE NOCASE, id");
    if (!keys.valid())
        return {};
    std::map<std::pair<std::string, std::string>, std::vector<std::int64_t>> idsByKey;
    while (keys.row()) {
        const auto id = keys.column64(0);
        const auto key = std::make_pair(lowerTrimmed(keys.columnText(1)), lowerTrimmed(keys.columnText(2)));
        if (key.first.empty())
            continue;
        idsByKey[key].push_back(id);
    }

    // Pass 2: load the full records only for tracks that really are duplicates, in bounded chunks.
    std::vector<std::int64_t> wanted;
    for (const auto& [key, ids] : idsByKey)
        if (ids.size() > 1)
            wanted.insert(wanted.end(), ids.begin(), ids.end());
    if (wanted.empty())
        return {};

    std::map<std::pair<std::string, std::string>, std::vector<TrackRecord>> byKey;
    constexpr std::size_t kChunk = 200;
    for (std::size_t offset = 0; offset < wanted.size(); offset += kChunk) {
        const std::size_t count = std::min(kChunk, wanted.size() - offset);
        std::string sql = std::string("SELECT ") + trackSelect() + " FROM tracks t WHERE t.id IN (";
        for (std::size_t i = 0; i < count; ++i) {
            if (i != 0)
                sql.push_back(',');
            sql += "?" + std::to_string(i + 1);
        }
        sql += ')';
        Stmt st(db_, sql.c_str());
        if (!st.valid())
            return {};
        for (std::size_t i = 0; i < count; ++i)
            st.i64(static_cast<int>(i + 1), wanted[offset + i]);
        while (st.row()) {
            auto rec = trackFromRow(st);
            const auto key = std::make_pair(lowerTrimmed(rec.title), lowerTrimmed(rec.artist));
            byKey[key].push_back(std::move(rec));
        }
    }

    // Restore the previous order: groups by key, tracks by lower-cased path then id.
    auto lowerPath = [](const std::string& path) {
        std::string out = path;
        for (char& c : out)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    };
    std::vector<std::vector<TrackRecord>> groups;
    for (auto& [key, records] : byKey) {
        if (records.size() < 2)
            continue;
        std::ranges::sort(records, [&lowerPath](const TrackRecord& a, const TrackRecord& b) {
            const std::string pa = lowerPath(a.path);
            const std::string pb = lowerPath(b.path);
            return pa != pb ? pa < pb : a.id < b.id;
        });
        groups.push_back(std::move(records));
    }
    return groups;
}

std::int64_t LibraryDb::count() const {
    Stmt st(db_, "SELECT COUNT(*) FROM tracks");
    return st.row() ? st.column64(0) : 0;
}

bool LibraryDb::removeByPath(const std::string& path) {
    Stmt st(db_, "DELETE FROM tracks WHERE path=?1");
    st.text(1, path);
    return st.done() && sqlite3_changes(db_) > 0;
}

bool LibraryDb::setRating(const std::string& path, int rating) {
    rating = std::clamp(rating, 0, 5);
    Stmt st(db_, "UPDATE tracks SET rating=?1 WHERE path=?2");
    st.i32(1, rating);
    st.text(2, path);
    return st.done() && sqlite3_changes(db_) > 0;
}

bool LibraryDb::incrementPlayCount(const std::string& path, std::int64_t playedAtMs) {
    Stmt st(db_, "UPDATE tracks SET play_count = play_count + 1, last_played_ms=?1 WHERE path=?2");
    st.i64(1, playedAtMs);
    st.text(2, path);
    return st.done() && sqlite3_changes(db_) > 0;
}

bool LibraryDb::updateTags(const TrackRecord& rec) {
    Stmt st(db_, R"sql(
        UPDATE tracks SET
            title=?1, artist=?2, album=?3, album_artist=?4, genre=?5,
            year=?6, track_num=?7, disc_num=?8, comment=?9
        WHERE path=?10)sql");
    if (!st.valid())
        return false;
    st.text(1, rec.title);
    st.text(2, rec.artist);
    st.text(3, rec.album);
    st.text(4, rec.albumArtist);
    st.text(5, rec.genre);
    st.i32(6, rec.year);
    st.i32(7, rec.track);
    st.i32(8, rec.disc);
    st.text(9, rec.comment);
    st.text(10, rec.path);
    return st.done() && sqlite3_changes(db_) > 0;
}

std::optional<TrackRecord> LibraryDb::trackByPath(const std::string& path) const {
    Stmt st(db_, (std::string("SELECT ") + trackSelect() + " FROM tracks t WHERE t.path=?1").c_str());
    st.text(1, path);
    if (st.row())
        return trackFromRow(st);
    return std::nullopt;
}

bool LibraryDb::addRoot(const std::string& path) {
    const auto now = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    Stmt st(db_, "INSERT OR IGNORE INTO roots(path,added_ms) VALUES(?1,?2)");
    st.text(1, path);
    st.i64(2, now);
    return st.done();
}

bool LibraryDb::removeRoot(const std::string& path) {
    Stmt st(db_, "DELETE FROM roots WHERE path=?1");
    st.text(1, path);
    return st.done();
}

int LibraryDb::removeByRoot(const std::string& root) {
    Stmt st(db_, "DELETE FROM tracks WHERE root=?1");
    st.text(1, root);
    if (!st.done())
        return -1;
    return sqlite3_changes(db_);
}

std::vector<std::string> LibraryDb::roots() const {
    Stmt st(db_, "SELECT path FROM roots ORDER BY path");
    std::vector<std::string> out;
    while (st.row())
        out.push_back(st.columnText(0));
    return out;
}

int LibraryDb::removeMissing(const std::string& root, const std::vector<std::string>& keepPaths) {
    if (!exec(db_, "SAVEPOINT rm_missing"))
        return -1;
    // temporary table of paths to keep
    if (!exec(db_, "CREATE TEMP TABLE IF NOT EXISTS _keep(path TEXT PRIMARY KEY)")) {
        exec(db_, "ROLLBACK TO rm_missing");
        exec(db_, "RELEASE rm_missing");
        exec(db_, "DROP TABLE IF EXISTS temp._keep");
        return -1;
    }
    if (!exec(db_, "DELETE FROM _keep")) {
        exec(db_, "ROLLBACK TO rm_missing");
        exec(db_, "RELEASE rm_missing");
        exec(db_, "DROP TABLE IF EXISTS temp._keep");
        return -1;
    }
    Stmt ins(db_, "INSERT OR IGNORE INTO _keep(path) VALUES(?1)");
    if (!ins.valid()) {
        exec(db_, "ROLLBACK TO rm_missing");
        exec(db_, "RELEASE rm_missing");
        exec(db_, "DROP TABLE IF EXISTS temp._keep");
        return -1;
    }
    // A dropped insert would make a still-existing file look missing and delete its row.
    for (const auto& p : keepPaths) {
        if (!ins.text(1, p) || !ins.done()) {
            log(LogLevel::Error, "removeMissing: could not fill keep list, aborting");
            exec(db_, "ROLLBACK TO rm_missing");
            exec(db_, "RELEASE rm_missing");
            exec(db_, "DROP TABLE IF EXISTS temp._keep");
            return -1;
        }
        sqlite3_reset(ins.s);
    }
    Stmt del(db_, "DELETE FROM tracks WHERE root=?1 AND NOT EXISTS "
                  "(SELECT 1 FROM _keep k WHERE k.path = tracks.path)");
    del.text(1, root);
    const bool ok = del.done();
    const int n = ok ? sqlite3_changes(db_) : -1;
    if (!ok)
        exec(db_, "ROLLBACK TO rm_missing");
    exec(db_, "RELEASE rm_missing");
    exec(db_, "DROP TABLE IF EXISTS temp._keep");
    return n;
}

std::vector<AlbumInfo> LibraryDb::albums(const std::string& query, int limit, int offset,
                                         const std::string& root) const {
    const std::string needle = likeEscapedTrimmed(query);
    // Album artist wins over track artist so compilations stay one album instead of one
    // album per guest artist. Empty album_artist falls back to the track artist.
    constexpr const char* kAlbumArtist = "COALESCE(NULLIF(t.album_artist,''), t.artist)";
    constexpr const char* kOtherAlbumArtist = "COALESCE(NULLIF(p.album_artist,''), p.artist)";

    std::string sql = std::string("SELECT t.album, ") + kAlbumArtist +
                      ", COALESCE((SELECT p.path FROM tracks p WHERE p.album = t.album AND " +
                      kOtherAlbumArtist + " = " + kAlbumArtist +
                      " ORDER BY p.title COLLATE NOCASE, p.path LIMIT 1), MIN(t.path)),"
                      " COUNT(*), COALESCE(SUM(t.duration_ms),0)"
                      " FROM tracks t WHERE t.album != '' ";
    if (!needle.empty())
        sql += "AND (t.album LIKE '%'||?||'%' ESCAPE '\\' OR t.artist LIKE '%'||?||'%' ESCAPE '\\' "
               "OR t.album_artist LIKE '%'||?||'%' ESCAPE '\\') ";
    if (!root.empty())
        sql += "AND t.root=? ";
    sql += std::string("GROUP BY t.album, ") + kAlbumArtist + " ORDER BY t.album COLLATE NOCASE, " +
           kAlbumArtist + " COLLATE NOCASE";
    if (limit >= 0)
        sql += " LIMIT ? OFFSET ?";

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return {};
    int bind = 1;
    if (!needle.empty()) {
        st.text(bind++, needle);
        st.text(bind++, needle);
        st.text(bind++, needle);
    }
    if (!root.empty())
        st.text(bind++, root);
    if (limit >= 0) {
        st.i32(bind++, limit);
        st.i32(bind++, std::max(offset, 0));
    }
    std::vector<AlbumInfo> out;
    while (st.row())
        out.push_back(
            {st.columnText(0), st.columnText(1), st.columnText(2), st.columnInt(3), st.column64(4)});
    return out;
}

std::int64_t LibraryDb::countAlbums(const std::string& query, const std::string& root) const {
    const std::string needle = likeEscapedTrimmed(query);
    std::string sql = "SELECT COUNT(*) FROM (SELECT 1 FROM tracks t WHERE t.album != '' ";
    if (!needle.empty())
        sql += "AND (t.album LIKE '%'||?||'%' ESCAPE '\\' OR t.artist LIKE '%'||?||'%' ESCAPE '\\' "
               "OR t.album_artist LIKE '%'||?||'%' ESCAPE '\\') ";
    if (!root.empty())
        sql += "AND t.root=? ";
    sql += "GROUP BY t.album, COALESCE(NULLIF(t.album_artist,''), t.artist))";

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return 0;
    int bind = 1;
    if (!needle.empty()) {
        st.text(bind++, needle);
        st.text(bind++, needle);
        st.text(bind++, needle);
    }
    if (!root.empty())
        st.text(bind++, root);
    return st.row() ? st.column64(0) : 0;
}

std::vector<ArtistInfo> LibraryDb::artists(const std::string& query, int limit, int offset,
                                           const std::string& root) const {
    const std::string needle = likeEscapedTrimmed(query);
    std::string sql = R"sql(
        SELECT t.artist,
               COALESCE((SELECT p.path FROM tracks p WHERE p.artist = t.artist
                         ORDER BY p.album COLLATE NOCASE, p.title COLLATE NOCASE LIMIT 1), MIN(t.path)),
               COUNT(*), COUNT(DISTINCT t.album), COALESCE(SUM(t.duration_ms),0)
        FROM tracks t WHERE t.artist != '' )sql";
    if (!needle.empty())
        sql += "AND t.artist LIKE '%'||?||'%' ESCAPE '\\' ";
    if (!root.empty())
        sql += "AND t.root=? ";
    sql += "GROUP BY t.artist ORDER BY t.artist COLLATE NOCASE";
    if (limit >= 0)
        sql += " LIMIT ? OFFSET ?";

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return {};
    int bind = 1;
    if (!needle.empty())
        st.text(bind++, needle);
    if (!root.empty())
        st.text(bind++, root);
    if (limit >= 0) {
        st.i32(bind++, limit);
        st.i32(bind++, std::max(offset, 0));
    }
    std::vector<ArtistInfo> out;
    while (st.row())
        out.push_back({st.columnText(0), st.columnText(1), st.columnInt(2), st.columnInt(3), st.column64(4)});
    return out;
}

std::int64_t LibraryDb::countArtists(const std::string& query, const std::string& root) const {
    const std::string needle = likeEscapedTrimmed(query);
    std::string sql = "SELECT COUNT(DISTINCT t.artist) FROM tracks t WHERE t.artist != '' ";
    if (!needle.empty())
        sql += "AND t.artist LIKE '%'||?||'%' ESCAPE '\\' ";
    if (!root.empty())
        sql += "AND t.root=? ";

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return 0;
    int bind = 1;
    if (!needle.empty())
        st.text(bind++, needle);
    if (!root.empty())
        st.text(bind++, root);
    return st.row() ? st.column64(0) : 0;
}

std::int64_t LibraryDb::createPlaylist(const std::string& name) {
    const auto now = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    Stmt st(db_, "INSERT INTO playlists(name,created_ms) VALUES(?1,?2) RETURNING id");
    st.text(1, name);
    st.i64(2, now);
    return st.row() ? st.column64(0) : -1;
}

bool LibraryDb::renamePlaylist(std::int64_t id, const std::string& name) {
    Stmt st(db_, "UPDATE playlists SET name=?1 WHERE id=?2");
    st.text(1, name);
    st.i64(2, id);
    return st.done() && sqlite3_changes(db_) > 0;
}

bool LibraryDb::deletePlaylist(std::int64_t id) {
    Stmt st(db_, "DELETE FROM playlists WHERE id=?1");
    st.i64(1, id);
    return st.done() && sqlite3_changes(db_) > 0;
}

std::vector<PlaylistInfo> LibraryDb::playlists() const {
    Stmt st(db_, R"sql(
        SELECT p.id, p.name, COUNT(i.path), COALESCE(SUM(i.duration_ms),0),
               (SELECT path FROM playlist_items WHERE playlist_id = p.id ORDER BY position LIMIT 1)
        FROM playlists p LEFT JOIN playlist_items i ON i.playlist_id = p.id
        GROUP BY p.id ORDER BY p.name COLLATE NOCASE)sql");
    std::vector<PlaylistInfo> out;
    while (st.row())
        out.push_back({st.column64(0), st.columnText(1), st.columnInt(2), st.column64(3), st.columnText(4)});
    return out;
}

std::vector<TrackRecord> LibraryDb::playlistTracks(std::int64_t id) const {
    // Item rows are snapshots; join the library so rating, ReplayGain and
    // technical tags stay current when the file is still in the collection.
    Stmt st(db_,
            (std::string("SELECT COALESCE(t.id,-1), i.path, i.title, i.artist, i.album, i.duration_ms,") +
             "COALESCE(t.genre,''), COALESCE(t.year,0), COALESCE(t.bitrate,0), "
             "COALESCE(t.sample_rate,0), COALESCE(t.channels,0), COALESCE(t.format,''), "
             "t.rg_track_gain, t.rg_track_peak, t.rg_album_gain, t.rg_album_peak, "
             "COALESCE(t.rating,0), COALESCE(t.play_count,0), COALESCE(t.last_played_ms,0), "
             "COALESCE(t.added_ms,0), COALESCE(t.album_artist,''), COALESCE(t.track_num,0), "
             "COALESCE(t.disc_num,0), COALESCE(t.comment,'') "
             "FROM playlist_items i LEFT JOIN tracks t ON t.path = i.path "
             "WHERE i.playlist_id=?1 ORDER BY i.position")
                .c_str());
    if (!st.valid())
        return {};
    st.i64(1, id);
    std::vector<TrackRecord> out;
    while (st.row())
        out.push_back(trackFromRow(st));
    return out;
}

bool LibraryDb::addToPlaylist(std::int64_t id, const std::vector<TrackRecord>& tracks) {
    if (tracks.empty())
        return true;
    if (!exec(db_, "SAVEPOINT pl_add"))
        return false;
    Stmt pos(db_, "SELECT COALESCE(MAX(position),-1)+1 FROM playlist_items WHERE playlist_id=?1");
    pos.i64(1, id);
    std::int64_t next = pos.row() ? pos.column64(0) : 0;
    Stmt ins(db_, R"sql(
        INSERT INTO playlist_items(playlist_id,position,path,title,artist,album,duration_ms)
        VALUES(?1,?2,?3,?4,?5,?6,?7))sql");
    bool ok = true;
    for (const auto& t : tracks) {
        ins.i64(1, id);
        ins.i64(2, next++);
        ins.text(3, t.path);
        ins.text(4, t.title);
        ins.text(5, t.artist);
        ins.text(6, t.album);
        ins.i64(7, t.durationMs);
        if (!ins.done()) {
            ok = false;
            break;
        }
        sqlite3_reset(ins.s);
    }
    if (!ok && !exec(db_, "ROLLBACK TO pl_add")) {
        exec(db_, "RELEASE pl_add");
        return false;
    }
    if (!exec(db_, "RELEASE pl_add"))
        return false;
    return ok;
}

bool LibraryDb::removePlaylistItem(std::int64_t id, int row) {
    auto items = playlistTracks(id);
    if (row < 0 || row >= static_cast<int>(items.size()))
        return false;
    items.erase(items.begin() + row);
    if (!exec(db_, "SAVEPOINT pl_del"))
        return false;
    const bool ok = writePlaylistItems(db_, id, items);
    if (!ok && !exec(db_, "ROLLBACK TO pl_del")) {
        exec(db_, "RELEASE pl_del");
        return false;
    }
    if (!exec(db_, "RELEASE pl_del"))
        return false;
    return ok;
}

bool LibraryDb::movePlaylistItem(std::int64_t id, int from, int to) {
    if (from == to)
        return true;
    auto items = playlistTracks(id);
    if (from < 0 || to < 0 || from >= static_cast<int>(items.size()) || to >= static_cast<int>(items.size()))
        return false;
    auto moved = items[static_cast<std::size_t>(from)];
    items.erase(items.begin() + from);
    items.insert(items.begin() + to, std::move(moved));

    if (!exec(db_, "SAVEPOINT pl_move"))
        return false;
    const bool ok = writePlaylistItems(db_, id, items);
    if (!ok && !exec(db_, "ROLLBACK TO pl_move")) {
        exec(db_, "RELEASE pl_move");
        return false;
    }
    if (!exec(db_, "RELEASE pl_move"))
        return false;
    return ok;
}

std::int64_t LibraryDb::saveQueueAsPlaylist(const std::string& name, const std::vector<TrackRecord>& tracks) {
    const auto id = createPlaylist(name);
    if (id < 0)
        return -1;
    if (!addToPlaylist(id, tracks)) {
        deletePlaylist(id);
        return -1;
    }
    return id;
}

std::int64_t LibraryDb::createSmartPlaylist(const std::string& name, const SmartGroup& rules, int limit,
                                            const std::string& sortField, bool sortDesc) {
    const auto now = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    const auto json = smartRulesToJson(rules);
    Stmt st(db_, R"sql(
        INSERT INTO smart_playlists(name,rules_json,match_all,limit_count,sort_field,sort_desc,created_ms,updated_ms)
        VALUES(?1,?2,?3,?4,?5,?6,?7,?7) RETURNING id)sql");
    if (!st.valid())
        return -1;
    st.text(1, name);
    st.text(2, json);
    st.i32(3, rules.matchAll ? 1 : 0);
    st.i32(4, limit);
    st.text(5, sortField);
    st.i32(6, sortDesc ? 1 : 0);
    st.i64(7, now);
    return st.row() ? st.column64(0) : -1;
}

bool LibraryDb::updateSmartPlaylist(std::int64_t id, const std::string& name, const SmartGroup& rules,
                                    int limit, const std::string& sortField, bool sortDesc) {
    const auto now = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    const auto json = smartRulesToJson(rules);
    Stmt st(db_, R"sql(
        UPDATE smart_playlists SET name=?1, rules_json=?2, match_all=?3, limit_count=?4,
            sort_field=?5, sort_desc=?6, updated_ms=?7 WHERE id=?8)sql");
    st.text(1, name);
    st.text(2, json);
    st.i32(3, rules.matchAll ? 1 : 0);
    st.i32(4, limit);
    st.text(5, sortField);
    st.i32(6, sortDesc ? 1 : 0);
    st.i64(7, now);
    st.i64(8, id);
    return st.done() && sqlite3_changes(db_) > 0;
}

bool LibraryDb::deleteSmartPlaylist(std::int64_t id) {
    Stmt st(db_, "DELETE FROM smart_playlists WHERE id=?1");
    st.i64(1, id);
    return st.done() && sqlite3_changes(db_) > 0;
}

std::vector<SmartPlaylistDef> LibraryDb::smartPlaylists() const {
    Stmt st(db_, R"sql(
        SELECT id, name, rules_json, limit_count, sort_field, sort_desc, created_ms, updated_ms
        FROM smart_playlists ORDER BY name COLLATE NOCASE)sql");
    std::vector<SmartPlaylistDef> out;
    while (st.row()) {
        SmartPlaylistDef d;
        d.id = st.column64(0);
        d.name = st.columnText(1);
        if (auto g = smartRulesFromJson(st.columnText(2)))
            d.root = std::move(*g);
        else
            logf(LogLevel::Warning, "smart playlist '{}' has unreadable rules, showing all tracks", d.name);
        d.limitCount = st.columnInt(3);
        d.sortField = st.columnText(4);
        d.sortDesc = st.columnInt(5) != 0;
        d.createdMs = st.column64(6);
        d.updatedMs = st.column64(7);
        out.push_back(std::move(d));
    }
    return out;
}

std::optional<SmartPlaylistDef> LibraryDb::smartPlaylist(std::int64_t id) const {
    Stmt st(db_, R"sql(
        SELECT id, name, rules_json, limit_count, sort_field, sort_desc, created_ms, updated_ms
        FROM smart_playlists WHERE id=?1)sql");
    st.i64(1, id);
    if (!st.row())
        return std::nullopt;
    SmartPlaylistDef d;
    d.id = st.column64(0);
    d.name = st.columnText(1);
    if (auto g = smartRulesFromJson(st.columnText(2)))
        d.root = std::move(*g);
    else
        logf(LogLevel::Warning, "smart playlist '{}' has unreadable rules, showing all tracks", d.name);
    d.limitCount = st.columnInt(3);
    d.sortField = st.columnText(4);
    d.sortDesc = st.columnInt(5) != 0;
    d.createdMs = st.column64(6);
    d.updatedMs = st.column64(7);
    return d;
}

std::vector<TrackRecord> LibraryDb::evaluateSmartRules(const SmartGroup& rules, int limit,
                                                       const std::string& sortField, bool sortDesc) const {
    SmartQuery q = buildSmartQuery(rules);
    const std::string orderCol = smartSortColumn(sortField);
    std::string sql = std::string("SELECT ") + trackSelect() + " FROM tracks t WHERE " +
                      (q.whereSql.empty() ? "1" : q.whereSql) + " ORDER BY " + orderCol +
                      (sortDesc ? " DESC" : " ASC") + ", t.id ASC";
    if (limit > 0)
        sql += " LIMIT " + std::to_string(limit);

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return {};

    int bi = 1;
    for (const auto& bind : q.binds)
        std::visit(
            [&](const auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, std::string>)
                    st.text(bi++, value);
                else if constexpr (std::is_same_v<T, std::int64_t>)
                    st.i64(bi++, value);
                else
                    st.real(bi++, value);
            },
            bind);

    std::vector<TrackRecord> out;
    while (st.row())
        out.push_back(trackFromRow(st));
    return out;
}

std::vector<TrackRecord> LibraryDb::evaluateSmartPlaylist(std::int64_t id) const {
    auto def = smartPlaylist(id);
    if (!def)
        return {};
    return evaluateSmartRules(def->root, def->limitCount, def->sortField, def->sortDesc);
}

std::int64_t LibraryDb::countSmartPlaylist(std::int64_t id) const {
    auto def = smartPlaylist(id);
    if (!def)
        return 0;
    const SmartQuery q = buildSmartQuery(def->root);
    const std::string orderCol = smartSortColumn(def->sortField);
    std::string sql = "SELECT COUNT(*) FROM (SELECT 1 FROM tracks t WHERE " +
                      (q.whereSql.empty() ? std::string("1") : q.whereSql);
    if (def->limitCount > 0) {
        sql += " ORDER BY " + orderCol + (def->sortDesc ? " DESC" : " ASC") + ", t.id ASC";
        sql += " LIMIT " + std::to_string(def->limitCount);
    }
    sql += ")";

    Stmt st(db_, sql.c_str());
    if (!st.valid())
        return 0;
    int bi = 1;
    for (const auto& bind : q.binds)
        std::visit(
            [&](const auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, std::string>)
                    st.text(bi++, value);
                else if constexpr (std::is_same_v<T, std::int64_t>)
                    st.i64(bi++, value);
                else
                    st.real(bi++, value);
            },
            bind);
    return st.row() ? st.column64(0) : 0;
}

} // namespace cadence
