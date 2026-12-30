#include "test_schema_common.hpp"

struct ReadKeys
{
    static int from_key(std::string_view key)
    {
        if (key != "one") throw std::invalid_argument("expected one");
        return 1;
    }
};
struct WriteKeys
{
    static std::string_view to_key(int) { return "one"; }
};
template <typename C>
struct KeyedMessage
{
    std::map<int, int> data{{1, 2}};
};

template <>
inline constexpr auto yyjson::annotations<KeyedMessage<ReadKeys>> = yyjson::annotate(
    yyjson::field("data", yyjson::key_caster<ReadKeys>, yyjson::default_, yyjson::examples(R"({"one":3})")));
template <>
inline constexpr auto yyjson::annotations<KeyedMessage<WriteKeys>> =
    yyjson::annotate(yyjson::field("data", yyjson::key_caster<WriteKeys>, yyjson::default_));

struct NestedReadKeys
{
    KeyedMessage<ReadKeys> message;
    std::map<int, KeyedMessage<ReadKeys>> messages;
};

template <>
inline constexpr auto yyjson::annotations<NestedReadKeys> = yyjson::annotate(
    yyjson::field("message", yyjson::default_), yyjson::field("messages", yyjson::decimal_keys, yyjson::default_));

TEST(Schema, NestedReadKeys)
{
    static_assert(yyjson::readable<NestedReadKeys> && !yyjson::writable<NestedReadKeys>);
    const auto s = definition_with<NestedReadKeys>();
    EXPECT_FALSE(s["properties"]["message"].contains("default"));
    EXPECT_FALSE(s["properties"]["messages"].contains("default"));
    EXPECT_TRUE(s["properties"]["messages"].contains("additionalProperties"));
}

TEST(Schema, OneWayMapKeys)
{
    using In = KeyedMessage<ReadKeys>;
    using Out = KeyedMessage<WriteKeys>;
    static_assert(yyjson::readable<In> && !yyjson::writable<In>);
    static_assert(yyjson::writable<Out> && !yyjson::readable<Out>);
    const json input = definition_with<In>()["properties"]["data"];
    const json output = definition_with<Out>(yyjson::write_direction)["properties"]["data"];
    EXPECT_EQ(input["examples"], json::parse(R"([{"one":3}])"));
    for (const auto& field : {input, output})
    {
        EXPECT_EQ(field["type"], "object");
        EXPECT_EQ(field["additionalProperties"]["type"], "integer");
        EXPECT_FALSE(field.contains("default"));
    }
}

struct DecimalFields
{
    std::map<std::int8_t, int> keyed{{1, 2}};
    std::map<std::int8_t, int> pairs;
};

struct KeyedDefaults
{
    std::map<int, double> invalid{{1, std::numeric_limits<double>::infinity()}};
    std::map<int, schema_test::casters::ReadOnly> incoming;
};

template <>
inline constexpr auto yyjson::annotations<KeyedDefaults> =
    yyjson::annotate(yyjson::field("invalid", yyjson::decimal_keys), yyjson::field("incoming", yyjson::decimal_keys));

TEST(Schema, KeyedDefaults)
{
    const auto s = definition_with<KeyedDefaults>();
    EXPECT_FALSE(s["properties"]["invalid"].contains("default"));
    EXPECT_EQ(s["properties"]["incoming"]["type"], "object");
}

template <>
inline constexpr auto yyjson::annotations<DecimalFields> =
    yyjson::annotate(yyjson::field("keyed", yyjson::decimal_keys));

TEST(Schema, DecimalKeys)
{
    check<DecimalFields>({R"({"keyed":{"-128":1,"127":2},"pairs":[[1,2]]})", R"({"keyed":{"128":2}})",
                          R"({"keyed":{"01":2}})", R"({"keyed":{"-0":2}})", R"({"keyed":{"1":"x"}})",
                          R"({"keyed":[[1,2]]})", R"({"keyed":{}})"});
    for (bool writing : {false, true})
    {
        const auto s = definition<DecimalFields>(writing);
        EXPECT_EQ(s["properties"]["keyed"]["default"], json::parse(R"({"1":2})"));
        EXPECT_EQ(s["properties"]["pairs"]["type"], "array");
    }
}

struct KeyedPattern
{
    std::map<int, int> m_nums{{1, 10}};
    std::map<std::string, std::map<std::string, int>> rest;
};
struct KeyedPatternOwner
{
    KeyedPattern inner{{{1, 10}, {2, 20}}, {}};
};
struct EmittedExample
{
    std::map<int, decltype(yyjson::emit_object(std::declval<void (*)(yyjson::object_emitter&)>()))> data;
};

template <>
inline constexpr auto yyjson::annotations<KeyedPattern> = yyjson::annotate(
    yyjson::field("m_nums", yyjson::decimal_keys),
    yyjson::field("rest", yyjson::pattern_properties("^m_"), yyjson::additional_properties(yyjson::min_properties(2))));
template <>
inline constexpr auto yyjson::annotations<EmittedExample> =
    yyjson::annotate(yyjson::field("data", yyjson::decimal_keys, yyjson::examples(R"({"1":{}})")));

TEST(Schema, KeyedPatterns)
{
    KeyedPattern value;
    EXPECT_THROW(yyjson::merge_into(R"({"m_nums":{"1":5}})", value), yyjson::bad_cast);
    value.m_nums = {{1, 10}};
    yyjson::merge_into(R"({"m_nums":{"2":20}})", value);
    EXPECT_EQ(yyjson::write(value), R"({"m_nums":{"1":10,"2":20}})");
    const auto s = definition_with<KeyedPatternOwner>();
    EXPECT_EQ(s["properties"]["inner"]["default"], json::parse(R"({"m_nums":{"1":10,"2":20}})"));
}

TEST(Schema, KeyedEmitterExample)
{
    EXPECT_THROW((void)yyjson::json_schema<EmittedExample>(yyjson::write_direction), std::invalid_argument);
}

// NOLINTBEGIN

// `caster<T>::presence_type` gives a field the schema of a field of the named type
namespace schema_test::casters
{
    template <typename T>
    struct Present
    {
        T value{};
    };
    template <typename T>
    struct PresentReturned : Present<T>
    {
    };
    // leaves out only a value that nothing assigned
    struct PresentTouched
    {
        std::optional<int> value;
        bool touched = false;
    };
    // reads and writes null besides the values of its type
    struct PresentAny
    {
        yyjson::value value;
    };
    struct PresentInside
    {
        PresentReturned<std::optional<int>> value;
    };
    template <typename T>
    struct PresentField
    {
        int a = 1;
        T b{};
    };
}  // namespace schema_test::casters
template <>
inline constexpr auto yyjson::annotations<schema_test::casters::PresentInside> = yyjson::annotate(yyjson::transparent);
template <typename T>
struct yyjson::caster<schema_test::casters::Present<T>>
{
    using presence_type = T;
    static auto to_json(const schema_test::casters::Present<T>& p) { return std::cref(p.value); }
    static void from_json(schema_test::casters::Present<T>& p, T v) { p.value = std::move(v); }
    static bool should_omit(const schema_test::casters::Present<T>& p)
    requires requires { yyjson::caster<T>::should_omit(p.value); }
    {
        return yyjson::caster<T>::should_omit(p.value);
    }
};
template <typename T>
struct yyjson::caster<schema_test::casters::PresentReturned<T>>
{
    using presence_type = T;
    static auto to_json(const schema_test::casters::PresentReturned<T>& p) { return std::cref(p.value); }
    static schema_test::casters::PresentReturned<T> from_json(T v) { return {{std::move(v)}}; }
};
template <>
struct yyjson::caster<schema_test::casters::PresentTouched>
{
    using presence_type = std::optional<int>;
    static std::optional<int> to_json(const schema_test::casters::PresentTouched& p) { return p.value; }
    static schema_test::casters::PresentTouched from_json(std::optional<int> v) { return {v, true}; }
    static bool should_omit(const schema_test::casters::PresentTouched& p) { return !p.touched; }
};
template <>
struct yyjson::caster<schema_test::casters::PresentAny>
{
    using presence_type = std::optional<int>;
    static schema_test::casters::PresentAny from_json(yyjson::value v) { return {std::move(v)}; }
};

TEST(Schema, Casters)
{
    namespace casters = schema_test::casters;
    // a translator reads an integer and writes a string, and a field keyword checks either JSON
    check<casters::Digits>({"5", "-1", "1.0", R"("5")", "null"});
    check<casters::Counted>({R"({"d":5})", R"({"d":-1})", R"({"d":10})", R"({"d":"5"})", "{}"});
    const auto counted = compile(checked_schema(yyjson::json_schema<casters::Counted>(yyjson::write_direction)));
    EXPECT_FALSE(meets_constraints(casters::Counted{{100}}));
    EXPECT_FALSE(counted.is_valid(json::parse(std::string(yyjson::write(casters::Counted{{100}})))));
    EXPECT_EQ(schema<casters::Digits>(), R"({"$schema":"https://json-schema.org/draft/2020-12/schema",)"
                                         R"("type":"integer","minimum":-2147483648,"maximum":2147483647})");
    EXPECT_EQ(schema<casters::Digits>(yyjson::write_direction),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"string"})");
    check<casters::Spot>({R"({"x":1,"y":2})", R"({"x":1})", R"({"x":"a","y":2})", "[1,2]"});
    EXPECT_EQ(definition<casters::Spot>(false), definition<schema_test::Point>(false));
    check<casters::Grade>({R"({"n":1})", R"({"n":0})", "{}"});
    const auto grade = compile(checked_schema(yyjson::json_schema<casters::Grade>(yyjson::write_direction)));
    EXPECT_FALSE(meets_constraints(casters::Grade{0}));
    EXPECT_FALSE(grade.is_valid(json::parse(std::string(yyjson::write(casters::Grade{0})))));
    // a field reads in place and any other value by the form that returns
    check_read<casters::Both>({"1", R"("ab")", "true"});
    check_read<casters::HoldsBoth>({R"({"b":"ab"})", R"({"b":1})", R"({"b":true})"});
    check_read<casters::NestsBoth>({R"({"v":[1],"o":2})", R"({"v":["ab"]})", R"({"v":[],"o":"ab"})"});
    check_read<casters::NotBoth>({R"({"n":"ab"})", R"({"n":1})", R"({"n":true})"});
    // the form that returns reads any JSON, and the field reads a string in place
    EXPECT_EQ(schema<casters::Dom>(), R"({"$schema":"https://json-schema.org/draft/2020-12/schema"})");
    check_read<casters::Dom>({"1", R"("ab")", "{}"});
    check_read<casters::HoldsDom>({R"({"d":"ab"})", R"({"d":1})"});
    check_read<casters::NotDom>({R"({"n":"ab"})", R"({"n":1})"});
    // the field reads its default 3 in place, which takes only a string, and the element by the form that returns
    EXPECT_EQ(definition<casters::BothDefaults>(false),
              json::parse(R"({"type":"object","properties":{"b":{"type":"string"},"v":{"type":"array","items":)"
                          R"({"type":"integer","minimum":-2147483648,"maximum":2147483647},"default":[4]}}})"));
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    // a caster that reads a `json_view` reads any JSON, which the keywords of its field check
    check<casters::Post>({R"({"tags":["a","b","c"]})", R"({"tags":"cpp20"})", R"({"tags":["cpp20"]})",
                          R"({"tags":"cpp"})", R"({"tags":["ab","cd"]})", R"({"tags":null})", R"({"tags":{}})"});
    EXPECT_THROW((void)yyjson::read<casters::Post>(R"({"tags":["cpp",42]})"), yyjson::bad_cast);
#endif
}

TEST(Schema, CasterKeywords)
{
    namespace casters = schema_test::casters;
    // an emitter writes the kind of its JSON, and the keywords of the type check the object in both directions
    const auto bags = {doc("{}"), doc(R"({"a":1})"),  doc(R"({"abc":1})"), doc(R"({"a":1,"b":2})"),
                       doc("[]"), doc(R"({"a":"x"})")};
    check<casters::Bag>(bags);
    check<casters::ClosedBag>(bags);
    check<casters::Seq>({"[]", "[1,2]", R"(["a"])", "{}"});
    EXPECT_EQ(schema<casters::Bag>(),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"object","additionalProperties":)"
              R"({"type":"integer","minimum":-2147483648,"maximum":2147483647},"propertyNames":{"maxLength":2},)"
              R"("minProperties":1})");
    EXPECT_EQ(schema<casters::Bag>(yyjson::write_direction),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"object",)"
              R"("propertyNames":{"maxLength":2},"minProperties":1})");
    // without `to_json`, the write reflects the type and its keys pass the closed read
    check<casters::ReadOnly>({"{}", R"({"v":1})", R"({"w":1})", R"({"v":1,"w":1})", R"({"v":"x"})"});
    // without `from_json`, the read checks the keywords of the type on the reflected object, and `validate` on the
    // JSON of `to_json`
    check<casters::WriteOnly>({R"({"v":1})", R"({"v":1,"w":1})", "{}"});
    EXPECT_THROW(yyjson::validate(casters::WriteOnly{2}), yyjson::bad_cast);
    EXPECT_EQ(schema<casters::WriteOnly>(yyjson::write_direction),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"object","additionalProperties":)"
              R"({"type":"integer","minimum":-2147483648,"maximum":2147483647},"maxProperties":1})");
    // the source of a caster that an internal tag selects reads the object with the tag
    check<casters::Plane>({R"({"type":"disk","r":1})", R"({"type":"disk","r":1,"x":1})", R"({"type":"square","a":1})",
                           R"({"r":1})", R"({"type":"disk"})"});
    // a caster type that holds itself has no name in `$defs`
    EXPECT_THROW((void)yyjson::json_schema<casters::Recurse>(), std::invalid_argument);
    EXPECT_THROW((void)yyjson::json_schema<casters::Recurse>(yyjson::write_direction), std::invalid_argument);
}

TEST(Schema, CasterExamples)
{
    namespace casters = schema_test::casters;
    check<std::vector<casters::Color>>(
        {R"(["#ff8000","#000000"])", {R"(["#zz8000"])", unchecked}, R"([1])", "[]", R"("#ff8000")"});
    check<casters::Counter>({R"({"name":"b","hits":9})", R"({"name":"b","hits":"9"})", R"({"hits":1.5})"});
    check<casters::Shape>({R"({"kind":"circle","radius":1.5,"tags":["a","b"]})", R"({"kind":1})", "{}"});
    check<casters::Request>({R"({"params":{"timeout":500},"terms":[[1.5,0,1],[2.0,1]]})", R"({"params":1})"});
    check<casters::Config>({"{}", R"({"port":1})", R"({"port":"1"})"});
    EXPECT_EQ(required_keys(definition<casters::Config>(true)), std::set<std::string>{"port"});
    check<casters::Account>({R"({"id":"1f","password":"secret","keys":["c"]})",
                             {R"({"id":"zz","password":"","keys":[],"level":0})", unchecked},
                             R"({"id":31})",
                             R"({"keys":[1]})",
                             R"({"password":1})"});
    check<casters::HexChoice>({R"({"v":"ff"})",
                               R"({"v":true})",
                               R"({"v":1})",
                               R"({"v":"ff","o":"a"})",
                               {R"({"v":true,"o":null})", lenient_null},
                               R"({"v":true,"o":1})"});
}

// casters with and without `final`, whose schemas are the same: a closed object of a property that is no member,
// and a map that a caster writes
namespace schema_test::final_casters
{
    template <bool Final>
    struct Property
    {
        int x = 0;
    };
    template <typename T>
    struct PropertyCodec
    {
        static T from_json(const std::map<std::string, int>& m) { return T{m.empty() ? 0 : m.begin()->second}; }
        static std::map<std::string, int> to_json(const T& t) { return {{"z", t.x}}; }
    };
    template <bool Final>
    struct Words : std::map<std::string, int>
    {
    };
    template <typename T>
    struct WordsCodec
    {
        static std::map<std::string, int> to_json(const T& m) { return m; }
    };
}  // namespace schema_test::final_casters
template <bool Final>
inline constexpr auto yyjson::annotations<schema_test::final_casters::Property<Final>> =
    yyjson::annotate(yyjson::additional_properties(false), yyjson::property("z", yyjson::minimum(0)));
template <>
struct yyjson::caster<schema_test::final_casters::Property<true>> final
    : schema_test::final_casters::PropertyCodec<schema_test::final_casters::Property<true>>
{
};
template <>
struct yyjson::caster<schema_test::final_casters::Property<false>>
    : schema_test::final_casters::PropertyCodec<schema_test::final_casters::Property<false>>
{
};
template <>
struct yyjson::caster<schema_test::final_casters::Words<true>> final
    : schema_test::final_casters::WordsCodec<schema_test::final_casters::Words<true>>
{
};
template <>
struct yyjson::caster<schema_test::final_casters::Words<false>>
    : schema_test::final_casters::WordsCodec<schema_test::final_casters::Words<false>>
{
};

TEST(Schema, FinalCasters)
{
    using namespace schema_test::final_casters;
    check<Property<true>>({R"({"z":1})", R"({"z":-1})", R"({"x":1})", "{}"});
    EXPECT_EQ(schema<Property<true>>(), schema<Property<false>>());
    EXPECT_EQ(schema<Property<true>>(yyjson::write_direction), schema<Property<false>>(yyjson::write_direction));
    EXPECT_EQ(schema<Words<true>>(yyjson::write_direction), schema<Words<false>>(yyjson::write_direction));
}

TEST(Schema, RootEmitters)
{
    using Object = decltype(yyjson::emit_object([](auto& out) { out.emplace("x", 1); }));
    using Array = decltype(yyjson::emit_array([](auto& out) { out.emplace_back(1); }));
    EXPECT_EQ(schema<Object>(yyjson::write_direction),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"object"})");
    EXPECT_EQ(schema<Array>(yyjson::write_direction),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"array"})");
}

TEST(Schema, Unconverted)
{
    namespace casters = schema_test::casters;
    static_assert(!yyjson::writable<int*>);
    check_read<int*>({"null", "0", "-1", "1", "{}"});
    check_read<casters::Ctor>({"1", "1.5", "-1", R"("1")", "null", "true"});
    check_read<casters::Number>({"1", "1.5", "null", R"("1")"});
    check_read<std::chrono::seconds>({"5",
                                      "-5",
                                      {"5.0", integer_only},
                                      "18446744073709551615",
                                      "9223372036854775807",
                                      "-9223372036854775808",
                                      "1e308",
                                      R"("5")"});
    check_read<std::chrono::duration<std::uint8_t>>({"255", "256", "-1"});
    check_read<std::chrono::duration<double>>({"5", "1.5", R"("5")"});
    check_read<casters::Legacy>({R"({"p":null,"c":1,"n":1.5,"s":3})", R"({"p":1,"c":1,"n":1,"s":3})",
                                 R"({"p":null,"c":"x","n":1,"s":3})", R"({"p":null,"c":1,"n":1,"s":0.5})"});
    EXPECT_EQ(schema<int*>(), R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"null"})");
    // the generator visits no field that the read and the write leave out
    check<casters::Skipping>({R"({"a":1})", R"({"a":1,"f":1})"});
    check<casters::Unlisted>({R"({"a":1})", R"({"a":1,"p":1})"});
    EXPECT_FALSE(definition<casters::Skipping>(true)["properties"].contains("f"));
    EXPECT_FALSE(definition<casters::Unlisted>(true)["properties"].contains("p"));
}

TEST(Schema, CasterPresenceType)
{
    namespace casters = schema_test::casters;
    using casters::PresentField;
    using optional = std::optional<int>;
    using plain = PresentField<optional>;
    using held = PresentField<casters::Present<optional>>;
    using returned = PresentField<casters::PresentReturned<optional>>;
    using nested = PresentField<casters::Present<casters::Present<optional>>>;
    const std::initializer_list<doc> docs = {R"({"a":1})", doc(R"({"a":1,"b":null})", lenient_null), R"({"a":1,"b":2})",
                                             R"({"a":1,"b":"x"})", R"({"b":2})"};
    check<held>(docs);
    check<returned>(docs);
    check<nested>(docs);
    check<PresentField<casters::PresentAny>>(docs);
    check<PresentField<casters::PresentInside>>(docs);
    const std::initializer_list<doc> values = {R"({"a":1})", R"({"a":1,"b":null})", R"({"a":1,"b":2})"};
    check<PresentField<casters::Present<int>>>(values);
    check<PresentField<casters::Present<std::optional<optional>>>>(values);
    EXPECT_EQ(definition<held>(false), definition<plain>(false));
    EXPECT_EQ(definition<returned>(false), definition<plain>(false));
    EXPECT_EQ(definition<nested>(false), definition<plain>(false));
    // the write can give null, without `should_omit` or if it keeps an empty value
    const auto check_written = []<typename T>(const T& t) {
        const auto written = compile(checked_schema(yyjson::json_schema<T>(yyjson::write_direction)));
        const auto text = std::string(yyjson::write(t));
        EXPECT_EQ(text, R"({"a":1,"b":null})");
        EXPECT_TRUE(written.is_valid(json::parse(text)));
    };
    check_written(returned());
    check_written(PresentField<casters::PresentTouched>{1, {std::nullopt, true}});
    check<PresentField<casters::PresentTouched>>(docs);
}

// NOLINTEND
