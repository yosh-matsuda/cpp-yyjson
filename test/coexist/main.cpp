#ifdef UPSTREAM_FIRST
#include <yyjson.h>
#endif
#include <cpp_yyjson_schema.hpp>
#ifndef UPSTREAM_FIRST
#ifdef YYJSON_H
#error "The bundled backend must not include upstream yyjson.h"
#endif
#include <yyjson.h>
#endif

#include <array>
#include <span>
#include <string_view>
#include <type_traits>

struct Item
{
    int id;
};

int main()
{
    static_assert(!std::is_same_v<yyjson::allocator, yyjson_alc>);
    static_assert(!yyjson::allocator_like<yyjson_alc>);
    static_assert(CPPYYJSON_BACKEND_VERSION_HEX == YYJSON_SIMD_VERSION_HEX);
    if (yyjson_version() != YYJSON_VERSION_HEX || yyjson_simd_version() != CPPYYJSON_BACKEND_VERSION_HEX) return 1;

    constexpr std::string_view input = R"({"id":7})";
    auto* upstream = yyjson_read(input.data(), input.size(), 0);
    if (!upstream) return 2;
    const auto id = yyjson_get_int(yyjson_obj_get(yyjson_doc_get_root(upstream), "id"));
    yyjson_doc_free(upstream);
    auto item = yyjson::read<Item>(input);
    if (item.id != id || yyjson::write(item) != input) return 3;

    auto doc = yyjson::read(input, yyjson::pool_allocator(input));
    std::array<char, 512> output;
    if (doc.write(std::span<char>(output)) != input) return 4;
    if (yyjson::json_schema<Item>().write().find("\"id\"") == std::string_view::npos) return 5;

    char storage[4096];
    yyjson_alc pool;
    if (!yyjson_alc_pool_init(&pool, storage, sizeof(storage))) return 6;
    yyjson::allocator callbacks{pool.malloc, pool.realloc, pool.free, pool.ctx};
    auto pooled = yyjson::read(input, callbacks);
    if (pooled.write(callbacks) != input) return 7;
}
