#include <filesystem>
#include <limits>
#include <list>
#include <map>
#include <version>
#ifdef __cpp_lib_flat_map
#include <flat_map>
#endif
#ifdef __cpp_lib_flat_set
#include <flat_set>
#endif
#include "test_constraints_common.hpp"

// NOLINTBEGIN

// A class that derives from a container of the standard library is read as that container, and its elements
// are converted, checked, and owned as the elements of the container itself.
namespace derived
{
    using Row = std::variant<std::set<int>, std::vector<int>>;
    struct Rows : std::vector<Row>
    {
        using vector::vector;
    };
    template <typename>
    struct TaggedRows : std::vector<Row>
    {
    };
    struct RowMap : std::map<std::string, Row>
    {
    };

    // a caster that reads the index of the alternative that the policies of a JSON value choose
    struct Mark
    {
        std::size_t i = 9;
    };
    struct FinalMark
    {
        std::size_t i = 9;
    };
    struct Marks : std::vector<Mark>
    {
    };
    struct FinalMarks : std::vector<FinalMark>
    {
    };
    // casters that read the index into a field that they are given
    struct IntoMark
    {
        std::size_t i = 9;
    };
    struct FinalIntoMark
    {
        std::size_t i = 9;
    };
    template <typename M>
    struct HeldMark
    {
        M m;
    };

    struct Point
    {
        int x = 0;
    };
    struct Points : std::vector<Point>
    {
    };
    template <typename P>
    struct PatternFields
    {
        std::map<std::string, P> a;
        std::map<std::string, P> b;
    };

    struct Coordinate
    {
        int x = 0;
    };
    struct Constant
    {
        Coordinate v;
    };
    struct Constants : std::vector<Constant>
    {
    };

    struct Choice
    {
        std::optional<int> a;
        std::optional<int> b;
    };
    struct Choices : std::map<std::string, Choice>
    {
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Mark>
{
    static derived::Mark from_json(yyjson::json_view j) { return {j.cast<derived::Row>().index()}; }
};
template <>
struct yyjson::caster<derived::FinalMark> final
{
    static derived::FinalMark from_json(yyjson::json_view j) { return {j.cast<derived::Row>().index()}; }
};
template <>
struct yyjson::caster<derived::IntoMark>
{
    static void from_json(derived::IntoMark& m, yyjson::reader::const_value_ref v)
    {
        m.i = v.cast<derived::Row>().index();
    }
};
template <>
struct yyjson::caster<derived::FinalIntoMark> final
{
    static void from_json(derived::FinalIntoMark& m, yyjson::reader::const_value_ref v)
    {
        m.i = v.cast<derived::Row>().index();
    }
};
template <typename P>
inline constexpr auto yyjson::annotations<derived::PatternFields<P>> = yyjson::annotate(
    yyjson::field("a", yyjson::pattern_properties("^a")), yyjson::field("b", yyjson::pattern_properties("b$")));
template <>
inline constexpr auto yyjson::annotations<derived::Constant> =
    yyjson::annotate(yyjson::field("v", yyjson::const_(yyjson::json_text(R"({"x":1})"))));
template <>
inline constexpr auto yyjson::annotations<derived::Choice> =
    yyjson::annotate(yyjson::one_of(yyjson::required("a"), yyjson::required("b")));

namespace
{
    // the derived class D and the container P that it derives from read `json` alike, with and without a document
    template <typename D, typename P>
    void expect_read_as(std::string_view json)
    {
        EXPECT_EQ(read_or_error([&] { return yyjson::read(json).template cast<D>(); }),
                  read_or_error([&] { return yyjson::read(json).template cast<P>(); }))
            << json;
        EXPECT_EQ(expect_direct_read<D>(json), expect_direct_read<P>(json)) << json;
    }

    // the index of the alternative of the first element that a document, `yyjson::read`, and the reader without
    // a document give, when `yyjson::one_of_variant` reads it with the policies that it counts alternatives with
    template <typename R>
    std::array<std::size_t, 3> first_indices(const char* json)
    {
        using V = yyjson::one_of_variant<R, int>;
        const auto first = [](const V& v) {
            const auto& r = std::get<0>(v);
            if constexpr (std::ranges::random_access_range<R>)
                return r[0].index();
            else
                return r.at("k").index();
        };
        auto indices = std::array{first(yyjson::read(json).template cast<V>()), first(yyjson::read<V>(json)),
                                  std::size_t{9}};
        if (const auto direct = read_root_directly(json, yyjson::ReadFlag::NoFlag, [&](auto& reader) {
                return std::to_string(first(reader.template read_root<V>()));
            }))
            indices[2] = std::stoul(*direct);
        return indices;
    }
    template <typename R>
    std::array<std::size_t, 2> mark_indices()
    {
        using V = yyjson::one_of_variant<R, int>;
        return {std::get<0>(yyjson::read("[[1,1]]").cast<V>())[0].i, std::get<0>(yyjson::read<V>("[[1,1]]"))[0].i};
    }
    template <typename M>
    std::array<std::size_t, 2> held_mark_indices()
    {
        using V = yyjson::one_of_variant<std::vector<derived::HeldMark<M>>, int>;
        const auto* json = R"([{"m":[1,1]}])";
        return {std::get<0>(yyjson::read(json).cast<V>())[0].m.i, std::get<0>(yyjson::read<V>(json))[0].m.i};
    }
}  // namespace

TEST(DerivedRanges, ReadPolicies)
{
    using namespace derived;
    static_assert(yyjson::detail::policy_sensitive<std::vector<Row>>);
    static_assert(yyjson::detail::policy_sensitive<Rows>);
    static_assert(yyjson::detail::policy_sensitive<TaggedRows<int>>);
    static_assert(yyjson::detail::policy_sensitive<RowMap>);
    const auto expected = first_indices<std::vector<Row>>("[[1,1]]");
    EXPECT_EQ(expected[0], 0);
    EXPECT_EQ(expected[1], 0);
    EXPECT_EQ(first_indices<Rows>("[[1,1]]"), expected);
    EXPECT_EQ(first_indices<TaggedRows<int>>("[[1,1]]"), expected);
    EXPECT_EQ((first_indices<std::map<std::string, Row>>(R"({"k":[1,1]})")), expected);
    EXPECT_EQ(first_indices<RowMap>(R"({"k":[1,1]})"), expected);
    for (const auto* json : {"[[1,1]]", "[[1,2]]", "[[1],[2,2]]"}) expect_read_as<Rows, std::vector<Row>>(json);

    // a caster of an element, `final` or not, casts its view with the same policies
    const auto marks = mark_indices<std::vector<Mark>>();
    EXPECT_EQ(marks, (std::array<std::size_t, 2>{0, 0}));
    EXPECT_EQ(mark_indices<Marks>(), marks);
    EXPECT_EQ(mark_indices<std::vector<FinalMark>>(), marks);
    EXPECT_EQ(mark_indices<FinalMarks>(), marks);
    EXPECT_EQ(held_mark_indices<IntoMark>(), marks);
    EXPECT_EQ(held_mark_indices<FinalIntoMark>(), marks);
}

TEST(DerivedRanges, ElementConditions)
{
    using namespace derived;
    // a missing key of an element that a pattern of another field also matches
    for (const auto* json : {R"({"ab":[{}]})", R"({"ax":[{}]})", R"({"ab":[{"x":1}]})"})
        expect_read_as<PatternFields<Points>, PatternFields<std::vector<Point>>>(json);
    EXPECT_THROW((void)yyjson::read<PatternFields<Points>>(R"({"ab":[{}]})"), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<PatternFields<Points>>(R"({"ax":[{}]})").a.at("ax").size(), 1);

    // the constant that a member of an element equals, as JSON values
    for (const auto* json : {R"([{"v":{"x":1,"z":2}}])", R"([{"v":{"x":1}}])", R"([{"v":{"x":2}}])"})
        expect_read_as<Constants, std::vector<Constant>>(json);
    EXPECT_THROW((void)yyjson::read<Constants>(R"([{"v":{"x":1,"z":2}}])"), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<Constants>(R"([{"v":{"x":1}}])").size(), 1);
}

TEST(DerivedRanges, MergedValues)
{
    using namespace derived;
    // a value that is merged into an element is checked as a whole
    const auto merge = []<typename M>(std::type_identity<M>) {
        auto m = M();
        m["k"].a = 1;
        auto error = std::string();
        try
        {
            yyjson::merge_into(R"({"k":{"b":2}})", m);
        }
        catch (const yyjson::bad_cast& e)
        {
            error = e.what();
        }
        return std::tuple(error, m["k"].a, m["k"].b);
    };
    const auto expected = merge(std::type_identity<std::map<std::string, Choice>>{});
    EXPECT_NE(std::get<0>(expected).find("more than one subschema of oneOf"), std::string::npos);
    EXPECT_EQ(std::get<1>(expected), 1);
    EXPECT_EQ(std::get<2>(expected), std::nullopt);
    EXPECT_EQ(merge(std::type_identity<Choices>{}), expected);
}

// the strings that a range keeps of the text that it was read from
namespace derived
{
    struct Views : std::vector<std::string_view>
    {
        using vector::vector;
    };
    struct ConstViews : std::vector<std::string_view>
    {
        auto begin() const { return cbegin(); }
        auto end() const { return cend(); }
    };
    template <typename>
    struct Tag
    {
    };
    struct TaggedViewMap : std::map<std::string, std::string_view>, Tag<int>
    {
    };
    template <int N>
    struct NumberedViewMap : std::map<std::string, std::string_view>
    {
    };
    struct ViewKeys : std::map<std::string_view, int>
    {
    };
    struct ViewSet : std::set<std::string_view>
    {
    };
    struct RegisteredViews : std::vector<std::string_view>
    {
        int index = 0;
    };
    struct Word : std::string_view
    {
        Word() = default;
        Word(std::string_view s) : std::string_view(s) {}
    };
    struct JsonViews : std::vector<yyjson::json_view>
    {
    };

    // a range of the user that copies the strings that it is given and keeps them
    template <typename E>
    struct Copying
    {
        std::list<std::string> store;
        std::vector<E> views;
        using value_type = E;
        auto begin() const { return views.begin(); }
        auto end() const { return views.end(); }
        void push_back(std::string_view s) { views.push_back(store.emplace_back(s)); }
    };
    struct CopiedTexts : Copying<std::string_view>
    {
    };
    struct Name : std::string
    {
    };
    struct SkippedViews
    {
        int i = 0;
        Views v;
    };
    struct Names : std::vector<std::string>
    {
    };

    // a `final` caster that reads a borrowed string only into a value that it is given, which an element does not
    // use, so an element is read by its fields; and a `final` caster that reads a whole value
    struct Borrowed
    {
        std::string_view s;
    };
    struct BorrowedList : std::vector<Borrowed>
    {
    };
    struct Token
    {
        explicit Token(int i) : i(i) {}
        int i;
    };
    struct Node;
    struct Children : std::vector<Node>
    {
    };
    struct Node
    {
        Token id;
        const int sentinel;
        Children kids;
    };

    // an empty range of the user whose template argument is the class itself
    template <typename T>
    struct Components
    {
        const int* begin() const { return nullptr; }
        const int* end() const { return nullptr; }
    };
    struct Path : Components<Path>
    {
    };
#ifdef __cpp_lib_flat_map
    struct FlatViewMap : std::flat_map<std::string, std::string_view>
    {
    };
#endif
#ifdef __cpp_lib_flat_set
    struct FlatViews : std::flat_set<std::string_view>
    {
    };
    struct FlatNames : std::flat_set<std::string>
    {
    };
#endif
}  // namespace derived

VISITABLE_STRUCT(derived::RegisteredViews, index);
template <>
inline constexpr auto yyjson::annotations<derived::SkippedViews> = yyjson::annotate(yyjson::field("v", yyjson::skip));
template <>
struct yyjson::caster<derived::Names>
{
    static derived::Names from_json(const std::vector<std::string_view>& v)
    {
        auto names = derived::Names();
        for (const auto s : v) names.emplace_back(s);
        return names;
    }
};
template <>
struct yyjson::caster<derived::Borrowed> final
{
    static void from_json(derived::Borrowed& b, yyjson::reader::const_value_ref v) { b.s = *v.as_string(); }
};
template <>
struct yyjson::caster<derived::Node> final
{
    static derived::Node from_json(int i) { return derived::Node{derived::Token(i), i, {}}; }
};

TEST(DerivedRanges, BorrowedStrings)
{
    using namespace derived;
    // a range that would keep a string of the text after the text is gone is not read
    static_assert(!yyjson::readable<std::vector<std::string_view>>);
    static_assert(!yyjson::readable<Views>);
    static_assert(!yyjson::readable<ConstViews>);
    static_assert(!yyjson::readable<TaggedViewMap>);
    static_assert(!yyjson::readable<NumberedViewMap<1>>);
    static_assert(!yyjson::readable<ViewKeys>);
    static_assert(!yyjson::readable<ViewSet>);
    static_assert(!yyjson::readable<RegisteredViews>);
    static_assert(!yyjson::readable<Word>);
    static_assert(!yyjson::readable<BorrowedList>);
    static_assert(yyjson::readable<JsonViews> == yyjson::readable<std::vector<yyjson::json_view>>);
#ifdef __cpp_lib_flat_map
    static_assert(!yyjson::readable<FlatViewMap>);
#endif
#ifdef __cpp_lib_flat_set
    static_assert(!yyjson::readable<FlatViews>);
    static_assert(yyjson::readable<FlatNames>);
    EXPECT_EQ(yyjson::read<FlatNames>(R"(["b","a"])"), (FlatNames{{"a", "b"}}));
#endif
    static_assert(yyjson::detail::holds_json_view<JsonViews>);

    // a type that owns what it reads is read
    static_assert(yyjson::readable<CopiedTexts>);
    static_assert(yyjson::readable<Name>);
    static_assert(yyjson::readable<SkippedViews>);
    static_assert(yyjson::readable<Names>);
    static_assert(yyjson::readable<std::filesystem::path>);
    static_assert(yyjson::readable<yyjson::value>);
    static_assert(yyjson::readable<Node>);
    static_assert(!yyjson::detail::recursive_type<Path>);

    const auto texts = yyjson::read<CopiedTexts>(std::string(R"(["a\nb"])"));
    EXPECT_EQ(std::vector<std::string_view>(texts.begin(), texts.end()), (std::vector<std::string_view>{"a\nb"}));
    EXPECT_EQ(yyjson::read<Names>(R"(["a\nb","c"])"), (Names{{"a\nb", "c"}}));
    EXPECT_EQ(yyjson::read<Name>("[97,98]"), yyjson::read("[97,98]").cast<Name>());
    EXPECT_EQ(yyjson::read<Node>("3").id.i, 3);
    EXPECT_EQ(yyjson::read<SkippedViews>(R"({"i":1,"v":["x"]})").i, 1);

    // a document that lives as long as the views can give them
    const auto doc = yyjson::read(R"(["a\nb"])");
    EXPECT_EQ(doc.cast<Views>(), (Views{"a\nb"}));
}

// A visitable struct that derives from a container is read from an object by its fields, and from an array only
// when the elements can be read.  Elements that hold the struct again do not make the struct recursive.
namespace derived
{
    struct Frozen
    {
        const int x = 0;
    };
    struct FrozenTree;
    struct FrozenKids : std::vector<FrozenTree>
    {
        int index = 0;
    };
    struct FrozenTree
    {
        const int x = 0;
        FrozenKids kids;
    };
    struct LeafTree;
    struct LeafKids : std::vector<LeafTree>
    {
        int index = 0;
    };
    struct LeafTree
    {
        Frozen leaf;
        LeafKids kids;
    };
    struct Tree;
    struct Kids : std::vector<Tree>
    {
        int index = 0;
    };
    struct Tree
    {
        int x = 0;
        Kids kids;
    };

    // a variant whose alternative that cannot be written holds the variant only in the elements
    struct Unwritable
    {
        int* p = nullptr;
    };
    struct Group;
    using Piece = std::variant<int, Group>;
    struct Pieces : std::vector<Piece>
    {
        int index = 0;
    };
    struct Group
    {
        Unwritable u;
        Pieces pieces;
    };
    struct PlainGroup
    {
        Unwritable u;
        int index = 0;
    };
}  // namespace derived

VISITABLE_STRUCT(derived::FrozenKids, index);
VISITABLE_STRUCT(derived::LeafKids, index);
VISITABLE_STRUCT(derived::Kids, index);
VISITABLE_STRUCT(derived::Pieces, index);

namespace
{
    template <typename K>
    void expect_read_from_object_only()
    {
        static_assert(yyjson::readable<K>);
        EXPECT_EQ(yyjson::read<K>(R"({"index":3})").index, 3);
        EXPECT_EQ(yyjson::read(R"({"index":3})").cast<K>().index, 3);
        EXPECT_THROW((void)yyjson::read<K>("[{}]"), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read("[{}]").cast<K>(), yyjson::bad_cast);
    }
}  // namespace

TEST(DerivedRanges, VisitableStructs)
{
    using namespace derived;
    static_assert(!yyjson::readable<FrozenTree>);
    static_assert(!yyjson::readable<LeafTree>);
    static_assert(!yyjson::detail::recursive_type<FrozenTree>);
    expect_read_from_object_only<FrozenKids>();
    expect_read_from_object_only<LeafKids>();

    static_assert(yyjson::readable<Tree>);
    const auto json = std::string_view(R"([{"x":1,"kids":{"index":5}}])");
    const auto kids = yyjson::read<Kids>(json);
    ASSERT_EQ(kids.size(), 1);
    EXPECT_EQ(kids[0].x, 1);
    EXPECT_EQ(kids[0].kids.index, 5);
    const auto cast = yyjson::read(json).cast<Kids>();
    ASSERT_EQ(cast.size(), 1);
    EXPECT_EQ(cast[0].kids.index, 5);

    static_assert(!yyjson::writable<std::variant<int, PlainGroup>>);
    static_assert(!yyjson::writable<Piece>);
}

// A `final` caster that writes a recursive class hides the fields of the class as one that is not `final` does.
namespace derived
{
    template <bool Final>
    struct Handle;
    template <bool Final>
    struct Handles : std::vector<Handle<Final>>
    {
    };
    template <bool Final>
    struct Handle
    {
        int* raw = nullptr;
        Handles<Final> kids;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Handle<true>> final
{
    static int to_json(const derived::Handle<true>&) { return 42; }
};
template <>
struct yyjson::caster<derived::Handle<false>>
{
    static int to_json(const derived::Handle<false>&) { return 42; }
};

TEST(DerivedRanges, FinalCasterWrites)
{
    using namespace derived;
    static_assert(yyjson::writable<Handle<false>>);
    static_assert(yyjson::writable<Handle<true>>);
    EXPECT_EQ(yyjson::write(Handle<true>()), yyjson::write(Handle<false>()));
}

// The writer does not call a `to_json` whose result it cannot write, and writes the elements instead.  A recursive
// class whose elements cannot be written is then not writable.
namespace derived
{
    template <bool Final>
    struct Entry;
    template <bool Final>
    struct Entries : std::vector<Entry<Final>>
    {
    };
    template <bool Final>
    struct Entry
    {
        int* raw = nullptr;
        Entries<Final> kids;
    };
    template <bool Final>
    struct Numbers : std::vector<int>
    {
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Entries<true>> final
{
    static int* to_json(const derived::Entries<true>&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Entries<false>>
{
    static int* to_json(const derived::Entries<false>&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Numbers<true>> final
{
    static int* to_json(const derived::Numbers<true>&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Numbers<false>>
{
    static int* to_json(const derived::Numbers<false>&) { return nullptr; }
};

TEST(DerivedRanges, IgnoredToJson)
{
    using namespace derived;
    static_assert(!yyjson::writable<Entries<false>>);
    static_assert(!yyjson::writable<Entries<true>>);
    static_assert(!yyjson::writable<Entry<false>>);
    static_assert(!yyjson::writable<Entry<true>>);
    EXPECT_EQ(std::string_view(yyjson::write(Numbers<false>{{1, 2}})), "[1,2]");
    EXPECT_EQ(std::string_view(yyjson::write(Numbers<true>{{1, 2}})), "[1,2]");
}

// A type whose caster translates it to a type that holds it is read without a check that depends on itself.
// A write with validation finds the NaN in the field of `Gauge`, which its caster returns.
namespace derived
{
    struct Label
    {
        int id = 0;
    };
    struct LabelRepr
    {
        int id = 0;
        std::vector<Label> kids;
    };
    template <bool Final>
    struct Gauge
    {
        double x = std::numeric_limits<double>::quiet_NaN();
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Label>
{
    static derived::LabelRepr to_json(const derived::Label& l) { return {l.id, {}}; }
    static derived::Label from_json(const derived::LabelRepr& r) { return {r.id}; }
};
template <>
struct yyjson::caster<derived::Gauge<true>> final
{
    static double to_json(const derived::Gauge<true>& g) { return g.x; }
    static derived::Gauge<true> from_json(double d) { return {d}; }
};
template <>
struct yyjson::caster<derived::Gauge<false>>
{
    static double to_json(const derived::Gauge<false>& g) { return g.x; }
    static derived::Gauge<false> from_json(double d) { return {d}; }
};

TEST(DerivedRanges, TranslatedTypes)
{
    using namespace derived;
    EXPECT_EQ(yyjson::read<Label>(R"({"id":1,"kids":[]})").id, 1);
    const auto as_null = yyjson::WriteFlag::InfAndNanAsNull;
    EXPECT_THROW((void)yyjson::write(Gauge<false>{}, as_null, yyjson::with_validation), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::write(Gauge<true>{}, as_null, yyjson::with_validation), yyjson::bad_cast);
}

// NOLINTEND
