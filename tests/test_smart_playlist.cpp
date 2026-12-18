#include "smart_playlist.hpp"

#include <catch2/catch_test_macros.hpp>

#include <variant>

using namespace cadence;

namespace {
SmartCondition makeCondition(std::string field, std::string op, std::string value, std::string value2 = {}) {
    SmartCondition c;
    c.field = std::move(field);
    c.op = std::move(op);
    c.value = std::move(value);
    c.value2 = std::move(value2);
    return c;
}
} // namespace

TEST_CASE("Smart playlist JSON round-trip") {
    SmartGroup g;
    g.matchAll = true;
    g.children.emplace_back(makeCondition("genre", "contains", "Jazz"));

    const auto json = smartRulesToJson(g);
    auto parsed = smartRulesFromJson(json);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->matchAll == true);
    REQUIRE(parsed->children.size() == 1);
    REQUIRE(std::holds_alternative<SmartCondition>(parsed->children[0]));
    const auto& pc = std::get<SmartCondition>(parsed->children[0]);
    REQUIRE(pc.field == "genre");
    REQUIRE(pc.op == "contains");
    REQUIRE(pc.value == "Jazz");
}

TEST_CASE("Smart playlist JSON round-trip keeps nested groups") {
    SmartGroup root;
    root.matchAll = false;
    SmartGroup nested;
    nested.matchAll = true;
    nested.children.emplace_back(makeCondition("duration_ms", "between", "1000", "5000"));
    root.children.emplace_back(nested);
    root.children.emplace_back(makeCondition("rating", "ge", "4"));

    auto parsed = smartRulesFromJson(smartRulesToJson(root));
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->matchAll == false);
    REQUIRE(parsed->children.size() == 2);
    REQUIRE(std::holds_alternative<SmartGroup>(parsed->children[0]));
    REQUIRE(std::holds_alternative<SmartCondition>(parsed->children[1]));
}

TEST_CASE("Smart playlist JSON escapes control characters and unicode") {
    const std::string tricky = std::string("A\"B\\C\nD\x01") + "\xF0\x9F\x98\x80";
    SmartGroup g;
    g.children.emplace_back(makeCondition("title", "equals", tricky));
    auto parsed = smartRulesFromJson(smartRulesToJson(g));
    REQUIRE(parsed.has_value());
    REQUIRE(std::holds_alternative<SmartCondition>(parsed->children[0]));
    REQUIRE(std::get<SmartCondition>(parsed->children[0]).value == tricky);

    const std::string manual =
        R"({"matchAll":true,"children":[{"field":"title","op":"equals","value":"A\u00e4\uD83D\uDE00"}]})";
    auto decoded = smartRulesFromJson(manual);
    REQUIRE(decoded.has_value());
    REQUIRE(std::get<SmartCondition>(decoded->children[0]).value == "A\xC3\xA4\xF0\x9F\x98\x80");
}

TEST_CASE("Smart query keeps placeholders in tree order") {
    SmartGroup g;
    g.matchAll = true;
    g.children.emplace_back(makeCondition("duration_ms", "ge", "100000"));
    g.children.emplace_back(makeCondition("genre", "contains", "Jazz"));

    const auto q = buildSmartQuery(g);
    REQUIRE(q.binds.size() == 2);
    REQUIRE(std::holds_alternative<std::int64_t>(q.binds[0]));
    REQUIRE(std::get<std::int64_t>(q.binds[0]) == 100000);
    REQUIRE(std::holds_alternative<std::string>(q.binds[1]));
    REQUIRE(std::get<std::string>(q.binds[1]) == "Jazz");
}

TEST_CASE("Smart query rejects malformed numbers without throwing") {
    SmartGroup g;
    g.children.emplace_back(makeCondition("play_count", "ge", "viele"));
    const auto q = buildSmartQuery(g);
    REQUIRE(q.whereSql == "0");
    REQUIRE(q.binds.empty());
}

TEST_CASE("Smart query escapes LIKE metacharacters") {
    SmartGroup g;
    g.children.emplace_back(makeCondition("title", "contains", "100%_x"));
    const auto q = buildSmartQuery(g);
    REQUIRE(q.binds.size() == 1);
    REQUIRE(std::get<std::string>(q.binds[0]) == "100\\%\\_x");
}

TEST_CASE("Smart query resolves in_last_days to an absolute cutoff") {
    SmartGroup g;
    g.children.emplace_back(makeCondition("added_ms", "in_last_days", "30"));
    const auto q = buildSmartQuery(g);
    REQUIRE(q.binds.size() == 1);
    REQUIRE(std::holds_alternative<std::int64_t>(q.binds[0]));
    REQUIRE(std::get<std::int64_t>(q.binds[0]) > 0);
}

TEST_CASE("Smart query supports text ops, between and rejects unknown fields") {
    SmartGroup g;
    g.matchAll = true;
    g.children.emplace_back(makeCondition("title", "starts_with", "Blue"));
    g.children.emplace_back(makeCondition("artist", "ends_with", "Davis"));
    g.children.emplace_back(makeCondition("genre", "is_empty", ""));
    g.children.emplace_back(makeCondition("year", "between", "1950", "1960"));
    const auto q = buildSmartQuery(g);
    REQUIRE(q.whereSql.find("LIKE") != std::string::npos);
    REQUIRE(q.whereSql.find("BETWEEN") != std::string::npos);
    REQUIRE(q.binds.size() == 4);

    SmartGroup bad;
    bad.children.emplace_back(makeCondition("not_a_column", "eq", "1"));
    REQUIRE(buildSmartQuery(bad).whereSql == "0");
}

TEST_CASE("one invalid smart rule does not wipe the rest of the group") {
    SmartGroup g;
    g.matchAll = false;
    g.children.emplace_back(makeCondition("title", "contains", "Jazz"));
    g.children.emplace_back(makeCondition("year", "bogus", "2000"));
    const auto q = buildSmartQuery(g);
    REQUIRE(q.whereSql.find(" 0") != std::string::npos);
    REQUIRE(q.binds.size() == 1);
    REQUIRE(std::get<std::string>(q.binds[0]) == "Jazz");
}

TEST_CASE("escaped keys still classify groups and conditions") {
    const std::string json =
        R"({"matchAll":true,"children":[{"match\u0041ll":false,"children":[{"field":"rating","op":"ge","value":"3"}]}]})";
    const auto parsed = smartRulesFromJson(json);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->children.size() == 1);
    REQUIRE(std::holds_alternative<SmartGroup>(parsed->children[0]));
    REQUIRE(std::get<SmartGroup>(parsed->children[0]).matchAll == false);
}

TEST_CASE("smartSortColumn whitelists order-by fields") {
    REQUIRE(smartSortColumn("play_count") == "t.play_count");
    REQUIRE(smartSortColumn("title;DROP TABLE tracks") == "t.title");
    REQUIRE(smartSortColumn("") == "t.title");
}

TEST_CASE("in_last_days clamps huge values instead of overflowing") {
    SmartGroup oneDay;
    oneDay.children.emplace_back(makeCondition("last_played_ms", "in_last_days", "1"));
    SmartGroup huge;
    huge.children.emplace_back(makeCondition("last_played_ms", "in_last_days", "999999999999"));
    const auto q1 = buildSmartQuery(oneDay);
    const auto q2 = buildSmartQuery(huge);
    REQUIRE(q2.whereSql != "0");
    REQUIRE(q2.binds.size() == 1);
    // Window is clamped, so the huge query is not later than "last 1 day".
    REQUIRE(std::get<std::int64_t>(q2.binds[0]) <= std::get<std::int64_t>(q1.binds[0]));
}

TEST_CASE("Smart playlist JSON rejects NUL and replaces lone surrogates") {
    SmartGroup withNul;
    withNul.children.emplace_back(makeCondition("title", "equals", std::string("A\0B", 3)));
    REQUIRE_FALSE(smartRulesFromJson(smartRulesToJson(withNul)).has_value());

    SmartGroup plain;
    plain.children.emplace_back(makeCondition("title", "equals", "X"));
    std::string json = smartRulesToJson(plain);
    const auto pos = json.find("\"X\"");
    REQUIRE(pos != std::string::npos);
    json.replace(pos, 3, "\"\\uD800\"");
    const auto parsed = smartRulesFromJson(json);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->children.size() == 1);
    const auto& cond = std::get<SmartCondition>(parsed->children[0]);
    REQUIRE(cond.value == std::string("\xEF\xBF\xBD"));
}
