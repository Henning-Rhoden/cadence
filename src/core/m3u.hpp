#pragma once
#include "metadata.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace cadence {

/// Parses M3U/M3U8 text. Relative entries are resolved against `baseDir`. HTTP(S) entries are skipped.
std::vector<std::filesystem::path> parseM3u(const std::string& text, const std::filesystem::path& baseDir);

/// Serialises tracks as extended M3U8 (UTF-8).
std::string writeM3u(const std::vector<TrackRecord>& tracks);

} // namespace cadence
