#include "test_constraints_common.hpp"

// NOLINTBEGIN

// yyjson::field in a subschema of a value of the DOM names a key of the object, and passes a value of another kind
struct DomConditions
{
    yyjson::value v;
    std::optional<yyjson::object> o;
    std::vector<yyjson::value> e;
    std::optional<std::map<std::string, yyjson::value>> m;
};
template <>
inline constexpr auto yyjson::annotations<DomConditions> = yyjson::annotate(
    yyjson::field("m", yyjson::additional_properties(yyjson::required("id"))),
    yyjson::field("v", yyjson::not_(yyjson::required("bad"))),
    // an absent key satisfies yyjson::field, so that yyjson::if_ tests it with yyjson::required
    yyjson::field(
        "o", yyjson::if_then_else(yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("x"))),
                                  yyjson::then(yyjson::required("x"), yyjson::property("x", yyjson::minimum(1))))),
    yyjson::field("e", yyjson::items(yyjson::required("id"), yyjson::property("id", yyjson::minimum(0)))));

// the keywords on a value of several JSON kinds, each of which constrains only the values of its kind
enum class MultiShade
{
    light,
    dark
};
struct MultiKind
{
    yyjson::value v;
    std::variant<std::monostate, int, std::string> w;
    std::variant<MultiShade, int> s;
    yyjson::value list;
    std::vector<yyjson::value> elements;
    std::variant<std::vector<int>, std::map<std::string, int>, bool> c;
    std::variant<double, std::string> u;
};
template <>
inline constexpr auto yyjson::annotations<MultiKind> = yyjson::annotate(
    yyjson::field("v", yyjson::enum_(1, "x", nullptr), yyjson::max_length(3)),
    yyjson::field("w", yyjson::minimum(0), yyjson::max_length(2)), yyjson::field("s", yyjson::enum_("dark", 3)),
    yyjson::field("list", yyjson::min_items(2), yyjson::pattern("^a"), yyjson::max_properties(1),
                  yyjson::items(yyjson::minimum(0))),
    yyjson::field("elements", yyjson::items(yyjson::exclusive_maximum(2), yyjson::min_length(1))),
    yyjson::field("c", yyjson::max_items(1), yyjson::min_properties(1)),
    yyjson::field("u", yyjson::not_(yyjson::const_(1)), yyjson::enum_(1, 2.5, "a")));
// the keywords of arrays on a struct read as an array count and check the elements of the JSON array
struct MultiKindPair
{
    int a;
    std::optional<int> b;
    std::vector<int> rest;
    bool operator==(const MultiKindPair&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<MultiKindPair> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
struct MultiKindWritten
{
    std::variant<MultiKindPair, std::string> p;
    MultiKindPair q;
    bool operator==(const MultiKindWritten&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<MultiKindWritten> =
    yyjson::annotate(yyjson::field("p", yyjson::min_items(2), yyjson::max_items(3)),
                     yyjson::field("q", yyjson::max_items(2), yyjson::contains(yyjson::minimum(5))));

TEST(Constraints, DomConditions)
{
    expect_conditions<DomConditions>(R"({"v":{},"e":[]})", "");
    expect_conditions<DomConditions>(R"({"v":{"good":1},"e":[]})", "");
    expect_conditions<DomConditions>(
        R"({"v":{"bad":null},"e":[]})",
        R"(the value satisfies the subschema of not at /v; reading the key "v" of DomConditions)", "/v");
    // a value that is not an object has every key that yyjson::required names, as in JSON Schema
    expect_conditions<DomConditions>(
        R"({"v":1,"e":[]})", R"(the value satisfies the subschema of not at /v; reading the key "v" of DomConditions)",
        "/v");
    expect_conditions<DomConditions>(R"({"v":{},"o":{},"e":[]})", "");
    expect_conditions<DomConditions>(R"({"v":{},"o":{"kind":"y"},"e":[]})", "");
    expect_conditions<DomConditions>(R"({"v":{},"o":{"kind":"x","x":1},"e":[]})", "");
    expect_conditions<DomConditions>(
        R"({"v":{},"o":{"kind":"x"},"e":[]})",
        R"(the value satisfies if and not then at /o; reading the key "o" of DomConditions)", "/o");
    expect_conditions<DomConditions>(
        R"({"v":{},"o":{"kind":"x","x":0},"e":[]})",
        R"(the value satisfies if and not then at /o; reading the key "o" of DomConditions)", "/o");
    expect_conditions<DomConditions>(R"({"v":{},"o":{"kind":"x","x":"1"},"e":[]})", "");
    expect_conditions<DomConditions>(R"({"v":{},"e":[{"id":0},1,"a",null,[]]})", "");
    expect_conditions<DomConditions>(
        R"({"v":{},"e":[{"id":0},{}]})",
        R"(the object does not satisfy properties at /e/1; reading an element of the value at the key "e" of DomConditions)",
        "/e/1");
    expect_conditions<DomConditions>(
        R"({"v":{},"e":[{"id":-1}]})",
        R"(the object does not satisfy properties at /e/0; reading an element of the value at the key "e" of DomConditions)",
        "/e/0");
    expect_conditions<DomConditions>(R"({"v":{},"e":[],"m":{"a":{"id":1},"b":2}})", "");
    expect_conditions<DomConditions>(
        R"({"v":{},"e":[],"m":{"a":{"id":1},"b":{}}})",
        R"(the object does not satisfy properties at /m/b; reading an element of the value at the key "m" of DomConditions)",
        "/m/b");
}

TEST(Constraints, MultiKindValues)
{
    // the members of a valid object that `members` does not give
    const auto json = [](std::string_view members) {
        auto text = std::string("{") + std::string(members);
        for (const auto& [key, value] : {std::pair{"v", "1"},
                                         {"w", "1"},
                                         {"s", "\"dark\""},
                                         {"list", "[0,1]"},
                                         {"elements", "[]"},
                                         {"c", "true"},
                                         {"u", "\"a\""}})
            if (text.find(std::format(R"("{}":)", key)) == std::string::npos)
                text += std::format(R"({}"{}":{})", text.size() == 1 ? "" : ",", key, value);
        return text + "}";
    };
    for (const auto members :
         {R"("v":1.0,"w":null)", R"("v":"x","w":"ab")", R"("v":null)", R"("s":3,"list":"abc")", R"("list":{"k":1})",
          R"("list":[1,2],"w":5)", R"("list":true)", R"("elements":[1,"a",null,{},[]])", R"("c":[1])", R"("c":{"k":1})",
          R"("c":false)", R"("u":2.5)"})
        expect_conditions<MultiKind>(json(members), "");
    // the listed values on the variants compare JSON values
    static_assert(yyjson::detail::compares_json_values<MultiKind>);
    expect_conditions<MultiKind>(
        json(R"("v":2)"), R"(the value is not one of 1, "x", null at /v; reading the key "v" of MultiKind)", "/v");
    expect_conditions<MultiKind>(
        json(R"("v":[])"), R"(the value is not one of 1, "x", null at /v; reading the key "v" of MultiKind)", "/v");
    expect_conditions<MultiKind>(
        json(R"("w":-1)"), R"(the number is less than the minimum 0 at /w; reading the key "w" of MultiKind)", "/w");
    expect_conditions<MultiKind>(
        json(R"("w":"abc")"),
        R"(the string is longer than the maximum length 2 at /w; reading the key "w" of MultiKind)", "/w");
    expect_conditions<MultiKind>(json(R"("s":"light")"),
                                 R"(the value is not one of "dark", 3 at /s; reading the key "s" of MultiKind)", "/s");
    expect_conditions<MultiKind>(json(R"("s":4)"),
                                 R"(the value is not one of "dark", 3 at /s; reading the key "s" of MultiKind)", "/s");
    expect_conditions<MultiKind>(
        json(R"("list":[1])"),
        R"(the array has fewer items than the minimum 2 at /list; reading the key "list" of MultiKind)", "/list");
    expect_conditions<MultiKind>(
        json(R"("list":"b")"),
        R"(the string does not match the pattern "^a" at /list; reading the key "list" of MultiKind)", "/list");
    expect_conditions<MultiKind>(
        json(R"("list":{"a":1,"b":2})"),
        R"(the object has more properties than the maximum 1 at /list; reading the key "list" of MultiKind)", "/list");
    expect_conditions<MultiKind>(
        json(R"("list":[0,-1])"),
        R"(the number is less than the minimum 0 at /list/1; reading an element of the value at the key "list" of MultiKind)",
        "/list/1");
    expect_conditions<MultiKind>(
        json(R"("elements":[1,2])"),
        R"(the number is not less than the exclusive maximum 2 at /elements/1; reading an element of the value at the key "elements" of MultiKind)",
        "/elements/1");
    expect_conditions<MultiKind>(
        json(R"("elements":[""])"),
        R"(the string is shorter than the minimum length 1 at /elements/0; reading an element of the value at the key "elements" of MultiKind)",
        "/elements/0");
    expect_conditions<MultiKind>(
        json(R"("c":[1,2])"), R"(the array has more items than the maximum 1 at /c; reading the key "c" of MultiKind)",
        "/c");
    expect_conditions<MultiKind>(
        json(R"("c":{})"),
        R"(the object has fewer properties than the minimum 1 at /c; reading the key "c" of MultiKind)", "/c");
    expect_conditions<MultiKind>(
        json(R"("u":1)"), R"(the value satisfies the subschema of not at /u; reading the key "u" of MultiKind)", "/u");
    expect_conditions<MultiKind>(
        json(R"("u":2)"), R"(the value is not one of 1, 2.5, "a" at /u; reading the key "u" of MultiKind)", "/u");
    expect_conditions<MultiKind>(
        json(R"("u":"b")"), R"(the value is not one of 1, 2.5, "a" at /u; reading the key "u" of MultiKind)", "/u");
}

TEST(Constraints, MultiKindWrittenForms)
{
    // the reader without a document counts the elements of the JSON array while it reads them
    expect_accepted<MultiKindWritten>(R"({"p":"x","q":[5]})", {"x", {5, {}, {}}});
    expect_accepted<MultiKindWritten>(R"({"p":[1,2],"q":[1,5]})", {MultiKindPair{1, 2, {}}, {1, 5, {}}});
    expect_accepted<MultiKindWritten>(R"({"p":[1,4,3],"q":[5,6]})", {MultiKindPair{1, 4, {3}}, {5, 6, {}}});
    // null at the position of a std::optional is an error, also in an alternative of a variant
    expect_rejected<MultiKindWritten>(R"({"p":"x","q":[5,null]})",
                                      "the value must not be null at /q/1; reading std::optional<int>", "/q/1");
    expect_rejected<MultiKindWritten>(
        R"({"p":[1,null],"q":[5]})",
        std::format(
            "no alternative accepts the value at /p; reading {}: alternative 0 (MultiKindPair) at /1: the value must "
            "not be null (reading std::optional<int>); alternative 1 ({}): expected a string, got an array",
            yyjson::detail::variant_name<std::variant<MultiKindPair, std::string>>(),
            yyjson::detail::type_name<std::string>()),
        "/p");
    expect_rejected<MultiKindWritten>(
        R"({"p":[1],"q":[5]})",
        R"(the array has fewer items than the minimum 2 at /p; reading the key "p" of MultiKindWritten)", "/p");
    expect_rejected<MultiKindWritten>(
        R"({"p":[1,2,3,4],"q":[5]})",
        R"(the array has more items than the maximum 3 at /p; reading the key "p" of MultiKindWritten)", "/p");
    expect_rejected<MultiKindWritten>(
        R"({"p":"x","q":[5,1,2]})",
        R"(the array has more items than the maximum 2 at /q; reading the key "q" of MultiKindWritten)", "/q");
    expect_rejected<MultiKindWritten>(
        R"({"p":"x","q":[1,2]})",
        R"(the array has no item that satisfies contains at /q; reading the key "q" of MultiKindWritten)", "/q");
}

// NOLINTEND
