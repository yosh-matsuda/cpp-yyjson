#include "test_as_array_common.hpp"

// NOLINTBEGIN

// a skipped field is no position
struct Skipping
{
    int a = 0;
    int cache = 7;
    int b = 0;
    bool operator==(const Skipping&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Skipping> =
    yyjson::annotate(yyjson::as_array, yyjson::field("cache", yyjson::skip));
// the defaults of missing positions
inline std::string make_name() { return "made"; }
struct Defaulted
{
    int a = 0;
    int b = 5;
    std::optional<std::string> s;
    bool operator==(const Defaulted&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Defaulted> = yyjson::annotate(
    yyjson::as_array, yyjson::field("b", yyjson::default_), yyjson::field("s", yyjson::default_from<make_name>));
// the read policies of the struct itself
struct OwnPolicies
{
    int a = 0;
    int b = 0;
    bool operator==(const OwnPolicies&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<OwnPolicies> =
    yyjson::annotate(yyjson::as_array, yyjson::reject_unknown_keys, yyjson::reject_missing_keys);
// fields that own their values, and nested structs
struct Owning
{
    yyjson::nullable<int> n;
    std::unique_ptr<Point> p;
    yyjson::indirect<Point> i;
    std::optional<Point> o;
    bool operator==(const Owning& other) const
    {
        return n == other.n && ((p == nullptr && other.p == nullptr) || (p && other.p && *p == *other.p)) &&
               *i == *other.i && o == other.o;
    }
};
template <>
inline constexpr auto yyjson::annotations<Owning> = yyjson::annotate(yyjson::as_array);
// a struct of VISITABLE_STRUCT
struct VisitablePoint
{
    int x = 0;
    std::string label;
    std::vector<int> rest;
    bool operator==(const VisitablePoint&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<VisitablePoint> =
    yyjson::annotate(yyjson::as_array, yyjson::field("x", yyjson::maximum(9)),
                     yyjson::field("rest", yyjson::extra_items), yyjson::max_items(4));
VISITABLE_STRUCT(VisitablePoint, x, label, rest);
// a VISITABLE_STRUCT whose order differs from the order of the declarations, and one that is not an aggregate
struct Reordered
{
    int a = 0;
    std::string b;
    int c = 0;
    bool operator==(const Reordered&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Reordered> =
    yyjson::annotate(yyjson::as_array, yyjson::field("c", yyjson::minimum(5)));
VISITABLE_STRUCT(Reordered, b, a, c);
// a std::optional before a position that the write always writes, which no array can leave out
struct EarlyOptional
{
    std::optional<int> a;
    yyjson::nullable<int> b;
};
template <>
inline constexpr auto yyjson::annotations<EarlyOptional> = yyjson::annotate(yyjson::as_array);
struct NoValue
{
    NoValue(int, int) {}
};
struct ArrayUnconvertible
{
    int a;
    std::vector<NoValue> b;
};
template <>
inline constexpr auto yyjson::annotations<ArrayUnconvertible> = yyjson::annotate(yyjson::as_array);

// The rules that the static assertions of `yyjson::as_array`, `yyjson::items(false)` and `yyjson::extra_items`
// enforce, on the error of the table of the keys of a struct of the members `a`, `b` and `e`
namespace as_array_rules
{
    template <typename... As>
    consteval auto table_error(const As&... annotations)
    {
        constexpr auto members = std::array<std::string_view, 3>{"a", "b", "e"};
        auto builder = yyjson::detail::field_key_builder<3>{members, {members}, false};
        (builder.apply_annotation(annotations), ...);
        return builder.result().error;
    }
    using enum yyjson::detail::field_key_error;
    using yyjson::as_array, yyjson::extra_items, yyjson::field, yyjson::items;
    static_assert(table_error(as_array) == none);
    static_assert(table_error(as_array, as_array) == as_array_twice);
    static_assert(table_error(as_array, yyjson::transparent) == as_array_transparent);
    static_assert(table_error(as_array, field("a", yyjson::rename("x"))) == as_array_field_setting);
    static_assert(table_error(as_array, field("a", yyjson::rename("x"), yyjson::skip)) != none);
    // the keywords of an array apply to the struct in the subschemas of its combinators too, and those of another
    // kind, `yyjson::items` and `yyjson::prefix_items` in none
    static_assert(table_error(as_array, yyjson::not_(yyjson::minimum(0))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::not_(yyjson::min_items(1))) == none);
    static_assert(table_error(as_array, yyjson::any_of(yyjson::max_items(1), yyjson::contains(yyjson::minimum(0))),
                              yyjson::if_then_else(yyjson::if_(yyjson::min_items(2)),
                                                   yyjson::then(yyjson::unique_items))) == none);
    static_assert(table_error(as_array, yyjson::all_of(yyjson::not_(yyjson::max_length(1)))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::not_(items(yyjson::minimum(0)))) == as_array_items);
    static_assert(table_error(as_array, yyjson::any_of(yyjson::prefix_items(yyjson::minimum(0)),
                                                       yyjson::min_items(1))) == as_array_items);
    static_assert(table_error(as_array, yyjson::not_(yyjson::min_properties(1))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::required("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::property("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::const_(1))) == struct_value_keyword);
    static_assert(table_error(as_array, yyjson::min_items(1), yyjson::unique_items,
                              yyjson::contains(yyjson::minimum(0)), yyjson::min_contains(1), yyjson::max_contains(2),
                              yyjson::max_items(3)) == none);
    static_assert(table_error(yyjson::max_items(1)) == keyword_kind);
    static_assert(table_error(yyjson::contains(yyjson::minimum(0))) == keyword_kind);
    static_assert(table_error(yyjson::not_(yyjson::max_items(1))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::minimum(0)) == keyword_kind);
    static_assert(table_error(as_array, items(yyjson::minimum(0))) == as_array_items);
    static_assert(table_error(as_array, yyjson::additional_properties(false)) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::min_properties(1)) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::property_names(yyjson::min_length(1))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::one_of(yyjson::required("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::property("a", yyjson::minimum(0))) == as_array_object_keyword);
    static_assert(table_error(yyjson::required("a"), as_array) == as_array_object_keyword);
    static_assert(table_error(yyjson::dependent_required("a", {"b"}), as_array) == as_array_object_keyword);
    static_assert(table_error(as_array, field("e", yyjson::extra_keys)) == as_array_object_keyword);
    static_assert(table_error(field("e", yyjson::extra_keys), as_array) == as_array_object_keyword);
    static_assert(table_error(as_array, field("e", yyjson::pattern_properties("^a"))) == as_array_object_keyword);
    static_assert(table_error(field("e", yyjson::pattern_properties("^a")), as_array) == as_array_object_keyword);
    static_assert(table_error(items(false)) == items_without_as_array);
    static_assert(table_error(as_array, items(false), items(false)) == items_twice);
    static_assert(table_error(field("e", extra_items)) == extra_items_without_as_array);
    static_assert(table_error(as_array, field("a", extra_items)) == extra_items_not_last);
    static_assert(table_error(as_array, field("a", extra_items), field("e", extra_items)) == extra_items_twice);
    static_assert(table_error(as_array, field("e", extra_items, yyjson::required)) == extra_items_with_setting);
    static_assert(table_error(as_array, field("e", extra_items, yyjson::min_items(1))) == extra_items_with_setting);
    static_assert(table_error(as_array, items(false), field("e", extra_items)) == extra_items_denied);
    static_assert(table_error(as_array, field("e", extra_items, items(yyjson::maximum(9))),
                              field("a", yyjson::minimum(0))) == none);
    static_assert(table_error(as_array, field("e", yyjson::skip), field("b", extra_items)) == none);
    static_assert(table_error(as_array, yyjson::reject_unknown_keys, field("a", yyjson::required)) == none);

    // a position that the write may leave out comes after those that it always writes; a skipped field and the
    // field of `yyjson::extra_items` are no positions
    using yyjson::detail::array_struct_omits_early, yyjson::detail::required_positions;
    static_assert(array_struct_omits_early<EarlyOptional>());
    static_assert(!array_struct_omits_early<Rule>() && !array_struct_omits_early<Gap>());
    static_assert(!array_struct_omits_early<Banner>() && !array_struct_omits_early<Owning>());
    // the positions that every array has, which bound `yyjson::max_items`
    static_assert(required_positions<Rule>() == 0 && required_positions<Closed>() == 2);
    static_assert(required_positions<OwnPolicies>() == 2 && required_positions<Defaulted>() == 0);

    // a struct of a position that cannot be read or written is neither readable nor writable
    static_assert(!yyjson::readable<ArrayUnconvertible>);
    static_assert(!yyjson::writable<ArrayUnconvertible>);
    static_assert(yyjson::readable<Node> && yyjson::writable<Node>);
    static_assert(yyjson::readable<Owning> && yyjson::writable<Owning>);
}  // namespace as_array_rules

TEST(AsArray, Positions)
{
    expect_read<Point>("[1,2]", {1, 2});
    expect_written(Point{1, 2}, "[1,2]");
    expect_read<Skipping>("[1,2]", {1, 7, 2});
    expect_written(Skipping{1, 7, 2}, "[1,2]");
    EXPECT_EQ(yyjson::write(Skipping{1, 9, 2}), "[1,2]");
    expect_read<Point>(" [ 1 , 2 ] ", {1, 2});

    // a JSON value other than an array, and a position of another type
    expect_rejected<Point>(R"({"x":1,"y":2})", "expected an array, got an object; reading Point", "");
    expect_rejected<Point>(R"([1,"2"])", "expected an integer, got a string at /1; reading int", "/1");
    expect_rejected<std::vector<Point>>(R"([[1,2],[3,true]])",
                                        "expected an integer, got a boolean at /1/1; reading int", "/1/1");
}

TEST(AsArray, MissingPositions)
{
    // a missing position keeps its initializer, which `yyjson::reject_missing_keys` and `yyjson::strict` reject
    // unless an object could leave its key out
    expect_read<Point>("[1]", {1, 0}, false);
    expect_read<Point>("[]", {0, 0}, false);
    expect_rejected<Point>("[1]", R"(a required element is missing; reading the field "y" of Point from the element 1)",
                           "", yyjson::strict);
    expect_rejected<Point>("[]", R"(a required element is missing; reading the field "x" of Point from the element 0)",
                           "", yyjson::reject_missing_keys);
    expect_read<Rule>("[1]", {1, std::nullopt, std::nullopt});
    expect_read<Rule>(R"([1,"a"])", {1, "a", std::nullopt});
    expect_rejected<Rule>("[]",
                          R"(a required element is missing; reading the field "level" of Rule from the element 0)", "",
                          yyjson::strict);

    // `yyjson::required` rejects a missing position always
    expect_read<Closed>("[1,4]", {1, 4, 3}, false);
    expect_read<Closed>("[1,4,5]", {1, 4, 5});
    expect_rejected<Closed>("[1]",
                            R"(a required element is missing; reading the field "b" of Closed from the element 1)", "");

    // `yyjson::default_` and `yyjson::default_from` let a position be missing under `yyjson::strict`, and
    // `yyjson::default_from` gives its value to a missing position but not to null
    expect_read<Defaulted>("[1]", {1, 5, "made"});
    expect_read<Defaulted>("[1,6]", {1, 6, "made"});
    expect_rejected<Defaulted>(R"([1,6,null])",
                               std::format("the value must not be null at /2; reading {}",
                                           yyjson::detail::type_name<std::optional<std::string>>()),
                               "/2");
    expect_read<Defaulted>(R"([1,6,"s"])", {1, 6, "s"});
    expect_rejected<Defaulted>(
        "[]", R"(a required element is missing; reading the field "a" of Defaulted from the element 0)", "",
        yyjson::reject_missing_keys);

    // the read policies of the struct apply without those of the call
    expect_rejected<OwnPolicies>(
        "[1]", R"(a required element is missing; reading the field "b" of OwnPolicies from the element 1)", "");
    expect_rejected<OwnPolicies>("[1,2,3]", "the array has an element that is not allowed at /2; reading OwnPolicies",
                                 "/2");
    expect_read<OwnPolicies>("[1,2]", {1, 2});
}

TEST(AsArray, ExtraElements)
{
    // elements after the positions are ignored, which `yyjson::reject_unknown_keys` and `yyjson::items(false)`
    // reject and `yyjson::strict` does not
    expect_read<Point>("[1,2,3]", {1, 2});
    expect_read<Point>(R"([1,2,{"k":[null]},"s"])", {1, 2});
    expect_read<Rule>(R"([1,"a",3,4,"x"])", {1, "a", 3});
    expect_rejected<Point>("[1,2,3]", "the array has an element that is not allowed at /2; reading Point", "/2",
                           yyjson::reject_unknown_keys);
    expect_rejected<Closed>("[1,4,5,6]", "the array has an element that is not allowed at /3; reading Closed", "/3");

    // the elements after the positions in a field of `yyjson::extra_items`
    expect_read<Series>(R"(["s"])", {"s", {}});
    expect_read<Series>(R"(["s",1,2.5])", {"s", {1, 2.5}});
    expect_read<Series>(R"(["s",1,2.5])", {"s", {1, 2.5}});
    expect_written(Series{"s", {1, 2.5}}, R"(["s",1.0,2.5])");
    expect_written(Series{"s", {}}, R"(["s"])");
    expect_rejected<Series>(R"(["s",1,true])", "expected a number, got a boolean at /2; reading double", "/2");
    auto into = Series{"old", {7, 8, 9}};
    yyjson::read_into(R"(["s",1])", into);
    EXPECT_EQ(into, (Series{"s", {1}}));
    EXPECT_TRUE(expect_read_into(Series{"old", {7, 8, 9}}, R"(["s",1])"));
}

TEST(AsArray, Null)
{
    // null at the position of a field that cannot hold null is an error in every read, as a position is never
    // left out before a later one
    expect_rejected<Rule>(R"([1,"a",null])", "the value must not be null at /2; reading std::optional<int>", "/2");
    expect_rejected<Rule>(R"([1,"a",null])", "the value must not be null at /2; reading std::optional<int>", "/2",
                          yyjson::reject_null_as_missing);
    expect_rejected<Rule>(R"([1,null])",
                          std::format("the value must not be null at /1; reading {}",
                                      yyjson::detail::type_name<std::optional<std::string>>()),
                          "/1", yyjson::strict);
    expect_rejected<Gap>("[null]", "the value must not be null at /0; reading std::optional<int>", "/0");
    expect_rejected<Point>("[null,1]", "expected an integer, got null at /0; reading int", "/0");
    expect_rejected<std::vector<Rule>>(R"([[1],[2,null]])",
                                       std::format("the value must not be null at /1/1; reading {}",
                                                   yyjson::detail::type_name<std::optional<std::string>>()),
                                       "/1/1");
    auto rule = Rule{1, "a", 2};
    EXPECT_THROW(yyjson::merge_into(R"([3,null])", rule), yyjson::bad_cast);

    // a field that holds null keeps it as its value, and an element of `yyjson::extra_items` reads it as an element
    expect_read<Setting>(R"(["a",null])", {"a", yyjson::nullable<int>()});
    expect_read<Owning>("[null,null,[0,0]]", Owning());
    expect_read<OptionalRanks>("[0,-1,null]", {0, -1, {std::nullopt}});
}

TEST(AsArray, Constraints)
{
    // a message names the struct of a position or of an element after them, and the path names the element
    expect_rejected<Rule>("[-1]", "the number is less than the minimum 0 at /0; reading an element of Rule", "/0");
    expect_rejected<Series>(R"(["s",1,-2])",
                            "the number is less than the minimum 0 at /2; reading an element of Series", "/2");
    expect_rejected<Drawing>(R"({"series":{"k":["s",-1]}})",
                             "the number is less than the minimum 0 at /series/k/1; reading an element of Series",
                             "/series/k/1");
    expect_rejected<Drawing>(R"({"rules":[[0],[-1]]})",
                             "the number is less than the minimum 0 at /rules/1/0; reading an element of Rule",
                             "/rules/1/0");
    expect_read<Series>(R"(["s",0,3])", {"s", {0, 3}});
}

TEST(AsArray, Writing)
{
    // the empty `std::optional` values at the end are left out; one before a value has no JSON form
    expect_written(Rule{1, std::nullopt, std::nullopt}, "[1]");
    expect_written(Rule{1, "a", std::nullopt}, R"([1,"a"])");
    expect_written(Rule{1, "a", 3}, R"([1,"a",3])");
    expect_written(Gap{}, "[]");
    expect_written(Point{}, "[0,0]");
    expect_unwritable(Rule{1, std::nullopt, 3},
                      "Rule cannot be written as an array: the field \"name\" at the "
                      "element 1 has no value and a later element has one");
    expect_unwritable(Gap{std::nullopt, 2}, "the field \"a\" at the element 0 has no value");
    expect_unwritable(Banner{"a", std::nullopt, {"b"}}, "the field \"tag\" at the element 1 has no value");
    expect_unwritable(Drawing{{}, {}, {{1, {}, 2}}, {}, 0}, "Rule cannot be written as an array");
    expect_written(Banner{"a", "bb", {"c"}}, R"(["a","bb","c"])");

    // an empty `yyjson::nullable` is written as null, which is read back into it
    expect_written(Setting{"a", std::nullopt}, R"(["a"])");
    expect_written(Setting{"a", yyjson::nullable<int>()}, R"(["a",null])");
    expect_written(Setting{"a", yyjson::nullable<int>(1)}, R"(["a",1])");
    expect_read<Setting>(R"(["a",null])", {"a", yyjson::nullable<int>()});

    // a position is written even when it equals its default
    expect_written(Closed{1, 4, 3}, "[1,4,3]");
    expect_written(Defaulted{1, 5, "made"}, R"([1,5,"made"])");

    // the fields of an rvalue are moved
    auto series = Series{"s", {1}};
    EXPECT_EQ(yyjson::write(std::move(series)), R"(["s",1.0])");
    auto value = yyjson::value(Node{"a", {{"b", {}}}});
    EXPECT_EQ(value.write(), R"(["a",["b"]])");
}

TEST(AsArray, OmittedDefaultReadBack)
{
    const auto empty = Defaulted{1, 5, std::nullopt};
    EXPECT_EQ(yyjson::write(empty), "[1,5]");
    EXPECT_EQ(yyjson::read<Defaulted>("[1,5]", yyjson::strict).s, "made");
    EXPECT_EQ(bad_cast_of([&] { yyjson::validate(empty); }).path(), "/2");
    EXPECT_THROW((void)yyjson::write(empty, yyjson::with_validation), yyjson::bad_cast);
    EXPECT_EQ(yyjson::write(Defaulted{1, 5, "made"}, yyjson::with_validation), R"([1,5,"made"])");
}

TEST(AsArray, Nesting)
{
    const auto drawing = Drawing{{1, 2}, Point{3, 4}, {{0, "a", 1}, {1, {}, {}}}, {{"k", {"s", {1}}}}, Point{5, 6}};
    const auto json = R"({"origin":[1,2],"end":[3,4],"rules":[[0,"a",1],[1]],"series":{"k":["s",1.0]},"where":[5,6]})";
    expect_read<Drawing>(json, drawing);
    expect_written(drawing, json);
    auto where = Drawing();
    where.where = 3;
    expect_read<Drawing>(R"({"where":3})", where, false);

    // `read_into` and `merge_into` replace the value of the struct, as they replace an array
    auto into = drawing;
    yyjson::read_into(R"({"origin":[7],"end":[8,9]})", into);
    EXPECT_EQ(into.origin, (Point{7, 0}));
    EXPECT_EQ(into.end, (Point{8, 9}));
    auto merged = drawing;
    yyjson::merge_into(R"({"origin":[7]})", merged);
    EXPECT_EQ(merged.origin, (Point{7, 0}));
    EXPECT_EQ(merged.end, (Point{3, 4}));
    static_cast<void>(expect_merge_into(drawing, R"({"origin":[7],"rules":[[2]]})"));
    auto point = Point{5, 6};
    yyjson::merge_into("[7]", point);
    EXPECT_EQ(point, (Point{7, 0}));

    // a recursive struct
    const auto tree = Node{"a", {{"b", {}}, {"c", {{"d", {}}}}}};
    expect_read<Node>(R"(["a",["b"],["c",["d"]]])", tree);
    expect_written(tree, R"(["a",["b"],["c",["d"]]])");
    expect_rejected<Node>(
        R"(["a",["b"],["c",[1]]])",
        std::format("expected a string, got a number at /2/1/0; reading {}", yyjson::detail::type_name<std::string>()),
        "/2/1/0");

    // fields that own their values
    auto owning = Owning();
    owning.n = 1;
    owning.p = std::make_unique<Point>(Point{2, 3});
    owning.i = yyjson::indirect<Point>(Point{4, 5});
    owning.o = Point{6, 7};
    expect_read<Owning>("[1,[2,3],[4,5],[6,7]]", owning);
    expect_written(owning, "[1,[2,3],[4,5],[6,7]]");
    auto empty = Owning();
    expect_read<Owning>("[null,null,[0,0]]", empty);
    expect_written(empty, "[null,null,[0,0]]");
}

TEST(AsArray, Visitable)
{
    expect_read<VisitablePoint>(R"([1,"a"])", {1, "a", {}});
    expect_read<VisitablePoint>(R"([1,"a",2,3])", {1, "a", {2, 3}});
    expect_written(VisitablePoint{1, "a", {2, 3}}, R"([1,"a",2,3])");
    expect_rejected<VisitablePoint>(
        R"([10,"a"])", "the number is greater than the maximum 9 at /0; reading an element of VisitablePoint", "/0");
    expect_rejected<VisitablePoint>(
        R"([1])", R"(a required element is missing; reading the field "label" of VisitablePoint from the element 1)",
        "", yyjson::strict);
    expect_rejected<VisitablePoint>(R"([1,"a",2,3,4])",
                                    "the array has more items than the maximum 4; reading VisitablePoint", "");
}

TEST(AsArray, VisitableOrder)
{
    expect_written(Reordered{1, "x", 7}, R"(["x",1,7])");
    expect_read<Reordered>(R"(["x",1,7])", {1, "x", 7});
    expect_rejected<Reordered>(R"(["x",9,1])",
                               "the number is less than the minimum 5 at /2; reading an element of Reordered", "/2");
    expect_written(Constructed{1, "x"}, R"(["x",1])");
    expect_read<Constructed>(R"(["x",1])", {1, "x"});
    expect_rejected<Constructed>(
        R"(["x",10])", "the number is greater than the maximum 9 at /1; reading an element of Constructed", "/1");
}

TEST(AsArray, Differential)
{
    // the reader without a document gives what the cast of a document gives, the error too
    for (const auto* json : {"[1,2]", "[1]", "[]", "[1,2,3]", "[1,true]", "{}", "null", "[1,2,[3]]", "[ 1 ,2 ]"})
    {
        EXPECT_TRUE(expect_direct_read<Point>(json) || std::string_view(json) == "[1,true]" ||
                    std::string_view(json) == "{}" || std::string_view(json) == "null")
            << json;
        static_cast<void>(expect_direct_read<Closed>(json));
        static_cast<void>(expect_direct_read<Rule>(json));
        static_cast<void>(expect_direct_read<Gap>(json));
        static_cast<void>(expect_direct_read<Series>(json));
        static_cast<void>(expect_direct_read<Defaulted>(json));
        static_cast<void>(expect_direct_read<OwnPolicies>(json));
        static_cast<void>(expect_direct_read<std::vector<Point>>(json));
        static_cast<void>(expect_direct_read<std::optional<Point>>(json));
    }
    for (const auto* json : {R"(["s",1,2])", R"(["s",-1])", R"(["s"])", R"([1])", R"(["s",[1]])", R"([])"})
    {
        static_cast<void>(expect_direct_read<Series>(json));
        static_cast<void>(expect_direct_read<Node>(json));
        static_cast<void>(expect_direct_read<VisitablePoint>(json));
    }
    for (const auto* json : {R"(["kk"])", R"(["a","kk"])", R"(["a","b"])", R"(["kk","ab"])", R"(["a",null,"kk"])",
                             R"(["a","kk","b","c","d"])", R"(["kk",1])"})
        static_cast<void>(expect_direct_read<Banner>(json));
    for (const auto* json : {R"(["kk",null])", R"(["a",null])", R"(["a",null,"b","c"])"})
        static_cast<void>(expect_direct_read<Banner>(json));
    for (const auto* json : {"[5,6]", "[5,5]", "[6]", "[0]", "[5,6,1,6]", "[5,6,7,8]", "[5,6,1,7]", "[5,6,7]"})
        static_cast<void>(expect_direct_read<Ranks>(json));
    for (const auto* json :
         {"[]", "[1]", "[1,null]", R"([1,"a"])", R"([1,"a",{}])", R"([1,"a",3,4])", "[1,null,3]", "[1,2]", R"([1,"a",[]])"})
        static_cast<void>(expect_direct_read<Envelope>(json));
    for (const auto* json : {R"([1,null,null])", R"([null])", R"([1,"a",null,7])", R"([-1,"a"])"})
    {
        static_cast<void>(expect_direct_read<Rule>(json));
        static_cast<void>(expect_direct_read<Defaulted>(json));
        static_cast<void>(expect_direct_read<Owning>(json));
    }
    // the keywords of a field, which the reader without a document leaves to the document when it reads an array
    for (const auto* json :
         {R"({"e":[1,null]})", R"({"e":[1,null,3]})", R"({"o":[3]})", R"({"o":[3,4]})", R"({"v":[[1,2,3]]})",
          R"({"v":[[1,2],[1]]})", R"({"m":{"k":[5]}})", R"({"m":{"k":[5,6]}})", R"({"w":[5,6]})", R"({"w":[5,6,1]})",
          R"({"w":[7,8]})", R"({"w":[5,6,7,1]})", R"({"w":"s"})", R"({"e":[1]})", R"({"o":null})", R"({"v":[1]})"})
        static_cast<void>(expect_direct_read<Panel>(json));
    // a policy of the call reaches the reader without a document
    for (const auto* json : {"[1,2]", "[1]", "[1,2,3]"})
    {
        const auto policies = [&](auto... ps) {
            const auto expected = read_or_error([&] { return yyjson::read(json).cast<Point>(ps...); });
            EXPECT_EQ(read_or_error([&] { return yyjson::read<Point>(json, ps...); }), expected) << json;
        };
        policies(yyjson::strict);
        policies(yyjson::reject_unknown_keys);
        policies(yyjson::reject_missing_keys);
    }
    for (const auto* json : {"[1,null]", "[null]", "[1,2]"})
    {
        const auto expected =
            read_or_error([&] { return yyjson::read(json).cast<Rule>(yyjson::reject_null_as_missing); });
        EXPECT_EQ(read_or_error([&] { return yyjson::read<Rule>(json, yyjson::reject_null_as_missing); }), expected)
            << json;
    }
}

// NOLINTEND
