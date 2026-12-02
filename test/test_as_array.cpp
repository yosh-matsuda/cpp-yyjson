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
// a skipped field is no position
struct Skipping
{
    int a = 0;
    int cache = 7;
    int b = 0;
    bool operator==(const Skipping&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Skipping> =
    yyjson::annotate(yyjson::as_array, yyjson::field("cache", yyjson::skip));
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
// the defaults of missing positions
inline std::string make_name() { return "made"; }
struct Defaulted
{
    int a = 0;
    int b = 5;
    std::optional<std::string> s;
    bool operator==(const Defaulted&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Defaulted> = yyjson::annotate(
    yyjson::as_array, yyjson::field("b", yyjson::default_), yyjson::field("s", yyjson::default_from<make_name>));
// the read policies of the struct itself
struct OwnPolicies
{
    int a = 0;
    int b = 0;
    bool operator==(const OwnPolicies&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<OwnPolicies> =
    yyjson::annotate(yyjson::as_array, yyjson::reject_unknown_keys, yyjson::reject_missing_keys);
// fields that own their values, and nested structs
struct Owning
{
    yyjson::nullable<int> n;
    std::unique_ptr<Point> p;
    yyjson::indirect<Point> i;
    std::optional<Point> o;
    bool operator==(const Owning& other) const
    {
        return n == other.n && ((p == nullptr && other.p == nullptr) || (p && other.p && *p == *other.p)) &&
               *i == *other.i && o == other.o;
    }
};
template <>
inline constexpr auto yyjson::annotations<Owning> = yyjson::annotate(yyjson::as_array);
// a struct of VISITABLE_STRUCT
struct VisitablePoint
{
    int x = 0;
    std::string label;
    std::vector<int> rest;
    bool operator==(const VisitablePoint&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<VisitablePoint> =
    yyjson::annotate(yyjson::as_array, yyjson::field("x", yyjson::maximum(9)),
                     yyjson::field("rest", yyjson::extra_items), yyjson::max_items(4));
VISITABLE_STRUCT(VisitablePoint, x, label, rest);
// a VISITABLE_STRUCT whose order differs from the order of the declarations, and one that is not an aggregate
struct Reordered
{
    int a = 0;
    std::string b;
    int c = 0;
    bool operator==(const Reordered&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Reordered> =
    yyjson::annotate(yyjson::as_array, yyjson::field("c", yyjson::minimum(5)));
VISITABLE_STRUCT(Reordered, b, a, c);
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
struct BannerHolder
{
    Banner shape;
    bool operator==(const BannerHolder&) const = default;
};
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
// a condition of a struct on the count of the elements of a field read as an array
struct PointGate
{
    Point p;
    int k = 0;
    bool operator==(const PointGate&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<PointGate> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("p", yyjson::min_items(3))), yyjson::then(yyjson::required("k"))));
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
// a subschema of yyjson::any_of that no array satisfies, and the keywords of the type with those of a field
struct DeadGate
{
    int a = 0;
    std::vector<int> rest;
    bool operator==(const DeadGate&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeadGate> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items),
                     yyjson::one_of(yyjson::all_of(yyjson::min_items(3), yyjson::max_items(1)), yyjson::max_items(2)));
struct DeadGateHolder
{
    DeadGate d;
    bool operator==(const DeadGateHolder&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeadGateHolder> =
    yyjson::annotate(yyjson::field("d", yyjson::not_(yyjson::max_items(1))));
// a std::optional before a position that the write always writes, which no array can leave out
struct EarlyOptional
{
    std::optional<int> a;
    yyjson::nullable<int> b;
};
template <>
inline constexpr auto yyjson::annotations<EarlyOptional> = yyjson::annotate(yyjson::as_array);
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
struct NoValue
{
    NoValue(int, int) {}
};
struct ArrayUnconvertible
{
    int a;
    std::vector<NoValue> b;
};
template <>
inline constexpr auto yyjson::annotations<ArrayUnconvertible> = yyjson::annotate(yyjson::as_array);

#if FIELD_RFL_ANNOTATIONS
struct[[ = yyjson::as_array, = yyjson::items(false) ]] AnnotatedPair
{
    int a = 0;
    [[= yyjson::minimum(0)]] int b = 0;
    bool operator==(const AnnotatedPair&) const = default;
};
struct[[= yyjson::as_array]] AnnotatedTail
{
    std::string name;
    [[ = yyjson::extra_items, = yyjson::items(yyjson::maximum(9)) ]] std::vector<int> rest;
    bool operator==(const AnnotatedTail&) const = default;
};
struct[[ = yyjson::as_array, = yyjson::max_items(3), = yyjson::unique_items, = yyjson::contains(yyjson::minimum(5)) ]]
    AnnotatedScores
{
    int a = 0;
    [[= yyjson::extra_items]] std::vector<int> rest;
    bool operator==(const AnnotatedScores&) const = default;
};
struct[[ = yyjson::as_array, = yyjson::not_(yyjson::min_items(3)) ]] AnnotatedGate
{
    int a = 0;
    [[= yyjson::extra_items]] std::vector<int> rest;
    bool operator==(const AnnotatedGate&) const = default;
};
struct AnnotatedHolder
{
    [[= yyjson::max_items(1)]] AnnotatedPair p;
    [[= yyjson::contains(yyjson::maximum(1))]] AnnotatedScores s;
    bool operator==(const AnnotatedHolder&) const = default;
};
#endif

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
// the same keywords on a caster that reads in place, and on one that reads a view
struct InPlaceBelowTwo
{
    int v = 0;
    bool operator==(const InPlaceBelowTwo&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceBelowTwo> = yyjson::annotate(yyjson::not_(yyjson::minimum(2)));
template <>
struct yyjson::caster<InPlaceBelowTwo>
{
    static void from_json(InPlaceBelowTwo& b, int v) { b.v = v; }
    static int to_json(const InPlaceBelowTwo& b) { return b.v; }
};
struct InPlaceBelowTwoRow
{
    double d = 0;
    InPlaceBelowTwo b;
    bool operator==(const InPlaceBelowTwoRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<InPlaceBelowTwoRow> = yyjson::annotate(yyjson::as_array);
struct ViewBelowTwo
{
    int v = 0;
    bool operator==(const ViewBelowTwo&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ViewBelowTwo> = yyjson::annotate(yyjson::not_(yyjson::minimum(2)));
template <>
struct yyjson::caster<ViewBelowTwo>
{
    static ViewBelowTwo from_json(yyjson::json_view json) { return {json.cast<int>()}; }
    static int to_json(const ViewBelowTwo& b) { return b.v; }
};
struct ViewBelowTwoRow
{
    double d = 0;
    ViewBelowTwo b;
    bool operator==(const ViewBelowTwoRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ViewBelowTwoRow> = yyjson::annotate(yyjson::as_array);
// a member whose move throws, which `read_into` constructs in place in its element
struct MoveThrows
{
    int v = 0;
    explicit MoveThrows() = default;
    MoveThrows(const MoveThrows&) = default;
    MoveThrows(MoveThrows&&) { throw std::runtime_error("move"); }
    MoveThrows& operator=(MoveThrows&&) = default;
};
template <>
struct yyjson::caster<MoveThrows>
{
    static void from_json(MoveThrows& m, int v) { m.v = v; }
    static int to_json(const MoveThrows& m) { return m.v; }
};
// `explicit` makes `MoveThrowsItem{}` ill-formed, but not `MoveThrowsItem()`
struct MoveThrowsItem
{
    MoveThrows m;
};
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
// a type without a default constructor, which no JSON value reads
struct NoDefault
{
    explicit NoDefault(int) {}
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
// a range whose template argument that is not a type hides its elements from the template arguments, and a row that
// holds rows of unique positions in that range
template <typename T, std::size_t N>
class Buffer
{
    std::vector<T> data_;

public:
    using value_type = T;
    Buffer() = default;
    auto begin() const { return data_.begin(); }
    auto end() const { return data_.end(); }
    auto begin() { return data_.begin(); }
    auto end() { return data_.end(); }
    std::size_t size() const { return data_.size(); }
    void clear() { data_.clear(); }
    void push_back(const T& v) { data_.push_back(v); }
    bool operator==(const Buffer&) const = default;
};
struct KeyA
{
    int a = 0;
    bool operator==(const KeyA&) const = default;
};
struct KeyB
{
    int b = 0;
    bool operator==(const KeyB&) const = default;
};
struct KeyPair
{
    KeyA x;
    KeyB y;
    bool operator==(const KeyPair&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<KeyPair> =
    yyjson::annotate(yyjson::as_array, yyjson::unique_items, yyjson::items(false));
struct BufferRow
{
    int k = 0;
    Buffer<KeyPair, 4> rest;
    bool operator==(const BufferRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<BufferRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
// recursive structs that hold themselves through a pointer, without and with the records of their positions, and a
// row that keeps the record of one
template <typename P>
bool same_chain(const P& a, const P& b)
{
    return a == nullptr ? b == nullptr : b != nullptr && *a == *b;
}
struct Chain
{
    double v = 0;
    std::unique_ptr<Chain> next;
    bool operator==(const Chain& other) const { return v == other.v && same_chain(next, other.next); }
};
template <>
inline constexpr auto yyjson::annotations<Chain> = yyjson::annotate(yyjson::as_array);
struct CheckedChain
{
    double v = 0;
    std::shared_ptr<CheckedChain> next;
    bool operator==(const CheckedChain& other) const { return v == other.v && same_chain(next, other.next); }
};
template <>
inline constexpr auto yyjson::annotations<CheckedChain> =
    yyjson::annotate(yyjson::as_array, yyjson::field("v", yyjson::minimum(0)));
struct ChainRow
{
    double d = 0;
    CheckedChain c;
    bool operator==(const ChainRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ChainRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::minimum(0)));
// a term of a polynomial: a coefficient, then one to four indices, in ranges and in a struct
struct Term
{
    double coefficient = 0;
    std::vector<std::uint32_t> indices;
    bool operator==(const Term&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<Term> =
    yyjson::annotate(yyjson::as_array, yyjson::min_items(2), yyjson::max_items(5),
                     yyjson::field("indices", yyjson::extra_items, yyjson::items(yyjson::maximum(4294967294))));
struct Polynomial
{
    std::vector<Term> terms;
    std::optional<std::vector<Term>> spare;
    bool operator==(const Polynomial&) const = default;
};
// a term whose elements after the coefficient go to a range of a fixed capacity
struct BoundedTerm
{
    double coefficient = 0;
    Pair indices;
    bool operator==(const BoundedTerm&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<BoundedTerm> =
    yyjson::annotate(yyjson::as_array, yyjson::field("indices", yyjson::extra_items));
// a class that takes each term as the read reads it, and that is a range only so that it reads a JSON array
class TermSum
{
public:
    using value_type = Term;
    TermSum() {}
    void push_back(const Term& t)
    {
        ++count;
        coefficients += t.coefficient;
        indices += t.indices.size();
    }
    const Term* begin() const { return nullptr; }
    const Term* end() const { return nullptr; }

    std::size_t count = 0;
    double coefficients = 0;
    std::size_t indices = 0;
};
struct TermSumHolder
{
    TermSum p;
};
struct TermCount
{
    std::size_t count = 0;
};
template <>
struct yyjson::caster<TermCount>
{
    static TermCount from_json(std::vector<Term> rows) { return {rows.size()}; }
};
struct LimitedTerms
{
    TermCount terms;
};
template <>
inline constexpr auto yyjson::annotations<LimitedTerms> =
    yyjson::annotate(yyjson::field("terms", yyjson::max_items(1)));
struct AdjacentTerms
{
    std::vector<Term> rows;
    LimitedTerms limited;
};
struct WrappedTerms
{
    TermCount terms;
};
template <>
inline constexpr auto yyjson::annotations<WrappedTerms> =
    yyjson::annotate(yyjson::transparent, yyjson::field("terms", yyjson::max_items(1)));
struct LabelCount
{
    std::size_t count = 0;
};
template <>
struct yyjson::caster<LabelCount>
{
    static LabelCount from_json(Labels labels) { return {labels.rest.size()}; }
};
struct FieldNumber
{
    int n = 0;
};
template <>
struct yyjson::caster<FieldNumber>
{
    static FieldNumber from_json(int n) { return {n}; }
    static int to_json(const FieldNumber& f) { return f.n; }
};
struct CombinedNumber
{
    int other = 0;
    FieldNumber value;
};
template <>
inline constexpr auto yyjson::annotations<CombinedNumber> =
    yyjson::annotate(yyjson::field("value", yyjson::minimum(0), yyjson::not_(yyjson::minimum(2))));
// A position whose keywords compare elements of several types as JSON values.
struct LabelsRow
{
    Labels l;
    double d = 0;
    bool operator==(const LabelsRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<LabelsRow> = yyjson::annotate(yyjson::as_array);
#if YYJSON_VERSION_HEX >= 0x000C00
// elements after the positions that only a document reads
struct DocumentTail
{
    int a = 0;
    std::vector<DocumentOf<int>> rest;
    bool operator==(const DocumentTail&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DocumentTail> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
#endif

// The rules that the static assertions of `yyjson::as_array`, `yyjson::items(false)` and `yyjson::extra_items`
// enforce, on the error of the table of the keys of a struct of the members `a`, `b` and `e`
namespace as_array_rules
{
    template <typename... As>
    consteval auto table_error(const As&... annotations)
    {
        constexpr auto members = std::array<std::string_view, 3>{"a", "b", "e"};
        auto builder = yyjson::detail::field_key_builder<3>{members, {members}, false};
        (builder.apply_annotation(annotations), ...);
        return builder.result().error;
    }
    using enum yyjson::detail::field_key_error;
    using yyjson::as_array, yyjson::extra_items, yyjson::field, yyjson::items;
    static_assert(table_error(as_array) == none);
    static_assert(table_error(as_array, as_array) == as_array_twice);
    static_assert(table_error(as_array, yyjson::transparent) == as_array_transparent);
    static_assert(table_error(as_array, field("a", yyjson::rename("x"))) == as_array_field_setting);
    static_assert(table_error(as_array, field("a", yyjson::rename("x"), yyjson::skip)) != none);
    // the keywords of an array apply to the struct in the subschemas of its combinators too, and those of another
    // kind, `yyjson::items` and `yyjson::prefix_items` in none
    static_assert(table_error(as_array, yyjson::not_(yyjson::minimum(0))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::not_(yyjson::min_items(1))) == none);
    static_assert(table_error(as_array, yyjson::any_of(yyjson::max_items(1), yyjson::contains(yyjson::minimum(0))),
                              yyjson::if_then_else(yyjson::if_(yyjson::min_items(2)),
                                                   yyjson::then(yyjson::unique_items))) == none);
    static_assert(table_error(as_array, yyjson::all_of(yyjson::not_(yyjson::max_length(1)))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::not_(items(yyjson::minimum(0)))) == as_array_items);
    static_assert(table_error(as_array, yyjson::any_of(yyjson::prefix_items(yyjson::minimum(0)),
                                                       yyjson::min_items(1))) == as_array_items);
    static_assert(table_error(as_array, yyjson::not_(yyjson::min_properties(1))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::required("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::property("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::not_(yyjson::const_(1))) == struct_value_keyword);
    static_assert(table_error(as_array, yyjson::min_items(1), yyjson::unique_items,
                              yyjson::contains(yyjson::minimum(0)), yyjson::min_contains(1), yyjson::max_contains(2),
                              yyjson::max_items(3)) == none);
    static_assert(table_error(yyjson::max_items(1)) == keyword_kind);
    static_assert(table_error(yyjson::contains(yyjson::minimum(0))) == keyword_kind);
    static_assert(table_error(yyjson::not_(yyjson::max_items(1))) == keyword_kind);
    static_assert(table_error(as_array, yyjson::minimum(0)) == keyword_kind);
    static_assert(table_error(as_array, items(yyjson::minimum(0))) == as_array_items);
    static_assert(table_error(as_array, yyjson::additional_properties(false)) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::min_properties(1)) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::property_names(yyjson::min_length(1))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::one_of(yyjson::required("a"))) == as_array_object_keyword);
    static_assert(table_error(as_array, yyjson::property("a", yyjson::minimum(0))) == as_array_object_keyword);
    static_assert(table_error(yyjson::required("a"), as_array) == as_array_object_keyword);
    static_assert(table_error(yyjson::dependent_required("a", {"b"}), as_array) == as_array_object_keyword);
    static_assert(table_error(as_array, field("e", yyjson::extra_keys)) == as_array_object_keyword);
    static_assert(table_error(field("e", yyjson::extra_keys), as_array) == as_array_object_keyword);
    static_assert(table_error(as_array, field("e", yyjson::pattern_properties("^a"))) == as_array_object_keyword);
    static_assert(table_error(field("e", yyjson::pattern_properties("^a")), as_array) == as_array_object_keyword);
    static_assert(table_error(items(false)) == items_without_as_array);
    static_assert(table_error(as_array, items(false), items(false)) == items_twice);
    static_assert(table_error(field("e", extra_items)) == extra_items_without_as_array);
    static_assert(table_error(as_array, field("a", extra_items)) == extra_items_not_last);
    static_assert(table_error(as_array, field("a", extra_items), field("e", extra_items)) == extra_items_twice);
    static_assert(table_error(as_array, field("e", extra_items, yyjson::required)) == extra_items_with_setting);
    static_assert(table_error(as_array, field("e", extra_items, yyjson::min_items(1))) == extra_items_with_setting);
    static_assert(table_error(as_array, items(false), field("e", extra_items)) == extra_items_denied);
    static_assert(table_error(as_array, field("e", extra_items, items(yyjson::maximum(9))),
                              field("a", yyjson::minimum(0))) == none);
    static_assert(table_error(as_array, field("e", yyjson::skip), field("b", extra_items)) == none);
    static_assert(table_error(as_array, yyjson::reject_unknown_keys, field("a", yyjson::required)) == none);

    // a position that the write may leave out comes after those that it always writes; a skipped field and the
    // field of `yyjson::extra_items` are no positions
    using yyjson::detail::array_struct_omits_early, yyjson::detail::required_positions;
    static_assert(array_struct_omits_early<EarlyOptional>());
    static_assert(!array_struct_omits_early<Rule>() && !array_struct_omits_early<Gap>());
    static_assert(!array_struct_omits_early<Banner>() && !array_struct_omits_early<Owning>());
    // the positions that every array has, which bound `yyjson::max_items`
    static_assert(required_positions<Rule>() == 0 && required_positions<Closed>() == 2);
    static_assert(required_positions<OwnPolicies>() == 2 && required_positions<Defaulted>() == 0);

    // a struct of a position that cannot be read or written is neither readable nor writable
    static_assert(!yyjson::readable<ArrayUnconvertible>);
    static_assert(!yyjson::writable<ArrayUnconvertible>);
    static_assert(yyjson::readable<Node> && yyjson::writable<Node>);
    static_assert(yyjson::readable<Owning> && yyjson::writable<Owning>);
}  // namespace as_array_rules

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
                EXPECT_EQ(e.code(), YYJSON_WRITE_ERROR_INVALID_VALUE_TYPE);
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

TEST(AsArray, Positions)
{
    expect_read<Point>("[1,2]", {1, 2});
    expect_written(Point{1, 2}, "[1,2]");
    expect_read<Skipping>("[1,2]", {1, 7, 2});
    expect_written(Skipping{1, 7, 2}, "[1,2]");
    EXPECT_EQ(yyjson::write(Skipping{1, 9, 2}), "[1,2]");
    expect_read<Point>(" [ 1 , 2 ] ", {1, 2});

    // a JSON value other than an array, and a position of another type
    expect_rejected<Point>(R"({"x":1,"y":2})", "expected an array, got an object; reading Point", "");
    expect_rejected<Point>(R"([1,"2"])", "expected an integer, got a string at /1; reading int", "/1");
    expect_rejected<std::vector<Point>>(R"([[1,2],[3,true]])",
                                        "expected an integer, got a boolean at /1/1; reading int", "/1/1");
}

TEST(AsArray, MissingPositions)
{
    // a missing position keeps its initializer, which `yyjson::reject_missing_keys` and `yyjson::strict` reject
    // unless an object could leave its key out
    expect_read<Point>("[1]", {1, 0}, false);
    expect_read<Point>("[]", {0, 0}, false);
    expect_rejected<Point>("[1]", R"(a required element is missing; reading the field "y" of Point from the element 1)",
                           "", yyjson::strict);
    expect_rejected<Point>("[]", R"(a required element is missing; reading the field "x" of Point from the element 0)",
                           "", yyjson::reject_missing_keys);
    expect_read<Rule>("[1]", {1, std::nullopt, std::nullopt});
    expect_read<Rule>(R"([1,"a"])", {1, "a", std::nullopt});
    expect_rejected<Rule>("[]",
                          R"(a required element is missing; reading the field "level" of Rule from the element 0)", "",
                          yyjson::strict);

    // `yyjson::required` rejects a missing position always
    expect_read<Closed>("[1,4]", {1, 4, 3}, false);
    expect_read<Closed>("[1,4,5]", {1, 4, 5});
    expect_rejected<Closed>("[1]",
                            R"(a required element is missing; reading the field "b" of Closed from the element 1)", "");

    // `yyjson::default_` and `yyjson::default_from` let a position be missing under `yyjson::strict`, and
    // `yyjson::default_from` gives its value to a missing position but not to null
    expect_read<Defaulted>("[1]", {1, 5, "made"});
    expect_read<Defaulted>("[1,6]", {1, 6, "made"});
    expect_rejected<Defaulted>(R"([1,6,null])",
                               std::format("the value must not be null at /2; reading {}",
                                           yyjson::detail::type_name<std::optional<std::string>>()),
                               "/2");
    expect_read<Defaulted>(R"([1,6,"s"])", {1, 6, "s"});
    expect_rejected<Defaulted>(
        "[]", R"(a required element is missing; reading the field "a" of Defaulted from the element 0)", "",
        yyjson::reject_missing_keys);

    // the read policies of the struct apply without those of the call
    expect_rejected<OwnPolicies>(
        "[1]", R"(a required element is missing; reading the field "b" of OwnPolicies from the element 1)", "");
    expect_rejected<OwnPolicies>("[1,2,3]", "the array has an element that is not allowed at /2; reading OwnPolicies",
                                 "/2");
    expect_read<OwnPolicies>("[1,2]", {1, 2});
}

TEST(AsArray, ExtraElements)
{
    // elements after the positions are ignored, which `yyjson::reject_unknown_keys` and `yyjson::items(false)`
    // reject and `yyjson::strict` does not
    expect_read<Point>("[1,2,3]", {1, 2});
    expect_read<Point>(R"([1,2,{"k":[null]},"s"])", {1, 2});
    expect_read<Rule>(R"([1,"a",3,4,"x"])", {1, "a", 3});
    expect_rejected<Point>("[1,2,3]", "the array has an element that is not allowed at /2; reading Point", "/2",
                           yyjson::reject_unknown_keys);
    expect_rejected<Closed>("[1,4,5,6]", "the array has an element that is not allowed at /3; reading Closed", "/3");

    // the elements after the positions in a field of `yyjson::extra_items`
    expect_read<Series>(R"(["s"])", {"s", {}});
    expect_read<Series>(R"(["s",1,2.5])", {"s", {1, 2.5}});
    expect_read<Series>(R"(["s",1,2.5])", {"s", {1, 2.5}});
    expect_written(Series{"s", {1, 2.5}}, R"(["s",1.0,2.5])");
    expect_written(Series{"s", {}}, R"(["s"])");
    expect_rejected<Series>(R"(["s",1,true])", "expected a number, got a boolean at /2; reading double", "/2");
    auto into = Series{"old", {7, 8, 9}};
    yyjson::read_into(R"(["s",1])", into);
    EXPECT_EQ(into, (Series{"s", {1}}));
    EXPECT_TRUE(expect_read_into(Series{"old", {7, 8, 9}}, R"(["s",1])"));
}

TEST(AsArray, Null)
{
    // null at the position of a field that cannot hold null is an error in every read, as a position is never
    // left out before a later one
    expect_rejected<Rule>(R"([1,"a",null])", "the value must not be null at /2; reading std::optional<int>", "/2");
    expect_rejected<Rule>(R"([1,"a",null])", "the value must not be null at /2; reading std::optional<int>", "/2",
                          yyjson::reject_null_as_missing);
    expect_rejected<Rule>(R"([1,null])",
                          std::format("the value must not be null at /1; reading {}",
                                      yyjson::detail::type_name<std::optional<std::string>>()),
                          "/1", yyjson::strict);
    expect_rejected<Gap>("[null]", "the value must not be null at /0; reading std::optional<int>", "/0");
    expect_rejected<Point>("[null,1]", "expected an integer, got null at /0; reading int", "/0");
    expect_rejected<std::vector<Rule>>(R"([[1],[2,null]])",
                                       std::format("the value must not be null at /1/1; reading {}",
                                                   yyjson::detail::type_name<std::optional<std::string>>()),
                                       "/1/1");
    auto rule = Rule{1, "a", 2};
    EXPECT_THROW(yyjson::merge_into(R"([3,null])", rule), yyjson::bad_cast);

    // a field that holds null keeps it as its value, and an element of `yyjson::extra_items` reads it as an element
    expect_read<Setting>(R"(["a",null])", {"a", yyjson::nullable<int>()});
    expect_read<Owning>("[null,null,[0,0]]", Owning());
    expect_read<OptionalRanks>("[0,-1,null]", {0, -1, {std::nullopt}});
}

TEST(AsArray, Constraints)
{
    // a message names the struct of a position or of an element after them, and the path names the element
    expect_rejected<Rule>("[-1]", "the number is less than the minimum 0 at /0; reading an element of Rule", "/0");
    expect_rejected<Series>(R"(["s",1,-2])",
                            "the number is less than the minimum 0 at /2; reading an element of Series", "/2");
    expect_rejected<Drawing>(R"({"series":{"k":["s",-1]}})",
                             "the number is less than the minimum 0 at /series/k/1; reading an element of Series",
                             "/series/k/1");
    expect_rejected<Drawing>(R"({"rules":[[0],[-1]]})",
                             "the number is less than the minimum 0 at /rules/1/0; reading an element of Rule",
                             "/rules/1/0");
    expect_read<Series>(R"(["s",0,3])", {"s", {0, 3}});
}

TEST(AsArray, Writing)
{
    // the empty `std::optional` values at the end are left out; one before a value has no JSON form
    expect_written(Rule{1, std::nullopt, std::nullopt}, "[1]");
    expect_written(Rule{1, "a", std::nullopt}, R"([1,"a"])");
    expect_written(Rule{1, "a", 3}, R"([1,"a",3])");
    expect_written(Gap{}, "[]");
    expect_written(Point{}, "[0,0]");
    expect_unwritable(Rule{1, std::nullopt, 3},
                      "Rule cannot be written as an array: the field \"name\" at the "
                      "element 1 has no value and a later element has one");
    expect_unwritable(Gap{std::nullopt, 2}, "the field \"a\" at the element 0 has no value");
    expect_unwritable(Banner{"a", std::nullopt, {"b"}}, "the field \"tag\" at the element 1 has no value");
    expect_unwritable(Drawing{{}, {}, {{1, {}, 2}}, {}, 0}, "Rule cannot be written as an array");
    expect_written(Banner{"a", "bb", {"c"}}, R"(["a","bb","c"])");

    // an empty `yyjson::nullable` is written as null, which is read back into it
    expect_written(Setting{"a", std::nullopt}, R"(["a"])");
    expect_written(Setting{"a", yyjson::nullable<int>()}, R"(["a",null])");
    expect_written(Setting{"a", yyjson::nullable<int>(1)}, R"(["a",1])");
    expect_read<Setting>(R"(["a",null])", {"a", yyjson::nullable<int>()});

    // a position is written even when it equals its default
    expect_written(Closed{1, 4, 3}, "[1,4,3]");
    expect_written(Defaulted{1, 5, "made"}, R"([1,5,"made"])");

    // the fields of an rvalue are moved
    auto series = Series{"s", {1}};
    EXPECT_EQ(yyjson::write(std::move(series)), R"(["s",1.0])");
    auto value = yyjson::value(Node{"a", {{"b", {}}}});
    EXPECT_EQ(value.write(), R"(["a",["b"]])");
}

TEST(AsArray, OmittedDefaultReadBack)
{
    const auto empty = Defaulted{1, 5, std::nullopt};
    EXPECT_EQ(yyjson::write(empty), "[1,5]");
    EXPECT_EQ(yyjson::read<Defaulted>("[1,5]", yyjson::strict).s, "made");
    EXPECT_EQ(bad_cast_of([&] { yyjson::validate(empty); }).path(), "/2");
    EXPECT_THROW((void)yyjson::write(empty, yyjson::with_validation), yyjson::bad_cast);
    EXPECT_EQ(yyjson::write(Defaulted{1, 5, "made"}, yyjson::with_validation), R"([1,5,"made"])");
}

TEST(AsArray, Nesting)
{
    const auto drawing = Drawing{{1, 2}, Point{3, 4}, {{0, "a", 1}, {1, {}, {}}}, {{"k", {"s", {1}}}}, Point{5, 6}};
    const auto json = R"({"origin":[1,2],"end":[3,4],"rules":[[0,"a",1],[1]],"series":{"k":["s",1.0]},"where":[5,6]})";
    expect_read<Drawing>(json, drawing);
    expect_written(drawing, json);
    auto where = Drawing();
    where.where = 3;
    expect_read<Drawing>(R"({"where":3})", where, false);

    // `read_into` and `merge_into` replace the value of the struct, as they replace an array
    auto into = drawing;
    yyjson::read_into(R"({"origin":[7],"end":[8,9]})", into);
    EXPECT_EQ(into.origin, (Point{7, 0}));
    EXPECT_EQ(into.end, (Point{8, 9}));
    auto merged = drawing;
    yyjson::merge_into(R"({"origin":[7]})", merged);
    EXPECT_EQ(merged.origin, (Point{7, 0}));
    EXPECT_EQ(merged.end, (Point{3, 4}));
    static_cast<void>(expect_merge_into(drawing, R"({"origin":[7],"rules":[[2]]})"));
    auto point = Point{5, 6};
    yyjson::merge_into("[7]", point);
    EXPECT_EQ(point, (Point{7, 0}));

    // a recursive struct
    const auto tree = Node{"a", {{"b", {}}, {"c", {{"d", {}}}}}};
    expect_read<Node>(R"(["a",["b"],["c",["d"]]])", tree);
    expect_written(tree, R"(["a",["b"],["c",["d"]]])");
    expect_rejected<Node>(
        R"(["a",["b"],["c",[1]]])",
        std::format("expected a string, got a number at /2/1/0; reading {}", yyjson::detail::type_name<std::string>()),
        "/2/1/0");

    // fields that own their values
    auto owning = Owning();
    owning.n = 1;
    owning.p = std::make_unique<Point>(Point{2, 3});
    owning.i = yyjson::indirect<Point>(Point{4, 5});
    owning.o = Point{6, 7};
    expect_read<Owning>("[1,[2,3],[4,5],[6,7]]", owning);
    expect_written(owning, "[1,[2,3],[4,5],[6,7]]");
    auto empty = Owning();
    expect_read<Owning>("[null,null,[0,0]]", empty);
    expect_written(empty, "[null,null,[0,0]]");
}

TEST(AsArray, ElementsWithoutDocument)
{
#if YYJSON_VERSION_HEX >= 0x000C00
    // `yyjson::read<T>` reads a struct read as an array in a range, a map, a variant or a field without a document
    using yyjson::reader::detail::direct_reader;
    EXPECT_TRUE(direct_reader::reads_documents<LimitedTerms>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<LimitedTerms>>);
    EXPECT_FALSE(direct_reader::reads_documents<AdjacentTerms>);
    EXPECT_TRUE(direct_reader::reads_documents<WrappedTerms>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<WrappedTerms>>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<LabelCount>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Point>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<std::vector<Point>>>);
    EXPECT_FALSE((direct_reader::reads_documents<std::map<std::string, Point>>));
    EXPECT_FALSE((direct_reader::reads_documents<std::variant<int, Point>>));
    EXPECT_FALSE((direct_reader::reads_documents<std::vector<std::variant<int, Point>>>));
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<std::optional<Point>>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Term>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<std::vector<Term>>>);
    EXPECT_FALSE(direct_reader::reads_documents<Polynomial>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<BoundedTerm>>);
    EXPECT_FALSE(direct_reader::reads_documents<TermSum>);
    EXPECT_FALSE(direct_reader::reads_documents<TermSumHolder>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Rule>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Closed>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Setting>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Constructed>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Banner>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Ranks>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Gated>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Node>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<Chain>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<ChainRow>>);
    EXPECT_FALSE(direct_reader::reads_documents<std::vector<ShiftedRow>>);
    EXPECT_FALSE(direct_reader::reads_documents<Panel>);
    EXPECT_FALSE(direct_reader::reads_documents<UniqueTails>);
    EXPECT_FALSE(direct_reader::reads_documents<GatedHolder>);
    EXPECT_FALSE(direct_reader::reads_documents<Drawing>);
    // the keywords that compare elements of several types as JSON values still need the document
    EXPECT_TRUE(direct_reader::reads_documents<Labels>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<Labels>>);
    // so do the keywords that check the JSON of a caster of the elements after the positions
    EXPECT_TRUE(direct_reader::reads_documents<CastTailRow>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<CastTailRow>>);
    // and a position whose caster checks the keywords of its type, in a range
    EXPECT_FALSE(direct_reader::reads_documents<BelowTwoRow>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<BelowTwoRow>>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<InPlaceBelowTwoRow>>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<ViewBelowTwoRow>>);
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<LabelsRow>>);
    // so does a caster that reads only a document, at a position in a range and after the positions
    EXPECT_FALSE(direct_reader::reads_documents_in_loop<InPlaceNullRow>);
    EXPECT_TRUE(direct_reader::reads_documents_in_loop<std::vector<InPlaceNullRow>>);
    EXPECT_TRUE(direct_reader::reads_documents_in_loop<DocumentTail>);
    EXPECT_TRUE(direct_reader::reads_documents_in_loop<std::vector<DocumentTail>>);
    expect_read<DocumentTail>("[1,2,3]", {1, {{2}, {3}}});
#endif

    EXPECT_EQ(yyjson::read<LimitedTerms>(R"({"terms":[[1,2]]})").terms.count, 1u);
    EXPECT_THROW((void)yyjson::read<LimitedTerms>(R"({"terms":[[1,2],[3,4]]})"), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<CombinedNumber>(R"({"value":1})").value.n, 1);
    EXPECT_THROW((void)yyjson::read<CombinedNumber>(R"({"value":3})"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"({"value":3})").cast<CombinedNumber>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<BelowTwoRow>("[0,3]"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<BelowTwoObject>(R"({"d":0,"b":3})"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<OptionalBelowTwoRow>("[0,3]"), yyjson::bad_cast);
    const auto terms = std::vector<Term>{{1.5, {0}}, {-2.0, {0, 3}}, {0.5, {1, 2, 7, 4294967294}}};
    const auto json = "[[1.5,0],[-2.0,0,3],[0.5,1,2,7,4294967294]]";
    expect_read<std::vector<Term>>(json, terms);
    expect_written(terms, json);
    expect_read<Polynomial>(R"({"terms":[[1.5,0]],"spare":[[2.0,1]]})", {{{1.5, {0}}}, std::vector<Term>{{2.0, {1}}}});
    expect_read<std::vector<std::vector<Term>>>("[[[1.5,0]],[]]", {{{1.5, {0}}}, {}});
    expect_read<std::map<std::string, Point>>(R"({"a":[1,2],"b":[3]})", {{"a", {1, 2}}, {"b", {3, 0}}}, false);
    expect_read<std::variant<int, Point>>("[1,2]", Point{1, 2});
    expect_read<std::vector<std::optional<Point>>>("[null,[1,2]]", {std::nullopt, Point{1, 2}});
    expect_read<std::vector<Setting>>(R"([["a"],["b",null],["c",1]])",
                                      {{"a", std::nullopt}, {"b", yyjson::nullable<int>()}, {"c", 1}});
    expect_read<std::vector<Gated>>("[[1],[1,10],[1,10,2]]", {{1, {}}, {1, {10}}, {1, {10, 2}}});
    expect_read<std::vector<std::variant<int, Point>>>("[1,[2,3]]", {1, Point{2, 3}});
    // `read_into` appends an element that has no default constructor
    auto no_default = std::vector<std::variant<NoDefault, Point>>();
    yyjson::read_into("[[1,2]]", no_default);
    ASSERT_EQ(no_default.size(), 1u);
    EXPECT_EQ(std::get<Point>(no_default[0]), (Point{1, 2}));
    // and constructs one in place when it can, without moving it
    auto pinned = std::vector<MoveThrowsItem>();
    pinned.reserve(1);
    yyjson::read_into(R"([{"m":3}])", pinned);
    ASSERT_EQ(pinned.size(), 1u);
    EXPECT_EQ(pinned[0].m.v, 3);
    expect_read<std::vector<InPlaceBelowTwoRow>>("[[0,1],[2,0]]", {{0, {1}}, {2, {0}}});
    expect_read<std::vector<ViewBelowTwoRow>>("[[0,1],[2,0]]", {{0, {1}}, {2, {0}}});
    EXPECT_THROW((void)yyjson::read<std::vector<InPlaceBelowTwoRow>>("[[0,1],[0,2]]"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<std::vector<ViewBelowTwoRow>>("[[0,1],[0,2]]"), yyjson::bad_cast);

    // an element after the first one that fails gives its path, and the position of the value in the text
    const auto term_note = "; reading Term";
    expect_rejected<std::vector<Term>>(
        "[[1.5,0],[2.0]]", std::string("the array has fewer items than the minimum 2 at /1") + term_note, "/1");
    expect_rejected<std::vector<Term>>("[[1.5,0],[2.0,1,2,3,4,5]]",
                                       std::string("the array has more items than the maximum 5 at /1") + term_note,
                                       "/1");
    expect_rejected<std::vector<Term>>(
        "[[1.5,0],[2.0,4294967295]]",
        "the number is greater than the maximum 4294967294 at /1/1; reading an element of Term", "/1/1");
    expect_rejected<std::vector<Term>>(
        R"([[1.5,0],["x",1]])",
        std::format("expected a number, got a string at /1/0; reading {}", yyjson::detail::type_name<double>()),
        "/1/0");
    expect_rejected<std::vector<Term>>("[[1.5,0],{}]", "expected an array, got an object at /1; reading Term", "/1");
    expect_rejected<Polynomial>(R"({"terms":[[1.5,0]],"spare":[[2.0,1],[3.0]]})",
                                std::string("the array has fewer items than the minimum 2 at /spare/1") + term_note,
                                "/spare/1");
    expect_rejected<std::vector<Closed>>(
        "[[1,4],[1,4,5,6]]", "the array has an element that is not allowed at /1/3; reading Closed", "/1/3");
    expect_rejected<std::vector<Gated>>(
        "[[1],[1,2]]", "the value satisfies none of the subschemas of anyOf at /1; reading Gated", "/1");
    expect_rejected<std::vector<LabelsRow>>(
        R"([[[1,"x",2,1]]])", "the item is equal to an earlier item at /0/0/3; reading an element of Labels", "/0/0/3");
    const auto negative = bad_cast_of([] { (void)yyjson::read<std::vector<Term>>("[[1.5,0],\n [2.0,-1]]"); });
    EXPECT_EQ(negative.path(), "/1/1");
    ASSERT_TRUE(negative.position().has_value());
    EXPECT_EQ(negative.position()->line, 2);
    EXPECT_EQ(negative.position()->column, 7);
    EXPECT_EQ(negative.position()->pos, 16);
    const auto negative_cast =
        bad_cast_of([] { (void)yyjson::read("[[1.5,0],\n [2.0,-1]]").cast<std::vector<Term>>(); });
    EXPECT_EQ(negative_cast.path(), "/1/1");
    EXPECT_EQ(what_without_position(negative), what_without_position(negative_cast));

    // a range of a fixed capacity after the positions takes as many elements as it holds
    auto bounded = BoundedTerm{1.0, {}};
    bounded.indices.push_back(2);
    bounded.indices.push_back(3);
    expect_read<std::vector<BoundedTerm>>("[[1.0,2,3],[1.0]]", {bounded, {1.0, {}}});
    expect_rejected<std::vector<BoundedTerm>>("[[1.0,2,3],[1.0,2,3,4]]",
                                              std::format("expected an array of at most 3 elements at /1; reading {}",
                                                          yyjson::detail::type_name<BoundedTerm>()),
                                              "/1");

    // a range that is not a container takes each element, with a document and without one
    for (const auto& sum : {yyjson::read<TermSum>(json), yyjson::read(json).cast<TermSum>()})
    {
        EXPECT_EQ(sum.count, 3);
        EXPECT_EQ(sum.coefficients, 0.0);
        EXPECT_EQ(sum.indices, 7);
    }
    const auto held = yyjson::read<TermSumHolder>(R"({"p":[[1.5,0],[2.0,1,2]]})");
    EXPECT_EQ(held.p.count, 2);
    EXPECT_EQ(held.p.indices, 3);
    for (const auto& e : {bad_cast_of([] { (void)yyjson::read<TermSum>("[[1.5,0],[2.0,-1]]"); }),
                          bad_cast_of([] { (void)yyjson::read("[[1.5,0],[2.0,-1]]").cast<TermSum>(); })})
        EXPECT_EQ(e.path(), "/1/1");
}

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
    expect_rejected<NullIsZeroObject>(R"({"x":null})",
                                      "a required key is missing; reading the key \"y\" of NullIsZeroObject, which "
                                      "yyjson::if_then_else requires",
                                      "");
    expect_rejected<OptionalZeroRow>(
        "[-5.0,null]", "the array has more than 1 item that satisfies contains; reading OptionalZeroRow", "");
    expect_rejected<OptionalZeroObject>(R"({"x":null})",
                                        "a required key is missing; reading the key \"y\" of OptionalZeroObject, "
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
                                            "a required key is missing; reading the key \"y\" of "
                                            "IndirectOptionalNumber, which yyjson::if_then_else requires",
                                            "");
    // a field that its caster reads in place keeps the value of the struct, and the keywords see the JSON value
    expect_read<InPlaceSumRow>("[1.0,3,4]", {1.0, {13}, {InPlaceSum{14}}}, true, std::nullopt);
    expect_read<InPlaceSumObject>(R"({"x":3,"y":1})", {{13}, 1}, true, std::nullopt);
    static_cast<void>(expect_read_into(InPlaceSumObject{{99}, {}}, R"({"x":3,"y":1})"));
    static_cast<void>(expect_read_into(InPlaceSumRow{2.0, {99}, {InPlaceSum{99}}}, "[1.0,3,4]"));
    expect_rejected<InPlaceSumObject>(R"({"x":3})",
                                      "a required key is missing; reading the key \"y\" of InPlaceSumObject, which "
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

TEST(AsArray, ElementsOfNonTypeTemplate)
{
    // the reader without a document leaves the positions of a `KeyPair` in a `Buffer` to the document, which
    // compares them as JSON values
    auto row = BufferRow{0, {}};
    row.rest.push_back({{1}, {3}});
    expect_read<BufferRow>(R"([0,[{"a":1,"b":2},{"a":1,"b":3}]])", row, true, false);
    expect_rejected<BufferRow>(R"([0,[{"a":1,"b":2},{"a":1,"b":2}]])",
                               std::format("the item is equal to an earlier item at /1/1; reading an element of {}",
                                           yyjson::detail::type_name<KeyPair>()),
                               "/1/1");
}

TEST(AsArray, RecursivePointers)
{
    const auto note = [](std::string_view type) { return std::format("; reading an element of {}", type); };
    auto chain = Chain{1, std::make_unique<Chain>(Chain{2, {}})};
    expect_read<Chain>("[1.0,[2.0,null]]", chain);
    expect_written(chain, "[1.0,[2.0,null]]");

    auto checked = CheckedChain{1, std::make_shared<CheckedChain>(CheckedChain{2, {}})};
    expect_read<CheckedChain>("[1.0,[2.0,null]]", checked);
    expect_rejected<CheckedChain>(
        "[1.0,[-2.0,null]]",
        "the number is less than the minimum 0 at /1/0" + note(yyjson::detail::type_name<CheckedChain>()), "/1/0");

    auto row = ChainRow{1, CheckedChain{2, std::make_shared<CheckedChain>(CheckedChain{3, {}})}};
    expect_read<ChainRow>("[1.0,[2.0,[3.0,null]]]", row);
    expect_rejected<ChainRow>(
        "[1.0,[2.0,[-3.0,null]]]",
        "the number is less than the minimum 0 at /1/1/0" + note(yyjson::detail::type_name<CheckedChain>()), "/1/1/0");
}

TEST(AsArray, ArrayKeywords)
{
    // the keywords of the struct count and check the elements of the array that the read reads
    expect_read<Banner>(R"(["a","kk"])", {"a", "kk", {}});
    expect_read<Banner>(R"(["kk","a","b"])", {"kk", "a", {"b"}});
    expect_rejected<Banner>(R"(["kk",null,"a"])",
                            std::format("the value must not be null at /1; reading {}",
                                        yyjson::detail::type_name<std::optional<std::string>>()),
                            "/1");
    // an element after the positions keeps null as its value, which the keywords check
    expect_read<OptionalRanks>("[0,1]", {0, 1, {}});
    expect_rejected<OptionalRanks>("[0,1,null]",
                                   "the array has more than 1 item that satisfies contains; reading OptionalRanks", "");
    expect_rejected<OptionalRanks>(
        "[0,2,null,null]", "the item is equal to an earlier item at /3; reading an element of OptionalRanks", "/3");
    expect_rejected<OptionalRanks>(
        "[1,1]", "the item is equal to an earlier item at /1; reading an element of OptionalRanks", "/1");
    expect_rejected<OptionalRanks>("[0,-1]", "the array has no item that satisfies contains; reading OptionalRanks",
                                   "");
    expect_rejected<OptionalRanks>("[0,2,3]",
                                   "the array has more than 1 item that satisfies contains; reading OptionalRanks", "");
    expect_rejected<Banner>(R"(["kk"])", "the array has fewer items than the minimum 2; reading Banner", "");
    expect_rejected<Banner>(R"(["a","kk","b","c","d"])", "the array has more items than the maximum 4; reading Banner",
                            "");
    expect_rejected<Banner>(R"(["a","b"])", "the array has no item that satisfies contains; reading Banner", "");
    expect_rejected<Banner>(R"(["kk","ab"])", "the array has more than 1 item that satisfies contains; reading Banner",
                            "");
    expect_rejected<Banner>(R"(["a","b","cc","dd"])",
                            "the array has more than 1 item that satisfies contains; reading Banner", "");
    expect_rejected<BannerHolder>(R"({"shape":["a","b","c"]})",
                                  "the array has no item that satisfies contains at /shape; reading Banner", "/shape");
    expect_rejected<BannerHolder>(R"({"shape":["kk"]})",
                                  "the array has fewer items than the minimum 2 at /shape; reading Banner", "/shape");
    // a missing position that takes its initializer is no element, and so not counted or compared
    expect_read<Ranks>("[5,6]", {5, 6, {}});
    expect_read<Ranks>("[5,6,1,7]", {5, 6, {1, 7}});
    expect_rejected<Ranks>("[5,5]", "the item is equal to an earlier item at /1; reading an element of Ranks", "/1");
    expect_rejected<Ranks>("[5,6,1,6]", "the item is equal to an earlier item at /3; reading an element of Ranks",
                           "/3");
    expect_rejected<Ranks>("[6]", "the array has fewer than 2 items that satisfy contains; reading Ranks", "");
    expect_rejected<Ranks>("[0]", "the array has fewer than 2 items that satisfy contains; reading Ranks", "");
    expect_rejected<Ranks>("[5,6,7,8]", "the array has more than 3 items that satisfy contains; reading Ranks", "");
    // the positions of several types compare their JSON values, which only a document keeps
    expect_read<Labels>(R"([1,"1",2])", {1, "1", {2}}, true, false);
    expect_rejected<Labels>(R"([1,"x",2,1])",
                            "the item is equal to an earlier item at /3; reading an element of Labels", "/3");

    // the elements that the read ignores are counted too
    expect_read<Envelope>(R"([1,"a"])", {1, "a"});
    expect_read<Envelope>(R"([1,"a",{"k":0}])", {1, "a"});
    expect_rejected<Envelope>("[1]", "the array has fewer items than the minimum 2; reading Envelope", "");
    expect_rejected<Envelope>(R"([1,"a",3,4])", "the array has more items than the maximum 3; reading Envelope", "");
    expect_rejected<Envelope>(R"([1,"a",3])", "the array has an element that is not allowed at /2; reading Envelope",
                              "/2", yyjson::reject_unknown_keys);
}

TEST(AsArray, FieldArrayKeywords)
{
    // the keywords of a field count the elements of the JSON array, and a missing position is no element
    auto panel = Panel();
    panel.e = {1, "a"};
    expect_read<Panel>(R"({"e":[1,"a"]})", panel, false);
    panel.o = Point{3, 0};
    expect_read<Panel>(R"({"e":[1,"a"],"o":[3]})", panel, false);
    expect_rejected<Panel>(R"({"e":[1,"a",3]})",
                           R"(the array has more items than the maximum 2 at /e; reading the key "e" of Panel)", "/e");
    expect_rejected<Panel>(R"({"o":[3,4]})",
                           R"(the array has more items than the maximum 1 at /o; reading the key "o" of Panel)", "/o");
    // the elements that the read of a Point ignores are counted too
    panel = Panel();
    panel.v = {{1, 2}};
    panel.m = {{"k", {5, 0}}};
    expect_read<Panel>(R"({"v":[[1,2,3]],"m":{"k":[5]}})", panel, false);
    expect_rejected<Panel>(
        R"({"v":[[1,2],[1]]})",
        R"(the array has fewer items than the minimum 2 at /v/1; reading an element of the value at the key "v" of Panel)", "/v/1");
    expect_rejected<Panel>(
        R"({"m":{"k":[5,6]}})",
        R"(the array has more items than the maximum 1 at /m/k; reading an element of the value at the key "m" of Panel)", "/m/k");
    // the keywords that check the elements, on an alternative of a variant
    panel = Panel();
    panel.w = Ranks{5, 6, {}};
    expect_read<Panel>(R"({"w":[5,6]})", panel, false);
    panel.w = Ranks{5, 7, {}};
    expect_read<Panel>(R"({"w":[5,7]})", panel, false);
    expect_rejected<Panel>(
        R"({"w":[5,6,1]})",
        R"(the array has more than 2 items that satisfy contains at /w; reading the key "w" of Panel)", "/w");
    expect_rejected<Panel>(
        R"({"w":[7,8]})", R"(the array has no item that satisfies contains at /w; reading the key "w" of Panel)", "/w");
    expect_rejected<Panel>(R"({"w":[5,6,7,1]})",
                           R"(the array has more items than the maximum 3 at /w; reading the key "w" of Panel)", "/w");
    expect_read<UniqueTails>(R"({"t":[1,2],"u":[[3,4]]})", {{1, {2}}, {{3, {4}}}});
    expect_rejected<UniqueTails>(
        R"({"t":[1,2,1]})",
        R"(the item is equal to an earlier item at /t/2; reading an element of the value at the key "t" of UniqueTails)", "/t/2");
    expect_rejected<UniqueTails>(
        R"({"u":[[3,4,4]]})",
        R"(the item is equal to an earlier item at /u/0/2; reading an element of the value at the key "u" of UniqueTails)",
        "/u/0/2");
}

TEST(AsArray, FieldArrayConditions)
{
    // a condition counts the elements of the JSON array, which `read_into` and `merge_into` read too
    expect_read<PointGate>(R"({"p":[1,2]})", {{1, 2}, 0}, false);
    expect_read<PointGate>(R"({"p":[1,2,3],"k":1})", {{1, 2}, 1});
    expect_rejected<PointGate>(
        R"({"p":[1,2,3]})",
        R"(a required key is missing; reading the key "k" of PointGate, which yyjson::if_then_else requires)", "");
    auto gate = PointGate{{1, 2}, 4};
    yyjson::merge_into(R"({"p":[3,4,5],"k":2})", gate);
    EXPECT_EQ(gate, (PointGate{{3, 4}, 2}));
    // the key "k" stays in the object after the merge
    EXPECT_EQ(expect_merge_rule(gate, R"({"p":[6,7,8]})"), R"({"p":[6,7],"k":2})");
    EXPECT_THROW(yyjson::merge_into(R"({"p":[3,4,5],"k":null})", gate), yyjson::bad_cast);
}

TEST(AsArray, ArrayConditions)
{
    // the combinators of the struct count and check the elements of the array that the read reads
    expect_read<Gated>("[1]", {1, {}});
    expect_read<Gated>("[1,10]", {1, {10}});
    expect_read<Gated>("[1,10,2]", {1, {10, 2}});
    expect_rejected<Gated>("[1,2]", "the value satisfies none of the subschemas of anyOf; reading Gated", "");
    expect_rejected<Gated>("[1,10,1]", "the value satisfies if and not then; reading Gated", "");
    expect_rejected<Gated>("[1,10,2,3]", "the value satisfies the subschema of not; reading Gated", "");
    // in a field, an element, a value of a map and a std::optional
    auto holder = GatedHolder{{1, {}}, {{2, {10}}, {3, {}}}, {{"k", {4, {11, 5}}}}, Gated{5, {}}};
    expect_read<GatedHolder>(R"({"g":[1],"v":[[2,10],[3]],"m":{"k":[4,11,5]},"o":[5]})", holder);
    expect_rejected<GatedHolder>(R"({"g":[1,2]})",
                                 "the value satisfies none of the subschemas of anyOf at /g; reading Gated", "/g");
    expect_rejected<GatedHolder>(R"({"v":[[1],[2,3]]})",
                                 "the value satisfies none of the subschemas of anyOf at /v/1; reading Gated", "/v/1");
    expect_rejected<GatedHolder>(R"({"m":{"k":[1,10,10]}})",
                                 "the value satisfies if and not then at /m/k; reading Gated", "/m/k");
    expect_rejected<GatedHolder>(R"({"o":[1,10,2,3]})", "the value satisfies the subschema of not at /o; reading Gated",
                                 "/o");
    auto into = Gated{7, {8}};
    yyjson::merge_into("[1,10]", into);
    EXPECT_EQ(into, (Gated{1, {10}}));
    EXPECT_THROW(yyjson::merge_into("[1,2]", into), yyjson::bad_cast);
    // a dead subschema satisfies nothing, and the keywords of a field apply with those of the type
    expect_read<DeadGate>("[1,2]", {1, {2}});
    expect_rejected<DeadGate>("[1,2,3]", "the value satisfies none of the subschemas of oneOf; reading DeadGate", "");
    expect_read<DeadGateHolder>(R"({"d":[1,2]})", {{1, {2}}});
    expect_rejected<DeadGateHolder>(
        R"({"d":[1]})", R"(the value satisfies the subschema of not at /d; reading the key "d" of DeadGateHolder)",
        "/d");
}

TEST(AsArray, Visitable)
{
    expect_read<VisitablePoint>(R"([1,"a"])", {1, "a", {}});
    expect_read<VisitablePoint>(R"([1,"a",2,3])", {1, "a", {2, 3}});
    expect_written(VisitablePoint{1, "a", {2, 3}}, R"([1,"a",2,3])");
    expect_rejected<VisitablePoint>(
        R"([10,"a"])", "the number is greater than the maximum 9 at /0; reading an element of VisitablePoint", "/0");
    expect_rejected<VisitablePoint>(
        R"([1])", R"(a required element is missing; reading the field "label" of VisitablePoint from the element 1)",
        "", yyjson::strict);
    expect_rejected<VisitablePoint>(R"([1,"a",2,3,4])",
                                    "the array has more items than the maximum 4; reading VisitablePoint", "");
}

TEST(AsArray, VisitableOrder)
{
    expect_written(Reordered{1, "x", 7}, R"(["x",1,7])");
    expect_read<Reordered>(R"(["x",1,7])", {1, "x", 7});
    expect_rejected<Reordered>(R"(["x",9,1])",
                               "the number is less than the minimum 5 at /2; reading an element of Reordered", "/2");
    expect_written(Constructed{1, "x"}, R"(["x",1])");
    expect_read<Constructed>(R"(["x",1])", {1, "x"});
    expect_rejected<Constructed>(
        R"(["x",10])", "the number is greater than the maximum 9 at /1; reading an element of Constructed", "/1");
}

TEST(AsArray, Differential)
{
    // the reader without a document gives what the cast of a document gives, the error too
    for (const auto* json : {"[1,2]", "[1]", "[]", "[1,2,3]", "[1,true]", "{}", "null", "[1,2,[3]]", "[ 1 ,2 ]"})
    {
        EXPECT_TRUE(expect_direct_read<Point>(json) || std::string_view(json) == "[1,true]" ||
                    std::string_view(json) == "{}" || std::string_view(json) == "null")
            << json;
        static_cast<void>(expect_direct_read<Closed>(json));
        static_cast<void>(expect_direct_read<Rule>(json));
        static_cast<void>(expect_direct_read<Gap>(json));
        static_cast<void>(expect_direct_read<Series>(json));
        static_cast<void>(expect_direct_read<Defaulted>(json));
        static_cast<void>(expect_direct_read<OwnPolicies>(json));
        static_cast<void>(expect_direct_read<std::vector<Point>>(json));
        static_cast<void>(expect_direct_read<std::optional<Point>>(json));
    }
    for (const auto* json : {R"(["s",1,2])", R"(["s",-1])", R"(["s"])", R"([1])", R"(["s",[1]])", R"([])"})
    {
        static_cast<void>(expect_direct_read<Series>(json));
        static_cast<void>(expect_direct_read<Node>(json));
        static_cast<void>(expect_direct_read<VisitablePoint>(json));
    }
    for (const auto* json : {R"(["kk"])", R"(["a","kk"])", R"(["a","b"])", R"(["kk","ab"])", R"(["a",null,"kk"])",
                             R"(["a","kk","b","c","d"])", R"(["kk",1])"})
        static_cast<void>(expect_direct_read<Banner>(json));
    for (const auto* json : {R"(["kk",null])", R"(["a",null])", R"(["a",null,"b","c"])"})
        static_cast<void>(expect_direct_read<Banner>(json));
    for (const auto* json : {"[5,6]", "[5,5]", "[6]", "[0]", "[5,6,1,6]", "[5,6,7,8]", "[5,6,1,7]", "[5,6,7]"})
        static_cast<void>(expect_direct_read<Ranks>(json));
    for (const auto* json :
         {"[]", "[1]", "[1,null]", R"([1,"a"])", R"([1,"a",{}])", R"([1,"a",3,4])", "[1,null,3]", "[1,2]", R"([1,"a",[]])"})
        static_cast<void>(expect_direct_read<Envelope>(json));
    for (const auto* json : {R"([1,null,null])", R"([null])", R"([1,"a",null,7])", R"([-1,"a"])"})
    {
        static_cast<void>(expect_direct_read<Rule>(json));
        static_cast<void>(expect_direct_read<Defaulted>(json));
        static_cast<void>(expect_direct_read<Owning>(json));
    }
    // the keywords of a field, which the reader without a document leaves to the document when it reads an array
    for (const auto* json :
         {R"({"e":[1,null]})", R"({"e":[1,null,3]})", R"({"o":[3]})", R"({"o":[3,4]})", R"({"v":[[1,2,3]]})",
          R"({"v":[[1,2],[1]]})", R"({"m":{"k":[5]}})", R"({"m":{"k":[5,6]}})", R"({"w":[5,6]})", R"({"w":[5,6,1]})",
          R"({"w":[7,8]})", R"({"w":[5,6,7,1]})", R"({"w":"s"})", R"({"e":[1]})", R"({"o":null})", R"({"v":[1]})"})
        static_cast<void>(expect_direct_read<Panel>(json));
    // a policy of the call reaches the reader without a document
    for (const auto* json : {"[1,2]", "[1]", "[1,2,3]"})
    {
        const auto policies = [&](auto... ps) {
            const auto expected = read_or_error([&] { return yyjson::read(json).cast<Point>(ps...); });
            EXPECT_EQ(read_or_error([&] { return yyjson::read<Point>(json, ps...); }), expected) << json;
        };
        policies(yyjson::strict);
        policies(yyjson::reject_unknown_keys);
        policies(yyjson::reject_missing_keys);
    }
    for (const auto* json : {"[1,null]", "[null]", "[1,2]"})
    {
        const auto expected =
            read_or_error([&] { return yyjson::read(json).cast<Rule>(yyjson::reject_null_as_missing); });
        EXPECT_EQ(read_or_error([&] { return yyjson::read<Rule>(json, yyjson::reject_null_as_missing); }), expected)
            << json;
    }
}

#if FIELD_RFL_ANNOTATIONS
TEST(AsArray, Annotations)
{
    expect_read<AnnotatedPair>("[1,2]", {1, 2});
    expect_written(AnnotatedPair{1, 2}, "[1,2]");
    expect_rejected<AnnotatedPair>("[1,2,3]",
                                   "the array has an element that is not allowed at /2; reading AnnotatedPair", "/2");
    expect_rejected<AnnotatedPair>(
        "[1,-2]", "the number is less than the minimum 0 at /1; reading an element of AnnotatedPair", "/1");
    expect_read<AnnotatedTail>(R"(["a",1,2])", {"a", {1, 2}});
    expect_written(AnnotatedTail{"a", {1, 2}}, R"(["a",1,2])");
    expect_rejected<AnnotatedTail>(
        R"(["a",1,20])", "the number is greater than the maximum 9 at /2; reading an element of AnnotatedTail", "/2");
    expect_read<AnnotatedScores>("[1,5]", {1, {5}});
    expect_rejected<AnnotatedScores>("[1,2]", "the array has no item that satisfies contains; reading AnnotatedScores",
                                     "");
    expect_rejected<AnnotatedScores>(
        "[5,5]", "the item is equal to an earlier item at /1; reading an element of AnnotatedScores", "/1");
    expect_rejected<AnnotatedScores>("[5,6,7,8]",
                                     "the array has more items than the maximum 3; reading AnnotatedScores", "");
    expect_read<AnnotatedGate>("[1,2]", {1, {2}});
    expect_rejected<AnnotatedGate>("[1,2,3]", "the value satisfies the subschema of not; reading AnnotatedGate", "");
    // the keywords of a field count and check the elements of the JSON array
    expect_read<AnnotatedHolder>(R"({"p":[1],"s":[5,1]})", {{1, 0}, {5, {1}}}, false);
    expect_rejected<AnnotatedHolder>(
        R"({"p":[1,2]})",
        R"(the array has more items than the maximum 1 at /p; reading the key "p" of AnnotatedHolder)", "/p");
    expect_rejected<AnnotatedHolder>(
        R"({"s":[5,6]})",
        R"(the array has no item that satisfies contains at /s; reading the key "s" of AnnotatedHolder)", "/s");
}
#endif

// `contains` on positions of different kinds of JSON value
struct MixedRow
{
    int n = 0;
    std::string s;
};
template <>
inline constexpr auto yyjson::annotations<MixedRow> = yyjson::annotate(
    yyjson::as_array, yyjson::items(false), yyjson::contains(yyjson::max_length(1)), yyjson::max_contains(1));

TEST(AsArray, Validate)
{
    expect_valid(Rule{1, std::nullopt, std::nullopt});
    expect_valid(Rule{1, "a", 3});
    expect_valid(Closed{1, 4, 3});
    expect_valid(Series{"s", {1, 2.5}});
    expect_valid(Gap{std::nullopt, std::nullopt});
    expect_valid(Gap{1, std::nullopt});
    expect_valid(Node{"a", {{"b", {}}}});
    expect_valid(Drawing{{1, 2}, Point{3, 4}, {{0, "a", 1}}, {{"k", {"s", {1}}}}, Point{5, 6}});

    // the keywords of a position and of the elements after the positions
    expect_invalid(Rule{-1, std::nullopt, std::nullopt},
                   "the number is less than the minimum 0 at /0; reading an element of Rule", "/0");
    expect_invalid(Series{"s", {1, -2}}, "the number is less than the minimum 0 at /2; reading an element of Series",
                   "/2");
    expect_invalid(Drawing{{}, {}, {{0, {}, {}}, {-1, {}, {}}}, {}, 0},
                   "the number is less than the minimum 0 at /rules/1/0; reading an element of Rule", "/rules/1/0");
    expect_invalid(Drawing{{}, {}, {}, {{"k", {"s", {-1}}}}, 0},
                   "the number is less than the minimum 0 at /series/k/1; reading an element of Series", "/series/k/1");

    // the keywords of the whole array
    expect_valid(Banner{"a", "kk", {"x"}});
    expect_invalid(BannerHolder{{"kk", std::nullopt, {}}},
                   "the array has fewer items than the minimum 2 at /shape; reading Banner", "/shape");
    expect_invalid(Banner{"a", "b", {}}, "the array has no item that satisfies contains; reading Banner", "");
    expect_invalid(BannerHolder{{"kk", "a", {"bb"}}},
                   "the array has more than 1 item that satisfies contains at /shape; reading Banner", "/shape");
    // a number satisfies `max_length`
    expect_valid(MixedRow{1, "ab"});
    expect_invalid(MixedRow{1, "a"}, "the array has more than 1 item that satisfies contains; reading MixedRow", "");
}

// NOLINTEND
