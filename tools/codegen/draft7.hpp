#pragma once

#include "documents.hpp"

namespace cpp_yyjson_codegen::detail
{
    using resource_files = std::vector<std::pair<std::string, fs::path>>;

    inline bool draft7_dialect(const value& v)
    {
        const auto uri = v.as_string();
        return uri == "http://json-schema.org/draft-07/schema#" || uri == "http://json-schema.org/draft-07/schema";
    }

    class draft7_registry
    {
    public:
        struct resource
        {
            std::string document, base;
            std::map<std::string, std::pair<std::string, value>> definitions;
        };

        // A property schema after its references, with the resource that encloses it. A named definition is
        // empty for an inline schema.
        struct resolved
        {
            object schema;
            const resource* owner;
            std::string definition, name;
        };

    private:
        std::map<std::string, resource> resources;
        std::map<std::string, const resource*> names;
        const resource* entry;

        void bind(const std::string& uri, const resource& item, const location& site)
        {
            const auto [it, inserted] = names.emplace(uri, &item);
            if (!inserted && it->second != &item) throw schema_error(site, "conflicting draft-07 resource URI: " + uri);
        }

        const resource* add(const object& root, const std::string& retrieval)
        {
            auto base = retrieval;
            // Draft-07 ignores each sibling of $ref, and the constructor rejects a resource with a root $ref.
            if (const auto* id = root.get("$id"); id && !root.get("$ref"))
                base = absolute_id(id->as_string().value_or(""), root.at("$id"));
            const auto [it, inserted] = resources.try_emplace(base, resource{root.path.document, base, {}});
            auto& item = it->second;
            if (item.document != root.path.document)
                throw schema_error(root.get("$id") ? root.at("$id") : root.path,
                                   "conflicting draft-07 resource URI: " + base);
            if (!base.empty()) bind(base, item, root.path);
            if (!retrieval.empty()) bind(retrieval, item, root.path);
            if (!inserted) return &item;
            if (const auto* v = root.get("definitions"))
            {
                const object defs(*v, root.at("definitions"), shape::raw);
                for (const auto& [name, node] : defs.members)
                {
                    if (!node.is_object() && !node.is_bool())
                        throw schema_error(defs.at(name), "expected a schema object or a boolean");
                    item.definitions.emplace(defs.at(name).pointer, std::pair{name, node});
                }
            }
            // Draft-07 does not know $defs, but a pointer can select its entry. follow checks the selected entry.
            if (const auto* v = root.get("$defs"); v && v->is_object())
            {
                const object defs(*v, root.at("$defs"), shape::raw);
                for (const auto& [name, node] : defs.members)
                    item.definitions.emplace(defs.at(name).pointer, std::pair{name, node});
            }
            return &item;
        }

        static void check_nested_ids(const object& schema, unsigned depth)
        {
            if (schema.get("$ref")) return;
            if (depth > 100) throw schema_error(schema.path, "schema nesting exceeds 100 levels");
            if (depth && schema.get("$id"))
                throw schema_error(schema.at("$id"), "nested draft-07 identifiers are not supported with --resource");
            if (!depth) check_defs(schema);
            const auto child = [&](value v, const location& path) {
                if (v.is_object()) check_nested_ids(object(v, path, shape::raw), depth + 1);
            };
            // A schema object of the root keeps the members that it lowered in dropped, not in members.
            for (const auto& d : schema.dropped)
                if (d.key == "patternProperties")
                {
                    const object entries(d.schema, d.at, shape::raw);
                    for (const auto& [name, node] : entries.members) child(node, entries.at(name));
                }
                else
                    child(d.schema, d.at);
            for (const auto key : {"definitions", "properties", "patternProperties", "dependencies"})
                if (const auto* v = schema.get(key); v && v->is_object())
                {
                    const object entries(*v, schema.at(key), shape::raw);
                    for (const auto& [name, node] : entries.members) child(node, entries.at(name));
                }
            for (const auto key : {"additionalItems", "additionalProperties", "contains", "propertyNames", "if", "then",
                                   "else", "not", "items"})
                if (const auto* v = schema.get(key)) child(*v, schema.at(key));
            for (const auto key : {"items", "allOf", "anyOf", "oneOf"})
                if (const auto* v = schema.get(key))
                {
                    const auto path = schema.at(key);
                    if (const auto list = v->as_array())
                    {
                        std::size_t n = 0;
                        for (const auto& node : *list) child(node, path + "/" + std::to_string(n++));
                    }
                }
        }

        // Only the root $defs holds definitions, so a $defs at another depth stays unchecked, as an unknown keyword.
        static void check_defs(const object& root)
        {
            if (const auto* defs = root.get("$defs"); defs && defs->is_object())
            {
                const object entries(*defs, root.at("$defs"), shape::raw);
                for (const auto& [key, node] : entries.members)
                    if (node.is_object()) check_nested_ids(object(node, entries.at(key), shape::raw), 1);
            }
        }

    public:
        draft7_registry(const draft7_registry&) = delete;
        draft7_registry& operator=(const draft7_registry&) = delete;

        draft7_registry(const object& root, documents& docs, const resource_files& files) : entry(add(root, {}))
        {
            std::set<std::string> registered, checked;
            if (!files.empty() && !root.get("$ref"))
                check_nested_ids(root, 0);
            else if (const auto* defs = root.get("definitions"); !files.empty() && defs && defs->is_object())
            {
                const object entries(*defs, root.at("definitions"), shape::raw);
                for (const auto& [key, node] : entries.members)
                    if (node.is_object()) check_nested_ids(object(node, entries.at(key), shape::raw), 1);
            }
            if (!files.empty() && root.get("$ref")) check_defs(root);
            checked.insert(root.path.document);
            for (const auto& [uri, path] : files)
            {
                const auto retrieval = absolute_id(uri, {path.string(), ""});
                if (!registered.insert(retrieval).second)
                    throw schema_error({path.string(), ""}, "repeated draft-07 retrieval URI: " + retrieval);
                const auto name = docs.load(path, {path.string(), ""});
                const auto doc = name == root.path.document ? root : docs.external_root(name);
                if (const auto* d = doc.get("$schema"); d && !draft7_dialect(*d))
                    throw schema_error(doc.at("$schema"), "expected a draft-07 resource");
                if (doc.get("openapi") && doc.get("info") &&
                    (doc.get("components") || doc.get("paths") || doc.get("webhooks")))
                    throw schema_error(doc.at("openapi"), "expected a draft-07 resource");
                if (doc.get("$ref")) throw schema_error(doc.at("$ref"), "root references are not supported");
                if (checked.insert(name).second) check_nested_ids(doc, 0);
                add(doc, retrieval);
            }
        }

        const resource* root() const { return entry; }

        // The type name of a draft-07 schema, and whether its type also admits null.
        static std::pair<std::optional<std::string_view>, bool> kind(const object& field)
        {
            const auto* type = field.get("type");
            if (!type || type->is_string()) return {type ? type->as_string() : std::nullopt, false};
            if (const auto a = type->as_array(); a && a->size() == 2)
            {
                const auto first = (*a)[0].as_string(), second = (*a)[1].as_string();
                if (first && second && (*first == "null") != (*second == "null"))
                    return {*first == "null" ? second : first, true};
            }
            throw schema_error(field.at("type"), "expected one draft-07 type name, or one and null");
        }

        // Follows the $ref chain of a schema in current to the definition at its end, without a check of its type.
        resolved follow(object field, const resource* current) const
        {
            std::string definition, name;
            std::set<std::pair<std::string, std::string>> seen;
            while (const auto* ref = field.get("$ref"))
            {
                const auto site = field.at("$ref");
                const auto text = ref->as_string();
                if (!text || !yyjson::detail::formats::uri_reference(*text))
                    throw schema_error(site, "expected a URI reference");
                const auto hash = text->find('#');
                const auto uri = text->substr(0, hash);
                if (!uri.empty())
                {
                    if (current->base.empty() && !yyjson::detail::formats::uri(uri))
                        throw schema_error(site, "relative draft-07 reference has no base URI");
                    const auto target = resolve_uri(current->base, uri);
                    const auto it = names.find(target);
                    if (it == names.end()) throw schema_error(site, "unregistered draft-07 resource URI: " + target);
                    current = it->second;
                }
                const auto pointer = hash == text->npos ? "" : decode_ref(text->substr(hash + 1), site, false);
                if (!pointer.starts_with('/'))
                    throw schema_error(site, "expected a JSON Pointer to a property definition");
                const auto it = current->definitions.find(pointer);
                if (it == current->definitions.end()) throw schema_error(site, "expected a pointer to a definition");
                if (!seen.emplace(current->base, pointer).second)
                    throw schema_error(site, "cyclic draft-07 property reference");
                if (seen.size() > 100) throw schema_error(site, "reference chain exceeds 100 levels");
                const location target{current->document, pointer};
                if (!it->second.second.is_object() && !it->second.second.is_true())
                    throw schema_error(target, "expected a draft-07 schema object or true");
                field = it->second.second.is_true() ? object(target) : object(it->second.second, target, shape::schema);
                definition = pointer;
                name = it->second.first;
            }
            infer_scalar_type(field, dialect::json_schema);
            return {std::move(field), current, std::move(definition), std::move(name)};
        }

        resolved property(object field, bool assert_formats, const resource* current) const
        {
            auto target = follow(std::move(field), current);
            const auto& schema = target.schema;
            check_constants(schema);
            const auto* type = schema.get("type");
            if (!type && any_value(schema)) return target;
            if (!type && schema.get("properties")) throw schema_error(schema.path, "expected a draft-07 property type");
            const auto kind = draft7_registry::kind(schema).first;
            if (schema.string_predicates) return target;
            if (kind == "array" || kind == "object") return target;
            schema.allow({"type", "title", "description", "$comment", "default", "enum", "const", "examples", "format",
                          "minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum", "minLength", "maxLength",
                          "pattern"});
            if (kind != "string" && kind != "boolean" && kind != "integer" && kind != "number" && kind != "null")
                throw schema_error(type ? schema.at("type") : schema.path, "expected a scalar draft-07 property type");
            if (const auto* fmt = schema.get("format"); assert_formats && fmt)
            {
                static const auto formats = split_names(
                    "date-time date time ipv4 ipv6 uri uri-reference "
                    "uri-template json-pointer relative-json-pointer");
                if (!fmt->as_string() || !formats.contains(*fmt->as_string()))
                    throw schema_error(schema.at("format"), "unsupported asserted draft-07 format");
            }
            return target;
        }
    };
}  // namespace cpp_yyjson_codegen::detail
