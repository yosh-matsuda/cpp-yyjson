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
