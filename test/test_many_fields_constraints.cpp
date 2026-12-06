#include <gtest/gtest.h>

#include "cpp_yyjson.hpp"
#include "test_many_fields_macros.hpp"

// NOLINTBEGIN

// a struct of more fields than a fold expression of clang before 22 takes, with a keyword of a field, which a
// variant looks for in every field to tell whether it calls code of the program
namespace
{
    struct ConstrainedFields
    {
        MANY_100(MANY_MEMBER, w0)
        MANY_100(MANY_MEMBER, w1)
        MANY_100(MANY_MEMBER, w2)
        int end = 0;
    };
}  // namespace
template <>
inline constexpr auto yyjson::annotations<ConstrainedFields> =
    yyjson::annotate(yyjson::field("w000", yyjson::minimum(0)));
VISITABLE_STRUCT(ConstrainedFields, MANY_100(MANY_NAME, w0) MANY_100(MANY_NAME, w1) MANY_100(MANY_NAME, w2) end);

TEST(ThousandFields, VariantOfConstrainedFields)
{
    using fields_or_int = std::variant<ConstrainedFields, int>;
    EXPECT_EQ(yyjson::read<fields_or_int>("1").index(), 1U);
    const auto fields = yyjson::read<fields_or_int>(R"({"w000":2,"w299":3})");
    ASSERT_EQ(fields.index(), 0U);
    EXPECT_EQ(std::get<0>(fields).w000, 2);
    EXPECT_EQ(std::get<0>(fields).w299, 3);
    EXPECT_THROW((void)yyjson::read<ConstrainedFields>(R"({"w000":-1})"), yyjson::bad_cast);
}

TEST(ThousandFields, ChecksOfConstrainedFields)
{
    auto fields = ConstrainedFields{};
    fields.w299 = 5;
    EXPECT_NO_THROW(yyjson::validate(fields));
    const auto json = std::string(yyjson::write(fields, yyjson::with_validation));
    yyjson::merge_into(R"({"w001":3})", fields);
    EXPECT_EQ(fields.w001, 3);
    EXPECT_EQ(fields.w299, 5);
    EXPECT_THROW(yyjson::merge_into(R"({"w000":-1})", fields), yyjson::bad_cast);
    fields.w000 = -1;
    EXPECT_THROW(yyjson::validate(fields), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<ConstrainedFields>(json).w299, 5);
}

// NOLINTEND
