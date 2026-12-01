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
    static Maybe from_json(yyjson::json_view) { return std::nullopt; }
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
#if YYJSON_VERSION_HEX >= 0x000C00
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
#if YYJSON_VERSION_HEX >= 0x000C00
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
#if YYJSON_VERSION_HEX >= 0x000C00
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
#if YYJSON_VERSION_HEX >= 0x000C00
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
