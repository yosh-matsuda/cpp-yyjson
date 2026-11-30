#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>

#include "cpp_yyjson.hpp"

// NOLINTBEGIN

// A struct of a thousand fields registered with `VISITABLE_STRUCT`, as a type generated from a large schema has.
// It is in a file of its own because it takes a while to compile.  At this size the key table exceeds the
// number of steps that clang allows a constant expression if it is sorted, the direct reader exceeds the
// template depth of GCC if it joins its parts one by one, and the direct writer takes GCC a time that grows
// with the square of the number of fields if it writes them in one function.
#define MANY_10(f, p) f(p##0) f(p##1) f(p##2) f(p##3) f(p##4) f(p##5) f(p##6) f(p##7) f(p##8) f(p##9)
#define MANY_100(f, p)                                                                                              \
    MANY_10(f, p##0)                                                                                                \
    MANY_10(f, p##1)                                                                                                \
    MANY_10(f, p##2)                                                                                                \
    MANY_10(f, p##3)                                                                                                \
    MANY_10(f, p##4)                                                                                                \
    MANY_10(f, p##5)                                                                                                \
    MANY_10(f, p##6)                                                                                                \
    MANY_10(f, p##7)                                                                                                \
    MANY_10(f, p##8)                                                                                                \
    MANY_10(f, p##9)
#define MANY_1000(f)                                                                                                \
    MANY_100(f, v0)                                                                                                 \
    MANY_100(f, v1)                                                                                                 \
    MANY_100(f, v2)                                                                                                 \
    MANY_100(f, v3)                                                                                                 \
    MANY_100(f, v4)                                                                                                 \
    MANY_100(f, v5)                                                                                                 \
    MANY_100(f, v6)                                                                                                 \
    MANY_100(f, v7)                                                                                                 \
    MANY_100(f, v8)                                                                                                 \
    MANY_100(f, v9)
#define MANY_MEMBER(x) int x = 0;
#define MANY_PAIR(x) (x, "k" #x),
namespace
{
struct ThousandFields
{
    MANY_1000(MANY_MEMBER)
    std::string last;
    bool operator==(const ThousandFields&) const = default;
};
}  // namespace
VISITABLE_STRUCT(ThousandFields, MANY_1000(MANY_PAIR) last);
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
#define MANY_NAME(x) x,
VISITABLE_STRUCT(ConstrainedFields, MANY_100(MANY_NAME, w0) MANY_100(MANY_NAME, w1) MANY_100(MANY_NAME, w2) end);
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
#undef MANY_NAME
#undef MANY_PAIR
#undef MANY_MEMBER
#undef MANY_1000
#undef MANY_100
#undef MANY_10

TEST(ThousandFields, ReadAndWrite)
{
    static_assert(yyjson::visit_struct<ThousandFields>::field_count == 1001);
    auto many = ThousandFields{};
    many.v000 = 1;
    many.v500 = 2;
    many.v999 = 3;
    many.last = "end";

    // every field is written under the key of its pair, in the order of the macro
    const auto json = std::string(yyjson::write(many));
    EXPECT_TRUE(json.starts_with(R"({"kv000":1,"kv001":0,)")) << json.substr(0, 40);
    EXPECT_NE(json.find(R"(,"kv499":0,"kv500":2,"kv501":0,)"), std::string::npos);
    EXPECT_TRUE(json.ends_with(R"(,"kv998":0,"kv999":3,"last":"end"})")) << json.substr(json.size() - 40);
    EXPECT_EQ(std::string(yyjson::object(many).write()), json);
    EXPECT_EQ(std::string(yyjson::write(ThousandFields(many))), json);

    EXPECT_EQ(yyjson::read<ThousandFields>(json), many);
    EXPECT_EQ(yyjson::read(json).cast<ThousandFields>(), many);

    // keys out of order are found among the keys of the same length, and a member name is not a key
    const auto shuffled = R"({"last":"x","kv999":7,"v500":4,"kv000":8,"kv500":9})";
    auto expected = ThousandFields{};
    expected.v000 = 8;
    expected.v500 = 9;
    expected.v999 = 7;
    expected.last = "x";
    EXPECT_EQ(yyjson::read<ThousandFields>(shuffled), expected);
    EXPECT_EQ(yyjson::read(shuffled).cast<ThousandFields>(), expected);

    // `merge_into` keeps the fields whose keys are missing
    yyjson::merge_into(R"({"kv001":5,"kv998":6})", many);
    EXPECT_EQ(many.v000, 1);
    EXPECT_EQ(many.v001, 5);
    EXPECT_EQ(many.v998, 6);
    EXPECT_EQ(many.v999, 3);
    EXPECT_EQ(many.last, "end");
}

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

TEST(ThousandFields, ArrayOfFields)
{
    auto fields = ArrayFields{};
    fields.end = 7;
    const auto json = std::string(yyjson::write(fields));
    EXPECT_EQ(yyjson::read<ArrayFields>(json).end, 7);
    EXPECT_EQ(yyjson::read(json).cast<ArrayFields>().end, 7);
}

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
