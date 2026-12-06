#include "test_constraints_common.hpp"

// NOLINTBEGIN

// yyjson::min_properties and yyjson::max_properties in the conditions count the keys of the object
struct ConditionCounted
{
    std::optional<std::string> kind;
    std::optional<int> a;
};
template <>
inline constexpr auto yyjson::annotations<ConditionCounted> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("pair"))),
                         yyjson::then(yyjson::min_properties(3)), yyjson::else_(yyjson::max_properties(2))),
    yyjson::if_then_else(yyjson::if_(yyjson::min_properties(2), yyjson::max_properties(2)),
                         yyjson::then(yyjson::required("a"))),
    yyjson::not_(yyjson::min_properties(5)));
// the internal tag of an alternative is a key of its object
struct CountedAlternative
{
    std::optional<int> a;
    std::optional<int> b;
};
template <>
inline constexpr auto yyjson::annotations<CountedAlternative> =
    yyjson::annotate(yyjson::if_then_else(yyjson::if_(yyjson::min_properties(2)), yyjson::then(yyjson::required("b"))));
using CountedAlternatives = std::variant<CountedAlternative, ConditionPoint>;
template <>
inline constexpr auto yyjson::annotations<CountedAlternatives> =
    yyjson::annotate(yyjson::internal_tag("type", {"c", "p"}));
// yyjson::property_names in a condition
struct ConditionNamed
{
    std::optional<std::string> kind;
};
template <>
inline constexpr auto yyjson::annotations<ConditionNamed> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("short"))),
                         yyjson::then(yyjson::property_names(yyjson::max_length(4)))));

// yyjson::one_of and yyjson::any_of of yyjson::required("key", ...) in the conditions require the keys of groups
struct ConditionGrouped
{
    std::optional<std::string> kind;
    std::optional<int> a;
    std::optional<int> b;
    std::optional<int> c;
};
template <>
inline constexpr auto yyjson::annotations<ConditionGrouped> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("pair"))),
    yyjson::then(yyjson::property("c", yyjson::maximum(9)),
                 yyjson::one_of(yyjson::required("a"), yyjson::required("b"))),
    yyjson::else_(yyjson::any_of(yyjson::required("a", "c"), yyjson::required("b")), yyjson::max_properties(2))));
// the internal tag of an alternative is not a member of a group
struct GroupedAlternative
{
    std::optional<int> a;
    std::optional<int> b;
};
template <>
inline constexpr auto yyjson::annotations<GroupedAlternative> =
    yyjson::annotate(yyjson::if_then_else(yyjson::if_(yyjson::min_properties(2)),
                                          yyjson::then(yyjson::any_of(yyjson::required("a"), yyjson::required("b")))));
using GroupedAlternatives = std::variant<GroupedAlternative, ConditionPoint>;
template <>
inline constexpr auto yyjson::annotations<GroupedAlternatives> =
    yyjson::annotate(yyjson::internal_tag("type", {"g", "p"}));

TEST(Constraints, StructConditionsOfValues)
{
    expect_conditions<TypeTested>(R"({})", "");
    expect_conditions<TypeTested>(
        R"({"auto":{}})",
        R"(the required key "name" is missing; reading the key "name" of TypeTested, which yyjson::if_then_else requires)");
    expect_conditions<TypeTested>(R"({"auto":{},"name":"a"})", "");
    expect_conditions<TypeTested>(R"({"auto":[]})", "");
    expect_conditions<TypeTested>(
        R"({"kind":null})", "the value satisfies the subschema of not; reading TypeTested in yyjson::not_", "", false);
    expect_conditions<TypeTested>(R"({"kind":1})", "");
    expect_conditions<TypeTested>(
        R"({"point":{"x":1}})",
        R"(the required key "label" is missing; reading the key "label" of TypeTested, which yyjson::if_then_else requires)");
    expect_conditions<TypeTested>(R"({"point":{"x":1,"y":2},"label":"l"})", "");
    expect_conditions<TypeTested>(R"({"point":"a"})", "");

    expect_conditions<AlignedConditions>(R"({"xs":[1],"ys":[],"rows":[]})", "");
    expect_conditions<AlignedConditions>(
        R"({"xs":[1,2],"ys":[],"rows":[]})",
        R"(the required key "kind" is missing; reading the key "kind" of AlignedConditions, which yyjson::if_then_else requires)");
    expect_conditions<AlignedConditions>(R"({"xs":[1,2,3],"kind":"few","ys":[],"rows":[]})", "");
    expect_conditions<AlignedConditions>(R"({"xs":[1,2,3,4],"ys":[],"rows":[]})", "");
    expect_conditions<AlignedConditions>(
        R"({"xs":[1,2,3,4],"kind":"few","ys":[],"rows":[]})",
        "the value satisfies the subschema of not; reading AlignedConditions in yyjson::not_");
    expect_conditions<AlignedConditions>(
        R"({"xs":[1,2],"kind":"many","ys":[],"rows":[]})",
        R"(the value satisfies if and not then at /kind; reading the key "kind" of AlignedConditions)", "/kind");

    expect_conditions<PrefixConditions>(R"({"v":[],"w":[],"t":[0,""]})", "");
    expect_conditions<PrefixConditions>(
        R"({"v":[],"w":[],"t":[0,""],"d":["a"]})",
        R"(the required key "n" is missing; reading the key "n" of PrefixConditions, which yyjson::if_then_else requires)");
    expect_conditions<PrefixConditions>(
        R"({"v":[],"w":[],"t":[0,""],"d":[]})",
        R"(the required key "n" is missing; reading the key "n" of PrefixConditions, which yyjson::if_then_else requires)");
    expect_conditions<PrefixConditions>(R"({"v":[],"w":[],"t":[0,""],"d":["b"]})", "");
    expect_conditions<PrefixConditions>(R"({"v":[],"w":[],"t":[0,""],"d":["a"],"n":1})", "");
}

TEST(Constraints, ClosedConditions)
{
    // `then` is true when the key "kind" satisfies yyjson::if_
    const auto shape = [&](std::string_view json, std::string_view key = "", bool then = true) {
        const auto failure = then ? "if and not then" : "neither if nor else";
        expect_conditions<ConditionClosed>(
            json,
            key.empty() ? ""
                        : std::format("the value satisfies {} at /{}; reading ConditionClosed in yyjson::if_then_else",
                                      failure, key),
            key.empty() ? "" : "/" + std::string(key));
    };
    shape(R"({"kind":"circle","r":1})");
    shape(R"({"r":1,"kind":"circle"})");
    shape(R"({})");
    shape(R"({"kind":"square","w":1})");
    shape(R"({"kind":"circle","r":1,"w":2})", "w");
    shape(R"({"w":2,"kind":"circle","r":1})", "w");
    shape(R"({"kind":"circle","r":1,"x":1})", "x");
    shape(R"({"kind":"square","r":1})", "r", false);
    shape(R"({"x":1})", "x", false);
    // in a subschema, the keys come before the values
    shape(R"({"kind":"circle","r":-1,"w":2})", "w");

    expect_conditions<ClosedTagged>(R"({"kind":"i","data":1,"n":1})", "");
    expect_conditions<ClosedTagged>(R"({"n":1,"data":"a","kind":"s"})", "");
    expect_conditions<ClosedTagged>(
        R"({"kind":"i","data":1,"n":1,"z":0})",
        "the value satisfies if and not then at /z; reading ClosedTagged in yyjson::if_then_else", "/z");
    expect_conditions<ClosedTagged>(R"({"kind":"i","data":1,"z":0})", "");

    expect_conditions<ClosedAlternatives>(R"({"type":"c","a":1})", "");
    expect_conditions<ClosedAlternatives>(R"({"a":1,"type":"c"})", "");
    expect_conditions<ClosedAlternatives>(
        R"({"type":"c","a":1,"b":2})",
        "the value satisfies if and not then at /b; reading ClosedAlternative in yyjson::if_then_else", "/b");

    // merge_into checks the keys of the object after the merge
    auto merged = ConditionClosed{"circle", 1.0, {}};
    yyjson::merge_into(R"({"kind":"circle","r":2})", merged);
    EXPECT_EQ(merged.r, 2.0);
    // the key "kind" stays, so yyjson::then applies
    yyjson::merge_into(R"({"r":3})", merged);
    EXPECT_EQ(merged.r, 3.0);
    EXPECT_EQ(bad_cast_of([&] { yyjson::merge_into(R"({"w":1})", merged); }).path(), "/w");
    // without the key "kind", yyjson::else_ applies, and rejects the key "r" that the merged object keeps
    auto e = bad_cast_of([&] { yyjson::merge_into(R"({"kind":null})", merged); });
    expect_text(message_of(e),
                "the value satisfies neither if nor else at /r; reading ConditionClosed in yyjson::if_then_else");
    EXPECT_EQ(e.path(), "/r");
    merged = ConditionClosed{"circle", 1.0, {}};
    e = bad_cast_of([&] { yyjson::merge_into(R"({"kind":"circle","r":1,"w":1})", merged); });
    EXPECT_EQ(e.path(), "/w");
}

TEST(Constraints, CountedConditions)
{
    expect_conditions<ConditionCounted>(R"({})", "");
    expect_conditions<ConditionCounted>(R"({"kind":"pair","a":1,"x":2})", "");
    expect_conditions<ConditionCounted>(R"({"x":2,"kind":"pair","a":1,"y":3})", "");
    expect_conditions<ConditionCounted>(R"({"kind":"one"})", "");
    expect_conditions<ConditionCounted>(
        R"({"kind":"pair","a":1})",
        "the value satisfies if and not then; reading ConditionCounted in yyjson::if_then_else");
    expect_conditions<ConditionCounted>(
        R"({"kind":"one","a":1,"x":2})",
        "the value satisfies neither if nor else; reading ConditionCounted in yyjson::if_then_else");
    // the keys of no field count too
    expect_conditions<ConditionCounted>(
        R"({"x":1,"y":2,"z":3})",
        "the value satisfies neither if nor else; reading ConditionCounted in yyjson::if_then_else");
    expect_conditions<ConditionCounted>(R"({"a":1,"x":2})", "");
    expect_conditions<ConditionCounted>(
        R"({"kind":"one","x":2})",
        R"(the required key "a" is missing; reading the key "a" of ConditionCounted, which yyjson::if_then_else requires)");
    expect_conditions<ConditionCounted>(
        R"({"kind":"pair","a":1,"x":2,"y":3,"z":4})",
        "the value satisfies the subschema of not; reading ConditionCounted in yyjson::not_");
    // a null is a key of the object that a read counts, and no key of a patch
    expect_conditions<ConditionCounted>(
        R"({"kind":"one","a":null,"x":2})",
        "the value satisfies neither if nor else; reading ConditionCounted in yyjson::if_then_else", "", false);
    auto merged = ConditionCounted{};
    yyjson::merge_into(R"({"kind":"one","a":null})", merged);
    EXPECT_EQ(merged.kind, "one");

    expect_conditions<CountedAlternatives>(R"({"type":"c","b":1})", "");
    expect_conditions<CountedAlternatives>(R"({"type":"c"})", "");
    expect_conditions<CountedAlternatives>(
        R"({"type":"c","a":1})",
        R"(the required key "b" is missing; reading the key "b" of CountedAlternative, which yyjson::if_then_else requires)");
    EXPECT_NO_THROW((void)yyjson::read<CountedAlternative>(R"({"a":1})"));

    expect_conditions<ConditionNamed>(R"({"kind":"short","a":1})", "");
    expect_conditions<ConditionNamed>(R"({"kind":"long","alpha":1})", "");
    expect_conditions<ConditionNamed>(R"({"kind":"short","alpha":1})",
                                      "the value satisfies if and not then at /alpha; reading a key of ConditionNamed "
                                      "in yyjson::property_names of yyjson::if_then_else",
                                      "/alpha");
}

TEST(Constraints, GroupedConditions)
{
    // in the order of the fields, and out of it
    expect_conditions<ConditionGrouped>(R"({"kind":"pair","a":1})", "");
    expect_conditions<ConditionGrouped>(R"({"b":1,"kind":"pair"})", "");
    expect_conditions<ConditionGrouped>(
        R"({"kind":"pair","a":1,"b":2})",
        R"(the value satisfies if and not then; reading ConditionGrouped with all the keys of more than one of ["a"], ["b"])");
    expect_conditions<ConditionGrouped>(
        R"({"kind":"pair","c":1})",
        R"(the value satisfies if and not then; reading ConditionGrouped without all the keys of one of ["a"], ["b"])");
    // the values of the fields come first
    expect_conditions<ConditionGrouped>(
        R"({"kind":"pair","c":10})",
        R"(the value satisfies if and not then at /c; reading the key "c" of ConditionGrouped)", "/c");
    expect_conditions<ConditionGrouped>(R"({"a":1,"c":2})", "");
    expect_conditions<ConditionGrouped>(R"({"c":2,"b":1})", "");
    expect_conditions<ConditionGrouped>(
        R"({"a":1})",
        R"(the value satisfies neither if nor else; reading ConditionGrouped without all the keys of one of ["a", "c"], ["b"])");
    expect_conditions<ConditionGrouped>(
        R"({})",
        R"(the value satisfies neither if nor else; reading ConditionGrouped without all the keys of one of ["a", "c"], ["b"])");
    // the number of the keys comes before the groups
    expect_conditions<ConditionGrouped>(
        R"({"kind":"one","x":1,"y":2})",
        "the value satisfies neither if nor else; reading ConditionGrouped in yyjson::if_then_else");
    expect_conditions<ConditionGrouped>(
        R"({"kind":"one","x":1})",
        R"(the value satisfies neither if nor else; reading ConditionGrouped without all the keys of one of ["a", "c"], ["b"])");
    expect_conditions<ConditionGrouped>(
        R"({"kind":"one","b":1,"y":2})",
        "the value satisfies neither if nor else; reading ConditionGrouped in yyjson::if_then_else");

    expect_conditions<GroupedAlternatives>(R"({"type":"g"})", "");
    expect_conditions<GroupedAlternatives>(R"({"type":"g","b":1})", "");
    expect_conditions<GroupedAlternatives>(R"({"a":1,"type":"g","b":1})", "");
}

TEST(Constraints, ObjectKeywordsAtPositions)
{
    const auto value = [](std::string_view key) {
        return R"(the value of the key ")" + std::string(key) + R"(" of Positions )";
    };
    expect_conditions<Positions>(
        R"({"field":{"a":1},"list":[{"a":1},{}],"map":{"k":{"a":1}},"alternative":{"type":"p","a":1},)"
        R"("groups":{"a":1},"conditional":{"a":1}})",
        "");
    expect_conditions<Positions>(
        R"({"field":{}})",
        R"(the object has fewer properties than the minimum 1 at /field; reading the key "field" of Positions)",
        "/field");
    expect_conditions<Positions>(
        R"({"field":{"b":1}})",
        R"(the object has a key that additionalProperties does not allow at /field; reading the key "field" of Positions)",
        "/field");
    expect_conditions<Positions>(
        R"({"field":{"a":1,"z":1}})",
        R"(the object has a key that additionalProperties does not allow at /field; reading the key "field" of Positions)",
        "/field");
    // the empty key is not a tag
    expect_conditions<Positions>(
        R"({"field":{"a":1,"":1}})",
        R"(the object has a key that additionalProperties does not allow at /field; reading the key "field" of Positions)",
        "/field");
    expect_conditions<Positions>(
        R"({"field":{"a":9}})",
        R"(the object does not satisfy properties at /field; reading the key "field" of Positions)", "/field");
    // a null in a field that cannot hold null is no key
    expect_conditions<Positions>(
        R"({"field":{"a":null,"b":null}})",
        R"(the object has a key that additionalProperties does not allow at /field; reading the key "field" of Positions)",
        "/field");

    expect_conditions<Positions>(
        R"({"list":[{"a":1},{"a":1,"b":2}]})",
        R"(the object has more properties than the maximum 1 at /list/1; reading an element of the value at the key "list" of Positions)",
        "/list/1");
    expect_conditions<Positions>(
        R"({"list":[{"zz":1}]})",
        R"(the object has a key that does not satisfy propertyNames at /list/0; reading an element of the value at the key "list" of Positions)",
        "/list/0");
    expect_conditions<Positions>(
        R"({"map":{"k":{"a":1,"b":2}}})",
        R"(the value satisfies the subschema of not at /map/k; reading an element of the value at the key "map" of Positions)",
        "/map/k");

    // the internal tag is a key that the alternative has
    expect_conditions<Positions>(
        R"({"alternative":{"type":"o","x":1}})",
        R"(the object has a key that additionalProperties does not allow at /alternative; reading the key "alternative" of Positions)",
        "/alternative");
    expect_conditions<Positions>(
        R"({"alternative":{"a":-1,"type":"p"}})",
        R"(the object does not satisfy properties at /alternative; reading the key "alternative" of Positions)",
        "/alternative");
    expect_conditions<Positions>(R"({"alternative":{"type":"o","a":2}})", "");

    expect_conditions<Positions>(R"({"groups":{"b":1}})", "");
    expect_conditions<Positions>(
        R"({"groups":{"a":1,"b":1}})",
        R"(the object has all the keys that more than one subschema of oneOf requires at /groups; reading the key "groups" of Positions)",
        "/groups");
    expect_conditions<Positions>(
        R"({"groups":{}})",
        R"(the object does not have all the keys that one subschema of oneOf requires at /groups; reading the key "groups" of Positions)",
        "/groups");
    expect_conditions<Positions>(
        R"({"conditional":{"a":1,"b":1}})",
        R"(the value satisfies if and not then at /conditional; reading the key "conditional" of Positions)",
        "/conditional");
    expect_conditions<Positions>(
        R"({"conditional":{"b":1}})",
        R"(the value satisfies neither if nor else at /conditional; reading the key "conditional" of Positions)",
        "/conditional");
    expect_conditions<Positions>(R"({"conditional":{}})", "");

    // merge_into checks the keys of the patch, with the values of the merged struct
    auto merged = Positions{};
    merged.field = Positioned{1, {}};
    yyjson::merge_into(R"({"field":{"a":2}})", merged);
    EXPECT_EQ(merged.field->a, 2);
    const auto e = bad_cast_of([&] { yyjson::merge_into(R"({"field":{"b":1}})", merged); });
    EXPECT_EQ(
        message_of(e),
        R"(the object has a key that additionalProperties does not allow at /field; reading the key "field" of Positions)")
        << e.what();
    // a merge that throws leaves the value unspecified
    merged = Positions{};
    merged.groups = Positioned{1, {}};
    yyjson::merge_into(R"({"groups":{"a":null,"b":1}})", merged);
    EXPECT_EQ(merged.groups->b, 1);
}

// NOLINTEND
