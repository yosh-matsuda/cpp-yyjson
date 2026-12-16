#include "test_common.hpp"

#if __has_include(<boost/container/small_vector.hpp>)
#include <boost/container/small_vector.hpp>
#include <boost/container/vector.hpp>
#endif

namespace
{
    template <typename T>
    class Storage
    {
        std::list<T> values;

    public:
        using value_type = T;
        void push_back(T value) { values.push_back(std::move(value)); }
        auto begin() const { return values.begin(); }
        auto end() const { return values.end(); }
    };

    struct Derived : std::vector<bool>
    {
    };

    template <typename T>
    class AppendOnly
    {
        std::vector<T> values;

    public:
        using value_type = T;
        auto begin() const { return values.begin(); }
        auto end() const { return values.end(); }
        void push_back(T value) { values.push_back(std::move(value)); }
        T& emplace_back() { return values.emplace_back(); }
        void erase(typename std::vector<T>::const_iterator first, typename std::vector<T>::const_iterator last)
        {
            values.erase(first, last);
        }
    };

    TEST(RangeDispatch, UsesOnlyAvailableInsertionOperations)
    {
        using V = std::variant<int, std::string>;
        auto value = yyjson::read<AppendOnly<V>>(R"([1,"two"])");
        EXPECT_TRUE(std::ranges::equal(value, std::vector<V>{1, "two"}));
        yyjson::read_into(R"(["new"])", value);
        EXPECT_TRUE(std::ranges::equal(value, std::vector<V>{"new"}));
        yyjson::merge_into("[3]", value);
        EXPECT_TRUE(std::ranges::equal(value, std::vector<V>{3}));
        const auto strings = yyjson::read<AppendOnly<std::string>>(R"(["one","two"])");
        EXPECT_TRUE(std::ranges::equal(strings, std::array{"one", "two"}));
    }

    class Members
    {
        std::list<std::pair<std::string, int>> entries;

    public:
        auto begin() const { return entries.begin(); }
        auto end() const { return entries.end(); }
        void emplace_back(std::string_view key, int value) { entries.emplace_back(key, value); }
    };

    TEST(RangeDispatch, ReadsUnsizedObjectRange)
    {
        constexpr auto json = R"({"a":1,"b":2})";
        const auto members = yyjson::read<Members>(json);
        EXPECT_TRUE(std::ranges::equal(members, std::vector<std::pair<std::string, int>>{{"a", 1}, {"b", 2}}));
        EXPECT_THROW((void)yyjson::read<Members>(R"({"a":1,"a":2})", yyjson::reject_duplicates), yyjson::bad_cast);
    }

    class Strings
    {
        std::vector<std::string> values;

    public:
        using value_type = std::string;
        auto begin() const { return values.begin(); }
        auto end() const { return values.end(); }
        void push_back(std::string s) { values.push_back(std::move(s)); }
        void reserve(std::size_t n) { values.reserve(n); }
        auto capacity() const { return values.capacity(); }
    };

    TEST(RangeDispatch, ReadsReservableStringsWithoutMemberSize)
    {
        const auto result = yyjson::read<Strings>(R"(["one","two"])");
        EXPECT_TRUE(std::ranges::equal(result, std::array{"one", "two"}));
    }

    template <typename F>
    struct Result
    {
        std::vector<int> spins;
        F flags;
    };

    template <typename F>
    void check_range()
    {
        using R = Result<F>;
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
        EXPECT_FALSE(yyjson::reader::detail::direct_reader::reads_documents<R>);
#endif
        auto value = yyjson::read<R>(R"({"spins":[1,-1],"flags":[true,false]})");
        EXPECT_EQ(value.spins, (std::vector{1, -1}));
        EXPECT_TRUE(std::ranges::equal(value.flags, std::vector{true, false}));
        yyjson::merge_into(R"({"spins":[2]})", value);
        EXPECT_EQ(value.spins, (std::vector{2}));
        EXPECT_TRUE(std::ranges::equal(value.flags, std::vector{true, false}));
        yyjson::read_into(R"({"spins":[3]})", value);
        EXPECT_EQ(value.spins, (std::vector{3}));
        EXPECT_EQ(value.flags.begin(), value.flags.end());
    }

    TEST(RangeDispatch, StorageFieldsReadDirectly)
    {
        check_range<std::vector<bool>>();
        check_range<Derived>();
        check_range<Storage<bool>>();
#if __has_include(<boost/container/small_vector.hpp>)
        check_range<boost::container::vector<bool>>();
        check_range<boost::container::small_vector<bool, 4>>();
#endif
    }

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    TEST(RangeDispatch, ReportsFirstInvalidElementBeforeDuplicateKey)
    {
        struct Record
        {
            Storage<int> r;
            int n;
        };
        try
        {
            (void)yyjson::read<Record>(R"({"r":[true],"n":1,"n":1})", yyjson::reject_duplicates);
            FAIL();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), yyjson::error_kind::type);
            EXPECT_EQ(e.path(), "/r/0");
            ASSERT_TRUE(e.position());
            EXPECT_EQ(e.position()->pos, 6u);
        }
    }
#endif
    struct BorrowingTail : std::vector<std::string_view>
    {
    };
    struct TailRow
    {
        int first;
        BorrowingTail tail;
    };
}  // namespace
template <>
struct yyjson::array_sink<BorrowingTail>
{
    using value_type = int;
    static void append(BorrowingTail&, int) {}
};
template <>
inline constexpr auto yyjson::annotations<TailRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("tail", yyjson::extra_items));

TEST(RangeDispatch, ExtraItemsUsesRangeElements)
{
    static_assert(yyjson::readable<BorrowingTail>);
    static_assert(!yyjson::readable<TailRow>);
    const auto doc = yyjson::read(R"([1,"tail"])");
    const auto row = doc.cast<TailRow>();
    EXPECT_EQ(row.first, 1);
    EXPECT_TRUE(std::ranges::equal(row.tail, std::array{"tail"}));
}
