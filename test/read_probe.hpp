#pragma once

#include <cstddef>

namespace read_probe
{
    struct Stats
    {
        std::size_t attempts = 0;
        std::size_t requested = 0;
        std::size_t documents = 0;
        std::size_t largest = 0;
        std::size_t failed_offsets = 0;
    };
    inline thread_local Stats parses;
}  // namespace read_probe
