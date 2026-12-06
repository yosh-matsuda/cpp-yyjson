#include "test_as_array_common.hpp"

// NOLINTBEGIN

// a struct read as an array, which is not an aggregate and which a caster of the user reads, in a row
class PrivatePoint
{
    int x_ = 0;
    int y_ = 0;

public:
    PrivatePoint() = default;
    PrivatePoint(int x, int y) : x_(x), y_(y) {}
    int x() const { return x_; }
    int y() const { return y_; }
    bool operator==(const PrivatePoint&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PrivatePoint> = yyjson::annotate(yyjson::as_array);
template <>
struct yyjson::caster<PrivatePoint>
{
    static PrivatePoint from_json(std::array<int, 2> a) { return {a[0], a[1]}; }
    static std::array<int, 2> to_json(const PrivatePoint& p) { return {p.x(), p.y()}; }
};
struct WriteOnlyPosition : std::vector<double>
{
    WriteOnlyPosition() = default;
    int tag = 0;
};
template <>
inline constexpr auto yyjson::annotations<WriteOnlyPosition> = yyjson::annotate(yyjson::as_array);
VISITABLE_STRUCT(WriteOnlyPosition, tag);
template <>
struct yyjson::caster<WriteOnlyPosition>
{
    static int to_json(const WriteOnlyPosition& value) { return value.tag; }
};
struct WriteOnlyPositionRow
{
    double d = 0;
    WriteOnlyPosition value;
};
template <>
inline constexpr auto yyjson::annotations<WriteOnlyPositionRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("value", yyjson::min_items(2)));
struct PrivatePointRow
{
    double d = 0;
    PrivatePoint p;
    bool operator==(const PrivatePointRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PrivatePointRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// rows that keep the records of their elements, which they cannot copy
struct OwnedRest
{
    OwnedRest() = default;
    double d = 0;
    std::vector<std::unique_ptr<double>> rest;
    bool operator==(const OwnedRest& other) const
    {
        return d == other.d &&
               std::ranges::equal(rest, other.rest, [](const auto& a, const auto& b) { return *a == *b; });
    }
};
template <>
inline constexpr auto yyjson::annotations<OwnedRest> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("rest", yyjson::extra_items));
VISITABLE_STRUCT(OwnedRest, d, rest);
struct NestedOwnedRest
{
    NestedOwnedRest() = default;
    double d = 0;
    std::vector<std::vector<std::unique_ptr<double>>> rest;
};
template <>
inline constexpr auto yyjson::annotations<NestedOwnedRest> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("rest", yyjson::extra_items));
VISITABLE_STRUCT(NestedOwnedRest, d, rest);
// rows that keep the records of a position of bounded and of fixed size
struct PairRow
{
    double d = 0;
    Pair p;
    bool operator==(const PairRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PairRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// a row whose elements after the positions are pairs, which a map would keep, alone and in a field that records it
struct PairTail
{
    double d = 0;
    std::vector<std::pair<std::string, double>> tail;
    bool operator==(const PairTail&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PairTail> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("tail", yyjson::extra_items));
struct PairTailHolder
{
    PairTail p;
    bool operator==(const PairTailHolder&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PairTailHolder> = yyjson::annotate(yyjson::field("p", yyjson::max_items(3)));
// a range that keeps only the last element that it receives, after the positions of a row of at most two elements
class KeepLast
{
public:
    using value_type = int;
    void push_back(int x) { last_.assign(1, x); }
    void clear() { last_.clear(); }
    auto begin() const { return last_.begin(); }
    auto end() const { return last_.end(); }
    bool operator==(const KeepLast&) const = default;

private:
    std::vector<int> last_;
};
struct LastTail
{
    int a = 0;
    KeepLast rest;
    bool operator==(const LastTail&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<LastTail> =
    yyjson::annotate(yyjson::as_array, yyjson::max_items(2), yyjson::field("rest", yyjson::extra_items));
struct FixedRow
{
    double d = 0;
    std::array<double, 2> a{};
    bool operator==(const FixedRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<FixedRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
struct FixedCArrayRow
{
    double d = 0;
    double a[2]{};
    bool operator==(const FixedCArrayRow& other) const { return d == other.d && std::ranges::equal(a, other.a); }
};
template <>
inline constexpr auto yyjson::annotations<FixedCArrayRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
struct FixedCPairsRow
{
    double d = 0;
    std::pair<std::string, double> m[2]{};
    bool operator==(const FixedCPairsRow& other) const { return d == other.d && std::ranges::equal(m, other.m); }
};
template <>
inline constexpr auto yyjson::annotations<FixedCPairsRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
using RecordedFixedPairs = std::array<std::pair<std::string, double>, 2>;
struct FixedPairsRow
{
    double d = 0;
    RecordedFixedPairs m{};
    bool operator==(const FixedPairsRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<FixedPairsRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
struct MatrixRow
{
    double d = 0;
    double m[2][2]{};
    bool operator==(const MatrixRow& other) const
    {
        return d == other.d && std::ranges::equal(m[0], other.m[0]) && std::ranges::equal(m[1], other.m[1]);
    }
};
template <>
inline constexpr auto yyjson::annotations<MatrixRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
struct MatrixRowHolder
{
    MatrixRow r;
    bool operator==(const MatrixRowHolder&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<MatrixRowHolder> = yyjson::annotate(yyjson::field("r", yyjson::max_items(2)));
// a range of pairs that only an array of pairs gives, as it has no member function that takes a key
class PairList
{
    std::vector<std::pair<std::string, double>> data;

public:
    using value_type = std::pair<std::string, double>;
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    std::size_t size() const { return data.size(); }
    void push_back(value_type v) { data.push_back(std::move(v)); }
    bool operator==(const PairList&) const = default;
};
struct PairListRow
{
    double d = 0;
    PairList m;
    bool operator==(const PairListRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PairListRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// a class that a caster of the user reads, whose copy constructor compiles only where it is not called
class OwnedBox
{
    std::vector<std::unique_ptr<double>> items;

public:
    OwnedBox() = default;
    explicit OwnedBox(std::vector<std::unique_ptr<double>> v) : items(std::move(v)) {}
    std::size_t size() const { return items.size(); }
};
template <>
struct yyjson::caster<OwnedBox>
{
    static OwnedBox from_json(std::vector<std::unique_ptr<double>> v) { return OwnedBox(std::move(v)); }
};
struct OwnedBoxRow
{
    OwnedBoxRow() = default;
    double d = 0;
    std::vector<OwnedBox> rest;
};
template <>
inline constexpr auto yyjson::annotations<OwnedBoxRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("rest", yyjson::extra_items));
VISITABLE_STRUCT(OwnedBoxRow, d, rest);
// a class that its caster reads from a JSON value, and in place from a source that the record cannot copy
class OwnedDual
{
    std::vector<std::unique_ptr<double>> items;

public:
    OwnedDual() = default;
    explicit OwnedDual(std::vector<std::unique_ptr<double>> v) : items(std::move(v)) {}
    std::size_t size() const { return items.size(); }
};
template <>
struct yyjson::caster<OwnedDual>
{
    static OwnedDual from_json(const yyjson::reader::const_value_ref& json)
    {
        auto items = std::vector<std::unique_ptr<double>>();
        const auto array = json.as_array();
        for (const auto& e : *array) items.push_back(std::make_unique<double>(*e.as_real()));
        return OwnedDual(std::move(items));
    }
    static void from_json(OwnedDual& d, std::vector<std::unique_ptr<double>> v) { d = OwnedDual(std::move(v)); }
};
struct OwnedDualHolder
{
    OwnedDualHolder() = default;
    double y = 0;
    OwnedDual x;
};
VISITABLE_STRUCT(OwnedDualHolder, y, x);
struct OwnedDualRow
{
    OwnedDualRow() = default;
    double d = 0;
    std::vector<OwnedDualHolder> hs;
};
template <>
inline constexpr auto yyjson::annotations<OwnedDualRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)),
                     yyjson::field("hs", yyjson::items(yyjson::property("y", yyjson::minimum(0)))));
VISITABLE_STRUCT(OwnedDualRow, d, hs);
class OwnedPair
{
    std::vector<std::unique_ptr<double>> items;

public:
    OwnedPair() = default;
    explicit OwnedPair(std::vector<std::unique_ptr<double>> v) : items(std::move(v)) {}
    std::size_t size() const { return items.size(); }
};
template <>
struct yyjson::caster<OwnedPair>
{
    static OwnedPair from_json(std::vector<std::unique_ptr<double>> v) { return OwnedPair(std::move(v)); }
    static void from_json(OwnedPair& p, std::vector<double> v)
    {
        auto items = std::vector<std::unique_ptr<double>>();
        for (const auto x : v) items.push_back(std::make_unique<double>(x));
        p = OwnedPair(std::move(items));
    }
};
struct OwnedPairRow
{
    OwnedPairRow() = default;
    double d = 0;
    std::vector<OwnedPair> rest;
};
template <>
inline constexpr auto yyjson::annotations<OwnedPairRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("rest", yyjson::extra_items));
VISITABLE_STRUCT(OwnedPairRow, d, rest);
// a class that a caster of the user reads, whose template argument is never complete
struct IncompleteTag;
template <typename Tag>
class TaggedName
{
    std::string name_;

public:
    TaggedName() = default;
    explicit TaggedName(std::string n) : name_(std::move(n)) {}
    const std::string& name() const { return name_; }
    bool operator==(const TaggedName&) const = default;
};
template <>
struct yyjson::caster<TaggedName<IncompleteTag>>
{
    static TaggedName<IncompleteTag> from_json(std::string s) { return TaggedName<IncompleteTag>(std::move(s)); }
    static std::string to_json(const TaggedName<IncompleteTag>& n) { return n.name(); }
};
struct TaggedNameRow
{
    double d = 0;
    std::vector<TaggedName<IncompleteTag>> rest;
    bool operator==(const TaggedNameRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TaggedNameRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("rest", yyjson::extra_items));
// a class of the user whose template argument is a complete type that holds an incomplete one
template <typename Tag>
class TaggedNumber
{
    double v_ = 0;

public:
    TaggedNumber() = default;
    explicit TaggedNumber(double v) : v_(v) {}
    double value() const { return v_; }
    bool operator==(const TaggedNumber&) const = default;
};
template <typename Tag>
struct yyjson::caster<TaggedNumber<Tag>>
{
    static TaggedNumber<Tag> from_json(double v) { return TaggedNumber<Tag>(v); }
    static double to_json(const TaggedNumber<Tag>& n) { return n.value(); }
};
struct TaggedNumberRow
{
    double d = 0;
    std::vector<TaggedNumber<std::shared_ptr<IncompleteTag>>> xs;
    bool operator==(const TaggedNumberRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TaggedNumberRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("xs", yyjson::items(yyjson::minimum(0))));
// a range read as an array, which is not an aggregate and which a caster of the user reads, in a row
class PrivateRange
{
    std::vector<double> data;

public:
    PrivateRange() = default;
    explicit PrivateRange(std::vector<double> v) : data(std::move(v)) {}
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    bool operator==(const PrivateRange&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PrivateRange> = yyjson::annotate(yyjson::as_array);
template <>
struct yyjson::caster<PrivateRange>
{
    static PrivateRange from_json(std::vector<double> v) { return PrivateRange(std::move(v)); }
};
struct PrivateRangeRow
{
    double d = 0;
    PrivateRange r;
    bool operator==(const PrivateRangeRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PrivateRangeRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// a class that a caster of the user reads from a null, held by an indirect in a row
struct NullIsZero
{
    int v = 0;
};
template <>
struct yyjson::caster<NullIsZero>
{
    static NullIsZero from_json(std::nullptr_t) { return {}; }
    static int to_json(const NullIsZero& n) { return n.v; }
};
struct IndirectZeroRow
{
    double d = 0;
    std::vector<yyjson::indirect<NullIsZero>> xs;
};
template <>
inline constexpr auto yyjson::annotations<IndirectZeroRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("xs", yyjson::items(yyjson::const_(0))));
// a range that the document reads only from a string, which it cannot fill from an array, in a row
class CsvNumbers
{
    std::vector<double> data;

public:
    using value_type = double;
    CsvNumbers() = default;
    explicit CsvNumbers(std::string_view s) : data(static_cast<std::size_t>(std::ranges::count(s, ',')) + 1, 1.0) {}
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    bool operator==(const CsvNumbers&) const = default;
};
struct CsvRow
{
    double d = 0;
    CsvNumbers nums;
    bool operator==(const CsvRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<CsvRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("nums", yyjson::items(yyjson::minimum(0))));
// a range that the document also reads from a string or a null, in a row
class TextRange
{
    std::vector<double> data;

public:
    using value_type = double;
    TextRange() = default;
    explicit TextRange(std::initializer_list<double> v) : data(v) {}
    explicit TextRange(std::string_view s) : data{static_cast<double>(s.size())} {}
    explicit TextRange(std::nullopt_t) : data{-1.0} {}
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    void push_back(double x) { data.push_back(x); }
    bool operator==(const TextRange&) const = default;
};
struct TextRangeRow
{
    double d = 0;
    TextRange r;
    bool operator==(const TextRangeRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TextRangeRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("r", yyjson::items(yyjson::minimum(0))));
// a range without `push_back` that a caster of the user reads, in a row
class ScaledRange
{
    std::vector<double> data;

public:
    using value_type = double;
    ScaledRange() = default;
    explicit ScaledRange(std::vector<double> v) : data(std::move(v)) {}
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    bool operator==(const ScaledRange&) const = default;
};
template <>
struct yyjson::caster<ScaledRange>
{
    static ScaledRange from_json(std::vector<double> v)
    {
        for (auto& x : v) x *= 10;
        return ScaledRange(std::move(v));
    }
};
struct ScaledRangeRow
{
    double d = 0;
    ScaledRange r;
    bool operator==(const ScaledRangeRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ScaledRangeRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("r", yyjson::items(yyjson::minimum(0))));
// the keywords check the JSON values, which the caster scales, in elements of a row
struct ScaledRangesRow
{
    double d = 0;
    std::vector<ScaledRange> rs;
    bool operator==(const ScaledRangesRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ScaledRangesRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)),
                     yyjson::field("rs", yyjson::items(yyjson::items(yyjson::maximum(5)))));
class ScaledMap
{
    std::map<std::string, double> data;

public:
    using key_type = std::string;
    using mapped_type = double;
    using value_type = std::pair<const std::string, double>;
    ScaledMap() = default;
    explicit ScaledMap(std::map<std::string, double> m) : data(std::move(m)) {}
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    bool operator==(const ScaledMap&) const = default;
};
template <>
struct yyjson::caster<ScaledMap>
{
    static ScaledMap from_json(std::map<std::string, double> m)
    {
        for (auto& [k, x] : m) x *= 10;
        return ScaledMap(std::move(m));
    }
};
struct ScaledMapsRow
{
    double d = 0;
    std::vector<ScaledMap> ms;
    bool operator==(const ScaledMapsRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ScaledMapsRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)),
                     yyjson::field("ms", yyjson::items(yyjson::additional_properties(yyjson::maximum(5)))));
// a position and a field of a class that its caster reads from a null, which the keywords of the struct count
struct NullIsZeroRow
{
    double d = 0;
    NullIsZero x;
};
template <>
inline constexpr auto yyjson::annotations<NullIsZeroRow> = yyjson::annotate(
    yyjson::as_array, yyjson::items(false), yyjson::contains(yyjson::maximum(-1)), yyjson::max_contains(1));
struct NullIsZeroObject
{
    NullIsZero x;
    std::optional<int> y;
};
template <>
inline constexpr auto yyjson::annotations<NullIsZeroObject> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("x", yyjson::maximum(-1))), yyjson::then(yyjson::required("y"))));
struct OptionalZeroRow
{
    double d = 0;
    std::optional<NullIsZero> x;
};
template <>
inline constexpr auto yyjson::annotations<OptionalZeroRow> = yyjson::annotate(
    yyjson::as_array, yyjson::items(false), yyjson::contains(yyjson::maximum(-1)), yyjson::max_contains(1));
struct OptionalZeroObject
{
    std::optional<NullIsZero> x;
    std::optional<int> y;
};
template <>
inline constexpr auto yyjson::annotations<OptionalZeroObject> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("x", yyjson::maximum(-1))), yyjson::then(yyjson::required("y"))));
// an indirect of an optional, whose value a null leaves as a missing key leaves it, in a row and in an object
struct IndirectOptionalRow
{
    double d = 0;
    yyjson::indirect<std::optional<double>> x{std::in_place, 5.0};
    bool operator==(const IndirectOptionalRow& o) const { return d == o.d && *x == *o.x; }
};
template <>
inline constexpr auto yyjson::annotations<IndirectOptionalRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("x", yyjson::minimum(0)));
struct IndirectNegative
{
    yyjson::indirect<std::optional<double>> x{std::in_place, -5.0};
};
template <>
inline constexpr auto yyjson::annotations<IndirectNegative> = yyjson::annotate(yyjson::field("x", yyjson::minimum(0)));
struct InPlaceNullObject
{
    InPlaceNull x;
    std::optional<int> y;
    bool operator==(const InPlaceNullObject&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceNullObject> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("x", yyjson::maximum(0))), yyjson::then(yyjson::required("y"))));
// a class that its caster adds a number to in place as a field
struct InPlaceSum
{
    int v = 10;
    bool operator==(const InPlaceSum&) const = default;
};
template <>
struct yyjson::caster<InPlaceSum>
{
    static InPlaceSum from_json(int v) { return {v}; }
    static void from_json(InPlaceSum& n, int v) { n.v += v; }
    static int to_json(const InPlaceSum& n) { return n.v; }
};
struct InPlaceSumRow
{
    double d = 0;
    InPlaceSum x;
    yyjson::nullable<InPlaceSum> n;
    bool operator==(const InPlaceSumRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceSumRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
struct InPlaceSumObject
{
    InPlaceSum x;
    std::optional<int> y;
    bool operator==(const InPlaceSumObject&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceSumObject> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("x", yyjson::maximum(5))), yyjson::then(yyjson::required("y"))));
// an indirect of an optional of a class of the user, whose value a null leaves for the keywords of the struct
struct IndirectOptionalNumber
{
    yyjson::indirect<std::optional<TaggedNumber<void>>> x{std::in_place, TaggedNumber<void>(5.0)};
    std::optional<int> y;
};
template <>
inline constexpr auto yyjson::annotations<IndirectOptionalNumber> = yyjson::annotate(
    yyjson::if_then_else(yyjson::if_(yyjson::property("x", yyjson::minimum(10))), yyjson::then(yyjson::required("y"))));
// a map with equal keys, which a JSON array of pairs gives, in a row
struct MultiMapRow
{
    double d = 0;
    std::multimap<int, double> m;
    bool operator==(const MultiMapRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<MultiMapRow> = yyjson::annotate(
    yyjson::as_array, yyjson::field("d", yyjson::minimum(0)), yyjson::field("m", yyjson::min_items(1)));

TEST(AsArray, RecordedPositions)
{
    const auto json = "[1,[5,6]]";
    const auto direct = yyjson::read<WriteOnlyPositionRow>(json);
    const auto dom = yyjson::read(json).cast<WriteOnlyPositionRow>();
    EXPECT_EQ(direct.d, 1.0);
    EXPECT_EQ(direct.value, (std::vector<double>{5.0, 6.0}));
    EXPECT_EQ(direct.value.tag, 0);
    EXPECT_EQ(bad_cast_of([] { (void)yyjson::read<WriteOnlyPositionRow>("[1,[5]]"); }).path(), "/1");
    EXPECT_EQ(direct.value, dom.value);
    EXPECT_EQ(direct.value.tag, dom.value.tag);
    // the caster of a position converts it when the row keeps the records of its positions
    const auto row = ShiftedRow{1.0, {8}};
    expect_read<ShiftedRow>("[1.0,[7]]", row, true, std::nullopt);
    expect_read<std::vector<ShiftedRow>>("[[1.0,[7]]]", {row}, true, std::nullopt);
    expect_written(row, "[1.0,[7]]");
    expect_read<PrivatePointRow>("[1.0,[2,3]]", {1.0, {2, 3}});

    // the elements that the record cannot copy
    auto owned = OwnedRest{};
    owned.d = 1.0;
    owned.rest.push_back(std::make_unique<double>(2.0));
    owned.rest.push_back(std::make_unique<double>(3.0));
    EXPECT_EQ(yyjson::read<OwnedRest>("[1.0,2.0,3.0]"), owned);
    EXPECT_EQ(yyjson::read("[1.0,2.0,3.0]").cast<OwnedRest>(), owned);
    for (const auto& nested :
         {yyjson::read<NestedOwnedRest>("[1.0,[2.0]]"), yyjson::read("[1.0,[2.0]]").cast<NestedOwnedRest>()})
    {
        ASSERT_EQ(nested.rest.size(), 1);
        ASSERT_EQ(nested.rest[0].size(), 1);
        EXPECT_EQ(*nested.rest[0][0], 2.0);
    }

    // the size of a position fails before its elements, as the cast of a document checks it first
    auto pair = PairRow{1.0, {}};
    pair.p.push_back(2);
    expect_read<PairRow>("[1.0,[2]]", pair);
    const auto pair_note = std::format("; reading {}", yyjson::detail::type_name<Pair>());
    expect_rejected<PairRow>("[1.0,[1,2,3]]", "expected an array of at most 2 elements at /1" + pair_note, "/1");
    expect_rejected<PairRow>(R"([1.0,["x",2,3]])", "expected an array of at most 2 elements at /1" + pair_note, "/1");
    expect_read<FixedRow>("[1.0,[2,3]]", {1.0, {2, 3}});
    const auto fixed_note = std::format("; reading {}", yyjson::detail::type_name<std::array<double, 2>>());
    expect_rejected<FixedRow>("[1.0,[1,2,3]]", "expected an array of 2 elements at /1" + fixed_note, "/1");
    expect_rejected<FixedRow>(R"([1.0,["x"]])", "expected an array of 2 elements at /1" + fixed_note, "/1");
    expect_read<FixedCArrayRow>("[1.0,[2,3]]", {1.0, {2, 3}});
    const auto c_array_note = std::format("; reading {}", yyjson::detail::type_name<double[2]>());
    expect_rejected<FixedCArrayRow>("[1.0,[1,2,3]]", "expected an array of 2 elements at /1" + c_array_note, "/1");
    expect_rejected<FixedCArrayRow>(R"([1.0,["x"]])", "expected an array of 2 elements at /1" + c_array_note, "/1");
    expect_rejected<FixedCArrayRow>("[1.0,true]", "expected an array, got a boolean at /1" + c_array_note, "/1");
    expect_read<FixedCPairsRow>(R"([1.0,{"a":2,"b":3}])", {1.0, {{"a", 2}, {"b", 3}}});
    const auto c_pairs_note =
        std::format("; reading {}", yyjson::detail::type_name<std::pair<std::string, double>[2]>());
    expect_rejected<FixedCPairsRow>(R"([1.0,{"a":"x"}])", "expected an object of 2 members at /1" + c_pairs_note, "/1");
    expect_read<FixedPairsRow>(R"([1.0,{"a":2,"b":3}])", {1.0, {{{"a", 2}, {"b", 3}}}}, true, std::nullopt);
    const auto pairs_note = std::format("; reading {}", yyjson::detail::type_name<RecordedFixedPairs>());
    expect_rejected<FixedPairsRow>(R"([1.0,{"a":"x"}])", "expected an object of 2 members at /1" + pairs_note, "/1");

    // the positions that the record cannot keep, which a row records only when a keyword counts them, and the
    // variant that holds them; the document reads a row that a field records
    const auto pairs = FixedPairsRow{1.0, {{{"a", 2}, {"b", 3}}}};
    expect_read<FixedPairsRow>(R"([1.0,[["a",2],["b",3]]])", pairs, true, std::nullopt);
    using PairsOrTuple = std::variant<FixedPairsRow, std::tuple<double, std::vector<std::pair<std::string, double>>>>;
    expect_read<PairsOrTuple>(R"([1.0,[["a",2],["b",3]]])", pairs, true, std::nullopt);
    using CPairsOrTuple = std::variant<FixedCPairsRow, std::tuple<double, std::vector<std::pair<std::string, double>>>>;
    EXPECT_EQ(yyjson::read<CPairsOrTuple>(R"([1.0,[["a",2],["b",3]]])").index(), 0);
    const auto matrix = MatrixRow{1.0, {{2, 3}, {4, 5}}};
    expect_read<MatrixRow>("[1.0,[[2,3],[4,5]]]", matrix, true, std::nullopt);
    using MatrixOrTuple = std::variant<MatrixRow, std::tuple<double, std::vector<std::vector<double>>>>;
    expect_read<MatrixOrTuple>("[1.0,[[2,3],[4,5]]]", matrix, true, std::nullopt);
    expect_read<MatrixRowHolder>(R"({"r":[1.0,[[2,3],[4,5]]]})", {matrix}, true, false);
    auto list = PairListRow{1.0, {}};
    list.m.push_back({"a", 2});
    expect_read<PairListRow>(R"([1.0,[["a",2]]])", list, true, std::nullopt);
    expect_rejected<PairListRow>(
        R"([1.0,{"a":2}])",
        std::format("expected an array, got an object at /1; reading {}", yyjson::detail::type_name<PairList>()), "/1");

    // the elements of a class of the user that the record cannot copy, and a range of the user
    for (const auto& boxes :
         {yyjson::read<OwnedBoxRow>("[1.0,[2.0,3.0]]"), yyjson::read("[1.0,[2.0,3.0]]").cast<OwnedBoxRow>()})
    {
        ASSERT_EQ(boxes.rest.size(), 1);
        EXPECT_EQ(boxes.rest[0].size(), 2);
    }
    expect_read<TaggedNumberRow>("[1.0,[2.0]]", {1.0, {TaggedNumber<std::shared_ptr<IncompleteTag>>(2.0)}});
    for (const auto& row : {yyjson::read<OwnedDualRow>(R"([1.0,[{"y":1.0,"x":[2.0]}]])"),
                            yyjson::read(R"([1.0,[{"y":1.0,"x":[2.0]}]])").cast<OwnedDualRow>()})
    {
        ASSERT_EQ(row.hs.size(), 1);
        EXPECT_EQ(row.hs[0].x.size(), 1);
    }

    for (const auto& pairs :
         {yyjson::read<OwnedPairRow>("[1.0,[2.0,3.0]]"), yyjson::read("[1.0,[2.0,3.0]]").cast<OwnedPairRow>()})
    {
        ASSERT_EQ(pairs.rest.size(), 1);
        EXPECT_EQ(pairs.rest[0].size(), 2);
    }
    expect_read<TaggedNameRow>(R"([1.0,"a","b"])",
                               {1.0, {TaggedName<IncompleteTag>("a"), TaggedName<IncompleteTag>("b")}});
    expect_read<PrivateRangeRow>("[1.0,[2,3]]", {1.0, PrivateRange({2, 3})});
    expect_read<MultiMapRow>("[1.0,[[2,3.0],[2,4.0]]]", {1.0, {{2, 3.0}, {2, 4.0}}});
    expect_rejected<IndirectZeroRow>(
        "[1.0,[null]]",
        "the value is not equal to the constant 0 at /1/0; reading an element of an element of IndirectZeroRow",
        "/1/0");
    expect_read<CsvRow>(R"([1.0,"a,b"])", {1.0, CsvNumbers("a,b")}, true, false);
    using CsvOrRows = std::variant<CsvRow, std::vector<std::vector<double>>>;
    EXPECT_EQ(yyjson::read<CsvOrRows>(R"([1.0,"a,b"])").index(), 0);
    EXPECT_EQ(yyjson::read(R"([1.0,"a,b"])").cast<CsvOrRows>().index(), 0);
    expect_read<TextRangeRow>("[1.0,[2.0]]", {1.0, TextRange{2.0}});
    expect_read<TextRangeRow>(R"([1.0,"abc"])", {1.0, TextRange{3.0}}, true, false);
    expect_read<TextRangeRow>("[1.0,null]", {1.0, TextRange{-1.0}}, true, false);
    using TextOrTuple = std::variant<TextRangeRow, std::tuple<double, std::string>>;
    EXPECT_EQ(yyjson::read<TextOrTuple>(R"([1.0,"abc"])").index(), 0);
    EXPECT_EQ(yyjson::read(R"([1.0,"abc"])").cast<TextOrTuple>().index(), 0);
    expect_read<ScaledRangeRow>("[1.0,[2.0,3.0]]", {1.0, ScaledRange({20.0, 30.0})});
    expect_rejected<ScaledRangeRow>(
        "[1.0,[2.0,-3.0]]",
        "the number is less than the minimum 0 at /1/1; reading an element of an element of ScaledRangeRow", "/1/1");
    expect_read<ScaledRangesRow>("[1.0,[[2.0,3.0]]]", {1.0, {ScaledRange({20.0, 30.0})}});
    expect_rejected<ScaledRangesRow>(
        "[1.0,[[2.0,6.0]]]",
        "the number is greater than the maximum 5 at /1/0/1; reading an element of an element of ScaledRangesRow",
        "/1/0/1");
    expect_read<ScaledMapsRow>(R"([1.0,[{"a":2.0}]])", {1.0, {ScaledMap({{"a", 20.0}})}});
    expect_rejected<ScaledMapsRow>(
        R"([1.0,[{"a":6.0}]])",
        "the number is greater than the maximum 5 at /1/0/a; reading an element of an element of ScaledMapsRow",
        "/1/0/a");

    // a null that a caster of the user reads into a value is a JSON null for the keywords of the struct
    expect_rejected<NullIsZeroRow>("[-5.0,null]",
                                   "the array has more than 1 item that satisfies contains; reading NullIsZeroRow", "");
    expect_rejected<NullIsZeroObject>(
        R"({"x":null})",
        "the required key \"y\" is missing; reading the key \"y\" of NullIsZeroObject, which "
        "yyjson::if_then_else requires",
        "");
    expect_rejected<OptionalZeroRow>(
        "[-5.0,null]", "the array has more than 1 item that satisfies contains; reading OptionalZeroRow", "");
    expect_rejected<OptionalZeroObject>(
        R"({"x":null})",
        "the required key \"y\" is missing; reading the key \"y\" of OptionalZeroObject, "
        "which yyjson::if_then_else requires",
        "");
    // a null reads a field as the document reads it: through an indirect, and in place; the record of a number cannot
    // keep the null that an indirect of an optional leaves out of its value, so the document reads it
    expect_read<IndirectOptionalRow>("[1.0,null]", {1.0}, true, false);
    expect_rejected<IndirectNegative>(R"({"x":null})",
                                      "the number is less than the minimum 0 at /x; reading the key \"x\" of "
                                      "IndirectNegative",
                                      "/x");
    expect_read<InPlaceNullRow>("[1.0,null]", {1.0, {17}}, true, std::nullopt);
    expect_read<InPlaceNullObject>(R"({"x":null,"y":1})", {{17}, 1}, true, std::nullopt);
    expect_rejected<IndirectOptionalNumber>(R"({"x":null})",
                                            "the required key \"y\" is missing; reading the key \"y\" of "
                                            "IndirectOptionalNumber, which yyjson::if_then_else requires",
                                            "");
    // a field that its caster reads in place keeps the value of the struct, and the keywords see the JSON value
    expect_read<InPlaceSumRow>("[1.0,3,4]", {1.0, {13}, {InPlaceSum{14}}}, true, std::nullopt);
    expect_read<InPlaceSumObject>(R"({"x":3,"y":1})", {{13}, 1}, true, std::nullopt);
    static_cast<void>(expect_read_into(InPlaceSumObject{{99}, {}}, R"({"x":3,"y":1})"));
    static_cast<void>(expect_read_into(InPlaceSumRow{2.0, {99}, {InPlaceSum{99}}}, "[1.0,3,4]"));
    expect_rejected<InPlaceSumObject>(
        R"({"x":3})",
        "the required key \"y\" is missing; reading the key \"y\" of InPlaceSumObject, which "
        "yyjson::if_then_else requires",
        "");

    // pairs after the positions, which the record of a map cannot keep
    auto pair_tail = PairTail{1.0, {{"a", 2.0}}};
    expect_read<PairTail>(R"([1.0,["a",2.0]])", pair_tail, true, false);
    expect_read<std::vector<PairTail>>(R"([[1.0,["a",2.0]],[2.0]])", {pair_tail, {2.0, {}}}, true, false);
    expect_read<PairTailHolder>(R"({"p":[1.0,["a",2.0]]})", {pair_tail}, true, false);
    expect_rejected<PairTailHolder>(R"({"p":[1.0,["a",2.0],["b",3.0],["c",4.0]]})",
                                    "the array has more items than the maximum 3 at /p; reading the key \"p\" of "
                                    "PairTailHolder",
                                    "/p");
    // the keywords of a row count the elements of the JSON array, not those that the range keeps
    auto last = LastTail{0, {}};
    last.rest.push_back(1);
    expect_read<LastTail>("[0,1]", last);
    expect_rejected<LastTail>("[0,1,2]", "the array has more items than the maximum 2; reading LastTail", "");
    expect_rejected<std::vector<LastTail>>("[[0,1,2]]",
                                           "the array has more items than the maximum 2 at /0; reading LastTail", "/0");
    // the keywords of the type of a field apply with those of the field
    expect_read<std::vector<BelowTwoRow>>("[[0,1]]", {{0, {1}}}, true, std::nullopt);
    expect_rejected<std::vector<BelowTwoRow>>(
        "[[0,3]]", "the value satisfies the subschema of not at /0/1; reading BelowTwo", "/0/1");
    expect_read<std::vector<BelowTwoObject>>(R"([{"d":0,"b":1}])", {{0, {1}}});
    expect_rejected<std::vector<BelowTwoObject>>(
        R"([{"d":0,"b":3}])", "the value satisfies the subschema of not at /0/b; reading BelowTwo", "/0/b");
    expect_read<std::vector<OptionalBelowTwoRow>>("[[0,1]]", {{0, OptionalBelowTwoValue{1}}}, true, false);
    expect_rejected<std::vector<OptionalBelowTwoRow>>(
        "[[0,3]]",
        std::format("the value satisfies the subschema of not at /0/1; reading {}",
                    yyjson::detail::type_name<OptionalBelowTwo>()),
        "/0/1");
    // the keywords of the elements apply to the JSON value of a range that its caster reads
    auto cast_tail = CastTailRow{0, {}};
    cast_tail.t.push_back(1);
    expect_read<CastTailRow>("[0,1]", cast_tail, true, false);
    expect_read<std::vector<CastTailRow>>("[[0,1]]", {cast_tail}, true, false);
    expect_rejected<CastTailRow>(
        "[0,1,-2]", "the number is less than the minimum 0 at /2; reading an element of CastTailRow", "/2");
    expect_rejected<std::vector<CastTailRow>>(
        "[[0,1,-2]]", "the number is less than the minimum 0 at /0/2; reading an element of CastTailRow", "/0/2");
}

// NOLINTEND
