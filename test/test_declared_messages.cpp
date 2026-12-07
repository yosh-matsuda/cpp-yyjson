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
inline constexpr auto yyjson::annotations<declared_messages::Position> =
    yyjson::annotate(yyjson::as_array, yyjson::field("x", yyjson::required));
template <>
inline constexpr auto yyjson::annotations<declared_messages::Dynamic> = yyjson::annotate(
    yyjson::field("patterns", yyjson::pattern_properties("^p")), yyjson::field("rest", yyjson::extra_keys));

namespace declared_messages
{
    void check(auto operation, std::string_view message, yyjson::error_kind kind, std::string_view keyword,
               std::string_view path, std::optional<yyjson::text_position> pos)
    {
        try
        {
            operation();
            FAIL() << "expected bad_cast";
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.message(), message);
            EXPECT_TRUE(std::string_view(e.what()).starts_with(e.message()));
            EXPECT_EQ(e.kind(), kind);
            EXPECT_EQ(e.keyword(), keyword);
            EXPECT_EQ(e.path(), path);
            EXPECT_EQ(e.position(), pos);
        }
    }

    template <typename T>
    void reads(std::string_view json, std::string_view message, yyjson::error_kind kind, std::string_view keyword = {},
               std::string_view path = {}, std::size_t offset = 0)
    {
        check([&] { (void)yyjson::read<T>(json); }, message, kind, keyword, path,
              yyjson::text_position{1, offset + 1, offset});
        check([&] { (void)yyjson::read(json).template cast<T>(); }, message, kind, keyword, path, {});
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
