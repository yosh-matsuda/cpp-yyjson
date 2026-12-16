#include <filesystem>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <ranges>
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
    static derived::Mark from_json(CasterReadValue j) { return {j.cast<derived::Row>().index()}; }
};
template <>
struct yyjson::caster<derived::FinalMark> final
{
    static derived::FinalMark from_json(CasterReadValue j) { return {j.cast<derived::Row>().index()}; }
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
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
        if (const auto direct = read_root_directly(json, yyjson::ReadFlag::NoFlag, [&](auto& reader) {
                return std::to_string(first(reader.template read_root<V>()));
            }))
            indices[2] = std::stoul(*direct);
#endif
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
    EXPECT_NE(std::get<0>(expected).find(R"(more than one of ["a"], ["b"])"), std::string::npos);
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
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    struct JsonViews : std::vector<yyjson::json_view>
    {
    };
#endif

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
    struct CopyingSet
    {
        using key_type = std::string_view;
        std::list<std::string> store;
        std::set<key_type> views;
        auto begin() const { return views.begin(); }
        auto end() const { return views.end(); }
        auto size() const { return views.size(); }
        auto insert(std::set<key_type>::iterator hint, key_type s) { return views.insert(hint, store.emplace_back(s)); }
    };
    struct CopiedTextSet : CopyingSet
    {
    };
#if FIELD_RFL_STD_REFLECTION
    struct TextFields : Copying<std::string_view>
    {
    };
#if FIELD_RFL_ANNOTATIONS
    struct[[= yyjson::strict]] StrictTextFields : Copying<std::string_view>
    {
    };
#endif
#endif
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
#if FIELD_RFL_STD_REFLECTION
template <>
inline constexpr auto yyjson::annotations<derived::TextFields> = yyjson::annotate(yyjson::as_array);
#endif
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
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    static_assert(yyjson::readable<JsonViews> == yyjson::readable<std::vector<yyjson::json_view>>);
    static_assert(yyjson::detail::holds_json_view<JsonViews>);
#endif
#ifdef __cpp_lib_flat_map
    static_assert(!yyjson::readable<FlatViewMap>);
#endif
#ifdef __cpp_lib_flat_set
    static_assert(!yyjson::readable<FlatViews>);
    static_assert(yyjson::readable<FlatNames>);
    EXPECT_EQ(yyjson::read<FlatNames>(R"(["b","a"])"), (FlatNames{{"a", "b"}}));
#endif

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
    const auto cast_texts = yyjson::read(R"(["a\nb"])").cast<CopiedTexts>();
    ASSERT_EQ(cast_texts.views.size(), 1u);
    EXPECT_EQ(cast_texts.views.front(), "a\nb");
    EXPECT_THROW((void)yyjson::read("{}").cast<CopiedTexts>(), yyjson::bad_cast);
    EXPECT_EQ(yyjson::write(texts), R"(["a\nb"])");
    const auto set = yyjson::read<CopiedTextSet>(std::string(R"(["a\nb"])"));
    ASSERT_EQ(set.views.size(), 1u);
    EXPECT_EQ(*set.begin(), "a\nb");
#if FIELD_RFL_STD_REFLECTION
    static_assert(!yyjson::readable<TextFields>);
    const auto fields_doc = yyjson::read(R"([["owned"],["borrowed"]])");
    const auto fields = fields_doc.cast<TextFields>();
    EXPECT_EQ(fields.store, (std::list<std::string>{"owned"}));
    EXPECT_EQ(fields.views, (std::vector<std::string_view>{"borrowed"}));
#if FIELD_RFL_ANNOTATIONS
    static_assert(!yyjson::readable<StrictTextFields>);
#endif
#endif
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
    // a list has no reader of an array
    struct FrozenList : std::forward_list<Frozen>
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
VISITABLE_STRUCT(derived::FrozenList, index);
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
    expect_read_from_object_only<FrozenList>();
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
// A write with validation finds the NaN that the caster of `Gauge` returns, with or without `final`.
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
        double x = 1;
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
    static double to_json(const derived::Gauge<true>&) { return std::numeric_limits<double>::quiet_NaN(); }
    static derived::Gauge<true> from_json(double d) { return {d}; }
};
template <>
struct yyjson::caster<derived::Gauge<false>>
{
    static double to_json(const derived::Gauge<false>&) { return std::numeric_limits<double>::quiet_NaN(); }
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

// The writer writes a map as an object before it tries a `to_json` that returns an array, but only when it can
// write the values.  A recursive value that cannot be written leaves the array.
namespace derived
{
    struct Branch;
    struct Branches : std::map<std::string, Branch>
    {
    };
    struct Branch
    {
        int* raw = nullptr;
        Branches kids;
    };
    struct Grove : std::map<std::string, Branch>
    {
    };
    struct Leaf;
    struct Leaves : std::vector<Leaf>
    {
    };
    struct Leaf
    {
        int v = 1;
        Leaves kids;
    };
    struct Orchard : std::map<std::string, Leaf>
    {
    };
    struct Stem;
    struct Stems : std::map<std::string, Stem>
    {
    };
    struct Stem
    {
        Stems kids;
        int* raw = nullptr;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Branches>
{
    static std::vector<int> to_json(const derived::Branches&) { return {1}; }
};
template <>
struct yyjson::caster<derived::Grove>
{
    static std::vector<int> to_json(const derived::Grove&) { return {1}; }
};
template <>
struct yyjson::caster<derived::Orchard>
{
    static std::vector<int> to_json(const derived::Orchard&) { return {1}; }
};
template <>
struct yyjson::caster<derived::Stems>
{
    static std::vector<int> to_json(const derived::Stems&) { return {1}; }
};

TEST(DerivedRanges, ObjectBeforeTranslation)
{
    using namespace derived;
    static_assert(!yyjson::writable<Branch> && !yyjson::writable<Stem>);
    static_assert(yyjson::writable<Branches> && yyjson::writable<Grove> && yyjson::writable<Orchard> &&
                  yyjson::writable<Stems>);
    const auto branches = Branches{{{"a", Branch{}}}};
    const auto grove = Grove{{{"a", Branch{}}}};
    const auto orchard = Orchard{{{"a", Leaf{}}}};
    const auto stems = Stems{{{"a", Stem{}}}};
    EXPECT_EQ(std::string_view(yyjson::write(branches)), "[1]");
    EXPECT_EQ(std::string_view(yyjson::write(grove)), "[1]");
    EXPECT_EQ(std::string_view(yyjson::write(orchard)), R"({"a":{"v":1,"kids":[]}})");
    EXPECT_EQ(std::string_view(yyjson::write(stems)), "[1]");
    EXPECT_EQ(std::string_view(yyjson::value(branches).write()), "[1]");
    EXPECT_EQ(std::string_view(yyjson::value(grove).write()), "[1]");
    EXPECT_EQ(std::string_view(yyjson::value(orchard).write()), R"({"a":{"v":1,"kids":[]}})");
    EXPECT_EQ(std::string_view(yyjson::value(stems).write()), "[1]");
}

// A type that the writer writes through a caster that is not `final` is checked as the value that the caster
// returns, and not by its fields.  A class that derives from a range is checked by its elements, which include the
// keys of a map that the writer writes as an array of pairs.
namespace derived
{
    struct Twig;
    struct Twigs : std::vector<Twig>
    {
    };
    struct Twig
    {
        int* raw = nullptr;
        Twigs kids;
    };
    template <bool Final>
    struct Panel
    {
        Twig twig;
    };
    struct Sprout
    {
        int x = 0;
    };
    struct TwigList : std::vector<Twig>
    {
    };
    struct PointerMap : std::map<int*, PointerMap>
    {
    };
    struct Bough;
    struct Boughs : std::vector<Bough>
    {
    };
    struct Bough
    {
        int raw = 0;
        Boughs kids;
    };
    struct BoughList : std::vector<Bough>
    {
    };
    struct PointerHolder
    {
        PointerMap map;
    };
    struct PointerMaps : std::vector<std::map<int*, PointerMaps>>
    {
    };
    struct Pick
    {
        Twig twig;
    };
    struct Moved
    {
        Twig twig;
    };
    struct InPlace
    {
        Twig twig;
    };
    struct Generic
    {
        Twig twig;
    };
    struct Shoot;
    struct Shoots : std::vector<Shoot>
    {
    };
    struct Bud
    {
        int v = 1;
    };
    struct Sheath
    {
        Bud bud;
    };
    struct Shoot
    {
        int* raw = nullptr;
        Sheath sheath;
        Shoots kids;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Panel<true>> final
{
    static int to_json(const derived::Panel<true>&) { return 42; }
};
template <>
struct yyjson::caster<derived::Panel<false>>
{
    static int to_json(const derived::Panel<false>&) { return 42; }
};
template <>
struct yyjson::caster<derived::Sprout>
{
    static derived::Twig to_json(const derived::Sprout&) { return {}; }
};
template <>
struct yyjson::caster<derived::TwigList>
{
    static int* to_json(const derived::TwigList&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Bough>
{
    static int* to_json(const derived::Bough&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::BoughList>
{
    static int* to_json(const derived::BoughList&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Pick> final
{
    static int to_json(const derived::Pick&) { return 1; }
    static int* to_json(derived::Pick&&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::Moved> final
{
    static int to_json(derived::Moved&&) { return 2; }
};
template <>
struct yyjson::caster<derived::InPlace> final
{
    static void to_json(yyjson::writer::value_ref v, const derived::InPlace&) { v = 3; }
};
template <>
struct yyjson::caster<derived::Generic> final
{
    template <typename U>
    requires std::same_as<std::remove_cvref_t<U>, derived::Generic>
    static int to_json(U&&)
    {
        return 4;
    }
};
template <>
struct yyjson::caster<derived::Bud>
{
    static derived::Shoots to_json(const derived::Bud&) { return {}; }
};

TEST(DerivedRanges, CasterResults)
{
    using namespace derived;
    static_assert(yyjson::writable<Panel<false>>);
    EXPECT_EQ(std::string_view(yyjson::write(Panel<false>{})), "42");
    EXPECT_EQ(std::string_view(yyjson::value(Panel<false>{}).write()), "42");
    static_assert(yyjson::writable<Panel<true>>);
    EXPECT_EQ(std::string_view(yyjson::write(Panel<true>{})), "42");
    EXPECT_EQ(std::string_view(yyjson::value(Panel<true>{}).write()), "42");
    static_assert(!yyjson::writable<Twig>);
    static_assert(!yyjson::writable<Sprout>);
    static_assert(!yyjson::writable<TwigList>);
    static_assert(!yyjson::writable<PointerMap>);
    static_assert(!yyjson::writable<Bough> && !yyjson::writable<BoughList>);
    static_assert(!yyjson::writable<PointerHolder> && !yyjson::writable<PointerMaps>);
    static_assert(!yyjson::writable<Shoots> && !yyjson::writable<Sheath>);
}

// A map that leads back to itself and whose keys are not strings is written as an array of its pairs, which a
// caster can write, `final` or not.  A map with string keys is written as an object, without the caster of its pairs.
namespace derived
{
    struct DomRow
    {
        std::pair<yyjson::value, std::vector<DomRow>> row;
    };
    using DomTable = std::map<std::string, decltype(DomRow::row)>;
    struct NamedNode
    {
        std::map<std::string, NamedNode> kids;
    };
    struct InPlaceTree
    {
        std::vector<InPlaceTree> kids;
    };
    struct FinalNode;
    struct FinalKids : std::map<int*, FinalNode>
    {
    };
    struct FinalNode
    {
        FinalKids kids;
    };
    struct HiddenNode;
    struct HiddenKids : std::map<int, HiddenNode>
    {
    };
    struct HiddenNode
    {
        HiddenKids kids;
        int* raw = nullptr;
    };
    class PointerKey
    {
        int n_ = 0;

    public:
        auto operator<=>(const PointerKey&) const = default;
    };
    struct PointerKeyMap : std::map<PointerKey, PointerKeyMap>
    {
    };
    struct PairNode;
    struct PairKids : std::map<int*, PairNode>
    {
    };
    struct PairNode
    {
        PairKids kids;
    };
    struct SelfPair;
    using SelfPairBase = std::pair<int, SelfPair&>;
    struct SelfPair : SelfPairBase
    {
        SelfPair() : SelfPairBase(0, *this) {}
        SelfPair(const SelfPair&) : SelfPair() {}
        std::vector<SelfPair> children;
    };
}  // namespace derived

template <typename U>
requires std::same_as<U, derived::NamedNode> && yyjson::writable<U>
struct yyjson::caster<std::pair<const std::string, U>>
{
    static int to_json(const std::pair<const std::string, U>&) { return 7; }
};
template <>
struct yyjson::caster<derived::InPlaceTree>
{
    static void to_json(yyjson::writer::value_ref v, const derived::InPlaceTree&) { v = 1; }
    template <typename U>
    requires yyjson::writable<U>
    static int to_json(const U&)
    {
        return 2;
    }
};
template <>
struct yyjson::caster<derived::FinalKids::value_type> final
{
    static int to_json(const derived::FinalKids::value_type&) { return 7; }
};
template <>
struct yyjson::caster<derived::HiddenKids::value_type>
{
    static int to_json(const derived::HiddenKids::value_type&) { return 7; }
};
template <>
struct yyjson::caster<derived::PointerKey>
{
    static int* to_json(const derived::PointerKey&) { return nullptr; }
};
template <>
struct yyjson::caster<derived::PairKids::value_type>
{
    static int to_json(const derived::PairKids::value_type&) { return 7; }
};
template <>
struct std::tuple_size<derived::SelfPair> : std::tuple_size<derived::SelfPairBase>
{
};
template <std::size_t I>
struct std::tuple_element<I, derived::SelfPair> : std::tuple_element<I, derived::SelfPairBase>
{
};
VISITABLE_STRUCT(derived::SelfPair, children);

TEST(DerivedRanges, RecursiveMapEntries)
{
    using namespace derived;
    static_assert(yyjson::writable<DomTable>);
    auto table = DomTable{};
    table["k"].first = 1;
    EXPECT_EQ(std::string_view(yyjson::write(table)), R"({"k":[1,[]]})");
    EXPECT_EQ(std::string_view(yyjson::value(table).write()), R"({"k":[1,[]]})");

    static_assert(yyjson::writable<NamedNode>);
    auto named = NamedNode{};
    named.kids["a"];
    EXPECT_EQ(std::string_view(yyjson::write(named)), R"({"kids":{"a":{"kids":{}}}})");
    EXPECT_EQ(std::string_view(yyjson::value(named).write()), R"({"kids":{"a":{"kids":{}}}})");

    static_assert(yyjson::writable<InPlaceTree>);
    EXPECT_EQ(std::string_view(yyjson::write(InPlaceTree{})), "1");
    EXPECT_EQ(std::string_view(yyjson::value(InPlaceTree{}).write()), "1");

    static_assert(yyjson::writable<FinalKids> && yyjson::writable<FinalNode>);
    auto final_kids = FinalKids{};
    final_kids[nullptr];
    EXPECT_EQ(std::string_view(yyjson::write(final_kids)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(final_kids).write()), "[7]");

    static_assert(yyjson::writable<HiddenKids> && !yyjson::writable<HiddenNode>);
    auto hidden_kids = HiddenKids{};
    hidden_kids[3];
    EXPECT_EQ(std::string_view(yyjson::write(hidden_kids)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(hidden_kids).write()), "[7]");

    static_assert(!yyjson::writable<PointerKeyMap>);

    static_assert(yyjson::writable<PairNode>);
    EXPECT_EQ(std::string_view(yyjson::write(PairNode{})), R"({"kids":[]})");
    EXPECT_EQ(std::string_view(yyjson::value(PairNode{}).write()), R"({"kids":[]})");

    static_assert(yyjson::writable<std::vector<SelfPair>>);
    EXPECT_EQ(std::string_view(yyjson::write(std::vector<SelfPair>(1))), R"([{"children":[]}])");
    EXPECT_EQ(std::string_view(yyjson::value(std::vector<SelfPair>(1)).write()), R"([{"children":[]}])");
}

// A `final` caster does not hide the fields of its type from `writable`, which does not resolve its `to_json` when
// an earlier reflected field cannot be written.  A `to_json` that requires `writable` of its own type would depend
// on itself.  The writer calls the `final` caster of a range whose elements it cannot write.
namespace derived
{
    struct Thicket
    {
        int* raw = nullptr;
        std::vector<Thicket> kids;
    };
    struct Hedge
    {
        Thicket thicket;
    };
    struct Copse : std::map<std::string, Thicket>
    {
    };
    struct Seed
    {
        int n = 0;
    };
    struct Pod
    {
        int* bad = nullptr;
        Seed seed;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Hedge> final
{
    template <typename U>
    requires yyjson::writable<U>
    static void to_json(yyjson::writer::value_ref&, const U&)
    {
    }
};
template <>
struct yyjson::caster<derived::Copse> final
{
    static std::vector<int> to_json(const derived::Copse&) { return {42}; }
};
template <>
struct yyjson::caster<derived::Seed> final
{
    template <typename U>
    requires yyjson::writable<U>
    static int to_json(const U&)
    {
        return 0;
    }
};

TEST(DerivedRanges, FinalCastersOfRecursiveFields)
{
    using namespace derived;
    static_assert(!yyjson::writable<Hedge> && !yyjson::writable<Pod>);
    static_assert(yyjson::writable<Copse>);
    auto copse = Copse{};
    copse["a"];
    EXPECT_EQ(std::string_view(yyjson::write(copse)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(copse).write()), "[42]");
}

// A variant checks the alternatives that do not lead back to it, so a recursive map that holds one is written by
// its caster.
namespace derived
{
    struct Fruit;
    struct Fruits : std::map<std::string, Fruit>
    {
    };
    struct Fruit
    {
        std::variant<int*, Fruits> field;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Fruits>
{
    static std::vector<int> to_json(const derived::Fruits&) { return {7}; }
};

TEST(DerivedRanges, VariantOfRecursiveMap)
{
    using namespace derived;
    static_assert(yyjson::writable<Fruits> && !yyjson::writable<Fruit>);
    const auto fruits = Fruits{{{"a", Fruit{}}}};
    EXPECT_EQ(std::string_view(yyjson::write(fruits)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(fruits).write()), "[7]");
}

// A map that leads back to itself through its values, which cannot be written, is an array of its pairs when a caster
// writes the pairs.  A wrapper of a variant that leads back to the map through it does not hide the variant.
namespace derived
{
    struct Frond;
    struct Fronds : std::map<std::string, Frond>
    {
    };
    struct Frond
    {
        int* raw = nullptr;
        Fronds kids;
    };
    struct Limb;
    struct Limbs : std::map<std::string, Limb>
    {
    };
    struct Limb
    {
        std::variant<int*, Limbs> v;
    };
    struct Stalk;
    struct Stalks : std::map<std::string, Stalk>
    {
    };
    struct Stalk
    {
        std::variant<int*, Stalks> v;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Fronds::value_type>
{
    static int to_json(const derived::Fronds::value_type&) { return 8; }
};
template <>
inline constexpr auto yyjson::annotations<derived::Limb> = yyjson::annotate(yyjson::transparent);
template <>
struct yyjson::caster<derived::Limbs>
{
    static std::vector<int> to_json(const derived::Limbs&) { return {42}; }
};
template <>
inline constexpr auto yyjson::annotations<derived::Stalk> = yyjson::annotate(yyjson::as_array);
namespace derived
{
    struct Spur;
    struct Spurs : std::vector<Spur>
    {
    };
    struct Spur
    {
        int head = 1;
        Spurs rest;
    };
}  // namespace derived
template <>
inline constexpr auto yyjson::annotations<derived::Spur> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
template <>
struct yyjson::caster<derived::Stalks>
{
    static std::vector<int> to_json(const derived::Stalks&) { return {42}; }
};

TEST(DerivedRanges, RecursiveMapsOfUnwritableValues)
{
    using namespace derived;
    static_assert(yyjson::writable<Fronds> && !yyjson::writable<Frond>);
    auto fronds = Fronds();
    fronds["a"];
    EXPECT_EQ(std::string_view(yyjson::write(fronds)), "[8]");
    EXPECT_EQ(std::string_view(yyjson::value(fronds).write()), "[8]");
    static_assert(yyjson::writable<Limbs> && !yyjson::writable<Limb>);
    auto limbs = Limbs();
    limbs["a"];
    EXPECT_EQ(std::string_view(yyjson::write(limbs)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(limbs).write()), "[42]");
    static_assert(yyjson::writable<Stalks> && !yyjson::writable<Stalk>);
    auto stalks = Stalks();
    stalks["a"];
    EXPECT_EQ(std::string_view(yyjson::write(stalks)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(stalks).write()), "[42]");
    // the extra items that lead back to the struct through a derived container are not checked again
    static_assert(yyjson::writable<Spur>);
    auto spur = Spur();
    spur.rest.push_back(Spur{2, {}});
    EXPECT_EQ(std::string_view(yyjson::write(spur)), "[1,[2]]");
    EXPECT_EQ(std::string_view(yyjson::value(spur).write()), "[1,[2]]");
}

// Not yet: version 2.2 writes these.  A `final` caster with overloads or a template does not hide the fields of its
// type, and a variant in a container is checked with the alternatives that lead back to it.
namespace derived
{
    struct Planter
    {
        Panel<true> panel;
    };
    struct Berry;
    struct Berries : std::map<std::string, Berry>
    {
    };
    struct Berry
    {
        std::vector<std::variant<int*, Berries>> field;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Berries>
{
    static std::vector<int> to_json(const derived::Berries&) { return {7}; }
};

TEST(DerivedRanges, DISABLED_HiddenRecursiveFields)
{
    using namespace derived;
    EXPECT_TRUE(yyjson::writable<Pick> && yyjson::writable<Generic>);
    EXPECT_TRUE(yyjson::writable<Berries>);
}

// A field whose caster returns a value that cannot be written is read and merged without a write of it.
namespace derived
{
    struct Crate
    {
        int x = 0;
    };
    struct Holder
    {
        Crate crate;
    };
    struct CrateShelf
    {
        std::optional<Holder> holder;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Crate>
{
    static derived::Twig to_json(const derived::Crate&) { return {}; }
    static derived::Crate from_json(int v) { return {v}; }
};
template <>
inline constexpr auto yyjson::annotations<derived::Holder> =
    yyjson::annotate(yyjson::field("crate", yyjson::minimum(0)));
template <>
inline constexpr auto yyjson::annotations<derived::CrateShelf> =
    yyjson::annotate(yyjson::field("holder", yyjson::min_properties(1)));

TEST(DerivedRanges, UnwritableCasterResults)
{
    using namespace derived;
    static_assert(!yyjson::writable<Crate>);
    EXPECT_EQ(yyjson::read<Holder>(R"({"crate":3})").crate.x, 3);
    auto merged = Holder{};
    yyjson::merge_into(R"({"crate":4})", merged);
    EXPECT_EQ(merged.crate.x, 4);
    EXPECT_THROW(yyjson::merge_into(R"({"crate":-1})", merged), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<Holder>(R"({"crate":-1})"), yyjson::bad_cast);
    auto shelf = CrateShelf{};
    yyjson::merge_into(R"({"holder":{"crate":5}})", shelf);
    ASSERT_TRUE(shelf.holder);
    EXPECT_EQ(shelf.holder->crate.x, 5);
    shelf.holder.reset();
    EXPECT_THROW(yyjson::merge_into(R"({"holder":{}})", shelf), yyjson::bad_cast);
}

// The writer writes a range by its caster when it cannot write the elements.  The elements are checked as the
// writer gives them, through the caster of their pairs and through a range that hides its container.  The value
// that a caster returns is checked when it holds a type that is recursive only through a derived container.
namespace derived
{
    struct Basket
    {
        Twigs kids;
    };
    struct Pebble
    {
        int x = 0;
    };
    struct PebbleMap : std::map<std::string, Pebble>
    {
    };
    struct Gravel
    {
        int x = 0;
    };
    struct Thorn;
    struct Thorns : std::map<std::string, Thorn>
    {
    };
    struct Thorn
    {
        int* raw = nullptr;
        Thorns kids;
    };
    struct Tray
    {
        Leaves kids;
    };
    struct Seedling
    {
        int x = 0;
    };
    struct Burr;
    struct Burrs : std::map<int*, Burr>
    {
    };
    struct Burr
    {
        Burrs bad;
        int n = 0;
    };
    struct BurrGrove : std::map<std::string, Burr>
    {
    };
    struct BurrHolder
    {
        BurrGrove g;
        std::vector<BurrGrove> gs;
        std::map<std::string, BurrGrove> gm;
    };
    struct MutableGrove : std::map<std::string, Burr>
    {
    };
    struct MutableHolder
    {
        MutableGrove g;
    };
    class BurrBox
    {
        std::map<std::string, Burr> m_;

    public:
        auto begin() const { return m_.begin(); }
        auto end() const { return m_.end(); }
        auto size() const { return m_.size(); }
        void add() { m_["a"]; }
    };
    class BurrBase : private std::map<std::string, Burr>
    {
    public:
        using map::begin;
        using map::end;
        using map::size;
        void add() { (*this)["a"]; }
    };
    struct Knot;
    struct Knots : std::map<int*, Knot>
    {
    };
    struct Knot
    {
        Knots bad;
        int n = 0;
    };
    using KnotMap = std::map<std::string, Knot>;
    using KnotIntMap = std::map<int, Knot>;
    struct Spire : std::vector<Spire>
    {
    };
    struct Finial
    {
        Spire child;
    };
    struct Pith
    {
        std::vector<Pith> v;
        int* raw = nullptr;
    };
    struct PithMap : std::map<std::string, Pith>
    {
    };
    struct Rind;
    struct RindMap;
    class RindBack
    {
        std::vector<RindMap> v_;

    public:
        const RindMap* begin() const;
        const RindMap* end() const;
        std::size_t size() const { return 0; }
    };
    struct RindMap : std::map<std::string, Rind>
    {
    };
    struct Rind
    {
        std::vector<Rind> kids;
        RindBack back;
    };
    inline const RindMap* RindBack::begin() const { return v_.data(); }
    inline const RindMap* RindBack::end() const { return v_.data() + v_.size(); }
}  // namespace derived

template <>
struct yyjson::caster<derived::Pebble>
{
    static std::vector<derived::Basket> to_json(const derived::Pebble&) { return {}; }
};
template <>
struct yyjson::caster<derived::PebbleMap>
{
    static std::vector<int> to_json(const derived::PebbleMap&) { return {42}; }
};
template <>
struct yyjson::caster<derived::Gravel>
{
    static const std::vector<derived::Basket>& to_json(const derived::Gravel&) noexcept
    {
        static const auto baskets = std::vector<derived::Basket>{};
        return baskets;
    }
};
template <>
struct yyjson::caster<derived::Thorns>
{
    static std::vector<derived::Basket> to_json(const derived::Thorns&) { return {}; }
};
template <>
struct yyjson::caster<derived::Seedling>
{
    static std::vector<derived::Tray> to_json(const derived::Seedling&) { return {derived::Tray{}}; }
};
template <>
struct yyjson::caster<derived::BurrGrove> final
{
    static std::vector<int> to_json(const derived::BurrGrove&) { return {42}; }
};
template <>
struct yyjson::caster<derived::MutableGrove>
{
    static std::vector<int> to_json(derived::MutableGrove&) { return {42}; }
};
template <>
struct yyjson::caster<derived::BurrBox>
{
    static std::vector<int> to_json(const derived::BurrBox&) { return {42}; }
};
template <>
struct yyjson::caster<derived::BurrBase>
{
    static std::vector<int> to_json(const derived::BurrBase&) { return {42}; }
};
template <>
struct yyjson::caster<derived::KnotMap::value_type>
{
    static int to_json(const derived::KnotMap::value_type&) { return 7; }
};
template <>
struct yyjson::caster<derived::KnotIntMap::value_type>
{
    static int to_json(const derived::KnotIntMap::value_type&) { return 7; }
};
template <>
struct yyjson::caster<derived::Spire>
{
    static std::vector<derived::Finial> to_json(const derived::Spire& s)
    {
        return std::vector<derived::Finial>(s.size());
    }
};
template <>
struct yyjson::caster<derived::Pith>
{
    static int to_json(derived::Pith&&) { return 9; }
};
template <>
struct yyjson::caster<derived::PithMap>
{
    static std::vector<int> to_json(const derived::PithMap&) { return {42}; }
};
template <>
struct yyjson::caster<derived::RindMap>
{
    static std::vector<int> to_json(const derived::RindMap&) { return {42}; }
};

template <typename Cause>
inline constexpr bool names_caster_result = false;
template <typename T, typename Cause>
inline constexpr bool names_caster_result<yyjson::diagnostic::caster_result<T, Cause>> = true;

TEST(DerivedRanges, CastersOfRangeElements)
{
    using namespace derived;
    static_assert(!yyjson::writable<Pebble> && !yyjson::writable<Gravel> && !yyjson::writable<Thorns>);
    static_assert(!yyjson::writable<std::vector<Gravel>>);
    static_assert(names_caster_result<yyjson::detail::write_cause<Pebble>>);
    static_assert(yyjson::writable<PebbleMap>);
    auto pebbles = PebbleMap{};
    pebbles["a"];
    EXPECT_EQ(std::string_view(yyjson::write(pebbles)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(pebbles).write()), "[42]");
    static_assert(yyjson::writable<Seedling>);
    EXPECT_EQ(std::string_view(yyjson::write(Seedling{})), R"([{"kids":[]}])");

    static_assert(yyjson::writable<BurrHolder> && !yyjson::writable<MutableHolder>);
    auto holder = BurrHolder{};
    holder.gs.emplace_back();
    holder.gm["x"];
    EXPECT_EQ(std::string_view(yyjson::write(holder)), R"({"g":[42],"gs":[[42]],"gm":{"x":[42]}})");
    EXPECT_EQ(std::string_view(yyjson::value(holder).write()), R"({"g":[42],"gs":[[42]],"gm":{"x":[42]}})");
    static_assert(yyjson::writable<BurrBox> && yyjson::writable<BurrBase>);
    auto box = BurrBox{};
    box.add();
    auto base = BurrBase{};
    base.add();
    EXPECT_EQ(std::string_view(yyjson::write(box)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(box).write()), "[42]");
    EXPECT_EQ(std::string_view(yyjson::write(base)), "[42]");
    EXPECT_EQ(std::string_view(yyjson::value(base).write()), "[42]");

    static_assert(yyjson::writable<KnotMap> && yyjson::writable<KnotIntMap>);
    auto knots = KnotMap{};
    knots["a"];
    auto int_knots = KnotIntMap{};
    int_knots[1];
    EXPECT_EQ(std::string_view(yyjson::write(knots)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(knots).write()), "[7]");
    EXPECT_EQ(std::string_view(yyjson::write(int_knots)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(int_knots).write()), "[7]");

    static_assert(yyjson::writable<Spire>);
    auto spire = Spire{};
    spire.emplace_back();
    EXPECT_EQ(std::string_view(yyjson::write(spire)), R"([{"child":[]}])");
    EXPECT_EQ(std::string_view(yyjson::value(spire).write()), R"([{"child":[]}])");

    // As in version 2.2, the writer gives a moved map its values as rvalues, which the caster of `Pith` takes.
    static_assert(yyjson::writable<PithMap>);
    auto piths = PithMap{};
    piths["a"];
    EXPECT_EQ(std::string_view(yyjson::value(std::move(piths)).write()), R"({"a":9})");
    static_assert(yyjson::writable<RindMap>);
    auto rinds = RindMap{};
    rinds["a"];
    EXPECT_EQ(std::string_view(yyjson::write(rinds)), R"({"a":{"kids":[],"back":[]}})");
    EXPECT_EQ(std::string_view(yyjson::value(rinds).write()), R"({"a":{"kids":[],"back":[]}})");
}

// The value that a caster returns is not checked when the writer does not call the caster, as for a type that
// converts to a string.  The template arguments of the value are not written, so their casters can be incomplete.
// A generic writer can ask `writable` about a map whose pairs have a caster with a template `to_json`.
namespace derived
{
    struct Ore
    {
        int x = 0;
        operator std::string_view() const { return "ok"; }
    };
    struct Phantom
    {
    };
    template <typename...>
    struct Columns : std::vector<int>
    {
    };
    struct Ledger
    {
        int a = 0;
    };
    struct Sapling
    {
        int* raw = nullptr;
        std::vector<Sapling> kids;
    };
    using SaplingMap = std::map<int, Sapling>;
    class Scabbard
    {
        std::vector<Twig> v_;

    public:
        auto begin() const { return v_.begin(); }
        auto end() const { return v_.end(); }
    };
    using ScabbardMap = std::map<int, Scabbard>;
}  // namespace derived

template <>
struct yyjson::caster<derived::Phantom>;
template <>
struct yyjson::caster<derived::Ore>
{
    static std::vector<derived::Basket> to_json(const derived::Ore&) { return {}; }
};
template <>
struct yyjson::caster<derived::Ledger>
{
    static derived::Columns<derived::Twig, derived::Phantom> to_json(const derived::Ledger&) { return {{17}}; }
};
template <>
struct yyjson::caster<derived::SaplingMap::value_type>
{
    template <typename U>
    requires yyjson::writable<U>
    static int to_json(const U&)
    {
        return 7;
    }
};
template <>
struct yyjson::caster<derived::ScabbardMap::value_type>
{
    template <typename U>
    requires std::same_as<U, derived::ScabbardMap::value_type>
    static int to_json(const U&)
    {
        return 7;
    }
};

template <typename T>
std::string write_or_fallback(const T& value)
{
    if constexpr (yyjson::writable<T>)
        return std::string(yyjson::write(value));
    else
        return "fallback";
}

TEST(DerivedRanges, CallsOfCasters)
{
    using namespace derived;
    static_assert(yyjson::writable<Ore>);
    EXPECT_EQ(std::string_view(yyjson::write(Ore{})), R"("ok")");
    EXPECT_EQ(std::string_view(yyjson::value(Ore{}).write()), R"("ok")");
    static_assert(yyjson::writable<Ledger>);
    EXPECT_EQ(std::string_view(yyjson::write(Ledger{})), "[17]");
    EXPECT_EQ(std::string_view(yyjson::value(Ledger{}).write()), "[17]");

    EXPECT_EQ(write_or_fallback(SaplingMap{}), "fallback");
    auto scabbards = ScabbardMap{};
    scabbards[1];
    EXPECT_EQ(write_or_fallback(scabbards), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(scabbards).write()), "[7]");
}

// A `final` caster stops the check where the writer calls it for a `const T&`, as for the pairs of a map.  `Moved`
// has no `to_json` for a const value.  An enumeration is checked as a class, and a `with_caster` that the library
// writes by its value.  A range of output iterators has no elements to look into.
namespace derived
{
    enum class Shade
    {
        dark
    };
    struct Flint
    {
        int x = 0;
    };
    using Quiver = std::map<std::string, Basket>;
    struct BasketReader
    {
        static Basket from_json(int) { return {}; }
    };
    using ReadBasket = yyjson::with_caster<Basket, BasketReader>;
    using Outlet = std::ranges::subrange<std::back_insert_iterator<std::string>, std::unreachable_sentinel_t>;
    struct Spout
    {
        Outlet out;
    };
    struct Bin : std::vector<int>
    {
    };
    struct Silo
    {
        int* raw = nullptr;
        Bin bin;
    };
    struct Ember
    {
        Thicket bad;
    };
    struct Cone
    {
        Thicket bad;
    };
    struct Pollen
    {
        Basket basket;
    };
    struct Moss
    {
        int* raw = nullptr;
        Pollen pollen;
    };
    struct FernReader
    {
        static Basket from_json(int) { return {}; }
    };
    using Fern = yyjson::with_caster<Basket, FernReader>;
    struct WickReader
    {
        static Basket from_json(int) { return {}; }
    };
    using Wick = yyjson::with_caster<Basket, WickReader>;
    struct Resin
    {
        int x = 0;
    };
    enum class Sap
    {
    };
    struct Gourd
    {
        Thicket bad;
        Sap sap{};
    };
    struct OutletReader
    {
        static Outlet from_json(int);
    };
    using ReadOutlet = yyjson::with_caster<Outlet, OutletReader>;
    struct Cinder
    {
        int x = 0;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Shade>
{
    static derived::Basket to_json(const derived::Shade&) { return {}; }
};
template <>
struct yyjson::caster<derived::Flint> final
{
    static std::vector<derived::Basket> to_json(const derived::Flint&) { return {}; }
};
template <>
struct yyjson::caster<derived::Quiver::value_type> final
{
    static int to_json(const derived::Quiver::value_type&) { return 7; }
};
template <>
struct yyjson::caster<derived::Spout>
{
    static int to_json(const derived::Spout&) { return 0; }
};
template <>
struct yyjson::caster<derived::Bin> final
{
    template <typename U>
    requires yyjson::writable<U>
    static int to_json(const U&)
    {
        return 0;
    }
};
template <>
struct yyjson::caster<derived::Ember> final
{
    static int to_json(double) { return 0; }
};
template <>
struct yyjson::caster<derived::Cone> final
{
    static int to_json(derived::Cone) { return 1; }
};
template <>
struct yyjson::caster<derived::Pollen> final
{
    template <typename U>
    requires yyjson::writable<U>
    static int to_json(const U&)
    {
        return 0;
    }
};
template <>
struct yyjson::caster<derived::Fern>
{
    static int to_json(const derived::Fern&) { return 3; }
};
template <>
struct yyjson::caster<derived::WickReader>
{
    static derived::WickReader to_json(const derived::WickReader& w) { return w; }
};
template <>
struct yyjson::caster<derived::Resin>
{
    static derived::Wick to_json(const derived::Resin&) { return {}; }
};
template <>
struct yyjson::caster<derived::Sap>;
template <>
struct yyjson::caster<derived::Cinder>
{
    static std::vector<derived::Basket> to_json(derived::Cinder) { return {}; }
};

TEST(DerivedRanges, CastersOfOtherKinds)
{
    using namespace derived;
    static_assert(!yyjson::writable<Shade>);
    static_assert(!yyjson::writable<Flint>);
    static_assert(!yyjson::writable<ReadBasket>);
    static_assert(!yyjson::writable<Silo>);
    static_assert(!yyjson::writable<Ember> && !yyjson::writable<Moss> && !yyjson::writable<Resin>);
    static_assert(!yyjson::writable<Gourd> && !yyjson::writable<ReadOutlet> && !yyjson::writable<Cinder>);
    static_assert(yyjson::writable<Cone> && yyjson::writable<Fern>);
    static_assert(yyjson::writable<Planter> && yyjson::writable<InPlace> && !yyjson::writable<Moved>);
    EXPECT_EQ(std::string_view(yyjson::write(Planter{})), R"({"panel":42})");
    EXPECT_EQ(std::string_view(yyjson::write(InPlace{})), "3");
    EXPECT_EQ(std::string_view(yyjson::write(Cone{})), "1");
    EXPECT_EQ(std::string_view(yyjson::write(Fern{})), "3");
    EXPECT_EQ(std::string_view(yyjson::value(Fern{}).write()), "3");

    auto quiver = Quiver{};
    quiver["a"];
    static_assert(yyjson::writable<Quiver>);
    EXPECT_EQ(std::string_view(yyjson::write(quiver)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(quiver).write()), "[7]");

    auto text = std::string();
    auto spouts = std::vector<Spout>();
    spouts.push_back(Spout{Outlet(std::back_inserter(text), std::unreachable_sentinel)});
    static_assert(yyjson::writable<std::vector<Spout>>);
    EXPECT_EQ(std::string_view(yyjson::write(spouts)), "[0]");
}

// `writable` instantiates no caster that the writer does not call, and checks the value that a caster returns
// only when the writer calls it with the arguments that it gives.  It compiles where version 2.2 did.
namespace derived
{
    struct EmptyTag
    {
    };
    struct TagConverter
    {
        static int to_json(const std::string&) { return 0; }
    };
    struct Tally
    {
        int a = 0;
    };
    struct Tab
    {
        int a = 0;
    };
    struct UndefinedTag;
    struct Scoreboard
    {
        int a = 0;
    };
    template <typename>
    struct BasketShelf : std::vector<Basket>
    {
    };
    struct EmptyShelf
    {
        int a = 0;
    };
    struct NameShelf
    {
        int a = 0;
    };
    struct UndefinedShelf
    {
        int a = 0;
    };
    using TwigMap = std::map<std::string, Twig>;
    struct PointerBin : std::vector<int*>
    {
    };
    struct Digits : std::vector<int>
    {
    };
    struct BasketConverter
    {
        static std::vector<Basket> to_json(const int&) { return {}; }
    };
    struct Ticket
    {
        int x = 0;
    };
    struct RefTicket
    {
        int x = 0;
    };
    struct LidBase
    {
    };
    struct Lid : LidBase
    {
        int x = 0;
    };
    struct LidParam
    {
        LidParam(const LidBase&) {}
        explicit LidParam(const Lid&) = delete;
    };
    using KnotPair = std::pair<std::string, Knot>;
    struct Burl;
    struct Burls : std::map<int*, Burl>
    {
    };
    struct Burl
    {
        Burls bad;
    };
    using BurlPair = std::pair<std::string, Burl>;
    struct SelfConverter
    {
        template <typename U>
        requires yyjson::writable<yyjson::with_caster<U, SelfConverter>>
        static int to_json(const U&);
    };
    struct ArrayView : yyjson::reader::const_array_ref
    {
        explicit ArrayView(const yyjson::reader::const_array_ref& a) : const_array_ref(a) {}
    };
    template <typename U>
    struct Lazy : std::vector<int>
    {
        using vector::vector;
    };
    struct Pip;
    struct Pips : std::vector<Pip>
    {
    };
    struct Sprig
    {
        Pips pips;
    };
    struct Sprigs : std::map<std::string, Sprig>
    {
    };
    struct Pip
    {
        int* raw = nullptr;
        Sprigs kids;
    };
    template <typename U>
    struct Unbuilt
    {
        static_assert(sizeof(U) == 0);
    };
    struct BrokenView : yyjson::reader::const_array_ref
    {
        explicit BrokenView(const yyjson::reader::const_array_ref& a) : const_array_ref(a) {}
    };
    template <typename U>
    struct Deferred
    {
        int x = 42;
    };
    struct OverloadedTag
    {
        static int to_json(const std::string&) { return 0; }
        static int to_json(double*) { return 0; }
    };
    struct Sheet
    {
        int a = 0;
    };
    struct ParsingTag
    {
        static int from_json(const std::string&) { return 0; }
        static int from_json(double) { return 0; }
    };
    struct Roster
    {
        int a = 0;
    };
    struct Stamp
    {
        int x = 0;
    };
    struct ReadSelfTag
    {
        // `Self` delays the check until a call, after the caster of the type is specialized below.
        template <typename Json, typename Self = ReadSelfTag>
        requires yyjson::writable<yyjson::with_caster<int, Self>>
        static int from_json(const Json&);
    };
    struct BrokenParsingTag
    {
        template <typename Json>
        static auto from_json(const Json&)
        {
            static_assert(sizeof(Json) == 0);
            return 0;
        }
    };
    struct AutoRoster
    {
        int a = 0;
    };
    struct Tangle
    {
        std::vector<yyjson::with_caster<Tangle, OverloadedTag>> kids;
    };
    struct Tangles : std::vector<yyjson::with_caster<Tangle, OverloadedTag>>
    {
    };
    struct CountTag
    {
        static int to_json(const std::string&) { return 0; }
    };
    struct FinalBasketParser final
    {
        template <typename Json>
        static Basket from_json(const Json&)
        {
            return {};
        }
    };
    struct StringOverloads
    {
        static int to_json(int) { return 0; }
        static int to_json(double) { return 0; }
    };
    struct StringParser
    {
        static int from_json(const std::string&) { return 0; }
    };
    struct NameOverloads
    {
        static std::string to_json(const std::string& s) { return s; }
        static std::string from_json(int) { return {}; }
        static std::string from_json(double) { return {}; }
    };
    using OverloadedName = yyjson::with_caster<std::string, NameOverloads>;
    class NameBox
    {
        std::vector<OverloadedName> items_;

    public:
        using value_type = OverloadedName;
        auto begin() const { return items_.begin(); }
        auto end() const { return items_.end(); }
        void push_back(OverloadedName v) { items_.push_back(std::move(v)); }
    };
    struct NameConfig
    {
        OverloadedName name{"abc"};
    };
    struct MutablePointWriter
    {
        static void to_json(yyjson::writer::object_ref& o, Point& p) { o.emplace("x", p.x); }
    };
    struct MovedPointWriter
    {
        static void to_json(yyjson::writer::object_ref& o, Point&& p) { o.emplace("x", p.x); }
    };
    struct BareTag
    {
    };
}  // namespace derived

template <>
inline constexpr auto yyjson::annotations<derived::NameConfig> =
    yyjson::annotate(yyjson::field("name", yyjson::default_));

template <>
struct yyjson::caster<derived::Tally>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::EmptyTag>> to_json(const derived::Tally&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::Tab>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::TagConverter>> to_json(const derived::Tab&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::Scoreboard>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::UndefinedTag>> to_json(
        const derived::Scoreboard&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::EmptyShelf>
{
    static derived::BasketShelf<yyjson::with_caster<int, derived::EmptyTag>> to_json(const derived::EmptyShelf&)
    {
        return {};
    }
};
template <>
struct yyjson::caster<derived::NameShelf>
{
    static derived::BasketShelf<yyjson::with_caster<std::string, derived::StringOverloads>> to_json(
        const derived::NameShelf&)
    {
        return {};
    }
};
template <>
struct yyjson::caster<derived::UndefinedShelf>
{
    static derived::BasketShelf<yyjson::with_caster<int, derived::UndefinedTag>> to_json(const derived::UndefinedShelf&)
    {
        return {};
    }
};
template <>
struct yyjson::caster<derived::TwigMap::value_type>;
template <>
struct yyjson::caster<derived::PointerBin>
{
    static std::vector<derived::Basket> to_json(const derived::PointerBin&) { return {}; }
};
template <>
struct yyjson::caster<derived::Digits>
{
    static std::vector<derived::Basket> to_json(const derived::Digits&) { return {}; }
};
template <>
struct yyjson::caster<derived::Ticket>
{
    static std::vector<derived::Basket> to_json(const derived::Ticket&, yyjson::copy_string_t) { return {}; }
};
template <>
struct yyjson::caster<derived::RefTicket>
{
    static std::vector<derived::Basket> to_json(const derived::RefTicket&, const yyjson::copy_string_t&) { return {}; }
};
template <>
struct yyjson::caster<derived::Lid>
{
    static std::vector<derived::Basket> to_json(derived::LidParam) { return {}; }
};
template <>
struct yyjson::caster<derived::KnotPair>
{
    static int to_json(const derived::KnotPair&) { return 7; }
};
template <>
struct yyjson::caster<derived::Burl>
{
    static int to_json(derived::Burl&&) { return 1; }
};
template <>
struct yyjson::caster<derived::BurlPair>
{
    static int to_json(const derived::BurlPair&) { return 7; }
};
template <>
struct yyjson::caster<yyjson::with_caster<int, derived::SelfConverter>>
{
    static int to_json(const yyjson::with_caster<int, derived::SelfConverter>&) { return 7; }
};
template <>
struct yyjson::caster<derived::ArrayView>
{
    static std::vector<derived::Basket> to_json(const derived::ArrayView&) { return {}; }
};
template <>
struct yyjson::caster<derived::Sprigs>
{
    static std::vector<int> to_json(const derived::Sprigs&) { return {1}; }
};
template <typename U>
struct yyjson::caster<derived::Lazy<U>>
{
#if defined(__clang__) || defined(_MSC_VER)
    // Probing the name or a nonmatching call must not instantiate the body.
    template <std::same_as<std::nullptr_t> N>
    static auto to_json(N)
#else
    static auto to_json(std::nullptr_t)
#endif
    {
        static_assert(sizeof(U) == 0);
        return 0;
    }
};

template <>
struct yyjson::caster<derived::BrokenView>
{
    static std::vector<derived::Unbuilt<int>> to_json(const derived::BrokenView&);
};
template <typename U>
struct yyjson::caster<derived::Deferred<U>>
{
    static void to_json(yyjson::writer::value_ref& v, const derived::Deferred<U>& d) { v = d.x; }
    static auto to_json(const derived::Deferred<U>&)
    {
        static_assert(sizeof(U) == 0);
        return 0;
    }
    static derived::Deferred<U> from_json(int x) { return {x}; }
};
template <>
struct yyjson::caster<derived::Sheet>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::OverloadedTag>> to_json(
        const derived::Sheet&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::Roster>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::ParsingTag>> to_json(
        const derived::Roster&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::Stamp>
{
    static std::vector<derived::Basket> to_json(const derived::Stamp&, int = 0) { return {}; }
};
template <>
struct yyjson::caster<yyjson::with_caster<int, derived::ReadSelfTag>>
{
    static int to_json(const yyjson::with_caster<int, derived::ReadSelfTag>&) { return 7; }
};
template <>
struct yyjson::caster<derived::AutoRoster>
{
    static derived::Columns<derived::Twig, yyjson::with_caster<int, derived::BrokenParsingTag>> to_json(
        const derived::AutoRoster&)
    {
        return {{17}};
    }
};
template <>
struct yyjson::caster<derived::Tangles>
{
    static std::vector<int> to_json(const derived::Tangles&) { return {42}; }
};
template <>
struct yyjson::caster<yyjson::with_caster<int, derived::CountTag>>
{
    static std::vector<derived::Basket> to_json(const yyjson::with_caster<int, derived::CountTag>&) { return {}; }
};
template <>
struct yyjson::caster<yyjson::with_caster<int, derived::BareTag>>
{
    static std::vector<derived::Basket> to_json(const yyjson::with_caster<int, derived::BareTag>&) { return {}; }
};

TEST(DerivedRanges, CasterChecksThatCompile)
{
    using namespace derived;
    static_assert(yyjson::writable<std::vector<Sap>> && yyjson::writable<std::map<std::string, Sap>>);
    static_assert(yyjson::writable<Tally> && yyjson::writable<Tab>);
    EXPECT_EQ(std::string_view(yyjson::write(Tally{})), "[17]");
    EXPECT_EQ(std::string_view(yyjson::write(Tab{})), "[17]");
    static_assert(yyjson::writable<Scoreboard>);
    EXPECT_EQ(std::string_view(yyjson::write(Scoreboard{})), "[17]");
    static_assert(!yyjson::writable<EmptyShelf> && !yyjson::writable<NameShelf> && !yyjson::writable<UndefinedShelf>);
    static_assert(!yyjson::writable<TwigMap>);

    static_assert(!yyjson::writable<PointerBin> && !yyjson::writable<Digits>);
    static_assert(!yyjson::writable<yyjson::with_caster<int, BasketConverter>>);
    static_assert(!yyjson::writable<Ticket> && !yyjson::writable<RefTicket> && !yyjson::writable<Lid>);

    const auto knots = std::tuple<KnotPair>{};
    static_assert(yyjson::writable<std::tuple<KnotPair>>);
    EXPECT_EQ(std::string_view(yyjson::write(knots)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(knots).write()), "[7]");
    const auto burls = std::tuple<BurlPair>{};
    static_assert(yyjson::writable<std::tuple<BurlPair>>);
    EXPECT_EQ(std::string_view(yyjson::write(burls)), "[7]");
    EXPECT_EQ(std::string_view(yyjson::value(burls).write()), "[7]");

    using Selfed = yyjson::with_caster<int, SelfConverter>;
    static_assert(yyjson::writable<Selfed>);
    EXPECT_EQ(std::string_view(yyjson::write(Selfed{})), "7");

    const auto doc = yyjson::read("[1,2]");
    static_assert(yyjson::writable<ArrayView>);
    EXPECT_EQ(std::string_view(yyjson::write(ArrayView(*doc.as_array()))), "[1,2]");
    static_assert(yyjson::writable<Lazy<int>>);
    EXPECT_EQ(std::string_view(yyjson::write(Lazy<int>{1, 2})), "[1,2]");
    static_assert(!yyjson::writable<Sprigs>);

    static_assert(yyjson::writable<BrokenView>);
    EXPECT_EQ(std::string_view(yyjson::write(BrokenView(*doc.as_array()))), "[1,2]");
    static_assert(yyjson::writable<Deferred<int>>);
    EXPECT_EQ(std::string_view(yyjson::write(Deferred<int>{})), "42");
    EXPECT_EQ(std::string_view(yyjson::value(Deferred<int>{}).write()), "42");
    EXPECT_EQ(yyjson::read<Deferred<int>>("7").x, 7);
    static_assert(yyjson::writable<Sheet>);
    EXPECT_EQ(std::string_view(yyjson::write(Sheet{})), "[17]");
    static_assert(yyjson::writable<Roster>);
    EXPECT_EQ(std::string_view(yyjson::write(Roster{})), "[17]");
    static_assert(!yyjson::writable<Stamp>);

    using ReadSelfed = yyjson::with_caster<int, ReadSelfTag>;
    static_assert(yyjson::writable<ReadSelfed>);
    EXPECT_EQ(std::string_view(yyjson::write(ReadSelfed{})), "7");
    static_assert(yyjson::writable<AutoRoster>);
    EXPECT_EQ(std::string_view(yyjson::write(AutoRoster{})), "[17]");
    static_assert(yyjson::writable<Tangles>);
    EXPECT_EQ(std::string_view(yyjson::write(Tangles{})), "[42]");
    static_assert(!yyjson::writable<yyjson::with_caster<int, CountTag>>);
    static_assert(!yyjson::writable<yyjson::with_caster<Basket, FinalBasketParser>>);
}

// X of `with_caster<T, X>` names a `to_json` or a `from_json` that cannot convert T, so the wrapper is not
// converted as the T that it converts to
TEST(DerivedRanges, WithCasterThatCannotConvert)
{
    using namespace derived;
    using Written = yyjson::with_caster<std::string, StringOverloads>;
    static_assert(!yyjson::writable<Written> && !yyjson::writable<std::vector<Written>>);
    static_assert(!yyjson::writable<std::optional<Written>> && !yyjson::writable<std::map<std::string, Written>>);
    static_assert(!std::is_constructible_v<yyjson::value, Written>);
    static_assert(!yyjson::writable<yyjson::with_caster<const char*, StringOverloads>>);
    static_assert(!yyjson::readable<yyjson::with_caster<std::string, StringParser>>);

    static_assert(!std::is_constructible_v<yyjson::value, yyjson::with_caster<yyjson::value, StringOverloads>>);
    static_assert(!std::is_constructible_v<yyjson::array, yyjson::with_caster<yyjson::array, StringOverloads>>);
    static_assert(!std::is_constructible_v<yyjson::object, yyjson::with_caster<yyjson::object, StringOverloads>>);
    static_assert(!std::is_assignable_v<yyjson::value&, yyjson::with_caster<yyjson::value, StringOverloads>&>);

    static_assert(!yyjson::castable<yyjson::reader::const_value_ref, OverloadedName>);
    static_assert(!yyjson::readable<NameBox>);
    static_assert(yyjson::writable<NameConfig> && yyjson::writable<NameBox>);
    EXPECT_EQ(std::string_view(yyjson::write(NameConfig{})), "{}");
    EXPECT_EQ(std::string_view(yyjson::write(NameConfig{OverloadedName{"xyz"}})), R"({"name":"xyz"})");

    using MutablePoint = yyjson::with_caster<Point, MutablePointWriter>;
    using MovedPoint = yyjson::with_caster<Point, MovedPointWriter>;
    static_assert(!yyjson::writable<MutablePoint&> && !std::is_constructible_v<yyjson::value, MutablePoint&>);
    static_assert(!yyjson::writable<std::variant<int, MovedPoint>>);

    static_assert(!yyjson::writable<yyjson::with_caster<int, BareTag>>);

    using UndefinedName = yyjson::with_caster<std::string, UndefinedTag>;
    using UndefinedValue = yyjson::with_caster<yyjson::value, UndefinedTag>;
    static_assert(!yyjson::writable<UndefinedName> && !yyjson::readable<UndefinedName>);
    static_assert(!yyjson::castable<yyjson::reader::const_value_ref, UndefinedName>);
    static_assert(!std::is_constructible_v<yyjson::value, const UndefinedValue&>);
}

// Not yet: version 2.2 checked a type that is recursive only through a class derived from a container by its
// fields, and wrote another conversion when they could not be written.  `writable` says that the writer can write
// the first three, which it cannot.  It says that the writer cannot write `Sack`, which version 2.2 wrote as a string.
namespace derived
{
    struct Kernel
    {
        int x = 0;
    };
    struct Shell
    {
        int x = 0;
    };
    struct Badge
    {
    };
    struct BadgedBasket
    {
        Twigs kids;
        Badge badge;
    };
    struct Nut
    {
        int x = 0;
    };
    struct Sack
    {
        Twigs kids;
        operator std::string_view() const { return "ok"; }
    };
    struct SackHolder
    {
        Sack sack;
    };
}  // namespace derived

template <>
struct yyjson::caster<derived::Kernel>
{
    static std::vector<derived::Basket> to_json(const derived::Kernel&) { return {}; }
    static int to_json(const int&) { return 1; }
};
template <>
struct yyjson::caster<derived::Shell>
{
    template <typename U>
    static std::vector<derived::Basket> to_json(const U&)
    {
        return {};
    }
};
template <>
struct yyjson::caster<derived::Badge>
{
    static int to_json(const derived::Badge&) { return 1; }
};
template <>
struct yyjson::caster<derived::Nut>
{
    static std::vector<derived::BadgedBasket> to_json(const derived::Nut&) { return {}; }
};

TEST(DerivedRanges, DISABLED_FallbacksBehindDerivedRanges)
{
    using namespace derived;
    EXPECT_FALSE(yyjson::writable<Kernel>);
    EXPECT_FALSE(yyjson::writable<Shell>);
    EXPECT_FALSE(yyjson::writable<Nut>);
    EXPECT_TRUE(yyjson::writable<Sack>);
    EXPECT_TRUE(yyjson::writable<SackHolder>);
}

// NOLINTEND
