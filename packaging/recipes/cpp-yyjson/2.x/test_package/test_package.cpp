#include <cpp_yyjson_schema.hpp>
#include <string>
#include <string_view>

#ifdef TEST_CODEGEN
#include "item.hpp"
#else
struct Item
{
    int id;
};
#endif

int main()
{
    constexpr std::string_view json = R"({"id":7})";
    const auto item = yyjson::read<Item>(json);
    if (item.id != 7) return 1;
    std::string text;
    yyjson::write_to(item, [&](std::string_view chunk) { text.append(chunk); });
    if (text != json || yyjson::read(text).write() != json) return 2;
    if (yyjson::json_schema<Item>().write().find("\"id\"") == std::string_view::npos) return 3;
#ifdef TEST_CODEGEN
    try
    {
        (void)yyjson::read<Item>(R"({"id":101})");
        return 4;
    }
    catch (const yyjson::bad_cast&)
    {
        return 0;
    }
#endif
}
