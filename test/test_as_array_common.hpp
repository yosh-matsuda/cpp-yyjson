#pragma once

#include "test_common.hpp"
#include "test_validation.hpp"

// NOLINTBEGIN

// `yyjson::as_array` reads and writes a struct as a JSON array whose elements are its fields in the order of their
// declarations
struct Point
{
    int x = 0;
    int y = 0;
    bool operator==(const Point&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Point> = yyjson::annotate(yyjson::as_array);
// positions at the end that the write leaves out when empty, and a keyword of a position
struct Rule
{
    int level = 0;
    std::optional<std::string> name;
    std::optional<int> value;
    bool operator==(const Rule&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Rule> =
    yyjson::annotate(yyjson::as_array, yyjson::field("level", yyjson::minimum(0)));
// elements after the positions kept in a field, which constrains them
struct Series
{
    std::string label;
    std::vector<double> values;
    bool operator==(const Series&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Series> =
    yyjson::annotate(yyjson::as_array, yyjson::field("values", yyjson::extra_items, yyjson::items(yyjson::minimum(0))));
// no elements after the positions, and a position that is always required
struct Closed
{
    int a = 0;
    int b = 2;
    int c = 3;
    bool operator==(const Closed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Closed> =
    yyjson::annotate(yyjson::as_array, yyjson::items(false), yyjson::field("b", yyjson::required));
// a recursive struct
struct Node
{
    std::string name;
    std::vector<Node> children;
    bool operator==(const Node&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Node> =
    yyjson::annotate(yyjson::as_array, yyjson::field("children", yyjson::extra_items));
// positions that an object could leave out
struct Gap
{
    std::optional<int> a;
    std::optional<int> b;
    bool operator==(const Gap&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Gap> = yyjson::annotate(yyjson::as_array);
class Constructed
{
public:
    Constructed() = default;
    Constructed(int a, std::string b) : a_(a), b_(std::move(b)) {}
    bool operator==(const Constructed&) const = default;

    int a_ = 0;
    std::string b_;
};
template <>
inline constexpr auto yyjson::annotations<Constructed> =
    yyjson::annotate(yyjson::as_array, yyjson::field("a_", yyjson::maximum(9)), yyjson::min_items(2));
VISITABLE_STRUCT(Constructed, b_, a_);
// the keywords of the whole array, which count and check the elements of the array that the read reads
struct Banner
{
    std::string name;
    std::optional<std::string> tag;
    std::vector<std::string> rest;
    bool operator==(const Banner&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Banner> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::min_items(2),
                     yyjson::max_items(4), yyjson::contains(yyjson::min_length(2)), yyjson::max_contains(1));
// the keywords that compare the elements, of which the positions and the elements after them have one type
struct Ranks
{
    int a = 0;
    int b = 0;
    std::vector<int> rest;
    bool operator==(const Ranks&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Ranks> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::unique_items,
                     yyjson::contains(yyjson::minimum(5)), yyjson::min_contains(2), yyjson::max_contains(3));
// positions of several types, whose elements compare as the JSON values
struct Labels
{
    int a = 0;
    std::string b;
    std::vector<int> rest;
    bool operator==(const Labels&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Labels> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::unique_items);
// positions of std::optional, and elements after them that keep null as their value
struct OptionalRanks
{
    std::optional<int> a;
    std::optional<int> b;
    std::vector<std::optional<int>> rest;
    bool operator==(const OptionalRanks&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<OptionalRanks> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::unique_items,
                     yyjson::contains(yyjson::minimum(1)), yyjson::max_contains(1));
// a position that the write leaves out when it is empty and writes as null when it holds an empty nullable
struct Setting
{
    std::string key;
    std::optional<yyjson::nullable<int>> value;
    bool operator==(const Setting&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Setting> = yyjson::annotate(yyjson::as_array);
// the keywords of the count of the elements, which count the elements that the read ignores too
struct Envelope
{
    int version = 0;
    std::optional<std::string> name;
    bool operator==(const Envelope&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Envelope> =
    yyjson::annotate(yyjson::as_array, yyjson::min_items(2), yyjson::max_items(3));
// the keywords of arrays on fields of structs read as arrays, which count and check the elements of the JSON array
struct Panel
{
    Envelope e;
    std::optional<Point> o;
    std::vector<Point> v;
    std::map<std::string, Point> m;
    std::variant<Ranks, std::string> w;
    bool operator==(const Panel&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Panel> = yyjson::annotate(
    yyjson::field("e", yyjson::max_items(2)), yyjson::field("o", yyjson::max_items(1)),
    yyjson::field("v", yyjson::items(yyjson::min_items(2))),
    yyjson::field("m", yyjson::additional_properties(yyjson::max_items(1))),
    yyjson::field("w", yyjson::max_items(3), yyjson::contains(yyjson::maximum(6)), yyjson::max_contains(2)));
VISITABLE_STRUCT(Panel, e, o, v, m, w);
// yyjson::unique_items of a field on a struct read as an array, which names the later of the equal elements
struct Tail
{
    int a = 0;
    std::vector<int> rest;
    bool operator==(const Tail&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Tail> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
struct UniqueTails
{
    Tail t;
    std::vector<Tail> u;
    bool operator==(const UniqueTails&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<UniqueTails> =
    yyjson::annotate(yyjson::field("t", yyjson::unique_items), yyjson::field("u", yyjson::items(yyjson::unique_items)));
// the combinators of the whole array of a struct read as an array, which take the keywords of an array
struct Gated
{
    int a = 0;
    std::vector<int> rest;
    bool operator==(const Gated&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Gated> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::not_(yyjson::min_items(4)),
                     yyjson::any_of(yyjson::max_items(1), yyjson::contains(yyjson::minimum(10))),
                     yyjson::if_then_else(yyjson::if_(yyjson::min_items(3)), yyjson::then(yyjson::unique_items)));
struct GatedHolder
{
    Gated g;
    std::vector<Gated> v;
    std::map<std::string, Gated> m;
    std::optional<Gated> o;
    bool operator==(const GatedHolder&) const = default;
};
VISITABLE_STRUCT(GatedHolder, g, v, m, o);
// the struct where other values are
struct Drawing
{
    Point origin;
    std::optional<Point> end;
    std::vector<Rule> rules;
    std::map<std::string, Series> series;
    std::variant<int, Point> where;
    bool operator==(const Drawing&) const = default;
};
// a struct read as an array whose caster changes the value, at a position of a row that keeps the record of its
// positions
struct Shifted
{
    int v = 0;
    bool operator==(const Shifted&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Shifted> = yyjson::annotate(yyjson::as_array);
template <>
struct yyjson::caster<Shifted>
{
    static Shifted from_json(std::array<int, 1> a) { return {a[0] + 1}; }
    static std::array<int, 1> to_json(const Shifted& s) { return {s.v - 1}; }
};
struct ShiftedRow
{
    double d = 0;
    Shifted s;
    bool operator==(const ShiftedRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ShiftedRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// a range of two elements at most, which throws as `boost::container::static_vector` throws when it is full
class Pair
{
    std::array<double, 2> data{};
    std::size_t size_ = 0;

public:
    static constexpr std::size_t static_capacity = 2;
    static std::size_t capacity() noexcept { return 2; }
    using value_type = double;
    const double* begin() const noexcept { return data.data(); }
    const double* end() const noexcept { return data.data() + size_; }
    double* begin() noexcept { return data.data(); }
    double* end() noexcept { return data.data() + size_; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
    void push_back(double v)
    {
        if (size_ == 2) throw std::length_error("full");
        data[size_++] = v;
    }
    bool operator==(const Pair& other) const { return std::ranges::equal(*this, other); }
};
// a number that its caster reads, whose own keywords reject 2 and more, in a row and in an object
struct BelowTwo
{
    int v = 0;
    bool operator==(const BelowTwo&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<BelowTwo> = yyjson::annotate(yyjson::not_(yyjson::minimum(2)));
template <>
struct yyjson::caster<BelowTwo>
{
    static BelowTwo from_json(int v) { return {v}; }
    static int to_json(const BelowTwo& b) { return b.v; }
};
struct BelowTwoRow
{
    double d = 0;
    BelowTwo b;
    bool operator==(const BelowTwoRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<BelowTwoRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("b", yyjson::minimum(0)));
struct BelowTwoObject
{
    double d = 0;
    BelowTwo b;
    bool operator==(const BelowTwoObject&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<BelowTwoObject> =
    yyjson::annotate(yyjson::field("d", yyjson::minimum(0)), yyjson::field("b", yyjson::minimum(0)));
// an optional whose own caster and keywords read it from a number, in a row
struct OptionalBelowTwoValue
{
    int v = 0;
    bool operator==(const OptionalBelowTwoValue&) const = default;
};
template <>
struct yyjson::caster<OptionalBelowTwoValue>
{
    static OptionalBelowTwoValue from_json(int v) { return {v}; }
    static int to_json(const OptionalBelowTwoValue& b) { return b.v; }
};
using OptionalBelowTwo = std::optional<OptionalBelowTwoValue>;
template <>
inline constexpr auto yyjson::annotations<OptionalBelowTwo> = yyjson::annotate(yyjson::not_(yyjson::minimum(2)));
template <>
struct yyjson::caster<OptionalBelowTwo>
{
    static OptionalBelowTwo from_json(int v) { return OptionalBelowTwoValue{v}; }
    static int to_json(const OptionalBelowTwo& b) { return b ? b->v : 0; }
};
struct OptionalBelowTwoRow
{
    double d = 0;
    OptionalBelowTwo b;
    bool operator==(const OptionalBelowTwoRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<OptionalBelowTwoRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("b", yyjson::minimum(0)));
// a range that its caster reads from a vector, after the positions of a row
struct CastTail : std::vector<int>
{
};
template <>
struct yyjson::caster<CastTail>
{
    static CastTail from_json(std::vector<int> v)
    {
        auto t = CastTail();
        static_cast<std::vector<int>&>(t) = std::move(v);
        return t;
    }
    static std::vector<int> to_json(const CastTail& t) { return t; }
};
struct CastTailRow
{
    double d = 0;
    CastTail t;
    bool operator==(const CastTailRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<CastTailRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)),
                     yyjson::field("t", yyjson::extra_items, yyjson::items(yyjson::minimum(0))));
// a class that its caster reads in place as a field, and by value elsewhere
struct InPlaceNull
{
    int v = 7;
    bool operator==(const InPlaceNull&) const = default;
};
template <>
struct yyjson::caster<InPlaceNull>
{
    static InPlaceNull from_json(const yyjson::reader::const_value_ref& j)
    {
        return j.is_null() ? InPlaceNull{-1} : InPlaceNull{static_cast<int>(*j.as_sint())};
    }
    static void from_json(InPlaceNull& n, const yyjson::reader::const_value_ref& j)
    {
        n.v = j.is_null() ? n.v + 10 : static_cast<int>(*j.as_sint());
    }
    static int to_json(const InPlaceNull& n) { return n.v; }
};
struct InPlaceNullRow
{
    double d = 0;
    InPlaceNull x;
    bool operator==(const InPlaceNullRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceNullRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));

namespace
{
    template <typename F>
    yyjson::bad_cast bad_cast_of(F&& f)
    {
        try
        {
            f();
        }
        catch (const yyjson::bad_cast& e)
        {
            return e;
        }
        ADD_FAILURE() << "no exception";
        return yyjson::bad_cast("no exception");
    }

    // every read of `json` gives `expected`, with a document and without one, and into a value; `strict` tells
    // whether `yyjson::strict` reads it too, and `direct` whether the reader without a document reads it
    template <typename T>
    void expect_read(std::string_view json, const T& expected, bool strict = true, std::optional<bool> direct = true)
    {
        EXPECT_EQ(yyjson::read<T>(json), expected) << json;
        EXPECT_EQ(yyjson::read(json).cast<T>(), expected) << json;
        EXPECT_EQ(yyjson::value(yyjson::read(json)).cast<T>(), expected) << json;
        const auto read = expect_direct_read<T>(json);
        EXPECT_TRUE(!direct || read == *direct || !reads_directly) << json;
        if constexpr (std::copyable<T>)
        {
            const auto into = expect_read_into(T(), json);
            EXPECT_TRUE(!direct || into == *direct || !reads_directly) << json;
            static_cast<void>(expect_merge_into(T(), json));
        }
        if (strict)
        {
            EXPECT_EQ(yyjson::read<T>(json, yyjson::strict), expected) << json;
            EXPECT_EQ(yyjson::read(json).cast<T>(yyjson::strict), expected) << json;
            auto into = T();
            yyjson::read_into(json, into, yyjson::strict);
            EXPECT_EQ(into, expected) << json;
        }
        else
        {
            EXPECT_THROW((void)yyjson::read<T>(json, yyjson::strict), yyjson::bad_cast) << json;
            EXPECT_THROW((void)yyjson::read(json).cast<T>(yyjson::strict), yyjson::bad_cast) << json;
        }
    }

    // every read of `json` under the read policies `ps` throws `bad_cast` with `message`, about the
    // value at `path`; the reader without a document leaves it to the document; `merge_into` follows the merge of
    // `json` into what T() writes
    template <typename T, typename... Ps>
    void expect_rejected(std::string_view json, const expected_text& message, std::string_view path, Ps... ps)
    {
        const auto check = [&](const yyjson::bad_cast& e) {
            expect_text(what_without_position(e), message, json);
            EXPECT_EQ(e.path(), path) << json;
        };
        check(bad_cast_of([&] { (void)yyjson::read<T>(json, ps...); }));
        check(bad_cast_of([&] {
            auto t = T();
            yyjson::read_into(json, t, ps...);
        }));
        check(bad_cast_of([&] { (void)yyjson::read(json).cast<T>(ps...); }));
        check(bad_cast_of([&] { (void)yyjson::value(yyjson::read(json)).cast<T>(ps...); }));
        if constexpr (sizeof...(Ps) == 0)
        {
            if (writes_no_member<T>())
                check(bad_cast_of([&] {
                    auto t = T();
                    yyjson::merge_into(json, t);
                }));
            else
                static_cast<void>(expect_merge_rule(T(), json));
            EXPECT_FALSE(read_directly<T>(json, yyjson::ReadFlag::NoFlag).has_value()) << json;
        }
    }

    // writing gives `json` with and without a document, and `yyjson::strict` reads it back
    template <typename T>
    void expect_written(const T& t, std::string_view json)
    {
        EXPECT_EQ(yyjson::write(t), json);
        EXPECT_EQ(yyjson::value(t).write(), json);
        expect_direct_write(t);
        if constexpr (std::equality_comparable<T>)
        {
            EXPECT_EQ(yyjson::read<T>(json, yyjson::strict), t) << json;
        }
    }

    // every write of `t` throws `write_error` whose message holds `message`
    template <typename T>
    void expect_unwritable(const T& t, std::string_view message)
    {
        const auto check = [&](auto&& write) {
            try
            {
                write();
                ADD_FAILURE() << "no exception: " << message;
            }
            catch (const yyjson::write_error& e)
            {
                EXPECT_NE(std::string_view(e.what()).find(message), std::string_view::npos) << e.what();
                EXPECT_EQ(e.code(), yyjson::WriteErrorCode::InvalidValueType);
            }
        };
        check([&] { (void)yyjson::write(t); });
        check([&] { (void)yyjson::value(t); });
        check([&] {
            auto out = std::string();
            yyjson::write(t, out);
        });
        check([&] {
            auto arr = yyjson::array();
            arr.emplace_back(t);
        });
        check([&] {
            auto obj = yyjson::object();
            obj.emplace("k", t);
        });
        expect_direct_write(t);
    }
}  // namespace

// NOLINTEND
