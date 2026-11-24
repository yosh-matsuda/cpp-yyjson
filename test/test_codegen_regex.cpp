#include <gtest/gtest.h>
#include <cpp_yyjson.hpp>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <variant>
#include <vector>
#include "ecma_regex.hpp"

namespace
{
    namespace ecma = cpp_yyjson_codegen::detail::ecma;
    using ecma::result;

    struct regex_case
    {
        std::string pattern;
        std::string input;
        std::variant<bool, std::string> node;
        std::string expect;
    };

    struct regex_table
    {
        std::string node;
        std::vector<regex_case> cases;
    };

    std::string name(result r)
    {
        switch (r)
        {
            case result::match:
                return "match";
            case result::no_match:
                return "no_match";
            case result::unknown:
                return "unknown";
            default:
                return "invalid";
        }
    }

    regex_table load_table()
    {
        std::ifstream file(CPPYYJSON_TEST_REGEX_CASES, std::ios::binary);
        std::stringstream text;
        text << file.rdbuf();
        return yyjson::read<regex_table>(text.str());
    }

    // the result of the smallest limit of the work that gives an answer, and that limit
    std::pair<result, std::size_t> least_work(std::string_view pattern, std::string_view input)
    {
        for (std::size_t work = 0;; ++work)
            if (const auto r = ecma::search(pattern, input, {.work = work}); r != result::unknown) return {r, work};
    }
}  // namespace

TEST(CodegenRegex, AgreesWithNode)
{
    const auto table = load_table();
    ASSERT_FALSE(table.node.empty());
    ASSERT_GE(table.cases.size(), 400U);
    for (const auto& c : table.cases)
    {
        SCOPED_TRACE("pattern " + c.pattern + ", input " + c.input);
        EXPECT_EQ(name(ecma::search(c.pattern, c.input)), c.expect);
        if (c.expect == "match" || c.expect == "no_match")
        {
            ASSERT_TRUE(std::holds_alternative<bool>(c.node));
            EXPECT_EQ(std::get<bool>(c.node), c.expect == "match");
        }
    }
}

TEST(CodegenRegex, WorkLimit)
{
    const auto [r, work] = least_work("a*b", "aaaaaaaaaa");
    EXPECT_EQ(r, result::no_match);
    EXPECT_GT(work, 10U);
    EXPECT_EQ(ecma::search("a*b", "aaaaaaaaaa", {.work = work - 1}), result::unknown);
    EXPECT_EQ(ecma::search("a*b", "aaaaaaaaaa", {.work = work + 1}), result::no_match);

    const auto [r2, work2] = least_work("[a-c][d-f]", "xxad");
    EXPECT_EQ(r2, result::match);
    EXPECT_EQ(ecma::search("[a-c][d-f]", "xxad", {.work = work2 - 1}), result::unknown);

    // a search that visits approximately 16,000,000 states with the default limit of 1,000,000
    EXPECT_EQ(ecma::search("[a-z]{0,4000}$", std::string(4000, 'a')), result::unknown);
    EXPECT_EQ(ecma::search("^a+$", std::string(10000, 'a')), result::match);
}

TEST(CodegenRegex, StateAndDepthLimits)
{
    EXPECT_EQ(ecma::search("abc", "abc", {.states = 3}), result::match);
    EXPECT_EQ(ecma::search("abcd", "abcd", {.states = 3}), result::unknown);
    EXPECT_EQ(ecma::search("a|b", "b", {.states = 3}), result::match);
    EXPECT_EQ(ecma::search("a|b|c", "b", {.states = 3}), result::unknown);
    EXPECT_EQ(ecma::search("a{2,3}", "aa", {.states = 4}), result::match);
    EXPECT_EQ(ecma::search("a{2,4}", "aa", {.states = 5}), result::unknown);
    EXPECT_EQ(ecma::search("(a)", "a", {.depth = 1}), result::match);
    EXPECT_EQ(ecma::search("((a))", "a", {.depth = 1}), result::unknown);
    EXPECT_EQ(ecma::search("(a)(b)", "ab", {.depth = 1}), result::match);

    // the counts saturate before they multiply, and the limit stops them before the states exist
    constexpr auto top = std::numeric_limits<std::size_t>::max();
    EXPECT_EQ(ecma::search("(?:a{4294967296}){4294967296}", "a", {.states = top - 1}), result::unknown);
    EXPECT_EQ(ecma::search("a{18446744073709551615}", "a"), result::unknown);
    EXPECT_EQ(ecma::search("a{0,99999999999999999999}", "a"), result::unknown);
    EXPECT_EQ(ecma::search("a{99999999999999999999,99999999999999999999}", "a"), result::unknown);

    // the largest limits must not wrap the saturated counts
    EXPECT_EQ(ecma::search("a{1}", "a", {.states = top - 1}), result::match);
    EXPECT_EQ(ecma::search("^(?:ab)+$", "", {.states = top}), result::no_match);
    EXPECT_EQ(ecma::search("^(?:ab)+$", "abab", {.states = top}), result::match);

    // ECMA-262 compares the exact values, so a lower count of 2^64 is above an upper count of 2^64 - 1; node and
    // QuickJS accept these
    EXPECT_EQ(ecma::search("(?:){18446744073709551616,18446744073709551615}", ""), result::unknown);
    EXPECT_EQ(ecma::search("(?:a{18446744073709551616,18446744073709551615}){0}", ""), result::unknown);
    EXPECT_EQ(ecma::search("(?:a{99999999999999999999}){0}", ""), result::match);
    EXPECT_EQ(ecma::search("(?:){99999999999999999999,}", ""), result::match);
}

// node 26.13.1 gives no match for these, and QuickJS gives a match as ECMA-262 requires
TEST(CodegenRegex, AstralCodePointBeforeEnd)
{
    EXPECT_EQ(ecma::search("[^a]$", "\xF0\x9F\x98\x80"), result::match);
    EXPECT_EQ(ecma::search("[^a]$", ",\xF0\x9F\x98\x80"), result::match);
    EXPECT_EQ(ecma::search("[\\s\\S]$", "\xF0\x9F\x98\x80"), result::match);
    EXPECT_EQ(ecma::search("[^a]{1}$", "\xF0\x9F\x98\x80\xF0\x9F\x98\x80"), result::match);
}

TEST(CodegenRegex, InvalidUtf8)
{
    for (const std::string text : {"\xff", "\xc0\x80", "\xed\xa0\x80", "\xe3\x81", "\xf4\x90\x80\x80", "\x80"})
    {
        EXPECT_EQ(ecma::search(text, "a"), result::unknown);
        EXPECT_EQ(ecma::search("a", text), result::unknown);
    }
    EXPECT_EQ(ecma::search("^\xf4\x8f\xbf\xbf$", "\xf4\x8f\xbf\xbf"), result::match);
}
