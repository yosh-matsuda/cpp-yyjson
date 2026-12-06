#include "test_schema_common.hpp"

// NOLINTBEGIN

struct ArrayWindow
{
    int id = 0;
    std::optional<int> start;
    int end = -1;
    std::optional<int> unit;
    std::vector<int> extra;
    bool operator==(const ArrayWindow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ArrayWindow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("end", yyjson::default_, yyjson::minimum(0)),
                     yyjson::field("extra", yyjson::extra_items));

struct BoundedPositions
{
    int start = 5;
    int end = 0;
    std::vector<int> extra;
};
inline int missing_end() { return -1; }
template <>
inline constexpr auto yyjson::annotations<BoundedPositions> =
    yyjson::annotate(yyjson::as_array, yyjson::min_items(2), yyjson::field("start", yyjson::default_),
                     yyjson::field("end", yyjson::default_from<missing_end>, yyjson::minimum(0)),
                     yyjson::field("extra", yyjson::extra_items));

TEST(Schema, ArraySentinelSuffix)
{
    const auto shortest = ArrayWindow{1, {}, -1, {}, {}};
    EXPECT_EQ(yyjson::write(shortest, yyjson::with_validation), "[1]");
    EXPECT_EQ(yyjson::write(shortest, yyjson::emit_defaults), "[1]");
    EXPECT_EQ(yyjson::value(shortest).write(), "[1]");
    EXPECT_EQ(yyjson::read<ArrayWindow>("[1]", yyjson::strict), shortest);
    EXPECT_EQ(yyjson::read("[1]").cast<ArrayWindow>(yyjson::strict), shortest);
    EXPECT_NO_THROW(yyjson::validate(shortest));
    const auto out = definition<ArrayWindow>(true);
    EXPECT_EQ(out["minItems"].as<int>(), 1);
    EXPECT_FALSE(out["prefixItems"][2].contains("default"));
    EXPECT_EQ(out["prefixItems"][2]["minimum"].as<int>(), 0);

    const auto interior = ArrayWindow{1, 4, -1, 7, {}};
    EXPECT_EQ(yyjson::write(interior), "[1,4,-1,7]");
    EXPECT_EQ(yyjson::value(interior).write(), "[1,4,-1,7]");
    EXPECT_THROW((void)yyjson::read<ArrayWindow>("[1,4,-1,7]"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::write(interior, yyjson::with_validation), yyjson::bad_cast);
    try
    {
        yyjson::validate(interior);
        FAIL() << "expected an invalid interior sentinel";
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/2");
    }
    EXPECT_THROW((void)yyjson::write(ArrayWindow{1, {}, 9, {}, {}}), yyjson::write_error);
    EXPECT_THROW((void)yyjson::write(ArrayWindow{1, 4, -1, {}, {7}}), yyjson::write_error);
    EXPECT_EQ(yyjson::write(ArrayWindow{1, 4, 9, {}, {}}, yyjson::with_validation), "[1,4,9]");
}

TEST(Schema, ArraySuffixCounts)
{
    const auto short_row = BoundedPositions{5, -1, {}};
    EXPECT_EQ(yyjson::write(short_row), "[5]");
    EXPECT_THROW(yyjson::validate(short_row), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::write(short_row, yyjson::with_validation), yyjson::bad_cast);
    EXPECT_EQ(definition<BoundedPositions>(true)["minItems"].as<int>(), 2);
    EXPECT_EQ(yyjson::write(BoundedPositions{5, -1, {7}}), "[5,-1,7]");
    EXPECT_THROW(yyjson::validate(BoundedPositions{5, -1, {7}}), yyjson::bad_cast);
    EXPECT_EQ(yyjson::write(BoundedPositions{5, 0, {7}}, yyjson::with_validation), "[5,0,7]");
}

struct NanPosition
{
    double value = std::numeric_limits<double>::quiet_NaN();
};
template <>
inline constexpr auto yyjson::annotations<NanPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("value", yyjson::default_));

TEST(Schema, NonReflexiveArrayDefault)
{
    EXPECT_THROW((void)yyjson::write(NanPosition{}), yyjson::write_error);
    EXPECT_EQ(yyjson::write(NanPosition{}, yyjson::WriteFlag::InfAndNanAsNull), "[null]");
    EXPECT_EQ(yyjson::write(NanPosition{3.5}, yyjson::with_validation), "[3.5]");
    const auto out = definition<NanPosition>(true);
    ASSERT_TRUE(out.contains("minItems"));
    EXPECT_EQ(out["minItems"].as<int>(), 1);
    EXPECT_FALSE(out["prefixItems"][0].contains("default"));
}

TEST(Schema, ArrayStructs)
{
    using namespace schema_test::arrays;
    check<Rule>({"[]", "[2]", R"([2,"always"])", R"([2,"always",3])", R"([2,"always",3,4])", "[-1]", "[2,null]",
                 R"([2,"always",null])", R"([2,1])", R"({"level":2})", "null", R"(["2"])"});
    check<Series>(
        {R"(["cpu"])", R"(["cpu",0.5,0.75])", R"(["cpu",0.5,-1])", R"(["cpu",null])", "[]", "[1]", R"(["cpu","x"])"});
    check<schema_test::arrays::Node>(
        {R"(["a"])", R"(["a",["b"],["c",["d"]]])", R"(["a",["b",1]])", R"(["a","b"])", "[]", R"(["a",[]])"});
    check<Banner>({R"(["kk","a"])", R"(["kk"])", R"(["kk",null])", R"(["kk","a","b","c"])", R"(["kk","a",1])", "[]"});
    check<Ranks>({"[0]", "[0,1]", "[1,2,1]", "[1,1]", "[1,2,3]", "[]", "[1,2,null]"});
    check<Sealed>({"[]", "[1]", "[1,2]", "[1,2,3]", "[1,null]", "[null]"});
    check<NullableAt>({"[1]", "[1,null]", "[1,null,null]", "[1,null,null,null]", "[1,2,3,4]", "[null]", "[1,2,3,4,5]"});
    check<SkippedAt>({"[1]", "[1,2]", "[1,2,3]", "[1,null]", "[]"});
    check<LateRequired>({"[]", "[5]", "[5,6]", "[5,6,7]", "[null,6]"});
    // `contains` checks each element as the JSON number that the float reads
    check<Above>({"[0.1]", "[0.05]", "[0.05,0.1]", "[0.05,0.07]", "[]"});
    check<RuleHolder>(
        {R"({"rule":[1,"a"]})", R"({"rule":[1]})", R"({"rule":[1,"a",2]})", "{}", R"({"rule":[-1,"a"]})"});
    EXPECT_EQ(schema<Rule>(),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"schema_test.arrays.Rule":)"
              R"({"type":"array","prefixItems":[{"type":"integer","minimum":0,"maximum":2147483647,"default":0},)"
              R"({"type":"string"},{"type":"integer","minimum":-2147483648,"maximum":2147483647}],"minItems":1}},)"
              R"("$ref":"#/$defs/schema_test.arrays.Rule"})");
    // a read that rejects the elements after the fields
    EXPECT_FALSE(definition_with<Rule>(yyjson::reject_unknown_keys)["items"].as<bool>());
    EXPECT_FALSE(definition<Rule>(true).contains("items"));
    EXPECT_FALSE(definition<Sealed>(true)["items"].as<bool>());
    // an optional may be left out at the end, but a null of `nullable` or of a pointer is written
    EXPECT_EQ(definition<NullableAt>(true)["minItems"].as<int>(), 3);
    EXPECT_EQ(definition<NullableAt>(false)["minItems"].as<int>(), 3);
    EXPECT_EQ(definition<LateRequired>(false)["minItems"].as<int>(), 2);
    EXPECT_EQ(definition<LateRequired>(true)["minItems"].as<int>(), 2);
    EXPECT_EQ(definition<SkippedAt>(false)["prefixItems"].size(), 2U);
    // a range of a capacity after the positions bounds the array, and a smaller `max_items` wins
    check<CappedRest>({"[1]", "[1,2]", "[1,2,3,4]", "[1,2,3,4,5]", "[1,null,3]"});
    check<CappedShort>({"[1]", "[1,2]", "[1,2,3]", "[1,2,3,4]"});
    for (const auto writing : {false, true})
    {
        EXPECT_EQ(definition<CappedRest>(writing)["maxItems"].as<int>(), 4);
        EXPECT_EQ(definition<CappedShort>(writing)["maxItems"].as<int>(), 2);
    }
    auto written = CappedRest{1, 2, {}};
    written.rest.push_back(3);
    written.rest.push_back(4);
    EXPECT_EQ(yyjson::write(written), "[1,2,3,4]");
    EXPECT_TRUE(compile(checked_schema(yyjson::json_schema<CappedRest>(yyjson::write_direction)))
                    .is_valid(json::parse(std::string(yyjson::write(written)))));
}

// NOLINTEND
