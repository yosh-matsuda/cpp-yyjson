#include "read_probe.hpp"
#include <algorithm>
#include "yyjson_simd.h"

extern "C" yyjson_simd_doc* __real_yyjson_simd_read_opts(char*, std::size_t, yyjson_simd_read_flag,
                                                         const yyjson_simd_alc*, yyjson_simd_read_err*);
extern "C" yyjson_simd_doc* __wrap_yyjson_simd_read_opts(char* data, std::size_t size, yyjson_simd_read_flag flag,
                                                         const yyjson_simd_alc* allocator, yyjson_simd_read_err* error)
{
    auto& stats = read_probe::parses;
    ++stats.attempts;
    stats.requested += size;
    auto* doc = __real_yyjson_simd_read_opts(data, size, flag, allocator, error);
    if (doc)
    {
        ++stats.documents;
        stats.largest = std::max(stats.largest, yyjson_simd_doc_get_read_size(doc));
    }
    else if (error)
        stats.failed_offsets += error->pos;
    return doc;
}
