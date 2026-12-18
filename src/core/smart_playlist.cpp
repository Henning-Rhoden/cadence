#include "smart_playlist.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <optional>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace cadence {

namespace {

std::string escapeJson(const std::string& s) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 8);
    for (const unsigned char c : s) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out += kHex[c >> 4];
                out += kHex[c & 0x0F];
            } else {
                out += static_cast<char>(c);
            }
            break;
        }
    }
    return out;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

void appendUtf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7F) {
        out += static_cast<char>(cp);
    } else if (cp <= 0x7FF) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp <= 0xFFFF) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Minimal recursive descent for our fixed schema
struct Parser {
    const std::string& s;
    std::size_t i = 0;
    int depth_ = 0;

    void skip() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])))
            ++i;
    }
    bool match(char c) {
        skip();
        if (i < s.size() && s[i] == c) {
            ++i;
            return true;
        }
        return false;
    }
    bool matchStr(const char* lit) {
        skip();
        const std::size_t n = std::char_traits<char>::length(lit);
        if (i + n <= s.size() && s.compare(i, n, lit) == 0) {
            i += n;
            return true;
        }
        return false;
    }
    std::optional<std::string> string() {
        skip();
        if (!match('"'))
            return std::nullopt;
        std::string out;
        while (i < s.size()) {
            const char c = s[i];
            if (c == '"') {
                ++i;
                return out;
            }
            if (c != '\\') {
                out += c;
                ++i;
                continue;
            }
            if (++i >= s.size())
                return std::nullopt;
            switch (s[i]) {
            case '"':
                out += '"';
                ++i;
                break;
            case '\\':
                out += '\\';
                ++i;
                break;
            case '/':
                out += '/';
                ++i;
                break;
            case 'b':
                out += '\b';
                ++i;
                break;
            case 'f':
                out += '\f';
                ++i;
                break;
            case 'n':
                out += '\n';
                ++i;
                break;
            case 'r':
                out += '\r';
                ++i;
                break;
            case 't':
                out += '\t';
                ++i;
                break;
            case 'u': {
                if (i + 4 >= s.size())
                    return std::nullopt;
                std::uint32_t cp = 0;
                for (int k = 1; k <= 4; ++k) {
                    const int h = hexDigit(s[i + static_cast<std::size_t>(k)]);
                    if (h < 0)
                        return std::nullopt;
                    cp = (cp << 4) | static_cast<std::uint32_t>(h);
                }
                i += 5;
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 5 < s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                    std::uint32_t lo = 0;
                    bool valid = true;
                    for (int k = 2; k <= 5; ++k) {
                        const int h = hexDigit(s[i + static_cast<std::size_t>(k)]);
                        if (h < 0) {
                            valid = false;
                            break;
                        }
                        lo = (lo << 4) | static_cast<std::uint32_t>(h);
                    }
                    if (valid && lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        i += 6;
                    }
                }
                // NUL would truncate SQLite text bindings; lone surrogates are invalid UTF-8.
                if (cp == 0)
                    return std::nullopt;
                if (cp >= 0xD800 && cp <= 0xDFFF)
                    cp = 0xFFFD;
                appendUtf8(out, cp);
                break;
            }
            default:
                out += s[i];
                ++i;
                break;
            }
        }
        return std::nullopt;
    }
    std::optional<bool> boolean() {
        if (matchStr("true"))
            return true;
        if (matchStr("false"))
            return false;
        return std::nullopt;
    }

    /// Skips a JSON value we do not model (string, literal, number, nested object or array).
    bool skipValue() {
        skip();
        if (i >= s.size())
            return false;
        if (s[i] == '"')
            return string().has_value();
        if (s[i] == '{' || s[i] == '[') {
            int depth = 0;
            bool inString = false;
            for (; i < s.size(); ++i) {
                const char c = s[i];
                if (inString) {
                    if (c == '\\')
                        ++i;
                    else if (c == '"')
                        inString = false;
                    continue;
                }
                if (c == '"') {
                    inString = true;
                } else if (c == '{' || c == '[') {
                    ++depth;
                } else if (c == '}' || c == ']') {
                    if (--depth == 0) {
                        ++i;
                        return true;
                    }
                }
            }
            return false;
        }
        const std::size_t start = i;
        while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']')
            ++i;
        return i > start;
    }

    /// Looks at the first key of the next object without consuming anything.
    std::string peekKey() const {
        std::size_t j = i;
        while (j < s.size() && std::isspace(static_cast<unsigned char>(s[j])))
            ++j;
        if (j >= s.size() || s[j] != '{')
            return {};
        ++j;
        while (j < s.size() && std::isspace(static_cast<unsigned char>(s[j])))
            ++j;
        if (j >= s.size() || s[j] != '"')
            return {};
        ++j;
        std::string key;
        while (j < s.size() && s[j] != '"') {
            if (s[j] == '\\' && j + 1 < s.size()) {
                // Decode escapes so an escaped key is classified like its plain form.
                const char next = s[j + 1];
                if (next == 'u' && j + 5 < s.size()) {
                    std::uint32_t cp = 0;
                    bool ok = true;
                    for (std::size_t k = 2; k <= 5; ++k) {
                        const int h = hexDigit(s[j + k]);
                        if (h < 0) {
                            ok = false;
                            break;
                        }
                        cp = (cp << 4) | static_cast<std::uint32_t>(h);
                    }
                    if (ok) {
                        if (cp == 0) {
                            j += 6;
                            continue;
                        }
                        if (cp >= 0xD800 && cp <= 0xDFFF)
                            cp = 0xFFFD;
                        appendUtf8(key, cp);
                        j += 6;
                        continue;
                    }
                }
                switch (next) {
                case '"':
                case '\\':
                case '/':
                    key += next;
                    break;
                case 'n':
                    key += '\n';
                    break;
                case 'r':
                    key += '\r';
                    break;
                case 't':
                    key += '\t';
                    break;
                default:
                    key += next; // \uXXXX is not used for schema keys; keep the marker visible
                    break;
                }
                j += 2;
                continue;
            }
            key += s[j++];
        }
        return key;
    }

    std::optional<SmartCondition> condition() {
        if (!match('{'))
            return std::nullopt;
        SmartCondition c;
        bool gotField = false;
        bool gotOp = false;
        if (match('}'))
            return std::nullopt;
        for (;;) {
            auto key = string();
            if (!key || !match(':'))
                return std::nullopt;
            if (*key == "field") {
                auto v = string();
                if (!v)
                    return std::nullopt;
                c.field = *v;
                gotField = true;
            } else if (*key == "op") {
                auto v = string();
                if (!v)
                    return std::nullopt;
                c.op = *v;
                gotOp = true;
            } else if (*key == "value") {
                auto v = string();
                if (!v)
                    return std::nullopt;
                c.value = *v;
            } else if (*key == "value2") {
                auto v = string();
                if (!v)
                    return std::nullopt;
                c.value2 = *v;
            } else if (!skipValue()) { // unknown key: skip its value, keep parsing
                return std::nullopt;
            }
            if (match('}'))
                break;
            if (!match(','))
                return std::nullopt;
        }
        if (!gotField || !gotOp)
            return std::nullopt;
        return c;
    }

    std::optional<SmartGroup> group() {
        if (depth_ >= kMaxGroupDepth)
            return std::nullopt; // hostile or broken input: stop instead of overflowing the stack
        ++depth_;
        struct DepthGuard {
            int& depth;
            ~DepthGuard() { --depth; }
        } guard{depth_};
        if (!match('{'))
            return std::nullopt;
        SmartGroup g;
        if (match('}'))
            return g;
        for (;;) {
            auto key = string();
            if (!key || !match(':'))
                return std::nullopt;
            if (*key == "matchAll") {
                auto b = boolean();
                if (!b)
                    return std::nullopt;
                g.matchAll = *b;
            } else if (*key == "children") {
                if (!match('['))
                    return std::nullopt;
                if (!match(']')) {
                    for (;;) {
                        // A group always starts with "matchAll" or "children", a condition with "field".
                        const std::string first = peekKey();
                        if (first == "matchAll" || first == "children") {
                            auto sub = group();
                            if (!sub)
                                return std::nullopt;
                            g.children.emplace_back(std::move(*sub));
                        } else {
                            auto cond = condition();
                            if (!cond)
                                return std::nullopt;
                            g.children.emplace_back(std::move(*cond));
                        }
                        if (match(']'))
                            break;
                        if (!match(','))
                            return std::nullopt;
                    }
                }
            } else {
                return std::nullopt;
            }
            if (match('}'))
                break;
            if (!match(','))
                return std::nullopt;
        }
        return g;
    }
};

void writeCondition(std::ostringstream& o, const SmartCondition& c) {
    o << R"({"field":")" << escapeJson(c.field) << R"(","op":")" << escapeJson(c.op) << R"(","value":")"
      << escapeJson(c.value) << '"';
    if (!c.value2.empty())
        o << R"(,"value2":")" << escapeJson(c.value2) << '"';
    o << "}";
}

void writeGroup(std::ostringstream& o, const SmartGroup& g, int depth = 0) {
    o << "{\"matchAll\":" << (g.matchAll ? "true" : "false") << ",\"children\":[";
    // The deepest group the parser accepts is dropped to an empty group here, so what we write
    // can always be read back.
    if (depth + 1 >= kMaxGroupDepth) {
        o << "]}";
        return;
    }
    for (std::size_t i = 0; i < g.children.size(); ++i) {
        if (i)
            o << ",";
        std::visit(
            [&](const auto& node) {
                using T = std::decay_t<decltype(node)>;
                if constexpr (std::is_same_v<T, SmartCondition>)
                    writeCondition(o, node);
                else
                    writeGroup(o, node, depth + 1);
            },
            g.children[i]);
    }
    o << "]}";
}

const std::unordered_set<std::string> kTextFields = {"title", "artist", "album", "genre", "format", "path"};
const std::unordered_set<std::string> kIntFields = {"year",        "duration_ms",    "bitrate",
                                                    "sample_rate", "channels",       "rating",
                                                    "play_count",  "last_played_ms", "added_ms"};
const std::unordered_set<std::string> kRealFields = {"rg_track_gain", "rg_album_gain", "rg_track_peak",
                                                     "rg_album_peak"};

std::optional<std::int64_t> parseInt(const std::string& s) {
    std::int64_t v = 0;
    const auto* end = s.data() + s.size();
    const auto res = std::from_chars(s.data(), end, v);
    if (res.ec != std::errc{} || res.ptr != end)
        return std::nullopt;
    return v;
}

std::optional<double> parseReal(const std::string& s) {
    double v = 0.0;
    const auto* end = s.data() + s.size();
    const auto res = std::from_chars(s.data(), end, v);
    if (res.ec != std::errc{} || res.ptr != end || !std::isfinite(v))
        return std::nullopt;
    return v;
}

/// Escape LIKE metacharacters so a user value matches literally (ESCAPE '\\').
std::string escapeLike(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 4);
    for (const char ch : in) {
        if (ch == '%' || ch == '_' || ch == '\\')
            out.push_back('\\');
        out.push_back(ch);
    }
    return out;
}

bool emitCondition(const SmartCondition& c, SmartQuery& q, std::ostringstream& sql, std::int64_t nowMs) {
    if (kTextFields.count(c.field)) {
        const std::string col = "t." + c.field;
        if (c.op == "contains") {
            sql << col << " LIKE '%'||?||'%' ESCAPE '\\'";
            q.binds.emplace_back(escapeLike(c.value));
        } else if (c.op == "equals") {
            sql << col << " = ? COLLATE NOCASE";
            q.binds.emplace_back(c.value);
        } else if (c.op == "starts_with") {
            sql << col << " LIKE ?||'%' ESCAPE '\\'";
            q.binds.emplace_back(escapeLike(c.value));
        } else if (c.op == "ends_with") {
            sql << col << " LIKE '%'||? ESCAPE '\\'";
            q.binds.emplace_back(escapeLike(c.value));
        } else if (c.op == "is_empty") {
            sql << "(" << col << " = '' OR " << col << " IS NULL)";
        } else if (c.op == "is_not_empty") {
            sql << "(" << col << " != '' AND " << col << " IS NOT NULL)";
        } else
            return false;
        return true;
    }
    if (kIntFields.count(c.field)) {
        const std::string col = "t." + c.field;
        if (c.op == "in_last_days") {
            if (c.field != "last_played_ms" && c.field != "added_ms")
                return false;
            const auto days = parseInt(c.value);
            if (!days || *days < 0)
                return false;
            // Clamp before multiplying so a huge value cannot overflow int64.
            const auto clamped = std::min<std::int64_t>(*days, 3'650'000);
            sql << col << " >= ?";
            q.binds.emplace_back(nowMs - clamped * 86400000LL);
            return true;
        }
        static constexpr std::pair<std::string_view, const char*> kIntOps[] = {
            {"eq", "="}, {"ne", "!="}, {"lt", "<"}, {"le", "<="}, {"gt", ">"}, {"ge", ">="}};
        for (const auto& [op, symbol] : kIntOps) {
            if (c.op == op) {
                const auto v = parseInt(c.value);
                if (!v)
                    return false;
                sql << col << ' ' << symbol << " ?";
                q.binds.emplace_back(*v);
                return true;
            }
        }
        if (c.op == "between") {
            const auto lo = parseInt(c.value);
            const auto hi = parseInt(c.value2);
            if (!lo || !hi)
                return false;
            sql << col << " BETWEEN ? AND ?";
            q.binds.emplace_back(*lo);
            q.binds.emplace_back(*hi);
            return true;
        }
        return false;
    }
    if (kRealFields.count(c.field)) {
        const std::string col = "t." + c.field;
        static constexpr std::pair<std::string_view, const char*> kRealOps[] = {
            {"eq", "="}, {"lt", "<"}, {"gt", ">"}, {"le", "<="}, {"ge", ">="}};
        for (const auto& [op, symbol] : kRealOps) {
            if (c.op == op) {
                const auto v = parseReal(c.value);
                if (!v)
                    return false;
                sql << col << ' ' << symbol << " ?";
                q.binds.emplace_back(*v);
                return true;
            }
        }
    }
    return false;
}

bool emitGroup(const SmartGroup& g, SmartQuery& q, std::ostringstream& sql, std::int64_t nowMs,
               int depth = 0) {
    if (depth >= kMaxGroupDepth) {
        sql << "0"; // too deep: match nothing instead of recursing into the stack guard page
        return true;
    }
    if (g.children.empty()) {
        sql << "1";
        return true;
    }
    // Build each child separately first: a child that fails must not leave partial SQL or binds
    // behind. One invalid rule matches nothing, while the rest of the group still works.
    std::ostringstream body;
    bool anyValid = false;
    for (std::size_t i = 0; i < g.children.size(); ++i) {
        if (i)
            body << (g.matchAll ? " AND " : " OR ");
        std::ostringstream childSql;
        SmartQuery childQuery;
        const bool ok = std::visit(
            [&](const auto& node) -> bool {
                using T = std::decay_t<decltype(node)>;
                if constexpr (std::is_same_v<T, SmartCondition>)
                    return emitCondition(node, childQuery, childSql, nowMs);
                else
                    return emitGroup(node, childQuery, childSql, nowMs, depth + 1);
            },
            g.children[i]);
        if (!ok) {
            body << " 0";
            continue;
        }
        anyValid = true;
        body << childSql.str();
        for (auto& bind : childQuery.binds)
            q.binds.emplace_back(std::move(bind));
    }
    if (!anyValid)
        return false; // nothing in this group is valid: parent treats it like a broken rule
    sql << "(" << body.str() << ")";
    return true;
}

} // namespace

std::string smartRulesToJson(const SmartGroup& root) {
    std::ostringstream o;
    writeGroup(o, root);
    return o.str();
}

std::optional<SmartGroup> smartRulesFromJson(const std::string& json) {
    if (json.empty() || json == "{}")
        return SmartGroup{};
    Parser p{json};
    auto group = p.group();
    if (!group)
        return std::nullopt;
    p.skip();
    if (p.i != json.size()) // trailing garbage means the stored rule is broken
        return std::nullopt;
    return group;
}

SmartQuery buildSmartQuery(const SmartGroup& root) {
    SmartQuery q;
    std::ostringstream sql;
    const auto nowMs = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
    if (!emitGroup(root, q, sql, nowMs)) {
        q.whereSql = "0"; // match nothing on error
        q.binds.clear();
        return q;
    }
    q.whereSql = sql.str();
    return q;
}

std::string smartSortColumn(const std::string& field) {
    static const std::unordered_set<std::string> allowed = {
        "title",  "artist",     "album",    "genre",          "year",    "duration_ms",
        "rating", "play_count", "added_ms", "last_played_ms", "bitrate", "format"};
    if (allowed.count(field))
        return "t." + field;
    return "t.title";
}

} // namespace cadence
