#pragma once

#include <cpp_yyjson.hpp>
#include <string>
#include <string_view>

namespace cpp_yyjson_codegen::detail
{
    struct uri_parts
    {
        std::string_view scheme, authority, path, query;

        explicit uri_parts(std::string_view uri)
        {
            if (const auto i = yyjson::detail::formats::uri_scheme_end(uri); i != uri.npos)
            {
                scheme = uri.substr(0, i + 1);
                uri.remove_prefix(i + 1);
            }
            if (const auto i = uri.find('?'); i != uri.npos)
            {
                query = uri.substr(i);
                uri = uri.substr(0, i);
            }
            if (uri.starts_with("//"))
            {
                authority = uri.substr(0, uri.find('/', 2));
                uri.remove_prefix(authority.size());
            }
            path = uri;
        }
    };

    // RFC 3986 section 5.2.4 preserves empty segments and does not decode percent escapes.
    inline std::string remove_dot_segments(std::string_view in)
    {
        std::string out;
        while (!in.empty())
        {
            if (in.starts_with("../"))
                in.remove_prefix(3);
            else if (in.starts_with("./") || in.starts_with("/./"))
                in.remove_prefix(2);
            else if (in == "/.")
                in = "/";
            else if (in == "/.." || in.starts_with("/../"))
            {
                if (in == "/..")
                    in = "/";
                else
                    in.remove_prefix(3);
                const auto slash = out.rfind('/');
                out.resize(slash == out.npos ? 0 : slash);
            }
            else if (in == "." || in == "..")
                break;
            else
            {
                const auto segment = in.substr(0, in.find('/', in.starts_with('/') ? 1 : 0));
                out += segment;
                in.remove_prefix(segment.size());
            }
        }
        return out;
    }

    // Arguments exclude the fragment. Keep a present but empty authority or query distinct from an absent one.
    inline std::string resolve_uri(std::string_view base, std::string_view ref)
    {
        const uri_parts b(base), r(ref);
        std::string target(r.scheme.empty() ? b.scheme : r.scheme);
        if (!r.scheme.empty() || !r.authority.empty())
        {
            target += r.authority;
            return target + remove_dot_segments(r.path) + std::string(r.query);
        }
        target += b.authority;
        if (r.path.empty())
        {
            target += b.path;
            target += r.query.empty() ? b.query : r.query;
            return target;
        }
        std::string merged;
        if (!r.path.starts_with('/'))
        {
            if (b.path.empty() && !b.authority.empty())
                merged = "/";
            else if (const auto slash = b.path.rfind('/'); slash != b.path.npos)
                merged = b.path.substr(0, slash + 1);
        }
        merged += r.path;
        return target + remove_dot_segments(merged) + std::string(r.query);
    }
}  // namespace cpp_yyjson_codegen::detail
