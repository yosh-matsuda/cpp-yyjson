#pragma once

#include <charconv>
#include <cpp_yyjson.hpp>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "names.hpp"

namespace cpp_yyjson_codegen
{
    struct options
    {
        std::string ns, root;
        bool writing = false;
        bool cpp26 = false;
        bool assert_formats = false;
    };

    struct diagnostic
    {
        std::string pointer, category, operation, message;
    };

    struct result
    {
        std::string header;
        std::vector<diagnostic> warnings;
    };

    struct schema_error : std::runtime_error
    {
        schema_error(const std::string& path, const std::string& message) : std::runtime_error(path + ": " + message) {}
    };

    namespace detail
    {
        using value = yyjson::reader::const_value_ref;
        using settings = std::vector<std::string>;

        struct object
        {
            std::string path;
            std::map<std::string, value, std::less<>> members;

            object(value v, std::string location) : path(std::move(location))
            {
                const auto o = v.as_object();
                if (!o) throw schema_error(path, "expected an object");
                for (const auto& [key, val] : *o)
                {
                    std::string name{std::string_view(key)};
                    if (!members.emplace(name, val).second) throw schema_error(at(name), "duplicate key");
                }
            }

            std::string at(std::string_view key) const { return path + "/" + pointer_token(key); }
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

        inline std::string join(const settings& items, std::string_view separator = ", ")
        {
            std::string out;
            for (const auto& item : items)
            {
                if (!out.empty()) out += separator;
                out += item;
            }
            return out;
        }

        inline std::string int_literal(std::int64_t v)
        {
            if (v == std::numeric_limits<std::int64_t>::min()) return "(-9223372036854775807LL - 1)";
            return std::to_string(v);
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

        struct field
        {
            std::string type, name, init;
            settings annotations;
        };

        class generator
        {
            const options& opts;
            std::set<std::string> names;
            std::string declarations, specializations;
            std::vector<diagnostic> warnings;
            bool one_of_presence = false;

            struct target
            {
                object schema;
                std::string name;
                enum
                {
                    fresh,
                    active,
                    done
                } state = fresh;
            };
            std::map<std::string, target> targets;
            std::string forwards;

            std::string qualified(const std::string& name) const
            {
                return (opts.ns.empty() ? "::" : "::" + opts.ns + "::") + name;
            }

            void warn(const std::string& path, std::string category, std::string operation, std::string message)
            {
                warnings.push_back({path, std::move(category), std::move(operation), std::move(message)});
            }

            static void metadata(const object& schema, settings& annotations)
            {
                for (const auto key : {"title", "description"})
                    if (const auto* v = schema.get(key))
                    {
                        const auto text = v->as_string();
                        if (!text) throw schema_error(schema.at(key), "expected a string");
                        annotations.push_back(std::string("::yyjson::") + key + "(" + literal(*text) + ")");
                    }
            }

            static std::string attributes(const settings& items)
            {
                return items.empty() ? "" : "[[= " + join(items, ", = ") + "]] ";
            }

            void emit(const std::string& name, settings annotations, const std::vector<field>& fields)
            {
                declarations += "struct " + (opts.cpp26 ? attributes(annotations) : "") + name + "\n{\n";
                for (const auto& f : fields)
                {
                    declarations += "    " + (opts.cpp26 ? attributes(f.annotations) : "") + f.type + " " + f.name +
                                    "{" + f.init + "};\n";
                    if (!opts.cpp26 && !f.annotations.empty())
                        annotations.push_back("::yyjson::field(" + literal(f.name) + ", " + join(f.annotations) + ")");
                }
                declarations += "};\n\n";
                if (!opts.cpp26)
                    specializations += "template <>\ninline constexpr auto yyjson::annotations<" + qualified(name) +
                                       "> = ::yyjson::annotate(\n    " + join(annotations, ",\n    ") + ");\n\n";
            }

            std::string reference(const object& s, bool required, unsigned depth)
            {
                s.allow({"$ref"});
                const auto ref = s.get("$ref")->as_string();
                if (!ref) throw schema_error(s.at("$ref"), "expected a reference string");
                if (!ref->starts_with('#')) throw schema_error(s.at("$ref"), "expected a same-document fragment");
                std::string fragment = "#";
                for (std::size_t i = 1; i < ref->size(); ++i)
                {
                    if ((*ref)[i] != '%')
                    {
                        fragment += (*ref)[i];
                        continue;
                    }
                    unsigned byte;
                    const auto hex = ref->substr(i + 1, 2);
                    const auto end = hex.data() + hex.size();
                    const auto parsed = std::from_chars(hex.data(), end, byte, 16);
                    if (hex.size() != 2 || parsed.ec != std::errc() || parsed.ptr != end)
                        throw schema_error(s.at("$ref"), "invalid percent escape");
                    fragment += static_cast<char>(byte);
                    i += 2;
                }
                const auto it = targets.find(fragment);
                if (it == targets.end())
                    throw schema_error(s.at("$ref"), "expected # or a local $defs object reference");
                auto& t = it->second;
                if (t.state == target::active)
                {
                    if (required) throw schema_error(s.at("$ref"), "a required recursive reference is not supported");
                    return "::yyjson::indirect<" + qualified(t.name) + ">";
                }
                if (t.state == target::fresh) named_object(t, depth + 1);
                return qualified(t.name);
            }

            field property(const object& s, const std::string& hint, bool required, bool keep_presence, unsigned depth)
            {
                field f;
                if (s.get("$ref"))
                {
                    f.type = reference(s, required, depth);
                    if (required)
                        f.annotations.emplace_back("::yyjson::required");
                    else
                        f.type = "::std::optional<" + f.type + ">";
                    return f;
                }
                const auto* type = s.get("type");
                if (!type) throw schema_error(s.path, "expected a property with a type");
                auto kind = type->as_string();
                bool nullable = false;
                if (const auto a = type->as_array(); a && a->size() == 2)
                {
                    const auto first = (*a)[0].as_string(), second = (*a)[1].as_string();
                    if (first && second && ((*first == "null") != (*second == "null")))
                    {
                        nullable = true;
                        kind = *first == "null" ? second : first;
                    }
                }

                std::optional<std::string> init;
                bool valid = true;
                const auto* d = s.get("default");
                if (kind == "object")
                {
                    if (d) throw schema_error(s.at("default"), "object defaults are not supported");
                    const auto name = unique_name(hint, names, opts.ns.empty());
                    structure(s, name, depth + 1);
                    f.type = qualified(name);
                }
                else
                {
                    metadata(s, f.annotations);
                    if (kind == "integer")
                    {
                        s.allow({"type", "default", "minimum", "maximum", "title", "description"});
                        f.type = "::std::int64_t";
                        const auto n = d ? integer(*d) : parsed_integer{};
                        valid = !d || n.kind != parsed_integer::noninteger;
                        if (n.kind == parsed_integer::fits) init = int_literal(n.number);
                        std::optional<std::int64_t> lower;
                        for (const auto key : {std::string_view("minimum"), std::string_view("maximum")})
                            if (const auto* bound = s.get(key))
                            {
                                const auto parsed = integer(*bound);
                                if (parsed.kind != parsed_integer::fits)
                                    throw schema_error(s.at(key), "expected a signed 64-bit integer bound");
                                const auto b = parsed.number;
                                if (key == "minimum")
                                {
                                    lower = b;
                                    if (n.kind == parsed_integer::below ||
                                        (n.kind == parsed_integer::fits && n.number < b))
                                        valid = false;
                                }
                                else
                                {
                                    if (lower && *lower > b)
                                        throw schema_error(s.at(key), "the maximum is below the minimum");
                                    if (n.kind == parsed_integer::above ||
                                        (n.kind == parsed_integer::fits && n.number > b))
                                        valid = false;
                                }
                                f.annotations.push_back("::yyjson::" + std::string(key) + "(" + int_literal(b) + ")");
                            }
                        if (!s.get("minimum") || !s.get("maximum"))
                            warn(s.at("type"), "rejects-valid", "read", "integer values must fit in std::int64_t");
                    }
                    else
                    {
                        if (kind == "string")
                        {
                            s.allow({"type", "default", "title", "description", "format"});
                            f.type = "::std::string";
                            valid = !d || d->is_string();
                            if (d && d->is_string()) init = literal(*d->as_string(), "::std::string");
                            if (const auto* fmt = s.get("format"))
                            {
                                const auto text = fmt->as_string();
                                if (!text) throw schema_error(s.at("format"), "expected a format name");
                                if (opts.assert_formats)
                                {
                                    const auto index = yyjson::detail::builtin_format_index(*text);
                                    if (index == std::size(yyjson::detail::builtin_formats))
                                        throw schema_error(s.at("format"), "no built-in checker for this format");
                                    if (init) valid = yyjson::detail::builtin_formats[index].second(*d->as_string());
                                }
                                f.annotations.push_back(std::string(opts.assert_formats ? "::yyjson::format_assertion("
                                                                                        : "::yyjson::format(") +
                                                        literal(*text) + ")");
                            }
                        }
                        else if (kind == "boolean")
                        {
                            s.allow({"type", "default", "title", "description"});
                            f.type = "bool";
                            valid = !d || d->is_bool();
                            if (d && d->is_bool()) init = d->is_true() ? "true" : "false";
                        }
                        else
                            throw schema_error(s.at("type"), "unsupported property type");
                    }
                }
                if (nullable)
                {
                    f.type = "::yyjson::nullable<" + f.type + ">";
                    if (d && d->is_null())
                    {
                        init = "";
                        valid = true;
                    }
                }
                if (required)
                {
                    f.annotations.emplace_back("::yyjson::required");
                    if (init && valid) f.init = *init;
                }
                else if (init && !opts.writing && !keep_presence)
                {
                    f.init = *init;
                    f.annotations.emplace_back("::yyjson::default_");
                }
                else
                    f.type = "::std::optional<" + f.type + ">";

                if (d && !required && !opts.writing)
                {
                    if (!init)
                        warn(s.at("default"), "metadata-loss", "read", "the field cannot hold this default");
                    else if (keep_presence)
                        warn(s.at("default"), "metadata-loss", "read", "a missing key must remain absent");
                }
                if (d && !valid)
                    warn(s.at("default"), "schema-quality", "schema", "the default does not satisfy its constraints");
                if (d && (required || !init || !valid || opts.writing || keep_presence))
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(s.at("default"), "metadata-loss", op, "the regenerated schema omits this default");
                return f;
            }

            void named_object(target& t, unsigned depth)
            {
                if (!t.schema.get("type") || t.schema.get("type")->as_string() != "object")
                    throw schema_error(t.schema.path, "expected an object schema");
                forwards += "struct " + t.name + ";\n";
                t.state = target::active;
                structure(t.schema, t.name, depth);
                t.state = target::done;
            }

            void union_type(const object& s, const std::string& name, const std::string& keyword)
            {
                s.allow({keyword});
                const auto list = s.get(keyword)->as_array();
                if (!list || list->empty()) throw schema_error(s.at(keyword), "expected a nonempty array");
                settings alts;
                std::set<std::string> seen_types;
                one_of_presence = keyword == "oneOf" && list->size() > 1;
                for (const auto& v : *list)
                {
                    const auto index = std::to_string(alts.size());
                    const auto alt = object(v, s.at(keyword) + "/" + index);
                    if (alt.get("$ref"))
                        alts.push_back(reference(alt, true, 0));
                    else
                    {
                        if (!alt.get("type") || alt.get("type")->as_string() != "object")
                            throw schema_error(alt.path, "expected an object alternative");
                        const auto type = unique_name(name + "_" + index, names, opts.ns.empty());
                        structure(alt, type, 1);
                        alts.push_back(qualified(type));
                    }
                    if (keyword == "oneOf" && !seen_types.insert(alts.back()).second)
                        throw schema_error(alt.path, "oneOf cannot use the same object type twice");
                }
                declarations += "using " + name +
                                " = ::yyjson::" + (keyword == "oneOf" ? "one_of_variant<" : "any_of_variant<") +
                                join(alts) + ">;\n\n";
            }

            void structure(const object& s, const std::string& name, unsigned depth)
            {
                if (depth > 100) throw schema_error(s.path, "schema nesting exceeds 100 levels");
                s.allow({"type", "properties", "required", "additionalProperties", "title", "description",
                         "dependentRequired"});
                bool open = true;
                if (const auto* ap = s.get("additionalProperties"))
                {
                    if (!ap->is_bool()) throw schema_error(s.at("additionalProperties"), "expected a boolean");
                    open = ap->is_true();
                }
                settings annotations{"::yyjson::reject_missing_keys", "::yyjson::reject_null_as_missing"};
                if (!open) annotations.emplace_back("::yyjson::additional_properties(false)");
                metadata(s, annotations);
                std::set<std::string> required;
                if (const auto* r = s.get("required"))
                {
                    const auto arr = r->as_array();
                    if (!arr) throw schema_error(s.at("required"), "expected an array");
                    for (const auto& v : *arr)
                        if (!v.is_string() || !required.emplace(*v.as_string()).second)
                            throw schema_error(s.at("required"), "expected unique property names");
                }
                std::set<std::string> used{name};
                std::vector<field> fields;
                std::set<std::string> presence;
                if (const auto* dep = s.get("dependentRequired"))
                {
                    const object dependencies(*dep, s.at("dependentRequired"));
                    for (const auto& [key, val] : dependencies.members)
                    {
                        const auto list = val.as_array();
                        if (!list) throw schema_error(dependencies.at(key), "expected an array");
                        std::set<std::string_view> unique;
                        settings deps;
                        for (const auto& item : *list)
                        {
                            const auto k = item.as_string();
                            if (!k || !unique.insert(*k).second)
                                throw schema_error(dependencies.at(key), "expected unique property names");
                            if (*k == key) continue;
                            presence.emplace(*k);
                            deps.push_back(literal(*k));
                        }
                        if (deps.empty()) continue;
                        presence.insert(key);
                        annotations.push_back("::yyjson::dependent_required(" + literal(key) + ", {" + join(deps) +
                                              "})");
                    }
                }
                if (const auto* props = s.get("properties"))
                {
                    const auto properties = object(*props, s.at("properties"));
                    for (const auto& [key, val] : properties.members)
                    {
                        const auto member = unique_name(key, used);
                        auto f = property(object(val, properties.at(key)), name + "_" + member, required.erase(key) > 0,
                                          presence.erase(key) > 0 || one_of_presence, depth);
                        if (member != key) f.annotations.push_back("::yyjson::rename(" + literal(key) + ")");
                        f.name = member;
                        fields.push_back(std::move(f));
                    }
                }
                if (!required.empty()) throw schema_error(s.at("required"), "required key has no property schema");
                if (!presence.empty() && !open)
                    throw schema_error(s.at("dependentRequired"),
                                       "dependency names an undeclared key in a closed object");
                if (open)
                    fields.push_back({"::std::map<::std::string, ::yyjson::value>",
                                      unique_name("extra", used),
                                      "",
                                      {"::yyjson::extra_keys"}});
                if (!opts.cpp26 && fields.size() > 100)
                    throw schema_error(s.path, "more than 100 fields require C++26 reflection");
                emit(name, annotations, fields);
            }

            static void check_unused_schema(const object& schema, unsigned depth)
            {
                if (depth > 100) throw schema_error(schema.path, "schema nesting exceeds 100 levels");
                auto child = [&](value v, const std::string& path) {
                    if (!v.is_bool()) check_unused_schema(object(v, path), depth + 1);
                };
                auto string_list = [](value v, const std::string& path, auto accepts) {
                    const auto list = v.as_array();
                    if (!list) throw schema_error(path, "expected an array");
                    std::set<std::string_view> seen;
                    for (const auto& entry : *list)
                    {
                        const auto s = entry.as_string();
                        if (!s || !accepts(*s) || !seen.insert(*s).second)
                            throw schema_error(path, "invalid or repeated name");
                    }
                };
                for (const auto& [key, val] : schema.members)
                {
                    const auto path = schema.at(key);
                    if (key == "type")
                    {
                        auto known = [](std::string_view s) {
                            return s == "object" || s == "array" || s == "integer" || s == "number" || s == "boolean" ||
                                   s == "string" || s == "null";
                        };
                        if (const auto name = val.as_string(); name && known(*name)) continue;
                        if (const auto list = val.as_array(); !list || list->empty())
                            throw schema_error(path, "expected a type name or a nonempty array of type names");
                        string_list(val, path, known);
                    }
                    else if (key == "minimum" || key == "maximum")
                    {
                        if (!val.as_raw()) throw schema_error(path, "expected a number");
                    }
                    else if (key == "title" || key == "description" || key == "format" || key == "$schema" ||
                             key == "$ref")
                    {
                        if (!val.is_string()) throw schema_error(path, "expected a string");
                    }
                    else if (key == "required")
                        string_list(val, path, [](auto) { return true; });
                    else if (key == "properties" || key == "$defs" || key == "dependentRequired")
                    {
                        const object entries(val, path);
                        for (const auto& [name, entry] : entries.members)
                            if (key == "dependentRequired")
                                string_list(entry, entries.at(name), [](auto) { return true; });
                            else
                                child(entry, entries.at(name));
                    }
                    else if (key == "additionalProperties")
                        child(val, path);
                    else if (key == "anyOf" || key == "oneOf")
                    {
                        const auto list = val.as_array();
                        if (!list || list->empty()) throw schema_error(path, "expected a nonempty array of schemas");
                        std::size_t i = 0;
                        for (const auto& entry : *list) child(entry, path + "/" + std::to_string(i++));
                    }
                }
            }

        public:
            explicit generator(const options& opts) : opts(opts) {}

            result run(value schema)
            {
                auto root = object(schema, "#");
                if (root.get("openapi") && root.get("info") &&
                    (root.get("paths") || root.get("components") || root.get("webhooks")))
                    throw schema_error("#", "OpenAPI documents require --input=openapi (not supported yet)");
                if (const auto* d = root.get("$schema"))
                {
                    if (d->as_string() != "https://json-schema.org/draft/2020-12/schema")
                        throw schema_error("#/$schema", "expected JSON Schema 2020-12");
                    root.members.erase("$schema");
                }
                bool global = true;
                if (!opts.ns.empty())
                {
                    auto rest = std::string_view(opts.ns);
                    for (;;)
                    {
                        const auto sep = rest.find("::");
                        if (!identifier(rest.substr(0, sep), global)) throw schema_error("#", "invalid C++ namespace");
                        if (sep == rest.npos) break;
                        rest.remove_prefix(sep + 2);
                        global = false;
                    }
                }
                auto name = opts.root;
                if (name.empty())
                {
                    const auto* title = root.get("title");
                    name =
                        unique_name(title && title->is_string() ? *title->as_string() : "Root", names, opts.ns.empty());
                }
                else if (!identifier(name, opts.ns.empty()))
                    throw schema_error("#", "invalid C++ root name");
                names.insert(name);
                if (const auto* defs = root.get("$defs"))
                {
                    const object definitions(*defs, "#/$defs");
                    for (const auto& [key, val] : definitions.members)
                    {
                        if (val.is_bool()) continue;
                        const auto path = definitions.at(key);
                        targets.emplace(path, target{object(val, path), unique_name(key, names, opts.ns.empty())});
                    }
                    root.members.erase("$defs");
                }
                if (root.get("anyOf") || root.get("oneOf"))
                    union_type(root, name, root.get("oneOf") ? "oneOf" : "anyOf");
                else if (root.get("$ref"))
                    declarations += "using " + name + " = " + reference(root, true, 0) + ";\n\n";
                else
                    named_object(targets.emplace("#", target{std::move(root), name}).first->second, 0);

                std::string header =
                    "#pragma once\n#include <cstdint>\n#include <map>\n#include <optional>\n#include <string>\n"
                    "#include <string_view>\n#include <cpp_yyjson.hpp>\n\n";
                if (opts.cpp26)
                    header +=
                        "#if !FIELD_RFL_ANNOTATIONS\n#error \"this header requires C++26 annotations\"\n#endif\n\n";
                if (!opts.ns.empty()) header += "namespace " + opts.ns + "\n{\n";
                header += forwards + "\n" + declarations;
                if (!opts.ns.empty()) header += "}\n\n";
                for (const auto& [path, t] : targets)
                    if (t.state == target::fresh) check_unused_schema(t.schema, 0);
                return {header + specializations, std::move(warnings)};
            }
        };
    }  // namespace detail
}  // namespace cpp_yyjson_codegen
