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

    struct DocumentString
    {
        std::string value;
    };

#ifdef CPPYYJSON_TEST_PARSER_BYTES
    struct StorageRange : std::vector<int>
    {
    };
#endif

    template <typename T>
    struct PartialRecord
    {
        T field;
        int id;
    };

    struct CheckedRow
    {
        std::vector<int> numbers;
    };

    struct TranslatedRows
    {
        std::vector<CheckedRow> rows;
        static inline int calls = 0;
    };

    struct RequiredRecord
    {
        TranslatedRows field;
        int id;
    };

    struct SiblingRecord
    {
        TranslatedRows field;
        std::vector<int> other;
    };

    struct WrappedChoice
    {
        PartialRecord<std::variant<std::string, TupleScalar>> inner;
    };

    struct ThrowingChoice
    {
        static inline int calls = 0;
    };

    struct CheckedMatrix
    {
        std::vector<std::vector<int>> values;
        std::vector<std::vector<int>> prefixed;
        std::vector<std::vector<int>> bounded;
    };
}  // namespace

template <>
struct yyjson::caster<DocumentString>
{
    static DocumentString from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<std::string>()}; }
};
template <>
inline constexpr auto yyjson::annotations<CheckedRow> =
    yyjson::annotate(yyjson::field("numbers", yyjson::items(yyjson::maximum(5))));
template <>
struct yyjson::caster<TranslatedRows>
{
    static TranslatedRows from_json(std::vector<CheckedRow> rows)
    {
        ++TranslatedRows::calls;
        return {std::move(rows)};
    }
};
template <>
inline constexpr auto yyjson::annotations<RequiredRecord> = yyjson::annotate(yyjson::field("id", yyjson::required));
template <>
inline constexpr auto yyjson::annotations<SiblingRecord> =
    yyjson::annotate(yyjson::field("other", yyjson::items(yyjson::minimum(0))));
template <>
inline constexpr auto yyjson::annotations<CheckedMatrix> =
    yyjson::annotate(yyjson::field("values", yyjson::items(yyjson::items(yyjson::minimum(-2), yyjson::maximum(5)))),
                     yyjson::field("prefixed", yyjson::prefix_items(yyjson::min_items(1)),
                                   yyjson::items(yyjson::items(yyjson::maximum(5)))),
                     yyjson::field("bounded", yyjson::items(yyjson::min_items(2), yyjson::items(yyjson::maximum(5)))));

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
inline constexpr auto yyjson::annotations<WrappedChoice> =
    yyjson::annotate(yyjson::transparent, yyjson::field("inner", yyjson::min_properties(3)));
template <>
struct yyjson::caster<ThrowingChoice>
{
    static ThrowingChoice from_json(int value)
    {
        ++ThrowingChoice::calls;
        if (value == 0) throw yyjson::detail::recursion_limit_error("depth");
        throw std::logic_error("choice");
    }
};
template <>
inline constexpr auto yyjson::annotations<BoundedSink> =
    yyjson::annotate(yyjson::items(yyjson::minimum(0), yyjson::maximum(5)));

TEST(DirectReader, NestedIntegerItems)
{
    const auto check = [](std::string_view input, std::string_view path, bool direct) {
        SCOPED_TRACE(input);
        try
        {
            (void)yyjson::detail::cast_text<CheckedMatrix>(input, yyjson::ReadFlag::NoFlag);
            FAIL();
        }
        catch (const yyjson::bad_cast& expected)
        {
            ASSERT_EQ(expected.path(), path);
            ASSERT_TRUE(expected.position());
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            parses = {};
#else
            (void)direct;
#endif
            try
            {
                (void)yyjson::read<CheckedMatrix>(input);
                FAIL();
            }
            catch (const yyjson::bad_cast& actual)
            {
                EXPECT_EQ(actual.kind(), expected.kind());
                EXPECT_EQ(actual.keyword(), expected.keyword());
                EXPECT_EQ(actual.message(), expected.message());
                EXPECT_STREQ(actual.what(), expected.what());
                EXPECT_EQ(actual.path(), path);
                EXPECT_EQ(actual.position(), expected.position());
#ifdef CPPYYJSON_TEST_PARSER_BYTES
                if (direct)
                {
                    EXPECT_EQ(parses.attempts, 0u);
                }
#endif
            }
        }
    };
    check(R"({"values":[[6,7],[-3]]})", "/values/0/0", true);
    check("{\"values\":[ [],\n [ 1, -3 ], [6] ]}", "/values/1/1", true);
    check(R"({"values":[[1],[],[4,5,6]]})", "/values/2/2", true);
    check(R"({"prefixed":[[9],[1,8]]})", "/prefixed/1/1", true);
    check(R"({"bounded":[[1]]})", "/bounded/0", false);
    EXPECT_THROW((void)yyjson::read<CheckedMatrix>(R"({"values":[[6]],"bad":})"), yyjson::read_error);
}

TEST(DirectReader, NumericItemsInTranslatorArgument)
{
    using Record = PartialRecord<TranslatedRows>;
    constexpr std::string_view input = R"({"field":[{"numbers":[1,2]},{"numbers":[4,6]}],"id":3})";
    for (const auto op : {0, 1, 2})
    {
        SCOPED_TRACE(op);
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        parses = {};
#endif
        TranslatedRows::calls = 0;
        Record dest{};
        try
        {
            if (op == 0) (void)yyjson::read<Record>(input);
            if (op == 1) yyjson::read_into(input, dest);
            if (op == 2) yyjson::merge_into(input, dest);
            FAIL();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), yyjson::error_kind::keyword);
            EXPECT_EQ(e.keyword(), "maximum");
            EXPECT_EQ(e.message(), "the number is greater than the maximum 5");
            EXPECT_EQ(e.path(), "/field/1/numbers/1");
            ASSERT_TRUE(e.position());
            EXPECT_EQ(e.position()->pos, input.find('6'));
            EXPECT_EQ(TranslatedRows::calls, 0);
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            EXPECT_EQ(parses.attempts, 0u);
#endif
        }
    }
    TranslatedRows::calls = 0;
    EXPECT_THROW((void)yyjson::read<std::vector<TranslatedRows>>(R"([[{"numbers":[1]}],[{"numbers":[6]}]])"),
                 yyjson::bad_cast);
    EXPECT_EQ(TranslatedRows::calls, 1);
    EXPECT_THROW((void)yyjson::read<Record>(R"({"field":[{"numbers":[6]}],"id":})"), yyjson::read_error);
}

TEST(DirectReader, DeferredTranslatorErrors)
{
    using Record = PartialRecord<TranslatedRows>;
    const auto check = [](auto read, yyjson::error_kind kind, std::string_view path, std::string_view keyword) {
        try
        {
            read();
            FAIL();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), kind);
            EXPECT_EQ(e.path(), path);
            EXPECT_EQ(e.keyword(), keyword);
        }
    };
    constexpr std::string_view sibling = R"({"field":[{"numbers":[2]}],"other":[-1]})";
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    parses = {};
#endif
    check([&] { (void)yyjson::read<SiblingRecord>(sibling); }, yyjson::error_kind::keyword, "/other/0", "minimum");
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    EXPECT_EQ(parses.largest, sibling.size());
#endif
    constexpr std::string_view missing = R"({"field":[{"numbers":[6]}]})";
    check([&] { (void)yyjson::read<RequiredRecord>(missing); }, yyjson::error_kind::missing_key, "", "");
    check([&] { (void)yyjson::read<Record>(missing, yyjson::strict); }, yyjson::error_kind::missing_key, "", "");
    using Alternative = std::variant<TranslatedRows, std::vector<std::map<std::string, std::vector<int>>>>;
    EXPECT_EQ(yyjson::read<Alternative>(R"([{"numbers":[6]}])").index(), 1u);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    struct Nested
    {
        static Record from_json(yyjson::json_view v) { return v.cast<Record>(); }
    };
    using Viewed = yyjson::with_caster<Record, Nested>;
    check([&] { (void)yyjson::read<Viewed>(missing); }, yyjson::error_kind::keyword, "/field/0/numbers/0", "maximum");
#endif
}

TEST(DirectReader, FinalVariantField)
{
    const auto check = []<typename Choice>(std::type_identity<Choice>) {
        using Record = PartialRecord<Choice>;
        for (const auto into : {false, true})
        {
            TupleScalar::calls.clear();
            Record record{};
            constexpr std::string_view text = R"({"id":7,"field":42 })";
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            parses = {};
#endif
            if (into)
                yyjson::read_into(text, record);
            else
                record = yyjson::read<Record>(text);
            EXPECT_EQ(record.id, 7);
            EXPECT_EQ(record.field.index(), 1u);
            EXPECT_EQ(TupleScalar::calls, std::vector{42});
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            EXPECT_EQ(parses.documents, 1u);
            EXPECT_EQ(parses.largest, 2u);
#endif
        }
        TupleScalar::calls.clear();
        EXPECT_EQ(yyjson::read<Record>(R"({"id":7,"field":"ok"})").field.index(), 0u);
        EXPECT_TRUE(TupleScalar::calls.empty());
        EXPECT_THROW((void)yyjson::read<Record>(R"({"field":42,"id":})"), yyjson::read_error);
        EXPECT_TRUE(TupleScalar::calls.empty());
        EXPECT_THROW((void)yyjson::read<PartialRecord<Record>>(R"({"id":0,"field":{"id":7,"field":42})"),
                     yyjson::read_error);
        EXPECT_TRUE(TupleScalar::calls.empty());
        EXPECT_THROW((void)yyjson::read<Record>(R"({"id":1,"id":2,"field":42})", yyjson::reject_duplicates),
                     yyjson::bad_cast);
        EXPECT_TRUE(TupleScalar::calls.empty());
        const auto repeated = yyjson::read<Record>(R"({"field":1,"id":7,"field":2})");
        EXPECT_EQ(repeated.field.index(), 1u);
        EXPECT_EQ(TupleScalar::calls, (std::vector{1, 2}));
        TupleScalar::calls.clear();
        EXPECT_EQ(yyjson::read<Record>(R"({"field":42,"id":1e-000000})").field.index(), 1u);
        EXPECT_EQ(TupleScalar::calls, std::vector{42});
        constexpr std::string_view bad = R"({"id":7,"field":false})";
        try
        {
            (void)yyjson::detail::cast_text<Record>(bad, yyjson::ReadFlag::NoFlag);
            FAIL();
        }
        catch (const yyjson::bad_cast& expected)
        {
            try
            {
                (void)yyjson::read<Record>(bad);
                FAIL();
            }
            catch (const yyjson::bad_cast& e)
            {
                EXPECT_EQ(e.kind(), expected.kind());
                EXPECT_EQ(e.path(), "/field");
                EXPECT_EQ(e.position(), expected.position());
                EXPECT_STREQ(e.what(), expected.what());
            }
        }
    };
    check(std::type_identity<std::variant<std::string, TupleScalar>>{});
    check(std::type_identity<yyjson::any_of_variant<std::string, TupleScalar>>{});

    struct WithSibling
    {
        TupleScalar first;
        std::variant<std::string, TupleScalar> last;
    };
    TupleScalar::calls.clear();
    const auto result = yyjson::read<WithSibling>(R"({"first":7,"last":42})");
    EXPECT_EQ(result.first.value, 7);
    EXPECT_EQ(std::get<1>(result.last).value, 42);
    EXPECT_EQ(TupleScalar::calls, (std::vector{7, 42}));
}

TEST(DirectReader, DoesNotRetryFinalVariantCaster)
{
    struct Record
    {
        yyjson::value meta;
        std::variant<std::string, ThrowingChoice> field;
    };
    for (const auto into : {false, true})
    {
        const auto read = [into]<typename T>(T& dest, std::string_view text) {
            if (into)
                yyjson::read_into(text, dest);
            else
                dest = yyjson::read<T>(text);
        };
        WrappedChoice wrapped{};
        TupleScalar::calls.clear();
        EXPECT_THROW(read(wrapped, R"({"id":7,"field":42})"), yyjson::bad_cast);
        EXPECT_EQ(TupleScalar::calls, std::vector{42});

        Record record{};
        ThrowingChoice::calls = 0;
        EXPECT_THROW(read(record, R"({"meta":1e-100000,"field":42})"), std::logic_error);
        EXPECT_EQ(ThrowingChoice::calls, 1);
        ThrowingChoice::calls = 0;
        try
        {
            read(record, R"({"meta":1,"field":0})");
            FAIL();
        }
        catch (const yyjson::detail::recursion_limit_error& e)
        {
            EXPECT_TRUE(e.path().empty());
            EXPECT_FALSE(e.position());
        }
        EXPECT_EQ(ThrowingChoice::calls, 1);
    }
}

TEST(DirectReader, ContainerFieldPathsAndMerges)
{
    using Strings = std::vector<DocumentString>;
    using Map = std::map<std::string, DocumentString>;
    using Record = PartialRecord<Map>;
    const auto check = []<typename C>(std::type_identity<C>, std::string_view input, std::string_view path) {
        using T = PartialRecord<C>;
        try
        {
            (void)yyjson::detail::cast_text<T>(input, yyjson::ReadFlag::NoFlag);
            FAIL();
        }
        catch (const yyjson::bad_cast& expected)
        {
            ASSERT_EQ(expected.path(), path);
            for (const auto into : {false, true})
            {
                T dest{};
                try
                {
                    if (into)
                        yyjson::read_into(input, dest);
                    else
                        (void)yyjson::read<T>(input);
                    FAIL();
                }
                catch (const yyjson::bad_cast& e)
                {
                    EXPECT_EQ(e.kind(), expected.kind());
                    EXPECT_EQ(e.path(), path);
                    EXPECT_EQ(e.position(), expected.position());
                    EXPECT_STREQ(e.what(), expected.what());
                }
            }
        }
    };
    check(std::type_identity<Strings>{}, R"({"field":["a",false],"id":7})", "/field/1");
    check(std::type_identity<Map>{}, R"({"id":7,"field":{"a/b~":42}})", "/field/a~1b~0");
    const auto strings = yyjson::read<PartialRecord<Strings>>(R"({"field":["]","x"],"id":7})");
    ASSERT_EQ(strings.field.size(), 2u);
    EXPECT_EQ(strings.field.front().value, "]");
    EXPECT_EQ(strings.id, 7);
    EXPECT_EQ(yyjson::read<Record>(R"({"field":{"}":"ok"},"id":7})").field.at("}").value, "ok");
    EXPECT_THROW((void)yyjson::read<Record>(R"({"field":{},"field":{},"id":7})", yyjson::reject_duplicates),
                 yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<Record>(R"({"field":{"k":"a","k":"b"},"id":7})", yyjson::reject_duplicates),
                 yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<Record>(R"({"field":{"k":"a"},"id":})"), yyjson::read_error);

    auto record = yyjson::read<Record>(R"({"field":{"a":"first","b":"second"},"id":7})");
    constexpr std::string_view patch = R"({"field":{"a":null,"c":"third"}})";
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    parses = {};
#endif
    yyjson::merge_into(patch, record);
    EXPECT_EQ(record.id, 7);
    EXPECT_FALSE(record.field.contains("a"));
    EXPECT_EQ(record.field.at("b").value, "second");
    EXPECT_EQ(record.field.at("c").value, "third");
#ifdef CPPYYJSON_TEST_PARSER_BYTES
    EXPECT_EQ(parses.largest, patch.size());
#endif
}

#ifdef CPPYYJSON_TEST_PARSER_BYTES
TEST(DirectReader, OneDocumentPerContainerField)
{
    const auto check = []<typename C>(std::type_identity<C>, std::string_view field) {
        using Record = PartialRecord<C>;
        const auto missing = R"({"id":7})";
        parses = {};
        EXPECT_TRUE(yyjson::read<Record>(missing).field.empty());
        EXPECT_EQ(parses.attempts, 0u);

        const auto json = std::string(R"({"field":)") + std::string(field) + R"(,"id":7})";
        parses = {};
        const auto result = yyjson::read<Record>(json);
        EXPECT_EQ(result.id, 7);
        EXPECT_EQ(result.field.size(), 2u);
        EXPECT_EQ(parses.documents, 1u);
        EXPECT_EQ(parses.largest, field.size());

        Record dest{};
        parses = {};
        yyjson::read_into(json, dest);
        EXPECT_EQ(dest.field.size(), 2u);
        EXPECT_EQ(parses.documents, 1u);
        EXPECT_EQ(parses.largest, field.size());
        parses = {};
        yyjson::read_into(missing, dest);
        EXPECT_TRUE(dest.field.empty());
        EXPECT_EQ(parses.attempts, 0u);
    };
    check(std::type_identity<std::vector<DocumentString>>{}, R"(["a","b"])");
    check(std::type_identity<std::deque<DocumentString>>{}, R"(["a","b"])");
    check(std::type_identity<std::map<std::string, DocumentString>>{}, R"({"x":"a","y":"b"})");
    check(std::type_identity<std::unordered_map<std::string, DocumentString>>{}, R"({"x":"a","y":"b"})");

    using Strings = std::vector<DocumentString>;
    using Record = PartialRecord<Strings>;
    using Reader = yyjson::reader::detail::direct_reader;
    static_assert(!Reader::reads_documents<Record>);
    static_assert(Reader::reads_documents<Strings>);
    static_assert(Reader::reads_documents<std::vector<Record>>);
    static_assert(Reader::reads_documents<PartialRecord<BoundedSink>>);
    const auto value = std::string(8192, 'a');
    const auto field = R"([")" + value + R"("])";
    for (const auto& input : {R"({"field":)" + field + R"(,"id":7})", R"({"id":7,"field":)" + field + "}"})
    {
        parses = {};
        const auto result = yyjson::read<Record>(input);
        ASSERT_EQ(result.field.size(), 1u);
        EXPECT_EQ(result.field[0].value, value);
        EXPECT_EQ(parses.attempts, 1u);
        EXPECT_EQ(parses.largest, field.size());
    }
}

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

#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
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
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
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
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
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
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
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
