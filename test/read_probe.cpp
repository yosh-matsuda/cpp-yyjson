#include "read_probe.hpp"
#include <algorithm>
#include "yyjson.h"

extern "C" yyjson_doc* __real_yyjson_read_opts(char*, std::size_t, yyjson_read_flag, const yyjson_alc*,
                                               yyjson_read_err*);
extern "C" yyjson_doc* __wrap_yyjson_read_opts(char* data, std::size_t size, yyjson_read_flag flag,
                                               const yyjson_alc* allocator, yyjson_read_err* error)
{
    auto& stats = read_probe::parses;
    ++stats.attempts;
    stats.requested += size;
    auto* doc = __real_yyjson_read_opts(data, size, flag, allocator, error);
    if (doc)
    {
        ++stats.documents;
        stats.largest = std::max(stats.largest, yyjson_doc_get_read_size(doc));
    }
    else if (error)
        stats.failed_offsets += error->pos;
    return doc;
}
