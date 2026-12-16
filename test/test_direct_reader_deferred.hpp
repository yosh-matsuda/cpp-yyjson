#pragma once

#include "test_common.hpp"

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
struct DeferredOpen
{
    std::optional<int> z;
    bool operator==(const DeferredOpen&) const = default;
};

namespace
{
    // The variants with T first read `json` as a document does, and std::variant takes the alternative `index`.
    template <typename T>
    void expect_deferred_alternative(std::string_view json, std::size_t index)
    {
        EXPECT_EQ(expect_direct_read<T>(json), !reads_directly) << json;
        EXPECT_EQ((expect_direct_read<std::variant<T, DeferredOpen>>(json)), !reads_directly) << json;
        EXPECT_EQ((expect_direct_read<yyjson::any_of_variant<T, DeferredOpen>>(json)), !reads_directly) << json;
        EXPECT_EQ((expect_direct_read<yyjson::one_of_variant<T, DeferredOpen>>(json)), !reads_directly) << json;
        EXPECT_EQ((yyjson::read<std::variant<T, DeferredOpen>>(json).index()), index) << json;
    }
}  // namespace
#endif
