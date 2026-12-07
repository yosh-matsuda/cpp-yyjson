#include "test_as_array_common.hpp"

// NOLINTBEGIN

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
    static ViewBelowTwo from_json(CasterReadValue json) { return {json.cast<int>()}; }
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
// a type without a default constructor, which no JSON value reads
struct NoDefault
{
    explicit NoDefault(int) {}
};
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
    EXPECT_TRUE(direct_reader::reads_documents<std::vector<BoundedTerm>>);
    EXPECT_FALSE(direct_reader::reads_documents<TermSum>);
    EXPECT_TRUE(direct_reader::reads_documents<TermSumHolder>);
    // a sink behind a const std::optional is still a sink, and std::optional itself is not one
    EXPECT_TRUE(direct_reader::contains_sink<TermSum>);
    EXPECT_TRUE(direct_reader::contains_sink<const std::optional<TermSum>>);
    EXPECT_FALSE(direct_reader::contains_sink<const std::optional<std::vector<Term>>>);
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

// NOLINTEND
