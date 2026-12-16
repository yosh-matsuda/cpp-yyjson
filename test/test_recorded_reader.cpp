#include "test_common.hpp"

namespace recorded_test
{
    template <typename T>
    struct RecordedRow
    {
        T value{};
        double d{};
    };

    struct Assigned
    {
        int n = 10;
    };
    using AssignedVariant = std::variant<int, std::vector<Assigned>>;
    template <typename T>
    struct AssignedRow
    {
        T value{AssignedVariant{10}};
        double d{};
    };
    struct AssignedOuter
    {
        RecordedRow<Assigned> c;
    };
    struct RecordedArray
    {
        int n{};
    };
    struct ShiftedArray
    {
        int n{};
    };
    struct RecordedArrays
    {
        std::vector<ShiftedArray> values;
    };
    struct MaybeValue
    {
        int n{};
    };
    using Maybe = std::optional<MaybeValue>;
    struct MaybeRow
    {
        Maybe x;
        double d{};
    };
}  // namespace recorded_test
using namespace recorded_test;

struct CheckedTerm
{
    double coefficient;
    std::vector<unsigned> indices;
};
template <>
inline constexpr auto yyjson::annotations<CheckedTerm> =
    yyjson::annotate(yyjson::as_array, yyjson::min_items(2), yyjson::max_items(5),
                     yyjson::field("indices", yyjson::extra_items, yyjson::items(yyjson::maximum(4294967294u))));

class CheckedTermSink
{
public:
    using value_type = CheckedTerm;
    CheckedTermSink() {}
    CheckedTerm* begin() const { return nullptr; }
    CheckedTerm* end() const { return nullptr; }
    void push_back(CheckedTerm) { ++calls; }
    static inline int calls = 0;
};

struct RegisteredTerms : CheckedTermSink
{
    static inline std::vector<double> delivered;
};
template <>
struct yyjson::array_sink<RegisteredTerms>
{
    using value_type = CheckedTerm;
    static void append(RegisteredTerms&, CheckedTerm term) { RegisteredTerms::delivered.push_back(term.coefficient); }
};

template <typename Range>
struct CheckedTermHolder
{
    Range sink;
    int number;
};
template <typename Range>
inline constexpr auto yyjson::annotations<CheckedTermHolder<Range>> =
    yyjson::annotate(yyjson::field("number", yyjson::minimum(0)));

enum class CheckedSinkTag
{
    done
};
template <>
struct yyjson::caster<CheckedSinkTag>
{
    static CheckedSinkTag from_json(CheckedTermSink) { return CheckedSinkTag::done; }
};

struct CheckedExtraSink
{
    using value_type = unsigned;
    value_type* begin() const { return nullptr; }
    value_type* end() const { return nullptr; }
    void clear() {}
    void push_back(value_type&&) { ++calls; }
    static inline int calls = 0;
};
struct CheckedExtraRow
{
    int head;
    CheckedExtraSink tail;
};
template <>
inline constexpr auto yyjson::annotations<CheckedExtraRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("tail", yyjson::extra_items));

#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD) && CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(RecordedReader, RelaxedSyntaxCanReplayUnregisteredRange)
{
    constexpr auto flag = yyjson::ReadFlag::AllowTrailingCommas;
    CheckedTermSink::calls = 0;
    EXPECT_EQ(yyjson::read<CheckedSinkTag>("[[1,2],[3,4],]", flag), CheckedSinkTag::done);
    EXPECT_EQ(CheckedTermSink::calls, 4);
    CheckedExtraSink::calls = 0;
    EXPECT_EQ(yyjson::read<CheckedExtraRow>("[0,1,2,]", flag).head, 0);
    EXPECT_EQ(CheckedExtraSink::calls, 4);
    constexpr auto object = R"({"sink":[[1,2],[3,4]],})";
    CheckedTermSink::calls = 0;
    (void)yyjson::read<CheckedTermHolder<CheckedTermSink>>(object, flag);
    EXPECT_EQ(CheckedTermSink::calls, 4);
    RegisteredTerms::delivered.clear();
    (void)yyjson::read<CheckedTermHolder<RegisteredTerms>>(object, flag);
    EXPECT_EQ(RegisteredTerms::delivered, (std::vector{1., 3.}));
}
#endif

TEST(RecordedReader, RegisteredRangeUsesAppend)
{
    constexpr auto values = "[[1,2],[3,4]]";
    const auto check = [](auto read) {
        RegisteredTerms::delivered.clear();
        CheckedTermSink::calls = 0;
        read();
        EXPECT_EQ(RegisteredTerms::delivered, (std::vector{1., 3.}));
        EXPECT_EQ(CheckedTermSink::calls, 0);
    };
    check([&] { (void)yyjson::read<RegisteredTerms>(values); });
    check([&] { (void)yyjson::read(values).cast<RegisteredTerms>(); });
    RegisteredTerms terms;
    check([&] { yyjson::read_into(values, terms); });
    check([&] { yyjson::merge_into(values, terms); });
    using Holder = CheckedTermHolder<RegisteredTerms>;
    constexpr auto object = R"({"sink":[[1,2],[3,4]]})";
    check([&] { (void)yyjson::read<Holder>(object); });
    Holder dest{};
    check([&] { yyjson::read_into(object, dest); });
    check([&] { yyjson::merge_into(object, dest); });
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_TRUE(yyjson::reader::detail::direct_reader::reads_documents<std::vector<RegisteredTerms>>);
#endif
#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
    check([] {
        (void)yyjson::read<std::vector<RegisteredTerms>>("[[[1,2],[3,4]],]", yyjson::ReadFlag::AllowTrailingCommas);
    });
#endif
}

TEST(RecordedReader, DoesNotReplaySinkWhenAnotherFieldFails)
{
    constexpr std::string_view j = R"({"sink":[[1,2],[3,4]],"number":-1})";
    using Holder = CheckedTermHolder<RegisteredTerms>;
    RegisteredTerms::delivered.clear();
    EXPECT_THROW((void)yyjson::read<Holder>(j), yyjson::bad_cast);
    EXPECT_EQ(RegisteredTerms::delivered, (std::vector{1., 3.}));
    RegisteredTerms::delivered.clear();
    Holder dest{};
    EXPECT_THROW(yyjson::read_into(j, dest), yyjson::bad_cast);
    EXPECT_EQ(RegisteredTerms::delivered, (std::vector{1., 3.}));
}

TEST(RecordedReader, NumericItemFailureDoesNotReplaySink)
{
    constexpr std::string_view j = "[[1,2],\n [3,4294967295]]";
    CheckedTermSink::calls = 0;
    try
    {
        (void)yyjson::read<CheckedTermSink>(j);
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(CheckedTermSink::calls, 1);
        EXPECT_EQ(e.kind(), yyjson::error_kind::keyword);
        EXPECT_EQ(e.keyword(), "maximum");
        EXPECT_EQ(e.message(), "the number is greater than the maximum 4294967294");
        EXPECT_EQ(e.path(), "/1/1");
        EXPECT_EQ(e.position(), (yyjson::text_position{2, 5, j.find("4294967295")}));
    }
    CheckedTermSink::calls = 0;
    EXPECT_THROW((void)yyjson::read<CheckedTermSink>("[[1,2],null]"), yyjson::bad_cast);
    EXPECT_EQ(CheckedTermSink::calls, 1);
    CheckedTermSink::calls = 0;
    EXPECT_THROW((void)yyjson::read<CheckedTermSink>("[[1,2],[3]]"), yyjson::bad_cast);
    EXPECT_EQ(CheckedTermSink::calls, 1);
#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
    CheckedTermSink::calls = 0;
    EXPECT_THROW((void)yyjson::read<CheckedTermSink>("[[1,2],[3,4294967295],]", yyjson::ReadFlag::AllowTrailingCommas),
                 yyjson::bad_cast);
    EXPECT_EQ(CheckedTermSink::calls, 1);
#endif
}

template <typename T>
inline constexpr auto yyjson::annotations<RecordedRow<T>> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)));
template <typename T>
inline constexpr auto yyjson::annotations<AssignedRow<T>> = yyjson::annotations<RecordedRow<T>>;
template <>
struct yyjson::caster<Assigned>
{
    static Assigned from_json(const yyjson::reader::const_value_ref&) { return {11}; }
    static void from_json(Assigned& value, const yyjson::reader::const_value_ref&) { value.n += 10; }
};
template <>
struct yyjson::caster<AssignedVariant>
{
    static AssignedVariant from_json(const yyjson::reader::const_value_ref&) { return 11; }
    static void from_json(AssignedVariant& value, const yyjson::reader::const_value_ref&) { std::get<0>(value) += 10; }
};
template <>
inline constexpr auto yyjson::annotations<RecordedArray> = yyjson::annotate(yyjson::as_array);
template <>
struct yyjson::caster<RecordedArray>
{
    static RecordedArray from_json(int n) { return {n}; }
};
template <>
inline constexpr auto yyjson::annotations<ShiftedArray> = yyjson::annotate(yyjson::as_array);
template <>
struct yyjson::caster<ShiftedArray>
{
    static ShiftedArray from_json(const std::vector<int>& v) { return {100 + v.at(0)}; }
    static std::vector<int> to_json(const ShiftedArray& v) { return {v.n}; }
};
template <>
inline constexpr auto yyjson::annotations<RecordedArrays> =
    yyjson::annotate(yyjson::field("values", yyjson::items(yyjson::min_items(1))));

template <>
struct yyjson::caster<MaybeValue>
{
    static MaybeValue from_json(int n) { return {n}; }
    static int to_json(const MaybeValue& v) { return v.n; }
};
template <>
struct yyjson::caster<Maybe>
{
    static Maybe from_json(CasterReadValue) { return std::nullopt; }
    static std::optional<int> to_json(const Maybe&) { return std::nullopt; }
};
template <>
inline constexpr auto yyjson::annotations<MaybeRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("x", yyjson::const_(1)), yyjson::field("d", yyjson::multiple_of(0.5)));

TEST(RecordedReader, FieldAssignment)
{
    constexpr std::string_view j = "[7,1]";
    using R = RecordedRow<Assigned>;
    EXPECT_EQ(yyjson::read<R>(j).value.n, yyjson::read(j).cast<R>().value.n);
    using V = AssignedRow<AssignedVariant>;
    using I = AssignedRow<yyjson::indirect<AssignedVariant>>;
    EXPECT_EQ(std::get<0>(yyjson::read<V>(j).value), std::get<0>(yyjson::read(j).cast<V>().value));
    EXPECT_EQ(std::get<0>(*yyjson::read<I>(j).value), std::get<0>(*yyjson::read(j).cast<I>().value));

    constexpr std::string_view patch = R"({"c":[7,1]})";
    auto expected = AssignedOuter{{{37}, 6}};
    auto merged = expected;
    auto replaced = expected;
    yyjson::detail::merge_text(patch, expected, yyjson::ReadFlag::NoFlag);
    yyjson::merge_into(patch, merged);
    EXPECT_EQ(merged.c.value.n, expected.c.value.n);
    yyjson::read_into(patch, replaced);
    EXPECT_EQ(replaced.c.value.n, yyjson::read(patch).cast<AssignedOuter>().c.value.n);
}

TEST(RecordedReader, ArrayCaster)
{
    using R = RecordedRow<RecordedArray>;
    EXPECT_THROW(yyjson::read("[[7],1]").cast<R>(), yyjson::bad_cast);
    EXPECT_THROW(static_cast<void>(yyjson::read<R>("[[7],1]")), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<R>("[7,1]").value.n, 7);
    constexpr std::string_view j = R"({"values":[[1]]})";
    EXPECT_EQ(yyjson::read<RecordedArrays>(j).values.at(0).n, yyjson::read(j).cast<RecordedArrays>().values.at(0).n);
}

TEST(RecordedReader, NullCasterPosition)
{
    constexpr std::string_view j = "[null,1]";
    EXPECT_FALSE(yyjson::read(j).cast<MaybeRow>().x);
    EXPECT_FALSE(yyjson::read<MaybeRow>(j).x);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    using Reader = yyjson::reader::detail::direct_reader;
    const char* first;
    const char* last;
    const auto root = Reader::find_root(j, yyjson::ReadFlag::NoFlag, first, last);
    auto reader = Reader(root, first, last, yyjson::ReadFlag::NoFlag);
    try
    {
        EXPECT_FALSE(reader.read_root<MaybeRow>().x);
    }
    catch (const yyjson::reader::detail::direct_read_unsupported&)
    {
    }
#endif
}

namespace recorded_test
{
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    template <typename T>
    T direct_value(std::string_view j)
    {
        using Reader = yyjson::reader::detail::direct_reader;
        const char* first;
        const char* last;
        const auto root = Reader::find_root(j, yyjson::ReadFlag::NoFlag, first, last);
        auto reader = Reader(root, first, last, yyjson::ReadFlag::NoFlag);
        return reader.read_root<T>();
    }
#endif
    template <typename R>
    struct Pairs
    {
        R m;
    };
    struct Other
    {
        std::optional<int> z;
    };
    struct StringRange : std::vector<double>
    {
        StringRange() = default;
        explicit StringRange(std::string_view) : std::vector<double>{7} {}
    };
}  // namespace recorded_test
template <typename R>
inline constexpr auto yyjson::annotations<Pairs<R>> =
    yyjson::annotate(yyjson::field("m", yyjson::additional_properties(yyjson::multiple_of(0.5))));

TEST(RecordedReader, RangeKinds)
{
    using M = Pairs<std::vector<std::pair<std::string, double>>>;
    using V = std::variant<M, Other>;
    constexpr std::string_view array = R"({"m":[["k",1.0]]})";
    ASSERT_EQ(yyjson::read(array).cast<V>().index(), 0U);
    auto v = yyjson::read<V>(array);
    ASSERT_EQ(v.index(), 0U);
    EXPECT_EQ(std::get<0>(v).m, yyjson::read(array).cast<M>().m);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_THROW(direct_value<V>(array), yyjson::reader::detail::direct_read_unsupported);
#endif
    EXPECT_TRUE(expect_direct_read<V>(R"({"m":{"k":1.0}})"));
    using Map = std::variant<Pairs<std::map<std::string, double>>, Other>;
    EXPECT_EQ(yyjson::read<Map>(array).index(), 1U);
    EXPECT_TRUE(expect_direct_read<Map>(array));
}

TEST(RecordedReader, ElementsFromString)
{
    using V = std::variant<RecordedRow<StringRange>, std::tuple<std::string, int>>;
    constexpr std::string_view j = R"(["s",1])";
    const auto expected = yyjson::read(j).cast<V>();
    ASSERT_EQ(expected.index(), 0U);
    const auto value = yyjson::read<V>(j);
    ASSERT_EQ(value.index(), expected.index());
    EXPECT_EQ(std::get<0>(value).value, std::get<0>(expected).value);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_THROW(direct_value<V>(j), yyjson::reader::detail::direct_read_unsupported);
#endif
}

namespace recorded_test
{
    struct MoveMapRow
    {
        std::map<std::string, std::vector<std::unique_ptr<double>>> m;
        double d{};
    };
    struct CopyProbe
    {
        int n{};
        explicit CopyProbe(int i = 0) : n(i) {}
        CopyProbe(CopyProbe&&) noexcept = default;
        CopyProbe& operator=(CopyProbe&&) noexcept = default;
        CopyProbe(const CopyProbe&) { throw std::runtime_error("copy called"); }
    };
    struct TailRow
    {
        double d{};
        std::vector<std::pair<std::string, double>> rest;
    };
    struct VoidMulti : std::multimap<int, double>
    {
        void emplace(int k, double v) { std::multimap<int, double>::emplace(k, v); }
    };
}  // namespace recorded_test
template <>
inline constexpr auto yyjson::annotations<MoveMapRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)));
VISITABLE_STRUCT(recorded_test::MoveMapRow, m, d);
template <>
struct yyjson::caster<CopyProbe>
{
    static CopyProbe from_json(int n) { return CopyProbe(n); }
    static int to_json(const CopyProbe& v) { return v.n; }
};
template <>
inline constexpr auto yyjson::annotations<TailRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)), yyjson::field("rest", yyjson::extra_items));

TEST(RecordedReader, MoveOnlyElements)
{
    using R = RecordedRow<std::vector<std::unique_ptr<double>>>;
    constexpr std::string_view j = "[[1],1]";
    const auto value = yyjson::read<R>(j);
    const auto expected = yyjson::read(j).cast<R>();
    ASSERT_TRUE(value.value.at(0));
    EXPECT_EQ(*value.value.at(0), *expected.value.at(0));
}

TEST(RecordedReader, MoveOnlyMemberChildren)
{
    constexpr std::string_view j = R"([{"k":[1]},1])";
    const auto value = yyjson::read<MoveMapRow>(j);
    const auto expected = yyjson::read(j).cast<MoveMapRow>();
    ASSERT_TRUE(value.m.at("k").at(0));
    EXPECT_EQ(*value.m.at("k").at(0), *expected.m.at("k").at(0));
}

TEST(RecordedReader, CopiesOfElements)
{
    using R = RecordedRow<std::vector<CopyProbe>>;
    constexpr std::string_view j = "[[7],1]";
    EXPECT_EQ(yyjson::read<R>(j).value.at(0).n, yyjson::read(j).cast<R>().value.at(0).n);
    EXPECT_TRUE(expect_direct_read<RecordedRow<std::vector<double>>>("[[7],1]"));
}

TEST(RecordedReader, PairTail)
{
    constexpr std::string_view j = R"([1,["k",2]])";
    EXPECT_EQ(yyjson::read<TailRow>(j).rest, yyjson::read(j).cast<TailRow>().rest);
}

TEST(RecordedReader, MultiplePairInsertions)
{
    using R = RecordedRow<std::multimap<int, double>>;
    constexpr std::string_view j = "[[[1,2.0],[1,3.0]],1]";
    EXPECT_EQ(yyjson::read<R>(j, yyjson::reject_duplicates).value,
              yyjson::read(j).cast<R>(yyjson::reject_duplicates).value);
}

namespace recorded_test
{
    struct KeyLength
    {
        bool operator()(const std::string& a, const std::string& b) const { return a.size() < b.size(); }
    };
    struct VectorMembers
    {
        std::map<std::string, std::vector<double>, KeyLength> m;
    };
    struct MapElements
    {
        std::deque<decltype(VectorMembers::m)> v;
    };
}  // namespace recorded_test
template <>
inline constexpr auto yyjson::annotations<VectorMembers> =
    yyjson::annotate(yyjson::field("m", yyjson::min_properties(2)));
template <>
inline constexpr auto yyjson::annotations<MapElements> =
    yyjson::annotate(yyjson::field("v", yyjson::items(yyjson::min_properties(2))));

TEST(RecordedReader, ReplacedKey)
{
    auto into = VectorMembers{{{"z", {99}}}};
    constexpr auto json = R"({"m":{"a":[1],"b":[2]}})";
    yyjson::read_into(json, into);
    EXPECT_EQ(into.m, yyjson::read(json).cast<VectorMembers>().m);
}

TEST(RecordedReader, ReplacedNestedKey)
{
    auto into = MapElements{};
    into.v.push_back({{"z", {99}}});
    constexpr auto j = R"({"v":[{"a":[1],"b":[2]}]})";
    yyjson::read_into(j, into);
    EXPECT_EQ(into.v, yyjson::read(j).cast<MapElements>().v);
}

TEST(RecordedReader, VoidPairInsertion)
{
    using R = RecordedRow<VoidMulti>;
    constexpr std::string_view j = "[[[1,2.0],[1,3.0]],1]";
    const auto expected = yyjson::read(j).cast<R>().value;
    EXPECT_EQ(yyjson::read<R>(j).value, expected);
    EXPECT_EQ(yyjson::read<VoidMulti>("[[1,2.0],[1,3.0]]"), expected);
}

namespace recorded_test
{
    struct Bounded : std::vector<double>
    {
        static constexpr std::size_t capacity() noexcept { return 1; }
        void push_back(double d)
        {
            if (size() == capacity()) throw std::length_error("full");
            std::vector<double>::push_back(d);
        }
    };
    struct BoundedRow
    {
        Bounded values;
        double d{};
    };
    struct RejectsOne
    {
        int n{};
    };
    struct ByLength
    {
        bool operator()(const std::string& a, const std::string& b) const { return a.size() < b.size(); }
    };
    struct NamedValues
    {
        std::map<std::string, double, ByLength> m;
    };
}  // namespace recorded_test
template <>
inline constexpr auto yyjson::annotations<BoundedRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("values", yyjson::items(yyjson::multiple_of(0.5))));
template <>
struct yyjson::caster<RejectsOne>
{
    static RejectsOne from_json(int i)
    {
        if (i == 1) throw std::runtime_error("element called");
        return {i};
    }
    static int to_json(const RejectsOne& v) { return v.n; }
};
template <>
inline constexpr auto yyjson::annotations<NamedValues> =
    yyjson::annotate(yyjson::field("m", yyjson::min_properties(2)));

TEST(RecordedReader, BoundedPosition)
{
    using V = std::variant<BoundedRow, std::tuple<std::vector<double>, int>>;
    constexpr std::string_view j = "[[1,2],1]";
    EXPECT_EQ(yyjson::read<V>(j).index(), yyjson::read(j).cast<V>().index());
    EXPECT_THROW(static_cast<void>(yyjson::read<BoundedRow>(j)), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<V>("[[1],1]").index(), 0U);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_THROW(direct_value<BoundedRow>(j), yyjson::reader::detail::direct_read_unsupported);
    EXPECT_THROW(direct_value<BoundedRow>("[[1],1]"), yyjson::reader::detail::direct_read_unsupported);
    EXPECT_EQ(direct_value<RecordedRow<Bounded>>("[[1],1]").value.at(0), 1);
#endif
}

TEST(RecordedReader, FixedElementCount)
{
    using R = RecordedRow<std::array<RejectsOne, 1>>;
    constexpr std::string_view j = "[[1,2],1]";
    EXPECT_THROW(yyjson::read(j).cast<R>(), yyjson::bad_cast);
    EXPECT_THROW(static_cast<void>(yyjson::read<R>(j)), yyjson::bad_cast);
    EXPECT_TRUE(expect_direct_read<R>("[[2],1]"));
}

TEST(RecordedReader, FixedMemberCount)
{
    using R = RecordedRow<std::array<std::pair<std::string, RejectsOne>, 1>>;
    constexpr std::string_view j = R"([{"a":1,"b":2},1])";
    EXPECT_THROW(yyjson::read(j).cast<R>(), yyjson::bad_cast);
    EXPECT_THROW(static_cast<void>(yyjson::read<R>(j)), yyjson::bad_cast);
    EXPECT_TRUE(expect_direct_read<R>(R"([{"a":2},1])"));
}

TEST(RecordedReader, MemberNames)
{
    using V = std::variant<NamedValues, Other>;
    constexpr std::string_view j = R"({"m":{"a":1,"b":2}})";
    const auto expected = yyjson::read(j).cast<V>(yyjson::reject_duplicates);
    const auto v = yyjson::read<V>(j, yyjson::reject_duplicates);
    ASSERT_EQ(v.index(), expected.index());
    EXPECT_EQ(std::get<0>(v).m, std::get<0>(expected).m);
    constexpr std::string_view repeat = R"({"m":{"a":1,"\u0061":2}})";
    EXPECT_EQ(yyjson::read<V>(repeat, yyjson::reject_duplicates).index(),
              yyjson::read(repeat).cast<V>(yyjson::reject_duplicates).index());
    EXPECT_EQ(yyjson::read<V>(repeat).index(), yyjson::read(repeat).cast<V>().index());
}

namespace recorded_test
{
    struct ObservedElement
    {
        std::string text;
        static inline int calls = 0;
    };
    struct BoundedElements : std::vector<ObservedElement>
    {
        static constexpr std::size_t capacity() noexcept { return 1; }
    };
    template <typename R>
    struct LocalElements
    {
        R values;
    };
    template <typename R>
    struct LocalMembers
    {
        R values;
    };
}  // namespace recorded_test
template <>
struct yyjson::caster<ObservedElement>
{
    static ObservedElement from_json(int n)
    {
        ++ObservedElement::calls;
        if (n == 1) throw std::runtime_error("element called");
        return {std::to_string(n)};
    }
    static int to_json(const ObservedElement& e) { return std::stoi(e.text); }
};
template <typename R>
inline constexpr auto yyjson::annotations<LocalElements<R>> =
    yyjson::annotate(yyjson::field("values", yyjson::items(yyjson::minimum(0))));
template <typename R>
inline constexpr auto yyjson::annotations<LocalMembers<R>> =
    yyjson::annotate(yyjson::field("values", yyjson::additional_properties(yyjson::minimum(0))));

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(RecordedReader, NumericItemFailureIsDirect)
{
    using T = LocalElements<std::vector<int>>;
    constexpr std::string_view j = R"({"values":[1, -2, 3]})";
    EXPECT_THROW((void)direct_value<T>(j), yyjson::bad_cast);
    try
    {
        (void)direct_value<LocalElements<std::vector<double>>>(R"({"values":[1, -0.5]})");
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.keyword(), "minimum");
    }
    EXPECT_THROW((void)yyjson::read<T>(R"({"values":[1,-2],})"), yyjson::read_error);
    try
    {
        (void)yyjson::read<T>(R"({"values":[-2],"values":[]})", yyjson::reject_duplicates);
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.kind(), yyjson::error_kind::duplicate);
    }
    try
    {
        (void)yyjson::read<T>(R"({"values":[-2,"x"]})");
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.kind(), yyjson::error_kind::type);
        EXPECT_EQ(e.path(), "/values/1");
    }
}
#endif

template <typename T>
static void expect_size_before_conversion(std::string_view j)
{
    ObservedElement::calls = 0;
    EXPECT_THROW(yyjson::read(j).cast<T>(), yyjson::bad_cast);
    ASSERT_EQ(ObservedElement::calls, 0);
    EXPECT_THROW(static_cast<void>(yyjson::read<T>(j)), yyjson::bad_cast);
    EXPECT_EQ(ObservedElement::calls, 0);
}

TEST(RecordedReader, LocalRangeCardinality)
{
    using E = std::pair<std::string, ObservedElement>;
    constexpr auto members = R"({"values":{"a":1,"b":2}})";
    expect_size_before_conversion<LocalMembers<std::array<E, 1>>>(members);
    expect_size_before_conversion<LocalMembers<E[1]>>(members);
    constexpr auto elements = R"({"values":[1,2]})";
    expect_size_before_conversion<LocalElements<std::array<ObservedElement, 1>>>(elements);
    expect_size_before_conversion<LocalElements<BoundedElements>>(elements);
    expect_size_before_conversion<RecordedRow<BoundedElements>>("[[1,2],1]");
}

namespace recorded_test
{
    struct NestedMembers
    {
        std::map<std::string, std::array<std::pair<std::string, ObservedElement>, 1>> values;
    };
    struct NestedArrays
    {
        std::array<std::array<ObservedElement, 2>, 1> values;
    };
    struct NestedBounded
    {
        std::map<std::string, BoundedElements> values;
    };
    struct BoundedCount : std::vector<int>
    {
        static constexpr std::size_t capacity() noexcept { return 1; }
    };
    struct CountRow
    {
        ObservedElement first;
        BoundedCount count;
        double d{};
    };
}  // namespace recorded_test
template <>
inline constexpr auto yyjson::annotations<NestedMembers> = yyjson::annotate(
    yyjson::field("values", yyjson::additional_properties(yyjson::additional_properties(yyjson::minimum(0)))));
template <>
inline constexpr auto yyjson::annotations<NestedArrays> =
    yyjson::annotate(yyjson::field("values", yyjson::items(yyjson::items(yyjson::minimum(0)))));
template <>
inline constexpr auto yyjson::annotations<NestedBounded> =
    yyjson::annotate(yyjson::field("values", yyjson::additional_properties(yyjson::items(yyjson::minimum(0)))));
template <>
struct yyjson::caster<BoundedCount>
{
    static BoundedCount from_json(const std::vector<int>& v) { return {{static_cast<int>(v.size())}}; }
};
template <>
inline constexpr auto yyjson::annotations<CountRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)));

TEST(RecordedReader, NestedCardinality)
{
    expect_size_before_conversion<NestedMembers>(R"({"values":{"k":{"a":1,"b":2}}})");
    expect_size_before_conversion<NestedArrays>(R"({"values":[[2,3,4]]})");
    expect_size_before_conversion<NestedBounded>(R"({"values":{"k":[2,3]}})");
}

TEST(RecordedReader, CasterControlsCapacity)
{
    constexpr auto j = "[5,[10,20,30],1]";
    ObservedElement::calls = 0;
    const auto expected = yyjson::read(j).cast<CountRow>().count;
    const auto calls = ObservedElement::calls;
    ObservedElement::calls = 0;
    EXPECT_EQ(yyjson::read<CountRow>(j).count, expected);
    EXPECT_EQ(ObservedElement::calls, calls);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_EQ(direct_value<CountRow>(j).count, expected);
#endif
}
