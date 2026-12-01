#include "test_common.hpp"

namespace null_fields
{
    using Set = std::set<int>;
    using Indirect = yyjson::indirect<std::optional<Set>>;
    template <bool Constrained>
    struct Object
    {
        Indirect s{std::in_place, Set{1, 2}};
    };
    struct Open
    {
        std::optional<int> z;
    };
    template <typename T>
    struct Holder
    {
        T t;
    };
    template <typename T>
    struct Transparent
    {
        T value;
    };
    struct Number
    {
        std::optional<int> s = 1;
    };
    template <typename T>
    struct Defaulted
    {
        T t;
    };
    inline int defaults;
    inline int make_int()
    {
        ++defaults;
        return 77;
    }
    inline Number make_number() { return Number{make_int()}; }
    template <typename T, int Min>
    struct Recorded
    {
        T s = [] {
            if constexpr (std::same_as<T, Indirect>)
                return T(std::in_place, Set{1, 2});
            else if constexpr (std::same_as<T, std::shared_ptr<Set>>)
                return std::make_shared<Set>(Set{1, 2});
            else if constexpr (std::same_as<T, std::unique_ptr<Set>>)
                return std::make_unique<Set>(Set{1, 2});
            else
                return T(Set{1, 2});
        }();
    };
}  // namespace null_fields

template <>
inline constexpr auto yyjson::annotations<null_fields::Object<true>> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
template <>
inline constexpr auto yyjson::annotations<null_fields::Number> =
    yyjson::annotate(yyjson::transparent, yyjson::field("s", yyjson::minimum(3)));
template <>
inline constexpr auto yyjson::annotations<null_fields::Defaulted<null_fields::Number>> =
    yyjson::annotate(yyjson::field("t", yyjson::default_from<null_fields::make_number>));
template <>
inline constexpr auto yyjson::annotations<null_fields::Defaulted<std::optional<int>>> =
    yyjson::annotate(yyjson::field("t", yyjson::default_from<null_fields::make_int>));
template <>
inline constexpr auto yyjson::annotations<null_fields::Transparent<double>> =
    yyjson::annotate(yyjson::transparent, yyjson::field("value", yyjson::multiple_of(0.5)));
template <typename T>
inline constexpr auto yyjson::annotations<null_fields::Transparent<T>> = yyjson::annotate(yyjson::transparent);
template <typename T, int Min>
inline constexpr auto yyjson::annotations<null_fields::Recorded<T, Min>> =
    yyjson::annotate(yyjson::transparent, yyjson::field("s", yyjson::min_items(Min)));

namespace null_fields
{
    TEST(NullFields, TransparentNullReplacesDestinationWithFactoryValue)
    {
        using Object = Defaulted<Number>;
        const auto j = R"({"t":null})";
        const auto expected = yyjson::read(j).cast<Object>().t.s;
        ASSERT_EQ(expected, 77);
        defaults = 0;
        EXPECT_EQ(yyjson::read<Object>(j).t.s, expected);
        EXPECT_EQ(defaults, 1);
        auto into = Object{Number{99}};
        yyjson::read_into(j, into);
        EXPECT_EQ(into.t.s, expected);
        auto list = std::vector{Object{Number{99}}};
        yyjson::merge_into(R"([{"t":null}])", list);
        ASSERT_EQ(list.size(), 1u);
        EXPECT_EQ(list.front().t.s, expected);
    }

    TEST(NullFields, EachNullUsesTheDefaultFactory)
    {
        const auto j = R"({"t":null,"t":5,"t":null})";
        using Bare = Defaulted<std::optional<int>>;
        using Wrapped = Defaulted<Number>;
        defaults = 0;
        EXPECT_EQ(yyjson::read(j).cast<Bare>().t, 77);
        ASSERT_EQ(defaults, 2);
        defaults = 0;
        EXPECT_EQ(yyjson::read<Bare>(j).t, 77);
        EXPECT_EQ(defaults, 2);
        auto bare = Bare{99};
        yyjson::read_into(j, bare);
        EXPECT_EQ(bare.t, 77);
        EXPECT_EQ(yyjson::read<Wrapped>(j).t.s, 77);
        auto wrapped = Wrapped{Number{99}};
        yyjson::read_into(j, wrapped);
        EXPECT_EQ(wrapped.t.s, 77);
        defaults = 0;
        EXPECT_THROW((void)yyjson::read<Bare>(j, yyjson::reject_null_as_missing), yyjson::bad_cast);
        EXPECT_EQ(defaults, 0);
    }

    TEST(NullFields, NonNullableRecordedFieldRejectsNullDirectly)
    {
        const auto j = R"({"t":null})";
        using Sets = std::variant<Holder<Recorded<Set, 2>>, Open>;
        using Numbers = std::variant<Holder<Transparent<double>>, Open>;
        EXPECT_EQ(yyjson::read(j).cast<Sets>().index(), 1u);
        EXPECT_EQ(yyjson::read(j).cast<Numbers>().index(), 1u);
        EXPECT_TRUE(expect_direct_read<Sets>(j));
        EXPECT_TRUE(expect_direct_read<Numbers>(j));
    }

    TEST(NullFields, PolicyChecksTheObjectMember)
    {
        constexpr auto j = R"({"s":null})";
        const auto check = [&]<bool Constrained> {
            using Choice = std::variant<Object<Constrained>, Open>;
            const auto dom = yyjson::read(j).cast<Choice>(yyjson::reject_null_as_missing);
            const auto value = yyjson::read<Choice>(j, yyjson::reject_null_as_missing);
            ASSERT_EQ(dom.index(), 0u);
            ASSERT_EQ(value.index(), dom.index());
            EXPECT_EQ(*std::get<0>(dom).s, (Set{1, 2}));
            EXPECT_EQ(*std::get<0>(value).s, *std::get<0>(dom).s);
        };
        check.template operator()<false>();
        check.template operator()<true>();
        using Chain = Transparent<Number>;
        using Root = std::variant<Chain, std::monostate>;
        const auto root = yyjson::read<Root>("null", yyjson::reject_null_as_missing);
        ASSERT_EQ(root.index(), 0u);
        EXPECT_EQ(std::get<0>(root).value.s, 1);
        EXPECT_THROW((void)yyjson::read<Holder<Chain>>(R"({"t":null})", yyjson::reject_null_as_missing),
                     yyjson::bad_cast);
        using Nested = Holder<yyjson::indirect<Open>>;
        EXPECT_THROW((void)yyjson::read<Nested>(R"({"t":{"z":null}})", yyjson::reject_null_as_missing),
                     yyjson::bad_cast);
    }

    TEST(NullFields, RestoresOnlyTheFirstIndirectField)
    {
        const auto j = R"({"s":null})";
        auto value = Object<false>();
        *value.s = Set{9};
        yyjson::read_into(j, value);
        EXPECT_EQ(*value.s, (Set{1, 2}));
        *value.s = Set{9};
        yyjson::read_into(j, value, yyjson::reject_null_as_missing);
        EXPECT_EQ(*value.s, (Set{1, 2}));
        yyjson::read_into(R"({"s":[4],"s":null})", value, yyjson::reject_null_as_missing);
        EXPECT_EQ(*value.s, Set{4});
        std::vector values{value};
        yyjson::merge_into(R"([{"s":null}])", values, yyjson::reject_null_as_missing);
        ASSERT_EQ(values.size(), 1u);
        EXPECT_EQ(*values.front().s, (Set{1, 2}));
    }

    TEST(NullFields, RecordedTransparentNullKeepsTheField)
    {
        const auto j = R"({"t":null})";
        using TooShort = std::variant<Holder<Recorded<Indirect, 3>>, Open>;
        EXPECT_EQ(yyjson::read(j).cast<TooShort>().index(), 1u);
        EXPECT_EQ(yyjson::read<TooShort>(j).index(), 1u);
        using Enough = Holder<Recorded<Indirect, 2>>;
        EXPECT_EQ(*yyjson::read<Enough>(j).t.s, (Set{1, 2}));
        using Optional = Holder<Recorded<std::optional<Set>, 3>>;
        EXPECT_EQ(yyjson::read<Optional>(j).t.s, (Set{1, 2}));
        EXPECT_TRUE(expect_direct_read<Optional>(R"({"t":[1,1,2]})"));
        EXPECT_EQ(yyjson::read<Optional>(R"({"t":[1,1,2]})").t.s, (Set{1, 2}));
        EXPECT_TRUE((expect_direct_read<Holder<Recorded<std::shared_ptr<Set>, 2>>>(j)));
        EXPECT_TRUE((expect_direct_read<Holder<Recorded<std::unique_ptr<Set>, 2>>>(j)));
        EXPECT_TRUE((expect_direct_read<Holder<Recorded<yyjson::nullable<Set>, 2>>>(j)));
    }

    TEST(NullFields, TransparentSkipsOnlyMissingNullKeywords)
    {
        using Choice = std::variant<Holder<Number>, Open>;
        const auto j = R"({"t":null})";
        const auto dom = yyjson::read(j).cast<Choice>();
        const auto value = yyjson::read<Choice>(j);
        ASSERT_EQ(dom.index(), 0u);
        ASSERT_EQ(value.index(), dom.index());
        EXPECT_EQ(std::get<0>(value).t.s, 1);
        EXPECT_EQ(yyjson::read<Choice>(R"({"t":2})").index(), 1u);
        EXPECT_TRUE(expect_direct_read<Holder<Number>>(R"({"t":3})"));
    }
}  // namespace null_fields
