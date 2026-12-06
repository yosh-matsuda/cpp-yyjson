#include <gtest/gtest.h>

#include "cpp_yyjson.hpp"
#include "test_many_fields_macros.hpp"

// NOLINTBEGIN

namespace
{
    struct ArrayFields
    {
        MANY_100(MANY_MEMBER, a0)
        MANY_100(MANY_MEMBER, a1)
        MANY_100(MANY_MEMBER, a2)
        int end = 0;
    };
}  // namespace
template <>
inline constexpr auto yyjson::annotations<ArrayFields> = yyjson::annotate(yyjson::as_array);
VISITABLE_STRUCT(ArrayFields, MANY_100(MANY_NAME, a0) MANY_100(MANY_NAME, a1) MANY_100(MANY_NAME, a2) end);

TEST(ThousandFields, ArrayOfFields)
{
    auto fields = ArrayFields{};
    fields.end = 7;
    const auto json = std::string(yyjson::write(fields));
    EXPECT_EQ(yyjson::read<ArrayFields>(json).end, 7);
    EXPECT_EQ(yyjson::read(json).cast<ArrayFields>().end, 7);
}

// NOLINTEND
