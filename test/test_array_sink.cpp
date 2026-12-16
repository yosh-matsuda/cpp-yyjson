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

    struct Builder
    {
        std::vector<std::pair<double, std::vector<int>>> terms;
        static inline int deliveries = 0;
        void add(double coefficient, std::vector<int> indices)
        {
            ++deliveries;
            terms.emplace_back(coefficient, std::move(indices));
        }
        void add(double coefficient) { add(coefficient, {}); }
    };

    struct Expression
    {
        Builder terms;
    };

    class Unregistered
    {
        int total = 0;

    public:
        using value_type = int;
        void push_back(int v) { total += v; }
    };

    union Borrowed
    {
        std::string_view last{};
    };

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    struct Views
    {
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
        int count = 0;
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
    };

    template <typename T>
    concept writes = requires(const T& t) { yyjson::write(t); };

    template <typename T>
    concept validates = requires(const T& t) { yyjson::validate(t); };

    template <typename T>
    concept checked_write = requires(const T& t) { yyjson::write(t, yyjson::with_validation); };
}  // namespace

template <>
struct yyjson::array_sink<Builder>
{
    using value_type = std::pair<double, std::vector<int>>;
    static void append(Builder& out, value_type term) { out.add(term.first, std::move(term.second)); }
};
template <>
inline constexpr auto yyjson::annotations<Builder> = yyjson::annotate(yyjson::items(yyjson::min_items(2)));
template <>
struct yyjson::array_sink<Sum>
{
    using value_type = int;
    static void append(Sum& out, value_type v) { out.push_back(v); }
};
template <>
struct yyjson::array_sink<Checked>
{
    using value_type = int;
    static void append(Checked& out, value_type&& v) { out.push_back(v); }
};
template <>
struct yyjson::array_sink<Children>
{
    using value_type = Node;
    static void append(Children& out, const value_type&) { ++out.count; }
};
template <>
struct yyjson::array_sink<BadSink>
{
    using value_type = Unreadable;
    static void append(BadSink&, value_type) {}
};
template <>
struct yyjson::array_sink<Borrowed>
{
    using value_type = const std::string_view;
    static void append(Borrowed& out, value_type v) { out.last = v; }
};
template <>
inline constexpr auto yyjson::annotations<Checked> =
    yyjson::annotate(yyjson::items(yyjson::minimum(0)), yyjson::min_items(2), yyjson::max_items(3),
                     yyjson::unique_items, yyjson::contains(yyjson::const_(2)));

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
template <>
struct yyjson::array_sink<Views>
{
    using value_type = yyjson::json_view;
    static void append(Views&, value_type) {}
};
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
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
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

TEST(ArraySink, AdaptOverloadedBuilder)
{
    static_assert(!std::ranges::range<Builder> && !writes<Builder>);
    static_assert(!yyjson::readable<Unregistered>);
    constexpr auto input = "[[2.5,[3]],[-1,[]]]";
    const decltype(Builder::terms) expected{{2.5, {3}}, {-1, {}}};
    EXPECT_EQ(yyjson::read<Builder>(input).terms, expected);
    EXPECT_EQ(yyjson::read(input).cast<Builder>().terms, expected);
    EXPECT_EQ(yyjson::read<Expression>(R"({"terms":[[2.5,[3]],[-1,[]]]})").terms.terms, expected);
    Builder dest;
    dest.add(9);
    yyjson::read_into(input, dest);
    EXPECT_EQ(dest.terms, expected);
    yyjson::merge_into("[]", dest);
    EXPECT_TRUE(dest.terms.empty());

    using jsoncons::json;
    const auto schema =
        jsoncons::jsonschema::make_json_schema(json::parse(std::string(yyjson::json_schema<Builder>().write())));
    EXPECT_TRUE(schema.is_valid(json::parse(input)));
    EXPECT_FALSE(schema.is_valid(json::parse(R"([[2.5,["bad"]]])")));
    Builder::deliveries = 0;
    EXPECT_THROW((void)yyjson::read<Builder>("[[2.5,[3]],[]]"), yyjson::bad_cast);
    EXPECT_EQ(Builder::deliveries, 0);
}

TEST(ArraySink, DoesNotReplayAcceptedElements)
{
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<std::vector<Sum>>(R"([[1,2],[3,"bad"]])"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1, 2, 3}));
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<Pair>(R"({"a":[1,2],"b":[9]})"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1, 2}));
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    Sum::delivered.clear();
    EXPECT_THROW((void)yyjson::read<FromView>(R"([1,"bad"])"), yyjson::bad_cast);
    EXPECT_EQ(Sum::delivered, (std::vector{1}));
#endif
}
