#pragma once

#include <algorithm>
#include <ranges>
#include <set>
#include <string>
#include "reserved_names.hpp"

namespace cpp_yyjson_codegen::detail
{
    inline auto split_names(std::string_view text)
    {
        std::set<std::string_view> names;
        for (const auto word : text | std::views::split(' '))
            if (!word.empty()) names.emplace(word.begin(), word.end());
        return names;
    }

    inline bool reserved(std::string_view name, bool global)
    {
        static const auto keywords = split_names(
            "alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t "
            "class compl concept const consteval constexpr constinit const_cast continue co_await co_return co_yield "
            "decltype default delete do double dynamic_cast else enum explicit export extern false float for friend "
            "goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private "
            "protected public register reinterpret_cast requires return short signed sizeof static static_assert "
            "static_cast struct switch template this thread_local throw true try typedef typeid typename union "
            "unsigned using virtual void volatile wchar_t while xor xor_eq final override import module std yyjson "
            "field_reflection contract_assert min max");
        static const auto macros = split_names(reserved_macro_names);
        static const auto globals = split_names(reserved_global_names);
        return keywords.contains(name) || macros.contains(name) || (global && globals.contains(name));
    }

    inline bool alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    inline bool digit(char c) { return c >= '0' && c <= '9'; }

    inline bool identifier(std::string_view s, bool global)
    {
        return !s.empty() && alpha(s.front()) && s.find("__") == s.npos &&
               std::ranges::all_of(s, [](char c) { return alpha(c) || digit(c) || c == '_'; }) && !reserved(s, global);
    }

    inline std::string unique_name(std::string_view hint, std::set<std::string>& used, bool global = false)
    {
        std::string base;
        for (const auto c : hint)
        {
            if (alpha(c) || digit(c))
                base += c;
            else if (!base.empty() && base.back() != '_')
                base += '_';
        }
        if (base.empty() || !alpha(base.front())) base.insert(0, "value");
        auto name = base;
        for (unsigned i = 2; reserved(name, global) || !used.insert(name).second; ++i)
            name = base + (base.ends_with('_') ? "" : "_") + std::to_string(i);
        return name;
    }

    inline std::string literal(std::string_view text, std::string_view type = "::std::string_view")
    {
        auto out = std::string("\"");
        for (unsigned char c : text)
        {
            if (c < 32 || c >= 127 || c == '"' || c == '\\' || c == '?')
            {
                out += '\\';
                out += static_cast<char>('0' + (c >> 6));
                out += static_cast<char>('0' + ((c >> 3) & 7));
                out += static_cast<char>('0' + (c & 7));
            }
            else
                out += static_cast<char>(c);
        }
        out += '"';
        if (text.find('\0') != text.npos)
            return std::string(type) + "(" + out + ", " + std::to_string(text.size()) + ")";
        return out;
    }

    inline std::string pointer_token(std::string_view s)
    {
        std::string out;
        for (const auto c : s)
            if (c == '~')
                out += "~0";
            else if (c == '/')
                out += "~1";
            else
                out += c;
        return out;
    }
}  // namespace cpp_yyjson_codegen::detail
