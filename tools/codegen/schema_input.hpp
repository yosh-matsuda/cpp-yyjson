#pragma once

#include <cpp_yyjson.hpp>
#include <map>
#include <stdexcept>
#include "names.hpp"

namespace cpp_yyjson_codegen
{
    struct location
    {
        std::string document, pointer;
        auto operator<=>(const location&) const = default;
        location operator+(const std::string& suffix) const { return {document, pointer + suffix}; }
        std::string text() const { return document + "#" + pointer; }
    };

    struct schema_error : std::runtime_error
    {
        schema_error(const location& path, const std::string& message)
            : std::runtime_error(path.text() + ": " + message)
        {
        }
    };

    namespace detail
    {
        using value = yyjson::reader::const_value_ref;

        struct object
        {
            location path;
            std::map<std::string, value, std::less<>> members;
            bool nullable = false;
            bool untyped_nullable = false;  // an OpenAPI 3.0 nullable without a type
            bool null_branch = false;       // the alternative of a union with null, whose enum also takes null
            // The source of each key that a copy took from another schema.
            std::map<std::string, location, std::less<>> origins;

            explicit object(location where) : path(std::move(where)) {}
            object(value v, location where) : path(std::move(where))
            {
                const auto o = v.as_object();
                if (!o) throw schema_error(path, "expected an object");
                for (const auto& [key, val] : *o)
                {
                    std::string name{std::string_view(key)};
                    if (!members.emplace(name, val).second) throw schema_error(at(name), "duplicate key");
                }
            }

            location at(std::string_view key) const
            {
                if (const auto it = origins.find(key); it != origins.end()) return it->second;
                return path + ("/" + pointer_token(key));
            }
            const value* get(std::string_view key) const
            {
                const auto it = members.find(key);
                return it == members.end() ? nullptr : &it->second;
            }
            void allow(std::initializer_list<std::string_view> keys) const
            {
                for (const auto& [k, v] : members)
                    if (std::ranges::find(keys, k) == keys.end()) throw schema_error(at(k), "unsupported keyword");
            }
        };

        enum class dialect
        {
            json_schema,
            openapi30,
            openapi31
        };

        inline void check_dialect(const object& o, const char* key)
        {
            if (const auto* d = o.get(key); d && d->as_string() != "https://spec.openapis.org/oas/3.1/dialect/base" &&
                                            d->as_string() != "https://json-schema.org/draft/2020-12/schema")
                throw schema_error(o.at(key), "unsupported schema dialect");
        }

        inline dialect openapi_version(const object& doc)
        {
            const auto* v = doc.get("openapi");
            const auto text = v ? v->as_string() : std::nullopt;
            if (!text || (!text->starts_with("3.0.") && !text->starts_with("3.1.")) || text->size() == 4 ||
                !std::ranges::all_of(text->substr(4), digit))
                throw schema_error(doc.at("openapi"), "expected OpenAPI 3.0.x or 3.1.x");
            if (text->starts_with("3.1."))
            {
                check_dialect(doc, "jsonSchemaDialect");
                return dialect::openapi31;
            }
            if (doc.get("jsonSchemaDialect"))
                throw schema_error(doc.at("jsonSchemaDialect"), "not an OpenAPI 3.0 keyword");
            return dialect::openapi30;
        }

        // A schema without a type that accepts every value, which a yyjson::value holds.
        inline bool any_value(const object& s)
        {
            return !s.untyped_nullable && std::ranges::all_of(s.members, [](const auto& m) {
                return m.first == "title" || m.first == "description" || m.first == "$comment" ||
                       m.first == "default" || m.first == "examples";
            });
        }

        inline object schema_at(value v, const location& path, dialect language)
        {
            if (language != dialect::openapi30 && v.is_true()) return object(path);
            object s(v, path);
            if (language == dialect::openapi30)
            {
                if (const auto* ref = s.get("$ref"))
                {
                    const auto copy = *ref;
                    s.members.clear();
                    s.members.emplace("$ref", copy);
                    return s;
                }
                if (const auto* type = s.get("type"); type && (!type->is_string() || type->as_string() == "null"))
                    throw schema_error(s.at("type"), "expected an OpenAPI 3.0 type name");
                if (const auto* n = s.get("nullable"))
                {
                    if (!n->is_bool()) throw schema_error(s.at("nullable"), "expected a boolean");
                    s.nullable = n->is_true() && s.get("type");
                    s.untyped_nullable = n->is_true() && !s.get("type");
                    s.members.erase("nullable");
                }
                for (const auto key : {"dependentRequired", "$comment"})
                    if (s.get(key)) throw schema_error(s.at(key), "not an OpenAPI 3.0 keyword");
            }
            if (language == dialect::openapi31 && s.get("$schema"))
            {
                check_dialect(s, "$schema");
                s.members.erase("$schema");
            }
            return s;
        }
    }  // namespace detail
}  // namespace cpp_yyjson_codegen
