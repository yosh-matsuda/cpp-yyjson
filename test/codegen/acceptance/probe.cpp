#include "model.hpp"

#include <cpp_yyjson_schema.hpp>
#include <iostream>
#include <string_view>

using T = acceptance::Root;

int main(int argc, char** argv)
{
    if (argc != 3) return 1;
    const auto op = std::string_view(argv[1]);
    const auto arg = std::string_view(argv[2]);
    if (op == "schema-read")
    {
        std::cout << yyjson::json_schema<T>().write();
        return 0;
    }
    if (op == "schema-write")
    {
#ifdef LEGACY
        std::cout << yyjson::json_schema<T>({.direction = yyjson::schema_direction::write}).write();
#else
        std::cout << yyjson::json_schema<T>(yyjson::write_direction).write();
#endif
        return 0;
    }
    auto write = [](const T& value) {
#ifdef LEGACY
        std::cout << yyjson::write(value);
#else
        std::cout << yyjson::write(value, yyjson::with_validation);
#endif
    };
    if (op == "roundtrip")
    {
        // A failed setup read must not count as a write rejection.
        std::optional<T> value;
        try
        {
            value.emplace(yyjson::read<T>(arg));
        }
        catch (const yyjson::bad_cast&)
        {
            return 11;
        }
        try
        {
            write(*value);
        }
        catch (const yyjson::bad_cast&)
        {
            return 10;
        }
        return 0;
    }
    try
    {
        if (op == "read")
            (void)yyjson::read<T>(arg);
        else if (op == "strict")
            (void)yyjson::read<T>(arg, yyjson::strict);
        else if (op == "cast")
            (void)yyjson::read(arg).cast<T>();
#if defined(LIMIT) || defined(REF_DEFAULT) || defined(REF_ABSENT) || defined(REF_NULLABLE)
        else if (op == "field")
            std::cout << yyjson::write(yyjson::read<T>(arg).limit);
#endif
        else if (op == "write")
        {
            auto value = T();
#if defined(LIMIT) || defined(REQUIRED_LIMIT)
            if (arg == "negative")
                value.limit = -1;
            else if (arg == "three")
                value.limit = 3;
            else if (!arg.empty())
                return 1;
#elif defined(REF_DEFAULT) || defined(REF_ABSENT) || defined(REF_UNION) || defined(REF_NULLABLE)
#ifdef REF_UNION
            auto& field = std::get<0>(value).limit;
#else
            auto& field = value.limit;
#endif
            if (arg == "negative") field = acceptance::Limit{-1};
            if (arg == "three") field = acceptance::Limit{3};
#ifdef REF_NULLABLE
            if (arg == "null") field = acceptance::Limit{};
#endif
#elif defined(PRESENCE) || defined(NESTED)
#ifdef NESTED
            auto& fields = value.inner;
#else
            auto& fields = value;
#endif
            fields.n = 5;
            if (arg == "null")
                fields.patch.emplace();
            else if (arg == "value")
                fields.patch.emplace(2);
            else if (arg == "zero")
                fields.quota = 0;
            else if (!arg.empty())
                return 1;
#elif defined(TAG_UNION)
            auto& base = value.emplace<0>();
            base.tag = arg == "overlap" ? "base" : "sub";
            base.n = arg == "overlap" ? 1 : -1;
#elif defined(ROLE)
            if (arg == "id") value.id = 8;
#elif defined(DIALECT_BOUNDS)
            value.n = arg == "low" ? -2 : arg == "high" ? 2 : 0;
            if (arg == "null") value.mode.emplace();
            if (arg == "on") value.mode.emplace("on");
#elif defined(NULL_ONLY)
            if (arg == "null") value.nothing.emplace(nullptr);
#elif defined(SCALAR_REF)
            value.mode.value = arg;
#elif defined(UNION_DEFAULT)
            if (arg == "false") std::get<0>(value).a = false;
#elif defined(NESTED_UNION_DEFAULT)
            if (arg == "false") std::get<0>(value).child.a = false;
#elif defined(RECURSIVE)
            if (arg == "child") value.next.emplace()->class_2 = true;
#elif defined(BOUND)
            value.n = arg == "bound" ? 9007199254740993LL : 9007199254740992LL;
#elif defined(OPEN_OBJECT)
            value.extra = false;
#elif defined(ERC721)
            if (arg == "name") value.name = "asset";
            if (arg == "extra") value.extra.emplace("extra", 1);
            if (arg == "collision")
            {
                value.extra.emplace("name", 12);
                try
                {
                    write(value);
                }
                catch (const std::invalid_argument&)
                {
                    return 10;
                }
                return 0;
            }
#elif defined(ENTRYPOINT)
            if (!arg.empty()) value.entrypoint = arg;
#elif defined(TEXTURES)
            if (arg == "one") value.textures = {"oak"};
            if (arg == "three") value.textures = {"oak", "oak", "pine"};
#elif defined(GLOBS)
            if (arg == "empty") value.excludeFiles.emplace();
            if (arg == "hide") value.gitignore = "hide";
#elif defined(ADDRESS)
            value.ip = arg == "valid" ? "192.0.2.1" : "bad";
#elif defined(UNION_ASSIGN)
            if (arg == "overlap")
                value.emplace<1>().n = 1;
            else if (arg == "unique")
                value.emplace<0>().n = -1;
            else
                return 1;
#elif defined(DEPENDENT)
            if (arg == "missing" || arg == "both") value.enabled = false;
            if (arg == "both") value.x_y = 3;
#endif
            write(value);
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
