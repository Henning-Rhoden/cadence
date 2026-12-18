#include "m3u.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace cadence {

namespace {
/// One entry per line: embedded newlines would silently split a track into two entries.
std::string singleLine(std::string text) {
    std::ranges::replace(text, '\n', ' ');
    std::ranges::replace(text, '\r', ' ');
    return text;
}

std::string percentDecode(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const int hi = hex(text[i + 1]);
            const int lo = hex(text[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}

/// Returns false for non-file URIs (streams cannot be scanned/played as local files).
bool localPathFromUri(std::string& line) {
    const auto sep = line.find("://");
    if (sep == std::string::npos)
        return true;
    if (sep == 0)
        return false;
    // Only a syntactically valid URI scheme is treated as a URI; paths that merely contain
    // "://" stay local paths.
    const std::string schemeRaw = line.substr(0, sep);
    if (!std::ranges::all_of(
            schemeRaw, [](unsigned char c) { return std::isalnum(c) || c == '+' || c == '-' || c == '.'; }))
        return true;
    std::string scheme = schemeRaw;
    std::ranges::transform(scheme, scheme.begin(), [](unsigned char c) { return std::tolower(c); });
    if (scheme != "file")
        return false;
    line = percentDecode(line.substr(sep + 3));
    if (line.starts_with("localhost/"))
        line.erase(0, 9);
    if (line.empty() || line.back() == '/' || line.find('\0') != std::string::npos)
        return false;
    return true;
}
} // namespace

std::vector<std::filesystem::path> parseM3u(const std::string& text, const std::filesystem::path& baseDir) {
    std::vector<std::filesystem::path> out;
    std::istringstream in(text);
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first && line.starts_with("\xEF\xBB\xBF"))
            line.erase(0, 3); // UTF-8 BOM
        first = false;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.empty() || line.front() == '#')
            continue;
        if (line.find('\0') != std::string::npos || !localPathFromUri(line))
            continue;
        std::filesystem::path p(line);
        out.push_back(p.is_absolute() ? p : (baseDir / p).lexically_normal());
    }
    return out;
}

std::string writeM3u(const std::vector<TrackRecord>& tracks) {
    std::ostringstream os;
    os << "#EXTM3U\n";
    for (const auto& t : tracks) {
        os << "#EXTINF:" << (t.durationMs / 1000) << ',';
        if (!t.artist.empty())
            os << singleLine(t.artist) << " - ";
        std::string path = singleLine(t.path);
        // A relative entry starting with '#' would be read back as a comment.
        if (!path.empty() && path.front() == '#' && !(path.size() > 1 && path[1] == '/'))
            path = "./" + path;
        os << singleLine(t.title) << '\n' << path << '\n';
    }
    return os.str();
}

} // namespace cadence
