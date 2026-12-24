#include "test_common.hpp"

namespace key_test
{
    struct Request
    {
        std::map<int, int> state;
        std::map<int, int> pairs;
        std::unordered_map<std::uint64_t, std::string> ids;
        bool operator==(const Request&) const = default;
    };

    class Id
    {
        int value_;

    public:
        explicit Id(int value) : value_(value) {}
        int value() const { return value_; }
        auto operator<=>(const Id&) const = default;
    };

    struct IdKeys
    {
        static Id from_key(std::string_view key)
        {
            if (key == "a/b~" || key == "alias") return Id(1);
            throw std::invalid_argument("unknown ID");
        }
        static std::string to_key(const Id&) { return "a/b~"; }
    };

    struct User
    {
        int age;
    };
    struct Directory
    {
        std::map<Id, User> users;
    };

    struct Defaults
    {
        std::map<int, User> users{{1, {25}}};
        std::map<Id, double> weights;
    };

    struct Node
    {
        std::map<Id, Node> children;
    };

    struct InputKeys
    {
        static Id from_key(std::string_view key) { return IdKeys::from_key(key); }
    };
    struct OutputKeys
    {
        static std::string to_key(const Id& id) { return std::to_string(id.value()); }
    };
    // The field `type` makes the check of the internal tag write the alternative.
    struct Tagged
    {
        std::optional<std::string> type;
        std::map<Id, int> users;
    };
    // It reads another type than it writes, so that a search for a NaN writes the value.
    struct Wrapped
    {
        Tagged inner;
    };
    struct Holder
    {
        std::optional<Wrapped> field;
    };
    class Emitting
    {
        Tagged inner_;

    public:
        explicit Emitting(Tagged inner) : inner_(std::move(inner)) {}
        const Tagged& inner() const { return inner_; }
    };
    template <typename C>
    struct Message
    {
        std::map<Id, int> data;
    };

    using Emitted = decltype(yyjson::emit_object(std::declval<void (*)(yyjson::object_emitter&)>()));
    struct Emitters
    {
        std::map<int, Emitted> items;
    };

    struct Role
    {
        int age = 0;
        std::string role;
    };
    struct Roles
    {
        std::map<Id, Role> users;
    };

    enum class Hue
    {
        red = 1,
        blue = 2
    };
    struct Range
    {
        int low = 0;
        int high = 0;
        std::map<std::string, int> tags;
        bool operator==(const Range&) const = default;
    };
    inline constexpr auto few_tags = [](const std::map<std::string, int>& tags) { return tags.size() < 2; };
    struct Palette
    {
        std::map<Hue, Range> colors;
        std::map<Hue, std::map<Hue, Range>> nested;
        std::map<Id, Range> coded;
        std::map<Hue, int> named;
        bool operator==(const Palette&) const = default;
    };

    // The caster of the key cannot be called, and only the key caster reads it.
    struct Key
    {
        int n = 0;
        auto operator<=>(const Key&) const = default;
    };
    struct CodedKeys
    {
        static Key from_key(std::string_view key) { return {static_cast<int>(key.size())}; }
        static std::string to_key(const Key& key) { return std::string(static_cast<std::size_t>(key.n), 'x'); }
    };
    struct Coded
    {
        std::map<Key, int> data;
    };

    struct Registered
    {
        std::map<int, int> data;
    };
    struct IntegerKeys
    {
        static std::string to_key(int n) { return std::to_string(n); }
    };

#if FIELD_RFL_ANNOTATIONS
    struct Annotated
    {
        [[= yyjson::decimal_keys]] std::map<unsigned, int> state;
        [[= yyjson::key_caster<IdKeys>]] std::map<Id, User> users;
    };
    struct Input
    {
        [[= yyjson::key_caster<InputKeys>]] std::map<Id, int> data;
    };
#endif
}  // namespace key_test

template <>
inline constexpr auto yyjson::annotations<key_test::Request> =
    yyjson::annotate(yyjson::field("state", yyjson::rename("initial_state"), yyjson::decimal_keys),
                     yyjson::field("ids", yyjson::decimal_keys));
template <>
inline constexpr auto yyjson::annotations<key_test::User> = yyjson::annotate(yyjson::field("age", yyjson::minimum(0)));
template <>
inline constexpr auto yyjson::annotations<key_test::Directory> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<key_test::IdKeys>, yyjson::required));
template <>
inline constexpr auto yyjson::annotations<key_test::Tagged> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<key_test::IdKeys>));
template <>
struct yyjson::caster<key_test::Emitting>
{
    static void to_json(yyjson::object_emitter& out, const key_test::Emitting& e) { out.emplace("d", e.inner()); }
};
template <>
inline constexpr auto yyjson::annotations<std::variant<key_test::Emitting>> =
    yyjson::annotate(yyjson::internal_tag("type", {"emitting"}));
template <>
inline constexpr auto yyjson::annotations<std::variant<key_test::Tagged>> =
    yyjson::annotate(yyjson::internal_tag("type", {"tagged"}));
template <>
struct yyjson::caster<key_test::Wrapped>
{
    struct Input
    {
        double x = 0;
    };
    struct Output
    {
        double x = 1;
        std::map<key_test::Id, int> users;
    };
    static Output to_json(const key_test::Wrapped& w) { return {1, w.inner.users}; }
    static key_test::Wrapped from_json(const Input&) { return {}; }
};
template <>
inline constexpr auto yyjson::annotations<yyjson::caster<key_test::Wrapped>::Output> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<key_test::IdKeys>));
template <>
inline constexpr auto yyjson::annotations<key_test::Defaults> =
    yyjson::annotate(yyjson::field("users", yyjson::decimal_keys, yyjson::default_),
                     yyjson::field("weights", yyjson::key_caster<key_test::IdKeys>, yyjson::default_));
template <>
inline constexpr auto yyjson::annotations<key_test::Node> =
    yyjson::annotate(yyjson::field("children", yyjson::key_caster<key_test::IdKeys>));

template <typename C>
inline constexpr auto yyjson::annotations<key_test::Message<C>> =
    yyjson::annotate(yyjson::field("data", yyjson::key_caster<C>, yyjson::default_));
template <>
inline constexpr auto yyjson::annotations<key_test::Registered> =
    yyjson::annotate(yyjson::field("data", yyjson::key_caster<key_test::IntegerKeys>));
VISITABLE_STRUCT(key_test::Registered, data);
template <>
inline constexpr auto yyjson::annotations<key_test::Emitters> =
    yyjson::annotate(yyjson::field("items", yyjson::decimal_keys));

template <>
inline constexpr auto yyjson::annotations<key_test::Role> =
    yyjson::annotate(yyjson::field("age", yyjson::minimum(0)), yyjson::field("role", yyjson::required));
template <>
inline constexpr auto yyjson::annotations<key_test::Roles> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<key_test::IdKeys>));
template <>
struct yyjson::caster<key_test::Key>
{
    static key_test::Key from_json(int n) { return {n}; }
    static key_test::Key from_json(const std::string& s) { return {static_cast<int>(s.size())}; }
};
template <>
inline constexpr auto yyjson::annotations<key_test::Coded> =
    yyjson::annotate(yyjson::field("data", yyjson::key_caster<key_test::CodedKeys>));

template <>
inline constexpr auto yyjson::annotations<key_test::Hue> = yyjson::annotate(yyjson::enum_format::name_or_integer);
template <>
inline constexpr auto yyjson::annotations<key_test::Range> =
    yyjson::annotate(yyjson::field("low", yyjson::required), yyjson::field("high", yyjson::required),
                     yyjson::field("tags", yyjson::satisfies<key_test::few_tags>),
                     yyjson::if_then_else(yyjson::if_(yyjson::property("low", yyjson::minimum(10))),
                                          yyjson::then(yyjson::property("high", yyjson::minimum(20)))));
template <>
inline constexpr auto yyjson::annotations<key_test::Palette> =
    yyjson::annotate(yyjson::field("coded", yyjson::key_caster<key_test::IdKeys>),
                     yyjson::field("named", yyjson::property_names(yyjson::max_length(3), yyjson::min_length(2))));

// One key can have several forms in a patch, such as the name and the integer of an enumerator.
TEST(KeyCaster, MergeKeyForms)
{
    using namespace key_test;
    const Range range{1, 5, {{"a", 1}}};
    const Palette start{{{Hue::red, range}}, {{Hue::red, {{Hue::blue, range}}}}, {{Id(1), range}}, {{Hue::red, 1}}};
    const auto merged = [&](std::string_view patch) {
        auto p = start;
        yyjson::merge_into(patch, p);
        return p;
    };
    EXPECT_EQ(merged(R"({"colors":{"1":{"low":3}}})").colors.at(Hue::red), (Range{3, 5, {{"a", 1}}}));
    EXPECT_EQ(merged(R"({"colors":{"1":{"low":12},"red":{"high":30}}})").colors.at(Hue::red),
              (Range{12, 30, {{"a", 1}}}));
    EXPECT_EQ(merged(R"({"nested":{"1":{"2":{"low":3}},"red":{"blue":{"high":9}}}})").nested.at(Hue::red),
              (std::map<Hue, Range>{{Hue::blue, {3, 9, {{"a", 1}}}}}));
    EXPECT_TRUE(merged(R"({"colors":{"1":null}})").colors.empty());
    EXPECT_EQ(merged(R"({"named":{"1":2}})").named.at(Hue::red), 2);

    // The checks of the merged value find the entry too, and a patch that fails leaves the value as it is.
    for (const auto& [patch, path] : {
             std::pair{R"({"colors":{"1":{"low":12}}})", "/colors/1/high"},
             std::pair{R"({"colors":{"2":{"low":1}}})", "/colors/2"},
             std::pair{R"({"nested":{"1":{"2":{"low":12}}}})", "/nested/1/2/high"},
             std::pair{R"({"coded":{"alias":{"low":12}}})", "/coded/alias/high"},
             std::pair{R"({"named":{"2":2}})", "/named/2"},
             std::pair{R"({"colors":{"1":{"tags":{"b":2}}}})", "/colors/1/tags"},
             std::pair{R"({"coded":{"alias":{"tags":{"b":2}}}})", "/coded/alias/tags"},
         })
    {
        auto p = start;
        try
        {
            yyjson::merge_into(patch, p);
            ADD_FAILURE() << patch;
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.path(), path) << patch;
        }
        // a predicate on the C++ value runs after the merge
        if (std::string_view(patch).find("tags") == std::string_view::npos)
        {
            EXPECT_EQ(p, start) << patch;
        }
    }
}

TEST(KeyCaster, KeyTypeCaster)
{
    static_assert(yyjson::readable<key_test::Coded> && yyjson::writable<key_test::Coded>);
    const auto text = R"({"data":{"xx":7}})";
    EXPECT_EQ(yyjson::write(yyjson::read<key_test::Coded>(text)), text);
}

TEST(KeyCaster, MergeAlias)
{
    using namespace key_test;
    Roles r{{{Id(1), {25, "admin"}}}};
    yyjson::merge_into(R"({"users":{"alias":{"age":30}}})", r);
    EXPECT_EQ(yyjson::write(r), R"({"users":{"a/b~":{"age":30,"role":"admin"}}})");
    try
    {
        yyjson::merge_into(R"({"users":{"alias":{"age":-1}}})", r);
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/users/alias/age");
        EXPECT_EQ(r.users.at(Id(1)).age, 30);
    }
    EXPECT_THROW(yyjson::merge_into(R"({"users":{"alias":{"age":1},"a/b~":{"age":2}}})", r), yyjson::bad_cast);
    yyjson::merge_into(R"({"users":{"alias":null}})", r);
    EXPECT_TRUE(r.users.empty());
    EXPECT_THROW(yyjson::merge_into(R"({"users":{"alias":{"age":30}}})", r), yyjson::bad_cast);
}

TEST(KeyCaster, OneDirection)
{
    using In = key_test::Message<key_test::InputKeys>;
    using Out = key_test::Message<key_test::OutputKeys>;
    static_assert(yyjson::readable<In> && !yyjson::writable<In>);
    static_assert(!yyjson::readable<Out> && yyjson::writable<Out>);
    static_assert(!yyjson::castable<yyjson::reader::const_value_ref, Out>);
    static_assert(!std::constructible_from<yyjson::value, const In&>);
    static_assert(!yyjson::writable<std::vector<In>> && !yyjson::readable<std::vector<Out>>);
    const auto text = R"({"data":{"a/b~":7}})";
    auto in = yyjson::read<In>(text);
    EXPECT_EQ(yyjson::read(text).cast<In>().data, in.data);
    EXPECT_EQ(in.data.at(key_test::Id(1)), 7);
    yyjson::merge_into(R"({"data":{"alias":null}})", in);
    EXPECT_TRUE(in.data.empty());
    yyjson::read_into(text, in);

    const Out out{in.data};
    const auto expected = R"({"data":{"1":7}})";
    EXPECT_EQ(yyjson::write(out, yyjson::with_validation), expected);
    EXPECT_EQ(yyjson::value(out).write(), expected);
    std::string chunks;
    yyjson::write_to(out, [&](std::string_view chunk) { chunks.append(chunk); });
    EXPECT_EQ(chunks, expected);
    EXPECT_EQ(yyjson::write(Out{}), "{}");
    EXPECT_EQ(yyjson::write(Out{}, yyjson::emit_defaults), R"({"data":{}})");

    static_assert(!yyjson::readable<key_test::Registered> && yyjson::writable<key_test::Registered>);
    EXPECT_EQ(yyjson::write(key_test::Registered{{{1, 7}}}), expected);
#if FIELD_RFL_ANNOTATIONS
    static_assert(yyjson::readable<key_test::Input> && !yyjson::writable<key_test::Input>);
    EXPECT_EQ(yyjson::read<key_test::Input>(text).data, in.data);
#endif
}

TEST(KeyCaster, Emitters)
{
    using namespace key_test;
    static_assert(yyjson::writable<Emitters> && !yyjson::readable<Emitters>);
    const auto check = [](const auto& value, std::string_view expected) {
        EXPECT_EQ(yyjson::write(value), expected);
        EXPECT_EQ(yyjson::value(value).write(), expected);
        std::string chunks;
        yyjson::write_to(value, [&](std::string_view s) { chunks.append(s); });
        EXPECT_EQ(chunks, expected);
    };
    const Emitters items{{{-1, yyjson::emit_object(+[](yyjson::object_emitter& out) { out.emplace("n", 1); })},
                          {2, yyjson::emit_object(+[](yyjson::object_emitter&) {})}}};
    check(items, R"({"items":{"-1":{"n":1},"2":{}}})");
    check(yyjson::emit_object([&](auto& out) {
              out.emplace_members(Directory{{{Id(1), {25}}}});
              out.emplace("nested", items);
              out.emplace_array("list", [](auto& list) { list.emplace_back(Request{{{3, 4}}, {}, {}}); });
          }),
          R"({"users":{"a/b~":{"age":25}},"nested":{"items":{"-1":{"n":1},"2":{}}},)"
          R"("list":[{"initial_state":{"3":4},"pairs":[],"ids":{}}]})");

    const auto collision = yyjson::emit_array([](auto& out) {
        try
        {
            out.emplace_back(Directory{{{Id(1), {25}}, {Id(2), {30}}}});
        }
        catch (const std::invalid_argument&)
        {
            return;
        }
    });
    EXPECT_THROW((void)yyjson::write(collision), std::logic_error);
    EXPECT_THROW((void)yyjson::value(collision), std::logic_error);
}

TEST(KeyCaster, DefaultsAndMerge)
{
    using namespace key_test;
    Defaults d;
    EXPECT_EQ(yyjson::write(d), "{}");
    yyjson::merge_into(R"({"users":{"2":{"age":12}}})", d);
    EXPECT_EQ(yyjson::write(d), R"({"users":{"2":{"age":12}}})");
    yyjson::merge_into(R"({"users":{"2":null}})", d);
    EXPECT_TRUE(d.users.empty());
    d.weights.emplace(Id(1), std::numeric_limits<double>::infinity());
    EXPECT_THROW((void)yyjson::write(d, yyjson::WriteFlag::InfAndNanAsNull, yyjson::with_validation), yyjson::bad_cast);
}

TEST(KeyCaster, Recursive)
{
    const auto text = R"({"children":{"a/b~":{"children":{}}}})";
    EXPECT_EQ(yyjson::write(yyjson::read<key_test::Node>(text)), text);
}

TEST(KeyCaster, FieldLocal)
{
    using key_test::Request;
    const auto json = R"({"initial_state":{"-2147483648":1,"0":2,"5":-1},"pairs":[[5,-1]],)"
                      R"("ids":{"18446744073709551615":"z"}})";
    const Request expected{{{INT32_MIN, 1}, {0, 2}, {5, -1}}, {{5, -1}}, {{UINT64_MAX, "z"}}};
    EXPECT_EQ(yyjson::read<Request>(json), expected);
    EXPECT_EQ(yyjson::read(json).cast<Request>(), expected);
    EXPECT_EQ(yyjson::write(expected), json);
    EXPECT_EQ(yyjson::value(expected).write(), json);
    EXPECT_EQ(yyjson::value(expected).cast<Request>(), expected);
    std::string chunks;
    yyjson::write_to(expected, [&](std::string_view s) { chunks.append(s); });
    EXPECT_EQ(chunks, json);
    auto value = expected;
    yyjson::read_into(R"({"initial_state":{"\u0031":42,"2":3}})", value);
    EXPECT_EQ(value, (Request{{{1, 42}, {2, 3}}, {}, {}}));
    yyjson::merge_into(R"({"initial_state":{"2":null,"3":4}})", value);
    EXPECT_EQ(value, (Request{{{1, 42}, {3, 4}}, {}, {}}));
    const auto variant = yyjson::read<std::variant<Request, int>>(json);
    EXPECT_EQ(std::get<Request>(variant), expected);
}

#if FIELD_RFL_ANNOTATIONS
TEST(KeyCaster, MemberAnnotations)
{
    const auto text = R"({"state":{"1":2},"users":{"a/b~":{"age":25}}})";
    EXPECT_EQ(yyjson::write(yyjson::read<key_test::Annotated>(text)), text);
}
#endif

TEST(KeyCaster, InvalidKeys)
{
    using key_test::Request;
    for (const auto key : {"", "01", "+1", "-0", " 2", "2.0", "1e2", "2147483648", "-2147483649", "1x"})
    {
        const auto json = std::format(R"({{"initial_state":{{"{}":1}}}})", key);
        const auto check = [&](const auto& read) {
            try
            {
                read();
                ADD_FAILURE() << key;
            }
            catch (const yyjson::bad_cast& e)
            {
                EXPECT_EQ(e.kind(), yyjson::error_kind::unknown_key) << key;
                EXPECT_EQ(e.path(), std::string("/initial_state/") + key);
            }
        };
        check([&] { (void)yyjson::read<Request>(json); });
        check([&] { (void)yyjson::read(json).cast<Request>(); });
    }
    for (const auto json : {R"({"ids":{"-1":"a"}})", R"({"ids":{"18446744073709551616":"a"}})",
                            R"({"initial_state":[[1,2]]})", R"({"initial_state":{"1":2,"1":3}})"})
        EXPECT_THROW((void)yyjson::read<Request>(json), yyjson::bad_cast) << json;
}

TEST(KeyCaster, Custom)
{
    using namespace key_test;
    const auto text = R"({"users":{"a/b~":{"age":25}}})";
    auto d = yyjson::read<Directory>(text);
    EXPECT_EQ(d.users.at(Id(1)).age, 25);
    EXPECT_EQ(yyjson::write(d, yyjson::with_validation), text);
    EXPECT_EQ(yyjson::value(d).write(), text);
    EXPECT_EQ(yyjson::read(text).cast<Directory>().users.at(Id(1)).age, 25);
    yyjson::merge_into(R"({"users":{"a/b~":{"age":31}}})", d);
    EXPECT_EQ(d.users.at(Id(1)).age, 31);
    d.users.at(Id(1)).age = -1;
    try
    {
        yyjson::validate(d);
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/users/a~1b~0/age");
    }
    d.users.emplace(Id(2), User{3});
    EXPECT_THROW((void)yyjson::write(d), std::invalid_argument);
    EXPECT_THROW((void)yyjson::value(d), std::invalid_argument);
    const auto expect_duplicate = [](const auto& check, std::string_view path) {
        try
        {
            check();
            FAIL();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), yyjson::error_kind::duplicate);
            EXPECT_EQ(e.path(), path);
        }
    };
    // the first user violates its keyword too: a repeated name is reported first
    auto out = std::string("kept");
    expect_duplicate([&] { yyjson::validate(d); }, "/users/a~1b~0");
    expect_duplicate([&] { (void)yyjson::write(d, yyjson::with_validation); }, "/users/a~1b~0");
    expect_duplicate([&] { yyjson::write(d, out, yyjson::with_validation); }, "/users/a~1b~0");
    EXPECT_EQ(out, "kept");
    const auto unconstrained = Message<IdKeys>{{{Id(1), 1}, {Id(2), 2}}};
    EXPECT_THROW(yyjson::validate(unconstrained), yyjson::bad_cast);
    EXPECT_THROW(yyjson::validate(std::variant<int, Message<IdKeys>>(unconstrained)), yyjson::bad_cast);
    const auto twice = Tagged{{}, {{Id(1), 1}, {Id(2), 2}}};
    const auto tagged = std::variant<Tagged>(twice);
    expect_duplicate([&] { yyjson::validate(tagged); }, "/users/a~1b~0");
    expect_duplicate([&] { (void)yyjson::write(tagged, yyjson::with_validation); }, "/users/a~1b~0");
    // no check reaches the map that an emitter writes
    EXPECT_THROW(yyjson::validate(std::variant<Emitting>(Emitting(twice))), std::invalid_argument);
    const auto holder = Holder{Wrapped{twice}};
    expect_duplicate([&] { (void)yyjson::write(holder, yyjson::WriteFlag::InfAndNanAsNull, yyjson::with_validation); },
                     "/field/users/a~1b~0");
    const auto collision = R"({"users":{"a/b~":{"age":1},"alias":{"age":2}}})";
    EXPECT_THROW((void)yyjson::read<Directory>(collision), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(collision).cast<Directory>(), yyjson::bad_cast);
    try
    {
        (void)yyjson::read<Directory>(R"({"users":{"bad/key":{}}})");
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/users/bad~1key");
        EXPECT_TRUE(e.position().has_value());
    }
}

// NOLINTBEGIN

// `yyjson::with_caster<T, X>`, whose value X converts instead of `caster<T>`

// an integer as a hexadecimal string, in the translator form
struct Hex
{
    static std::string to_json(int v) { return std::format("{:x}", v); }
    static int from_json(std::string_view s)
    {
        auto v = 0;
        const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
        if (ec != std::errc() || p != s.data() + s.size()) throw std::invalid_argument("not hexadecimal");
        return v;
    }
};
using HexInt = yyjson::with_caster<int, Hex>;

// the in-place form, and the in-place form together with the translator form
struct HexInPlace
{
    static void from_json(int& v, std::string_view s) { v = Hex::from_json(s); }
    static std::string to_json(const int& v, yyjson::copy_string_t) { return Hex::to_json(v); }
};
struct HexBoth
{
    static int from_json(std::string_view s) { return Hex::from_json(s); }
    static void from_json(int& v, std::string_view s) { v = Hex::from_json(s) + 1000; }
    static std::string to_json(int v) { return Hex::to_json(v); }
};

// a converter that only writes, and one that only reads
struct Mask
{
    static std::string_view to_json(const std::string&) { return "***"; }
};
struct Lenient
{
    static int from_json(const std::string& s) { return std::stoi(s); }
};

struct WcPoint
{
    int x = 0;
    int y = 0;
    bool operator==(const WcPoint&) const = default;
    auto operator<=>(const WcPoint&) const = default;
};

// a point as [x, y] through emitters, and as {"X": x, "Y": y} through the DOM API
struct PairPoint
{
    template <typename... Ts>
    static void to_json(yyjson::array_emitter& out, const WcPoint& p, Ts...)
    {
        out.emplace_back(p.x);
        out.emplace_back(p.y);
    }
    static WcPoint from_json(const std::array<int, 2>& a) { return {a[0], a[1]}; }
};
struct UpperPoint
{
    template <typename Json>
    static WcPoint from_json(const Json& json)
    {
        const auto m = json.template cast<std::map<std::string, int>>();
        return {m.at("X"), m.at("Y")};
    }
    template <typename... Ts>
    static void to_json(yyjson::writer::object_ref& obj, const WcPoint& p, Ts... ts)
    {
        obj.emplace("X", p.x, ts...);
        obj.emplace("Y", p.y, ts...);
    }
};
// the DOM form as overloads, and a `value_ref` that the converter assigns
struct NegPoint
{
    static WcPoint from_json(const yyjson::reader::const_value_ref& v)
    {
        const auto m = v.cast<std::map<std::string, int>>();
        return {-m.at("x"), -m.at("y")};
    }
    static WcPoint from_json(const yyjson::writer::detail::const_value_ref& v)
    {
        const auto m = v.cast<std::map<std::string, int>>();
        return {-m.at("x"), -m.at("y")};
    }
    static void to_json(yyjson::writer::value_ref& v, const WcPoint& p)
    {
        v = std::map<std::string, int>{{"x", -p.x}, {"y", -p.y}};
    }
};
// a value left out of an object when it is zero
struct OmitZero
{
    static int to_json(int v) { return v; }
    static bool should_omit(int v) { return v == 0; }
};
// an optional value that the converter reads from null too
struct NullAsZero
{
    static std::optional<int> from_json(const std::optional<int>& v) { return v.value_or(0); }
};

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
// a point as "x,y", or as [x, y], read through a view
struct ViewPoint
{
    static WcPoint from_json(yyjson::json_view v)
    {
        if (const auto s = v.as_string())
        {
            const auto comma = s->find(',');
            return {std::stoi(std::string(s->substr(0, comma))), std::stoi(std::string(s->substr(comma + 1)))};
        }
        const auto a = *v.as_array();
        return {a[0].cast<int>(), a[1].cast<int>()};
    }
    static std::string to_json(const WcPoint& p) { return std::format("{},{}", p.x, p.y); }
};
#endif

struct WcFields
{
    HexInt id;
    yyjson::with_caster<std::string, Mask> secret = "s";
    std::vector<HexInt> ids;
    std::map<std::string, HexInt> named;
    yyjson::with_caster<int, Lenient> n;
    bool operator==(const WcFields&) const = default;
};

struct WcForms
{
    yyjson::with_caster<int, HexInPlace> in_place;
    yyjson::with_caster<int, HexBoth> both;
    yyjson::with_caster<WcPoint, PairPoint> pair;
    yyjson::with_caster<WcPoint, UpperPoint> upper;
    yyjson::with_caster<WcPoint, NegPoint> neg;
    bool operator==(const WcForms&) const = default;
};

struct WcOmit
{
    yyjson::with_caster<int, OmitZero> z;
    int a = 1;
    bool operator==(const WcOmit&) const = default;
};

// the outer forms of presence, and an optional that the converter receives whole
struct WcPresence
{
    std::optional<HexInt> o;
    yyjson::nullable<HexInt> n;
    yyjson::with_caster<std::optional<int>, NullAsZero> z;
    bool operator==(const WcPresence&) const = default;
};

struct WcArray
{
    HexInt a;
    int b = 0;
    bool operator==(const WcArray&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcArray> = yyjson::annotate(yyjson::as_array);

struct WcTransparent
{
    HexInt v;
    bool operator==(const WcTransparent&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcTransparent> = yyjson::annotate(yyjson::transparent);

struct WcExtra
{
    int a = 0;
    std::map<std::string, HexInt> rest;
    bool operator==(const WcExtra&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcExtra> = yyjson::annotate(yyjson::field("rest", yyjson::extra_keys));

struct WcTaggedA
{
    HexInt id;
    bool operator==(const WcTaggedA&) const = default;
};
struct WcTaggedB
{
    yyjson::with_caster<WcPoint, PairPoint> p;
    bool operator==(const WcTaggedB&) const = default;
};
using WcTagged = std::variant<WcTaggedA, WcTaggedB>;
template <>
inline constexpr auto yyjson::annotations<WcTagged> = yyjson::annotate(yyjson::internal_tag("kind", {"a", "b"}));

// defaults compare the values, which a masking converter writes alike
struct HexReal
{
    static std::string to_json(double v) { return std::format("{}", v); }
    static double from_json(std::string_view s) { return std::stod(std::string(s)); }
};
struct WcZero
{
    yyjson::with_caster<double, HexReal> z = 0.0;
    yyjson::with_caster<std::string, Mask> secret = "s";
    bool operator==(const WcZero&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcZero> =
    yyjson::annotate(yyjson::field("z", yyjson::default_), yyjson::field("secret", yyjson::default_));

bool wc_even(const HexInt& v) { return v.value % 2 == 0; }
struct WcChecked
{
    HexInt even;
    HexInt small;
    std::optional<HexInt> opt;
    bool operator==(const WcChecked&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcChecked> =
    yyjson::annotate(yyjson::field("even", yyjson::satisfies<wc_even>),
                     yyjson::field("small", yyjson::satisfies<[](const int& v) { return v < 16; }>),
                     yyjson::field("opt", yyjson::satisfies<[](const int& v) { return v != 1; }>));

// the keywords of a JSON kind check the string that the caster reads
struct WcKeywords
{
    HexInt id;
    std::optional<HexInt> opt;
    bool operator==(const WcKeywords&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<WcKeywords> =
    yyjson::annotate(yyjson::field("id", yyjson::max_length(2)), yyjson::field("opt", yyjson::min_length(2)));

#if FIELD_RFL_ANNOTATIONS
struct WcAnnotated
{
    [[= yyjson::rename("t")]] HexInt id;
    bool operator==(const WcAnnotated&) const = default;
};
#endif

// the wrapper is no larger than its value, and copies and compares as its value
static_assert(sizeof(HexInt) == sizeof(int));
static_assert(sizeof(yyjson::with_caster<std::string, Mask>) == sizeof(std::string));
static_assert(std::is_trivially_copyable_v<HexInt> && std::is_standard_layout_v<HexInt>);
static_assert(std::is_trivially_default_constructible_v<HexInt>);
static_assert(!std::is_trivially_copyable_v<yyjson::with_caster<std::string, Mask>>);
static_assert(!std::is_aggregate_v<HexInt>);
static_assert(std::regular<HexInt> && std::totally_ordered<HexInt>);
static_assert(std::regular<yyjson::with_caster<std::string, Mask>>);
static_assert(std::same_as<HexInt::value_type, int> && std::same_as<HexInt::caster_type, Hex>);
static_assert(field_reflection::field_count<WcFields> == 5);
static_assert(field_reflection::field_count<WcTransparent> == 1);
static_assert(std::is_default_constructible_v<std::hash<HexInt>>);
static_assert(!std::is_default_constructible_v<std::hash<yyjson::with_caster<WcPoint, PairPoint>>>);
#if __cplusplus > 202002L
static_assert(std::formattable<HexInt, char>);
static_assert(!std::formattable<yyjson::with_caster<WcPoint, PairPoint>, char>);
#endif
// conversions: as those of T (as std::optional), and not tuple-like
static_assert(std::convertible_to<int, HexInt> && std::convertible_to<HexInt, int>);
static_assert(std::convertible_to<double, HexInt>);
static_assert(std::convertible_to<int, yyjson::with_caster<std::uint64_t, Hex>>);
static_assert(std::convertible_to<int, yyjson::with_caster<double, Hex>>);
static_assert(!std::convertible_to<std::size_t, yyjson::with_caster<std::vector<double>, Hex>>);
static_assert(std::constructible_from<yyjson::with_caster<std::vector<double>, Hex>, std::size_t>);
static_assert(std::convertible_to<const char*, yyjson::with_caster<std::string, Mask>>);
static_assert(!std::convertible_to<std::string_view, yyjson::with_caster<std::string, Mask>>);
static_assert(std::constructible_from<yyjson::with_caster<std::string, Mask>, std::string_view>);
static_assert(std::constructible_from<yyjson::with_caster<std::vector<int>, Hex>, std::in_place_t, int, int>);
static_assert(!std::constructible_from<HexInt, std::initializer_list<int>>);
template <typename T>
concept wc_tuple_like = requires { std::tuple_size<T>::value; };
static_assert(!wc_tuple_like<HexInt>);
// the comparisons with the value, and none with a wrapper of another converter
template <typename A, typename B>
concept wc_equal = requires(const A& a, const B& b) { a == b; };
template <typename A, typename B>
concept wc_less = requires(const A& a, const B& b) { a < b; };
static_assert(wc_equal<HexInt, int> && wc_equal<int, HexInt> && wc_less<HexInt, int> && wc_less<int, HexInt>);
static_assert(!wc_equal<HexInt, yyjson::with_caster<int, HexBoth>> &&
              !wc_less<HexInt, yyjson::with_caster<int, HexBoth>>);
static_assert(!wc_equal<HexInt, yyjson::with_caster<long, Hex>>);
static_assert(wc_equal<yyjson::with_caster<std::string, Mask>, const char*> &&
              wc_equal<const char*, yyjson::with_caster<std::string, Mask>>);
static_assert(wc_equal<yyjson::with_caster<std::string, Mask>, std::string_view> &&
              wc_less<std::string_view, yyjson::with_caster<std::string, Mask>>);
// the concepts of the standard see the common reference of the value
static_assert(std::equality_comparable_with<HexInt, int> && std::totally_ordered_with<int, HexInt>);
static_assert(std::equality_comparable_with<yyjson::with_caster<std::string, Mask>, std::string>);
static_assert(std::same_as<std::common_reference_t<HexInt&, int&>, int&>);
// T without <=>, or with == only
struct WcEqOnly
{
    int v = 0;
    bool operator==(const WcEqOnly&) const = default;
};
struct WcNoCompare
{
    int v = 0;
};
static_assert(std::equality_comparable<yyjson::with_caster<WcEqOnly, Hex>> &&
              !wc_less<yyjson::with_caster<WcEqOnly, Hex>, yyjson::with_caster<WcEqOnly, Hex>>);
static_assert(!std::equality_comparable<yyjson::with_caster<WcNoCompare, Hex>> &&
              std::copyable<yyjson::with_caster<WcNoCompare, Hex>>);
// the forms of the converter are those of the caster of the wrapper
static_assert(yyjson::detail::from_json_translator<HexInt>::returns);
static_assert(!yyjson::detail::from_json_translator<HexInt>::in_place);
static_assert(yyjson::detail::from_json_translator<yyjson::with_caster<int, HexInPlace>>::in_place);
static_assert(yyjson::detail::from_json_translator<yyjson::with_caster<int, HexBoth>>::returns &&
              yyjson::detail::from_json_translator<yyjson::with_caster<int, HexBoth>>::in_place);
static_assert(yyjson::writer::detail::to_json_arr_emit<yyjson::with_caster<WcPoint, PairPoint>>);
static_assert(yyjson::writer::detail::to_json_obj_usr<yyjson::with_caster<WcPoint, UpperPoint>>);
static_assert(yyjson::writer::detail::to_json_val_usr<yyjson::with_caster<WcPoint, NegPoint>>);
static_assert(yyjson::detail::omittable<yyjson::with_caster<int, OmitZero>>);
static_assert(!yyjson::detail::omittable<HexInt>);
// X with neither direction for T, or with a form that cannot be called
struct NoConversion
{
};
struct WrongReturn
{
    static long from_json(std::string_view) { return 0; }
};
struct WrongWrite
{
    static std::string to_json(const std::string&) { return {}; }
};
static_assert(!yyjson::detail::converter_names_from_json<NoConversion> &&
              !yyjson::detail::converter_names_to_json<NoConversion> &&
              !yyjson::detail::converter_reads<int, NoConversion> &&
              !yyjson::detail::converter_writes<int, NoConversion>);
static_assert(yyjson::detail::converter_names_from_json<WrongReturn> &&
              !yyjson::detail::converter_reads<int, WrongReturn>);
static_assert(yyjson::detail::converter_names_to_json<WrongWrite> &&
              !yyjson::detail::converter_writes<int, WrongWrite>);
static_assert(yyjson::detail::converter_names_from_json<UpperPoint> &&
              yyjson::detail::converter_reads<WcPoint, UpperPoint>);

namespace
{
    // reads `json` as T in each way and writes the result back in each way; returns what it writes
    template <typename T>
    std::string expect_with_caster(std::string_view json, bool direct = true)
    {
        EXPECT_EQ(expect_direct_read<T>(json), direct || !reads_directly) << json;
        EXPECT_EQ(expect_read_into(T(), json), direct || !reads_directly) << json;
        const auto t = yyjson::read<T>(json);
        EXPECT_EQ(yyjson::read(json).cast<T>(), t) << json;
        expect_direct_write(t);
        const auto written = std::string(yyjson::write(t));
        EXPECT_EQ(written, std::string(yyjson::value(t).write())) << json;
        EXPECT_EQ(yyjson::read<T>(written), t) << json;
        return written;
    }
}  // namespace

TEST(WithCaster, Fields)
{
    const auto json = R"({"id":"ff","secret":"abc","ids":["1","a"],"named":{"k":"10"},"n":"42"})";
    const auto t = yyjson::read<WcFields>(json);
    EXPECT_EQ(t.id, 255);
    EXPECT_EQ(t.secret, "abc");
    EXPECT_EQ(t.ids, (std::vector<HexInt>{1, 10}));
    EXPECT_EQ(t.named.at("k"), 16);
    EXPECT_EQ(t.n, 42);
    // the write-only converter masks the secret, and the read-only one writes an integer
    EXPECT_EQ(written(t), R"({"id":"ff","secret":"***","ids":["1","a"],"named":{"k":"10"},"n":42})");
    EXPECT_EQ(std::string(yyjson::value(t).write()), written(t));
    EXPECT_EQ(std::string(yyjson::object(t).write()), written(t));
    EXPECT_EQ(yyjson::read(json).cast<WcFields>(), t);
    EXPECT_TRUE(expect_direct_read<WcFields>(json));
    EXPECT_TRUE(expect_read_into(WcFields(), json));
    expect_direct_write(t);
    expect_direct_write(WcFields());
}

TEST(WithCaster, Forms)
{
    const auto json = R"({"in_place":"a","both":"b","pair":[1,2],"upper":{"X":3,"Y":4},"neg":{"x":5,"y":6}})";
    const auto t = yyjson::read<WcForms>(json);
    EXPECT_EQ(t.in_place, 10);
    // a field takes the in-place form, as for a caster that has both
    EXPECT_EQ(t.both, 1011);
    EXPECT_EQ((yyjson::read<yyjson::with_caster<int, HexBoth>>(R"("b")")), 11);
    EXPECT_EQ(t.pair, (WcPoint{1, 2}));
    EXPECT_EQ(t.upper, (WcPoint{3, 4}));
    EXPECT_EQ(t.neg, (WcPoint{-5, -6}));
    EXPECT_EQ(yyjson::read(json).cast<WcForms>(), t);
    EXPECT_TRUE(expect_direct_read<WcForms>(json));
    EXPECT_TRUE(expect_read_into(WcForms(), json));
    EXPECT_EQ(written(t), R"({"in_place":"a","both":"3f3","pair":[1,2],"upper":{"X":3,"Y":4},"neg":{"x":5,"y":6}})");
    EXPECT_EQ(std::string(yyjson::value(t).write()), written(t));
    expect_direct_write(t);
}

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(WithCaster, JsonView)
{
    using V = yyjson::with_caster<WcPoint, ViewPoint>;
    EXPECT_EQ(yyjson::read<V>(R"("1,2")"), (WcPoint{1, 2}));
    EXPECT_EQ(yyjson::read<V>("[3,4]"), (WcPoint{3, 4}));
    EXPECT_EQ(expect_with_caster<std::vector<V>>(R"(["1,2",[3,4]])"), R"(["1,2","3,4"])");
    EXPECT_EQ((expect_with_caster<std::map<std::string, V>>(R"({"a":[5,6]})")), R"({"a":"5,6"})");
}
#endif

TEST(WithCaster, Positions)
{
    // root, elements, map values and keys, and tuples
    EXPECT_EQ((expect_with_caster<HexInt>(R"("1f")")), R"("1f")");
    EXPECT_EQ((expect_with_caster<std::vector<HexInt>>(R"(["1","2"])")), R"(["1","2"])");
    EXPECT_EQ((expect_with_caster<std::map<std::string, HexInt>>(R"({"a":"b"})")), R"({"a":"b"})");
    EXPECT_EQ((expect_with_caster<std::map<HexInt, int>>(R"([["ff",1],["a",2]])")), R"([["a",2],["ff",1]])");
    EXPECT_EQ((expect_with_caster<std::unordered_map<HexInt, int>>(R"([["ff",1]])")), R"([["ff",1]])");
    EXPECT_EQ((expect_with_caster<std::tuple<HexInt, int>>(R"(["c",3])")), R"(["c",3])");
    // as_array, transparent, extra_keys and tagged structs
    EXPECT_EQ(expect_with_caster<WcArray>(R"(["ff",2])"), R"(["ff",2])");
    EXPECT_EQ(expect_with_caster<WcTransparent>(R"("ff")"), R"("ff")");
    EXPECT_EQ(expect_with_caster<std::vector<WcTransparent>>(R"(["1","2"])"), R"(["1","2"])");
    EXPECT_EQ(expect_with_caster<WcExtra>(R"({"a":1,"x":"ff","y":"0"})"), R"({"a":1,"x":"ff","y":"0"})");
    EXPECT_EQ(expect_with_caster<WcTagged>(R"({"kind":"a","id":"ff"})"), R"({"kind":"a","id":"ff"})");
    EXPECT_EQ(expect_with_caster<WcTagged>(R"({"p":[1,2],"kind":"b"})"), R"({"kind":"b","p":[1,2]})");
}

TEST(WithCaster, Variants)
{
    // the alternatives see the JSON that X reads: a string for the converter, a number for int
    using V = std::variant<HexInt, int>;
    EXPECT_EQ(yyjson::read<V>(R"("ff")").index(), 0u);
    EXPECT_EQ(yyjson::read<V>("5").index(), 1u);
    // the converter of an alternative leaves the variant to the document
    EXPECT_EQ(expect_with_caster<std::vector<V>>(R"(["ff",5])", false), R"(["ff",5])");
    using A = yyjson::any_of_variant<HexInt, int>;
    EXPECT_EQ(yyjson::read<A>(R"("ff")").index(), 0u);
    EXPECT_EQ(yyjson::read<A>("5").index(), 1u);
    EXPECT_EQ(expect_with_caster<std::vector<A>>(R"(["10",7])", false), R"(["10",7])");
    using O = yyjson::one_of_variant<HexInt, int>;
    EXPECT_EQ(yyjson::read<O>(R"("ff")").index(), 0u);
    EXPECT_EQ(yyjson::read<O>("5").index(), 1u);
    // the reader without a document leaves a one_of_variant of a caster to the document, as without the wrapper
    static_cast<void>(expect_direct_read<std::vector<O>>(R"(["10",7])"));
    static_cast<void>(expect_read_into(std::vector<O>(), R"(["10",7])"));
    EXPECT_EQ(written(yyjson::read<std::vector<O>>(R"(["10",7])")), R"(["10",7])");
    expect_direct_write(yyjson::read<std::vector<O>>(R"(["10",7])"));
}

TEST(WithCaster, Presence)
{
    EXPECT_EQ(expect_with_caster<WcPresence>(R"({"n":null,"z":null})"), R"({"n":null,"z":0})");
    EXPECT_EQ(expect_with_caster<WcPresence>(R"({"o":"a","n":"b","z":3})"), R"({"o":"a","n":"b","z":3})");
    const auto t = yyjson::read<WcPresence>(R"({"o":null,"n":null,"z":null})");
    EXPECT_FALSE(t.o.has_value());
    EXPECT_FALSE(t.n.has_value());
    EXPECT_EQ(t.z.value, 0);
    // the key of an optional that the converter receives whole is required, and its empty value is written
    EXPECT_EQ(read_or_error([] { return yyjson::read<WcPresence>(R"({"n":null})", yyjson::strict); }),
              read_or_error([] { return yyjson::read(R"({"n":null})").cast<WcPresence>(yyjson::strict); }));
    EXPECT_EQ(read_or_error([] { return yyjson::read<WcPresence>(R"({"n":null})", yyjson::strict); }),
              "bad cast: the required key \"z\" is missing; reading the key \"z\" of WcPresence");
    EXPECT_EQ(written(WcPresence()), R"({"n":null,"z":null})");
    // the converter decides whether a field is left out
    EXPECT_EQ(expect_with_caster<WcOmit>(R"({"z":0,"a":2})"), R"({"a":2})");
    EXPECT_EQ(expect_with_caster<WcOmit>(R"({"z":3})"), R"({"z":3,"a":1})");
}

TEST(WithCaster, Merge)
{
    auto t = WcFields();
    t.id = 1;
    t.named.emplace("a", 2);
    EXPECT_EQ(expect_merge_into(t, R"({"id":"ff","named":{"b":"3"}})"),
              R"({"id":"ff","secret":"***","ids":[],"named":{"a":"2","b":"3"},"n":0})");
    EXPECT_EQ(expect_merge_into(WcForms(), R"({"both":"1","pair":[7,8]})"),
              R"({"in_place":"0","both":"3e9","pair":[7,8],"upper":{"X":0,"Y":0},"neg":{"x":0,"y":0}})");
}

TEST(WithCaster, Errors)
{
    // a JSON value that X does not take, at the path of the field or the element
    const auto id = R"({"id":1})";
    EXPECT_EQ(read_or_error([&] { return yyjson::read<WcFields>(id); }),
              read_or_error([&] { return yyjson::read(id).cast<WcFields>(); }));
    EXPECT_TRUE(read_or_error([&] { return yyjson::read<WcFields>(id); }).find("/id") != std::string::npos)
        << read_or_error([&] { return yyjson::read<WcFields>(id); });
    const auto ids = R"({"ids":["1",2]})";
    EXPECT_EQ(read_or_error([&] { return yyjson::read<WcFields>(ids); }),
              read_or_error([&] { return yyjson::read(ids).cast<WcFields>(); }));
    EXPECT_TRUE(read_or_error([&] { return yyjson::read<WcFields>(ids); }).find("/ids/1") != std::string::npos)
        << read_or_error([&] { return yyjson::read<WcFields>(ids); });
    // the position of the text, as for any caster
    try
    {
        static_cast<void>(yyjson::read<WcFields>(ids));
        ADD_FAILURE();
    }
    catch (const yyjson::bad_cast& e)
    {
        if (reads_directly)
        {
            EXPECT_TRUE(e.position().has_value());
        }
    }
    // an exception of X passes through
    EXPECT_THROW(static_cast<void>(yyjson::read<WcFields>(R"({"id":"zz"})")), std::invalid_argument);
    // read policies apply as to any field
    EXPECT_EQ(read_or_error([] { return yyjson::read<WcOmit>(R"({"a":1})", yyjson::strict); }),
              "bad cast: the required key \"z\" is missing; reading the key \"z\" of WcOmit");
}

TEST(WithCaster, Defaults)
{
    // the secret that differs from the default is written, although X writes it as the default
    EXPECT_EQ(written(WcZero()), "{}");
    EXPECT_EQ(written(WcZero{0.0, "x"}), R"({"secret":"***"})");
    EXPECT_EQ(std::string(yyjson::value(WcZero{0.0, "x"}).write()), R"({"secret":"***"})");
    // -0.0 equals the default 0.0, as JSON Schema compares numbers
    EXPECT_EQ(written(WcZero{-0.0, "s"}), "{}");
    EXPECT_EQ(std::string(yyjson::value(WcZero{-0.0, "s"}).write()), "{}");
    EXPECT_EQ(std::string(yyjson::write(WcZero{-0.0, "s"}, yyjson::emit_defaults)), R"({"z":"-0","secret":"***"})");
    EXPECT_EQ(std::string(yyjson::write(WcZero(), yyjson::emit_defaults)), R"({"z":"0","secret":"***"})");
    EXPECT_TRUE((yyjson::detail::json_equal<yyjson::with_caster<std::string, Mask>>("a", "a")));
    EXPECT_FALSE((yyjson::detail::json_equal<yyjson::with_caster<std::string, Mask>>("a", "b")));
    EXPECT_TRUE((yyjson::detail::json_equal<yyjson::with_caster<double, HexReal>>(0.0, -0.0)));
}

TEST(WithCaster, Satisfies)
{
    EXPECT_EQ(expect_with_caster<WcChecked>(R"({"even":"a","small":"f"})"), R"({"even":"a","small":"f"})");
    EXPECT_EQ(read_or_error([] { return yyjson::read<WcChecked>(R"({"even":"b","small":"f"})"); }),
              read_or_error([] { return yyjson::read(R"({"even":"b","small":"f"})").cast<WcChecked>(); }));
    EXPECT_NE(read_or_error([] { return yyjson::read<WcChecked>(R"({"even":"b","small":"f"})"); }).find("/even"),
              std::string::npos);
    EXPECT_NE(read_or_error([] { return yyjson::read<WcChecked>(R"({"even":"a","small":"10"})"); }).find("/small"),
              std::string::npos);
    EXPECT_NE(
        read_or_error([] { return yyjson::read<WcChecked>(R"({"even":"a","small":"1","opt":"1"})"); }).find("/opt"),
        std::string::npos);
    EXPECT_EQ(expect_with_caster<WcChecked>(R"({"even":"a","small":"1","opt":"2"})"),
              R"({"even":"a","small":"1","opt":"2"})");
}

TEST(WithCaster, Keywords)
{
    EXPECT_EQ(expect_with_caster<WcKeywords>(R"({"id":"ff","opt":"1a"})"), R"({"id":"ff","opt":"1a"})");
    const auto long_id = R"({"id":"0ff"})";
    EXPECT_EQ(read_or_error([&] { return yyjson::read<WcKeywords>(long_id); }),
              read_or_error([&] { return yyjson::read(long_id).cast<WcKeywords>(); }));
    const auto error = read_or_error([&] { return yyjson::read<WcKeywords>(long_id); });
    EXPECT_NE(error.find("is longer than the maximum length 2"), std::string::npos) << error;
    EXPECT_NE(error.find("/id"), std::string::npos) << error;
    EXPECT_NE(read_or_error([] { return yyjson::read<WcKeywords>(R"({"id":"1","opt":"a"})"); }).find("/opt"),
              std::string::npos);
}

#if FIELD_RFL_ANNOTATIONS
TEST(WithCaster, Annotations) { EXPECT_EQ(expect_with_caster<WcAnnotated>(R"({"t":"ff"})"), R"({"t":"ff"})"); }
#endif

TEST(WithCaster, DomConversions)
{
    struct Converted
    {
        static std::string_view to_json(const int&) { return "converted"; }
        static std::string_view to_json(yyjson::empty_array_t) { return "converted"; }
    };
    auto w = yyjson::with_caster<int, Converted>(255);
    yyjson::value direct(w);
    EXPECT_EQ(direct.write(), R"("converted")");
    yyjson::value copy = w;
    EXPECT_EQ(copy.write(), R"("converted")");
    yyjson::value assigned;
    assigned = w;
    EXPECT_EQ(assigned.write(), R"("converted")");

    yyjson::array arr;
    arr.emplace_back({w});
    EXPECT_EQ(arr.write(), R"([["converted"]])");
    yyjson::array tags;
    tags.emplace_back(yyjson::empty_array);
    EXPECT_EQ(tags.write(), "[[]]");
    auto writable_tag = yyjson::with_caster<yyjson::empty_array_t, Converted>{};
    tags.emplace_back(writable_tag);
    EXPECT_EQ(tags.write(), R"([[],"converted"])");
    auto unwritable_tag = yyjson::with_caster<yyjson::empty_array_t, Hex>{};
    static_assert(!yyjson::writable<decltype(unwritable_tag)>);
    tags.emplace_back(unwritable_tag);
    EXPECT_EQ(tags.write(), R"([[],"converted",[]])");
}

TEST(WithCaster, WrappedDomValue)
{
    struct Converted
    {
        static std::string_view to_json(const yyjson::value&) { return "converted"; }
    };
    yyjson::with_caster<yyjson::value, Converted> w(42);
    yyjson::value direct(w);
    EXPECT_EQ(direct.write(), R"("converted")");
    yyjson::value assigned;
    assigned = w;
    EXPECT_EQ(assigned.write(), R"("converted")");
    yyjson::value copy = w;
    EXPECT_EQ(copy.write(), "42");
    yyjson::array arr;
    arr.emplace_back({w});
    EXPECT_EQ(arr.write(), "[[42]]");
}

TEST(WithCaster, Value)
{
    auto w = HexInt(3);
    int& r = w;
    r = 4;
    EXPECT_EQ(*w, 4);
    EXPECT_EQ(w.value, 4);
    const auto& c = w;
    EXPECT_EQ(static_cast<const int&>(c), 4);
    auto s = yyjson::with_caster<std::string, Mask>("abc");
    EXPECT_EQ(s->size(), 3u);
    EXPECT_EQ(std::as_const(s)->size(), 3u);
    // a temporary gives its value to a parameter of T, and moves it out
    const auto size = [](const std::string& x) { return x.size(); };
    EXPECT_EQ(size(yyjson::with_caster<std::string, Mask>("abcd")), 4u);
    auto moved = std::string(std::move(s));
    EXPECT_EQ(moved, "abc");
    auto star = *yyjson::with_caster<std::string, Mask>("xy");
    EXPECT_EQ(star, "xy");
    // initializer lists and in-place construction
    const auto v = yyjson::with_caster<std::vector<int>, Hex>{1, 2, 3};
    EXPECT_EQ(v->size(), 3u);
    const auto five = yyjson::with_caster<std::vector<int>, Hex>(std::in_place, 5, 1);
    EXPECT_EQ(five->size(), 5u);
    // comparisons with the value and with the same wrapper
    EXPECT_TRUE(w == 4 && 4 == w && w < 5 && 3 < w && w != HexInt(3) && HexInt(3) < w);
    const auto hexes = std::vector<HexInt>{1, 2, 3};
    EXPECT_EQ(std::ranges::find(hexes, 2), hexes.begin() + 1);
    EXPECT_EQ(std::hash<HexInt>()(w), std::hash<int>()(4));
    EXPECT_EQ(std::format("{:>3}", w), "  4");
}

// NOLINTEND
