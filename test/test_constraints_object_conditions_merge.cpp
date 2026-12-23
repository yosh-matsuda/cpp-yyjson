#include "test_constraints_common.hpp"

// NOLINTBEGIN

TEST(Constraints, MergedMapMembers)
{
    const auto rejected = [](std::string_view result) { EXPECT_TRUE(result.starts_with("bad cast: ")) << result; };
    // a keyword on the members in a combinator checks the whole map
    const auto t = MergedMapCombinators{{{"bb", 1}}, {{"bb", 1}}, {{"b", 10}}, {{"a", {{"bb", 1}}}}};
    const auto merge = [&t](std::string_view patch) { return expect_merge_rule<MergedMapCombinators, true>(t, patch); };
    EXPECT_EQ(merge(R"({"no_short":{"a":1}})"),
              R"({"no_short":{"a":1,"bb":1},"one_length":{"bb":1},"no_small":{"b":10},"inner":{"a":{"bb":1}}})");
    rejected(merge(R"({"no_short":{"bb":null,"a":1}})"));
    rejected(merge(R"({"one_length":{"a":1}})"));
    EXPECT_EQ(merge(R"({"one_length":{"cc":1}})"),
              R"({"no_short":{"bb":1},"one_length":{"bb":1,"cc":1},"no_small":{"b":10},"inner":{"a":{"bb":1}}})");
    EXPECT_EQ(merge(R"({"no_small":{"a":1}})"),
              R"({"no_short":{"bb":1},"one_length":{"bb":1},"no_small":{"a":1,"b":10},"inner":{"a":{"bb":1}}})");
    rejected(merge(R"({"no_small":{"b":null,"a":1}})"));
    EXPECT_EQ(merge(R"({"inner":{"a":{"c":1}}})"),
              R"({"no_short":{"bb":1},"one_length":{"bb":1},"no_small":{"b":10},"inner":{"a":{"bb":1,"c":1}}})");
    rejected(merge(R"({"inner":{"a":{"bb":null,"c":1}}})"));
    rejected(merge(R"({"inner":{"z":{"c":1}}})"));

    // the merge keeps the comparator and the allocator of a map
    for (const auto& [patch, expected] : {std::pair{R"({"m":{"c":3}})", R"({"m":{"c":3,"b":2,"a":1}})"},
                                          std::pair{R"({"m":{"c":3,"a":null}})", R"({"m":{"c":3,"b":2}})"}})
    {
        auto ordered = MergedOrdered{decltype(MergedOrdered::m)(ReversedOrder{true})};
        ordered.m = {{"a", 1}, {"b", 2}};
        yyjson::merge_into(patch, ordered);
        EXPECT_TRUE(ordered.m.key_comp().reversed) << patch;
        EXPECT_EQ(written(ordered), expected) << patch;
        auto from_value = MergedOrdered{decltype(MergedOrdered::m)(ReversedOrder{true})};
        from_value.m = {{"a", 1}, {"b", 2}};
        yyjson::detail::merge_text(patch, from_value, yyjson::ReadFlag::NoFlag);
        EXPECT_EQ(written(from_value), written(ordered)) << patch;

        auto resource = std::pmr::monotonic_buffer_resource();
        auto pmr = MergedResource{std::pmr::map<std::string, int>(&resource)};
        pmr.m = {{"a", 1}, {"b", 2}};
        yyjson::merge_into(patch, pmr);
        EXPECT_EQ(pmr.m.get_allocator().resource(), &resource) << patch;
        EXPECT_EQ(written(pmr), written(MergedResource{{pmr.m.begin(), pmr.m.end()}})) << patch;
        yyjson::detail::merge_text(R"({"m":{"d":4,"c":null}})", pmr, yyjson::ReadFlag::NoFlag);
        EXPECT_EQ(pmr.m.get_allocator().resource(), &resource) << patch;
    }
    // the members of the patch in a check of the whole map count the items that their input gives
    const auto sets = [](const MergedSets& start, std::string_view patch) {
        return expect_merge_rule<MergedSets, true>(start, patch);
    };
    EXPECT_EQ(sets(MergedSets{{{"j", {1, 2}}}, {}, {}}, R"({"least":{"k":[1,1]}})"),
              R"({"least":{"j":[1,2],"k":[1]},"most":{},"inner":{}})");
    rejected(sets(MergedSets{{{"j", {1, 2}}}, {}, {}}, R"({"least":{"k":[1]}})"));
    rejected(sets(MergedSets{{}, {{"j", {1}}}, {}}, R"({"most":{"k":[1,1]}})"));
    EXPECT_EQ(sets(MergedSets{{}, {{"j", {1}}}, {}}, R"({"most":{"k":[2]}})"),
              R"({"least":{},"most":{"j":[1],"k":[2]},"inner":{}})");
    EXPECT_EQ(sets(MergedSets{{}, {}, {{"o", {{"j", {1, 2}}}}}}, R"({"inner":{"o":{"k":[1,1]}}})"),
              R"({"least":{},"most":{},"inner":{"o":{"j":[1,2],"k":[1]}}})");
    rejected(sets(MergedSets{{}, {}, {{"o", {{"j", {1, 2}}}}}}, R"({"inner":{"o":{"k":[1]}}})"));
    // a struct merged in place counts the members of its object after the merge, and a struct read into a new key
    // counts those of the patch without its null members
    const auto structs = [](const MergedStructs& start, std::string_view patch) {
        return expect_merge_rule<MergedStructs, true>(start, patch);
    };
    EXPECT_EQ(structs(MergedStructs{{{"a", {1, 2}}}, {}, {}, {}}, R"({"least":{"a":{"x":3}}})"),
              R"({"least":{"a":{"x":3,"y":2}},"most":{},"deep":{}})");
    rejected(structs(MergedStructs{{}, {{"a", {1, {}}}}, {}, {}}, R"({"most":{"a":{"y":3}}})"));
    rejected(structs(MergedStructs{{{"a", {1, 2}}}, {}, {}, {}}, R"({"least":{"b":{"x":3}}})"));
    rejected(structs(MergedStructs{{{"a", {1, 2}}}, {}, {}, {}}, R"({"least":{"b":{"x":3,"y":null}}})"));
    rejected(structs(MergedStructs{{{"a", {1, 2}}}, {}, {}, {}}, R"({"least":{"b":{"y":3}}})"));
    rejected(structs(MergedStructs{{}, {}, {{"r", {1, 2}}}, {}}, R"({"s":{"y":3}})"));
    EXPECT_EQ(structs(MergedStructs{{}, {{"a", {1, {}}}}, {}, {}}, R"({"most":{"b":{"y":3,"x":null}}})"),
              R"({"least":{},"most":{"a":{"x":1},"b":{"x":0,"y":3}},"deep":{}})");
    EXPECT_EQ(structs(MergedStructs{{}, {}, {{"r", {1, 2}}}, {}}, R"({"r":{"x":3}})"),
              R"({"least":{},"most":{},"deep":{},"r":{"x":3,"y":2}})");
    rejected(structs(MergedStructs{{}, {}, {{"r", {1, 2}}}, {}}, R"({"s":{"x":3}})"));
    rejected(structs(MergedStructs{{}, {}, {{"r", {1, 2}}}, {}}, R"({"s":{"x":3,"y":null}})"));
    const auto deep = MergedStructs{{}, {}, {}, {{"o", {{"a", {1, 2}}}}}};
    EXPECT_EQ(structs(deep, R"({"deep":{"o":{"a":{"x":3}}}})"),
              R"({"least":{},"most":{},"deep":{"o":{"a":{"x":3,"y":2}}}})");
    rejected(structs(deep, R"({"deep":{"o":{"b":{"y":3}}}})"));
    rejected(structs(deep, R"({"deep":{"p":{"b":{"y":3}}}})"));
    rejected(structs(deep, R"({"deep":{"p":{"b":{"x":1,"y":null}}}})"));
    EXPECT_EQ(structs(deep, R"({"deep":{"p":{"b":{"x":1,"y":2}}}})"),
              R"({"least":{},"most":{},"deep":{"o":{"a":{"x":1,"y":2}},"p":{"b":{"x":1,"y":2}}}})");
#ifdef __cpp_lib_flat_map
    // the counts of a map whose merge moves its members are of the map after the merge
    const auto flat = [](const MergedFlatCounts& start, std::string_view patch) {
        return expect_merge_rule<MergedFlatCounts, true>(start, patch);
    };
    rejected(flat(MergedFlatCounts{{{"bb", 1}}, {}}, R"({"names":{"cc":1,"dd":1}})"));
    rejected(flat(MergedFlatCounts{{{"bb", 1}}, {}}, R"({"names":{"a":1}})"));
    EXPECT_EQ(flat(MergedFlatCounts{{{"bb", 1}}, {}}, R"({"names":{"cc":1}})"),
              R"({"names":{"bb":1,"cc":1},"values":{}})");
    EXPECT_EQ(flat(MergedFlatCounts{{}, {{"b", 1}}}, R"({"values":{"a":2,"b":null,"c":1}})"),
              R"({"names":{},"values":{"a":2,"c":1}})");
    rejected(flat(MergedFlatCounts{{}, {{"b", 1}}}, R"({"values":{"a":2,"c":1}})"));
    rejected(flat(MergedFlatCounts{{}, {{"b", 1}}}, R"({"values":{"a":9}})"));
#endif

    auto ordered = MergedOrdered{decltype(MergedOrdered::m)(ReversedOrder{true})};
    ordered.m = {{"a", 1}, {"b", 2}};
    EXPECT_THROW(yyjson::merge_into(R"({"m":{"c":3,"d":4}})", ordered), yyjson::bad_cast);
    EXPECT_THROW(yyjson::merge_into(R"({"m":{"":3}})", ordered), yyjson::bad_cast);
}

#ifdef __cpp_lib_flat_map
// a map whose elements move when it changes
struct MergedFlat
{
    std::flat_map<std::string, MergedInit> m;
    std::optional<MergedInit> o;
    bool operator==(const MergedFlat&) const = default;
};
TEST(Constraints, MergedAbsentFlatMap)
{
    const auto merge = [](const MergedFlat& t, std::string_view patch) {
        return expect_merge_rule<MergedFlat, true>(t, patch);
    };
    EXPECT_EQ(merge(MergedFlat(), R"({"o":{"x":null},"m":{"a":{"y":1},"c":{"x":null,"y":2}}})"),
              R"({"m":{"a":{"x":5,"y":1},"c":{"x":5,"y":2}},"o":{"x":5}})");
    EXPECT_EQ(merge(MergedFlat{{{"b", {}}}, {}}, R"({"m":{"a":{"y":1},"b":{"y":3},"c":{"y":2}}})"),
              R"({"m":{"a":{"x":5,"y":1},"b":{"x":5,"y":3},"c":{"x":5,"y":2}}})");
}
#endif

namespace merged_entries
{
    struct Item
    {
        int size = 0;
        std::optional<int> note;
        auto operator<=>(const Item&) const = default;
    };
    struct Flag
    {
        bool on = false;
    };
    inline constexpr auto is_on = [](const Flag& f) { return f.on; };
    inline constexpr auto large = [](const Item& i) { return i.size >= 10; };
    inline constexpr auto small = [](const Item& i) { return i.size < 10; };
    template <typename M>
    struct Small
    {
        M items;
    };
    template <typename M>
    struct Noted
    {
        M items;
    };
    template <typename M>
    struct Switched
    {
        Flag flag;
        M items;
    };
}  // namespace merged_entries

template <typename M>
inline constexpr auto yyjson::annotations<merged_entries::Small<M>> =
    yyjson::annotate(yyjson::field("items", yyjson::additional_properties(yyjson::satisfies<merged_entries::small>)));
// The predicate takes the C++ value of an entry, and the count takes its JSON.
template <typename M>
inline constexpr auto yyjson::annotations<merged_entries::Noted<M>> = yyjson::annotate(yyjson::field(
    "items", yyjson::additional_properties(yyjson::if_then_else(yyjson::if_(yyjson::satisfies<merged_entries::large>),
                                                                yyjson::then(yyjson::min_properties(2))))));

template <>
inline constexpr auto yyjson::annotations<merged_entries::Switched<std::set<merged_entries::Item>>> =
    yyjson::annotate(yyjson::if_then_else(
        yyjson::if_(yyjson::property("flag", yyjson::satisfies<merged_entries::is_on>)),
        yyjson::then(yyjson::property(
            "items", yyjson::items(yyjson::if_then_else(yyjson::if_(yyjson::satisfies<merged_entries::large>),
                                                        yyjson::then(yyjson::min_properties(2))))))));
template <>
inline constexpr auto
    yyjson::annotations<merged_entries::Switched<std::optional<std::map<std::string, merged_entries::Item>>>> =
        yyjson::annotate(yyjson::if_then_else(
            yyjson::if_(yyjson::property("flag", yyjson::satisfies<merged_entries::is_on>)),
            yyjson::then(yyjson::property("items", yyjson::additional_properties(yyjson::if_then_else(
                                                       yyjson::if_(yyjson::satisfies<merged_entries::large>),
                                                       yyjson::then(yyjson::min_properties(2))))))));

// A merge adds a new key at the end of the JSON object, and a map can put its entry before the others.
template <typename M>
class MergedEntryOrder : public testing::Test
{
};
using MergedEntryMaps =
    testing::Types<std::map<std::string, merged_entries::Item>, std::unordered_map<std::string, merged_entries::Item>>;
TYPED_TEST_SUITE(MergedEntryOrder, MergedEntryMaps);

TYPED_TEST(MergedEntryOrder, PairsByKey)
{
    using namespace merged_entries;
    const auto rejected = [](auto t, std::string_view patch) {
        try
        {
            yyjson::merge_into(patch, t);
            ADD_FAILURE() << patch;
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.path(), "/items/b") << patch;
        }
    };
    rejected(Small<TypeParam>{{{"b", {5, 1}}}}, R"({"items":{"b":{"size":15},"a":{"size":5}}})");
    rejected(Noted<TypeParam>{{{"b", {5, {}}}}}, R"({"items":{"b":{"size":16},"a":{"size":5,"note":1}}})");

    auto t = Noted<TypeParam>{{{"b", {15, 1}}}};
    yyjson::merge_into(R"({"items":{"b":{"size":5,"note":null},"a":{"size":16,"note":1}}})", t);
    EXPECT_EQ(t.items, (TypeParam{{"a", {16, 1}}, {"b", {5, {}}}}));
}

// A set orders its elements and drops repeated ones, and a map drops repeated keys, but the merged JSON keeps the
// text of the patch.  A merge into an empty value accepts what read accepts.
TEST(Constraints, MergedPatchOrder)
{
    using namespace merged_entries;
    const auto agrees = []<typename T>(std::type_identity<T>, std::string_view json, bool accepted) {
        auto t = T();
        if (accepted)
        {
            EXPECT_NO_THROW((void)yyjson::read<T>(json)) << json;
            EXPECT_NO_THROW(yyjson::merge_into(json, t)) << json;
        }
        else
        {
            EXPECT_THROW((void)yyjson::read<T>(json), yyjson::bad_cast) << json;
            EXPECT_THROW(yyjson::merge_into(json, t), yyjson::bad_cast) << json;
        }
    };
    constexpr auto set = std::type_identity<Switched<std::set<Item>>>();
    agrees(set, R"({"flag":{"on":true},"items":[{"size":16,"note":1},{"size":5}]})", true);
    agrees(set, R"({"flag":{"on":true},"items":[{"size":16},{"size":5,"note":1}]})", false);
    agrees(set, R"({"flag":{"on":true},"items":[{"size":5},{"size":5},{"size":16,"note":1}]})", true);
    constexpr auto map = std::type_identity<Switched<std::optional<std::map<std::string, Item>>>>();
    agrees(map, R"({"flag":{"on":true},"items":{"a":{"size":16,"note":1},"a":{"size":5}}})", true);
    agrees(map, R"({"flag":{"on":true},"items":{"a":{"size":5},"a":{"size":16}}})", false);
}

TEST(Constraints, MergedObjectRule)
{
    // merge_into accepts a patch when reading the merge of the patch into what `t` writes accepts it
    const auto patches = std::array{R"({})",
                                    R"({"host":"b"})",
                                    R"({"port":8080})",
                                    R"({"port":9000,"cert":"y"})",
                                    R"({"cert":null})",
                                    R"({"port":null})",
                                    R"({"cert":null,"port":null})",
                                    R"({"host":null,"z":1})",
                                    R"({"a":1,"b":null})",
                                    R"({"a":null,"b":2,"x":1})",
                                    R"({"x":1,"z":1})",
                                    R"({"x":null,"z":2,"y":null})",
                                    R"({"id":null})",
                                    R"({"id":3,"n":null})"};
    for (const auto* patch : patches)
    {
        static_cast<void>(expect_merge_rule(MergedServer{"a", 8080, {}}, patch));
        static_cast<void>(expect_merge_rule(MergedServer{"a", 9000, "x"}, patch));
        static_cast<void>(expect_merge_rule(MergedEmitted{"a", 8080, "x"}, patch));
        static_cast<void>(expect_merge_rule(MergedChoice{1, {}}, patch));
        static_cast<void>(expect_merge_rule(MergedChoice{{}, 2}, patch));
        static_cast<void>(expect_merge_rule(MergedRequired{1, 2}, patch));
        static_cast<void>(expect_merge_rule(MergedMinimum{0, 1}, patch));
        static_cast<void>(expect_merge_rule(MergedMinimum{3, {}}, patch));
        static_cast<void>(expect_merge_rule(MergedClosed{1, {}}, patch));
        static_cast<void>(expect_merge_rule(MergedClosed{1, 1}, patch));
        static_cast<void>(expect_merge_rule(Contact{.name = "a", .email = "e"}, patch));
    }
}

// NOLINTEND
