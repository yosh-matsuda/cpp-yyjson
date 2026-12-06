#include <gtest/gtest.h>
#include <jsoncons/json.hpp>
#include <jsoncons_ext/jsonschema/jsonschema.hpp>
#include "cpp_yyjson_schema.hpp"

namespace
{
    struct Sum
    {
        using value_type = int;
        int total = 0;
        static inline std::vector<int> delivered;
        void push_back(int v)
        {
            total += v;
            delivered.push_back(v);
        }
    };

    struct Checked : Sum
    {
    };

    struct Borrowed
    {
        using value_type = const std::string_view;
        std::string_view last;
        void push_back(value_type v) { last = v; }
    };

#if YYJSON_VERSION_HEX >= 0x000C00
    struct Views
    {
        using value_type = yyjson::json_view;
        void push_back(value_type) {}
    };

    struct FromView
    {
        int total;
    };
#endif

    struct FromSink
    {
        int total;
        explicit FromSink(int n) : total(n) {}
    };

    struct Pair
    {
        FromSink a{0};
        FromSink b{0};
    };

    struct Node;
    struct Children
    {
        using value_type = Node;
        int count = 0;
        void push_back(const Node&) { ++count; }
    };
    struct Node
    {
        Children children;
    };

    struct Unreadable
    {
        class Private
        {
            std::string value;
        } field;
        std::vector<Unreadable> next;
    };
    struct BadSink
    {
        using value_type = Unreadable;
        void push_back(value_type) {}
    };

    template <typename T>
    concept writes = requires(const T& t) { yyjson::write(t); };

    template <typename T>
    concept validates = requires(const T& t) { yyjson::validate(t); };

    template <typename T>
    concept checked_write = requires(const T& t) { yyjson::write(t, yyjson::with_validation); };
}  // namespace

template <>
inline constexpr bool yyjson::enable_array_sink<Sum> = true;
template <>
inline constexpr bool yyjson::enable_array_sink<Checked> = true;
template <>
inline constexpr bool yyjson::enable_array_sink<Children> = true;
template <>
inline constexpr bool yyjson::enable_array_sink<BadSink> = true;
template <>
inline constexpr bool yyjson::enable_array_sink<Borrowed> = true;
template <>
inline constexpr auto yyjson::annotations<Checked> =
    yyjson::annotate(yyjson::items(yyjson::minimum(0)), yyjson::min_items(2), yyjson::max_items(3),
                     yyjson::unique_items, yyjson::contains(yyjson::const_(2)));

#if YYJSON_VERSION_HEX >= 0x000C00
template <>
inline constexpr bool yyjson::enable_array_sink<Views> = true;
template <>
struct yyjson::caster<FromView>
{
    static FromView from_json(yyjson::json_view v) { return {v.cast<Sum>().total}; }
};
#endif

template <>
struct yyjson::caster<FromSink> final
{
    static void from_json(FromSink& field, Sum v) { field.total = v.total; }
};
template <>
inline constexpr auto yyjson::annotations<FromSink> = yyjson::annotate(yyjson::min_items(2));

TEST(ArraySink, ReadAndCast)
{
    static_assert(!std::ranges::range<Sum> && !writes<Sum> && !validates<Sum> && !checked_write<Sum>);
    static_assert(yyjson::readable<Sum> && !yyjson::readable<Borrowed>);
    static_assert(!yyjson::readable<BadSink>);
    static_assert(!yyjson::readable<yyjson::one_of_variant<Pair, int>>);
    EXPECT_EQ(yyjson::read<Node>(R"({"children":[{"children":[]}]})").children.count, 1);
#if YYJSON_VERSION_HEX >= 0x000C00
    static_assert(!yyjson::readable<Views> && !yyjson::castable<yyjson::value, Views>);
#endif
    const auto doc = yyjson::read(R"(["one","two"])");
    EXPECT_EQ(doc.cast<Borrowed>().last, "two");
    EXPECT_EQ(yyjson::read<Sum>("[1,2]").total, 3);
    EXPECT_EQ(yyjson::read("[1,2]").cast<Sum>().total, 3);
    EXPECT_EQ(yyjson::array({1, 2}).cast<Sum>().total, 3);
    EXPECT_EQ(yyjson::read<Sum>("[]").total, 0);
    EXPECT_THROW((void)yyjson::read<Sum>("{}"), yyjson::bad_cast);
    Sum result{99};
    yyjson::read_into("[1,2]", result);
    EXPECT_EQ(result.total, 3);
    yyjson::merge_into("[4]", result);
    EXPECT_EQ(result.total, 4);
    EXPECT_EQ(yyjson::json_schema<Sum>().write(), yyjson::json_schema<std::vector<int>>().write());
}

TEST(ArraySink, CheckInputBeforeDelivery)
{
    using jsoncons::json;
    const auto schema =
        jsoncons::jsonschema::make_json_schema(json::parse(std::string(yyjson::json_schema<Checked>().write())));
    EXPECT_TRUE(schema.is_valid(json::parse("[1,2]")));
    EXPECT_EQ(yyjson::read<Checked>("[1,2]").total, 3);
    for (const auto* input : {"[2]", "[1,2,3,4]", "[2,2]", "[3,4]", "[-1,2]"})
    {
        Sum::delivered.clear();
        EXPECT_FALSE(schema.is_valid(json::parse(input)));
        EXPECT_THROW((void)yyjson::read<Checked>(input), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read(input).cast<Checked>(), yyjson::bad_cast);
        EXPECT_TRUE(Sum::delivered.empty());
    }
}

TEST(ArraySink, DoesNotReplayAcceptedElements)
{
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<std::vector<Sum>>(R"([[1,2],[3,"bad"]])"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1, 2, 3}));
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<Pair>(R"({"a":[1,2],"b":[9]})"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1, 2}));
#if YYJSON_VERSION_HEX >= 0x000C00
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<FromView>(R"([1,"bad"])"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1}));
#endif
}
