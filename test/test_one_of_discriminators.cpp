#include <gtest/gtest.h>
#include "cpp_yyjson.hpp"

namespace discriminators
{
    template <int I, typename Tag = std::string>
    struct Shape
    {
        static inline int constructed = 0;
        Tag tag;
        int f0 = ++constructed;
        int f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15;
    };
    using A = Shape<0>;
    using B = Shape<1>;
    template <int I>
    struct Registered
    {
        int f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15;
        std::string tag;
    };
    using DupA = Registered<0>;
    using DupB = Registered<1>;
    using Interleaved = Registered<2>;
    struct Wrap;
    template <bool Left>
    struct Node
    {
        std::string tag;
        std::optional<yyjson::indirect<Wrap>> next;
        int f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15;
    };
    using Recursive = yyjson::one_of_variant<Node<true>, Node<false>>;
    struct Wrap
    {
        Recursive value;
    };
    template <bool Shared>
    struct Shifted
    {
        int f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15;
        std::string alternate;
        std::string selector;
    };
    using Closed = std::variant<yyjson::one_of_variant<A, B>>;
    enum class Letter
    {
        A,
        B
    };
    struct Inner
    {
        std::string letter;
    };
    template <int I, typename T>
    consteval auto annotations()
    {
        using namespace yyjson;
        if constexpr (std::same_as<T, bool>)
            return annotate(field("tag", const_(I == 0)));
        else if constexpr (std::same_as<T, std::variant<int, std::string>>)
        {
            if constexpr (I == 0)
                return annotate(field("tag", adjacent_tag("synthetic", {"A", "B"})));
            else
                return annotate(field("tag", adjacent_tag("synthetic", {"C", "D"})));
        }
        else if constexpr (std::same_as<T, Inner>)
            return annotate(field("tag", property("letter", const_(I == 0 ? "A" : "B"))));
        else if constexpr (I == 0)
            return annotate(additional_properties(false), field("tag", const_("A")));
        else if constexpr (I == 1)
            return annotate(additional_properties(false), property("tag", enum_("B")));
        else if constexpr (I == 2)
            return annotate(field("tag", const_("A"), default_));
        else if constexpr (I == 3)
            return annotate(field("tag", const_("B"), default_));
        else if constexpr (I == 4)
            return annotate(field("tag", const_("A")));
        else
            return annotate();
    }
}  // namespace discriminators
template <>
inline constexpr auto yyjson::annotations<discriminators::DupA> =
    yyjson::annotate(yyjson::field("tag", yyjson::const_("A")));
template <>
inline constexpr auto yyjson::annotations<discriminators::DupB> =
    yyjson::annotate(yyjson::field("tag", yyjson::min_length(0)), yyjson::field("tag", yyjson::const_("B")));
VISITABLE_STRUCT(discriminators::DupA, f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, tag, tag);
VISITABLE_STRUCT(discriminators::DupB, f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, tag, tag);
VISITABLE_STRUCT(discriminators::Interleaved, tag, f0, tag, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15);
template <bool Left>
inline constexpr auto yyjson::annotations<discriminators::Node<Left>> =
    yyjson::annotate(yyjson::field("tag", yyjson::const_(Left ? "A" : "B")));
template <>
inline constexpr auto yyjson::annotations<discriminators::Wrap> = yyjson::annotate(yyjson::transparent);
template <int I, typename T>
inline constexpr auto yyjson::annotations<discriminators::Shape<I, T>> = discriminators::annotations<I, T>();
template <bool Shared>
inline constexpr auto yyjson::annotations<discriminators::Shifted<Shared>> =
    yyjson::annotate(yyjson::field("alternate", yyjson::const_("C")),
                     yyjson::field("selector", yyjson::rename(Shared ? "tag" : "other"), yyjson::const_("B")));
template <>
inline constexpr auto yyjson::annotations<discriminators::Closed> =
    yyjson::annotate(yyjson::internal_tag("outer", {"pair"}));

namespace discriminators
{
    using yyjson::one_of_variant;
    template <typename L, typename R>
    constexpr bool overlaps = yyjson::detail::one_of_variant_cast<one_of_variant<L, R>>::overlap[0][1];
    const std::string members =
        R"("f0":0,"f1":1,"f2":2,"f3":3,"f4":4,"f5":5,"f6":6,"f7":7,"f8":8,"f9":9,"f10":10,"f11":11,"f12":12,"f13":13,"f14":14,"f15":15)";

    TEST(OneOfDiscriminators, PropertyUsesFirstRegisteredField)
    {
        using First = yyjson::alt<Interleaved, yyjson::property("tag", yyjson::min_length(1))>;
        using Choice = one_of_variant<First, DupB>;
        constexpr auto& nodes = yyjson::detail::alternative_field_nodes_v<Choice, 0, Interleaved>;
        EXPECT_NE(nodes[0], 0u);
        EXPECT_EQ(nodes[2], 0u);
    }

    TEST(OneOfDiscriminators, RepeatedFieldCanMatchBothAlternatives)
    {
        using Choice = one_of_variant<Shifted<false>, DupA, DupB>;
        const auto j = "{" + members + R"(,"tag":"A","tag":"B"})";
        const auto doc = yyjson::read(j);
        EXPECT_NO_THROW((void)doc.cast<DupA>());
        EXPECT_NO_THROW((void)doc.cast<DupB>());
        EXPECT_THROW((void)doc.cast<Choice>(), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read<Choice>(j), yyjson::bad_cast);
    }

#if CPPYYJSON_RECURSION_DEPTH_LIMIT != 0
    TEST(OneOfDiscriminators, CountsSelectionUnderNonCountingPolicies)
    {
        auto j = R"({"tag":"A",)" + members + "}";
        for (int i = 1; i < 6; ++i) j = R"({"tag":"A","next":)" + j + "," + members + "}";
        using limit = yyjson::detail::recursion_limit_error;
        EXPECT_THROW((void)yyjson::read(j).cast<Recursive>(yyjson::reject_duplicates), limit);
        EXPECT_THROW((void)yyjson::read<Recursive>(j, yyjson::reject_duplicates), limit);
        Recursive v;
        EXPECT_THROW(yyjson::read_into(j, v, yyjson::reject_duplicates), limit);
    }
#endif

    TEST(OneOfDiscriminators, FieldOwnedSingletons)
    {
        using AB = one_of_variant<A, B>;
        using BA = one_of_variant<B, A>;
        EXPECT_FALSE((overlaps<Shape<4>, Shifted<true>>));
        EXPECT_TRUE((overlaps<Shape<4>, Shifted<false>>));
        for (const auto& tag : {"A", "B"})
        {
            const auto j = "{\"tag\":\"" + std::string(tag) + "\"," + members + "}";
            const std::size_t i = std::string_view(tag) == "A" ? 0 : 1;
            EXPECT_EQ(yyjson::read<AB>(j).index(), i);
            EXPECT_EQ(yyjson::read<BA>(j).index(), 1 - i);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
            using yyjson::reader::detail::direct_reader;
            const char* first;
            const char* last;
            const auto flag = yyjson::ReadFlag::NoFlag;
            const auto root = direct_reader::find_root(j, flag, first, last);
            EXPECT_EQ(direct_reader(root, first, last, flag).read_root<AB>().index(), i);
            EXPECT_EQ(direct_reader(root, first, last, flag).read_root<BA>().index(), 1 - i);
#endif
            const auto outer = R"({"outer":"pair",)" + j.substr(1);
            EXPECT_EQ(std::get<0>(yyjson::read<Closed>(outer, yyjson::reject_unknown_keys)).index(), i);
            EXPECT_EQ(std::get<0>(yyjson::read(outer).cast<Closed>(yyjson::reject_unknown_keys)).index(), i);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
            {
                const auto closed = yyjson::detail::exact_policy_scope(yyjson::detail::unknown_keys_policy);
                const auto enclosing = direct_reader::find_root(outer, flag, first, last);
                EXPECT_EQ(std::get<0>(direct_reader(enclosing, first, last, flag).read_root<Closed>()).index(), i);
            }
            {
                const auto duplicates = yyjson::detail::exact_policy_scope(yyjson::detail::duplicates_policy);
                const auto object = direct_reader::find_root(j, flag, first, last);
                if (i == 0)
                    EXPECT_EQ(direct_reader(object, first, last, flag).read_root<AB>().index(), 0u);
                else
                    EXPECT_THROW((void)direct_reader(object, first, last, flag).read_root<AB>(),
                                 yyjson::reader::detail::direct_read_unsupported);
            }
#endif
        }
        EXPECT_FALSE((overlaps<A, B>));
        EXPECT_FALSE((yyjson::detail::one_of_variant_cast<AB>::tagged_overlap[0][1]));
        EXPECT_TRUE((overlaps<A, Shape<4>>));
        EXPECT_TRUE((overlaps<Shape<0, std::optional<std::string>>, Shape<1, std::optional<std::string>>>));
        EXPECT_TRUE((overlaps<Shape<0, yyjson::nullable<std::string>>, Shape<1, yyjson::nullable<std::string>>>));
        EXPECT_TRUE((overlaps<Shape<0, bool>, Shape<1, bool>>));
        EXPECT_TRUE((overlaps<Shape<0, Letter>, Shape<1, Letter>>));
        EXPECT_TRUE((overlaps<Shape<2>, Shape<3>>));
        EXPECT_TRUE((overlaps<Shape<0, Inner>, Shape<1, Inner>>));
        using Tagged = std::variant<int, std::string>;
        EXPECT_TRUE((overlaps<Shape<0, Tagged>, Shape<1, Tagged>>));
        using Left = yyjson::alt<Shape<5>, yyjson::property("tag", yyjson::const_("A"))>;
        using Right = yyjson::alt<Shape<6>, yyjson::property("tag", yyjson::const_("B"))>;
        EXPECT_TRUE((overlaps<Left, Right>));
        const auto duplicate = R"({"tag":"A","tag":"B",)" + members + "}";
        EXPECT_THROW((void)yyjson::read(duplicate).cast<AB>(), yyjson::bad_cast);
    }

    TEST(OneOfDiscriminators, SkipsDisjointReads)
    {
        using AB = one_of_variant<A, B>;
        const auto j = R"({"tag":"A",)" + members + "}";
        B::constructed = 0;
        auto v = yyjson::read(j).cast<AB>();
        EXPECT_EQ(v.index(), 0u);
        EXPECT_EQ(B::constructed, 0);
        A::constructed = B::constructed = 0;
        yyjson::validate(v);
        EXPECT_EQ(A::constructed, 0);
        EXPECT_EQ(B::constructed, 0);
        A::constructed = B::constructed = 0;
        const auto written = yyjson::read(yyjson::write(v, yyjson::with_validation));
        EXPECT_EQ((*written.as_object())["tag"].as_string(), "A");
        EXPECT_EQ(A::constructed, 0);
        EXPECT_EQ(B::constructed, 0);
        using Ambiguous = one_of_variant<A, Shape<4>>;
        auto overlapping = Ambiguous(std::in_place_index<0>, std::get<0>(v));
        EXPECT_THROW(yyjson::validate(overlapping), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::write(overlapping, yyjson::with_validation), yyjson::bad_cast);
    }
}  // namespace discriminators
