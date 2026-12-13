#include <gtest/gtest.h>
#include "cpp_yyjson.hpp"
#ifdef CPPYYJSON_TEST_PARSER_BYTES
#include "read_probe.hpp"
using read_probe::parses;
#endif

namespace
{
    struct BoundedSink
    {
        using value_type = int;
        static inline std::vector<int> delivered;
        void push_back(int v) { delivered.push_back(v); }
    };

    struct TupleScalar
    {
        int value;
        static inline std::vector<int> calls;
    };

    using ShortTuple = std::tuple<TupleScalar, int>;
    using LongTuple = std::tuple<int, int, int>;
    using TupleElement = std::variant<ShortTuple, LongTuple>;

    struct CountedObject
    {
        static inline int constructions;
        int value = ++constructions;
    };

    struct TupleSink
    {
        using value_type = TupleElement;
        static inline std::vector<std::pair<std::size_t, int>> delivered;
        void push_back(const TupleElement& e)
        {
            const auto v = e.index() == 0 ? std::get<0>(std::get<0>(e)).value : std::get<2>(std::get<1>(e));
            delivered.emplace_back(e.index(), v);
        }
    };

#ifdef CPPYYJSON_TEST_PARSER_BYTES
    struct DocumentString
    {
        std::string value;
    };

    template <typename T>
    struct PartialRecord
    {
        T field;
        int id;
    };

    struct StorageRange : std::vector<int>
    {
    };
#endif
}  // namespace

#ifdef CPPYYJSON_TEST_PARSER_BYTES
template <>
struct yyjson::caster<DocumentString>
{
    static DocumentString from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<std::string>()}; }
};
#endif

template <>
struct yyjson::array_sink<BoundedSink>
{
    using value_type = int;
    static void append(BoundedSink& out, value_type v) { out.push_back(v); }
};
template <>
struct yyjson::array_sink<TupleSink>
{
    using value_type = TupleElement;
    static void append(TupleSink& out, const value_type& v) { out.push_back(v); }
};
template <>
struct yyjson::caster<TupleScalar>
{
    static TupleScalar from_json(int i)
    {
        TupleScalar::calls.push_back(i);
        return {i};
    }
};
template <>
inline constexpr auto yyjson::annotations<BoundedSink> =
    yyjson::annotate(yyjson::items(yyjson::minimum(0), yyjson::maximum(5)));

#ifdef CPPYYJSON_TEST_PARSER_BYTES
TEST(DirectReader, DistinguishesFieldDocumentsFromWholeInput)
{
    constexpr std::string_view input = R"({"field":[1,2],"id":3})";
    parses = {};
    (void)yyjson::read(input);
    ASSERT_EQ(parses.documents, 1u);
    ASSERT_EQ(parses.largest, input.size());

    parses = {};
    const auto record = yyjson::read<PartialRecord<StorageRange>>(input);
    EXPECT_EQ(record.field.size(), 2u);
    EXPECT_EQ(record.id, 3);
    EXPECT_EQ(parses.attempts, 0u);

    for (const auto length : {3u, 8192u})
    {
        const auto value = std::string(length, 'a');
        const auto json = R"({"field":")" + value + R"(","id":3})";
        parses = {};
        const auto result = yyjson::read<PartialRecord<DocumentString>>(json);
        EXPECT_EQ(result.field.value, value);
        EXPECT_EQ(result.id, 3);
        EXPECT_EQ(parses.largest, value.size() + 2);
        EXPECT_EQ(parses.documents, 1u);
    }

    BoundedSink::delivered.clear();
    parses = {};
    EXPECT_EQ(yyjson::read<PartialRecord<BoundedSink>>(input).id, 3);
    EXPECT_EQ(BoundedSink::delivered, (std::vector{1, 2}));
    EXPECT_EQ(parses.largest, input.size());
}

#if !YYJSON_DISABLE_NON_STANDARD
TEST(DirectReader, RetriesOnlyWhenTheInputUsesRelaxedSyntax)
{
    using Record = PartialRecord<StorageRange>;
    constexpr auto flag = yyjson::ReadFlag::AllowTrailingCommas;
    parses = {};
    EXPECT_EQ(yyjson::read<Record>(R"({"field":[1,2],"id":3})", flag).id, 3);
    EXPECT_EQ(parses.attempts, 0u);
    constexpr std::string_view relaxed = R"({"field":[1,2],"id":3,})";
    parses = {};
    EXPECT_EQ(yyjson::read<Record>(relaxed, flag).id, 3);
    EXPECT_EQ(parses.largest, relaxed.size());
}
#endif
#endif

TEST(ArraySink, NumericItemsFailBeforeDelivery)
{
    for (const std::string_view input : {" \n [1,2,-1]", " \n [1,2,6]"})
    {
        BoundedSink::delivered.clear();
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        parses = {};
#endif
        try
        {
            (void)yyjson::detail::cast_text<BoundedSink>(input, yyjson::ReadFlag::NoFlag);
            FAIL();
        }
        catch (const yyjson::bad_cast& expected)
        {
            ASSERT_TRUE(BoundedSink::delivered.empty());
            ASSERT_TRUE(expected.position());
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            ASSERT_GE(parses.requested, input.size());
            parses = {};
#endif
            for (const auto op : {0, 1, 2})
            {
                BoundedSink dest;
                try
                {
                    if (op == 0)
                        (void)yyjson::read<BoundedSink>(input);
                    else if (op == 1)
                        yyjson::read_into(input, dest);
                    else
                        yyjson::merge_into(input, dest);
                    FAIL();
                }
                catch (const yyjson::bad_cast& e)
                {
                    EXPECT_EQ(e.kind(), expected.kind());
                    EXPECT_EQ(e.keyword(), expected.keyword());
                    EXPECT_EQ(e.message(), expected.message());
                    EXPECT_EQ(e.path(), expected.path());
                    EXPECT_EQ(e.position(), expected.position());
                }
                EXPECT_TRUE(BoundedSink::delivered.empty());
            }
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && YYJSON_VERSION_HEX >= 0x000C00
            EXPECT_EQ(parses.attempts, 0u);
#endif
        }
    }
    EXPECT_THROW((void)yyjson::read<BoundedSink>("[6,]"), yyjson::read_error);
    EXPECT_TRUE(BoundedSink::delivered.empty());
    (void)yyjson::read<BoundedSink>("[1,2,3]");
    EXPECT_EQ(BoundedSink::delivered, (std::vector{1, 2, 3}));
}

TEST(ArraySink, ProbingAdjacentTuplesDoesNotDeliver)
{
    TupleScalar::calls.clear();
    TupleSink::delivered.clear();
    EXPECT_THROW((void)yyjson::read<TupleSink>("[[1,2,3],[4,5],[6,7,8],false,                    0]"),
                 yyjson::bad_cast);
    EXPECT_EQ(TupleScalar::calls, (std::vector{4}));
    EXPECT_EQ(TupleSink::delivered, (decltype(TupleSink::delivered){{1, 3}, {0, 4}, {1, 8}}));
}

TEST(DirectReader, DoesNotConstructWrongSizeTuple)
{
    using Rows = std::vector<std::variant<std::monostate, std::tuple<CountedObject, int>, LongTuple>>;
    CountedObject::constructions = 0;
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    parses = {};
#endif
    const auto values = yyjson::read<Rows>("[[1,2,3],[4,5,6],[7,8,9],                                        [0,1,2]]");
    EXPECT_EQ(values.size(), 4u);
    ASSERT_FALSE(values.empty());
    EXPECT_EQ(std::get<LongTuple>(values.front()), (LongTuple{1, 2, 3}));
    EXPECT_EQ(CountedObject::constructions, 0);
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && YYJSON_VERSION_HEX >= 0x000C00
    EXPECT_EQ(parses.attempts, 0u);
#endif
}

TEST(DirectReader, AdjacentTuplesRetainAlternativeOrder)
{
    using Ints = std::tuple<int, int>;
    using Mixed = std::tuple<double, bool>;
    using Strings = std::tuple<std::string, std::string>;
    using Rows = std::vector<std::variant<Ints, std::tuple<long, long>, Mixed, Strings, LongTuple>>;
    const auto pad = std::string(48, ' ');
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    parses = {};
#endif
    const auto values = yyjson::read<Rows>(R"([[4,5],[2.5,true],["]","[{"],[1,2,3],)" + pad + "[8,9]]");
    EXPECT_EQ(values, (Rows{Ints{4, 5}, Mixed{2.5, true}, Strings{"]", "[{"}, LongTuple{1, 2, 3}, Ints{8, 9}}));
    for (std::size_t width = 21; width <= 33; ++width)
    {
        for (const auto* suffix : {"]", R"(\"])"})
        {
            const Strings strings{std::string(width, '[') + suffix, "[{"};
            EXPECT_EQ(yyjson::read<Rows>("[" + std::string(yyjson::write(strings)) + ",[1,2,3]," + pad + "[4,5]]"),
                      (Rows{strings, LongTuple{1, 2, 3}, Ints{4, 5}}));
        }
    }
    using Nested = std::tuple<std::vector<int>, int>;
    using NestedRows = std::vector<std::variant<Nested, std::vector<std::vector<int>>>>;
    EXPECT_EQ(yyjson::read<NestedRows>("[[[1,2,3],4],                        [[5],6]]"),
              (NestedRows{Nested{{1, 2, 3}, 4}, Nested{{5}, 6}}));
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && YYJSON_VERSION_HEX >= 0x000C00
    EXPECT_EQ(parses.attempts, 0u);
#endif
}

TEST(DirectReader, AdjacentTupleFailures)
{
    using Rows = std::vector<std::variant<std::tuple<int, int>, LongTuple>>;
    const auto pad = std::string(48, ' ');
    const auto text = "[[1,2,3],[4,5],[null]," + pad + "[6,7]]";
    try
    {
        (void)yyjson::detail::cast_text<Rows>(text, yyjson::ReadFlag::NoFlag);
        FAIL();
    }
    catch (const yyjson::bad_cast& expected)
    {
        ASSERT_TRUE(expected.position());
        try
        {
            (void)yyjson::read<Rows>(text);
            FAIL();
        }
        catch (const yyjson::bad_cast& actual)
        {
            EXPECT_EQ(actual.kind(), expected.kind());
            EXPECT_EQ(actual.keyword(), expected.keyword());
            EXPECT_EQ(actual.message(), expected.message());
            EXPECT_EQ(actual.path(), expected.path());
            EXPECT_EQ(actual.position(), expected.position());
        }
    }
    EXPECT_THROW((void)yyjson::read<Rows>("[[1,2,3],[4,]," + pad + "[6,7]]"), yyjson::read_error);
}
