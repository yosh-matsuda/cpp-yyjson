#include "test_direct_reader_deferred.hpp"

// NOLINTBEGIN

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
// structs whose read the reader leaves to a document for some texts, and a struct that reads any object
struct DeferredI
{
    int i = 0;
    bool operator==(const DeferredI&) const = default;
};
struct DeferredO
{
    int o = 0;
    bool operator==(const DeferredO&) const = default;
};
struct DeferredAdjacent
{
    std::variant<DeferredI, DeferredO> v;
    bool operator==(const DeferredAdjacent&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredAdjacent> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "o"})));
struct DeferredCode
{
    int c = 0;
    bool operator==(const DeferredCode&) const = default;
};
template <>
struct yyjson::caster<DeferredCode>
{
    static DeferredCode from_json(int v) { return {v}; }
    static int to_json(const DeferredCode& v) { return v.c; }
};
struct DeferredCodeField
{
    std::optional<DeferredCode> x = DeferredCode{1};
    bool operator==(const DeferredCodeField&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredCodeField> = yyjson::annotate(yyjson::field("x", yyjson::minimum(0)));
// a comparison of its own, which keeps the caster below from specializing a type that other tests may use
struct DeferredLess : std::less<int>
{
};
using deferred_set = std::optional<std::set<int, DeferredLess>>;
struct DeferredSet
{
    deferred_set s;
    bool operator==(const DeferredSet&) const = default;
};
template <>
struct yyjson::caster<deferred_set>
{
    static deferred_set from_json(const std::vector<int>& v) { return std::set<int, DeferredLess>(v.begin(), v.end()); }
    static std::vector<int> to_json(const deferred_set& v)
    {
        return v ? std::vector<int>(v->begin(), v->end()) : std::vector<int>();
    }
};
template <>
inline constexpr auto yyjson::annotations<DeferredSet> = yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
// an array whose matrix the reader reads with a record, which its constrained neighbour asks for
struct DeferredMatrix
{
    double m[1][1]{};
    std::set<int> s;
    bool operator==(const DeferredMatrix&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredMatrix> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
// a value that only the `from_json` that reads into it makes, which the reader does not call for a field that it
// keeps the record of
struct DeferredInPlace
{
    int v = 0;
    bool operator==(const DeferredInPlace&) const = default;
};
template <>
struct yyjson::caster<DeferredInPlace>
{
    static DeferredInPlace from_json(const yyjson::reader::const_value_ref&) { throw yyjson::bad_cast("no value"); }
    static void from_json(DeferredInPlace& t, const yyjson::reader::const_value_ref&) { t.v = 5; }
    static int to_json(const DeferredInPlace& t) { return t.v; }
};
struct DeferredInPlaceRow
{
    DeferredInPlace u;
    double d = 0;
    bool operator==(const DeferredInPlaceRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredInPlaceRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)));
struct DeferredInPlaceField
{
    std::variant<DeferredInPlaceRow, int> r;
    bool operator==(const DeferredInPlaceField&) const = default;
};
// a struct that takes the key of the tag of the enclosing variant only from the object with that tag
struct DeferredClosed
{
    DeferredInPlaceRow row;
    bool operator==(const DeferredClosed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredClosed> = yyjson::annotate(yyjson::additional_properties(false));
using DeferredTagged = std::variant<std::variant<DeferredClosed, int>, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredTagged> = yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
// a caster that casts a view of the object with the tag
struct DeferredViaView
{
    std::variant<DeferredClosed, int> v;
    bool operator==(const DeferredViaView&) const = default;
};
template <>
struct yyjson::caster<DeferredViaView>
{
    static DeferredViaView from_json(yyjson::json_view j) { return {j.cast<std::variant<DeferredClosed, int>>()}; }
};
using DeferredViewTagged = std::variant<DeferredViaView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredViewTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
// a range whose elements the counting of a `yyjson::one_of_variant` rejects, which the call's policies do not
struct DeferredPair
{
    int a = 0;
    int b = 0;
    bool operator==(const DeferredPair&) const = default;
};
struct DeferredSingle
{
    int a = 0;
    bool operator==(const DeferredSingle&) const = default;
};
// a range of the user, whose elements the walk of the types does not reach from a class derived from it
template <typename E>
class DeferredOpaque
{
public:
    using value_type = E;
    auto begin() const { return items_.begin(); }
    auto end() const { return items_.end(); }
    void push_back(E e) { items_.push_back(std::move(e)); }
    const E& operator[](std::size_t i) const { return items_[i]; }

private:
    std::vector<E> items_;
};
struct DeferredPairs : DeferredOpaque<std::variant<DeferredPair, int>>
{
};
// casters that cast views of the elements by the three ways that may leave them to documents
struct DeferredViewPair
{
    DeferredPair p;
};
template <>
struct yyjson::caster<DeferredViewPair>
{
    static DeferredViewPair from_json(yyjson::json_view j) { return {j.cast<DeferredPair>()}; }
};
struct DeferredBorrowedPair
{
    std::string a;
};
template <>
struct yyjson::caster<DeferredBorrowedPair>
{
    static DeferredBorrowedPair from_json(yyjson::json_view j)
    {
        struct borrowed
        {
            std::string_view a;
            std::string_view b;
        };
        return {std::string(j.cast<borrowed>().a)};
    }
};
struct DeferredLookups
{
    DeferredPair p;
};
template <>
struct yyjson::caster<DeferredLookups>
{
    static DeferredLookups from_json(yyjson::json_view j)
    {
        auto o = *j.as_object();
        // enough lookups for the object view to look up the keys in a document
        for (int i = 0; i < 10; ++i)
        {
            (void)o["k2"];
            (void)o["k1"];
        }
        return {o["k1"].cast<DeferredPair>()};
    }
};
// ranges that derive a range of the user, which the policies of a `yyjson::one_of_variant` do not reach
struct DeferredViewPairs : DeferredOpaque<DeferredViewPair>
{
};
struct DeferredBorrowedPairs : DeferredOpaque<DeferredBorrowedPair>
{
};
struct DeferredLookupsRange : DeferredOpaque<DeferredLookups>
{
};
// a caster that casts the view of the object with the tag to a view, and casts that view later
struct DeferredReturnedView
{
    DeferredClosed c;
    bool operator==(const DeferredReturnedView&) const = default;
};
template <>
struct yyjson::caster<DeferredReturnedView>
{
    static DeferredReturnedView from_json(yyjson::json_view j)
    {
        auto v = j.cast<std::variant<yyjson::json_view, std::pair<std::string_view, std::string_view>>>();
        return {std::get<0>(v).cast<DeferredClosed>()};
    }
};
using DeferredReturnedTagged = std::variant<DeferredReturnedView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredReturnedTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
struct DeferredBorrowedDefaults
{
    std::string_view a = {};
    std::string_view b = {};
};
struct DeferredBorrowedSingle
{
    std::string_view a = {};
};
// casters of views whose casts differ between the policies of the counting and of the call
struct DeferredDuplicateView
{
};
template <>
struct yyjson::caster<DeferredDuplicateView>
{
    static DeferredDuplicateView from_json(yyjson::json_view j)
    {
        if (j.cast<std::variant<std::map<std::string, std::string_view>, yyjson::value>>().index() == 0)
            throw yyjson::bad_cast("read as a map");
        return {};
    }
};
struct DeferredDuplicateViews : DeferredOpaque<DeferredDuplicateView>
{
};
struct DeferredChoiceView
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceView>
{
    static DeferredChoiceView from_json(yyjson::json_view j)
    {
        return {
            j.cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>().index()};
    }
};
struct DeferredChoiceViews : DeferredOpaque<DeferredChoiceView>
{
};
struct DeferredChoiceOptional
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceOptional>
{
    static DeferredChoiceOptional from_json(std::optional<yyjson::json_view> j)
    {
        return {j->cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>()
                    .index()};
    }
};
struct DeferredChoiceOptionals : DeferredOpaque<DeferredChoiceOptional>
{
};
struct DeferredChoiceValue
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceValue>
{
    static DeferredChoiceValue from_json(yyjson::value v)
    {
        return {
            v.cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>().index()};
    }
};
struct DeferredChoiceValues : DeferredOpaque<DeferredChoiceValue>
{
};
// casters that cast the view of the object with the tag to a type that holds a view
struct DeferredOptionalView
{
    DeferredClosed c;
    bool operator==(const DeferredOptionalView&) const = default;
};
template <>
struct yyjson::caster<DeferredOptionalView>
{
    static DeferredOptionalView from_json(yyjson::json_view j)
    {
        return {j.cast<std::optional<yyjson::json_view>>()->cast<DeferredClosed>()};
    }
};
struct DeferredViewHolder
{
    yyjson::json_view v;
    std::string_view s;
};
template <>
struct yyjson::caster<DeferredViewHolder>
{
    static DeferredViewHolder from_json(yyjson::json_view j) { return {j, "s"}; }
};
struct DeferredHeldView
{
    DeferredClosed c;
    bool operator==(const DeferredHeldView&) const = default;
};
template <>
struct yyjson::caster<DeferredHeldView>
{
    static DeferredHeldView from_json(yyjson::json_view j)
    {
        return {j.cast<DeferredViewHolder>().v.cast<DeferredClosed>()};
    }
};
using DeferredHoldersTagged = std::variant<DeferredOptionalView, DeferredHeldView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredHoldersTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"opt", "held", "b"}));

TEST(DirectReader, AlternativesLeftToDocuments)
{
    // a value that the reader leaves to a document does not make a variant pass over its alternative
    expect_deferred_alternative<DeferredAdjacent>(R"({"t":"i","v":{"i":1},"v":{"i":2}})", 0);
    expect_deferred_alternative<DeferredCodeField>(R"({"x":null})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1,1]})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1,2]})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1]})", 1);

    // the alternatives that `yyjson::one_of_variant` tries match the same
    const auto* matrix = "[[[1]],[1,2]]";
    using rows = std::tuple<std::vector<std::vector<double>>, std::vector<int>>;
    EXPECT_EQ(expect_direct_read<DeferredMatrix>(matrix), !reads_directly);
    EXPECT_EQ((expect_direct_read<std::variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((expect_direct_read<yyjson::any_of_variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((expect_direct_read<yyjson::one_of_variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((yyjson::read<std::variant<DeferredMatrix, rows>>(matrix).index()), 0);
    EXPECT_EQ((std::get<0>(yyjson::read<yyjson::any_of_variant<DeferredMatrix, rows>>(matrix)).s),
              std::set<int>({1, 2}));
    try
    {
        (void)yyjson::read<yyjson::one_of_variant<DeferredMatrix, rows>>(matrix);
        ADD_FAILURE();
    }
    catch (const yyjson::bad_cast& e)
    {
        // the name of the tuple depends on the compiler
        const auto what = what_without_position(e);
        EXPECT_TRUE(what.starts_with("the value matches more than one alternative; reading yyjson::one_of_variant<"))
            << what;
        EXPECT_TRUE(what.ends_with(">: the alternatives 0 and 1 match")) << what;
    }

    // a variant that no alternative reads without a document goes to the document that reads it
    using in_place = std::variant<DeferredInPlaceRow, int>;
    const auto row = yyjson::read("[7,1]").cast<DeferredInPlaceRow>();
    EXPECT_EQ(yyjson::read<DeferredInPlaceRow>("[7,1]"), row);
    using overlap = std::variant<DeferredInPlaceRow, std::vector<int>>;
    using any = yyjson::any_of_variant<DeferredInPlaceRow, std::vector<int>>;
    EXPECT_EQ(std::get<0>(yyjson::read<overlap>("[7,1]")), row);
    EXPECT_EQ(std::get<0>(yyjson::read<any>("[7,1]")), row);
    EXPECT_EQ(expect_direct_read<in_place>("[7,1]"), !reads_directly);
    EXPECT_EQ(expect_direct_read<DeferredInPlaceField>(R"({"r":[7,1]})"), !reads_directly);
    EXPECT_EQ(yyjson::read<in_place>("[7,1]"), in_place(DeferredInPlaceRow{{5}, 1}));
    EXPECT_EQ(expect_direct_read<in_place>("[7,0.3]"), !reads_directly);
    // the document that decides it reads the value with the tags and the policies of the reader
    EXPECT_EQ(expect_direct_read<DeferredTagged>(R"({"t":"in","row":[7,1]})"), !reads_directly);
    EXPECT_EQ(yyjson::read<DeferredTagged>(R"({"t":"in","row":[7,1]})").index(), 0);
    const auto view_tagged = DeferredViewTagged(DeferredViaView{DeferredClosed{{{5}, 1}}});
    EXPECT_EQ(yyjson::read(R"({"t":"in","row":[7,1]})").cast<DeferredViewTagged>(), view_tagged);
    EXPECT_EQ(yyjson::read<DeferredViewTagged>(R"({"t":"in","row":[7,1]})"), view_tagged);
    using pairs = yyjson::one_of_variant<DeferredPairs, std::vector<DeferredSingle>>;
    EXPECT_EQ(expect_direct_read<pairs>(R"([{"a":1}])"), !reads_directly);
    EXPECT_EQ(yyjson::read<pairs>(R"([{"a":1}])").index(), 1);
    // the casters of views read their documents under the counting of a `yyjson::one_of_variant` too
    using view_pairs = yyjson::one_of_variant<DeferredViewPairs, int>;
    using borrowed_pairs = yyjson::one_of_variant<DeferredBorrowedPairs, int>;
    using lookups = yyjson::one_of_variant<DeferredLookupsRange, int>;
    EXPECT_THROW((void)yyjson::read(R"([{"a":1}])").cast<view_pairs>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<view_pairs>(R"([{"a":1}])"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"([{"a":"x"}])").cast<borrowed_pairs>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<borrowed_pairs>(R"([{"a":"x"}])"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"([{"k1":{"a":1},"k2":0}])").cast<lookups>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<lookups>(R"([{"k1":{"a":1},"k2":0}])"), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<view_pairs>(R"([{"a":1,"b":2}])").index(), 0);
    // a view that the caster keeps reads the object with the tag as the caster's own view does
    const auto returned_closed = DeferredClosed{{{5}, 1}};
    const auto returned = DeferredReturnedTagged(DeferredReturnedView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"in","row":[7,1]})").cast<DeferredReturnedTagged>(), returned);
    EXPECT_EQ(yyjson::read<DeferredReturnedTagged>(R"({"t":"in","row":[7,1]})"), returned);
    // the policies of the call, besides those of counting, leave the casters of views to a document
    using duplicate_views = yyjson::one_of_variant<DeferredDuplicateViews, int>;
    EXPECT_THROW((void)yyjson::read(R"([{"a":"x","a":"y"}])").cast<duplicate_views>(yyjson::reject_duplicates),
                 yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<duplicate_views>(R"([{"a":"x","a":"y"}])", yyjson::reject_duplicates),
                 yyjson::bad_cast);
    using choice_views = yyjson::one_of_variant<DeferredChoiceViews, int>;
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_views>(yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_views>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_views>())[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_views>(R"([[{"a":"x"}]])"))[0].index, 0);
    // casters that do not take a view cast under the policies of the call, as the cast reads the choice again
    using choice_optionals = yyjson::one_of_variant<DeferredChoiceOptionals, int>;
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_optionals>(yyjson::reject_duplicates))[0].index,
              0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_optionals>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index, 0);
    using choice_values = yyjson::one_of_variant<DeferredChoiceValues, int>;
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_values>(yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_values>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index, 0);
    const auto optional_view = DeferredHoldersTagged(DeferredOptionalView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"opt","row":[7,1]})").cast<DeferredHoldersTagged>(), optional_view);
    EXPECT_EQ(yyjson::read<DeferredHoldersTagged>(R"({"t":"opt","row":[7,1]})"), optional_view);
    const auto held_view = DeferredHoldersTagged(DeferredHeldView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"held","row":[7,1]})").cast<DeferredHoldersTagged>(), held_view);
    EXPECT_EQ(yyjson::read<DeferredHoldersTagged>(R"({"t":"held","row":[7,1]})"), held_view);

    // the reader still reads the values that it does not leave
    using adjacent = std::variant<DeferredAdjacent, DeferredOpen>;
    EXPECT_TRUE(expect_direct_read<adjacent>(R"({"t":"i","v":{"i":1}})"));
    EXPECT_EQ(yyjson::read<adjacent>(R"({"t":"o","v":{"o":2}})"), adjacent(DeferredAdjacent{DeferredO{2}}));
    // a variant whose alternative a caster of the program reads is left to the document
    using code = std::variant<DeferredCodeField, DeferredOpen>;
    EXPECT_FALSE(expect_direct_read<code>(R"({"x":3})"));
    EXPECT_FALSE(expect_direct_read<code>(R"({"x":-3})"));
    EXPECT_EQ(yyjson::read<code>(R"({"x":-3})").index(), 1);
}

#endif

// NOLINTEND
