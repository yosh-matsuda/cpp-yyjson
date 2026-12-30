#include "test_common.hpp"

// NOLINTBEGIN

// `caster<T>::presence_type`: a field of a type that a caster reads has the presence of a field of the named type
template <typename T>
struct PreHeld
{
    T value{};
    int sets = 0;
    bool operator==(const PreHeld& o) const { return value == o.value; }
};
template <typename T>
struct yyjson::caster<PreHeld<T>>
{
    using presence_type = T;
    static const T& to_json(const PreHeld<T>& h) { return h.value; }
    static void from_json(PreHeld<T>& h, T v)
    {
        h.value = std::move(v);
        ++h.sets;
    }
    static bool should_omit(const PreHeld<T>& h)
    requires requires { yyjson::caster<T>::should_omit(h.value); }
    {
        return yyjson::caster<T>::should_omit(h.value);
    }
};
// the same caster without the declaration
template <typename T>
struct PreUndeclared
{
    T value{};
};
template <typename T>
struct yyjson::caster<PreUndeclared<T>>
{
    static const T& to_json(const PreUndeclared<T>& h) { return h.value; }
    static PreUndeclared<T> from_json(T v) { return {std::move(v)}; }
};
struct PreTransparent
{
    std::optional<int> v;
};
template <>
inline constexpr auto yyjson::annotations<PreTransparent> = yyjson::annotate(yyjson::transparent);
// a type that no JSON has, which only gives its presence
struct PreText
{
    std::optional<int> v;
};
template <>
struct yyjson::caster<PreText> final
{
    using presence_type = std::optional<std::string>;
    static std::string to_json(const PreText& t) { return std::to_string(*t.v); }
    static PreText from_json(std::string_view s) { return {std::stoi(std::string(s))}; }
    static bool should_omit(const PreText& t) { return !t.v; }
};
struct PreAsHeld
{
    using presence_type = std::optional<int>;
    static std::optional<int> from_json(std::optional<int> v) { return v; }
    static std::optional<int> to_json(const std::optional<int>& v) { return v; }
    static bool should_omit(const std::optional<int>& v) { return !v; }
};
template <typename T>
struct PreField
{
    int a = 1;
    T b{};
};
template <typename T>
struct PreInitial
{
    int a = 1;
    T b{7};
};
template <typename T>
struct PreStrict
{
    int a = 1;
    T b{};
};
template <typename T>
inline constexpr auto yyjson::annotations<PreStrict<T>> = yyjson::annotate(yyjson::strict);
template <typename T>
struct PreVisited
{
    int a = 1;
    T b{};
};
using PreVisitedPlain = PreVisited<std::optional<int>>;
using PreVisitedHeld = PreVisited<PreHeld<std::optional<int>>>;
VISITABLE_STRUCT(PreVisitedPlain, a, b);
VISITABLE_STRUCT(PreVisitedHeld, a, b);
template <typename T>
struct PreLimited
{
    int a = 1;
    T b{};
};
template <typename T>
inline constexpr auto yyjson::annotations<PreLimited<T>> = yyjson::annotate(yyjson::field("b", yyjson::minimum(3)));
template <typename T>
auto pre_nine()
{
    if constexpr (std::same_as<T, std::optional<int>>)
        return 9;
    else
        return T{9};
}
template <typename T>
struct PreNine
{
    int a = 1;
    T b{};
};
template <typename T>
inline constexpr auto yyjson::annotations<PreNine<T>> =
    yyjson::annotate(yyjson::field("b", yyjson::default_from<pre_nine<T>>));
template <typename T>
struct PreList
{
    int a = 1;
    T b{};
};
template <typename T>
inline constexpr auto yyjson::annotations<PreList<T>> = yyjson::annotate(yyjson::as_array);

// What each way to read gives: the JSON of the object or the kind and the path of the error.
template <typename T, typename... Ps>
std::vector<std::string> presence_results(const std::string& text, const Ps&... ps)
{
    const auto run = [](auto&& f) {
        try
        {
            return std::string(yyjson::write(f()));
        }
        catch (const yyjson::bad_cast& e)
        {
            return std::to_string(static_cast<int>(e.kind())) + " " + std::string(e.path());
        }
    };
    auto old = T();
    old.a = 4;
    old.b = decltype(old.b){5};
    return {run([&] { return yyjson::read<T>(text, ps...); }),
            run([&] { return yyjson::cast<T>(yyjson::read(text), ps...); }), run([&] {
                auto t = old;
                yyjson::read_into(text, t, ps...);
                return t;
            }),
            run([&] {
                auto t = old;
                yyjson::merge_into(text, t, ps...);
                return t;
            })};
}
template <typename Plain, typename Wrapped>
void expect_same_presence(std::initializer_list<std::string> texts)
{
    for (const auto& text : texts)
    {
        SCOPED_TRACE(text);
        EXPECT_EQ(presence_results<Wrapped>(text), presence_results<Plain>(text));
        EXPECT_EQ(presence_results<Wrapped>(text, yyjson::strict), presence_results<Plain>(text, yyjson::strict));
    }
}

TEST(Presence, CasterPresenceType)
{
    using optional = std::optional<int>;
    using held = PreHeld<optional>;
    const auto texts = {std::string(R"({"a":1})"),        std::string(R"({"a":1,"b":null})"),
                        std::string(R"({"a":1,"b":2})"),  std::string(R"({"b":2,"a":1})"),
                        std::string(R"({"b":null})"),     std::string(R"({"a":1,"b":3,"b":null})"),
                        std::string(R"({"a":1,"b":"x"})")};
    expect_same_presence<PreField<optional>, PreField<held>>(texts);
    expect_same_presence<PreInitial<optional>, PreInitial<held>>(texts);
    expect_same_presence<PreStrict<optional>, PreStrict<held>>(texts);
    expect_same_presence<PreVisitedPlain, PreVisitedHeld>(texts);
    expect_same_presence<PreLimited<optional>, PreLimited<held>>(texts);
    expect_same_presence<PreNine<optional>, PreNine<held>>(texts);
    expect_same_presence<PreField<optional>, PreField<PreHeld<held>>>(texts);
    expect_same_presence<PreField<PreTransparent>, PreField<PreHeld<PreTransparent>>>(texts);
    expect_same_presence<PreField<optional>, PreField<yyjson::with_caster<optional, PreAsHeld>>>(texts);
    expect_same_presence<PreField<int>, PreField<PreHeld<int>>>(texts);
    expect_same_presence<PreList<optional>, PreList<held>>({"[1]", "[1,null]", "[1,2]", "[]"});

    // the results themselves
    using results = std::vector<std::string>;
    const auto null_error = std::to_string(static_cast<int>(yyjson::error_kind::null)) + " /b";
    EXPECT_EQ(presence_results<PreField<held>>(R"({"a":1})", yyjson::strict),
              (results{R"({"a":1})", R"({"a":1})", R"({"a":1})", R"({"a":1,"b":5})"}));
    const auto null_results = presence_results<PreField<held>>(R"({"a":1,"b":null})", yyjson::strict);
    EXPECT_EQ(null_results, (results{null_error, null_error, null_error, R"({"a":1})"}));
}

TEST(Presence, CasterPresenceTypeCalls)
{
    using held = PreHeld<std::optional<int>>;
    // a null that is a missing key does not reach the caster, and the field keeps its value in `T()`
    for (const auto& t : {yyjson::read<PreInitial<held>>(R"({"b":null})"),
                          yyjson::cast<PreInitial<held>>(yyjson::read(R"({"b":null})"))})
    {
        EXPECT_EQ(t.b.value, 7);
        EXPECT_EQ(t.b.sets, 0);
    }
    // null is a value of an array element and of the root
    const auto list = yyjson::read<std::vector<held>>("[null,1]", yyjson::strict);
    EXPECT_EQ(list[0].sets, 1);
    EXPECT_EQ(yyjson::read<held>("null", yyjson::strict).sets, 1);

    // the caster of the type need not read or write the named type
    EXPECT_EQ(yyjson::write(yyjson::read<PreField<PreText>>(R"({"a":1})", yyjson::strict)), R"({"a":1})");
    EXPECT_EQ(yyjson::write(yyjson::read<PreField<PreText>>(R"({"a":1,"b":"2"})", yyjson::strict)),
              R"({"a":1,"b":"2"})");
    EXPECT_THROW((void)yyjson::read<PreField<PreText>>(R"({"a":1,"b":null})", yyjson::strict), yyjson::bad_cast);
    EXPECT_FALSE(yyjson::read<PreField<PreText>>(R"({"a":1,"b":null})").b.v);

    // a null that is a value of the named type goes to the caster
    using nested = PreHeld<std::optional<std::optional<int>>>;
    EXPECT_NO_THROW((void)yyjson::read<PreField<nested>>(R"({"a":1})", yyjson::strict));
    EXPECT_EQ(yyjson::read<PreField<nested>>(R"({"a":1,"b":null})", yyjson::strict).b.sets, 1);
}

// a map with converted keys, whose caster gives only the presence of the field
struct PreKeyed : std::map<int, int>
{
    using std::map<int, int>::map;
};
template <>
struct yyjson::caster<PreKeyed>
{
    using presence_type = std::optional<int>;
    static bool should_omit(const PreKeyed& m) { return m.empty(); }
};
struct PreKeyedField
{
    PreKeyed m;
    int z = 1;
};
template <>
inline constexpr auto yyjson::annotations<PreKeyedField> = yyjson::annotate(yyjson::field("m", yyjson::decimal_keys));

TEST(Presence, CasterPresenceTypeOfConvertedKeys)
{
    EXPECT_EQ(yyjson::write(PreKeyedField()), R"({"z":1})");
    EXPECT_EQ(yyjson::value(PreKeyedField()).write(), R"({"z":1})");
    const auto full = PreKeyedField{{{2, 3}}, 4};
    EXPECT_EQ(yyjson::write(full), R"({"m":{"2":3},"z":4})");
    EXPECT_EQ(yyjson::value(full).write(), R"({"m":{"2":3},"z":4})");

    const auto text = std::string(R"({"m":null,"z":2})");
    EXPECT_EQ(yyjson::write(yyjson::read<PreKeyedField>(text)), R"({"z":2})");
    EXPECT_EQ(yyjson::write(yyjson::cast<PreKeyedField>(yyjson::read(text))), R"({"z":2})");
    EXPECT_EQ(yyjson::write(yyjson::cast<PreKeyedField>(yyjson::value(yyjson::read(text)))), R"({"z":2})");
    EXPECT_THROW((void)yyjson::read<PreKeyedField>(text, yyjson::strict), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::cast<PreKeyedField>(yyjson::read(text), yyjson::strict), yyjson::bad_cast);
    auto merged = full;
    yyjson::merge_into(text, merged);
    EXPECT_EQ(yyjson::write(merged), R"({"z":2})");
}

// `validate` rejects the null of a NaN at an element, as the read of the array does
TEST(Presence, CasterPresenceTypeValidation)
{
    const auto rejects = []<typename T>(const T& t) {
        const auto flag = yyjson::WriteFlag::InfAndNanAsNull;
        const auto text = yyjson::write(t, flag);
        EXPECT_THROW((void)yyjson::read<T>(text, yyjson::strict), yyjson::bad_cast) << text;
        EXPECT_THROW((void)yyjson::write(t, flag, yyjson::with_validation), yyjson::bad_cast) << text;
    };
    using held = PreHeld<std::optional<double>>;
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    rejects(PreList<std::optional<double>>{1, nan});
    rejects(PreList<held>{1, {nan}});
    rejects(PreStrict<held>{1, {nan}});
}

TEST(Presence, CasterWithoutPresenceType)
{
    using undeclared = PreField<PreUndeclared<std::optional<int>>>;
    EXPECT_THROW((void)yyjson::read<undeclared>(R"({"a":1})", yyjson::strict), yyjson::bad_cast);
    EXPECT_EQ(yyjson::write(yyjson::read<undeclared>(R"({"a":1,"b":null})", yyjson::strict)), R"({"a":1,"b":null})");
}

// NOLINTEND
