#include "test_pattern_matcher.hpp"

namespace declared_messages
{
    struct OmitZero
    {
        static int from_json(int n) { return n; }
        static int to_json(int n) { return n; }
        static bool should_omit(int n) { return n == 0; }
    };
    struct Penalty
    {
        yyjson::with_caster<int, OmitZero> expression{0};
        std::optional<int> sparse, dense, linear, quadratic;
    };
    struct Envelope
    {
        std::vector<Penalty> penalties;
    };
    inline constexpr char special[] = "q\"\\\n\x01é";
    struct Escaped
    {
        int field;
    };
    struct Groups
    {
        std::optional<int> field, other;
    };
    struct Dependencies
    {
        std::optional<int> a, b, field, address, zip;
        std::map<std::string, int> rest;
    };
    struct FieldDependency
    {
        Groups group;
    };
    template <int N>
    struct LongDependency
    {
        std::optional<int> field, other;
    };
    template <int N>
    struct LongGroups
    {
        std::optional<int> field, other;
    };
    template <int N>
    inline constexpr auto long_name = [] {
        std::array<char, N + 1> name{};
        std::fill_n(name.begin(), N, 'x');
        return name;
    }();
    struct Position
    {
        int x;
    };
    struct Bounds
    {
        std::uint32_t count;
        std::vector<std::int8_t> items;
        std::map<std::string, float> values;
        std::uint8_t wide;
        std::map<std::string, std::uint8_t> extra;
    };
    struct BoundedPositions
    {
        std::int8_t first;
        std::vector<std::uint8_t> tail;
    };
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    using Mixed = std::variant<std::vector<std::uint8_t>, std::map<std::string, std::uint8_t>>;
    struct MixedCaster
    {
        static Mixed from_json(yyjson::json_view value)
        {
            if (value.is_array()) return value.cast<std::variant_alternative_t<0, Mixed>>();
            return value.cast<std::variant_alternative_t<1, Mixed>>();
        }
        static const Mixed& to_json(const Mixed& v) { return v; }
    };
    struct MixedBounds
    {
        yyjson::with_caster<Mixed, MixedCaster> data;
    };
#endif
    struct ReadOnly
    {
        static int from_json(int n) { return n; }
    };
    struct MergeMap
    {
        yyjson::with_caster<int, ReadOnly> marker;
        std::map<std::string, std::uint8_t> values;
    };
    struct TransparentMap
    {
        std::map<std::string, float> values;
    };
    struct Dynamic
    {
        std::map<std::string, Escaped> patterns, rest;
    };
}  // namespace declared_messages
template <>
inline constexpr auto yyjson::annotations<declared_messages::Penalty> = yyjson::annotate(
    yyjson::required("expression"), yyjson::one_of(yyjson::required("sparse"), yyjson::required("dense")),
    yyjson::one_of(yyjson::required("linear"), yyjson::required("quadratic")));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Escaped> =
    yyjson::annotate(yyjson::field("field", yyjson::rename(declared_messages::special), yyjson::required));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Groups> =
    yyjson::annotate(yyjson::field("field", yyjson::rename(declared_messages::special)),
                     yyjson::any_of(yyjson::required(declared_messages::special), yyjson::required("other")));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Dependencies> = yyjson::annotate(
    yyjson::field("field", yyjson::rename(declared_messages::special)), yyjson::field("zip", yyjson::rename("p\t")),
    yyjson::field("rest", yyjson::extra_keys), yyjson::dependent_required("a", {"b"}),
    yyjson::dependent_required(declared_messages::special, {"address", "p\t"}));
template <>
inline constexpr auto yyjson::annotations<declared_messages::FieldDependency> =
    yyjson::annotate(yyjson::field("group", yyjson::dependent_required("other", {declared_messages::special})));
template <int N>
inline constexpr auto yyjson::annotations<declared_messages::LongDependency<N>> = yyjson::annotate(
    yyjson::field("field", yyjson::rename(std::string_view(declared_messages::long_name<N>.data(), N))),
    yyjson::field("other", yyjson::rename("\n")),
    yyjson::dependent_required("\n", {std::string_view(declared_messages::long_name<N>.data(), N)}));
template <int N>
inline constexpr auto yyjson::annotations<declared_messages::LongGroups<N>> = yyjson::annotate(
    yyjson::field("field", yyjson::rename(std::string_view(declared_messages::long_name<N>.data(), N))),
    yyjson::any_of(yyjson::required(std::string_view(declared_messages::long_name<N>.data(), N)),
                   yyjson::required("other")));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Bounds> =
    yyjson::annotate(yyjson::field("count", yyjson::maximum(4294967294u)),
                     yyjson::field("items", yyjson::items(yyjson::all_of(yyjson::minimum(-100)))),
                     yyjson::field("values", yyjson::additional_properties(yyjson::exclusive_maximum(2.5))),
                     yyjson::field("wide", yyjson::maximum(300)),
                     yyjson::field("extra", yyjson::extra_keys, yyjson::additional_properties(yyjson::maximum(12))));
template <>
inline constexpr auto yyjson::annotations<declared_messages::MergeMap> =
    yyjson::annotate(yyjson::field("values", yyjson::additional_properties(yyjson::maximum(10))));
template <>
inline constexpr auto yyjson::annotations<declared_messages::TransparentMap> = yyjson::annotate(
    yyjson::transparent, yyjson::field("values", yyjson::additional_properties(yyjson::exclusive_maximum(2.5))));
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
template <>
inline constexpr auto yyjson::annotations<declared_messages::MixedBounds> = yyjson::annotate(
    yyjson::field("data", yyjson::items(yyjson::maximum(10)), yyjson::additional_properties(yyjson::maximum(20))));
#endif
template <>
inline constexpr auto yyjson::annotations<declared_messages::BoundedPositions> =
    yyjson::annotate(yyjson::as_array, yyjson::field("first", yyjson::exclusive_minimum(-128)),
                     yyjson::field("tail", yyjson::extra_items, yyjson::items(yyjson::maximum(250))));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Position> =
    yyjson::annotate(yyjson::as_array, yyjson::field("x", yyjson::required));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Dynamic> = yyjson::annotate(
    yyjson::field("patterns", yyjson::pattern_properties("^p")), yyjson::field("rest", yyjson::extra_keys));

namespace declared_messages
{
    void check(auto operation, std::string_view message, yyjson::error_kind kind, std::string_view keyword,
               std::string_view path, std::optional<yyjson::text_position> pos, std::string_view developer_head = {})
    {
        try
        {
            operation();
            FAIL() << "expected bad_cast";
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.message(), message);
            EXPECT_TRUE(std::string_view(e.what()).starts_with(developer_head.empty() ? message : developer_head));
            EXPECT_EQ(e.kind(), kind);
            EXPECT_EQ(e.keyword(), keyword);
            EXPECT_EQ(e.path(), path);
            EXPECT_EQ(e.position(), pos);
        }
    }

    template <typename T>
    void reads(std::string_view json, std::string_view message, yyjson::error_kind kind, std::string_view keyword = {},
               std::string_view path = {}, std::size_t offset = 0, std::string_view developer_head = {})
    {
        check([&] { (void)yyjson::read<T>(json); }, message, kind, keyword, path,
              yyjson::text_position{1, offset + 1, offset}, developer_head);
        check([&] { (void)yyjson::read(json).template cast<T>(); }, message, kind, keyword, path, {}, developer_head);
    }

    TEST(DeclaredMessages, ObjectConditions)
    {
        using enum yyjson::error_kind;
        const auto example = [&](std::string_view object, const Penalty& value, std::string_view message,
                                 yyjson::error_kind kind, std::string_view kw) {
            const auto json = std::format(R"({{"penalties":[{}]}})", object);
            reads<Envelope>(json, message, kind, kw, "/penalties/0", json.find('[') + 1);
            const auto model = Envelope{{value}};
            check([&] { yyjson::validate(model); }, message, kind, kw, "/penalties/0", {});
            check([&] { (void)yyjson::write(model, yyjson::with_validation); }, message, kind, kw, "/penalties/0", {});
        };
        example("{}", {}, R"(the required key "expression" is missing)", missing_key, "");
        const auto none = R"(the object has all the keys of none of ["sparse"], ["dense"])";
        const auto many = R"(the object has all the keys of more than one of ["sparse"], ["dense"])";
        example(R"({"expression":1})", {1, {}, {}, {}, {}}, none, keyword, "oneOf");
        example(R"({"expression":1,"sparse":1,"dense":1})", {1, 1, 1, {}, {}}, many, keyword, "oneOf");
        example(R"({"expression":1,"sparse":1})", {1, 1, {}, {}, {}},
                R"(the object has all the keys of none of ["linear"], ["quadratic"])", keyword, "oneOf");
    }

    TEST(DeclaredMessages, EscapingAndLimits)
    {
        using enum yyjson::error_kind;
        reads<Escaped>(R"({"private":1})", R"(the required key "q\"\\\n\u0001é" is missing)", missing_key);
        for (const auto* key : {"private", "other"})
        {
            const auto json = std::format(R"({{"{}":{{}}}})", key);
            reads<Dynamic>(json, R"(the required key "q\"\\\n\u0001é" is missing)", missing_key, "",
                           std::string("/") + key, json.find("{}"));
        }
        reads<Groups>("{}", R"(the object has all the keys of none of ["q\"\\\n\u0001é"], ["other"])", keyword,
                      "anyOf");
        reads<LongGroups<241>>(
            "{}", "the object has all the keys of none of [\"" + std::string(241, 'x') + "\"], [\"other\"]", keyword,
            "anyOf");
        reads<LongGroups<242>>("{}", "the value satisfies none of the subschemas of anyOf", keyword, "anyOf");
        reads<Position>("[]", "a required element is missing", missing_key);
    }

    TEST(DeclaredMessages, IntegerLimits)
    {
        using enum yyjson::error_kind;
        reads<std::uint32_t>("-19", "the number is less than the minimum 0", out_of_range);
        reads<std::uint32_t>("4294967296", "the number is greater than the maximum 4294967295", out_of_range);
        reads<std::int8_t>("-129", "the number is less than the minimum -128", out_of_range);
        reads<std::uint64_t>("1.8446744073709552e19", "the number is greater than the maximum 18446744073709551615",
                             out_of_range);
        reads<float>("1e39", "the number is out of range", out_of_range);
    }

    TEST(DeclaredMessages, DeclaredOverflowBounds)
    {
        using enum yyjson::error_kind;
        constexpr auto max = "the number is greater than the maximum 4294967294";
        constexpr auto type_max = "the number is greater than the maximum 4294967295";
        constexpr auto json = R"({"count":4294967296})";
        reads<Bounds>(R"({"count":4294967295})", max, keyword, "maximum", "/count", 9);
        reads<Bounds>(json, max, out_of_range, "", "/count", 9, type_max);
        reads<Bounds>(R"({"count":1e300})", max, out_of_range, "", "/count", 9, type_max);
        reads<Bounds>(R"({"items":[0,-130]})", "the number is less than the minimum -100", out_of_range, "", "/items/1",
                      12, "the number is less than the minimum -128");
        reads<Bounds>(R"({"values":{"x":1e39}})", "the number is not less than the exclusive maximum 2.5", out_of_range,
                      "", "/values/x", 15, "the number is out of range");
        reads<Bounds>(R"({"wide":999})", "the number is greater than the maximum 255", out_of_range, "", "/wide", 8);
        reads<Bounds>(R"({"unexpected":300})", "the number is greater than the maximum 12", out_of_range, "",
                      "/unexpected", 14, "the number is greater than the maximum 255");
        reads<BoundedPositions>("[-129]", "the number is not greater than the exclusive minimum -128", out_of_range, "",
                                "/0", 1, "the number is less than the minimum -128");
        reads<BoundedPositions>("[1,256]", "the number is greater than the maximum 250", out_of_range, "", "/1", 3,
                                "the number is greater than the maximum 255");
        auto value = Bounds{};
        check([&] { yyjson::read_into(json, value); }, max, out_of_range, "", "/count", yyjson::text_position{1, 10, 9},
              type_max);
        check([&] { yyjson::merge_into(json, value); }, max, out_of_range, "", "/count", {}, type_max);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
        reads<MixedBounds>(R"({"data":{"0":300}})", "the number is greater than the maximum 20", out_of_range, "",
                           "/data/0", 13, "the number is greater than the maximum 255");
#endif
        auto map = MergeMap{};
        check([&] { yyjson::merge_into(R"({"values":{"x":300}})", map); },
              "the object has a value that does not satisfy additionalProperties", keyword, "additionalProperties",
              "/values", {});
        auto transparent = TransparentMap{{{"nan", std::numeric_limits<float>::quiet_NaN()}}};
        check([&] { yyjson::merge_into(R"({"x":1e39})", transparent); },
              "the number is not less than the exclusive maximum 2.5", out_of_range, "", "/x",
              yyjson::text_position{1, 6, 5}, "the number is out of range");
    }

    TEST(DeclaredMessages, StructDependencies)
    {
        constexpr auto kw = yyjson::error_kind::keyword;
        constexpr auto msg = R"(the object has "q\"\\\n\u0001é" but does not have all required keys ["address", "p\t"])";
        constexpr auto json = R"({"a":1,"b":2,"q\"\\\n\u0001é":3,"address":4,"private":5})";
        reads<Dependencies>(json, msg, kw, "dependentRequired");
        reads<Dependencies>(R"({"a":1,"q\"\\\n\u0001é":3})", R"(the object has "a" but does not have all required keys ["b"])",
                            kw, "dependentRequired");
        reads<std::vector<Dependencies>>(std::format("[{}]", json), msg, kw, "dependentRequired", "/0", 1);
        auto value = Dependencies{};
        check([&] { yyjson::read_into(json, value); }, msg, kw, "dependentRequired", "", yyjson::text_position{1, 1, 0});
        value = {1, 2, 3, 4, 5, {{"private", 6}}};
        check([&] { yyjson::merge_into(R"({"p\t":null})", value); }, msg, kw, "dependentRequired", "", {});
        value.zip.reset();
        check([&] { yyjson::validate(value); }, msg, kw, "dependentRequired", "", {});
        check([&] { (void)yyjson::write(value, yyjson::with_validation); }, msg, kw, "dependentRequired", "", {});
    }

    TEST(DeclaredMessages, DependencyLimitsAndScope)
    {
        constexpr auto kw = yyjson::error_kind::keyword;
        constexpr auto generic = "the object does not have all the keys that dependentRequired requires";
        reads<LongDependency<246>>(R"({"\n":1})",
                                   R"(the object has "\n" but does not have all required keys [")" +
                                       std::string(246, 'x') + R"("])",
                                   kw, "dependentRequired");
        reads<LongDependency<247>>(R"({"\n":1})", generic, kw, "dependentRequired");
        reads<FieldDependency>(R"({"group":{"other":1}})", generic, kw, "dependentRequired", "/group", 9);
    }
}  // namespace declared_messages
