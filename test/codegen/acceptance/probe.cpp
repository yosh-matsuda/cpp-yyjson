#include "model.hpp"

#include <cpp_yyjson_schema.hpp>
#include <iostream>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

#ifndef ACCEPTANCE_MAP
#define ACCEPTANCE_MAP std::map
#endif

template <>
struct yyjson::pattern_matcher<>
{
    std::regex regex;
    explicit pattern_matcher(std::string_view pattern) : regex(pattern.begin(), pattern.end()) {}
    bool operator()(std::string_view s) const { return std::regex_search(s.begin(), s.end(), regex); }
};

using T = acceptance::Root;

#if defined(PATTERN_COMBO) || defined(PATTERN_COMBOS) || defined(PATTERN_COMBO_ROUND) || \
    defined(PATTERN_COMBO_SHARED) || defined(PATTERN_COMBO_DRAFT7)
#define COMBO_OUTCOMES
#endif

#ifdef COMBO_OUTCOMES
// The output of one write as JSON, or the name of the exception that stopped it.
template <typename F>
std::string written(F f)
{
    try
    {
        return f();
    }
    catch (const yyjson::bad_cast&)
    {
        return R"("bad_cast")";
    }
    catch (const std::invalid_argument&)
    {
        return R"("invalid_argument")";
    }
}

void combo_setup(T& value, std::string_view arg);

// Reads the JSON object, or builds the named setup, then prints the plain and the validated write.
int outcomes(std::string_view arg)
{
    auto value = T();
    if (arg.starts_with('{'))
    {
        try
        {
            value = yyjson::read<T>(arg);
        }
        catch (const yyjson::bad_cast&)
        {
            return 11;
        }
    }
    else
        combo_setup(value, arg.substr(1, arg.size() - 2));
    std::cout << "[" << written([&] { return std::string(yyjson::write(value)); }) << ","
              << written([&] { return std::string(yyjson::write(value, yyjson::with_validation)); }) << "]";
    return 0;
}
#endif

template <typename F>
std::string text(const F& f)
{
    if constexpr (requires { f.has_value(); })
        return f.value_or("?");
    else
        return f;
}

template <typename C>
constexpr bool has_extra = requires(C c) { c.extra; };

template <typename F>
using member_t = typename std::remove_cvref_t<F>::value_type;

// A field of the read model has the type V, and the same field of the write model has std::optional<V>.
template <bool Read, typename F, typename V>
constexpr bool held = std::is_same_v<F, std::conditional_t<Read, V, std::optional<V>>>;

int main(int argc, char** argv)
{
    if (argc != 3) return 1;
    const auto op = std::string_view(argv[1]);
    const auto arg = std::string_view(argv[2]);
    if (op == "schema-read")
    {
        std::cout << yyjson::json_schema<T>().write();
        return 0;
    }
    if (op == "schema-write")
    {
#ifdef LEGACY
        std::cout << yyjson::json_schema<T>({.direction = yyjson::schema_direction::write}).write();
#else
        std::cout << yyjson::json_schema<T>(yyjson::write_direction).write();
#endif
        return 0;
    }
    auto write = [](const T& value) {
#ifdef LEGACY
        std::cout << yyjson::write(value);
#else
        std::cout << yyjson::write(value, yyjson::with_validation);
#endif
    };
    if (op == "roundtrip")
    {
        // A failed setup read must not count as a write rejection.
        std::optional<T> value;
        try
        {
            value.emplace(yyjson::read<T>(arg));
#ifdef WIDE_DISCRIMINATOR
            using yyjson::reader::detail::direct_reader;
            const char* first;
            const char* last;
            const auto flag = yyjson::ReadFlag::NoFlag;
            const auto root = direct_reader::find_root(arg, flag, first, last);
            const auto obj = yyjson::read(arg);
            const auto expected = (*obj.as_object())["tag"].as_string() == "A" ? 0u : 1u;
            if (value->index() != expected || direct_reader(root, first, last, flag).read_root<T>().index() != expected)
                return 1;
            yyjson::validate(*value);
#endif
        }
#ifdef WIDE_DISCRIMINATOR
        catch (const yyjson::reader::detail::direct_read_unsupported&)
        {
            return 1;
        }
#endif
        catch (const yyjson::bad_cast&)
        {
            return 11;
        }
        try
        {
            write(*value);
        }
        catch (const yyjson::bad_cast&)
        {
            return 10;
        }
        return 0;
    }
    try
    {
        if (op == "read")
            (void)yyjson::read<T>(arg);
        else if (op == "strict")
            (void)yyjson::read<T>(arg, yyjson::strict);
        else if (op == "cast")
            (void)yyjson::read(arg).cast<T>();
#if defined(LIMIT) || defined(REF_DEFAULT) || defined(REF_ABSENT) || defined(REF_NULLABLE)
        else if (op == "field")
            std::cout << yyjson::write(yyjson::read<T>(arg).limit);
#endif
#if defined(CONTAINER_DEFAULTS) || defined(DRAFT7_CONTAINER_DEFAULTS) || defined(OPENAPI30_CONTAINER_DEFAULTS)
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
#ifdef CONTAINER_DEFAULTS
            const auto& last = v.tree;
#else
            const auto& last = v.lists;
#endif
            std::cout << yyjson::write(std::tuple{v.tags, v.limits, v.boxes, v.maybe, v.nothing, v.maybe_map,
                                                  v.no_map, v.few, v.few_empty, v.few_null, v.labels, last});
        }
#endif
#ifdef NAMED_CONTAINER_DEFAULTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.maybe_map, v.no_map});
        }
#endif
#if defined(DRAFT7_NAMED_CONTAINER_DEFAULTS) || defined(OPENAPI30_NAMED_CONTAINER_DEFAULTS)
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.maybe, v.none, v.maybe_map, v.no_map});
        }
#endif
#ifdef ARRAY_DEFAULT
        else if (op == "field")
            std::cout << yyjson::write(yyjson::read<T>(arg).plain.value().at(0).c);
#endif
#ifdef SCALAR_ARRAY_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            yyjson::validate(v);
            const auto fields = [](const T& t) { return yyjson::write(std::tuple{t.tags, t.control}); };
            const auto old = [] {
                T t{};
                t.tags = std::vector<std::string>{"old"};
                t.control = "old";
                return t;
            };
            auto merged = old(), reset = old(), nulled = old(), replaced = old();
            yyjson::merge_into("{}", merged);
            yyjson::read_into("{}", reset);
            yyjson::merge_into(R"({"tags":null,"control":null})", nulled);
            yyjson::merge_into(R"({"tags":["new"]})", replaced);
            const std::string mixed = R"({"bad":[9007199254740993,9007199254740993.0]})";
            const auto rounded = yyjson::read<T>(mixed).bad;
            if (rounded != yyjson::read<T>(mixed, yyjson::strict).bad || rounded != yyjson::read(mixed).cast<T>().bad)
                return 1;
            std::cout << '[' << fields(v) << ',' << yyjson::write(v.bad) << ',' << yyjson::write(v) << ','
                      << yyjson::write(v, yyjson::emit_defaults) << ',' << yyjson::write(v, yyjson::with_validation)
                      << ',' << fields(merged) << ',' << fields(reset) << ',' << fields(nulled) << ','
                      << fields(replaced) << ',' << yyjson::write(rounded) << ']';
        }
#endif
#ifdef SCALAR_ARRAY_LITERALS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tie(v.many, v.wide, v.escaped, v.flags, v.maybe, v.numeric, v.kind));
        }
#endif
#ifdef STRING_DEFAULTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.brief, v.ip, v.word, v.fit, v.none, v.edge, v.wide});
        }
#endif
#ifdef CONST_JSON_SCHEMA
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.mode, v.bad});
        }
#endif
#ifdef NUMBER_CONST
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.d, v.lo, v.real, v.bad});
        }
#endif
#if defined(DRAFT7_STRINGS) || defined(DRAFT7_PATTERNS)
        else if (op == "field")
            std::cout << yyjson::write(yyjson::read<T>(arg).code);
#endif
#ifdef STRING_PATTERN_DEFAULTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.fit, v.miss, v.both, v.ip, v.near, v.none});
        }
#endif
#ifdef STRING_NO_PATTERN
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.miss, v.fit});
        }
#endif
#if defined(NUMBERS) || defined(DRAFT7_NUMBERS)
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.price, v.ratio, v.far});
        }
#endif
#ifdef LONG_TEXTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.fill, v.k});
        }
#endif
#ifdef LONG_NUL_TEXTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.fill, v.wide});
        }
#endif
#ifdef NULLABLE_UNION
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.s, v.d, v.box, v.map});
        }
#endif
#ifdef KIND_UNION
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            const auto index = [](const auto& f) { return f ? static_cast<std::int64_t>(f->index()) : -1; };
            std::optional<bool> k;
            if (v.c && !v.c->empty() && v.c->front().index() == 1) k = std::get<1>(v.c->front()).k;
            std::cout << yyjson::write(std::tuple{static_cast<std::int64_t>(v.a.index()), index(v.b), index(v.p), k});
        }
#endif
#ifdef ALT_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(
                std::tuple{v.a, v.s, v.c, v.n, v.z, v.r, v.nest, v.own, v.t, v.e, v.nu, v.big});
        }
#endif
#ifdef ALT_DEFAULT_NO_PATTERN
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.p});
        }
#endif
#ifdef DRAFT7_ALT_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.a, v.b, v.c, v.u, v.e, v.s});
        }
#endif
#ifdef OPENAPI31_ALT_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.k, v.o, v.w, v.f, v.g, v.q, v.l});
        }
#endif
#ifdef OPENAPI30_ALT_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.v, v.w, v.y});
        }
#endif
#ifdef NULLABLE_STRUCT_DEFAULT
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.a, v.b, v.c});
        }
#endif
#ifdef DRAFT7_ROOT_REF
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.name, v.size});
        }
#endif
#if defined(OBJECT_REF) || defined(TSD) || defined(TYPEWIZ)
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
#if defined(OBJECT_REF)
            std::cout << yyjson::write(std::tuple{v.may.has_value(), v.may ? text(v.may->tag) : "-", text(v.must.tag)});
#elif defined(TSD)
            std::cout << yyjson::write(v.installed);
#else
            std::cout << yyjson::write(std::tuple{v.instrument.has_value(),
                                                  v.instrument && v.instrument->instrumentImplicitThis == true});
#endif
        }
#endif
#if defined(ANY) || defined(ANY_DRAFT7) || defined(ANY_OPENAPI30) || defined(ANY_OPENAPI31)
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            const auto all = std::string(yyjson::write(v));
#if defined(ANY)
            static_assert(std::is_same_v<decltype(T::need), yyjson::value>);
            static_assert(std::is_same_v<decltype(T::any), std::optional<yyjson::value> >);
            static_assert(std::is_same_v<decltype(T::lost), std::optional<yyjson::value> >);
            static_assert(std::is_same_v<member_t<decltype(T::list)>, std::vector<yyjson::value> >);
            static_assert(std::is_same_v<member_t<decltype(T::trues)>, std::vector<yyjson::value> >);
            std::cout << yyjson::write(
                std::tuple{std::is_same_v<decltype(T::none), yyjson::value>, v.none, v.big, v.low, v.doc, all});
#elif defined(ANY_DRAFT7)
            static_assert(std::is_same_v<decltype(T::a), yyjson::value>);
            static_assert(std::is_same_v<member_t<decltype(T::list)>, std::vector<yyjson::value> >);
            std::cout << yyjson::write(std::tuple{std::is_same_v<decltype(T::d), yyjson::value>, v.d, all});
#elif defined(ANY_OPENAPI30)
            static_assert(std::is_same_v<decltype(T::a), yyjson::value>);
            std::cout << yyjson::write(std::tuple{std::is_same_v<decltype(T::n), yyjson::value>, v.n, all});
#else
            std::cout << yyjson::write(std::tuple{v.d, all});
#endif
        }
#endif
#ifdef PATTERN_OBJECTS
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            const auto& open = v.open.value();
            std::cout << yyjson::write(std::tuple{open.pattern1, open.pattern2, open.extra});
        }
#endif
#ifdef COMBO_OUTCOMES
        else if (op == "field")
            return outcomes(arg);
#endif
#ifdef PATTERN_OBJECT_ORDER
        else if (op == "field")
        {
            const auto v = yyjson::read<T>(arg);
            std::cout << yyjson::write(std::tuple{v.pattern1, v.pattern2});
        }
#endif
        else if (op == "write")
        {
            auto value = T();
#if defined(STRING_GROUP)
            if (!arg.empty()) value.text = std::string(arg);
#elif defined(GROUP_PRESENCE)
            if (arg == "a") value.a.emplace(std::string("v"));
            if (arg == "both" || arg == "null") value.a.emplace();
            if (arg == "both")
            {
                value.b = false;
                value.unit = "kg";
            }
#elif defined(SCALAR_ARRAY_DEFAULT)
            if (arg == "same") value.tags = std::vector<std::string>{"a", "b"};
            if (arg == "reversed") value.tags = std::vector<std::string>{"b", "a"};
            if (arg == "bad-pattern") value.tags = std::vector<std::string>{".js"};
            if (arg == "duplicate") value.bad = std::vector<std::int64_t>{1, 1};
#elif defined(LIMIT) || defined(REQUIRED_LIMIT)
            if (arg == "negative")
                value.limit = -1;
            else if (arg == "three")
                value.limit = 3;
            else if (!arg.empty())
                return 1;
#elif defined(REF_DEFAULT) || defined(REF_ABSENT) || defined(REF_UNION) || defined(REF_NULLABLE)
#ifdef REF_UNION
            auto& field = std::get<0>(value).limit;
#else
            auto& field = value.limit;
#endif
            if (arg == "negative") field = acceptance::Limit{-1};
            if (arg == "three") field = acceptance::Limit{3};
#ifdef REF_NULLABLE
            if (arg == "null") field = acceptance::Limit{};
#endif
#elif defined(PRESENCE) || defined(NESTED)
#ifdef NESTED
            auto& fields = value.inner;
#else
            auto& fields = value;
#endif
            fields.n = 5;
            if (arg == "null")
                fields.patch.emplace();
            else if (arg == "value")
                fields.patch.emplace(2);
            else if (arg == "zero")
                fields.quota = 0;
            else if (!arg.empty())
                return 1;
#elif defined(TAG_UNION)
            auto& base = value.emplace<0>();
            base.tag = arg == "overlap" ? "base" : "sub";
            base.n = arg == "overlap" ? 1 : -1;
#elif defined(WIDE_DISCRIMINATOR)
            if (arg == "B")
                value.emplace<1>().tag = "B";
            else
                std::get<0>(value).tag = arg;
#elif defined(ROLE)
            if (arg == "id") value.id = 8;
#elif defined(DIALECT_BOUNDS)
            value.n = arg == "low" ? -2 : arg == "high" ? 2 : 0;
            if (arg == "null") value.mode.emplace();
            if (arg == "on") value.mode.emplace("on");
#elif defined(NULL_ONLY)
            if (arg == "null") value.nothing.emplace(nullptr);
#elif defined(SCALAR_REF)
            value.mode.value = arg;
#elif defined(UNION_DEFAULT)
            if (arg == "false") std::get<0>(value).a = false;
#elif defined(NESTED_UNION_DEFAULT)
            if (arg == "false") std::get<0>(value).child.a = false;
#elif defined(RECURSIVE)
            if (arg == "child") value.next.emplace()->class_2 = true;
#elif defined(D7_REC_PROPERTY)
            static_assert(std::is_same_v<decltype(T::next), std::optional<yyjson::indirect<T>>>);
            if (arg == "tree") value.next.emplace()->next.emplace()->ok = true;
#elif defined(D7_REC_ARRAY)
            static_assert(std::is_same_v<decltype(T::next), std::vector<yyjson::indirect<T>>>);
            if (arg == "tree") value.next.emplace_back()->next.emplace_back()->ok = true;
#elif defined(D7_REC_MAP)
            static_assert(std::is_same_v<decltype(T::next), ACCEPTANCE_MAP<std::string, yyjson::indirect<T>>>);
            if (arg == "tree") value.next["k"]->next["k"]->ok = true;
#elif defined(D7_REC_EXTRA)
            using Children = ACCEPTANCE_MAP<std::string, yyjson::indirect<T>>;
            static_assert(std::is_same_v<decltype(T::pattern1), Children>);
            static_assert(std::is_same_v<decltype(T::extra), Children>);
            if (arg == "tree") value.pattern1["x"]->extra["k"]->ok = true;
#elif defined(BOUND)
            value.n = arg == "bound" ? 9007199254740993LL : 9007199254740992LL;
#elif defined(OPEN_OBJECT)
            value.extra = false;
#elif defined(ERC721)
            if (arg == "name") value.name = "asset";
            if (arg == "extra") value.extra.emplace("extra", 1);
            if (arg == "collision")
            {
                value.extra.emplace("name", 12);
                try
                {
                    write(value);
                }
                catch (const std::invalid_argument&)
                {
                    return 10;
                }
                return 0;
            }
#elif defined(ENTRYPOINT)
            if (!arg.empty()) value.entrypoint = arg;
#elif defined(TEXTURES)
            if (arg == "one") value.textures = {"oak"};
            if (arg == "three") value.textures = {"oak", "oak", "pine"};
#elif defined(GLOBS)
            if (arg == "empty") value.excludeFiles.emplace();
            if (arg == "hide") value.gitignore = "hide";
#elif defined(ADDRESS)
            value.ip = arg == "valid" ? "192.0.2.1" : "bad";
#elif defined(UNION_ASSIGN)
            if (arg == "overlap")
                value.emplace<1>().n = 1;
            else if (arg == "unique")
                value.emplace<0>().n = -1;
            else
                return 1;
#elif defined(ONEOF_WIDE)
            auto& open = value.emplace<1>();
            if (arg == "big")
                open.extra.emplace("n", std::uint64_t{1} << 63);
            else if (arg == "small")
                open.extra.emplace("n", 1);
            else if (arg == "text")
                open.s = "x";
            else
                return 1;
#elif defined(ONEOF_SEPARATED)
            auto& dog = value.emplace<1>();
            dog.kind = "dog";
            if (arg == "big") dog.extra.emplace("n", std::uint64_t{1} << 63);
#elif defined(DEPENDENT)
            if (arg == "missing" || arg == "both") value.enabled = false;
            if (arg == "both") value.x_y = 3;
#elif defined(OBJECT_INLINE)
            using Child = decltype(T::child);
            static_assert(!std::is_same_v<Child, member_t<decltype(T::other)>>);
            static_assert(!std::is_same_v<decltype(Child::grand), member_t<decltype(T::child_grand)>>);
            static_assert(std::is_same_v<decltype(decltype(Child::grand)::s), std::string>);
            if (arg == "n") value.child.n = 1;
            if (arg == "extra")
            {
                value.child.grand.s = "a";
                value.child.grand.extra.emplace("x", yyjson::value{1, yyjson::object{{"y", nullptr}}});
                value.extra.emplace("z", yyjson::object{{"k", yyjson::array{nullptr}}});
            }
#elif defined(OBJECT_REF)
            using Box = decltype(T::must);
            static_assert(std::is_same_v<Box, acceptance::Box>);
            static_assert(std::is_same_v<Box, member_t<decltype(T::may)>>);
            static_assert(std::is_same_v<Box, member_t<decltype(T::enc)>>);
            static_assert(std::is_same_v<Box, decltype(member_t<decltype(T::left)>::box)>);
            static_assert(std::is_same_v<Box, member_t<decltype(member_t<decltype(T::right)>::box)>>);
            if (!arg.empty()) value.must.size = 1;
            if (arg == "may") value.may.emplace().size = 2;
            if (arg == "tag") value.must.tag = "t";
            if (arg == "left") value.left.emplace().box.size = 3;
#elif defined(DRAFT7_ROOT_REF)
            static_assert(std::is_same_v<T, acceptance::Target>);
            if (arg == "size") value.size = 4;
            if (arg == "default") value.size = 3;
#elif defined(OBJECT_EXTERNAL)
            static_assert(!std::is_same_v<decltype(T::pa), member_t<decltype(T::pb)>>);
            static_assert(std::is_same_v<decltype(T::t1), decltype(T::t2)>);
            static_assert(std::is_same_v<decltype(decltype(T::pa)::x), std::string>);
            static_assert(std::is_same_v<decltype(member_t<decltype(T::pb)>::x), std::int64_t>);
            if (arg == "b") value.pb.emplace().x = 5;
            if (arg == "y") value.pa.y = true;
            if (arg == "thing") value.t2.emplace().z = "a";
#elif defined(DEFS7)
            using A = member_t<decltype(T::a)>;
            using B = member_t<decltype(T::b)>;
            static_assert(!std::is_same_v<A, B>);
            static_assert(std::is_same_v<A, member_t<decltype(T::d)>>);
            static_assert(std::is_same_v<B, member_t<decltype(T::c)>>);
            static_assert(std::is_same_v<decltype(A::x), std::int64_t>);
            static_assert(std::is_same_v<decltype(B::y), std::string>);
            static_assert(std::is_same_v<member_t<decltype(T::n1)>, std::int64_t>);
            static_assert(std::is_same_v<member_t<decltype(T::n2)>, std::string>);
            if (arg == "full")
            {
                value.a.emplace().x = 1;
                value.b.emplace().y = "s";
                value.c.emplace().y = "t";
                value.d.emplace().x = 2;
                value.n1 = 0;
                value.n2 = "u";
            }
            if (arg == "n1-low") value.n1 = -1;
#elif defined(TRIM)
            static_assert(std::is_same_v<decltype(decltype(T::description)::translate), std::string>);
            if (arg == "color") value.description.color = "red";
#elif defined(SOLUTION)
            if (arg == "empty") value.solution.emplace();
            if (arg == "projects") value.solution.emplace().projects = std::vector<std::string>{"a"};
#elif defined(TSD)
            if (arg == "empty") value.installed.emplace();
            if (arg == "installed")
                value.installed.emplace().emplace("node/node.d.ts", yyjson::object{{"commit", "x"}});
#elif defined(TYPEWIZ)
            if (arg == "common") value.common.emplace();
            if (arg == "instrument") value.instrument.emplace().instrumentImplicitThis = false;
#elif defined(COFFEELINT)
#define SAME_BASE(m) static_assert(std::is_same_v<member_t<decltype(T::m)>, acceptance::base>);
            SAME_BASE(arrow_spacing) SAME_BASE(braces_spacing) SAME_BASE(camel_case_classes)
            SAME_BASE(coffeescript_error) SAME_BASE(colon_assignment_spacing) SAME_BASE(cyclomatic_complexity)
            SAME_BASE(duplicate_key) SAME_BASE(empty_constructor_needs_parens) SAME_BASE(ensure_comprehensions)
            SAME_BASE(eol_last) SAME_BASE(indentation) SAME_BASE(line_endings) SAME_BASE(max_line_length)
            SAME_BASE(missing_fat_arrows) SAME_BASE(newlines_after_classes) SAME_BASE(no_backticks)
            SAME_BASE(no_debugger) SAME_BASE(no_empty_functions) SAME_BASE(no_empty_param_list)
            SAME_BASE(no_implicit_braces) SAME_BASE(no_implicit_parens) SAME_BASE(no_interpolation_in_single_quotes)
            SAME_BASE(no_nested_string_interpolation) SAME_BASE(no_plusplus) SAME_BASE(no_private_function_fat_arrows)
            SAME_BASE(no_stand_alone_at) SAME_BASE(no_tabs) SAME_BASE(no_this) SAME_BASE(no_throwing_strings)
            SAME_BASE(no_trailing_semicolons) SAME_BASE(no_trailing_whitespace) SAME_BASE(no_unnecessary_double_quotes)
            SAME_BASE(no_unnecessary_fat_arrows) SAME_BASE(non_empty_constructor_needs_parens)
            SAME_BASE(prefer_english_operator) SAME_BASE(space_operators) SAME_BASE(spacing_after_comma)
            SAME_BASE(transform_messes_up_line_numbers)
            if (!arg.empty()) value.no_tabs.emplace().level = arg == "bad" ? "bad" : "warn";
#elif defined(IMPLICIT_ITEMS)
            static_assert(std::is_same_v<decltype(T::x), std::vector<yyjson::value>>);
            if (arg == "mixed") value.x = {nullptr, false, "s", 2, yyjson::array{}, yyjson::object{{"x", 1}}};
            if (arg == "long")
                for (int i = 0; i < 8; ++i) value.x.emplace_back(i);
            if (arg == "numbers") value.x = {1, 1.0};
            if (arg == "boolean") value.x = {1, true};
            if (arg == "objects") value.x = {yyjson::object{{"a", 1}}, yyjson::object{{"a", 1}}};
#elif defined(IMPLICIT_ITEMS_ONEOF)
            auto& x = value.emplace<1>().x;
            if (arg == "integer") x.emplace_back(1);
            if (arg == "string") x.emplace_back("s");
            if (arg == "big") x.emplace_back(std::uint64_t{1} << 63);
#elif defined(ARRAY_SCALARS)
            static_assert(std::is_same_v<decltype(T::counts), std::vector<std::int64_t>>);
            if (arg == "three") value.counts = {3};
            if (arg == "negative") value.counts = {-1};
            if (!arg.empty() && arg != "three" && arg != "negative") value.counts = {1};
            if (arg == "c") value.tags.emplace(std::vector<std::string>{"c"});
            if (arg == "null") value.tags.emplace();
            if (arg == "empty") value.tags.emplace(std::vector<std::string>{});
#elif defined(ARRAY_OBJECTS)
            static_assert(std::is_same_v<decltype(T::children), std::vector<yyjson::indirect<acceptance::Root>>>);
            static_assert(std::is_same_v<member_t<decltype(T::leaves)>, std::vector<acceptance::Leaf>>);
            static_assert(std::is_same_v<member_t<decltype(T::rows)>, std::vector<acceptance::Root_rows_item>>);
            if (arg == "tree") value.children.emplace_back()->children.emplace_back();
            if (arg == "row" || arg == "bad-row") value.rows.emplace().emplace_back().id = arg == "row" ? 1 : 10;
            if (arg == "leaf" || arg == "bad-leaf") value.leaves.emplace().emplace_back().n = arg == "leaf" ? 3 : 10;
#elif defined(ARRAY_NESTED)
            static_assert(std::is_same_v<decltype(T::grid), std::vector<std::vector<std::int64_t>>>);
            if (arg == "pair") value.grid = {{1, 2}};
            if (arg == "three") value.grid = {{1, 2, 3}};
            if (arg == "ten") value.grid = {{10}};
#elif defined(UNIQUE_SCALARS)
            static_assert(std::is_same_v<decltype(T::ints), std::vector<std::int64_t>>);
            static_assert(std::is_same_v<member_t<decltype(T::reals)>, std::vector<double>>);
            value.ints = {1};
            if (arg == "ints") value.ints = {1, 1};
            if (arg == "reals") value.reals = std::vector<double>{0.0, -0.0};
            if (arg == "names") value.names = std::vector<std::string>{"a", "a"};
            if (arg == "loose") value.loose = std::vector<std::string>{"a", "a"};
            if (arg == "pair")
            {
                value.ints = {1, 2};
                value.names = std::vector<std::string>{"a", "b"};
            }
#elif defined(UNIQUE_OBJECTS)
            static_assert(std::is_same_v<member_t<decltype(T::boxes)>, std::vector<acceptance::Root_boxes_item>>);
            static_assert(std::is_same_v<member_t<decltype(T::open)>, std::vector<acceptance::Root_open_item>>);
            static_assert(std::is_same_v<member_t<decltype(T::values)>, std::vector<yyjson::value>>);
            if (arg == "boxes") value.boxes.emplace(2).back().a = false;
            if (arg == "boxes-dup") value.boxes.emplace(2, acceptance::Root_boxes_item{.a = true});
            // Both numbers are written as 1000000000000000100, so the written array holds a duplicate.
            if (arg == "near")
                value.values = std::vector{yyjson::value(yyjson::read("1000000000000000100")),
                                           yyjson::value(yyjson::read("1000000000000000128.0"))};
            if (arg == "values")
                value.values = std::vector{yyjson::value(yyjson::read("1")), yyjson::value(yyjson::read("true"))};
#elif defined(UNIQUE_NESTED)
            using Ints = std::vector<std::int64_t>;
            static_assert(std::is_same_v<member_t<decltype(T::grid)>, std::vector<Ints>>);
            static_assert(std::is_same_v<member_t<decltype(T::maybe)>, yyjson::nullable<Ints>>);
            static_assert(std::is_same_v<member_t<decltype(T::nulls)>, std::vector<yyjson::nullable<std::int64_t>>>);
            if (arg == "grid") value.grid = std::vector<Ints>{{1, 2}, {2, 1}};
            if (arg == "grid-dup") value.grid = std::vector<Ints>{{1}, {1}};
            if (arg == "inner-dup") value.grid = std::vector<Ints>{{1, 1}};
            if (arg == "map-dup") value.map.emplace()["a"] = {"x", "x"};
            if (arg == "nulls-dup") value.nulls.emplace(2);
#elif defined(UNIQUE_OPENAPI)
            using List = std::vector<yyjson::nullable<std::int64_t>>;
            static_assert(std::is_same_v<member_t<decltype(T::tags)>, acceptance::Tags>);
            static_assert(std::is_same_v<decltype(acceptance::Tags::value), std::vector<std::string>>);
            static_assert(std::is_same_v<member_t<decltype(T::list)>, yyjson::nullable<List>>);
            if (arg == "tags") value.tags.emplace().value = {"a", "b"};
            if (arg == "tags-dup") value.tags.emplace().value = {"a", "a"};
            if (arg == "list-dup") value.list = yyjson::nullable<List>(List{2, 2});
#elif defined(UNIQUE_DRAFT7)
            static_assert(std::is_same_v<member_t<decltype(T::tags)>, std::vector<std::string>>);
            static_assert(std::is_same_v<member_t<decltype(T::boxes)>, std::vector<acceptance::Box>>);
            if (arg == "tags-dup") value.tags = std::vector<std::string>{"a", "a"};
            if (arg == "boxes") value.boxes.emplace(2).back().a = false;
            if (arg == "boxes-dup") value.boxes.emplace(2, acceptance::Box{.a = true});
#elif defined(COUNT_JSON_SCHEMA)
            using Strings = ACCEPTANCE_MAP<std::string, std::string>;
            using Digits = ACCEPTANCE_MAP<std::string, std::int64_t>;
            // Both models keep the presence of an optional field of a struct with minProperties.
            static_assert(std::is_same_v<decltype(T::flag), std::optional<bool>>);
            static_assert(std::is_same_v<decltype(acceptance::Root_box::a), std::optional<bool>>);
            static_assert(std::is_same_v<member_t<decltype(T::tags)>, Strings>);
            static_assert(std::is_same_v<member_t<decltype(T::maybe)>, yyjson::nullable<Digits>>);
            static_assert(std::is_same_v<member_t<decltype(T::rows)>, std::vector<Digits>>);
            if (arg == "flag" || arg == "six") value.flag = true;
            if (arg == "box-empty") value.box.emplace();
            if (arg == "box" || arg == "six") value.box.emplace().a = false;
            if (arg == "box-both") value.box.emplace(acceptance::Root_box{.a = true, .b = "x"});
            if (arg == "open" || arg == "open-one") value.open.emplace().k = "x";
            if (arg == "open") value.open->extra["z"] = yyjson::value(yyjson::read("1"));
            if (arg == "tags" || arg == "six") value.tags.emplace()["a"] = "x";
            if (arg == "tags-many") value.tags = Strings{{"a", "x"}, {"b", "y"}, {"c", "z"}};
            if (arg == "maybe-null" || arg == "six") value.maybe.emplace();
            if (arg == "maybe-empty") value.maybe = yyjson::nullable<Digits>(Digits{});
            if (arg == "row") value.rows.emplace().push_back(Digits{{"a", 1}, {"b", 2}});
            if (arg == "six") value.rows.emplace();
            if (arg == "nest") value.nest.emplace().extra["q"];
            if (arg == "zero") value.zero.emplace()["a"] = "x";
            if (arg == "six") value.zero.emplace();
            if (arg == "choice") value.choice.emplace().emplace<1>();
#elif defined(DRAFT7_COUNT)
            using Digits = ACCEPTANCE_MAP<std::string, std::int64_t>;
            static_assert(std::is_same_v<member_t<decltype(T::box)>, acceptance::Box>);
            static_assert(std::is_same_v<member_t<decltype(T::loose)>, acceptance::Box>);
            static_assert(std::is_same_v<decltype(acceptance::Root_single::n), std::optional<std::int64_t>>);
            if (arg == "box") value.box.emplace().k = "x";
            if (arg == "box-empty") value.box.emplace();
            if (arg == "single-empty") value.single.emplace();
            if (arg == "counts") value.counts = Digits{{"a", 1}, {"b", 2}};
            if (arg == "need") value.need.emplace();
            if (arg == "row") value.rows.emplace().emplace_back();
#elif defined(COUNT_OPENAPI)
            using Strings = ACCEPTANCE_MAP<std::string, std::string>;
            static_assert(std::is_same_v<member_t<decltype(T::labels)>, yyjson::nullable<Strings>>);
            static_assert(std::is_same_v<member_t<decltype(T::box)>, acceptance::Box>);
            if (arg == "labels-null") value.labels.emplace();
            if (arg == "labels-empty") value.labels = yyjson::nullable<Strings>(Strings{});
            if (arg == "box-empty") value.box.emplace();
#elif defined(INFERRED_ENUM)
            static_assert(std::is_same_v<decltype(T::mode), std::string>);
            value.mode = arg == "bad" ? "other" : "on";
            if (arg == "bad-tag") value.tags = std::vector<std::string>{"other"};
            if (arg == "bad-label") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"x", "other"}};
#elif defined(INFERRED_CONST)
            static_assert(std::is_same_v<decltype(T::n), std::int64_t>);
            static_assert(std::is_same_v<decltype(T::flag), bool>);
            value.n = arg == "near" ? 9007199254740992 : 9007199254740993;
            value.flag = arg == "flag";
            value.version = arg == "version" ? "v2" : "v1";
            if (arg == "null") value.x.emplace();
#elif defined(CONST_JSON_SCHEMA)
            static_assert(std::is_same_v<decltype(T::kind), std::string>);
            static_assert(std::is_same_v<member_t<decltype(T::maybe)>, yyjson::nullable<std::string> >);
            static_assert(std::is_same_v<member_t<decltype(T::either)>, yyjson::nullable<std::string> >);
            if (!arg.empty()) value.kind = "box";
            if (arg == "kind-bad") value.kind = "boxx";
            if (arg == "mode") value.mode = "on";
            if (arg == "bad") value.bad = "off";
            if (arg == "maybe") value.maybe.emplace("x");
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "either-null") value.either.emplace();
            if (arg == "either-y") value.either.emplace("y");
            if (arg == "blank-x") value.blank = "x";
            if (arg == "tag-b") value.tags = std::vector<std::string>{"b"};
            if (arg == "label-w") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"p", "w"}};
            if (arg == "pair") value.pair = "\u65e5\u672c";
            if (arg == "edge-null") value.edge.emplace();
            if (arg == "edge") value.edge.emplace("abc");
            if (arg == "box-bad") value.box.emplace().kind = "bo";
#elif defined(CONST_NULL_TAGS)
            auto& dog = value.emplace<1>();
            if (arg == "big") dog.kind = yyjson::nullable<std::string>("dog");
            dog.extra.emplace("n", std::uint64_t{1} << 63);
#elif defined(NUMBER_CONST)
            using Pick = yyjson::any_of_variant<yyjson::alt<std::int64_t, yyjson::enum_(1, 2)>,
                                                yyjson::alt<std::string, yyjson::const_("x")>>;
            static_assert(std::is_same_v<decltype(T::n), std::int64_t>);
            static_assert(std::is_same_v<member_t<decltype(T::f)>, bool>);
            static_assert(std::is_same_v<member_t<decltype(T::r)>, double>);
            static_assert(std::is_same_v<member_t<decltype(T::maybe)>, yyjson::nullable<std::int64_t>>);
            static_assert(std::is_same_v<member_t<decltype(T::either)>, yyjson::nullable<std::int64_t>>);
            static_assert(std::is_same_v<member_t<decltype(T::pick)>, Pick>);
            if (!arg.empty()) value.n = 2;
            if (arg == "n-bad") value.n = 3;
            if (arg == "e-low") value.e = std::numeric_limits<std::int64_t>::min();
            if (arg == "e-bad") value.e = 3;
            if (arg == "f" || arg == "f-false") value.f = arg == "f";
            if (arg == "r") value.r = 2.5;
            if (arg == "r-bad") value.r = 2.6;
            if (arg == "w-big") value.w = 1e20;
            if (arg == "w-bad") value.w = 1;
            if (arg == "lo-1") value.lo = 1;
            if (arg == "bad") value.bad = 4;
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "either-null") value.either.emplace();
            if (arg == "tag-3") value.tags = std::vector<std::int64_t>{3};
            if (arg == "label-true") value.labels = ACCEPTANCE_MAP<std::string, bool>{{"a", true}};
            if (arg == "pick-3") value.pick.emplace().emplace<0>(3);
            if (arg == "pick-1") value.pick.emplace().emplace<0>(1);
#elif defined(NUMBER_CONST_TAGS)
            auto& dog = value.emplace<1>();
            dog.kind = arg == "one-big" ? 1 : 2;
            dog.extra.emplace("n", std::uint64_t{1} << 63);
#elif defined(NUMBER_VALUES)
            if (arg == "dog")
                value.emplace<1>().kind = 2.5;
            else
                value.emplace<2>().n = arg == "fish" ? 5.0 : 1e19;
#elif defined(DRAFT7_NUMBER_CONST)
            static_assert(std::is_same_v<member_t<decltype(T::n)>, std::int64_t>);
            if (arg == "n") value.n = 2;
            if (arg == "n-bad") value.n = 3;
#elif defined(OPENAPI_NUMBER_ENUM)
            static_assert(std::is_same_v<member_t<decltype(T::lvl)>, yyjson::nullable<std::int64_t>>);
            static_assert(std::is_same_v<member_t<decltype(T::one)>, yyjson::nullable<std::int64_t>>);
            if (arg == "lvl-null") value.lvl.emplace();
            if (arg == "one-null") value.one.emplace();
#elif defined(DRAFT7_CONST)
            static_assert(std::is_same_v<member_t<decltype(T::kind)>, std::string>);
            if (arg == "kind") value.kind = "box";
            if (arg == "kind-bad") value.kind = "bo";
            if (arg == "loose") value.loose = "a";
#elif defined(OPENAPI_CONST)
            if (!arg.empty()) value.kind = acceptance::Kind{"box"};
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "either-null") value.either.emplace();
#elif defined(CONST_UNION)
            static_assert(std::is_same_v<decltype(T::mode), std::string>);
            if (!arg.empty()) value.mode = "a";
            if (arg == "mode-c") value.mode = "c";
            if (arg == "level-trace") value.level = "trace";
            if (arg == "level-debug") value.level = "debug";
            if (arg == "typed-y") value.typed = "y";
            if (arg == "tag-r") value.tags = std::vector<std::string>{"r"};
            if (arg == "label-w") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"k", "w"}};
            if (arg == "maybe-x") value.maybe.emplace("x");
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "pick-z") value.pick.emplace().template emplace<1>("z");
            if (arg == "pick-x") value.pick.emplace().template emplace<1>("x");
#elif defined(DRAFT7_CONST_UNION)
            if (arg == "a") value.a = "lo";
            if (arg == "a-bad") value.a = "mid";
            if (arg == "list-bad") value.list = std::vector<std::string>{"x"};
#elif defined(OPENAPI_CONST_UNION)
            if (!arg.empty()) value.level = acceptance::Level{"hi"};
            if (arg == "level-bad") value.level = acceptance::Level{"x"};
#elif defined(TAGGED_UNION) || defined(LIBRARY_TAG)
            if (arg == "square")
            {
                auto& s = value.shape.template emplace<1>();
                s.kind = "square";
                s.side = 2;
            }
            else
            {
                auto& c = value.shape.template emplace<0>();
                c.kind = arg == "bad-tag" ? "square" : "circle";
                c.r = arg == "bad-body" ? -2147483649LL : 1;
            }
#elif defined(KIND_UNION)
            using A = yyjson::any_of_variant<yyjson::alt<std::string, yyjson::min_length(1)>,
                                             yyjson::alt<std::int64_t, yyjson::minimum(0), yyjson::maximum(9)>>;
            using B = yyjson::one_of_variant<
                bool, yyjson::alt<std::vector<std::string>, yyjson::items(yyjson::max_length(1))>, std::nullptr_t>;
            using C = yyjson::one_of_variant<std::string, acceptance::Root_c_item_1>;
            using M = yyjson::one_of_variant<yyjson::alt<double, yyjson::maximum(5)>,
                                             yyjson::alt<std::string, yyjson::enum_("x", "y")>>;
            static_assert(std::is_same_v<decltype(T::a), A>);
            static_assert(std::is_same_v<decltype(T::b), std::optional<B>>);
            static_assert(std::is_same_v<decltype(T::p), std::optional<yyjson::any_of_variant<bool, std::int64_t>>>);
            static_assert(std::is_same_v<decltype(T::c), std::optional<std::vector<C>>>);
            static_assert(std::is_same_v<decltype(T::m), std::optional<ACCEPTANCE_MAP<std::string, M>>>);
            value.a.emplace<0>("x");
            if (arg == "values")
            {
                value.a.emplace<1>(3);
                value.b.emplace().emplace<1>(std::vector<std::string>{"q"});
                value.p.emplace().emplace<0>(true);
                value.c.emplace() = {C(std::in_place_index<0>, "s"), C(acceptance::Root_c_item_1{.k = true})};
                auto& m = value.m.emplace();
                m.emplace("u", M(std::in_place_index<0>, 2.5));
                m.emplace("v", M(std::in_place_index<1>, "y"));
            }
            if (arg == "b-null") value.b.emplace().emplace<2>(nullptr);
            if (arg == "a-empty") value.a.emplace<0>("");
            if (arg == "a-high") value.a.emplace<1>(10);
            if (arg == "b-long") value.b.emplace().emplace<1>(std::vector<std::string>{"ab"});
            if (arg == "m-high") value.m.emplace().emplace("u", M(std::in_place_index<0>, 6.0));
            if (arg == "m-bad") value.m.emplace().emplace("v", M(std::in_place_index<1>, "z"));
#elif defined(DRAFT7_KIND_UNION)
            using Color = yyjson::any_of_variant<yyjson::alt<std::string, yyjson::enum_("red", "blue")>,
                                                 yyjson::alt<std::int64_t, yyjson::minimum(0), yyjson::maximum(255)>,
                                                 acceptance::Color_2>;
            using Item = yyjson::one_of_variant<acceptance::Box, yyjson::alt<std::string, yyjson::max_length(2)>>;
            using Nested = yyjson::any_of_variant<std::nullptr_t, bool, yyjson::any_of_variant<std::string, double>>;
            using Value =
                yyjson::any_of_variant<yyjson::nullable<std::string>, yyjson::alt<std::int64_t, yyjson::minimum(0)>>;
            static_assert(std::is_same_v<decltype(T::fg), Color>);
            static_assert(std::is_same_v<decltype(T::bg), std::optional<Color>>);
            static_assert(std::is_same_v<decltype(T::list), std::optional<std::vector<Item>>>);
            static_assert(std::is_same_v<decltype(T::nested), std::optional<Nested>>);
            static_assert(std::is_same_v<decltype(T::map), std::optional<ACCEPTANCE_MAP<std::string, Value>>>);
            value.fg.emplace<0>("red");
            if (arg == "values")
            {
                value.fg.emplace<2>(acceptance::Color_2{.r = 1});
                value.bg.emplace().emplace<1>(255);
                value.list.emplace() = {Item(acceptance::Box{.k = true}), Item(std::in_place_index<1>, "ab")};
                value.nested.emplace().emplace<2>(std::in_place_index<0>, "s");
                auto& map = value.map.emplace();
                map.emplace("a", Value(std::in_place_index<0>));
                map.emplace("b", Value(std::in_place_index<0>, "x"));
                map.emplace("c", Value(std::in_place_index<1>, 3));
            }
            if (arg == "fg-bad") value.fg.emplace<0>("green");
            if (arg == "map-neg") value.map.emplace().emplace("a", Value(std::in_place_index<1>, -1));
            if (arg == "list-long") value.list.emplace() = {Item(std::in_place_index<1>, "abc")};
#elif defined(OPENAPI31_KIND_UNION)
            using Boxes = std::vector<yyjson::one_of_variant<acceptance::Box, bool>>;
            static_assert(std::is_same_v<
                          decltype(acceptance::Color::value),
                          yyjson::any_of_variant<yyjson::alt<std::string, yyjson::enum_("red", "blue")>,
                                                 yyjson::alt<std::int64_t, yyjson::minimum(0), yyjson::maximum(255)>>>);
            static_assert(std::is_same_v<decltype(acceptance::Maybe::value), yyjson::nullable<std::string>>);
            static_assert(std::is_same_v<decltype(T::color), std::optional<acceptance::Color>>);
            static_assert(std::is_same_v<decltype(T::maybe), std::optional<acceptance::Maybe>>);
            using Id = yyjson::any_of_variant<std::string, std::int64_t>;
            static_assert(std::is_same_v<decltype(T::id), std::optional<Id>>);
            static_assert(std::is_same_v<decltype(T::boxes), std::optional<Boxes>>);
            if (arg == "values")
            {
                value.color.emplace().value.emplace<1>(7);
                value.maybe.emplace();
                value.id = Id(std::in_place_index<0>, "i");
                value.boxes.emplace() = {Boxes::value_type(acceptance::Box{.k = true}), Boxes::value_type(false)};
            }
            if (arg == "color-bad") value.color.emplace().value.emplace<0>("green");
#elif defined(OPENAPI30_KIND_UNION)
            using V = yyjson::any_of_variant<yyjson::alt<yyjson::nullable<std::string>, yyjson::max_length(2)>,
                                             yyjson::alt<std::int64_t, yyjson::minimum(0)>>;
            static_assert(std::is_same_v<decltype(T::v), std::optional<V>>);
            if (arg == "null") value.v.emplace();
            if (arg == "three") value.v.emplace().emplace<1>(3);
            if (arg == "long") value.v.emplace().emplace<0>("abc");
#elif defined(NULLABLE_ARRAYS)
            static_assert(std::is_same_v<member_t<decltype(T::list)>, std::vector<yyjson::nullable<std::int64_t>>>);
            if (arg == "items" || arg == "ten" || arg == "empty")
            {
                auto& list = value.list.emplace();
                if (arg == "items") list.emplace_back();
                if (arg != "empty") list.emplace_back(arg == "ten" ? 10 : 0);
            }
            if (arg == "box") value.boxes.emplace().emplace_back().k = true;
            if (arg == "maybe") value.maybe.emplace().emplace_back();
#elif defined(CONTAINER_DEFAULTS) || defined(DRAFT7_CONTAINER_DEFAULTS) || defined(OPENAPI30_CONTAINER_DEFAULTS)
            using Strings = std::vector<std::string>;
            using Map = ACCEPTANCE_MAP<std::string, std::string>;
            using Limits = ACCEPTANCE_MAP<std::string, std::int64_t>;
            // The read model gives a field its default. The write model keeps an optional field optional.
            constexpr bool read = std::is_same_v<decltype(T::tags), Strings>;
            static_assert(read || std::is_same_v<decltype(T::tags), std::optional<Strings>>);
            static_assert(held<read, decltype(T::limits), Limits>);
            static_assert(held<read, decltype(T::maybe), yyjson::nullable<Strings>>);
            static_assert(held<read, decltype(T::nothing), yyjson::nullable<Strings>>);
            static_assert(held<read, decltype(T::maybe_map), yyjson::nullable<Map>>);
            static_assert(held<read, decltype(T::no_map), yyjson::nullable<Map>>);
            static_assert(held<read, decltype(T::few), Strings>);
            static_assert(held<read, decltype(T::few_empty), yyjson::nullable<Strings>>);
            static_assert(held<read, decltype(T::few_null), yyjson::nullable<Strings>>);
            static_assert(std::is_same_v<decltype(T::needed), Strings>);
            static_assert(std::is_same_v<decltype(T::odd), std::optional<Strings>>);
            static_assert(std::is_same_v<decltype(T::bare), std::optional<Strings>>);
            static_assert(std::is_same_v<decltype(T::grid), std::optional<std::vector<Strings>>>);
            static_assert(std::is_same_v<decltype(T::values), std::optional<ACCEPTANCE_MAP<std::string, Strings>>>);
#ifdef DRAFT7_CONTAINER_DEFAULTS
            static_assert(held<read, decltype(T::labels), Map>);
            static_assert(std::is_same_v<decltype(T::label_map), std::optional<ACCEPTANCE_MAP<std::string, Map>>>);
            static_assert(held<read, decltype(T::lists), Strings>);
            static_assert(std::is_same_v<decltype(T::tag_map), std::optional<ACCEPTANCE_MAP<std::string, Strings>>>);
#else
            static_assert(held<read, decltype(T::labels), acceptance::Labels>);
            static_assert(std::is_same_v<decltype(acceptance::Labels::value), Map>);
            static_assert(std::is_same_v<decltype(T::label_map),
                                         std::optional<ACCEPTANCE_MAP<std::string, acceptance::Labels>>>);
#endif
#ifdef CONTAINER_DEFAULTS
            static_assert(held<read, decltype(T::tree), acceptance::Tree>);
#elif defined(OPENAPI30_CONTAINER_DEFAULTS)
            static_assert(held<read, decltype(T::lists), acceptance::Tags>);
#endif
            if (arg == "empty")
            {
                value.tags = Strings{};
                value.limits = Limits{};
                value.maybe = yyjson::nullable<Strings>(Strings{});
            }
            if (arg == "null")
            {
                value.maybe = yyjson::nullable<Strings>();
                value.maybe_map = yyjson::nullable<Map>();
            }
            if (arg == "few") value.few = Strings{};
            if (arg == "high") value.limits = Limits{{"a", 10}};
#elif defined(ARRAY_ROLE)
            if (arg == "id") value.id = std::vector<std::int64_t>{8};
#elif defined(ARRAY_COMPONENT)
            static_assert(std::is_same_v<decltype(T::tags), acceptance::Tags>);
            if (arg == "ab") value.tags.value = {"a", "b"};
            if (arg == "c") value.tags.value = {"c"};
#elif defined(DRAFT7_ARRAYS)
            static_assert(std::is_same_v<member_t<decltype(T::boxes)>, member_t<decltype(T::other)>>);
            static_assert(std::is_same_v<member_t<decltype(T::digits)>, std::vector<std::int64_t>>);
            if (arg == "box") value.boxes.emplace().emplace_back().k = true;
            if (arg == "digit") value.digits = std::vector<std::int64_t>{10};
            if (arg == "ip") value.ips = std::vector<std::string>{"bad"};
#elif defined(DRAFT7_NULLABLE)
            using NB = yyjson::nullable<acceptance::Box>;
            using S = std::remove_cvref_t<decltype(T::s)>;
            static_assert(std::is_same_v<S, yyjson::nullable<std::string>> ||
                          std::is_same_v<S, std::optional<yyjson::nullable<std::string>>>);
            static_assert(std::is_same_v<member_t<decltype(T::n)>, yyjson::nullable<std::int64_t>>);
            static_assert(std::is_same_v<decltype(T::b), yyjson::nullable<bool>>);
            static_assert(std::is_same_v<member_t<decltype(T::f)>, yyjson::nullable<double>>);
            static_assert(std::is_same_v<member_t<member_t<member_t<decltype(T::list)>>>,
                                         yyjson::nullable<std::string>>);
            static_assert(std::is_same_v<member_t<decltype(T::inner)>,
                                         yyjson::nullable<member_t<member_t<decltype(T::inner)>>>>);
            static_assert(std::is_same_v<member_t<decltype(T::map)>,
                                         yyjson::nullable<member_t<member_t<decltype(T::map)>>>>);
            static_assert(std::is_same_v<typename member_t<member_t<decltype(T::map)>>::mapped_type,
                                         yyjson::nullable<std::int64_t>>);
            static_assert(std::is_same_v<decltype(T::ref1), NB>);
            static_assert(std::is_same_v<member_t<decltype(T::ref2)>, NB>);
            static_assert(std::is_same_v<member_t<member_t<decltype(T::refs)>>, NB>);
            static_assert(std::is_same_v<typename member_t<decltype(T::boxes)>::mapped_type, NB>);
            static_assert(std::is_same_v<member_t<decltype(T::nums)>, yyjson::nullable<std::vector<double>>>);
            if (arg == "values")
            {
                value.s = yyjson::nullable<std::string>("a");
                value.n = yyjson::nullable<std::int64_t>(9);
                value.b = true;
                value.f = yyjson::nullable<double>(2.5);
                value.list.emplace().emplace() = {yyjson::nullable<std::string>(), "x"};
                value.inner.emplace().emplace().q = "y";
                auto& map = value.map.emplace().emplace();
                map.emplace("a", yyjson::nullable<std::int64_t>());
                map.emplace("b", 2);
                value.ref1.emplace().k = false;
                value.ref2.emplace();
                auto& refs = value.refs.emplace();
                refs.emplace_back();
                refs.emplace_back().emplace().k = true;
                auto& boxes = value.boxes.emplace();
                boxes.emplace("x", NB());
                boxes["y"].emplace().k = true;
                value.nums.emplace().emplace() = {1.5};
            }
            if (arg == "nulls")
            {
                value.n.emplace();
                value.f.emplace();
                value.list.emplace();
                value.inner.emplace();
                value.map.emplace();
                value.ref2.emplace();
                value.nums.emplace();
            }
            if (arg == "s-null") value.s = yyjson::nullable<std::string>();
            if (arg == "s-bad") value.s = yyjson::nullable<std::string>("xy");
            if (arg == "n-high") value.n = yyjson::nullable<std::int64_t>(10);
            if (arg == "f-high") value.f = yyjson::nullable<double>(3.0);
            if (arg == "map-high") value.map.emplace().emplace().emplace("a", 10);
#elif defined(NULLABLE_UNION)
            using NB = yyjson::nullable<acceptance::Box>;
            using Map = ACCEPTANCE_MAP<std::string, yyjson::nullable<std::int64_t>>;
            constexpr bool read = std::is_same_v<decltype(T::s), yyjson::nullable<std::string>>;
            static_assert(held<read, decltype(T::s), yyjson::nullable<std::string>>);
            static_assert(std::is_same_v<decltype(T::n), yyjson::nullable<std::int64_t>>);
            static_assert(held<read, decltype(T::d), yyjson::nullable<std::string>>);
            static_assert(held<read, decltype(T::box), NB>);
            static_assert(std::is_same_v<decltype(T::req), NB>);
            static_assert(std::is_same_v<decltype(T::inner), std::optional<yyjson::nullable<acceptance::Root_inner>>>);
            static_assert(std::is_same_v<decltype(T::list),
                                         std::optional<yyjson::nullable<std::vector<yyjson::nullable<std::string>>>>>);
            static_assert(held<read, decltype(T::map), yyjson::nullable<Map>>);
            if (arg == "values")
            {
                value.s = yyjson::nullable<std::string>("a");
                value.n = yyjson::nullable<std::int64_t>(9);
                value.d = yyjson::nullable<std::string>("y");
                value.box = NB(acceptance::Box{true});
                value.req = NB(acceptance::Box{false});
                value.inner.emplace().emplace().q = "z";
                value.list.emplace().emplace() = {yyjson::nullable<std::string>(), "x"};
                value.map = yyjson::nullable<Map>(Map{{"a", yyjson::nullable<std::int64_t>()}, {"b", 9}});
            }
            if (arg == "nulls")
            {
                value.s = yyjson::nullable<std::string>();
                value.d = yyjson::nullable<std::string>();
                value.box = NB();
                value.inner.emplace();
                value.list.emplace();
                value.map = yyjson::nullable<Map>();
            }
            if (arg == "s-long") value.s = yyjson::nullable<std::string>("ab");
            if (arg == "n-high") value.n = yyjson::nullable<std::int64_t>(10);
            if (arg == "d-bad") value.d = yyjson::nullable<std::string>("z");
            if (arg == "map-high") value.map = yyjson::nullable<Map>(Map{{"a", 10}});
            if (arg == "list-long") value.list.emplace().emplace() = {"a", "b", "c"};
#elif defined(DRAFT7_NULLABLE_UNION)
            using NB = yyjson::nullable<acceptance::Box>;
            using NR = yyjson::nullable<acceptance::Row>;
            static_assert(std::is_same_v<decltype(T::box), std::optional<NB>>);
            static_assert(std::is_same_v<decltype(T::req), NB>);
            static_assert(std::is_same_v<decltype(T::mode), std::optional<yyjson::nullable<std::string>>>);
            static_assert(std::is_same_v<decltype(T::maybe), std::optional<yyjson::nullable<std::int64_t>>>);
            static_assert(std::is_same_v<decltype(T::maybe2), std::optional<yyjson::nullable<std::int64_t>>>);
            static_assert(std::is_same_v<decltype(T::row), std::optional<NR>>);
            static_assert(std::is_same_v<decltype(T::rows), std::optional<std::vector<NR>>>);
            static_assert(std::is_same_v<decltype(T::boxes), std::optional<std::vector<NB>>>);
            static_assert(std::is_same_v<decltype(T::dict),
                                         std::optional<ACCEPTANCE_MAP<std::string, yyjson::nullable<std::string>>>>);
            static_assert(std::is_same_v<decltype(T::list), std::optional<yyjson::nullable<std::vector<std::string>>>>);
            static_assert(std::is_same_v<decltype(T::labels),
                                         std::optional<yyjson::nullable<ACCEPTANCE_MAP<std::string, std::string>>>>);
            if (arg == "values")
            {
                value.box.emplace(acceptance::Box{true});
                value.req = NB(acceptance::Box{false});
                value.mode.emplace("off");
                value.maybe.emplace(9);
                value.maybe2.emplace(0);
                value.row.emplace().emplace().q = "a";
                auto& rows = value.rows.emplace();
                rows.emplace_back();
                rows.emplace_back().emplace().q = "b";
                value.boxes.emplace() = {NB(), NB(acceptance::Box{true})};
                auto& dict = value.dict.emplace();
                dict.emplace("a", yyjson::nullable<std::string>());
                dict.emplace("b", "x");
            }
            if (arg == "nulls")
            {
                value.box.emplace();
                value.mode.emplace();
                value.maybe.emplace();
                value.maybe2.emplace();
                value.row.emplace();
            }
            if (arg == "mode-bad") value.mode.emplace("x");
            if (arg == "maybe-high") value.maybe.emplace(10);
            if (arg == "dict-long") value.dict.emplace().emplace("a", "xy");
#elif defined(OPENAPI31_NULLABLE_UNION)
            using Map = ACCEPTANCE_MAP<std::string, std::int64_t>;
            static_assert(std::is_same_v<decltype(T::s), std::optional<yyjson::nullable<acceptance::S>>>);
            static_assert(std::is_same_v<decltype(T::a), std::optional<yyjson::nullable<acceptance::A>>>);
            static_assert(std::is_same_v<decltype(T::m), std::optional<yyjson::nullable<acceptance::M>>>);
            static_assert(std::is_same_v<decltype(T::b), std::optional<yyjson::nullable<acceptance::Box>>>);
            if (arg == "values")
            {
                value.s.emplace(acceptance::S{"ab"});
                value.a.emplace(acceptance::A{{"x"}});
                value.m.emplace(acceptance::M{Map{{"a", 9}}});
                value.b.emplace(acceptance::Box{true});
            }
            if (arg == "nulls")
            {
                value.s.emplace();
                value.a.emplace();
                value.m.emplace();
                value.b.emplace();
            }
            if (arg == "s-long") value.s.emplace(acceptance::S{"abc"});
            if (arg == "m-high") value.m.emplace(acceptance::M{Map{{"a", 10}}});
#elif defined(NULLABLE_STRUCT_DEFAULT)
            using A = yyjson::nullable<acceptance::Root_a>;
            using B = yyjson::nullable<acceptance::Root_b>;
            constexpr bool read = std::is_same_v<decltype(T::c), std::string>;
            static_assert(held<read, decltype(T::a), A>);
            static_assert(held<read, decltype(T::b), B>);
            if (arg == "values")
            {
                value.a = A(acceptance::Root_a{"x"});
                value.b = B(acceptance::Root_b{"y"});
            }
            if (arg == "nulls")
            {
                value.a = A();
                value.b = B();
            }
#elif defined(ARRAY_KEEP)
            auto& item = value.emplace<0>().list.emplace_back();
            if (arg == "explicit") item.a = false;
#elif defined(ARRAY_DEFAULT)
            if (arg == "c") value.plain.emplace().emplace_back().c = false;
#elif defined(ARRAY_META)
            if (arg == "x") value.tags = std::vector<std::string>{"x"};
#elif defined(MAP_SCALARS)
            static_assert(std::is_same_v<decltype(T::counts), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            static_assert(std::is_same_v<member_t<decltype(T::tags)>,
                                         yyjson::nullable<ACCEPTANCE_MAP<std::string, std::string> > >);
            static_assert(std::is_same_v<member_t<decltype(T::any)>, ACCEPTANCE_MAP<std::string, yyjson::value> >);
            if (arg == "three") value.counts = {{"a", 3}};
            if (arg == "negative") value.counts = {{"a", -1}};
            if (arg == "c") value.tags.emplace(ACCEPTANCE_MAP<std::string, std::string>{{"x", "c"}});
            if (arg == "null") value.tags.emplace();
            if (arg == "any") value.any.emplace().emplace("x", yyjson::array{1});
#elif defined(MAP_BOOLEANS)
#ifdef ACCEPTANCE_FLAT_MAP
            using flags_t =
                std::flat_map<std::string, bool, std::less<std::string>, std::vector<std::string>, std::deque<bool> >;
#else
            using flags_t = ACCEPTANCE_MAP<std::string, bool>;
#endif
            static_assert(std::is_same_v<decltype(T::flags), flags_t>);
            static_assert(std::is_same_v<decltype(member_t<decltype(T::open)>::extra), flags_t>);
            if (arg == "flags") value.flags = {{"b", false}, {"a", true}};
            if (arg == "open")
            {
                auto& open = value.open.emplace();
                open.k = "s";
                open.extra.emplace("x", false);
            }
#elif defined(MAP_EXTRA)
            static_assert(
                std::is_same_v<decltype(decltype(T::open)::extra), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            static_assert(
                std::is_same_v<decltype(member_t<decltype(T::dep)>::extra), ACCEPTANCE_MAP<std::string, std::string> >);
            if (arg == "extra") value.open.extra.emplace("n", 1);
            if (arg == "negative") value.open.extra.emplace("n", -1);
            if (arg == "dep") value.dep.emplace().extra = {{"x", "a"}, {"y", "b"}};
            if (arg == "dep-missing") value.dep.emplace().extra = {{"x", "a"}};
            if (arg == "collision")
            {
                value.open.extra.emplace("name", 1);
                try
                {
                    write(value);
                }
                catch (const std::invalid_argument&)
                {
                    return 10;
                }
                return 0;
            }
#elif defined(MAP_OBJECTS)
            static_assert(std::is_same_v<decltype(T::children),
                                         ACCEPTANCE_MAP<std::string, yyjson::indirect<acceptance::Root> > >);
            static_assert(
                std::is_same_v<member_t<decltype(T::leaves)>, ACCEPTANCE_MAP<std::string, acceptance::Leaf> >);
            static_assert(
                std::is_same_v<member_t<decltype(T::rows)>, ACCEPTANCE_MAP<std::string, acceptance::Root_rows_value> >);
            static_assert(std::is_same_v<member_t<decltype(T::node)>, acceptance::Node>);
            static_assert(std::is_same_v<decltype(acceptance::Node::value),
                                         ACCEPTANCE_MAP<std::string, yyjson::indirect<acceptance::Node> > >);
            if (arg == "tree") value.children["a"];
            if (arg == "row" || arg == "bad-row") value.rows.emplace()["r"].id = arg == "row" ? 1 : 10;
            if (arg == "node") value.node.emplace().value["a"]->value["b"];
#elif defined(MAP_NESTED)
            static_assert(std::is_same_v<decltype(T::grid),
                                         ACCEPTANCE_MAP<std::string, ACCEPTANCE_MAP<std::string, std::int64_t> > >);
            static_assert(
                std::is_same_v<member_t<decltype(T::lists)>, ACCEPTANCE_MAP<std::string, std::vector<std::int64_t> > >);
            static_assert(
                std::is_same_v<member_t<decltype(T::rows)>, std::vector<ACCEPTANCE_MAP<std::string, std::int64_t> > >);
            if (arg == "pair") value.grid["a"]["b"] = 1;
            if (arg == "ten") value.grid["a"]["b"] = 10;
            if (arg == "list") value.lists.emplace()["a"] = {1, 2, 3};
            if (arg == "row") value.rows.emplace().emplace_back()["a"] = 1;
#elif defined(MAP_ROOT)
            static_assert(std::is_same_v<decltype(T::value), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "a") value.value["a"] = 1;
            if (arg == "ten") value.value["a"] = 10;
#elif defined(NULLABLE_MAPS)
            static_assert(
                std::is_same_v<decltype(T::labels),
                               yyjson::nullable<ACCEPTANCE_MAP<std::string, yyjson::nullable<std::string> > > >);
            if (arg == "items")
            {
                auto& labels = value.labels.emplace();
                labels["a"];
                labels.emplace("b", std::string("xyz"));
            }
            if (arg == "box") value.boxes.emplace()["x"].k = true;
#elif defined(MAP_ROLE)
            if (arg == "id") value.id = ACCEPTANCE_MAP<std::string, std::int64_t>{{"a", 8}};
#elif defined(MAP_COMPONENT)
            static_assert(std::is_same_v<decltype(T::d), acceptance::Counts>);
            static_assert(
                std::is_same_v<decltype(acceptance::Counts::value), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            static_assert(std::is_same_v<decltype(acceptance::Names::value),
                                         yyjson::nullable<ACCEPTANCE_MAP<std::string, std::string> > >);
            using U = member_t<decltype(T::u)>;
            static_assert(std::is_same_v<std::variant_alternative_t<0, U>, acceptance::Counts>);
            static_assert(std::is_same_v<decltype(std::variant_alternative_t<1, U>::value),
                                         ACCEPTANCE_MAP<std::string, std::string> >);
            if (arg == "ten") value.d.value["a"] = 10;
            if (arg == "n") value.n.value.emplace()["x"] = "y";
            if (arg == "u-int") value.u.emplace().emplace<0>().value["a"] = 1;
            if (arg == "u-string") value.u.emplace().emplace<1>().value["a"] = "x";
            if (arg == "u-empty") value.u.emplace().emplace<0>();
#elif defined(MAP_NULL_ROOT)
            static_assert(
                std::is_same_v<decltype(T::value), yyjson::nullable<ACCEPTANCE_MAP<std::string, std::string> > >);
            if (arg == "a") value.value.emplace()["a"] = "b";
#elif defined(DRAFT7_MAPS)
            static_assert(std::is_same_v<member_t<decltype(T::boxes)>, member_t<decltype(T::other)> >);
            static_assert(std::is_same_v<member_t<decltype(T::digits)>, ACCEPTANCE_MAP<std::string, std::int64_t> >);
            static_assert(std::is_same_v<member_t<decltype(T::any)>, ACCEPTANCE_MAP<std::string, yyjson::value> >);
            static_assert(std::is_same_v<member_t<decltype(T::grid)>,
                                         ACCEPTANCE_MAP<std::string, ACCEPTANCE_MAP<std::string, std::int64_t> > >);
            if (arg == "box") value.boxes.emplace()["a"].k = true;
            if (arg == "digit") value.digits.emplace()["a"] = 10;
            if (arg == "ip") value.ips.emplace()["a"] = "bad";
            if (arg == "any") value.any.emplace().emplace("a", yyjson::array{nullptr});
#elif defined(DRAFT7_MAP_ROOT)
            if (arg == "box") value.value["a"].k = true;
#elif defined(DRAFT7_ROOT_REF_MAP)
            static_assert(std::is_same_v<decltype(T::value), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "one") value.value["a"] = 1;
#elif defined(DRAFT7_MAP_EXTERNAL)
            static_assert(std::is_same_v<member_t<decltype(T::m)>, ACCEPTANCE_MAP<std::string, std::string> >);
            static_assert(std::is_same_v<member_t<decltype(T::n)>, ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "m") value.m.emplace()["a"] = "s";
            if (arg == "n") value.n.emplace()["a"] = 1;
#elif defined(MAP_KEEP_MAP)
            auto& item = value.emplace<0>().map["x"];
            if (arg == "explicit") item.a = false;
#elif defined(MAP_KEEP_EXTRA)
            auto& item = value.emplace<0>().extra["x"];
            if (arg == "explicit") item.a = false;
#elif defined(MAP_META)
            static_assert(
                std::is_same_v<member_t<decltype(T::rows)>, std::vector<ACCEPTANCE_MAP<std::string, std::string> > >);
            if (arg == "x") value.tags = ACCEPTANCE_MAP<std::string, std::string>{{"a", "x"}};
#elif defined(STRINGS)
            static_assert(std::is_same_v<decltype(T::code), std::string>);
            static_assert(std::is_same_v<decltype(T::note), std::optional<yyjson::nullable<std::string> > >);
            static_assert(std::is_same_v<member_t<decltype(T::labels)>, ACCEPTANCE_MAP<std::string, std::string> >);
            if (!arg.empty()) value.code = "ab";
            if (arg == "abcd") value.code = "abcd";
            if (arg == "kanji") value.code = "\u65e5\u672c\u8a9e";
            if (arg == "emoji") value.code = "\U0001F600";
            if (arg == "emoji2") value.code = "\U0001F600\U0001F600";
            if (arg == "note-null") value.note.emplace();
            if (arg == "note-long") value.note.emplace("xyz");
            if (arg == "tag") value.tags = std::vector<std::string>{"a"};
            if (arg == "tag-empty") value.tags = std::vector<std::string>{""};
            if (arg == "label-long") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"k", "xy"}};
            if (arg == "level-a") value.level = "a";
            if (arg == "level-bb") value.level = "bb";
            if (arg == "maybe-a") value.maybe.emplace("a");
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "blank-x") value.blank = "x";
#elif defined(NUMBERS) || defined(DRAFT7_NUMBERS)
            static_assert(std::is_same_v<decltype(T::price), double>);
            static_assert(std::is_same_v<decltype(T::big), std::optional<double> >);
            static_assert(std::is_same_v<member_t<decltype(T::list)>, std::vector<double> >);
            static_assert(std::is_same_v<member_t<decltype(T::map)>, ACCEPTANCE_MAP<std::string, double> >);
#ifdef NUMBERS
            static_assert(std::is_same_v<decltype(T::maybe), std::optional<yyjson::nullable<double> > >);
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "maybe-low") value.maybe.emplace(-1.0);
#else
            if (arg == "maybe-low") value.maybe = -1.0;
#endif
            if (arg == "half") value.price = 0.5;
            if (arg == "top") value.price = 1000;
            if (arg == "ratio") value.ratio = 1.5;
            if (arg == "ratio-high") value.ratio = 1.75;
            if (arg == "list") value.list = std::vector<double>{-1.5};
            if (arg == "list-low") value.list = std::vector<double>{-2};
            if (arg == "map-zero") value.map = ACCEPTANCE_MAP<std::string, double>{{"a", 0.0}};
            if (arg == "count") value.count = 1e19;
            if (arg == "count-high") value.count = 2e19;
            if (arg == "big") value.big = 1e300;
#elif defined(ONEOF_NUMBER)
            if (arg == "whole") value.emplace<1>().n = 1;
            if (arg == "half") value.emplace<1>().n = 1.5;
            if (arg == "big") value.emplace<1>().n = 1e19;
#elif defined(PATTERN_COMBO_REACH)
            if (arg == "whole") value.emplace<1>().x = 1;
            if (arg == "half") value.emplace<1>().x = 1.5;
            if (arg == "big") value.emplace<1>().x = 1e19;
#elif defined(STRING_DEFAULTS)
            if (arg == "brief") value.brief = "y";
            if (arg == "brief-ok") value.brief = "xy";
            if (arg == "ip") value.ip = "192.0.2.11";
            if (arg == "ip-ok") value.ip = "192.0.2.1";
            if (arg == "none") value.none = yyjson::nullable<std::string>("x");
            if (arg == "none-null") value.none = yyjson::nullable<std::string>();
#elif defined(OPENAPI_STRINGS)
            if (!arg.empty()) value.code = acceptance::Code{"ab"};
            if (arg == "abcd") value.code = acceptance::Code{"abcd"};
            if (arg == "note") value.note.emplace("abc");
            if (arg == "list") value.list = std::vector<acceptance::Code>{acceptance::Code{"abc"}};
            if (arg == "list-short") value.list = std::vector<acceptance::Code>{acceptance::Code{"a"}};
#elif defined(STRING_ROOT)
            if (arg == "a") value.value = "a";
            if (arg == "abc") value.value = "abc";
#elif defined(DRAFT7_STRINGS)
            if (arg == "code") value.code = "xy";
            if (arg == "short") value.code = "y";
            if (arg == "plain") value.plain = "ab";
            if (arg == "list") value.list = std::vector<std::string>{"a"};
            if (arg == "sibling") value.sibling = "a";
#elif defined(STRING_ONEOF)
            if (arg == "one") value.emplace<0>().s = "a";
            if (arg == "two") value.emplace<0>().s = "ab";
            if (arg == "three") value.emplace<1>().s = "abc";
            if (arg == "first-three") value.emplace<0>().s = "abc";
#elif defined(STRING_PATTERNS)
            static_assert(std::is_same_v<decltype(T::code), std::string>);
            static_assert(std::is_same_v<decltype(T::note), std::optional<yyjson::nullable<std::string> > >);
            static_assert(std::is_same_v<member_t<decltype(T::labels)>, ACCEPTANCE_MAP<std::string, std::string> >);
            if (!arg.empty()) value.code = "AB";
            if (arg == "lower") value.code = "ab";
            if (arg == "note") value.note.emplace("nope");
            if (arg == "note-bad") value.note.emplace("bad");
            if (arg == "note-null") value.note.emplace();
            if (arg == "tag") value.tags = std::vector<std::string>{"a"};
            if (arg == "tag-bad") value.tags = std::vector<std::string>{"B"};
            if (arg == "label") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"k", "7"}};
            if (arg == "label-bad") value.labels = ACCEPTANCE_MAP<std::string, std::string>{{"k", "x"}};
            if (arg == "quoted") value.quoted = R"("a\")";
            if (arg == "quoted-bad") value.quoted = R"("a\b")";
            if (arg == "brief") value.brief = "abc";
            if (arg == "brief-bad") value.brief = "ac";
#elif defined(STRING_PATTERN_DEFAULTS)
            if (!arg.empty()) value.must = "1";
            if (arg == "miss") value.miss = "XYZ";
            if (arg == "miss-ok") value.miss = "abc";
            if (arg == "ip") value.ip = "10.0.0.2";
            if (arg == "none-null") value.none = yyjson::nullable<std::string>();
            if (arg == "list") value.list = std::vector<std::string>{"Z"};
#elif defined(OPENAPI_PATTERNS)
            if (!arg.empty()) value.code = acceptance::Code{"AB"};
            if (arg == "lower") value.code = acceptance::Code{"ab"};
            if (arg == "alt") value.alt = acceptance::Code{"CD"};
            if (arg == "alt-bad") value.alt = acceptance::Code{"c"};
            if (arg == "note-bad") value.note.emplace("x");
            if (arg == "list") value.list = std::vector<acceptance::Code>{acceptance::Code{"XY"}};
            if (arg == "list-bad") value.list = std::vector<acceptance::Code>{acceptance::Code{"X"}};
#elif defined(DRAFT7_PATTERNS)
            if (arg == "code") value.code = "ab";
            if (arg == "bad") value.code = "A";
            if (arg == "list") value.list = std::vector<std::string>{"A"};
            if (arg == "sibling") value.sibling = "y";
#elif defined(PATTERN_ONEOF)
            if (arg == "first") value.emplace<0>().s = "ac";
            if (arg == "both") value.emplace<0>().s = "ab";
            if (arg == "second") value.emplace<1>().s = "cb";
            if (arg == "first-second") value.emplace<0>().s = "cb";
#elif defined(STRING_NO_PATTERN)
            if (!arg.empty()) value.code = "AB";
            if (arg == "lower") value.code = "ab";
            if (arg == "tag") value.tags = std::vector<std::string>{"A"};
            if (arg == "miss") value.miss = "XYZ";
            if (arg == "fit") value.fit = "abc";
#elif defined(LONG_TEXTS)
            if (arg == "level") value.level = std::string(2000, 'v');
            if (arg == "level-bad") value.level = std::string(1999, 'v');
            if (arg.starts_with("key")) value.k = "a";
            if (arg == "key-mate") value.mate = "x";
#elif defined(LONG_NUL_TEXTS)
            if (arg == "wide") value.wide = std::string(1100, 'p') + std::string("\0q", 2);
            if (arg == "wide-bad") value.wide = std::string(1100, 'p') + std::string("\0qr", 3);
#elif defined(PATTERN_ONEOF_DROPPED)
            if (arg == "x") value = yyjson::read<T>(R"({"kind":"x","v":"a"})");
            if (arg == "x-b") value = yyjson::read<T>(R"({"kind":"x","v":"b"})");
#elif defined(ANY_ONEOF)
            auto& loose = value.emplace<1>();
            if (arg == "small")
                loose.n = yyjson::read("1");
            else if (arg == "text")
                loose.n = yyjson::read(R"("x")");
            else if (arg == "big")
                loose.n = yyjson::read("9223372036854775808");
            else
                return 1;
#elif defined(PATTERN_MAPS)
            using counts_t = ACCEPTANCE_MAP<std::string, std::int64_t>;
            using names_t = ACCEPTANCE_MAP<std::string, std::string>;
            using values_t = ACCEPTANCE_MAP<std::string, yyjson::value>;
            static_assert(std::is_same_v<decltype(T::counts), counts_t>);
            // The read model gives the field its default, and the write model keeps it optional.
            static_assert(held<true, decltype(T::fallback), counts_t> || held<false, decltype(T::fallback), counts_t>);
            static_assert(std::is_same_v<member_t<decltype(T::maybe)>, yyjson::nullable<names_t> >);
            static_assert(std::is_same_v<member_t<decltype(T::either)>, yyjson::nullable<names_t> >);
            static_assert(std::is_same_v<decltype(acceptance::Named::value), names_t>);
            static_assert(std::is_same_v<member_t<decltype(T::any)>, values_t>);
            static_assert(std::is_same_v<member_t<decltype(T::keys)>, values_t>);
            static_assert(std::is_same_v<member_t<decltype(T::typed)>, counts_t>);
            if (arg == "a") value.counts["a"] = 1;
            if (arg == "key-bad") value.counts["A"] = 1;
            if (arg == "ten") value.counts["a"] = 10;
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "maybe-bad") value.maybe.emplace(names_t{{"X", "s"}});
            if (arg == "either-bad") value.either.emplace(names_t{{"X", "s"}});
            if (arg == "named-bad") value.named.emplace().value["1"] = "s";
            if (arg == "keys-bad") value.keys.emplace().emplace("x", 1);
            if (arg == "typed") value.typed.emplace()["ka"] = 3;
            if (arg == "sized-big") value.sized = counts_t{{"a", 1}, {"b", 2}, {"c", 3}};
            if (arg == "slash") value.slash.emplace()["a/~"] = 1;
#elif defined(PATTERN_MAP_ROOT) || defined(DRAFT7_PATTERN_MAP_ROOT)
            static_assert(std::is_same_v<decltype(T::value), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "a") value.value["a"] = 1;
            if (arg == "key-bad") value.value["A"] = 1;
#elif defined(PATTERN_MAP_ONEOF)
            if (arg == "a") value.emplace<0>().value["a"] = 1;
            if (arg == "b") value.emplace<1>().value["b"] = "s";
            if (arg == "empty") value.emplace<1>();
            if (arg == "a-bad") value.emplace<0>().value["b"] = 1;
#elif defined(PATTERN_MAP_INT64)
            static_assert(std::is_same_v<decltype(std::variant_alternative_t<0, T>::value),
                                         ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "whole") value.emplace<1>().x = 1;
            if (arg == "half") value.emplace<1>().x = 1.5;
            if (arg == "big") value.emplace<1>().x = 1e19;
#elif defined(DRAFT7_PATTERN_MAPS)
            static_assert(std::is_same_v<member_t<decltype(T::names)>, ACCEPTANCE_MAP<std::string, std::string> >);
            if (arg == "counts") value.counts.emplace()["a"] = 1;
            if (arg == "key-bad") value.counts.emplace()["A"] = 1;
            if (arg == "names-bad") value.names.emplace()["X"] = "s";
            if (arg == "maybe-null") value.maybe.emplace();
#elif defined(OPENAPI_PATTERN_MAPS)
            static_assert(
                std::is_same_v<decltype(acceptance::Counts::value), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "c") value.c.value["a"] = 1;
            if (arg == "c-bad") value.c.value["A"] = 1;
            if (arg == "k-bad") value.k.emplace()["x"] = "s";
#elif defined(PATTERN_MAP_DROPPED)
            if (arg == "counts") value.counts.emplace()["b"] = 1;
            if (arg == "ten") value.counts.emplace()["a/"] = 10;
            if (arg == "keys") value.keys.emplace()["x"] = 1;
#elif defined(PATTERN_OBJECTS)
            using ints_t = ACCEPTANCE_MAP<std::string, std::int64_t>;
            using texts_t = ACCEPTANCE_MAP<std::string, std::string>;
            using values_t = ACCEPTANCE_MAP<std::string, yyjson::value>;
            static_assert(std::is_same_v<decltype(acceptance::Root_open::pattern1), ints_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_open::pattern2), ints_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_open::extra), values_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_yes::extra), values_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_empty::extra), values_t>);
#ifdef ACCEPTANCE_FLAT_MAP
            using flags_t =
                std::flat_map<std::string, bool, std::less<std::string>, std::vector<std::string>, std::deque<bool> >;
#else
            using flags_t = ACCEPTANCE_MAP<std::string, bool>;
#endif
            static_assert(std::is_same_v<decltype(acceptance::Root_typed::extra), flags_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_dot::extra), texts_t>);
            static_assert(!has_extra<acceptance::Root_closed>);
            static_assert(!has_extra<acceptance::Pat>);
            static_assert(std::is_same_v<decltype(acceptance::Root_anyv::pattern1), values_t>);
            static_assert(std::is_same_v<decltype(acceptance::Root_two::pattern2), texts_t>);
            static_assert(std::is_same_v<member_t<decltype(T::uni)>, texts_t>);
            static_assert(std::is_same_v<member_t<decltype(T::uni_true)>, texts_t>);
            static_assert(std::is_same_v<member_t<decltype(T::uni_w)>, texts_t>);
            static_assert(std::is_same_v<member_t<decltype(T::named)>, acceptance::Pat>);
            if (arg.starts_with("open"))
            {
                auto& open = value.open.emplace();
                if (arg == "open")
                {
                    open.pattern1["x1"] = 3;
                    open.pattern2["zy"] = 4;
                    open.extra["z"] = yyjson::read(R"("any")");
                }
                if (arg == "open-wrong-map") open.pattern1["zy"] = 1;
                if (arg == "open-extra-taken") open.extra["x1"] = yyjson::read("1");
                if (arg == "open-y-big") open.pattern2["zy"] = 7;
                if (arg == "open-dup")
                {
                    open.pattern1["xy"] = 1;
                    open.pattern2["xy"] = 1;
                    try
                    {
                        write(value);
                    }
                    catch (const std::invalid_argument&)
                    {
                        return 10;
                    }
                    return 0;
                }
            }
            if (arg == "closed-other") value.closed.emplace().pattern1["z"] = "s";
            if (arg.starts_with("typed"))
            {
                auto& typed = value.typed.emplace();
                if (arg == "typed") typed.pattern1["x"] = "s";
                typed.extra[arg == "typed" ? "z" : "x"] = true;
            }
            if (arg == "sized-small") value.sized.emplace();
            if (arg == "sized-big")
            {
                auto& sized = value.sized.emplace();
                sized.pattern1["x"] = 1;
                sized.extra["y"] = yyjson::read("2");
                sized.extra["z"] = yyjson::read("3");
            }
            if (arg == "uni") value.uni.emplace()["a"] = "s";
            if (arg == "maybe-null") value.maybe.emplace();
            if (arg == "named") value.named.emplace().pattern1["x"] = 1;
            if (arg == "nested") value.nested.emplace().pattern1["n1"].v = 1;
#elif defined(PATTERN_OBJECT_OPEN_OVERLAP)
            if (arg == "valid")
            {
                value.pattern1["x-name"] = "abc";
                value.extra["other"] = yyjson::read("1");
            }
            if (arg == "wrong") value.extra["x-name"] = yyjson::read("1");
#elif defined(PATTERN_OBJECT_ROOT)
            static_assert(std::is_same_v<decltype(T::pattern1), ACCEPTANCE_MAP<std::string, std::int64_t> >);
            static_assert(std::is_same_v<decltype(T::extra), ACCEPTANCE_MAP<std::string, std::string> >);
            if (arg == "x") value.pattern1["x"] = 1;
            if (arg == "wrong") value.pattern1["z"] = 1;
#elif defined(PATTERN_OBJECT_INT64)
            static_assert(std::is_same_v<decltype(std::variant_alternative_t<0, T>::pattern1),
                                         ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "empty") value.emplace<0>();
            if (arg == "whole") value.emplace<1>().x = 1;
            if (arg == "half") value.emplace<1>().x = 1.5;
            if (arg == "big") value.emplace<1>().x = 1e19;
#elif defined(PATTERN_OBJECT_UNIVERSAL)
            static_assert(std::is_same_v<decltype(std::variant_alternative_t<0, T>::extra),
                                         ACCEPTANCE_MAP<std::string, yyjson::value> >);
            if (arg == "a") value.emplace<0>().pattern1["a"] = "s";
            if (arg == "n") value.emplace<1>().n = 5;
#elif defined(PATTERN_OBJECT_SPLIT)
            static_assert(std::is_same_v<decltype(T::pattern2), ACCEPTANCE_MAP<std::string, acceptance::V> >);
            if (arg == "b") value.pattern2["b1"].x = 1.5;
#elif defined(PATTERN_COMBO_SPLIT)
            static_assert(std::is_same_v<decltype(T::x), std::optional<acceptance::V> >);
            if (arg == "x") value.x.emplace().x = 1.5;
            if (arg == "y") value.y.emplace().x = 1;
#elif defined(PATTERN_COMBO_DROPPED)
            static_assert(std::is_same_v<decltype(T::extra), ACCEPTANCE_MAP<std::string, yyjson::value> >);
            value.name = "n";
            if (arg == "x-a-9") value.x_a = 9;
            if (arg == "z") value.extra["z"] = yyjson::read("1");
#elif defined(DRAFT7_PATTERN_OBJECTS)
            static_assert(std::is_same_v<member_t<decltype(T::np)>, yyjson::nullable<acceptance::NP> >);
            static_assert(std::is_same_v<decltype(acceptance::Root_inline_2::extra),
                                         ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "np-null") value.np.emplace();
            if (arg == "p-bad") value.p.emplace().pattern1["x"] = 10;
#elif defined(OPENAPI_PATTERN_OBJECTS)
            static_assert(std::is_same_v<decltype(T::p), acceptance::P>);
            if (arg == "p-bad") value.p.pattern1["x"] = 10;
#elif defined(PATTERN_OBJECT_DROPPED)
            static_assert(std::is_same_v<member_t<decltype(T::o)>, ACCEPTANCE_MAP<std::string, yyjson::value> >);
            static_assert(std::is_same_v<member_t<decltype(T::u)>, ACCEPTANCE_MAP<std::string, std::int64_t> >);
            if (arg == "o") value.o.emplace()["x"] = yyjson::read(R"("s")");
            if (arg == "u-ten") value.u.emplace()["a"] = 10;
#elif defined(PATTERN_OBJECT_ORDER)
            if (arg == "az") value.pattern1["az"] = "s";
            if (arg == "az-long") value.pattern1["az"] = "long";
            if (arg == "bz-long") value.pattern1["bz"] = "long";
#elif defined(PATTERN_OBJECT_ECMA)
            if (arg == "d") value.d.emplace().pattern1["a"] = 1;
            if (arg == "e-nl") value.e.emplace().extra["a\n"] = yyjson::read("1");
            if (arg == "e-nl-taken") value.e.emplace().extra["a"] = yyjson::read(R"("s")");
            if (arg == "u-nl") value.u.emplace()["a\n"] = "s";
#elif defined(COMBO_OUTCOMES)
            combo_setup(value, arg);
            try
            {
                write(value);
            }
            catch (const std::invalid_argument&)
            {
                return 10;
            }
            return 0;
#elif defined(COMMENTS) || defined(EXAMPLES) || defined(ANY) || defined(ANY_DRAFT7) || defined(ANY_OPENAPI30) ||      \
    defined(ANY_OPENAPI31) || defined(REF_SIBLINGS) || defined(ROOT_ID) || defined(UNKNOWN_KEYWORD) ||                \
    defined(STRING_PROPERTY_NAMES) || defined(DEPRECATED) || defined(ALT_DEFAULT) || defined(ALT_DEFAULT_PRESENCE) || \
    defined(DRAFT7_ALT_DEFAULT) || defined(OPENAPI31_ALT_DEFAULT) || defined(OPENAPI30_ALT_DEFAULT) ||                \
    defined(ALT_DEFAULT_NO_PATTERN) || defined(PATTERN_OBJECT_PRESENCE) || defined(TAGGED_CONTAINERS)
            if (arg.starts_with('{'))
            {
                try
                {
                    value = yyjson::read<T>(arg);
                }
                catch (const yyjson::bad_cast&)
                {
                    return 11;
                }
            }
            if (arg == "n-high")
                [](auto& v) {
                    if constexpr (requires { v.n = 10; }) v.n = 10;
                }(value);
#if defined(REF_SIBLINGS)
            [&arg](auto& v) {
                if constexpr (requires { v.r.n; })
                    if (arg == "r-high") v.r.n = 10;
                if constexpr (requires { v.o.emplace().n; })
                    if (arg == "o-high") v.o.emplace().n = 10;
                if constexpr (requires { v.code.emplace().value = "abcd"; })
                    if (arg == "code-long") v.code.emplace().value = "abcd";
                if constexpr (requires { v.al.emplace().value = "abcd"; })
                    if (arg == "al-long") v.al.emplace().value = "abcd";
                if constexpr (requires { v.m.emplace().value.emplace().n; })
                    if (arg == "m-high") v.m.emplace().value.emplace().n = 10;
            }(value);
#elif defined(ROOT_ID)
            if (arg == "self-high")
                [](auto& v) {
                    if constexpr (requires { (*v.self.emplace()).n; }) (*v.self.emplace()).n = 10;
                }(value);
#endif
#endif
            write(value);
        }
        else
            return 1;
    }
    catch (const yyjson::bad_cast&)
    {
        return 10;
    }
    return 0;
}

#if defined(PATTERN_COMBO)
void combo_setup(T& value, std::string_view arg)
{
    // A key that a pattern can also match keeps its presence, and plain keeps its default.
    constexpr bool read = std::is_same_v<decltype(T::plain), std::int64_t>;
    static_assert(held<read, decltype(T::plain), std::int64_t>);
    static_assert(std::is_same_v<decltype(T::x_a), std::optional<std::int64_t> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_x_o::n), std::optional<std::int64_t> >);
    if (arg != "") value.name = "n";
    if (arg == "x-a-3") value.x_a = 3;
    if (arg == "x-a-9") value.x_a = 9;
    if (arg == "map-x-a") value.pattern1["x-a"] = 1;
    if (arg == "ya-wrong-map") value.pattern1["ya"] = 1;
    if (arg == "ya") value.pattern3["ya"] = "s";
    if (arg == "x-o") value.x_o.emplace().n = 0;
}
#endif
#if defined(PATTERN_COMBOS)
void combo_setup(T& value, std::string_view arg)
{
    // Keys that a pattern can match keep their presence. The field k checks that k keeps its default.
    static_assert(std::is_same_v<decltype(acceptance::Root_u8::value), std::optional<acceptance::Root_u8_value> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_u8_value::n), std::optional<std::int64_t> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_esc_A::n), std::optional<std::int64_t> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_uni::v), std::optional<std::string> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_look::v), std::optional<std::int64_t> >);
    static_assert(std::is_same_v<decltype(acceptance::Root_names::pattern1_2)::mapped_type, std::int64_t>);
    if (arg == "two-3") value.two.emplace().xz = 3;
    if (arg == "two-9") value.two.emplace().xz = 9;
    if (arg == "nul-null") value.nul.emplace().xn = yyjson::nullable<std::int64_t>(std::nullopt);
    if (arg == "nul2-null") value.nul2.emplace().xm = yyjson::nullable<std::int64_t>(std::nullopt);
    if (arg == "dep-missing") value.dep.emplace().a = 1;
    if (arg == "dep") value.dep.emplace().a = 1, value.dep->pattern1["x1"] = 2;
    if (arg == "shut-x") value.shut.emplace().pattern1["x1"] = 1;
    if (arg == "shut") value.shut.emplace().pattern1["x1"] = 1, value.shut->pattern2["y1"] = "s";
    if (arg == "uni-v") value.uni.emplace().v = "d";
    if (arg == "look-v") value.look.emplace().v = 1;
}
#endif
#if defined(PATTERN_COMBO_ROUND)
void combo_setup(T& value, std::string_view arg)
{
    static_assert(std::is_same_v<decltype(T::x), std::optional<double> >);
    if (arg == "x") value.x = 9007199254740992.0;
}
#endif
#if defined(PATTERN_COMBO_SHARED)
void combo_setup(T& value, std::string_view arg)
{
    // list reads Inner too, and the n of that struct keeps its presence for the use through x.
    static_assert(std::is_same_v<decltype(acceptance::Inner::n), std::optional<std::int64_t> >);
    if (arg == "x") value.x.emplace().n = 0;
    if (arg == "x-empty") value.x.emplace();
    if (arg == "list") value.list.emplace().emplace_back();
}
#endif
#if defined(PATTERN_COMBO_DRAFT7)
void combo_setup(T& value, std::string_view arg)
{
    static_assert(std::is_same_v<decltype(T::x), std::optional<std::int64_t> >);
    static_assert(std::is_same_v<decltype(acceptance::Inner::n), std::optional<std::int64_t> >);
    if (arg == "x-0") value.x = 0;
    if (arg == "x-6") value.x = 6;
    if (arg == "o") value.o.emplace().n = 0;
}
#endif
