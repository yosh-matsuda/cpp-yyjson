#include <gtest/gtest.h>
#include "cpp_yyjson.hpp"

namespace
{
    struct BoundedSink
    {
        using value_type = int;
        static inline std::vector<int> delivered;
        void push_back(int v) { delivered.push_back(v); }
    };

#ifdef CPPYYJSON_TEST_PARSER_BYTES
    thread_local std::size_t parsed_bytes = 0;
#endif
}  // namespace

#ifdef CPPYYJSON_TEST_PARSER_BYTES
extern "C" yyjson_doc* __real_yyjson_read_opts(char*, std::size_t, yyjson_read_flag, const yyjson_alc*,
                                               yyjson_read_err*);
extern "C" yyjson_doc* __wrap_yyjson_read_opts(char* data, std::size_t size, yyjson_read_flag flag,
                                               const yyjson_alc* allocator, yyjson_read_err* error)
{
    parsed_bytes += size;
    return __real_yyjson_read_opts(data, size, flag, allocator, error);
}
#endif

template <>
inline constexpr bool yyjson::enable_array_sink<BoundedSink> = true;
template <>
inline constexpr auto yyjson::annotations<BoundedSink> =
    yyjson::annotate(yyjson::items(yyjson::minimum(0), yyjson::maximum(5)));

TEST(ArraySink, NumericItemsFailBeforeDelivery)
{
    for (const std::string_view input : {" \n [1,2,-1]", " \n [1,2,6]"})
    {
        BoundedSink::delivered.clear();
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        parsed_bytes = 0;
#endif
        try
        {
            (void)yyjson::detail::cast_text<BoundedSink>(input, yyjson::ReadFlag::NoFlag);
            FAIL();
        }
        catch (const yyjson::bad_cast& expected)
        {
            ASSERT_TRUE(BoundedSink::delivered.empty());
            ASSERT_TRUE(expected.position());
#ifdef CPPYYJSON_TEST_PARSER_BYTES
            ASSERT_GE(parsed_bytes, input.size());
            parsed_bytes = 0;
#endif
            for (const auto op : {0, 1, 2})
            {
                BoundedSink dest;
                try
                {
                    if (op == 0)
                        (void)yyjson::read<BoundedSink>(input);
                    else if (op == 1)
                        yyjson::read_into(input, dest);
                    else
                        yyjson::merge_into(input, dest);
                    FAIL();
                }
                catch (const yyjson::bad_cast& e)
                {
                    EXPECT_EQ(e.kind(), expected.kind());
                    EXPECT_EQ(e.keyword(), expected.keyword());
                    EXPECT_EQ(e.message(), expected.message());
                    EXPECT_EQ(e.path(), expected.path());
                    EXPECT_EQ(e.position(), expected.position());
                }
                EXPECT_TRUE(BoundedSink::delivered.empty());
            }
#if defined(CPPYYJSON_TEST_PARSER_BYTES) && YYJSON_VERSION_HEX >= 0x000C00
            EXPECT_EQ(parsed_bytes, 0u);
#endif
        }
    }
    EXPECT_THROW((void)yyjson::read<BoundedSink>("[6,]"), yyjson::read_error);
    EXPECT_TRUE(BoundedSink::delivered.empty());
    (void)yyjson::read<BoundedSink>("[1,2,3]");
    EXPECT_EQ(BoundedSink::delivered, (std::vector{1, 2, 3}));
}
