// The macro is set only for an external field-reflection.
#if defined(REFLECTION_FIRST) && defined(CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
#include <field_reflection.hpp>
#endif
#include <cpp_yyjson_schema.hpp>
#if !CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION
#include <field_reflection.hpp>
#endif

#include <string_view>

enum class Level
{
    low = -1,
    high = 1000
};

template <>
struct field_reflection::enum_range<Level>
{
    static constexpr int min = -1;
    static constexpr int max = 1000;
};

struct Item
{
    int id;
    Level level;
};

#if FIELD_RFL_ANNOTATIONS
struct Annotated
{
    [[= yyjson::rename("n"), = yyjson::minimum(1), = yyjson::title("Count")]] int count;
};
#elif defined(REQUIRE_ANNOTATIONS)
#error "C++26 annotations are not enabled"
#endif

int main()
{
    for (const std::string_view input : {R"({"id":7,"level":"low"})", R"({"id":7,"level":"high"})"})
        if (yyjson::write(yyjson::read<Item>(input)) != input) return 1;
    if (yyjson::json_schema<Item>().write().find(R"("high")") == std::string_view::npos) return 2;
#if FIELD_RFL_ANNOTATIONS
    if (yyjson::write(yyjson::read<Annotated>(R"({"n":3})")) != R"({"n":3})") return 3;
    if (yyjson::json_schema<Annotated>().write().find(R"("title":"Count")") == std::string_view::npos) return 4;
#endif
}
