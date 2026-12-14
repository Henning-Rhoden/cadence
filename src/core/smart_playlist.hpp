#pragma once
#include "metadata.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace cadence {

/// One atomic condition, e.g. genre contains "Jazz".
struct SmartCondition {
    std::string field; // title, artist, album, genre, format, year, duration_ms, ...
    std::string op;    // contains, equals, lt, gt, between, in_last_days, is_empty, ...
    std::string value;
    std::string value2; // for between
};

/// Deepest nesting the parser, writer and SQL builder accept. A hand-edited or damaged rule
/// tree must not turn into unbounded recursion on the UI thread.
inline constexpr int kMaxGroupDepth = 32;

/// Nested group: children are conditions or further groups.
struct SmartGroup {
    bool matchAll = true; // true = AND, false = OR
    std::vector<std::variant<SmartCondition, SmartGroup>> children;
};

struct SmartPlaylistDef {
    std::int64_t id = 0;
    std::string name;
    SmartGroup root;
    int limitCount = 0; // 0 = unlimited
    std::string sortField = "title";
    bool sortDesc = false;
    std::int64_t createdMs = 0;
    std::int64_t updatedMs = 0;
};

/// Serialize / parse rules as JSON (minimal hand-rolled, no external lib).
std::string smartRulesToJson(const SmartGroup& root);
std::optional<SmartGroup> smartRulesFromJson(const std::string& json);

/// One bound value in placeholder order. Keeping the order is essential: mixing text and
/// numeric conditions used to shift the placeholders when values were grouped by type.
using SmartBind = std::variant<std::string, std::int64_t, double>;

/// Build a safe parameterized WHERE clause from the rule tree.
/// `whereSql` contains `?` placeholders; `binds` holds the matching values in order.
struct SmartQuery {
    std::string whereSql; // without leading WHERE; empty = match all
    std::vector<SmartBind> binds;
};

SmartQuery buildSmartQuery(const SmartGroup& root);

/// Whitelisted sort column for ORDER BY.
std::string smartSortColumn(const std::string& field);

} // namespace cadence
