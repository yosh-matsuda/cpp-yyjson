#pragma once

#include "draft7.hpp"

namespace cpp_yyjson_codegen::detail
{
    class object_products : public composition_context
    {
        const object root;
        const bool draft7;
        composition_context* previous;
        std::map<location, object> cache;

        static bool annotation(std::string_view k)
        {
            return k == "title" || k == "description" || k == "$comment" || k == "examples";
        }

        std::pair<value, location> definition(const object& ref) const
        {
            const auto site = ref.at("$ref");
            const auto text = ref.get("$ref")->as_string();
            if (!text || !text->starts_with("#/") || !yyjson::detail::formats::uri_reference(*text))
                throw schema_error(site, "expected a local definition reference in allOf");
            const auto path = decode_ref(text->substr(1), site, false);
            for (const auto key : {"$defs", "definitions"})
            {
                if (!draft7 && key == std::string_view("definitions")) continue;
                const auto* table = root.get(key);
                if (!table || !table->is_object()) continue;
                const object defs(*table, root.at(key), shape::raw);
                for (const auto& [name, val] : defs.members)
                    if (defs.at(name).pointer == path) return {val, defs.at(name)};
            }
            throw schema_error(site, "expected a pointer to a named definition in allOf");
        }

        void check_scope(value node, const location& path, std::set<location>& visiting, std::set<location>& complete,
                         unsigned depth) const
        {
            if (depth > 100) throw schema_error(path, "schema nesting exceeds 100 levels");
            if (!node.is_object()) return;
            const object s(node, path, shape::raw);
            for (const auto key : {"$id", "$schema", "$anchor", "$dynamicAnchor"})
                if (s.get(key)) throw schema_error(s.at(key), "nested resource in allOf");
            if (s.get("$ref"))
            {
                const auto [target, dest] = definition(s);
                if (visiting.contains(dest)) throw schema_error(s.at("$ref"), "cyclic allOf operand");
                if (!complete.contains(dest))
                {
                    visiting.insert(dest);
                    check_scope(target, dest, visiting, complete, depth + 1);
                    visiting.erase(dest);
                    complete.insert(dest);
                }
                if (draft7) return;
            }
            for (const auto key :
                 {"properties", "patternProperties", "dependentSchemas", "dependencies", "$defs", "definitions"})
                if (const auto* v = s.get(key); v && v->is_object())
                    for (const auto entries = v->as_object(); const auto& [k, child] : *entries)
                        check_scope(child, s.at(key) + ("/" + pointer_token(std::string_view(k))), visiting, complete,
                                    depth + 1);
            for (const auto key : {"items", "additionalProperties", "contains", "not", "if", "then", "else",
                                   "propertyNames", "oneOf", "allOf", "anyOf", "prefixItems", "unevaluatedProperties",
                                   "unevaluatedItems", "additionalItems", "contentSchema"})
                if (const auto* v = s.get(key))
                {
                    if (const auto a = v->as_array())
                        for (std::size_t i = 0; i < a->size(); ++i)
                            check_scope((*a)[i], s.at(key) + ("/" + std::to_string(i)), visiting, complete, depth + 1);
                    else
                        check_scope(*v, s.at(key), visiting, complete, depth + 1);
                }
        }

        void flatten(object& s)
        {
            const auto site = s.at("allOf");
            const auto a = s.get("allOf")->as_array();
            if (!a || a->empty()) throw schema_error(site, "expected a nonempty array of schemas");
            std::vector<object> operands;
            std::set<location> losses;
            const auto note = [&](const object& source, const std::string& k, value v) {
                if (k == "examples" ? !v.is_array() : !v.is_string())
                    throw schema_error(source.at(k), "invalid allOf annotation");
                losses.insert(source.at(k));
            };
            for (std::size_t i = 0; i < a->size(); ++i)
            {
                object op((*a)[i], site + ("/" + std::to_string(i)), shape::raw);
                if (std::ranges::all_of(op.members, [](const auto& m) { return annotation(m.first); }))
                    for (const auto& [k, v] : op.members) note(op, k, v);
                else
                    operands.push_back(std::move(op));
            }
            if (operands.empty() && !s.get("type")) return;
            if (!operands.empty() && s.get("type") && s.get("type")->as_string() != "object")
                throw schema_error(site, "unsupported keyword");
            s.members.erase("allOf");
            if (operands.empty() && s.get("type"))
            {
                omitted.merge(losses);
                return;
            }
            const auto envelope = [&](std::string_view k) {
                return s.path == root.path &&
                       (k == "$schema" || k == "$id" || k == "$defs" || (draft7 && k == "definitions"));
            };
            if (operands.size() == 1 && operands[0].members.size() == 1 && operands[0].get("$ref") &&
                std::ranges::all_of(s.members, [&](const auto& m) { return annotation(m.first) || envelope(m.first); }))
            {
                const auto& op = operands[0];
                const auto [val, path] = definition(op);
                std::set<location> visited{s.path.source(), path}, done;
                check_scope(val, path, visited, done, 1);
                if (draft7 && s.get("$id"))
                    throw schema_error(site, "a root reference wrapper cannot change the base URI");
                for (auto it = s.members.begin(); it != s.members.end();)
                    if (annotation(it->first))
                    {
                        note(s, it->first, it->second);
                        it = s.members.erase(it);
                    }
                    else
                        ++it;
                s.members.emplace("$ref", *op.get("$ref"));
                s.origins.emplace("$ref", op.at("$ref"));
                omitted.merge(losses);
                return;
            }
            std::map<std::string, value> fields;
            std::map<std::string, location, std::less<>> origins;
            std::map<std::string, location> required;
            std::vector<std::pair<location, std::size_t>> closed;
            std::set<location> visiting{s.path.source()}, complete;
            const auto placeholder = [](value v) { return v.is_true() || (v.is_object() && v.as_object()->empty()); };
            const auto collect = [&](const object& source, bool outer) {
                for (const auto& [k, v] : source.members)
                    if (annotation(k))
                    {
                        if (!outer) note(source, k, v);
                    }
                    else if (!(outer && envelope(k)) && k != "type" && k != "properties" && k != "required" &&
                             k != "additionalProperties")
                        throw schema_error(source.at(k), "unsupported allOf operand keyword");
                if (const auto* t = source.get("type"); t ? t->as_string() != "object" : !outer)
                    throw schema_error(source.path, "expected an explicit object operand");
                const auto* ap = source.get("additionalProperties");
                if (ap && !ap->is_bool())
                    throw schema_error(source.at("additionalProperties"), "expected a boolean in an allOf operand");
                auto count = std::size_t{0};
                if (const auto* p = source.get("properties"))
                {
                    const object table(*p, source.at("properties"), shape::raw);
                    count = table.members.size();
                    for (const auto& [k, v] : table.members)
                    {
                        if (const auto it = fields.find(k); it != fields.end())
                        {
                            if (placeholder(v)) continue;
                            if (!placeholder(it->second)) throw schema_error(table.at(k), "duplicate allOf property");
                            fields.erase(it);
                        }
                        fields.emplace(k, v);
                        auto at = s.at("properties") + ("/" + pointer_token(k));
                        const auto source = table.at(k).source();
                        if (at.pointer != source.pointer) at.source_pointer = source.pointer;
                        origins.insert_or_assign(k, std::move(at));
                        check_scope(v, table.at(k), visiting, complete, 1);
                    }
                }
                if (ap && ap->is_false()) closed.emplace_back(source.at("additionalProperties"), count);
                if (const auto* r = source.get("required"))
                {
                    const auto list = r->as_array();
                    if (!list) throw schema_error(source.at("required"), "expected an array");
                    std::set<std::string> unique;
                    for (const auto item : *list)
                    {
                        const auto k = item.as_string();
                        if (!k || !unique.emplace(*k).second)
                            throw schema_error(source.at("required"), "expected unique property names");
                        required.emplace(*k, source.at("required"));
                    }
                }
            };
            collect(s, true);
            for (auto op : operands)
            {
                std::set<location> chain;
                while (op.get("$ref"))
                {
                    op.allow({"$ref"});
                    const auto [val, path] = definition(op);
                    op = object(val, path, shape::raw);
                    if (!chain.insert(op.path).second || chain.size() > 100 || op.path == s.path.source())
                        throw schema_error(op.path, "cyclic or overlong allOf reference chain");
                }
                collect(op, false);
            }
            if (fields.empty()) throw schema_error(site, "expected at least one allOf property");
            // Each table has unique keys and is a subset of the union.
            for (const auto& [where, count] : closed)
                if (count != fields.size()) throw schema_error(where, "closed object excludes an allOf property");
            std::string text = R"({"type":"object","properties":{)";
            for (const auto& [k, v] : fields)
            {
                if (text.back() != '{') text += ',';
                text += yyjson::value(k).write();
                text += ':';
                text += v.write();
            }
            text += R"(},"required":[)";
            for (const auto& [k, where] : required)
            {
                if (!fields.contains(k)) throw schema_error(where, "required key lacks an allOf property schema");
                if (text.back() != '[') text += ',';
                text += yyjson::value(k).write();
            }
            text += closed.empty() ? "]}" : R"(],"additionalProperties":false})";
            s.made = std::make_shared<const yyjson::reader::value>(yyjson::read(text, yyjson::ReadFlag::NumberAsRaw));
            for (const auto entries = s.made->as_object(); const auto& [k, v] : *entries)
            {
                std::string key{std::string_view(k)};
                s.members.erase(key);
                s.members.emplace(std::move(key), v);
            }
            field_origins.emplace(s.at("properties"), std::move(origins));
            omitted.merge(losses);
        }

    public:
        std::set<location> omitted;
        object_products(value doc, const location& entry, bool enabled)
            : root(doc, entry, shape::raw),
              draft7(root.get("$schema") && draft7_dialect(*root.get("$schema"))),
              previous(active)
        {
            active = enabled ? this : nullptr;
        }
        ~object_products() { active = previous; }

        void compose(object& s) override
        {
            if (s.path.document != root.path.document || (draft7 && s.get("$ref"))) return;
            if (const auto it = cache.find(s.path); it != cache.end())
            {
                s = object(it->second);
                return;
            }
            flatten(s);
            cache.emplace(s.path, s);
        }
    };
}  // namespace cpp_yyjson_codegen::detail
