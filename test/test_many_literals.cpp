#include <gtest/gtest.h>
#include <jsoncons/json.hpp>
#include "cpp_yyjson_schema.hpp"

namespace many_literals
{
    template <std::size_t I>
    inline constexpr char digits[] = {char('0' + I / 100), char('0' + I / 10 % 10), char('0' + I % 10), '\0'};

    template <std::size_t... Is>
    consteval auto enumeration(std::index_sequence<Is...>)
    {
        return yyjson::enum_(digits<Is>...);
    }

    template <std::size_t... Is>
    consteval auto examples(std::index_sequence<Is...>)
    {
        return yyjson::examples("7", (void(Is), "1")..., std::string_view("42"), "123");
    }

    template <std::size_t... Is>
    consteval bool large_enumeration(std::index_sequence<Is...>)
    {
        const auto values = yyjson::enum_((void(Is), "x")..., "end");
        return values.text(sizeof...(Is)) == "end";
    }
    static_assert(large_enumeration(std::make_index_sequence<2999>()));

    struct Model
    {
        std::string code;
        int number;
    };

}  // namespace many_literals

template <>
inline constexpr auto yyjson::annotations<many_literals::Model> = yyjson::annotate(
    yyjson::schema_name("Model"), yyjson::field("code", many_literals::enumeration(std::make_index_sequence<300>())),
    yyjson::field("number", many_literals::examples(std::make_index_sequence<297>())));

TEST(ManyLiterals, ReadWriteValidateAndSchema)
{
    using many_literals::Model;
    const auto json = R"({"code":"299","number":17})";
    auto model = yyjson::read<Model>(json);
    EXPECT_EQ(model.code, "299");
    EXPECT_EQ(yyjson::write(model, yyjson::with_validation), json);
    model.code = "300";
    EXPECT_THROW(yyjson::validate(model), yyjson::bad_cast);

    const auto schema = jsoncons::json::parse(yyjson::json_schema<Model>().write());
    const auto& fields = schema.at("$defs").at("Model").at("properties");
    const auto& values = fields.at("code").at("enum");
    ASSERT_EQ(values.size(), 300U);
    EXPECT_EQ(values.at(299).as<std::string>(), "299");
    const auto& examples = fields.at("number").at("examples");
    ASSERT_EQ(examples.size(), 300U);
    EXPECT_EQ(examples.at(0).as<int>(), 7);
    EXPECT_EQ(examples.at(297).as<int>(), 1);
    EXPECT_EQ(examples.at(298).as<int>(), 42);
    EXPECT_EQ(examples.at(299).as<int>(), 123);
}

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
namespace many_literals
{
    struct ViewCaster
    {
        static int from_json(yyjson::json_view v) { return static_cast<int>(v.as_array()->size()); }
    };

    struct Viewed
    {
        yyjson::with_caster<int, ViewCaster> code;
    };

    template <std::size_t... Is>
    consteval auto arrays(std::index_sequence<Is...>)
    {
        return yyjson::enum_((void(Is), yyjson::json_text("[]"))..., yyjson::json_text("[42]"));
    }
}  // namespace many_literals

template <>
inline constexpr auto yyjson::annotations<many_literals::Viewed> =
    yyjson::annotate(yyjson::field("code", many_literals::arrays(std::make_index_sequence<299>())));

TEST(ManyLiterals, ReadThroughViewCaster)
{
    using many_literals::Viewed;
    struct OuterCaster
    {
        static Viewed from_json(yyjson::json_view v) { return v.cast<Viewed>(); }
    };
    using Wrapped = yyjson::with_caster<Viewed, OuterCaster>;
    EXPECT_EQ(yyjson::read<Wrapped>(R"({"code":[42]})").value.code.value, 1);
    EXPECT_THROW((void)yyjson::read<Wrapped>(R"({"code":[41]})"), yyjson::bad_cast);
}
#endif
