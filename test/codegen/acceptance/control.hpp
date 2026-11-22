#pragma once
#include <cpp_yyjson.hpp>

namespace acceptance
{
    struct Root
    {
#ifdef WRITE_CONTROL
        std::optional<std::int64_t> limit;
#else
        std::int64_t limit = -1;
#endif
    };
}  // namespace acceptance

template <>
inline constexpr auto yyjson::annotations<acceptance::Root> =
    yyjson::annotate(yyjson::additional_properties(false), yyjson::reject_missing_keys, yyjson::reject_null_as_missing,
#ifdef WRITE_CONTROL
                     yyjson::field("limit", yyjson::minimum(0)));
#else
                     yyjson::field("limit", yyjson::minimum(0), yyjson::default_));
#endif
