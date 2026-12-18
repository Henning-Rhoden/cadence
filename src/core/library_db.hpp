#pragma once
#include "metadata.hpp"
#include "smart_playlist.hpp"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

namespace cadence {

struct PlaylistInfo {
    std::int64_t id = 0;
    std::string name;
    int trackCount = 0;
    std::int64_t durationMs = 0;
    std::string coverPath; // first track, used as playlist artwork
};

enum class TrackSort : std::uint8_t { Title, Artist, Album, Duration, Added, Rating, PlayCount, Year };

struct AlbumInfo {
    std::string album;
    std::string artist;
    std::string coverPath; // representative track, used for folder art
    int trackCount = 0;
    std::int64_t durationMs = 0;
};

struct ArtistInfo {
    std::string artist;
    std::string coverPath; // representative track, used for folder art
    int trackCount = 0;
    int albumCount = 0;
    std::int64_t durationMs = 0;
};

/// One directory in the folder view. `trackCount` includes all tracks below it.
struct FolderInfo {
    std::string path;
    int trackCount = 0;
    std::string coverPath; // first track below the folder, used for folder art
};

/// Thin RAII wrapper around SQLite. One instance per thread (separate connections, WAL mode).
class LibraryDb {
  public:
    static std::expected<LibraryDb, std::string> open(const std::filesystem::path& file);
    ~LibraryDb();
    LibraryDb(LibraryDb&&) noexcept;
    LibraryDb& operator=(LibraryDb&&) noexcept;
    LibraryDb(const LibraryDb&) = delete;
    LibraryDb& operator=(const LibraryDb&) = delete;

    [[nodiscard]] bool begin();
    [[nodiscard]] bool commit();
    void rollback();

    /// Inserts or updates by path. Returns the row id, -1 on failure.
    /// Does not overwrite rating / play_count / last_played_ms on conflict.
    std::int64_t upsert(const TrackRecord& rec, std::int64_t mtime, const std::string& root = {});
    [[nodiscard]] std::optional<std::int64_t> mtimeOf(const std::string& path) const;

    /// Case-insensitive substring search (FTS5 when available, LIKE otherwise). Empty query = everything.
    [[nodiscard]] std::vector<TrackRecord> search(const std::string& query, int limit = 500, int offset = 0,
                                                  TrackSort sort = TrackSort::Title, bool descending = false,
                                                  const std::string& root = {}) const;
    [[nodiscard]] std::int64_t countMatching(const std::string& query, const std::string& root = {}) const;
    [[nodiscard]] std::int64_t count() const;
    /// Exact album drill-down, ordered by disc/track (not by the global sort).
    [[nodiscard]] std::vector<TrackRecord> albumTracks(const std::string& album,
                                                       const std::string& albumArtist,
                                                       const std::string& query = {},
                                                       const std::string& root = {}) const;
    /// Exact artist drill-down, ordered by album, disc and track.
    [[nodiscard]] std::vector<TrackRecord> artistTracks(const std::string& artist,
                                                        const std::string& query = {},
                                                        const std::string& root = {}) const;
    bool removeByPath(const std::string& path);

    // ---- library-managed fields ----
    bool setRating(const std::string& path, int rating); // 0–5
    bool incrementPlayCount(const std::string& path, std::int64_t playedAtMs);
    /// Sync library columns after tags were written to the file (title/artist/album/…).
    bool updateTags(const TrackRecord& rec);
    [[nodiscard]] std::optional<TrackRecord> trackByPath(const std::string& path) const;

    // ---- library roots ----
    bool addRoot(const std::string& path);
    bool removeRoot(const std::string& path);
    /// Deletes every track that was imported from `root`. Returns the number of rows removed.
    int removeByRoot(const std::string& root);
    [[nodiscard]] std::vector<std::string> roots() const;
    /// Deletes rows below `root` that are not in `keepPaths`. Returns the number removed (-1 on error).
    int removeMissing(const std::string& root, const std::vector<std::string>& keepPaths);

    // ---- views ----
    /// Albums, filtered in SQL by `query` (album or artist, case-insensitive) and paginated.
    /// `limit < 0` returns everything from `offset` on.
    [[nodiscard]] std::vector<AlbumInfo> albums(const std::string& query = {}, int limit = -1, int offset = 0,
                                                const std::string& root = {}) const;
    [[nodiscard]] std::int64_t countAlbums(const std::string& query = {}, const std::string& root = {}) const;
    [[nodiscard]] std::vector<ArtistInfo> artists(const std::string& query = {}, int limit = -1,
                                                  int offset = 0, const std::string& root = {}) const;
    [[nodiscard]] std::int64_t countArtists(const std::string& query = {},
                                            const std::string& root = {}) const;

    // ---- folders ----
    /// Direct subfolders of `parent` that contain at least one track (recursive track counts).
    [[nodiscard]] std::vector<FolderInfo> subfolders(const std::string& parent) const;
    /// Track count and cover track of a folder and everything below it.
    [[nodiscard]] FolderInfo folderInfo(const std::string& dir) const;
    /// Tracks directly in `dir`, or in its whole subtree when `recursive` is true.
    [[nodiscard]] std::vector<TrackRecord> folderTracks(const std::string& dir, const std::string& query = {},
                                                        TrackSort sort = TrackSort::Title,
                                                        bool descending = false, bool recursive = false,
                                                        const std::string& root = {}) const;
    [[nodiscard]] std::int64_t countFolderTracks(const std::string& dir, const std::string& query = {},
                                                 bool recursive = false, const std::string& root = {}) const;

    // ---- duplicates ----
    /// Groups of two or more tracks that share title and artist (case-insensitive, trimmed).
    [[nodiscard]] std::vector<std::vector<TrackRecord>> duplicateTracks() const;

    // ---- playlists ----
    std::int64_t createPlaylist(const std::string& name);
    bool renamePlaylist(std::int64_t id, const std::string& name);
    bool deletePlaylist(std::int64_t id);
    [[nodiscard]] std::vector<PlaylistInfo> playlists() const;
    [[nodiscard]] std::vector<TrackRecord> playlistTracks(std::int64_t id) const;
    bool addToPlaylist(std::int64_t id, const std::vector<TrackRecord>& tracks);
    bool removePlaylistItem(std::int64_t id, int row);
    bool movePlaylistItem(std::int64_t id, int from, int to);
    std::int64_t saveQueueAsPlaylist(const std::string& name, const std::vector<TrackRecord>& tracks);

    // ---- smart playlists ----
    std::int64_t createSmartPlaylist(const std::string& name, const SmartGroup& rules, int limit = 0,
                                     const std::string& sortField = "title", bool sortDesc = false);
    bool updateSmartPlaylist(std::int64_t id, const std::string& name, const SmartGroup& rules, int limit,
                             const std::string& sortField, bool sortDesc);
    bool deleteSmartPlaylist(std::int64_t id);
    [[nodiscard]] std::vector<SmartPlaylistDef> smartPlaylists() const;
    [[nodiscard]] std::optional<SmartPlaylistDef> smartPlaylist(std::int64_t id) const;
    [[nodiscard]] std::vector<TrackRecord> evaluateSmartPlaylist(std::int64_t id) const;
    /// Number of matching tracks (capped by the playlist limit), without loading full records.
    [[nodiscard]] std::int64_t countSmartPlaylist(std::int64_t id) const;
    [[nodiscard]] std::vector<TrackRecord> evaluateSmartRules(const SmartGroup& rules, int limit = 0,
                                                              const std::string& sortField = "title",
                                                              bool sortDesc = false) const;

  private:
    explicit LibraryDb(sqlite3* db, bool fts) : db_(db), fts_(fts) {}
    sqlite3* db_ = nullptr;
    bool fts_ = false;
};

} // namespace cadence
