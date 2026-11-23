#pragma once

#include "documents.hpp"

namespace cpp_yyjson_codegen::detail
{
    class draft7_resource
    {
        std::string_view id;
        std::map<std::string, value> definitions;

    public:
        explicit draft7_resource(const object& root)
        {
            if (const auto* v = root.get("$id"))
            {
                const auto text = v->as_string();
                if (!text || !yyjson::detail::formats::uri(*text) ||
                    (text->find('#') != text->npos && text->find('#') + 1 != text->size()))
                    throw schema_error(root.at("$id"), "expected an absolute URI without a nonempty fragment");
                id = text->substr(0, text->find('#'));
            }
            if (const auto* v = root.get("definitions"))
            {
                const object defs(*v, root.at("definitions"));
                for (const auto& [name, node] : defs.members)
                {
                    if (!node.is_object() && !node.is_bool())
                        throw schema_error(defs.at(name), "expected a schema object or a boolean");
                    definitions.emplace(defs.at(name).pointer, node);
                }
            }
        }

        object property(object field, bool assert_formats) const
        {
            std::set<std::string> seen;
            while (const auto* ref = field.get("$ref"))
            {
                const auto site = field.at("$ref");
                const auto text = ref->as_string();
                if (!text || !yyjson::detail::formats::uri_reference(*text))
                    throw schema_error(site, "expected a URI reference");
                const auto hash = text->find('#');
                const auto base = text->substr(0, hash);
                if (!base.empty() && base != id)
                    throw schema_error(site, "external draft-07 references are not supported");
                const auto pointer = hash == text->npos ? "" : decode_ref(text->substr(hash + 1), site, false);
                if (!pointer.starts_with('/'))
                    throw schema_error(site, "expected a JSON Pointer to a scalar definition");
                const auto it = definitions.find(pointer);
                if (it == definitions.end()) throw schema_error(site, "expected a pointer to a local definition");
                if (!seen.insert(pointer).second) throw schema_error(site, "cyclic draft-07 scalar reference");
                if (seen.size() > 100) throw schema_error(site, "reference chain exceeds 100 levels");
                const location target{site.document, pointer};
                if (!it->second.is_object()) throw schema_error(target, "expected a scalar draft-07 property schema");
                field = object(it->second, target);
            }
            field.allow({"type", "title", "description", "default", "enum", "examples", "format", "minimum", "maximum",
                         "exclusiveMinimum", "exclusiveMaximum"});
            const auto* type = field.get("type");
            const auto kind = type ? type->as_string() : std::nullopt;
            if (kind != "string" && kind != "boolean" && kind != "integer" && kind != "null")
                throw schema_error(type ? field.at("type") : field.path, "expected a scalar draft-07 property type");
            if (const auto* fmt = field.get("format"); assert_formats && fmt)
            {
                static const auto formats = split_names(
                    "date-time date time ipv4 ipv6 uri uri-reference "
                    "uri-template json-pointer relative-json-pointer");
                if (!fmt->as_string() || !formats.contains(*fmt->as_string()))
                    throw schema_error(field.at("format"), "unsupported asserted draft-07 format");
            }
            return field;
        }
    };
}  // namespace cpp_yyjson_codegen::detail
