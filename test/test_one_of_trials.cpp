#include <gtest/gtest.h>
#include "cpp_yyjson.hpp"

namespace trials
{
    struct Retained
    {
        yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set{1, 2}};
    };
    struct Bomb
    {
        enum class Error
        {
            ordinary,
            memory,
            depth
        };
        static inline Error error = Error::ordinary;
        int v = []() -> int {
            if (error == Error::memory) throw std::bad_alloc();
            if (error == Error::depth) throw yyjson::detail::recursion_limit_error("depth");
            throw std::runtime_error("bomb");
        }();
    };
    struct Nested
    {
        int must;
        std::optional<Bomb> bomb;
    };
    struct FirstNested
    {
        Nested x;
        std::string mode;
    };
    struct LastNested
    {
        std::map<std::string, std::map<std::string, int>> x;
        std::string mode;
    };
    struct FirstRetained
    {
        yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set{1, 2}};
        std::optional<Bomb> bomb;
        std::string mode;
    };
    struct LastRetained
    {
        std::nullptr_t s;
        std::map<std::string, int> bomb;
        std::string mode;
    };
    struct LaterDefault
    {
        std::string mode;
        std::optional<int> s = []() -> int { throw std::runtime_error("later default"); }();
    };
    struct Small
    {
        std::uint8_t n;
    };
    struct Large
    {
        int n;
        int b;
    };
    inline int constructions;
    struct Throws
    {
        int t = []() -> int { throw std::runtime_error("constructor"); }();
    };
    struct Counts
    {
        int t = ++constructions;
    };
    struct Selected
    {
        int n;
        std::optional<int> observed = constructions;
    };
    template <std::size_t I>
    struct Object
    {
        int key;
    };
}  // namespace trials

template <>
inline constexpr auto yyjson::annotations<trials::Retained> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
template <>
inline constexpr auto yyjson::annotations<trials::FirstNested> =
    yyjson::annotate(yyjson::field("mode", yyjson::const_("A")));
template <>
inline constexpr auto yyjson::annotations<trials::LastNested> =
    yyjson::annotate(yyjson::field("mode", yyjson::const_("B")));
template <>
inline constexpr auto yyjson::annotations<trials::FirstRetained> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)), yyjson::field("mode", yyjson::const_("x")));
template <>
inline constexpr auto yyjson::annotations<trials::LastRetained> =
    yyjson::annotate(yyjson::field("mode", yyjson::const_("y")));
template <>
inline constexpr auto yyjson::annotations<trials::LaterDefault> =
    yyjson::annotate(yyjson::field("mode", yyjson::const_("y")));
template <std::size_t I>
inline constexpr auto yyjson::annotations<trials::Object<I>> =
    yyjson::annotate(yyjson::field("key", yyjson::const_(I)));

namespace trials
{
    using namespace std::string_view_literals;
    using yyjson::one_of_variant;
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    using yyjson::reader::detail::direct_read_unsupported;
    using yyjson::reader::detail::direct_reader;
    template <typename T>
    T direct(std::string_view json, yyjson::ReadFlag flag = yyjson::ReadFlag::NoFlag)
    {
        const char* first;
        const char* last;
        const auto root = direct_reader::find_root(json, flag, first, last);
        return direct_reader(root, first, last, flag).read_root<T>();
    }
#endif

    TEST(OneOfTrials, RetainedNull)
    {
        using Map = std::map<std::string, std::optional<int>>;
        using Outer = std::variant<one_of_variant<Retained, int>, Map>;
        using Ambiguous = one_of_variant<Retained, Map>;
        const auto j = R"({"s":null})"sv;
        const auto dom = yyjson::read(j).cast<Outer>();
        const auto value = yyjson::read<Outer>(j);
        ASSERT_EQ(dom.index(), 0u);
        ASSERT_EQ(value.index(), 0u);
        ASSERT_EQ(std::get<0>(dom).index(), 0u);
        ASSERT_EQ(std::get<0>(value).index(), 0u);
        EXPECT_EQ(*std::get<0>(std::get<0>(dom)).s, (std::set{1, 2}));
        EXPECT_EQ(*std::get<0>(std::get<0>(value)).s, *std::get<0>(std::get<0>(dom)).s);
        EXPECT_THROW((void)yyjson::read(j).cast<Ambiguous>(), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read<Ambiguous>(j), yyjson::bad_cast);
    }

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    TEST(OneOfTrials, RangeFailuresAndPrefilters)
    {
        using Numbers = one_of_variant<Small, Large>;
        using Narrow = std::variant<one_of_variant<std::uint8_t, std::string>, int>;
        using Int = std::variant<Numbers, int>;
        using Map = std::variant<Numbers, std::map<std::string, int>>;
        const auto j = R"({"n":300,"b":1})"sv;
        EXPECT_THROW((void)direct<Numbers>(j), direct_read_unsupported);
        EXPECT_EQ(yyjson::read<Numbers>(j).index(), 1u);
        EXPECT_THROW((void)direct<Narrow>("300"), direct_read_unsupported);
        EXPECT_EQ(yyjson::read<Narrow>("300").index(), 1u);
        EXPECT_EQ(direct<Int>("300").index(), 1u);
        EXPECT_EQ(direct<Map>(R"({"k":1})").index(), 1u);
#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
        using Real = one_of_variant<double, std::string>;
        EXPECT_THROW((void)direct<Real>("1e309", yyjson::ReadFlag::AllowInfAndNan), direct_read_unsupported);
        EXPECT_TRUE(std::isinf(std::get<0>(yyjson::read<Real>("1e309", yyjson::ReadFlag::AllowInfAndNan))));
#endif

        using Pair = std::variant<Large, int>;
        const auto missing = R"({"n":1})"sv;
        EXPECT_EQ(yyjson::read(missing).cast<Pair>().index(), 0u);
        const char* first;
        const char* last;
        const auto flag = yyjson::ReadFlag::NoFlag;
        const auto root = direct_reader::find_root(missing, flag, first, last);
        const auto strict = yyjson::detail::exact_policy_scope(yyjson::detail::missing_keys_policy);
        auto reader = direct_reader(root, first, last, flag);
        const auto permissive = yyjson::detail::exact_policy_scope(0);
        EXPECT_THROW((void)reader.read_root<Pair>(), yyjson::bad_cast);
    }
#endif

    TEST(OneOfTrials, ChecksMissingKeysBeforeConstructingMembers)
    {
        using NestedChoice = one_of_variant<FirstNested, LastNested>;
        const auto missing = R"({"x":{"bomb":{"v":1}},"mode":"B"})"sv;
        EXPECT_EQ(yyjson::read(missing).cast<NestedChoice>().index(), 1u);
        EXPECT_EQ(yyjson::read<NestedChoice>(missing).index(), 1u);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
        Bomb::error = Bomb::Error::memory;
        EXPECT_THROW((void)direct<NestedChoice>(missing), std::bad_alloc);
        Bomb::error = Bomb::Error::depth;
        EXPECT_THROW((void)direct<NestedChoice>(missing), yyjson::detail::recursion_limit_error);
        Bomb::error = Bomb::Error::ordinary;
#endif
    }

    TEST(OneOfTrials, PreservesAnExceptionFromAnEarlierAlternative)
    {
        using Choice = one_of_variant<FirstRetained, LastRetained>;
        const auto hidden = R"({"s":null,"bomb":{"v":1},"mode":"y"})"sv;
        auto expect_bomb = [](auto read) {
            try
            {
                (void)read();
                ADD_FAILURE() << "expected the initializer to throw";
            }
            catch (const std::runtime_error& e)
            {
                EXPECT_STREQ(e.what(), "bomb");
            }
        };
        expect_bomb([&] { return yyjson::read(hidden).cast<Choice>(); });
        expect_bomb([&] { return yyjson::read<Choice>(hidden); });
    }

    TEST(OneOfTrials, SkipsAnExceptionFromALaterAlternative)
    {
        using Earlier = one_of_variant<FirstRetained, LaterDefault>;
        EXPECT_EQ(yyjson::read<Earlier>(R"({"mode":"x","s":null})").index(), 0u);
    }

    TEST(OneOfTrials, ConstructsOnlyTheSelectedIndex)
    {
        []<std::size_t... Is>(std::index_sequence<Is...>) {
            using Numeric = one_of_variant<Throws, Object<Is>..., int>;
            EXPECT_EQ(yyjson::read("300").cast<Numeric>().index(), 16u);
            EXPECT_EQ(yyjson::read<Numeric>("300").index(), 16u);
        }(std::make_index_sequence<15>{});
    }

    TEST(OneOfTrials, PreservesTheSelectedFieldInitializer)
    {
        []<std::size_t... Is>(std::index_sequence<Is...>) {
            using Record = one_of_variant<Counts, Object<Is>..., Selected>;
            const auto j = R"({"n":7})"sv;
            constructions = 0;
            EXPECT_EQ(std::get<16>(yyjson::read(j).cast<Record>()).observed, 0);
            constructions = 0;
            EXPECT_EQ(std::get<16>(yyjson::read<Record>(j)).observed, 0);
        }(std::make_index_sequence<15>{});
    }
}  // namespace trials
