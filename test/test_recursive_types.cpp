#include <version>
#ifdef __cpp_lib_flat_map
#include <flat_map>
#endif
#include "test_common.hpp"
#include "test_validation.hpp"

// NOLINTBEGIN

// Recursive types, which reach themselves through their fields
struct RecTree
{
    int v = 0;
    std::vector<RecTree> kids;
    bool operator==(const RecTree&) const = default;
};
// a tree whose children are in a class derived from a container
struct DTree;
struct DKids : std::vector<DTree>
{
};
struct DTree
{
    int v = 0;
    DKids kids;
    bool operator==(const DTree&) const = default;
};
struct DTreeViews
{
    DKids kids;
    std::string_view name;
};
// the same tree, whose children are in a visitable struct that is read from an array as its container
struct VTree;
struct VKids : std::vector<VTree>
{
    int index = 0;
};
struct VTree
{
    int v = 0;
    VKids kids;
};
// a struct read as an array whose elements after the first are its children
struct RecArrayTree
{
    int v = 0;
    std::vector<RecArrayTree> kids;
    bool operator==(const RecArrayTree&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<RecArrayTree> =
    yyjson::annotate(yyjson::as_array, yyjson::field("kids", yyjson::extra_items));
struct RecList
{
    int v = 0;
    std::shared_ptr<RecList> next;
    bool operator==(const RecList& other) const
    {
        return v == other.v &&
               (next == nullptr ? other.next == nullptr : other.next != nullptr && *next == *other.next);
    }
};
struct RecUList
{
    int v = 0;
    std::unique_ptr<RecUList> next;
    std::vector<std::unique_ptr<RecUList>> kids;
    bool operator==(const RecUList& other) const
    {
        const auto same = [](const auto& a, const auto& b) {
            return a == nullptr ? b == nullptr : b != nullptr && *a == *b;
        };
        return v == other.v && same(next, other.next) &&
               std::ranges::equal(kids, other.kids, [&](const auto& a, const auto& b) { return same(a, b); });
    }
};
// with clang and libstdc++, `std::is_default_constructible_v<RecDict>` is false, because the defaulted
// `operator==` instantiates it before the default member initializer is complete; `merge_into` still merges into it
struct RecDict
{
    int v = 0;
    std::map<std::string, RecDict> children;
    bool operator==(const RecDict&) const = default;
};
struct RecB;
struct RecA
{
    int a = 0;
    std::vector<RecB> bs;
    bool operator==(const RecA&) const = default;
};
struct RecB
{
    std::optional<std::vector<RecA>> as;
    bool operator==(const RecB&) const = default;
};
struct RecVisitable
{
    int v = 0;
    std::vector<RecVisitable> kids;
    bool operator==(const RecVisitable&) const = default;
};
VISITABLE_STRUCT(RecVisitable, v, kids);
VISITABLE_STRUCT(VKids, index);
// any JSON value, read and written by a caster of the user through a variant
struct RecJson
{
    std::variant<std::nullptr_t, bool, double, std::string, std::vector<RecJson>, std::map<std::string, RecJson>> v;
    bool operator==(const RecJson&) const = default;
};
template <>
struct yyjson::caster<RecJson>
{
    template <typename Json>
    static RecJson from_json(const Json& json)
    {
        return {yyjson::cast<decltype(RecJson::v)>(json)};
    }
    template <typename... Ts>
    static const decltype(RecJson::v)& to_json(const RecJson& j, Ts...)
    {
        return j.v;
    }
};
// nested arrays, read by a translator from the arrays of the items and assigned in place by another
struct RecNest
{
    std::vector<RecNest> items;
    bool operator==(const RecNest&) const = default;
};
template <>
struct yyjson::caster<RecNest>
{
    static RecNest from_json(std::vector<RecNest> items) { return {std::move(items)}; }
    template <typename... Ts>
    static const std::vector<RecNest>& to_json(const RecNest& n, Ts...)
    {
        return n.items;
    }
};
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
struct RecView
{
    std::vector<RecView> items;
};
template <>
struct yyjson::caster<RecView>
{
    static inline int calls = 0;
    static RecView from_json(yyjson::json_view v)
    {
        ++calls;
        return {v.cast<std::vector<RecView>>()};
    }
};
#endif
struct RecNestInPlace
{
    std::vector<RecNestInPlace> items;
    bool operator==(const RecNestInPlace&) const = default;
};
template <>
struct yyjson::caster<RecNestInPlace>
{
    static void from_json(RecNestInPlace& n, std::vector<RecNestInPlace> items) { n.items = std::move(items); }
    template <typename... Ts>
    static const std::vector<RecNestInPlace>& to_json(const RecNestInPlace& n, Ts...)
    {
        return n.items;
    }
};
struct RecNestHolder
{
    RecNestInPlace nest;
    bool operator==(const RecNestHolder&) const = default;
};
// a type that reaches an incomplete type through a template argument, which is not recursive
struct PimplImpl;
// whose special members are defined where `PimplImpl` is complete, as those of a pimpl class are
struct PimplHandle
{
    std::unique_ptr<PimplImpl> impl;
    PimplHandle();
    explicit PimplHandle(std::unique_ptr<PimplImpl> p);
    PimplHandle(PimplHandle&&) noexcept;
    PimplHandle& operator=(PimplHandle&&) noexcept;
    ~PimplHandle();
};
template <>
struct yyjson::caster<PimplHandle>
{
    template <typename Json>
    static PimplHandle from_json(const Json& json)
    {
        return PimplHandle(std::make_unique<PimplImpl>(yyjson::cast<int>(json)));
    }
    template <typename... Ts>
    static int to_json(const PimplHandle& h, Ts...);
};
struct PimplOwner
{
    int x = 0;
    PimplHandle handle;
};
// a variant of two recursive alternatives that both read an object
struct RecExpr;
struct RecAdd
{
    std::vector<RecExpr> args;
    bool operator==(const RecAdd&) const = default;
};
struct RecMul
{
    std::vector<RecExpr> args;
    bool operator==(const RecMul&) const = default;
};
struct RecExpr
{
    std::variant<RecAdd, RecMul> op;
    bool operator==(const RecExpr&) const = default;
};
// the same, told apart by the type of `x`, which follows the nested values
struct RecTagged;
struct RecIntX
{
    std::vector<RecTagged> args;
    int x = 0;
    bool operator==(const RecIntX&) const = default;
};
struct RecStrX
{
    std::vector<RecTagged> args;
    std::string x;
    bool operator==(const RecStrX&) const = default;
};
struct RecTagged
{
    std::variant<RecIntX, RecStrX> op;
    bool operator==(const RecTagged&) const = default;
};

static_assert(yyjson::detail::recursive_type<RecTree>);
static_assert(yyjson::detail::recursive_type<RecList>);
static_assert(yyjson::detail::recursive_type<RecUList>);
static_assert(yyjson::detail::recursive_type<RecDict>);
static_assert(std::default_initializable<RecDict>);
static_assert(yyjson::detail::recursive_type<RecA> && yyjson::detail::recursive_type<RecB>);
static_assert(yyjson::detail::recursive_type<RecVisitable>);
static_assert(yyjson::detail::recursive_type<RecJson>);
static_assert(yyjson::detail::recursive_type<std::vector<RecTree>>);
static_assert(yyjson::detail::recursive_type<DTree> && yyjson::readable<DTree> && yyjson::writable<DTree>);
static_assert(!yyjson::readable<DTreeViews>);
static_assert(!yyjson::detail::recursive_type<ReflectionRecord>);
static_assert(!yyjson::detail::recursive_type<DiamondChain<40>>);
static_assert(!yyjson::detail::recursive_type<PimplOwner>);
static_assert(yyjson::readable<RecTree> && yyjson::writable<RecTree>);
static_assert(yyjson::readable<RecList> && yyjson::writable<RecList>);
static_assert(yyjson::readable<RecUList> && yyjson::writable<RecUList>);
static_assert(yyjson::readable<RecDict> && yyjson::writable<RecDict>);
static_assert(yyjson::readable<RecA> && yyjson::writable<RecA>);
static_assert(yyjson::readable<RecVisitable> && yyjson::writable<RecVisitable>);
static_assert(yyjson::readable<RecJson> && yyjson::writable<RecJson>);
static_assert(yyjson::readable<RecExpr> && yyjson::writable<RecExpr>);
static_assert(yyjson::readable<RecTagged> && yyjson::writable<RecTagged>);

// Recursive types that hold themselves through `yyjson::indirect`, which copies the value that it holds
struct IndExpr
{
    std::string op;
    std::optional<yyjson::indirect<IndExpr>> lhs;
    std::variant<std::monostate, yyjson::indirect<IndExpr>> rhs;
    std::vector<yyjson::indirect<IndExpr>> args;
    bool operator==(const IndExpr&) const = default;
};
struct IndLeaf
{
    int v = 0;
    bool operator==(const IndLeaf&) const = default;
};
struct IndBranch;
using IndTree = std::variant<IndLeaf, yyjson::indirect<IndBranch>>;
struct IndBranch
{
    std::vector<IndTree> kids;
    bool operator==(const IndBranch&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<IndTree> = yyjson::annotate(yyjson::internal_tag("t", {"leaf", "branch"}));
// The default constructor of `indirect` is explicit, so a member without an initializer is not initialized from
// `{}`: the struct is default constructible, but not `std::default_initializable`, as with `std::indirect`
struct IndBare
{
    yyjson::indirect<IndLeaf> leaf;
    yyjson::indirect<std::vector<int>> list;
};
static_assert(std::is_default_constructible_v<IndBare> && !std::default_initializable<IndBare>);
static_assert(yyjson::detail::recursive_type<IndExpr>);
static_assert(yyjson::readable<IndExpr> && yyjson::writable<IndExpr>);
static_assert(yyjson::readable<IndTree> && yyjson::writable<IndTree>);
static_assert(yyjson::readable<IndBare> && yyjson::writable<IndBare>);
static_assert(std::is_copy_constructible_v<IndExpr> && std::is_copy_constructible_v<yyjson::indirect<IndExpr>>);
static_assert(!std::is_convertible_v<int, yyjson::indirect<int>>);
static_assert(!std::is_convertible_v<IndExpr, yyjson::indirect<IndExpr>>);
static_assert([] {
    auto a = yyjson::indirect<int>(3);
    auto b = a;
    *b = 4;
    auto c = std::move(a);
    return *b + *c + (a.valueless_after_move() ? 10 : 0);
}() == 17);
// A recursive member that comes first: counting the members of an aggregate asks whether it is constructible from a
// type that converts to anything, which asked the same of the member again, also through a variant
struct IndFirst
{
    std::optional<yyjson::indirect<IndFirst>> next;
    int n = 0;
    bool operator==(const IndFirst&) const = default;
};
struct IndFirstVariant
{
    std::variant<std::monostate, yyjson::indirect<IndFirstVariant>> next;
    std::vector<IndFirstVariant> list;
    bool operator==(const IndFirstVariant&) const = default;
};
struct IndFirstAlternative
{
    std::optional<yyjson::indirect<std::variant<int, IndFirstAlternative>>> next;
    bool operator==(const IndFirstAlternative&) const = default;
};
struct IndOuter
{
    std::optional<IndFirst> first;
    IndFirstVariant variant;
    IndFirstAlternative alternative;
    bool operator==(const IndOuter&) const = default;
};
static_assert(yyjson::readable<IndOuter> && yyjson::writable<IndOuter>);
static_assert(std::is_copy_constructible_v<IndOuter>);
// so a class is constructed only from itself or a derived class, unlike `std::indirect`, which takes the arguments
// of any constructor; the others go after `std::in_place`
struct IndBase
{
    int a = 0;
};
struct IndDerived : IndBase
{
    int b = 0;
};
static_assert(std::is_constructible_v<yyjson::indirect<IndBase>, IndDerived>);
static_assert(std::is_assignable_v<yyjson::indirect<IndBase>&, const IndDerived&>);
static_assert(!std::is_constructible_v<yyjson::indirect<IndBase>, int>);
static_assert(std::is_constructible_v<yyjson::indirect<IndBase>, std::in_place_t, int>);
static_assert(!std::is_constructible_v<yyjson::indirect<std::string>, const char*>);
static_assert(std::is_constructible_v<yyjson::indirect<std::string>, std::in_place_t, const char*>);
static_assert(std::is_constructible_v<yyjson::indirect<double>, int>);
#if defined(__cpp_lib_indirect)
struct IndStd
{
    int n = 0;
#if defined(__GLIBCXX__) && __GLIBCXX__ == 20260322
    // This libstdc++ cannot compare iterators over std::indirect<T> for recursive T.
    std::optional<yyjson::indirect<IndStd>> next;
    std::indirect<std::vector<IndStd>> list;
#else
    std::optional<std::indirect<IndStd>> next;
    std::vector<std::indirect<IndStd>> list;
#endif
    bool operator==(const IndStd&) const = default;
};
static_assert(yyjson::detail::recursive_type<IndStd>);
static_assert(yyjson::readable<IndStd> && yyjson::writable<IndStd>);
#endif

// A struct annotated with `yyjson::transparent` that holds itself, without an object between
struct TrNest
{
    std::variant<std::string, std::vector<TrNest>> value;
    bool operator==(const TrNest&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrNest> = yyjson::annotate(yyjson::transparent);
struct TrInd;
using TrIndValue = std::variant<std::int64_t, TrInd>;
struct TrInd
{
    std::variant<std::string, yyjson::indirect<TrIndValue>> value;
    bool operator==(const TrInd&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrInd> = yyjson::annotate(yyjson::transparent);
struct TrMap
{
    std::map<std::string, TrMap> value;
    bool operator==(const TrMap&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrMap> = yyjson::annotate(yyjson::transparent);
struct TrVisitable
{
    std::vector<TrVisitable> kids;
    bool operator==(const TrVisitable&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrVisitable> = yyjson::annotate(yyjson::transparent);
VISITABLE_STRUCT(TrVisitable, kids);
struct TrHolder
{
    TrNest nest;
    std::optional<TrInd> ind;
    std::vector<TrMap> maps;
    bool operator==(const TrHolder&) const = default;
};
// A field that points to the struct itself never holds an object, so `yyjson::object(t)` does not apply
struct TrPtr
{
    std::unique_ptr<TrPtr> value;
};
template <>
inline constexpr auto yyjson::annotations<TrPtr> = yyjson::annotate(yyjson::transparent);
// the alternatives of a variant hold the struct again
struct TrVariantMap;
using TrVariantMapValue = std::variant<std::monostate, std::string, TrVariantMap>;
struct TrVariantMap
{
    std::map<std::string, TrVariantMapValue> value;
    bool operator==(const TrVariantMap&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrVariantMap> = yyjson::annotate(yyjson::transparent);
// the alternatives of `yyjson::any_of_variant` hold the struct again, and one of them has settings
struct TrUnion;
using TrUnionValue = yyjson::any_of_variant<std::int64_t, TrUnion>;
struct TrUnion
{
    yyjson::any_of_variant<yyjson::alt<std::string, yyjson::max_length(3)>, yyjson::indirect<TrUnionValue>> value;
    bool operator==(const TrUnion&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrUnion> = yyjson::annotate(yyjson::transparent);
struct TrUnionMap;
using TrUnionMapValue = yyjson::any_of_variant<std::monostate, std::string, TrUnionMap>;
struct TrUnionMap
{
    std::map<std::string, TrUnionMapValue> value;
    bool operator==(const TrUnionMap&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrUnionMap> = yyjson::annotate(yyjson::transparent);
#ifdef __cpp_lib_flat_map
// the elements of a flat map are pairs that no template argument of the map names
struct TrFlatMap
{
    std::flat_map<std::string, yyjson::indirect<TrFlatMap>> value;
    bool operator==(const TrFlatMap&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrFlatMap> = yyjson::annotate(yyjson::transparent);
struct TrFlatOuter;
struct TrFlatInner
{
    yyjson::indirect<TrFlatOuter> value;
    bool operator==(const TrFlatInner&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrFlatInner> = yyjson::annotate(yyjson::transparent);
struct TrFlatOuter
{
    std::flat_map<std::string, TrFlatInner> value;
    bool operator==(const TrFlatOuter&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TrFlatOuter> = yyjson::annotate(yyjson::transparent);
#endif
// a pair is not writable when its key cannot be written alone, even when its value is recursive
class AmbiguousKey
{
public:
    AmbiguousKey() {}
    operator std::string() const;
    operator std::string_view() const;
};
struct RecChildren
{
    std::vector<RecChildren> children;
};
static_assert(!yyjson::writable<std::map<std::string, std::pair<AmbiguousKey, RecChildren>>>);
// the alternatives of `yyjson::one_of_variant` hold the struct again, told apart by their keys or not at all
struct OneExpr;
struct OneAdd
{
    std::vector<OneExpr> add;
    bool operator==(const OneAdd&) const = default;
};
struct OneMul
{
    std::vector<OneExpr> mul;
    bool operator==(const OneMul&) const = default;
};
struct OneExpr
{
    yyjson::one_of_variant<std::int64_t, OneAdd, OneMul> value;
    bool operator==(const OneExpr&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<OneExpr> = yyjson::annotate(yyjson::transparent);
struct OneBoth;
struct OneLeft
{
    std::vector<OneBoth> args;
    bool operator==(const OneLeft&) const = default;
};
struct OneRight
{
    std::vector<OneBoth> args;
    bool operator==(const OneRight&) const = default;
};
struct OneBoth
{
    yyjson::one_of_variant<OneLeft, OneRight> op;
    bool operator==(const OneBoth&) const = default;
};
static_assert(yyjson::readable<TrNest> && yyjson::writable<TrNest>);
static_assert(yyjson::readable<TrVariantMap> && yyjson::writable<TrVariantMap>);
static_assert(yyjson::readable<TrUnionMap> && yyjson::writable<TrUnionMap>);
static_assert(yyjson::readable<TrHolder> && yyjson::writable<TrHolder>);
static_assert(yyjson::readable<TrPtr> && yyjson::writable<TrPtr>);
static_assert(std::is_constructible_v<yyjson::object, const TrMap&>);
static_assert(!std::is_constructible_v<yyjson::object, const TrPtr&>);

// The fields of a recursive type are checked as those of any other type, through each type on the cycle
class RecPrivate
{
    int x = 0;

public:
    int get() const { return x; }
};
struct RecBadTree
{
    RecPrivate p;
    std::vector<RecBadTree> kids;
};
struct RecBadB;
struct RecBadA
{
    int v = 0;
    std::vector<RecBadB> bs;
};
struct RecBadB
{
    RecPrivate p;
    std::vector<RecBadA> as;
};
struct RecBadPtr
{
    std::unique_ptr<RecBadPtr> next;
    RecPrivate p;
};
struct RecBadVisitable
{
    RecPrivate p;
    std::vector<RecBadVisitable> kids;
};
VISITABLE_STRUCT(RecBadVisitable, p, kids);
struct RecBadVariant
{
    std::vector<std::variant<RecPrivate, RecBadVariant>> v;
};
struct RecDuration
{
    std::chrono::seconds d;
    std::vector<RecDuration> kids;
};
struct RecBadHolder
{
    int x = 0;
    std::optional<RecBadTree> o;
    std::tuple<int, RecBadA> t;
    std::map<std::string, RecBadB> m;
};
struct RecBadVectorHolder
{
    std::vector<RecBadTree> v;
};
// A recursive type that holds a pair, a tuple or a map of another one is checked without writing them.
struct RecBadInRecursive
{
    std::vector<RecBadInRecursive> kids;
    std::map<std::string, RecBadTree> m;
    std::pair<int, RecBadTree> p;
    std::tuple<RecBadTree> t;
    std::map<std::string, RecBadVisitable> vm;
};
// An aggregate with `begin()` and `end()` is converted by its fields, so those are checked.
struct RecBadRangeAggregate
{
    std::vector<int> v;
    RecPrivate p;
    std::vector<RecBadRangeAggregate> kids;
    auto begin() const { return v.begin(); }
    auto end() const { return v.end(); }
};
static_assert(!yyjson::readable<RecBadTree> && !yyjson::writable<RecBadTree>);
static_assert(!yyjson::readable<RecBadA> && !yyjson::writable<RecBadA>);
static_assert(!yyjson::readable<RecBadB> && !yyjson::writable<RecBadB>);
static_assert(!yyjson::readable<RecBadPtr> && !yyjson::writable<RecBadPtr>);
static_assert(!yyjson::readable<RecBadVisitable> && !yyjson::writable<RecBadVisitable>);
static_assert(!yyjson::readable<RecBadVariant> && !yyjson::writable<RecBadVariant>);
static_assert(yyjson::readable<RecDuration> && !yyjson::writable<RecDuration>);
static_assert(!yyjson::readable<RecBadHolder> && !yyjson::writable<RecBadHolder>);
static_assert(!yyjson::readable<RecBadVectorHolder> && !yyjson::writable<RecBadVectorHolder>);
static_assert(!yyjson::readable<RecBadInRecursive> && !yyjson::writable<RecBadInRecursive>);
static_assert(!yyjson::readable<RecBadRangeAggregate> && !yyjson::writable<RecBadRangeAggregate>);
static_assert(!yyjson::readable<std::vector<RecBadTree>> && !yyjson::writable<std::vector<RecBadTree>>);
// `castable`, `cast` and the DOM constructors check one level, as they do for any type
static_assert(yyjson::castable<yyjson::reader::const_value_ref, RecBadTree>);

namespace
{
    template <typename T>
    concept rec_reads_through_call = requires(std::string_view json, T& t) { yyjson::read<T>(json); } ||
                                     requires(std::string_view json, T& t) { yyjson::read_into(json, t); } ||
                                     requires(std::string_view json, T& t) { yyjson::merge_into(json, t); };
    template <typename T>
    concept rec_writes_through_call = requires(const T& t) { yyjson::write(t); };
    static_assert(!rec_reads_through_call<RecBadTree> && !rec_writes_through_call<RecBadTree>);
    static_assert(rec_reads_through_call<RecDuration> && !rec_writes_through_call<RecDuration>);
    static_assert(rec_reads_through_call<RecTree> && rec_writes_through_call<RecTree>);

    template <std::size_t N>
    consteval auto rec_cause_name(const char (&s)[N])
    {
        return yyjson::detail::diagnostic_name<N - 1>(std::string_view(s, N - 1));
    }
}  // namespace
static_assert(std::same_as<yyjson::detail::read_cause<RecBadTree>,
                           yyjson::diagnostic::field<RecBadTree, rec_cause_name("p"),
                                                     yyjson::diagnostic::not_readable<RecPrivate>>>);
static_assert(std::same_as<
              yyjson::detail::write_cause<RecBadA>,
              yyjson::diagnostic::field<
                  RecBadA, rec_cause_name("bs"),
                  yyjson::diagnostic::element<
                      std::vector<RecBadB>, yyjson::diagnostic::field<RecBadB, rec_cause_name("p"),
                                                                      yyjson::diagnostic::not_writable<RecPrivate>>>>>);
static_assert(std::same_as<yyjson::detail::write_cause<RecDuration>,
                           yyjson::diagnostic::field<RecDuration, rec_cause_name("d"),
                                                     yyjson::diagnostic::not_writable<std::chrono::seconds>>>);
static_assert(
    std::same_as<
        yyjson::detail::read_cause<RecBadVectorHolder>,
        yyjson::diagnostic::field<
            RecBadVectorHolder, rec_cause_name("v"),
            yyjson::diagnostic::element<std::vector<RecBadTree>,
                                        yyjson::diagnostic::field<RecBadTree, rec_cause_name("p"),
                                                                  yyjson::diagnostic::not_readable<RecPrivate>>>>>);
static_assert(std::same_as<yyjson::detail::write_cause<RecBadRangeAggregate>,
                           yyjson::diagnostic::field<RecBadRangeAggregate, rec_cause_name("p"),
                                                     yyjson::diagnostic::not_writable<RecPrivate>>>);

// GCC 16 warns that `PimplImpl` is completed after the walk above found it incomplete, which is what this test checks
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 16
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsfinae-incomplete"
#endif
struct PimplImpl
{
    int v = 0;
};
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 16
#pragma GCC diagnostic pop
#endif
PimplHandle::PimplHandle() = default;
PimplHandle::PimplHandle(std::unique_ptr<PimplImpl> p) : impl(std::move(p)) {}
PimplHandle::PimplHandle(PimplHandle&&) noexcept = default;
PimplHandle& PimplHandle::operator=(PimplHandle&&) noexcept = default;
PimplHandle::~PimplHandle() = default;
template <typename... Ts>
int yyjson::caster<PimplHandle>::to_json(const PimplHandle& h, Ts...)
{
    return h.impl->v;
}

namespace
{
    // `depth` values of `T` nested in the text that `make` returns are read up to the limit, and each way of
    // reading throws `bad_cast` beyond it
    template <typename T>
    void expect_depth_limit(std::string (*make)(std::size_t depth))
    {
        static_assert(CPPYYJSON_RECURSION_DEPTH_LIMIT == 256);
        const auto read_all = [](const std::string& json) {
            EXPECT_EQ(yyjson::detail::recursion_depth, 0);
            (void)yyjson::read(json).template cast<T>();
            (void)yyjson::read<T>(json);
            auto into = T();
            yyjson::read_into(json, into);
            yyjson::merge_into(json, into);
            EXPECT_EQ(yyjson::detail::recursion_depth, 0);
        };
        EXPECT_NO_THROW(read_all(make(256))) << typeid(T).name();
        for (const auto depth : {std::size_t{257}, std::size_t{100'000}})
        {
            const auto json = make(depth);
            EXPECT_THROW((void)yyjson::read(json).template cast<T>(), yyjson::bad_cast) << depth;
            EXPECT_THROW((void)yyjson::read<T>(json), yyjson::bad_cast) << depth;
            auto into = T();
            EXPECT_THROW(yyjson::read_into(json, into), yyjson::bad_cast) << depth;
            EXPECT_THROW(yyjson::merge_into(json, into), yyjson::bad_cast) << depth;
            EXPECT_EQ(yyjson::detail::recursion_depth, 0) << depth;
            // the path would be as long as the values are deep
            try
            {
                (void)yyjson::read<T>(json);
            }
            catch (const yyjson::bad_cast& e)
            {
                EXPECT_EQ(e.path(), "") << depth;
                EXPECT_FALSE(e.position().has_value()) << depth;
            }
        }
    }

    std::string nested(std::size_t depth, std::string_view open, std::string_view innermost, std::string_view close)
    {
        auto json = std::string();
        for (std::size_t i = 0; i < depth; ++i) json += open;
        json += innermost;
        for (std::size_t i = 0; i < depth; ++i) json += close;
        return json;
    }
}  // namespace

TEST(Reader, RecursiveTypes)
{
    expect_recursive<RecTree>(R"({"v":1,"kids":[{"v":2,"kids":[{"v":3,"kids":[]}]},{"v":4}]})");
    expect_recursive<std::vector<RecTree>>(R"([{"v":1,"kids":[{"v":2}]},{"v":3}])");
    expect_recursive<DTree>(R"({"v":1,"kids":[{"v":2,"kids":[{"v":3,"kids":[]}]},{"v":4}]})");
    expect_recursive<RecArrayTree>("[1,[2,[3]],[4]]");
    expect_recursive<std::vector<RecArrayTree>>("[[1,[2]],[3]]");
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    EXPECT_FALSE(yyjson::reader::detail::direct_reader::reads_documents<RecArrayTree>);
    EXPECT_FALSE(yyjson::reader::detail::direct_reader::reads_documents<std::vector<RecArrayTree>>);
#endif
    expect_recursive<RecList>(R"({"v":1,"next":{"v":2,"next":{"v":3,"next":null}}})");
    expect_recursive<RecUList>(R"({"v":1,"next":{"v":2,"next":{"v":3,"next":null}},"kids":[{"v":4},null]})");
    expect_recursive<RecDict>(R"({"v":1,"children":{"x":{"v":2,"children":{"y":{"v":3}}},"z":{}}})");
    expect_recursive<RecA>(R"({"a":1,"bs":[{"as":[{"a":2,"bs":[{}]}]},{"as":null}]})");
    expect_recursive<RecVisitable>(R"({"v":1,"kids":[{"v":2,"kids":[{"v":3}]}]})");
    expect_recursive<RecJson>(R"({"a":[1,true,null,"s",{"b":[[],{}]}]})");
    expect_recursive<RecNest>(R"([[],[[[]],[]]])");
    expect_recursive<RecNestHolder>(R"({"nest":[[],[[[]],[]]]})");

    // a value of a recursive type that does not match throws as any other
    EXPECT_THROW((void)yyjson::read<RecTree>(R"({"v":1,"kids":[{"v":"x"}]})"), yyjson::bad_cast);
    try
    {
        (void)yyjson::read<RecTree>(R"({"v":1,"kids":[{"v":2},{"kids":[{"v":"x"}]}]})");
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/kids/1/kids/0/v");
    }
    EXPECT_THROW((void)yyjson::read<RecNest>(R"([[],[1]])"), yyjson::bad_cast);

    // merging replaces arrays and merges objects at every level
    auto tree = RecTree{1, {{2, {}}, {3, {{4, {}}}}}};
    yyjson::merge_into(R"({"kids":[{"v":5},{"kids":[{"v":6}]}]})", tree);
    EXPECT_EQ(tree, (RecTree{1, {{5, {}}, {0, {{6, {}}}}}}));
    auto dict = RecDict{1, {{"a", {2, {{"b", {3, {}}}}}}}};
    yyjson::merge_into(R"({"children":{"a":{"children":{"b":{"v":4}}}}})", dict);
    EXPECT_EQ(dict, (RecDict{1, {{"a", {2, {{"b", {4, {}}}}}}}}));

    // an incomplete type reached through a template argument does not make a type recursive
    const auto owner = yyjson::read<PimplOwner>(R"({"x":1,"handle":2})");
    EXPECT_EQ(owner.x, 1);
    EXPECT_EQ(std::string_view(yyjson::write(owner)), R"({"x":1,"handle":2})");
}

TEST(Reader, RecursiveTransparent)
{
    expect_recursive<TrNest>(R"(["a",["b",[]],[]])");
    expect_recursive<TrNest>(R"("a")");
    expect_recursive<TrInd>(R"("a")");
    expect_recursive<TrInd>("1");
    expect_recursive<TrInd>(R"("abcd")");
    expect_recursive<TrMap>(R"({"a":{"b":{}},"c":{}})");
    expect_recursive<TrVisitable>("[[],[[]]]");
    expect_recursive<TrHolder>(R"({"nest":[["x"]],"ind":"y","maps":[{"a":{}}]})");
    expect_recursive<TrVariantMap>(R"({"a":"x","b":{"c":null,"d":{}}})", R"({"a":"x","b":{"d":{}}})");
    expect_recursive<TrUnion>(R"("abc")");
    expect_recursive<TrUnion>("1");
    expect_recursive<TrUnionMap>(R"({"a":"x","b":{"c":null,"d":{}}})", R"({"a":"x","b":{"d":{}}})");
#ifdef __cpp_lib_flat_map
    expect_recursive<TrFlatMap>(R"({"a":{"b":{}},"c":{}})");
    expect_recursive<TrFlatOuter>(R"({"a":{"b":{}},"c":{}})");
#endif
    // a string longer than the alternative allows reads into no alternative at any level
    EXPECT_THROW((void)yyjson::read<TrUnion>(R"("abcd")"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"("abcd")").cast<TrUnion>(), yyjson::bad_cast);
    expect_recursive<OneExpr>(R"({"add":[1,{"mul":[2,{"add":[]}]}]})");
    EXPECT_EQ(yyjson::read<OneExpr>(R"({"mul":[3]})").value.index(), 2);
    // an object of both keys matches both structs
    EXPECT_THROW((void)yyjson::read<OneExpr>(R"({"add":[],"mul":[]})"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"({"add":[1],"mul":[]})").cast<OneExpr>(), yyjson::bad_cast);

    // an error is at the path of the value in the innermost struct
    for (const auto dom : {false, true})
        try
        {
            const auto json = R"({"a":{"b":1}})";
            (void)(dom ? yyjson::read(json).cast<TrMap>() : yyjson::read<TrMap>(json));
            ADD_FAILURE();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.path(), "/a/b");
        }

    // merging merges the objects of a map at every level
    auto map = yyjson::read<TrMap>(R"({"a":{"b":{}}})");
    yyjson::merge_into(R"({"a":{"c":{}}})", map);
    EXPECT_EQ(std::string_view(yyjson::write(map)), R"({"a":{"b":{},"c":{}}})");
    EXPECT_EQ(std::string_view(yyjson::object(map).write()), R"({"a":{"b":{},"c":{}}})");

    EXPECT_EQ(yyjson::read<TrPtr>("null").value, nullptr);
    EXPECT_EQ(std::string_view(yyjson::write(TrPtr{})), "null");
}

TEST(Reader, RecursionDepthLimit)
{
    expect_depth_limit<RecTree>([](std::size_t depth) {
        return nested(depth - 1, R"({"v":1,"kids":[)", R"({"v":2})", "]}");
    });
    expect_depth_limit<DTree>([](std::size_t depth) {
        return nested(depth - 1, R"({"v":1,"kids":[)", R"({"v":2})", "]}");
    });
    expect_depth_limit<VTree>([](std::size_t depth) {
        return nested(depth - 1, R"({"v":1,"kids":[)", R"({"v":2})", "]}");
    });
    expect_depth_limit<RecList>([](std::size_t depth) { return nested(depth, R"({"next":)", "null", "}"); });
    expect_depth_limit<RecArrayTree>([](std::size_t depth) { return nested(depth - 1, "[1,", "[2]", "]"); });
    expect_depth_limit<std::vector<RecArrayTree>>(
        [](std::size_t depth) { return "[" + nested(depth - 1, "[1,", "[2]", "]") + "]"; });
    // each level of a struct annotated with `yyjson::transparent` counts
    expect_depth_limit<TrNest>([](std::size_t depth) { return nested(depth - 1, "[", "[]", "]"); });
    expect_depth_limit<TrMap>([](std::size_t depth) { return nested(depth - 1, R"({"a":)", "{}", "}"); });
    expect_depth_limit<RecUList>([](std::size_t depth) { return nested(depth - 1, R"({"kids":[)", "{}", "]}"); });
    expect_depth_limit<RecDict>([](std::size_t depth) {
        return nested(depth - 1, R"({"children":{"a":)", "{}", "}}");
    });
    // a pair of `RecA` and `RecB` counts twice
    expect_depth_limit<RecA>([](std::size_t depth) {
        if (depth % 2 == 1) return nested(depth / 2, R"({"bs":[{"as":[)", "{}", "]}]}");
        return nested(depth / 2 - 1, R"({"bs":[{"as":[)", R"({"bs":[{}]})", "]}]}");
    });
    expect_depth_limit<RecVisitable>([](std::size_t depth) {
        return nested(depth - 1, R"({"kids":[)", "{}", "]}");
    });
    expect_depth_limit<RecJson>([](std::size_t depth) { return nested(depth - 1, "[", "0", "]"); });
    expect_depth_limit<RecNest>([](std::size_t depth) { return nested(depth - 1, "[", "[]", "]"); });
    expect_depth_limit<RecNestHolder>([](std::size_t depth) {
        return R"({"nest":)" + nested(depth - 1, "[", "[]", "]") + "}";
    });

    // the limit counts the values one inside the other, not all of them
    auto wide = std::string(R"({"kids":[)");
    for (auto i = 0; i < 1000; ++i) wide += std::string(i == 0 ? "" : ",") + R"({"kids":[{}]})";
    wide += "]}";
    EXPECT_EQ(yyjson::read<RecTree>(wide).kids.size(), 1000);
    EXPECT_EQ(yyjson::read(wide).cast<RecTree>().kids.size(), 1000);

    // writing has no limit
    auto deep = RecTree();
    for (auto i = 0; i < 1000; ++i) deep = RecTree{i, {std::move(deep)}};
    EXPECT_EQ(std::string_view(yyjson::write(deep)), std::string_view(yyjson::value(deep).write()));
}

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(Reader, RecursiveViewDepthLimit)
{
    expect_depth_limit<RecView>([](std::size_t depth) { return nested(depth - 1, "[", "[]", "]"); });
    yyjson::caster<RecView>::calls = 0;
    (void)yyjson::read<RecView>(nested(255, "[", "[]", "]"));
    EXPECT_EQ(yyjson::caster<RecView>::calls, 256);
}
#endif

TEST(Reader, RecursiveVariantLimit)
{
    const auto read_all = []<typename T>(std::type_identity<T>, const std::string& json) {
        EXPECT_THROW((void)yyjson::read(json).template cast<T>(), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read<T>(json), yyjson::bad_cast);
        auto into = T();
        EXPECT_THROW(yyjson::read_into(json, into), yyjson::bad_cast);
        EXPECT_THROW(yyjson::merge_into(json, into), yyjson::bad_cast);
        EXPECT_EQ(yyjson::detail::recursion_depth, 0);
        EXPECT_EQ(yyjson::detail::variant_rereads, 1);
    };
    // both alternatives read the nested values before the innermost fails, which would take 2^100 reads of it
    read_all(std::type_identity<RecExpr>(),
             nested(100, R"({"op":{"args":[)", R"({"op":{"args":1}})", "]}}"));
    read_all(std::type_identity<RecExpr>(),
             nested(5, R"({"op":{"args":[)", R"({"op":{"args":1}})", "]}}"));

    // both alternatives of a yyjson::one_of_variant read the nested values at each level
    read_all(std::type_identity<OneBoth>(), nested(100, R"({"op":{"args":[)", R"({"op":{"args":[]}})", "]}}"));

    // the second alternative is read after the first fails in up to 8 variants with 2 such alternatives each
    const auto tagged = [](std::size_t depth, std::string_view x) {
        return nested(depth - 1, R"({"op":{"args":[)", std::format(R"({{"op":{{"x":{}}}}})", x),
                      std::format(R"(],"x":{}}}}})", x));
    };
    expect_recursive<RecTagged>(tagged(8, R"("s")"));
    EXPECT_EQ(yyjson::read<RecTagged>(tagged(8, R"("s")")).op.index(), 1);
    read_all(std::type_identity<RecTagged>(), tagged(9, R"("s")"));
    // and the first alternative is read at any depth
    expect_recursive<RecTagged>(tagged(100, "1"));
    EXPECT_EQ(yyjson::read<RecTagged>(tagged(100, "1")).op.index(), 0);
}

TEST(Indirect, Class)
{
    using E = IndExpr;
    const auto make = [](std::string op, std::optional<yyjson::indirect<E>> lhs = std::nullopt) {
        auto x = E();
        x.op = std::move(op);
        x.lhs = std::move(lhs);
        return x;
    };
    auto e = make("+", yyjson::indirect<E>(make("a")));
    e.rhs = yyjson::indirect<E>(make("b"));
    // a copy is deep
    auto f = e;
    EXPECT_EQ(f, e);
    (*f.lhs)->op = "c";
    EXPECT_NE(f, e);
    EXPECT_EQ(e.lhs.value()->op, "a");

    // a move leaves the source without a value, which assignment gives back
    auto i = yyjson::indirect<E>(std::in_place, make("x"));
    auto j = std::move(i);
    EXPECT_TRUE(i.valueless_after_move());
    EXPECT_EQ(j->op, "x");
    i = j;
    EXPECT_FALSE(i.valueless_after_move());
    EXPECT_EQ(i->op, "x");
    auto k = yyjson::indirect<E>();
    EXPECT_EQ(*k, E());
    k = std::move(i);
    auto moved = std::move(k);
    k = moved;
    EXPECT_EQ(k->op, "x");

    // comparison with another indirect or with a value; one without a value is less than any value
    auto a = yyjson::indirect<int>(1);
    auto b = yyjson::indirect<int>(2);
    EXPECT_TRUE(a < b && a != b && a == 1 && a < 2 && (a <=> 1) == 0);
    auto c = std::move(a);
    EXPECT_TRUE(a < b && a != c && !(a == 1));
    auto d = std::move(b);
    EXPECT_EQ(a, b);
    a = 5;
    EXPECT_EQ(*a, 5);
    swap(a, c);
    EXPECT_EQ(*a, 1);
    EXPECT_EQ(*c, 5);

    auto v = yyjson::indirect<std::vector<int>>(std::in_place, {1, 2, 3});
    EXPECT_EQ(v->size(), 3);
    auto w = yyjson::indirect(std::string("x"));
    static_assert(std::same_as<decltype(w), yyjson::indirect<std::string>>);
    auto set = std::set<yyjson::indirect<int>>();
    set.emplace(1);
    auto hashed = std::unordered_set<yyjson::indirect<int>>();
    hashed.insert(yyjson::indirect<int>(1));
    EXPECT_TRUE(hashed.contains(yyjson::indirect<int>(1)));

    auto base = yyjson::indirect<IndBase>(IndDerived{{1}, 2});
    EXPECT_EQ(base->a, 1);
    base = IndDerived{{3}, 4};
    EXPECT_EQ(base->a, 3);
    EXPECT_EQ(yyjson::indirect<IndBase>(std::in_place, 7)->a, 7);

    // assignment from a part of the value that is held
    auto g = make("1", yyjson::indirect<E>(make("2", yyjson::indirect<E>(make("3")))));
    *g.lhs = std::move(*(*g.lhs)->lhs);
    EXPECT_EQ((*g.lhs)->op, "3");
}

TEST(Reader, IndirectFields)
{
    expect_recursive<IndExpr>(
        R"({"op":"+","lhs":{"op":"x","rhs":null,"args":[]},"rhs":{"op":"y","rhs":{"op":"z","rhs":null,"args":[]},)"
        R"("args":[]},"args":[{"op":"a","rhs":null,"args":[]}]})");
    expect_recursive<IndTree>(R"({"t":"branch","kids":[{"t":"leaf","v":1},{"t":"branch","kids":[]}]})");
    expect_recursive<std::vector<yyjson::indirect<int>>>("[1,2,3]");
    expect_recursive<IndOuter>(R"({"first":{"next":{"n":2},"n":1},"variant":{"next":{"next":null,"list":[]},)"
                               R"("list":[{"next":null,"list":[]}]},"alternative":{"next":{"next":1}}})");
    EXPECT_FALSE(yyjson::read<std::optional<yyjson::indirect<int>>>("null").has_value());
    EXPECT_EQ(**yyjson::read<std::optional<yyjson::indirect<int>>>("1"), 1);
#if defined(__cpp_lib_indirect)
    // `std::indirect` is read and written as `yyjson::indirect`
    constexpr auto std_json = std::string_view(R"({"n":1,"next":{"n":2,"list":[]},"list":[{"n":3,"list":[]}]})");
    expect_recursive<IndStd>(std_json);
    EXPECT_EQ(std::string_view(yyjson::write(yyjson::read<IndStd>(std_json))), std_json);
#endif

    // an indirect holds a value always, so a field of one does not take null
    EXPECT_THROW((void)yyjson::read<IndBare>(R"({"leaf":null,"list":[]})"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"({"leaf":null,"list":[]})").cast<IndBare>(), yyjson::bad_cast);

    // reading into a struct reads into the values that its fields hold, and merging merges them
    auto bare = IndBare();
    yyjson::read_into(R"({"leaf":{"v":3},"list":[1,2]})", bare);
    EXPECT_EQ(bare.leaf->v, 3);
    EXPECT_EQ(*bare.list, (std::vector<int>{1, 2}));
    yyjson::merge_into(R"({"leaf":{"v":9}})", bare);
    EXPECT_EQ(bare.leaf->v, 9);
    EXPECT_EQ(*bare.list, (std::vector<int>{1, 2}));
    EXPECT_EQ(std::string_view(yyjson::write(bare)), R"({"leaf":{"v":9},"list":[1,2]})");

    // a field without a value after a move is not written, but reported
    auto taken = std::move(bare.leaf);
    EXPECT_THROW((void)yyjson::write(bare), std::invalid_argument);
    EXPECT_THROW((void)yyjson::object(bare), std::invalid_argument);
    EXPECT_THROW((void)yyjson::write(bare, yyjson::with_validation), std::invalid_argument);
    // the check rejects it as the write does
    EXPECT_THROW(yyjson::validate(bare), std::invalid_argument);
    // and reading gives it one again
    yyjson::merge_into(R"({"leaf":{"v":2}})", bare);
    EXPECT_FALSE(bare.leaf.valueless_after_move());
    EXPECT_EQ(bare.leaf->v, 2);
    taken = std::move(bare.leaf);
    yyjson::read_into(R"({"leaf":{"v":4},"list":[]})", bare);
    EXPECT_EQ(bare.leaf->v, 4);
}

// the keywords of a recursive type hold at every level of the value
struct RecLimited
{
    std::vector<RecLimited> kids;
    bool operator==(const RecLimited&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<RecLimited> =
    yyjson::annotate(yyjson::transparent, yyjson::field("kids", yyjson::max_items(3)));
struct RecIndLimits
{
    yyjson::indirect<int> level{std::in_place, 3};
    yyjson::indirect<std::vector<int>> scores{std::in_place};
    std::optional<yyjson::indirect<int>> limit;
    bool operator==(const RecIndLimits&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<RecIndLimits> = yyjson::annotate(
    yyjson::field("level", yyjson::minimum(0)), yyjson::field("scores", yyjson::items(yyjson::minimum(0))),
    yyjson::field("limit", yyjson::maximum(10)));

TEST(RecursiveTypes, Validate)
{
    auto tree = RecLimited{{{}, {{{}, {}, {}}}}};
    expect_valid(tree);
    tree.kids[1].kids[0].kids.resize(4);
    expect_invalid(tree, "the array has more items than the maximum 3 at /1/0; reading RecLimited", "/1/0");

    auto settings = RecIndLimits();
    expect_valid(settings);
    settings.limit.emplace(std::in_place, 11);
    expect_invalid(settings,
                   R"(the number is greater than the maximum 10 at /limit; reading the key "limit" of RecIndLimits)",
                   "/limit");
    settings.limit.reset();
    *settings.scores = {1, -1};
    expect_invalid(
        settings,
        R"(the number is less than the minimum 0 at /scores/1; reading an element of the value at the key "scores" of RecIndLimits)",
        "/scores/1");
    *settings.scores = {};
    *settings.level = -1;
    expect_invalid(settings,
                   R"(the number is less than the minimum 0 at /level; reading the key "level" of RecIndLimits)",
                   "/level");
}

// A recursive type is writable when the writer can write it, which the check of its fields and elements does not
// assume.  A caster that writes the type hides its fields.
template <bool Final>
struct RecPanel
{
    RecBadTree tree;
};
struct RecBox
{
    int x = 0;
};
struct RecPointerKeys
{
    std::map<int*, RecPointerKeys> m;
};
struct RecCounted
{
    int raw = 0;
    std::vector<RecCounted> kids;
};
struct RecSpine
{
    std::vector<RecSpine> kids;
};
struct RecMovedOnly
{
    std::vector<RecMovedOnly> kids;
    int* raw = nullptr;
};
struct RecMover
{
    std::vector<RecMover> kids;
};
struct RecSplit
{
    std::vector<RecSplit> kids;
};
struct RecOptionalSplit
{
    std::vector<RecOptionalSplit> kids;
};
struct RecPointerSplit
{
    std::vector<RecPointerSplit> kids;
};
template <>
struct yyjson::caster<RecPanel<true>> final
{
    static int to_json(const RecPanel<true>&) { return 42; }
};
template <>
struct yyjson::caster<RecPanel<false>>
{
    static int to_json(const RecPanel<false>&) { return 42; }
};
template <>
struct yyjson::caster<RecBox>
{
    static RecBadTree to_json(const RecBox&) { return {}; }
};
template <>
struct yyjson::caster<RecCounted>
{
    static int* to_json(const RecCounted&) { return nullptr; }
};
template <>
struct yyjson::caster<RecSpine>
{
    static RecBadTree to_json(const RecSpine&) { return {}; }
};
template <>
struct yyjson::caster<RecMovedOnly>
{
    static int to_json(RecMovedOnly&&) { return 9; }
};
template <>
struct yyjson::caster<RecMover>
{
    static std::vector<RecMovedOnly> to_json(const RecMover&) { return std::vector<RecMovedOnly>(1); }
};
template <>
struct yyjson::caster<RecSplit>
{
    static RecBadTree to_json(const RecSplit&) { return {}; }
    static int to_json(RecSplit&&) { return 9; }
};
template <>
struct yyjson::caster<RecOptionalSplit>
{
    static std::optional<RecSplit> to_json(const RecOptionalSplit&) { return RecSplit{}; }
};
template <>
struct yyjson::caster<RecPointerSplit>
{
    static std::shared_ptr<RecSplit> to_json(const RecPointerSplit&) { return nullptr; }
};

TEST(RecursiveTypes, WritableCasters)
{
    static_assert(yyjson::writable<RecPanel<false>>);
    EXPECT_EQ(std::string_view(yyjson::write(RecPanel<false>{})), "42");
    EXPECT_EQ(std::string_view(yyjson::value(RecPanel<false>{}).write()), "42");
    // A `final` caster with one `to_json` hides the fields of its type too, which version 2.2 did not do.
    static_assert(yyjson::writable<RecPanel<true>>);
    EXPECT_EQ(std::string_view(yyjson::write(RecPanel<true>{})), "42");
    EXPECT_EQ(std::string_view(yyjson::value(RecPanel<true>{}).write()), "42");
    static_assert(!yyjson::writable<RecPointerKeys>);
    static_assert(!yyjson::writable<RecCounted> && !yyjson::writable<std::vector<RecCounted>>);
    // The writer gives the elements of a vector that a caster returns as rvalues, to a caster that takes one.
    static_assert(yyjson::writable<RecMover>);
    EXPECT_EQ(std::string_view(yyjson::write(RecMover{})), "[9]");
    EXPECT_EQ(std::string_view(yyjson::value(RecMover{}).write()), "[9]");
    // An optional value gives its value as an rvalue too, and a pointer gives an lvalue.
    static_assert(yyjson::writable<RecOptionalSplit>);
    EXPECT_EQ(std::string_view(yyjson::write(RecOptionalSplit{})), "9");
    EXPECT_EQ(std::string_view(yyjson::value(RecOptionalSplit{}).write()), "9");
}

// Not yet: `writable` does not check the value that a caster returns when it holds a type that was recursive in
// version 2.2, which did not check it either.  The writer fails to write these.
TEST(RecursiveTypes, DISABLED_WritableCasterResult)
{
    EXPECT_FALSE(yyjson::writable<RecBox>);
    EXPECT_FALSE(yyjson::writable<RecSpine>);
    EXPECT_FALSE(yyjson::writable<RecPointerSplit>);
}

// A `yyjson::nullable` that leads back to its struct through a map, whose fields are read for `caster<T>::skip`
struct NullableNode;
struct NullableBranch
{
    yyjson::nullable<std::vector<yyjson::indirect<NullableNode>>> items;
    yyjson::nullable<std::map<std::string, yyjson::indirect<NullableNode>>> values;
};
struct NullableNode
{
    std::optional<NullableBranch> branch;
};
template <>
inline constexpr auto yyjson::annotations<NullableBranch> =
    yyjson::annotate(yyjson::field("items", yyjson::default_), yyjson::field("values", yyjson::default_));

TEST(RecursiveTypes, NullableFields)
{
    const auto text = std::string(R"({"branch":{"items":[{}],"values":{"a":{"branch":{"items":[]}}}}})");
    EXPECT_EQ(yyjson::write(yyjson::read<NullableNode>(text), yyjson::with_validation), text);
}

// NOLINTEND
