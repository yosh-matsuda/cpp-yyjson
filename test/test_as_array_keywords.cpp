#include "test_as_array_common.hpp"

// NOLINTBEGIN

struct BannerHolder
{
    Banner shape;
    bool operator==(const BannerHolder&) const = default;
};
// a condition of a struct on the count of the elements of a field read as an array
struct PointGate
{
    Point p;
    int k = 0;
    bool operator==(const PointGate&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PointGate> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("p", yyjson::min_items(3))), yyjson::then(yyjson::required("k"))));
// a subschema of yyjson::any_of that no array satisfies, and the keywords of the type with those of a field
struct DeadGate
{
    int a = 0;
    std::vector<int> rest;
    bool operator==(const DeadGate&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeadGate> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items),
                     yyjson::one_of(yyjson::all_of(yyjson::min_items(3), yyjson::max_items(1)), yyjson::max_items(2)));
struct DeadGateHolder
{
    DeadGate d;
    bool operator==(const DeadGateHolder&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeadGateHolder> =
    yyjson::annotate(yyjson::field("d", yyjson::not_(yyjson::max_items(1))));
#if FIELD_RFL_ANNOTATIONS
struct[[ = yyjson::as_array, = yyjson::items(false) ]] AnnotatedPair
{
    int a = 0;
    [[= yyjson::minimum(0)]] int b = 0;
    bool operator==(const AnnotatedPair&) const = default;
};
struct[[= yyjson::as_array]] AnnotatedTail
{
    std::string name;
    [[ = yyjson::extra_items, = yyjson::items(yyjson::maximum(9)) ]] std::vector<int> rest;
    bool operator==(const AnnotatedTail&) const = default;
};
struct[[ = yyjson::as_array, = yyjson::max_items(3), = yyjson::unique_items, = yyjson::contains(yyjson::minimum(5)) ]]
    AnnotatedScores
{
    int a = 0;
    [[= yyjson::extra_items]] std::vector<int> rest;
    bool operator==(const AnnotatedScores&) const = default;
};
struct[[ = yyjson::as_array, = yyjson::not_(yyjson::min_items(3)) ]] AnnotatedGate
{
    int a = 0;
    [[= yyjson::extra_items]] std::vector<int> rest;
    bool operator==(const AnnotatedGate&) const = default;
};
struct AnnotatedHolder
{
    [[= yyjson::max_items(1)]] AnnotatedPair p;
    [[= yyjson::contains(yyjson::maximum(1))]] AnnotatedScores s;
    bool operator==(const AnnotatedHolder&) const = default;
};
#endif

TEST(AsArray, ArrayKeywords)
{
    // the keywords of the struct count and check the elements of the array that the read reads
    expect_read<Banner>(R"(["a","kk"])", {"a", "kk", {}});
    expect_read<Banner>(R"(["kk","a","b"])", {"kk", "a", {"b"}});
    expect_rejected<Banner>(R"(["kk",null,"a"])",
                            std::format("the value must not be null at /1; reading {}",
                                        yyjson::detail::type_name<std::optional<std::string>>()),
                            "/1");
    // an element after the positions keeps null as its value, which the keywords check
    expect_read<OptionalRanks>("[0,1]", {0, 1, {}});
    expect_rejected<OptionalRanks>("[0,1,null]",
                                   "the array has more than 1 item that satisfies contains; reading OptionalRanks", "");
    expect_rejected<OptionalRanks>(
        "[0,2,null,null]", "the item is equal to an earlier item at /3; reading an element of OptionalRanks", "/3");
    expect_rejected<OptionalRanks>(
        "[1,1]", "the item is equal to an earlier item at /1; reading an element of OptionalRanks", "/1");
    expect_rejected<OptionalRanks>("[0,-1]", "the array has no item that satisfies contains; reading OptionalRanks",
                                   "");
    expect_rejected<OptionalRanks>("[0,2,3]",
                                   "the array has more than 1 item that satisfies contains; reading OptionalRanks", "");
    expect_rejected<Banner>(R"(["kk"])", "the array has fewer items than the minimum 2; reading Banner", "");
    expect_rejected<Banner>(R"(["a","kk","b","c","d"])", "the array has more items than the maximum 4; reading Banner",
                            "");
    expect_rejected<Banner>(R"(["a","b"])", "the array has no item that satisfies contains; reading Banner", "");
    expect_rejected<Banner>(R"(["kk","ab"])", "the array has more than 1 item that satisfies contains; reading Banner",
                            "");
    expect_rejected<Banner>(R"(["a","b","cc","dd"])",
                            "the array has more than 1 item that satisfies contains; reading Banner", "");
    expect_rejected<BannerHolder>(R"({"shape":["a","b","c"]})",
                                  "the array has no item that satisfies contains at /shape; reading Banner", "/shape");
    expect_rejected<BannerHolder>(R"({"shape":["kk"]})",
                                  "the array has fewer items than the minimum 2 at /shape; reading Banner", "/shape");
    // a missing position that takes its initializer is no element, and so not counted or compared
    expect_read<Ranks>("[5,6]", {5, 6, {}});
    expect_read<Ranks>("[5,6,1,7]", {5, 6, {1, 7}});
    expect_rejected<Ranks>("[5,5]", "the item is equal to an earlier item at /1; reading an element of Ranks", "/1");
    expect_rejected<Ranks>("[5,6,1,6]", "the item is equal to an earlier item at /3; reading an element of Ranks",
                           "/3");
    expect_rejected<Ranks>("[6]", "the array has fewer than 2 items that satisfy contains; reading Ranks", "");
    expect_rejected<Ranks>("[0]", "the array has fewer than 2 items that satisfy contains; reading Ranks", "");
    expect_rejected<Ranks>("[5,6,7,8]", "the array has more than 3 items that satisfy contains; reading Ranks", "");
    // the positions of several types compare their JSON values, which only a document keeps
    expect_read<Labels>(R"([1,"1",2])", {1, "1", {2}}, true, false);
    expect_rejected<Labels>(R"([1,"x",2,1])",
                            "the item is equal to an earlier item at /3; reading an element of Labels", "/3");

    // the elements that the read ignores are counted too
    expect_read<Envelope>(R"([1,"a"])", {1, "a"});
    expect_read<Envelope>(R"([1,"a",{"k":0}])", {1, "a"});
    expect_rejected<Envelope>("[1]", "the array has fewer items than the minimum 2; reading Envelope", "");
    expect_rejected<Envelope>(R"([1,"a",3,4])", "the array has more items than the maximum 3; reading Envelope", "");
    expect_rejected<Envelope>(R"([1,"a",3])", "the array has an element that is not allowed at /2; reading Envelope",
                              "/2", yyjson::reject_unknown_keys);
}

TEST(AsArray, FieldArrayKeywords)
{
    // the keywords of a field count the elements of the JSON array, and a missing position is no element
    auto panel = Panel();
    panel.e = {1, "a"};
    expect_read<Panel>(R"({"e":[1,"a"]})", panel, false);
    panel.o = Point{3, 0};
    expect_read<Panel>(R"({"e":[1,"a"],"o":[3]})", panel, false);
    expect_rejected<Panel>(R"({"e":[1,"a",3]})",
                           R"(the array has more items than the maximum 2 at /e; reading the key "e" of Panel)", "/e");
    expect_rejected<Panel>(R"({"o":[3,4]})",
                           R"(the array has more items than the maximum 1 at /o; reading the key "o" of Panel)", "/o");
    // the elements that the read of a Point ignores are counted too
    panel = Panel();
    panel.v = {{1, 2}};
    panel.m = {{"k", {5, 0}}};
    expect_read<Panel>(R"({"v":[[1,2,3]],"m":{"k":[5]}})", panel, false);
    expect_rejected<Panel>(
        R"({"v":[[1,2],[1]]})",
        R"(the array has fewer items than the minimum 2 at /v/1; reading an element of the value at the key "v" of Panel)",
        "/v/1");
    expect_rejected<Panel>(
        R"({"m":{"k":[5,6]}})",
        R"(the array has more items than the maximum 1 at /m/k; reading an element of the value at the key "m" of Panel)",
        "/m/k");
    // the keywords that check the elements, on an alternative of a variant
    panel = Panel();
    panel.w = Ranks{5, 6, {}};
    expect_read<Panel>(R"({"w":[5,6]})", panel, false);
    panel.w = Ranks{5, 7, {}};
    expect_read<Panel>(R"({"w":[5,7]})", panel, false);
    expect_rejected<Panel>(
        R"({"w":[5,6,1]})",
        R"(the array has more than 2 items that satisfy contains at /w; reading the key "w" of Panel)", "/w");
    expect_rejected<Panel>(
        R"({"w":[7,8]})", R"(the array has no item that satisfies contains at /w; reading the key "w" of Panel)", "/w");
    expect_rejected<Panel>(R"({"w":[5,6,7,1]})",
                           R"(the array has more items than the maximum 3 at /w; reading the key "w" of Panel)", "/w");
    expect_read<UniqueTails>(R"({"t":[1,2],"u":[[3,4]]})", {{1, {2}}, {{3, {4}}}});
    expect_rejected<UniqueTails>(
        R"({"t":[1,2,1]})",
        R"(the item is equal to an earlier item at /t/2; reading an element of the value at the key "t" of UniqueTails)",
        "/t/2");
    expect_rejected<UniqueTails>(
        R"({"u":[[3,4,4]]})",
        R"(the item is equal to an earlier item at /u/0/2; reading an element of the value at the key "u" of UniqueTails)",
        "/u/0/2");
}

TEST(AsArray, FieldArrayConditions)
{
    // a condition counts the elements of the JSON array, which `read_into` and `merge_into` read too
    expect_read<PointGate>(R"({"p":[1,2]})", {{1, 2}, 0}, false);
    expect_read<PointGate>(R"({"p":[1,2,3],"k":1})", {{1, 2}, 1});
    expect_rejected<PointGate>(
        R"({"p":[1,2,3]})",
        R"(the required key "k" is missing; reading the key "k" of PointGate, which yyjson::if_then_else requires)",
        "");
    auto gate = PointGate{{1, 2}, 4};
    yyjson::merge_into(R"({"p":[3,4,5],"k":2})", gate);
    EXPECT_EQ(gate, (PointGate{{3, 4}, 2}));
    // the key "k" stays in the object after the merge
    EXPECT_EQ(expect_merge_rule(gate, R"({"p":[6,7,8]})"), R"({"p":[6,7],"k":2})");
    EXPECT_THROW(yyjson::merge_into(R"({"p":[3,4,5],"k":null})", gate), yyjson::bad_cast);
}

TEST(AsArray, ArrayConditions)
{
    // the combinators of the struct count and check the elements of the array that the read reads
    expect_read<Gated>("[1]", {1, {}});
    expect_read<Gated>("[1,10]", {1, {10}});
    expect_read<Gated>("[1,10,2]", {1, {10, 2}});
    expect_rejected<Gated>("[1,2]", "the value satisfies none of the subschemas of anyOf; reading Gated", "");
    expect_rejected<Gated>("[1,10,1]", "the value satisfies if and not then; reading Gated", "");
    expect_rejected<Gated>("[1,10,2,3]", "the value satisfies the subschema of not; reading Gated", "");
    // in a field, an element, a value of a map and a std::optional
    auto holder = GatedHolder{{1, {}}, {{2, {10}}, {3, {}}}, {{"k", {4, {11, 5}}}}, Gated{5, {}}};
    expect_read<GatedHolder>(R"({"g":[1],"v":[[2,10],[3]],"m":{"k":[4,11,5]},"o":[5]})", holder);
    expect_rejected<GatedHolder>(R"({"g":[1,2]})",
                                 "the value satisfies none of the subschemas of anyOf at /g; reading Gated", "/g");
    expect_rejected<GatedHolder>(R"({"v":[[1],[2,3]]})",
                                 "the value satisfies none of the subschemas of anyOf at /v/1; reading Gated", "/v/1");
    expect_rejected<GatedHolder>(R"({"m":{"k":[1,10,10]}})",
                                 "the value satisfies if and not then at /m/k; reading Gated", "/m/k");
    expect_rejected<GatedHolder>(R"({"o":[1,10,2,3]})", "the value satisfies the subschema of not at /o; reading Gated",
                                 "/o");
    auto into = Gated{7, {8}};
    yyjson::merge_into("[1,10]", into);
    EXPECT_EQ(into, (Gated{1, {10}}));
    EXPECT_THROW(yyjson::merge_into("[1,2]", into), yyjson::bad_cast);
    // a dead subschema satisfies nothing, and the keywords of a field apply with those of the type
    expect_read<DeadGate>("[1,2]", {1, {2}});
    expect_rejected<DeadGate>("[1,2,3]", "the value satisfies none of the subschemas of oneOf; reading DeadGate", "");
    expect_read<DeadGateHolder>(R"({"d":[1,2]})", {{1, {2}}});
    expect_rejected<DeadGateHolder>(
        R"({"d":[1]})", R"(the value satisfies the subschema of not at /d; reading the key "d" of DeadGateHolder)",
        "/d");
}

#if FIELD_RFL_ANNOTATIONS
TEST(AsArray, Annotations)
{
    expect_read<AnnotatedPair>("[1,2]", {1, 2});
    expect_written(AnnotatedPair{1, 2}, "[1,2]");
    expect_rejected<AnnotatedPair>("[1,2,3]",
                                   "the array has an element that is not allowed at /2; reading AnnotatedPair", "/2");
    expect_rejected<AnnotatedPair>(
        "[1,-2]", "the number is less than the minimum 0 at /1; reading an element of AnnotatedPair", "/1");
    expect_read<AnnotatedTail>(R"(["a",1,2])", {"a", {1, 2}});
    expect_written(AnnotatedTail{"a", {1, 2}}, R"(["a",1,2])");
    expect_rejected<AnnotatedTail>(
        R"(["a",1,20])", "the number is greater than the maximum 9 at /2; reading an element of AnnotatedTail", "/2");
    expect_read<AnnotatedScores>("[1,5]", {1, {5}});
    expect_rejected<AnnotatedScores>("[1,2]", "the array has no item that satisfies contains; reading AnnotatedScores",
                                     "");
    expect_rejected<AnnotatedScores>(
        "[5,5]", "the item is equal to an earlier item at /1; reading an element of AnnotatedScores", "/1");
    expect_rejected<AnnotatedScores>("[5,6,7,8]",
                                     "the array has more items than the maximum 3; reading AnnotatedScores", "");
    expect_read<AnnotatedGate>("[1,2]", {1, {2}});
    expect_rejected<AnnotatedGate>("[1,2,3]", "the value satisfies the subschema of not; reading AnnotatedGate", "");
    // the keywords of a field count and check the elements of the JSON array
    expect_read<AnnotatedHolder>(R"({"p":[1],"s":[5,1]})", {{1, 0}, {5, {1}}}, false);
    expect_rejected<AnnotatedHolder>(
        R"({"p":[1,2]})",
        R"(the array has more items than the maximum 1 at /p; reading the key "p" of AnnotatedHolder)", "/p");
    expect_rejected<AnnotatedHolder>(
        R"({"s":[5,6]})",
        R"(the array has no item that satisfies contains at /s; reading the key "s" of AnnotatedHolder)", "/s");
}
#endif

// `contains` on positions of different kinds of JSON value
struct MixedRow
{
    int n = 0;
    std::string s;
};
template <>
inline constexpr auto yyjson::annotations<MixedRow> = yyjson::annotate(
    yyjson::as_array, yyjson::items(false), yyjson::contains(yyjson::max_length(1)), yyjson::max_contains(1));

TEST(AsArray, Validate)
{
    expect_valid(Rule{1, std::nullopt, std::nullopt});
    expect_valid(Rule{1, "a", 3});
    expect_valid(Closed{1, 4, 3});
    expect_valid(Series{"s", {1, 2.5}});
    expect_valid(Gap{std::nullopt, std::nullopt});
    expect_valid(Gap{1, std::nullopt});
    expect_valid(Node{"a", {{"b", {}}}});
    expect_valid(Drawing{{1, 2}, Point{3, 4}, {{0, "a", 1}}, {{"k", {"s", {1}}}}, Point{5, 6}});

    // the keywords of a position and of the elements after the positions
    expect_invalid(Rule{-1, std::nullopt, std::nullopt},
                   "the number is less than the minimum 0 at /0; reading an element of Rule", "/0");
    expect_invalid(Series{"s", {1, -2}}, "the number is less than the minimum 0 at /2; reading an element of Series",
                   "/2");
    expect_invalid(Drawing{{}, {}, {{0, {}, {}}, {-1, {}, {}}}, {}, 0},
                   "the number is less than the minimum 0 at /rules/1/0; reading an element of Rule", "/rules/1/0");
    expect_invalid(Drawing{{}, {}, {}, {{"k", {"s", {-1}}}}, 0},
                   "the number is less than the minimum 0 at /series/k/1; reading an element of Series", "/series/k/1");

    // the keywords of the whole array
    expect_valid(Banner{"a", "kk", {"x"}});
    expect_invalid(BannerHolder{{"kk", std::nullopt, {}}},
                   "the array has fewer items than the minimum 2 at /shape; reading Banner", "/shape");
    expect_invalid(Banner{"a", "b", {}}, "the array has no item that satisfies contains; reading Banner", "");
    expect_invalid(BannerHolder{{"kk", "a", {"bb"}}},
                   "the array has more than 1 item that satisfies contains at /shape; reading Banner", "/shape");
    // a number satisfies `max_length`
    expect_valid(MixedRow{1, "ab"});
    expect_invalid(MixedRow{1, "a"}, "the array has more than 1 item that satisfies contains; reading MixedRow", "");
}

// NOLINTEND
