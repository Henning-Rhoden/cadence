#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace cadence {

/// The parts of a CUE sheet Cadence can represent: an album title and the audio files it
/// references. Cadence deliberately does not split a single file into virtual tracks.
struct CueSheet {
    std::string title;
    std::vector<std::filesystem::path> files;
};

/// Parse a CUE sheet and resolve FILE entries relative to its folder. Missing or unreadable
/// sheets yield an empty result. Track-level TITLE fields are ignored.
CueSheet parseCueSheet(const std::filesystem::path& cuePath);

} // namespace cadence
