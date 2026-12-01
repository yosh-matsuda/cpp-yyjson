#include <gtest/gtest.h>
#include "cpp_yyjson.hpp"

#define TRIAL_10(F, P) F(P##0) F(P##1) F(P##2) F(P##3) F(P##4) F(P##5) F(P##6) F(P##7) F(P##8) F(P##9)
#define TRIAL_100(F, P)                                                                                         \
    TRIAL_10(F, P##0)                                                                                           \
    TRIAL_10(F, P##1) TRIAL_10(F, P##2) TRIAL_10(F, P##3) TRIAL_10(F, P##4) TRIAL_10(F, P##5) TRIAL_10(F, P##6) \
        TRIAL_10(F, P##7) TRIAL_10(F, P##8) TRIAL_10(F, P##9)
#define TRIAL_300(F) TRIAL_100(F, f0) TRIAL_100(F, f1) TRIAL_100(F, f2)
#define TRIAL_INT(K) int K;
#define TRIAL_NAME(K) K,
#define TRIAL_PROPERTY(K) yyjson::property(#K, yyjson::minimum(0)),

namespace trial_budget
{
    struct Registered
    {
        TRIAL_300(TRIAL_INT)
        std::string tag;
    };
    struct Other
    {
        std::string tag;
    };
}  // namespace trial_budget
template <>
inline constexpr auto yyjson::annotations<trial_budget::Registered> =
    yyjson::annotate(yyjson::field("tag", yyjson::const_("A")));
template <>
inline constexpr auto yyjson::annotations<trial_budget::Other> =
    yyjson::annotate(yyjson::field("tag", yyjson::const_("B")));
VISITABLE_STRUCT(trial_budget::Registered, TRIAL_300(TRIAL_NAME) tag);
namespace trial_budget
{
    using Configured = yyjson::alt<Registered, TRIAL_300(TRIAL_PROPERTY) yyjson::min_properties(0)>;
    using ManyProperties = yyjson::one_of_variant<Configured, Other>;
    static_assert(!yyjson::detail::one_of_relations<ManyProperties>::overlapping<1>[0]);
    using Closed = yyjson::alt<Registered, TRIAL_300(TRIAL_PROPERTY) yyjson::additional_properties(false)>;
    using ClosedProperties = yyjson::one_of_variant<Closed, Other>;
    static_assert(!yyjson::detail::union_alternative_named_v<ClosedProperties, 0, Registered>.back());
    TEST(OneOfBudget, ReadsWideAlternative)
    {
        EXPECT_THROW((void)yyjson::read<ManyProperties>("{}"), yyjson::bad_cast);
        EXPECT_THROW((void)yyjson::read("{}").cast<ManyProperties>(), yyjson::bad_cast);
    }
}  // namespace trial_budget

#define TRIAL_64(F) \
    TRIAL_10(F, e0) \
    TRIAL_10(F, e1) TRIAL_10(F, e2) TRIAL_10(F, e3) TRIAL_10(F, e4) TRIAL_10(F, e5) F(e60) F(e61) F(e62) F(e63)
#define TRIAL_STRING(K) std::string K;
#define TRIAL_WORD(K) #K,
#define TRIAL_ENUM(K) yyjson::field(#K, trial_budget::words),
namespace trial_budget
{
    inline constexpr auto words =
        yyjson::enum_(TRIAL_10(TRIAL_WORD, a) TRIAL_10(TRIAL_WORD, b) TRIAL_10(TRIAL_WORD, c) "d0", "d1");
    template <bool Left>
    struct Listed
    {
        TRIAL_64(TRIAL_STRING)
        std::string tag;
    };
}  // namespace trial_budget
template <bool Left>
inline constexpr auto yyjson::annotations<trial_budget::Listed<Left>> =
    yyjson::annotate(TRIAL_64(TRIAL_ENUM) yyjson::field("tag", yyjson::const_(Left ? "A" : "B")));
namespace trial_budget
{
    using ManyEnums = yyjson::one_of_variant<Listed<true>, Listed<false>>;
    static_assert(!yyjson::detail::one_of_relations<ManyEnums>::overlapping<1>[0]);
}  // namespace trial_budget
