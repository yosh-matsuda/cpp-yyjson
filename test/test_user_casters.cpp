// Casters of the user for the types that the library otherwise reads by itself, in a program of their own:
// the specializations of `yyjson::caster<std::string>` and `yyjson::caster<float>` apply to every use of the types.
#include <gtest/gtest.h>
#include <array>
#include <cctype>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include "cpp_yyjson.hpp"

template <>
struct yyjson::caster<double>
{
    static int to_json(double d) { return d > 0 ? 101 : 100; }
};

enum class NumberOrName
{
    a = 1,
    b
};
template <>
inline constexpr auto yyjson::annotations<NumberOrName> = yyjson::annotate(yyjson::enum_format::name_or_integer);
template <>
struct yyjson::caster<NumberOrName>
{
    static int to_json(NumberOrName e) { return static_cast<int>(e) + 100; }
};

template <typename T>
struct WrittenNumber
{
    T x{};
};
template <typename T>
inline constexpr auto yyjson::annotations<WrittenNumber<T>> = yyjson::annotate(yyjson::field("x", yyjson::minimum(50)));
struct WrittenName
{
    NumberOrName x{};
};
struct NameFallback
{
    std::optional<int> z;
};
template <>
inline constexpr auto yyjson::annotations<WrittenName> = yyjson::annotate(yyjson::field("x", yyjson::const_("a")));

template <>
struct yyjson::caster<std::string>
{
    static std::string from_json(std::string_view s)
    {
        auto result = std::string(s);
        for (auto& c : result) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return result;
    }
};

template <>
struct yyjson::caster<float>
{
    static float from_json(double d) { return static_cast<float>(d * 2); }
};

template <>
struct yyjson::caster<std::int8_t>
{
    static std::int8_t from_json(int n) { return static_cast<std::int8_t>(n + 10); }
};

TEST(UserCaster, CompactIntegerArray)
{
    EXPECT_EQ(yyjson::read<std::vector<std::int8_t>>("[1,0,-1,4]"), (std::vector<std::int8_t>{11, 10, 9, 14}));
}

using Triple = std::array<int, 3>;
template <>
struct yyjson::caster<Triple>
{
    static std::vector<int> to_json(const Triple& a) { return {a[2], a[1], a[0]}; }
    static std::vector<int> to_json(Triple&&) = delete;
};

using CustomNumber = std::variant<std::uint32_t, float>;
template <>
struct yyjson::caster<CustomNumber>
{
    static int to_json(const CustomNumber& value) { return std::holds_alternative<float>(value) ? 7 : 8; }
};

TEST(UserCaster, NumericArrays)
{
    const auto triples = std::vector<Triple>{{1, 2, 3}};
    EXPECT_EQ(yyjson::write(triples), "[[3,2,1]]");
    const auto values = std::vector<CustomNumber>{1.5F, std::uint32_t{3}};
    EXPECT_EQ(yyjson::write(values), "[7,8]");
    auto out = std::string();
    yyjson::write(values, out);
    EXPECT_EQ(out, "[7,8]");
    yyjson::write(triples, out);
    EXPECT_EQ(out, "[[3,2,1]]");
}

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
struct ReadByteView
{
    static std::int8_t from_json(yyjson::json_view view) { return view.cast<std::int8_t>(); }
};

TEST(UserCaster, IntegerFromView)
{
    using Byte = yyjson::with_caster<std::int8_t, ReadByteView>;
    EXPECT_EQ(*yyjson::read<Byte>("0"), 10);
    EXPECT_EQ(*yyjson::read<Byte>("1"), 11);
    EXPECT_EQ(*yyjson::read<std::vector<Byte>>("[-1,0,1]").front(), 9);
}
#endif

// the floats of a map whose members a keyword counts
struct CountedFloats
{
    std::map<std::string, float> m;
    bool operator==(const CountedFloats&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<CountedFloats> =
    yyjson::annotate(yyjson::field("m", yyjson::max_properties(2)));

struct Strings
{
    std::string s;
    std::optional<std::string> o;
    std::vector<std::string> v;
    std::variant<int, std::string> var;
    std::map<std::string, std::string> m;
    bool operator==(const Strings&) const = default;
};

static_assert(!yyjson::detail::reads_by_default<std::string>);
static_assert(yyjson::detail::reads_by_default<bool>);

TEST(UserCaster, String)
{
    const auto json = std::string_view(R"({"s":"a","o":"b\u0062","v":["c"],"var":"d","m":{"k":"e"}})");
    const auto expected = Strings{"A", "BB", {"C"}, std::string("D"), {{"k", "E"}}};
    EXPECT_EQ(yyjson::read(json).cast<Strings>(), expected);
    EXPECT_EQ(yyjson::read<Strings>(json), expected);
    auto into = Strings{"x", "y", {"z", "w"}, 1, {{"k", "v"}}};
    yyjson::read_into(json, into);
    EXPECT_EQ(into, expected);
    auto merged = Strings{"x", "y", {"z", "w"}, 1, {{"k", "v"}}};
    yyjson::merge_into(json, merged);
    EXPECT_EQ(merged, expected);
    EXPECT_EQ(yyjson::read<std::vector<std::string>>(R"(["a","b"])"), (std::vector<std::string>{"A", "B"}));
}

TEST(UserCaster, Float)
{
    // the reader without a document keeps the members, and the caster still reads each value
    const auto json = std::string_view(R"({"m":{"a":0.25}})");
    const auto expected = CountedFloats{{{"a", 0.5F}}};
    EXPECT_EQ(yyjson::read(json).cast<CountedFloats>(), expected);
    EXPECT_EQ(yyjson::read<CountedFloats>(json), expected);
}

template <>
struct yyjson::caster<long double>
{
    static long double from_json(const yyjson::reader::const_value_ref&) { return 1; }
};

template <typename T>
struct NumberCondition
{
    T s;
    std::optional<int> k;
};
template <typename T>
inline constexpr auto yyjson::annotations<NumberCondition<T>> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("s", yyjson::minimum(2))), yyjson::then(yyjson::required("k"))));

TEST(UserCaster, RecordedNumberCondition)
{
    using R = NumberCondition<long double>;
    using O = NumberCondition<std::optional<long double>>;
    for (const auto* json : {R"({"s":"a"})", R"({"s":3})"})
    {
        EXPECT_THROW(yyjson::read(json).cast<R>(), yyjson::bad_cast);
        EXPECT_THROW(static_cast<void>(yyjson::read<R>(json)), yyjson::bad_cast);
        EXPECT_THROW(yyjson::read(json).cast<O>(), yyjson::bad_cast);
        EXPECT_THROW(static_cast<void>(yyjson::read<O>(json)), yyjson::bad_cast);
        auto out = R{};
        EXPECT_THROW(yyjson::read_into(json, out), yyjson::bad_cast);
    }
    EXPECT_EQ(yyjson::read<R>(R"({"s":3,"k":1})").s, 1);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    constexpr std::string_view j = R"({"m":{"a":0.25}})";
    using Reader = yyjson::reader::detail::direct_reader;
    const char* first;
    const char* last;
    const auto root = Reader::find_root(j, yyjson::ReadFlag::NoFlag, first, last);
    auto reader = Reader(root, first, last, yyjson::ReadFlag::NoFlag);
    EXPECT_EQ(reader.read_root<CountedFloats>(), yyjson::read(j).cast<CountedFloats>());
#endif
}

TEST(UserCaster, WriteOnlyInput)
{
    constexpr auto number = R"({"x":1})";
    EXPECT_THROW(yyjson::read(number).cast<WrittenNumber<double>>(), yyjson::bad_cast);
    EXPECT_THROW(static_cast<void>(yyjson::read<WrittenNumber<double>>(number)), yyjson::bad_cast);
    EXPECT_THROW(yyjson::read(number).cast<WrittenNumber<NumberOrName>>(), yyjson::bad_cast);
    EXPECT_THROW(static_cast<void>(yyjson::read<WrittenNumber<NumberOrName>>(number)), yyjson::bad_cast);
    using V = std::variant<WrittenName, NameFallback>;
    constexpr auto named = R"({"x":"a"})";
    ASSERT_EQ(yyjson::read(named).cast<V>().index(), 0U);
    EXPECT_EQ(yyjson::read<V>(named).index(), yyjson::read(named).cast<V>().index());
}

template <>
struct yyjson::caster<short> final
{
    static void from_json(short& value, int i) { value = static_cast<short>(value + i); }
};

struct NumericPosition
{
    double x{};
    int y{};
    bool flag{};
    short accumulated = 10;
    bool operator==(const NumericPosition&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<NumericPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("x", yyjson::maximum(50)), yyjson::field("y", yyjson::minimum(0)));

TEST(UserCaster, ArrayNumericPosition)
{
    for (const auto* json : {"[1.5,12,true,3]", "[-125.0,0,false,2]"})
    {
        const auto expected = yyjson::read(json).cast<NumericPosition>();
        EXPECT_EQ(yyjson::read<NumericPosition>(json), expected);
        EXPECT_GT(expected.accumulated, 10);
        auto into = NumericPosition{0, 0, false, 42};
        yyjson::read_into(json, into);
        EXPECT_EQ(into, expected);
        auto merged = NumericPosition{0, 0, false, 42};
        yyjson::merge_into(json, merged);
        EXPECT_EQ(merged, expected);
    }
    EXPECT_THROW((void)yyjson::read<NumericPosition>("[51,2,true,2]"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<NumericPosition>("[1,-1,true,2]"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<NumericPosition>("[1,12x,true,2]"), yyjson::read_error);
}
