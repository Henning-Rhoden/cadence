#pragma once
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace cadence {

/// Sentinel for missing ReplayGain / numeric metadata.
inline constexpr float kRgMissing = std::numeric_limits<float>::quiet_NaN();

struct TrackRecord {
    std::int64_t id = -1; // database id (-1 = not in library)
    std::string path;
    std::string title;
    std::string artist;
    std::string album;
    std::string albumArtist;
    std::int64_t durationMs = 0;

    // Extended metadata
    std::string genre;
    int year = 0;
    int track = 0; // track number (0 = unset)
    int disc = 0;  // disc number (0 = unset)
    std::string comment;
    int bitrate = 0;    // kbps
    int sampleRate = 0; // Hz
    int channels = 0;
    std::string format; // e.g. "FLAC", "MP3"

    // ReplayGain (dB / linear peak). NaN = not present in tags.
    float rgTrackGain = kRgMissing;
    float rgTrackPeak = kRgMissing;
    float rgAlbumGain = kRgMissing;
    float rgAlbumPeak = kRgMissing;

    // Live radio stream: no podcast progress, no resume and no queue restore.
    bool liveStream = false;

    // Library-managed fields (not from file tags)
    int rating = 0; // 0 = unset, 1–5 stars
    int playCount = 0;
    std::int64_t lastPlayedMs = 0; // epoch ms
    std::int64_t addedMs = 0;      // when first inserted into library
};

/// Fields that can be written back to the file. A nullopt means "leave unchanged".
struct TagEditFields {
    std::optional<std::string> title;
    std::optional<std::string> artist;
    std::optional<std::string> album;
    std::optional<std::string> albumArtist;
    std::optional<std::string> genre;
    std::optional<int> year;  // 0 clears
    std::optional<int> track; // 0 clears
    std::optional<int> disc;  // 0 clears
    std::optional<std::string> comment;

    enum class CoverAction : std::uint8_t { Keep, Remove, Replace };
    CoverAction coverAction = CoverAction::Keep;
    /// JPEG/PNG/… bytes when coverAction == Replace.
    std::vector<unsigned char> coverBytes;
    std::string coverMime; // e.g. "image/jpeg"
};

/// Reads tags + duration + technical / ReplayGain data with TagLib.
/// Falls back to the file name as title.
std::optional<TrackRecord> readTrackRecord(const std::filesystem::path& file);

/// Why a tag write failed. The UI maps these codes to translated sentences; `detail` stays
/// technical so the core library contains no user-facing prose.
enum class TagWriteErrorCode : std::uint8_t { NotFound, OpenFailed, TempFailed, CoverFailed, SaveFailed };

struct TagWriteError {
    TagWriteErrorCode code = TagWriteErrorCode::SaveFailed;
    std::string detail;
};

/// Writes the supplied fields into the file tags. Only non-nullopt fields are changed.
/// Cover is handled according to coverAction. The file is written to a temporary copy in the
/// same folder and then renamed over the original, so a crash or full disk cannot corrupt it.
[[nodiscard]] std::expected<void, TagWriteError> writeTrackTags(const std::filesystem::path& file,
                                                                const TagEditFields& fields);

/// Raw bytes (JPEG/PNG/...) of the first embedded cover, or a folder image
/// (`cover.jpg`, `folder.png`, `front.webp`, …) next to the file. Empty if none.
std::vector<unsigned char> readCoverBytes(const std::filesystem::path& file);

/// Latest write time of the audio file and of a sibling folder-cover, used as a cache key.
std::int64_t coverCacheStamp(const std::filesystem::path& file);

bool isSupportedAudioFile(const std::filesystem::path& file);

} // namespace cadence
