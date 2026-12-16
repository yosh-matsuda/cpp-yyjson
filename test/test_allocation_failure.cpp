// A replaced global `operator new` that fails on request, in a program of its own: the replacement applies to every
// allocation of the program.
#include <gtest/gtest.h>
#include <cstdlib>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include "cpp_yyjson.hpp"

// NOLINTBEGIN
namespace
{
    // the allocations of `failing_min` to `failing_max` bytes that succeed before one fails, or -1
    std::size_t failing_min = 0;
    std::size_t failing_max = 0;
    int passing = -1;
}  // namespace

void* operator new(std::size_t n)
{
    if (passing >= 0 && n >= failing_min && n <= failing_max && passing-- == 0) throw std::bad_alloc();
    if (void* p = std::malloc(n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept
{
    try
    {
        return ::operator new(n);
    }
    catch (const std::bad_alloc&)
    {
        return nullptr;
    }
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void* operator new[](std::size_t n, const std::nothrow_t& t) noexcept { return ::operator new(n, t); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

// a value whose caster throws, which makes the read check whether the text is valid JSON
struct ThrowingText
{
};
template <>
struct yyjson::caster<ThrowingText>
{
    static ThrowingText from_json(std::string_view) { throw std::logic_error("text"); }
};

TEST(AllocationFailure, CheckOfScalarRoot)
{
    // a long scalar root is copied, both to read it and to check it
    const auto json = '"' + std::string(200, 'a') + '"';
    EXPECT_THROW((void)yyjson::read<ThrowingText>(json), std::logic_error);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    failing_min = json.size();
    failing_max = json.size() + 2;
    passing = 1;
    EXPECT_THROW((void)yyjson::read<ThrowingText>(json), std::bad_alloc);
    EXPECT_EQ(passing, -1);
    passing = -1;
#endif
    EXPECT_THROW((void)yyjson::read<ThrowingText>(json), std::logic_error);
}
TEST(AllocationFailure, OwningStringCopy)
{
    const auto text = std::string(200, 'a');
    auto value = yyjson::read('"' + text + '"');
    static_assert(noexcept(value.as_string()));
    static_assert(!noexcept(std::move(value).as_string()));
    ASSERT_EQ(value.as_string(), text);

    failing_min = text.size();
    failing_max = std::numeric_limits<std::size_t>::max();
    passing = 0;
    EXPECT_THROW((void)std::move(value).as_string(), std::bad_alloc);
    passing = -1;
}
namespace
{
    template <typename F>
    void fail_next_new(F operation, int skip = 0)
    {
        struct reset
        {
            ~reset() { passing = -1; }
        } guard;
        failing_min = 0;
        failing_max = std::numeric_limits<std::size_t>::max();
        passing = skip;
        operation();
    }

    template <typename T>
    constexpr bool dom_move_traits = std::is_nothrow_move_constructible_v<T> && !std::is_nothrow_move_assignable_v<T>;
    static_assert(dom_move_traits<yyjson::value> && dom_move_traits<yyjson::array> && dom_move_traits<yyjson::object>);
    static_assert(dom_move_traits<yyjson::writer::value_ref> && dom_move_traits<yyjson::writer::array_ref> &&
                  dom_move_traits<yyjson::writer::object_ref>);

    template <typename Dest, typename F>
    void check_foreign_link(Dest dst, F insert)
    {
        const std::string before(dst.write());
        {
            yyjson::value child(std::vector<int>{7});
            EXPECT_THROW(fail_next_new([&] { insert(dst, child); }), std::bad_alloc);
            EXPECT_EQ(child.write(), "[7]");
            yyjson::array parent;
            parent.emplace_back(child);
            child = 9;
            EXPECT_EQ(parent.write(), "[9]");
        }
        EXPECT_EQ(dst.write(), before);
    }
}  // namespace

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(AllocationFailure, ChunkedString)
{
    const std::string text(1024 * 1024, '\n');
    std::size_t bytes = 0;
    fail_next_new([&] {
        failing_min = text.size();
        yyjson::write_to(text, [&](std::string_view chunk) { bytes += chunk.size(); });
    });
    EXPECT_EQ(bytes, 2 * text.size() + 2);
}
#endif

TEST(AllocationFailure, ForeignWriterLinks)
{
    check_foreign_link(yyjson::array{}, [](auto& dst, auto& v) { dst.emplace_back(v); });
    check_foreign_link(yyjson::array{}, [](auto& dst, auto& v) { dst.emplace_back_no_iter(std::move(v)); });
    check_foreign_link(yyjson::array{}, [](auto& dst, auto& v) { dst.emplace_front(v); });
    check_foreign_link(yyjson::array{}, [](auto& dst, auto& v) { dst.emplace(0, v); });
    check_foreign_link(yyjson::object{}, [](auto& dst, auto& v) { dst.emplace("k", v); });
    check_foreign_link(yyjson::object{}, [](auto& dst, auto& v) { dst.emplace_no_iter("k", std::move(v)); });
    check_foreign_link(yyjson::value(41), [](auto& dst, auto& v) { dst = v; });
    check_foreign_link(yyjson::value(41), [](auto& dst, auto& v) { dst = std::move(v); });
}

TEST(AllocationFailure, ListRetainsAllChildrenBeforeLinking)
{
    yyjson::object dst;
    for (auto key : {"a", "b", "c"}) dst.emplace(key, yyjson::value(0));
    const std::string before(dst.write());
    {
        yyjson::value a(1), b(2);
        std::initializer_list<yyjson::value> values{a, b, a};
        std::initializer_list<yyjson::key_value_pair> pairs{{"a", a}, {"b", b}};
        bool inserted = true;
        EXPECT_NO_THROW(fail_next_new([&] { inserted = dst.try_emplace("a", values).second; }));
        EXPECT_FALSE(inserted);
        EXPECT_THROW(fail_next_new([&] { dst.try_emplace("new", values); }), std::bad_alloc);
        EXPECT_THROW(fail_next_new([&] { dst.emplace("new", pairs, yyjson::copy_string); }), std::bad_alloc);
        yyjson::array linked;
        linked.emplace_back(values, yyjson::copy_string);
        a = 3;
        b = 4;
        EXPECT_EQ(linked.write(), "[[3,4,1]]");
    }
    EXPECT_EQ(dst.write(), before);
}

TEST(AllocationFailure, NewOwnerFromTupleList)
{
    for (int skip = 0;; ++skip)
    {
        yyjson::value child(7);
        std::initializer_list<std::tuple<std::string_view, yyjson::value>> members{{"k", child}};
        try
        {
            fail_next_new([&] { (void)yyjson::object(members); }, skip);
            break;
        }
        catch (const std::bad_alloc&)
        {
            yyjson::array parent;
            parent.emplace_back(child);
            child = 9;
            EXPECT_EQ(parent.write(), "[9]");
        }
    }
}

TEST(AllocationFailure, MoveAssignForeignReferences)
{
    yyjson::array destination;
    destination.emplace_back(1);
    {
        yyjson::array source;
        source.emplace_back(std::vector<int>{7});
        EXPECT_THROW(fail_next_new([&] { destination[0] = source[0]; }), std::bad_alloc);
        EXPECT_EQ(source.write(), "[[7]]");
    }
    EXPECT_EQ(destination.write(), "[1]");
}

TEST(AllocationFailure, OwningWriterConversions)
{
    yyjson::value a(std::vector<int>{1}), o(std::map<std::string, int>{{"k", 2}});
    auto borrowed = *a.as_array();
    const auto ref = borrowed[0];
    auto input = yyjson::read("3");
    yyjson::array owner(std::vector<int>{4});
    static_assert(!std::is_nothrow_constructible_v<yyjson::value, yyjson::array&&>);
    static_assert(!noexcept(std::move(a).as_array()) && !noexcept(std::move(o).as_object()));
    static_assert(noexcept(std::move(borrowed[0]).as_array()));
    static_assert(!std::is_nothrow_constructible_v<yyjson::array, yyjson::writer::array_ref&>);
    EXPECT_THROW(fail_next_new([&] { (void)yyjson::array(borrowed); }), std::bad_alloc);
    EXPECT_THROW(fail_next_new([&] { (void)yyjson::value(ref); }), std::bad_alloc);
    EXPECT_THROW(fail_next_new([&] { (void)yyjson::value(input); }), std::bad_alloc);
    EXPECT_THROW(fail_next_new([&] { (void)yyjson::value(std::move(owner)); }), std::bad_alloc);
    EXPECT_THROW(fail_next_new([&] { (void)std::move(a).as_array(); }), std::bad_alloc);
    EXPECT_THROW(fail_next_new([&] { (void)std::move(o).as_object(); }), std::bad_alloc);
    EXPECT_EQ(a.write(), "[1]");
    EXPECT_EQ(o.write(), R"({"k":2})");
    EXPECT_EQ(owner.write(), "[4]");
}
// NOLINTEND
