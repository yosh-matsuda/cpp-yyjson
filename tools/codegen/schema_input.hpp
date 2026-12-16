#pragma once

#include <charconv>
#include <cpp_yyjson.hpp>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include "names.hpp"

namespace cpp_yyjson_codegen
{
    struct location
    {
        std::string document, pointer;
        std::optional<std::string> source_pointer{};
        auto operator<=>(const location&) const = default;
        location operator+(const std::string& suffix) const
        {
            return {document, pointer + suffix,
                    source_pointer ? std::optional(*source_pointer + suffix) : std::nullopt};
        }
        location source() const { return {document, source_pointer ? *source_pointer : pointer}; }
        std::string text() const { return document + "#" + (source_pointer ? *source_pointer : pointer); }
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

        // Each keyword of a standard dialect: JSON Schema from draft 3 to 2020-12 without hyper-schema, and OpenAPI.
        inline bool known_keyword(std::string_view name)
        {
            static const std::set<std::string_view, std::less<>> names{
                "$schema", "$id", "id", "$ref", "$comment", "$defs", "definitions", "$anchor", "$dynamicRef",
                "$dynamicAnchor", "$recursiveRef", "$recursiveAnchor", "$vocabulary", "title", "description",
                "default", "examples", "readOnly", "writeOnly", "deprecated", "type", "enum", "const", "multipleOf",
                "maximum", "exclusiveMaximum", "minimum", "exclusiveMinimum", "maxLength", "minLength", "pattern",
                "items", "additionalItems", "prefixItems", "contains", "maxContains", "minContains", "maxItems",
                "minItems", "uniqueItems", "unevaluatedItems", "properties", "patternProperties",
                "additionalProperties", "propertyNames", "required", "dependentRequired", "dependentSchemas",
                "dependencies", "maxProperties", "minProperties", "unevaluatedProperties", "allOf", "anyOf", "oneOf",
                "not", "if", "then", "else", "format", "contentMediaType", "contentEncoding", "contentSchema",
                "extends", "disallow", "divisibleBy", "nullable", "discriminator", "xml", "externalDocs", "example"};
            return names.contains(name);
        }

        // The sites of the unknown keywords that the schemas of one run ignore. Null outside a run.
        inline thread_local std::set<location>* ignored_keywords = nullptr;

        class ignored_keyword_scope
        {
            std::set<location>* previous;

        public:
            explicit ignored_keyword_scope(std::set<location>& sink) : previous(ignored_keywords)
            {
                ignored_keywords = &sink;
            }
            ~ignored_keyword_scope() { ignored_keywords = previous; }
            ignored_keyword_scope(const ignored_keyword_scope&) = delete;
            ignored_keyword_scope& operator=(const ignored_keyword_scope&) = delete;
        };

        inline void ignore_keyword(const location& site)
        {
            if (ignored_keywords) ignored_keywords->insert(site);
        }

        // Whether --no-pattern drops the patterns of the schemas that the current run reads.
        inline thread_local bool drop_patterns = false;

        class drop_patterns_scope
        {
            bool previous;

        public:
            explicit drop_patterns_scope(bool drop) : previous(drop_patterns) { drop_patterns = drop; }
            ~drop_patterns_scope() { drop_patterns = previous; }
            drop_patterns_scope(const drop_patterns_scope&) = delete;
            drop_patterns_scope& operator=(const drop_patterns_scope&) = delete;
        };

        // Only a schema lowers a key pattern into a map. A table of names, such as properties, keeps its keys.
        enum class shape
        {
            raw,
            schema,
            deferred_schema
        };

        struct key_rule
        {
            std::string text;
            location at, keyword;
        };

        // How an object with patternProperties and no named key becomes a type. A universal pattern takes every
        // key, so the object is a map of its value. A relaxed object is a pattern object under --no-pattern.
        enum class pattern_kind
        {
            universal,
            object,
            relaxed
        };

        struct pattern_entry
        {
            std::string text;
            value schema;
            location at;
        };

        struct pattern_source
        {
            pattern_kind kind;
            location keyword;
            std::vector<pattern_entry> entries;  // in the order of the document
        };

        // A member that the schema removed, at its location in the source.
        struct dropped_member
        {
            std::string key;
            value schema;
            location at;
        };

        // A oneOf or an anyOf of string constants that became an enum.
        struct const_union
        {
            location keyword, first_const;
            std::vector<location> annotations;  // the annotations of the alternatives, which the enum drops
            std::optional<std::pair<location, std::string>> error;
        };

        struct object;

        struct composition_context
        {
            std::map<location, std::map<std::string, location, std::less<>>> field_origins;
            virtual void compose(object&) = 0;
            static inline thread_local composition_context* active = nullptr;
        };

        struct object
        {
            location path;
            std::map<std::string, value, std::less<>> members;
            bool nullable = false;
            bool untyped_nullable = false;  // an OpenAPI 3.0 nullable without a type
            bool null_branch = false;       // the alternative of a union with null, whose enum also takes null
            bool string_predicates = false;
            // The source of each key that a copy took from another schema.
            std::map<std::string, location, std::less<>> origins;
            // The pattern that each key of a map must match.
            std::optional<key_rule> key_pattern;
            // The site of a propertyNames that the schema dropped because every key satisfies it.
            std::optional<location> string_names;
            std::optional<const_union> constants;
            std::optional<pattern_source> patterns;
            // The members that classify_patterns removed. Only the checks of the source read them.
            std::vector<dropped_member> dropped;
            // The document that holds the members that lower_const_union makes.
            std::shared_ptr<const yyjson::reader::value> made;
            // The unknown keywords that the schema ignores.
            std::vector<std::string> ignored;

            explicit object(location where) : path(std::move(where)) {}
            object(value v, location where, shape form) : path(std::move(where))
            {
                const auto o = v.as_object();
                if (!o) throw schema_error(path, "expected an object");
                for (const auto& [key, val] : *o)
                {
                    std::string name{std::string_view(key)};
                    if (!members.emplace(name, val).second) throw schema_error(at(name), "duplicate key");
                }
                if (form != shape::raw)
                {
                    if (form == shape::schema && composition_context::active && get("allOf"))
                        composition_context::active->compose(*this);
                    for (auto it = members.begin(); it != members.end();)
                    {
                        if (known_keyword(it->first))
                        {
                            ++it;
                            continue;
                        }
                        ignore_keyword(at(it->first));
                        ignored.push_back(it->first);
                        it = members.erase(it);
                    }
                    drop_string_names();
                    lower_key_pattern();
                    classify_patterns();
                    string_predicates = composition_context::active && classify_string_predicates();
                    if (!string_predicates) lower_const_union();
                }
                else if (const auto* c = composition_context::active)
                {
                    const auto it = c->field_origins.find(path);
                    if (it != c->field_origins.end()) origins = it->second;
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
            void lower_nullable_constants()
            {
                if (!string_predicates) return;
                lower_const_union();
                if (constants) string_predicates = false;
            }
            void allow(std::initializer_list<std::string_view> keys) const
            {
                for (const auto& [k, v] : members)
                    if (std::ranges::find(keys, k) == keys.end()) throw schema_error(at(k), "unsupported keyword");
            }

        private:
            bool classify_string_predicates()
            {
                const auto* one = get("oneOf");
                const auto* any = get("anyOf");
                if (!one == !any || get("$ref")) return false;
                const auto* type = get("type");
                if (type && type->as_string() != "string") return false;
                for (const auto& [key, val] : members)
                    if (key != "type" && key != "oneOf" && key != "anyOf" && key != "title" && key != "description" &&
                        key != "default" && key != "$comment" && key != "examples" &&
                        !(key == "deprecated" && !path.pointer.empty()) &&
                        !(path.pointer.empty() &&
                          (key == "$schema" || key == "$id" || key == "$defs" || key == "definitions")))
                        return false;
                const auto list = (one ? one : any)->as_array();
                if (!list || list->size() < 2) return false;
                for (const auto v : *list)
                {
                    if (!v.is_object()) return false;
                    bool string = type != nullptr;
                    for (const auto branch = v.as_object(); const auto& [key, val] : *branch)
                    {
                        const std::string_view k(key);
                        if (k == "type" || k == "const")
                        {
                            if (!val.is_string() || (k == "type" && val.as_string() != "string")) return false;
                            string = true;
                        }
                        else if (k == "enum")
                        {
                            const auto choices = val.as_array();
                            if (!choices || choices->empty() ||
                                !std::ranges::all_of(*choices, [](value c) { return c.is_string(); }))
                                return false;
                            string = true;
                        }
                        else if (k != "minLength" && k != "maxLength" && k != "pattern" && k != "title" &&
                                 k != "description" && k != "examples" && k != "$comment" && known_keyword(k) &&
                                 !(k == "propertyNames" && string_key_rule(val)))
                            return false;
                    }
                    if (!string) return false;
                }
                static const auto carrier = yyjson::read("\"string\"");
                if (!type)
                {
                    members.emplace("type", carrier);
                    origins.emplace("type", at(one ? "oneOf" : "anyOf"));
                }
                return true;
            }

            bool empty_or_absent(std::string_view key, bool array) const
            {
                const auto* v = get(key);
                if (!v) return true;
                if (array)
                {
                    const auto list = v->as_array();
                    return list && list->empty();
                }
                const auto table = v->as_object();
                return table && table->empty();
            }

            // Every key is a string, so a propertyNames of {"type": "string"} constrains nothing. Gives the unknown
            // names beside the type, or nothing for another rule.
            static std::optional<std::vector<std::string_view>> string_key_rule(value rule)
            {
                const auto o = rule.as_object();
                if (!o) return std::nullopt;
                std::set<std::string_view> keys;
                std::vector<std::string_view> unknown;
                bool string = false;
                for (const auto& [key, val] : *o)
                {
                    const std::string_view name(key);
                    if (!keys.insert(name).second) return std::nullopt;
                    if (name == "type" && val.as_string() == "string")
                        string = true;
                    else if (known_keyword(name))
                        return std::nullopt;
                    else
                        unknown.push_back(name);
                }
                if (!string) return std::nullopt;
                return unknown;
            }

            void drop_string_names()
            {
                const auto* names = get("propertyNames");
                if (!names || !names->is_object() || get("$ref")) return;
                const auto keyword = at("propertyNames");
                static_cast<void>(object(*names, keyword, shape::raw));
                const auto unknown = string_key_rule(*names);
                if (!unknown) return;
                for (const auto name : *unknown) ignore_keyword(keyword + ("/" + pointer_token(name)));
                string_names = keyword;
                members.erase("propertyNames");
            }

            // An object, or an object or null, without a $ref.
            bool object_type() const
            {
                const auto* type = get("type");
                if (!type || get("$ref")) return false;
                if (const auto list = type->as_array())
                {
                    std::vector<std::string_view> names;
                    for (const auto& item : *list)
                        if (const auto name = item.as_string()) names.push_back(*name);
                    if (names.size() != list->size() || names.size() != 2 ||
                        !((names[0] == "object" && names[1] == "null") || (names[0] == "null" && names[1] == "object")))
                        return false;
                }
                else if (type->as_string() != "object")
                    return false;
                return true;
            }

            bool keyless_object() const
            {
                return object_type() && empty_or_absent("properties", false) && empty_or_absent("required", true) &&
                       empty_or_absent("dependentRequired", false);
            }

            // A map with one key pattern becomes a map with additionalProperties and key_pattern.
            void lower_key_pattern()
            {
                if (!keyless_object()) return;
                const auto* extra = get("additionalProperties");
                const auto* names = get("propertyNames");
                if (const auto* patterns = get("patternProperties"))
                {
                    const auto table = patterns->as_object();
                    if (!table || table->size() != 1 || !extra || !extra->is_false() || names) return;
                    const auto& [key, val] = *table->begin();
                    if (!val.is_object() && !val.is_true()) return;
                    const std::string text{std::string_view(key)};
                    const auto keyword = at("patternProperties");
                    if (text.find('\0') != std::string::npos)
                        throw schema_error(keyword, "a pattern cannot hold a NUL character");
                    const auto source = keyword + ("/" + pointer_token(text));
                    const auto copy = val;
                    members.erase("patternProperties");
                    members.erase("additionalProperties");
                    members.emplace("additionalProperties", copy);
                    origins.insert_or_assign("additionalProperties", source);
                    key_pattern = key_rule{text, source, keyword};
                    return;
                }
                if (!names || (extra && !extra->is_true() && !extra->is_object())) return;
                const auto rule = names->as_object();
                if (!rule) return;
                const auto keyword = at("propertyNames");
                std::set<std::string_view> keys;
                std::vector<std::string_view> unknown;
                std::optional<value> pattern;
                for (const auto& [key, val] : *rule)
                {
                    const std::string_view name(key);
                    if (!keys.insert(name).second)
                        throw schema_error(keyword + ("/" + pointer_token(name)), "duplicate key");
                    if (name == "pattern")
                        pattern.emplace(val);
                    else if (known_keyword(name))
                        return;
                    else
                        unknown.push_back(name);
                }
                const auto text = pattern ? pattern->as_string() : std::nullopt;
                if (!text) return;
                if (text->find('\0') != std::string_view::npos)
                    throw schema_error(keyword + "/pattern", "a pattern cannot hold a NUL character");
                for (const auto name : unknown) ignore_keyword(keyword + ("/" + pointer_token(name)));
                key_pattern = key_rule{std::string(*text), keyword + "/pattern", keyword};
                members.erase("propertyNames");
            }

            void drop(std::string_view key)
            {
                const auto it = members.find(key);
                dropped.push_back({it->first, it->second, at(key)});
                members.erase(it);
            }

            // Sorts an object with patternProperties that lower_key_pattern left: docs/json-schema.md gives the forms.
            void classify_patterns()
            {
                const auto* table = get("patternProperties");
                if (!table || !table->is_object() || get("propertyNames") || !object_type()) return;
                const auto* extra = get("additionalProperties");
                if (extra && !extra->is_bool() && !extra->is_object()) return;
                const auto keyword = at("patternProperties");
                const object raw(*table, keyword, shape::raw);
                if (raw.members.empty()) return;
                pattern_source found{pattern_kind::object, keyword, {}};
                for (const auto entries = table->as_object(); const auto& [key, val] : *entries)
                {
                    if (!val.is_object() && !val.is_true()) return;
                    std::string text{std::string_view(key)};
                    found.entries.push_back({text, val, keyword + ("/" + pointer_token(text))});
                }
                for (const auto& entry : found.entries)
                    if (entry.text.find('\0') != std::string::npos)
                        throw schema_error(keyword, "a pattern cannot hold a NUL character");
                const auto& first = found.entries.front();
                // A named key keeps the struct, whose extra map then receives no key.
                if (found.entries.size() == 1 && (first.text.empty() || first.text == ".*") && keyless_object())
                {
                    found.kind = pattern_kind::universal;
                    drop("patternProperties");
                    if (extra) drop("additionalProperties");
                    members.emplace("additionalProperties", first.schema);
                    origins.insert_or_assign("additionalProperties", first.at);
                }
                else if (drop_patterns)
                {
                    found.kind = pattern_kind::relaxed;
                    drop("patternProperties");
                    if (extra) drop("additionalProperties");
                }
                patterns = std::move(found);
            }

            // The constants of the alternatives, or nothing when an alternative is not a string constant.
            static std::optional<std::vector<value>> constants_of(const auto& list)
            {
                std::vector<value> texts;
                for (const auto& item : list)
                {
                    const auto alt = item.as_object();
                    if (!alt) return std::nullopt;
                    std::set<std::string_view> keys;
                    std::optional<value> text;
                    for (const auto& [key, val] : *alt)
                    {
                        const std::string_view name(key);
                        if (!keys.insert(name).second) return std::nullopt;
                        const bool fits = name == "const"     ? (text.emplace(val), val.is_string())
                                          : name == "type"    ? val.as_string() == "string"
                                          : name == "examples" ? val.is_array()
                                          : name == "title" || name == "description" || name == "$comment"
                                              ? val.is_string()
                                          : name == "propertyNames" ? string_key_rule(val).has_value()
                                                                    : !known_keyword(name);
                        if (!fits) return std::nullopt;
                    }
                    if (!text) return std::nullopt;
                    texts.push_back(*text);
                }
                return texts;
            }

            // A oneOf or an anyOf of string constants becomes a string enum. An error waits for the conversion,
            // so an unused definition passes as before.
            void lower_const_union()
            {
                const auto* one = get("oneOf");
                const auto* any = get("anyOf");
                if (!one == !any || get("$ref") || get("enum") || get("const")) return;
                if (const auto* type = get("type"); type && type->as_string() != "string") return;
                const std::string name = one ? "oneOf" : "anyOf";
                const auto list = (one ? one : any)->as_array();
                if (!list || list->empty()) return;
                const auto texts = constants_of(*list);
                if (!texts) return;
                const_union record{at(name), at(name) + "/0/const", {}, std::nullopt};
                for (const auto key : {"pattern", "format"})
                    if (!record.error && get(key))
                        record.error.emplace(at(key), std::string("a union of constants with ") + key +
                                                          " is not supported");
                std::string text = R"({"type":"string","enum":[)";
                std::set<std::string_view> seen;
                for (std::size_t i = 0; i < texts->size(); ++i)
                {
                    const auto item = record.keyword + ("/" + std::to_string(i));
                    for (const auto branch = (*list)[i].as_object(); const auto& [key, val] : *branch)
                        if (const std::string_view k(key); !known_keyword(k))
                            ignore_keyword(item + ("/" + pointer_token(k)));
                        else if (k == "propertyNames")
                        {
                            const auto unknown = string_key_rule(val);
                            for (const auto n : *unknown) ignore_keyword(item + ("/propertyNames/" + pointer_token(n)));
                        }
                        else if (k != "const" && k != "type")
                            record.annotations.push_back(item + ("/" + pointer_token(k)));
                    const auto c = *(*texts)[i].as_string();
                    if (!record.error && c.find('\0') != std::string_view::npos)
                        record.error.emplace(item + "/const", "expected a string without a NUL character");
                    if (!seen.insert(c).second)
                    {
                        if (one && !record.error) record.error.emplace(item + "/const", "duplicate constant");
                        continue;
                    }
                    if (seen.size() > 1) text += ',';
                    text += (*texts)[i].write();
                }
                made = std::make_shared<const yyjson::reader::value>(yyjson::read(text + "]}"));
                const auto keep_type = get("type") != nullptr;
                members.erase(name);
                for (const auto entries = made->as_object(); const auto& [key, val] : *entries)
                {
                    const std::string k{std::string_view(key)};
                    if (k == "type" && keep_type) continue;
                    members.emplace(k, val);
                    origins.insert_or_assign(k, record.keyword);
                }
                constants = std::move(record);
            }
        };

        // Throws the error that lower_const_union() kept for the conversion of s.
        inline void check_constants(const object& s)
        {
            if (s.constants && s.constants->error)
                throw schema_error(s.constants->error->first, s.constants->error->second);
        }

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

        struct parsed_integer
        {
            enum range
            {
                noninteger,
                below,
                fits,
                above
            } kind = noninteger;
            std::int64_t number = 0;
        };

        // Keep decimal bounds exact even when the mantissa exceeds the precision of double.
        inline parsed_integer integer(value v)
        {
            const auto raw = v.as_raw();
            if (!raw) return {};
            auto text = *raw;
            const auto negative = text.starts_with('-');
            const parsed_integer overflow{negative ? parsed_integer::below : parsed_integer::above};
            if (negative) text.remove_prefix(1);
            const auto e = text.find_first_of("eE");
            auto digits = std::string(text.substr(0, e));
            const auto dot = digits.find('.');
            std::int64_t scale = 0;
            if (dot != digits.npos)
            {
                scale = static_cast<std::int64_t>(digits.size() - dot - 1);
                digits.erase(dot, 1);
            }
            const auto first = digits.find_first_not_of('0');
            if (first == digits.npos) return {parsed_integer::fits, 0};
            digits.erase(0, first);
            while (digits.back() == '0')
            {
                digits.pop_back();
                --scale;
            }
            std::int64_t exponent = 0;
            if (e != text.npos)
            {
                auto power = text.substr(e + 1);
                if (power.starts_with('+')) power.remove_prefix(1);
                if (std::from_chars(power.data(), power.data() + power.size(), exponent).ec != std::errc())
                    return power.starts_with('-') ? parsed_integer{} : overflow;
            }
            if (exponent < scale) return {};
            if (exponent > scale + 18 || digits.size() > 19) return overflow;
            digits.append(static_cast<std::size_t>(exponent - scale), '0');
            if (negative) digits.insert(0, "-");
            std::int64_t n;
            if (std::from_chars(digits.data(), digits.data() + digits.size(), n).ec != std::errc()) return overflow;
            return {parsed_integer::fits, n};
        }

        inline void infer_scalar_type(object& s, dialect language)
        {
            for (const auto key : {"type", "$ref", "properties", "propertyNames", "items", "oneOf", "anyOf", "allOf"})
                if (s.get(key)) return;
            static const auto types = yyjson::read(R"(["string","boolean","integer"])");
            std::size_t index = 0;
            if (const auto* e = s.get("enum"))
            {
                const auto list = e->as_array();
                if (!list || list->empty() || !std::ranges::all_of(*list, [](value v) { return v.is_string(); }))
                    return;
            }
            else if (const auto* c = s.get("const"); c && language != dialect::openapi30)
            {
                if (c->is_bool())
                    index = 1;
                else if (integer(*c).kind == parsed_integer::fits)
                    index = 2;
                else if (!c->is_string())
                    return;
            }
            else
                return;
            s.members.emplace("type", (*types.as_array())[index]);
            s.origins.emplace("type", s.at(s.get("enum") ? "enum" : "const"));
            s.untyped_nullable = false;
        }

        inline object schema_at(value v, const location& path, dialect language)
        {
            if (language != dialect::openapi30 && v.is_true()) return object(path);
            object s(v, path, shape::schema);
            if (language == dialect::openapi30)
            {
                if (s.key_pattern) throw schema_error(s.key_pattern->keyword, "not an OpenAPI 3.0 keyword");
                if (s.string_names) throw schema_error(*s.string_names, "not an OpenAPI 3.0 keyword");
                if (s.constants) throw schema_error(s.constants->first_const, "not an OpenAPI 3.0 keyword");
                if (s.patterns) throw schema_error(s.patterns->keyword, "not an OpenAPI 3.0 keyword");
                if (const auto* ref = s.get("$ref"))
                {
                    const auto copy = *ref;
                    s.members.clear();
                    s.members.emplace("$ref", copy);
                    return s;
                }
                for (const auto& name : s.ignored)
                    if (!name.starts_with("x-")) throw schema_error(s.at(name), "unsupported keyword");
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
            infer_scalar_type(s, language);
            return s;
        }
    }  // namespace detail
}  // namespace cpp_yyjson_codegen
