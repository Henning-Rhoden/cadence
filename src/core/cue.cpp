#include "cue.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string_view>

namespace cadence {
namespace {

std::string trim(std::string_view value) {
    const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    const auto first = std::find_if(value.begin(), value.end(), notSpace);
    if (first == value.end())
        return {};
    const auto last = std::find_if(value.rbegin(), value.rend(), notSpace).base();
    return std::string(first, last);
}

std::string unquote(std::string value) {
    value = trim(value);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
        value = value.substr(1, value.size() - 2);
    return trim(value);
}

std::string fileName(std::string_view rest) {
    if (rest.empty())
        return {};
    if (rest.front() == '"') {
        const auto end = rest.find('"', 1);
        if (end == std::string_view::npos)
            return std::string(rest.substr(1));
        return std::string(rest.substr(1, end - 1));
    }
    const auto end = rest.find_first_of(" \t");
    return std::string(rest.substr(0, end));
}

} // namespace

CueSheet parseCueSheet(const std::filesystem::path& cuePath) {
    CueSheet sheet;
    std::ifstream file(cuePath, std::ios::binary);
    if (!file)
        return sheet;

    const auto parent = cuePath.parent_path();
    bool seenTrack = false;
    std::string line;
    while (std::getline(file, line)) {
        if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF)
            line.erase(0, 3);
        line = trim(line);
        if (line.empty())
            continue;

        const auto split = line.find_first_of(" \t");
        std::string command = line.substr(0, split);
        std::transform(command.begin(), command.end(), command.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        const std::string_view rest =
            split == std::string::npos ? std::string_view{} : std::string_view(line).substr(split + 1);

        if (command == "TITLE") {
            // A TITLE after TRACK belongs to that track, not to the album.
            if (!seenTrack && sheet.title.empty())
                sheet.title = unquote(std::string(rest));
        } else if (command == "TRACK") {
            seenTrack = true;
        } else if (command == "FILE") {
            const std::string name = fileName(rest);
            if (name.empty())
                continue;
            std::filesystem::path path(name);
            if (path.is_relative())
                path = parent / path;
            if (std::find(sheet.files.begin(), sheet.files.end(), path) == sheet.files.end())
                sheet.files.push_back(std::move(path));
        }
    }
    return sheet;
}

} // namespace cadence
