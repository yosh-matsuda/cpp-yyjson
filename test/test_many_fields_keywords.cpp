#include <gtest/gtest.h>

#include "cpp_yyjson.hpp"
#include "test_many_fields_macros.hpp"

// NOLINTBEGIN

namespace
{
    struct DefaultedFields
    {
        MANY_100(MANY_MEMBER, d0)
        MANY_100(MANY_MEMBER, d1)
        MANY_100(MANY_MEMBER, d2)
        int end = 0;
    };
    struct RequiredArrayFields
    {
        MANY_100(MANY_MEMBER, r0)
        MANY_100(MANY_MEMBER, r1)
        MANY_100(MANY_MEMBER, r2)
        std::optional<int> end;
    };
}  // namespace
template <>
inline constexpr auto yyjson::annotations<DefaultedFields> =
    yyjson::annotate(yyjson::field("d000", yyjson::default_, yyjson::minimum(0)));
VISITABLE_STRUCT(DefaultedFields, MANY_100(MANY_NAME, d0) MANY_100(MANY_NAME, d1) MANY_100(MANY_NAME, d2) end);
template <>
inline constexpr auto yyjson::annotations<RequiredArrayFields> =
    yyjson::annotate(yyjson::as_array, yyjson::min_items(301), yyjson::reject_missing_keys);
VISITABLE_STRUCT(RequiredArrayFields, MANY_100(MANY_NAME, r0) MANY_100(MANY_NAME, r1) MANY_100(MANY_NAME, r2) end);

TEST(ThousandFields, KeywordsOfManyFields)
{
    auto defaulted = DefaultedFields{};
    defaulted.end = 1;
    const auto json = std::string(yyjson::write(defaulted, yyjson::with_validation));
    EXPECT_EQ(json.find(R"("d000")"), std::string::npos);
    yyjson::merge_into(R"({"d001":2})", defaulted);
    EXPECT_EQ(defaulted.d001, 2);
    defaulted.d000 = -1;
    EXPECT_THROW(yyjson::validate(defaulted), yyjson::bad_cast);

    auto required = RequiredArrayFields{};
    required.end = 5;
    const auto array = std::string(yyjson::write(required, yyjson::with_validation));
    EXPECT_EQ(yyjson::read<RequiredArrayFields>(array).end, 5);
    EXPECT_EQ(yyjson::read(array).cast<RequiredArrayFields>().end, 5);
    EXPECT_THROW((void)yyjson::read<RequiredArrayFields>("[0]"), yyjson::bad_cast);
    required.end.reset();
    EXPECT_THROW(yyjson::validate(required), yyjson::bad_cast);
}

// NOLINTEND
