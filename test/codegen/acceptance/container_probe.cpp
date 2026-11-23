#include "model.hpp"

#include <cpp_yyjson_schema.hpp>
#include <iostream>
#include <string>
#include <string_view>

using T = acceptance::Root;

int main(int argc, char** argv)
{
    if (argc != 3) return 1;
    const auto op = std::string_view(argv[1]);
    const auto arg = std::string_view(argv[2]);
    try
    {
        if (op == "schema-read")
            std::cout << yyjson::json_schema<T>().write();
        else if (op == "schema-write")
            std::cout << yyjson::json_schema<T>(yyjson::write_direction).write();
        else if (op == "read")
            std::cout << yyjson::write(yyjson::read<T>(arg), yyjson::with_validation);
        else if (op == "default")
            std::cout << yyjson::write(yyjson::read<T>(arg).items.at("b").n);
        else if (op == "strict")
            std::cout << yyjson::write(yyjson::read<T>(arg, yyjson::strict), yyjson::with_validation);
        else if (op.starts_with("nested=") || op.starts_with("extra="))
        {
            auto value = yyjson::read<T>(arg);
            const auto n = std::stoll(std::string(op.substr(op.find('=') + 1)));
            if (op.starts_with("nested="))
                value.items["z"].n = n;
            else
                value.open.extra["z"] = n;
            std::cout << yyjson::write(value, yyjson::with_validation);
        }
        else
            return 1;
    }
    catch (const yyjson::bad_cast&)
    {
        return 10;
    }
    return 0;
}
