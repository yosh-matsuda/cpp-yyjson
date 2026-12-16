#pragma once

#include <algorithm>
#include <array>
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
#include <tuple>
#include <utility>
#include <vector>
#include "draft7.hpp"
#include "ecma_regex.hpp"
#include "object_product.hpp"

namespace cpp_yyjson_codegen
{
    enum class map_container
    {
        map,
        unordered_map,
        flat_map
    };

    struct options
    {
        std::string ns, root;
        map_container map = map_container::map;
        bool writing = false;
        bool cpp26 = false;
        bool assert_formats = false;
        bool no_pattern = false;
        bool openapi = false;
        detail::resource_files resources;
    };

    struct diagnostic
    {
        location path;
        std::string category, operation, message;
    };

    struct result
    {
        std::string header;
        std::vector<diagnostic> warnings;
    };

    namespace detail
    {
        using settings = std::vector<std::string>;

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

        // A JSON number as digits * 10^exponent, exact at any length. digits holds no zero at either end.
        struct decimal
        {
            bool negative = false;
            std::string digits;
            std::int64_t exponent = 0;
        };

        inline decimal decimal_of(std::string_view text)
        {
            // A power beyond this saturates. Every bound that a double keeps is far inside it.
            constexpr std::int64_t limit = 1'000'000'000'000'000;
            decimal d{text.starts_with('-')};
            if (d.negative) text.remove_prefix(1);
            const auto e = text.find_first_of("eE");
            if (e != text.npos)
            {
                auto power = text.substr(e + 1);
                const bool down = power.starts_with('-');
                if (down || power.starts_with('+')) power.remove_prefix(1);
                if (std::from_chars(power.data(), power.data() + power.size(), d.exponent).ec != std::errc() ||
                    d.exponent > limit)
                    d.exponent = limit;
                if (down) d.exponent = -d.exponent;
            }
            d.digits = std::string(text.substr(0, e));
            if (const auto dot = d.digits.find('.'); dot != d.digits.npos)
            {
                d.exponent -= static_cast<std::int64_t>(d.digits.size() - dot - 1);
                d.digits.erase(dot, 1);
            }
            d.digits.erase(0, std::min(d.digits.find_first_not_of('0'), d.digits.size()));
            while (!d.digits.empty() && d.digits.back() == '0')
            {
                d.digits.pop_back();
                ++d.exponent;
            }
            if (d.digits.empty()) d.exponent = 0;
            return d;
        }

        inline int compare(const decimal& a, const decimal& b)
        {
            const auto sign = [](const decimal& d) { return d.digits.empty() ? 0 : d.negative ? -1 : 1; };
            if (sign(a) != sign(b)) return sign(a) < sign(b) ? -1 : 1;
            const auto order = [](const decimal& d) { return d.exponent + static_cast<std::int64_t>(d.digits.size()); };
            const auto magnitude = order(a) != order(b)   ? (order(a) < order(b) ? -1 : 1)
                                   : a.digits != b.digits ? (a.digits < b.digits ? -1 : 1)
                                                          : 0;
            return sign(a) * magnitude;
        }

        // Unlike a comparison with a finite bound, JSON equality must distinguish arbitrarily large exponents.
        inline std::string number_key(std::string_view raw)
        {
            const auto e = raw.find_first_of("eE");
            auto d = decimal_of(raw.substr(0, e));
            if (d.digits.empty()) return "0";
            std::string_view power = e == raw.npos ? std::string_view{} : raw.substr(e + 1);
            bool negative = power.starts_with('-');
            if (negative || power.starts_with('+')) power.remove_prefix(1);
            power.remove_prefix(std::min(power.size(), power.find_first_not_of('0')));
            std::string shift = std::to_string(d.exponent);
            std::string_view a = power, b = shift;
            const bool subtract = negative != (d.exponent < 0);
            if (b.starts_with('-')) b.remove_prefix(1);
            if (b.size() > a.size() || (a.size() == b.size() && b > a))
            {
                std::swap(a, b);
                negative = d.exponent < 0;
            }
            std::string result;
            int carry = 0;
            while (!a.empty() || carry)
            {
                int digit = carry;
                if (!a.empty())
                {
                    digit += a.back() - '0';
                    a.remove_suffix(1);
                }
                if (!b.empty())
                {
                    digit += (subtract ? -1 : 1) * (b.back() - '0');
                    b.remove_suffix(1);
                }
                carry = digit < 0 ? -1 : digit / 10;
                result += static_cast<char>('0' + (digit + 10) % 10);
            }
            while (!result.empty() && result.back() == '0') result.pop_back();
            if (negative && !result.empty()) result += '-';
            std::ranges::reverse(result);
            return (d.negative ? "-" : "") + d.digits + "e" + result;
        }

        // The shortest text that reads back as v, as a C++ literal of a double.
        inline std::string real_literal(double v)
        {
            char buffer[32];
            auto end = std::to_chars(std::begin(buffer), std::end(buffer), v, std::chars_format::scientific).ptr;
            const auto shortest = decimal_of(std::string_view(buffer, end));
            end = std::to_chars(std::begin(buffer), std::end(buffer), v).ptr;
            std::string text(buffer, end);
            // The fixed form prints every binary digit of a large whole double, not the shortest digits.
            if (compare(decimal_of(text), shortest) != 0)
                text = (shortest.negative ? "-" : "") + shortest.digits +
                       std::string(static_cast<std::size_t>(shortest.exponent), '0');
            if (text.find_first_of(".e") == text.npos) text += ".0";
            return text;
        }

        struct parsed_number
        {
            decimal exact;
            double real = 0;    // the value of a double field that reads the JSON number
            bool finite = false;
            bool kept = false;  // literal and bound hold exact
            std::string literal;
            yyjson::detail::bound_number bound;
        };

        // A 64-bit integer stays an integer, so that the reader compares an integer token with it exactly.
        inline std::optional<parsed_number> number(value v)
        {
            const auto raw = v.as_raw();
            if (!raw) return std::nullopt;
            parsed_number n{decimal_of(*raw)};
            const auto& d = n.exact;
            const std::string text(*raw);
            CPPYYJSON_C(val) val;
            n.finite = CPPYYJSON_C(read_number)(text.c_str(), &val, 0, nullptr, nullptr) != nullptr;
            if (n.finite) n.real = d.digits.empty() && d.negative ? -0.0 : CPPYYJSON_C(get_num)(&val);
            if (d.exponent >= 0 && d.exponent + static_cast<std::int64_t>(d.digits.size()) <= 20)
            {
                auto whole = (d.negative ? "-" : "") + (d.digits.empty() ? "0" : d.digits) +
                             std::string(static_cast<std::size_t>(d.exponent), '0');
                const auto end = whole.data() + whole.size();
                if (std::from_chars(whole.data(), end, n.bound.sint).ec == std::errc())
                {
                    n.literal = int_literal(n.bound.sint);
                    n.kept = true;
                }
                else if (!d.negative && std::from_chars(whole.data(), end, n.bound.uint).ec == std::errc())
                {
                    n.bound.kind = yyjson::detail::bound_number::kind_t::uint;
                    n.literal = whole + "ULL";
                    n.kept = true;
                }
            }
            if (!n.kept && n.finite)
            {
                n.bound.kind = yyjson::detail::bound_number::kind_t::real;
                n.bound.real = n.real;
                n.literal = real_literal(n.real);
                // The reader compares a 64-bit integer token with the binary value, which differs from this integer.
                const bool binary = d.exponent >= 0 && n.real >= -0x1p63 && n.real < 0x1p64;
                n.kept = !binary && compare(decimal_of(n.literal), d) == 0;
            }
            return n;
        }

        // The JSON text of a default that a yyjson::value keeps with the same value, or nothing.
        inline std::optional<std::string> any_json(value v, unsigned depth = 0)
        {
            const auto a = v.as_array();
            const auto o = v.as_object();
            if (a || o)
            {
                if (depth >= 100) return std::nullopt;
                std::string out(1, a ? '[' : '{');
                std::set<std::string_view> keys;
                const auto add = [&](value item) {
                    const auto text = any_json(item, depth + 1);
                    if (text) out += (out.size() > 1 ? "," : "") + *text;
                    return text.has_value();
                };
                if (a)
                {
                    for (const auto item : *a)
                        if (!add(item)) return std::nullopt;
                }
                else
                    for (const auto& [key, item] : *o)
                    {
                        // A yyjson::value keeps one member of a duplicate key, so it cannot hold the source.
                        if (!keys.insert(std::string_view(key)).second) return std::nullopt;
                        out += (out.size() > 1 ? "," : "") + std::string(yyjson::value(std::string_view(key)).write()) +
                               ":";
                        const auto text = any_json(item, depth + 1);
                        if (!text) return std::nullopt;
                        out += *text;
                    }
                return out + (a ? ']' : '}');
            }
            if (const auto n = number(v))
            {
                if (n->kept && n->bound.kind == yyjson::detail::bound_number::kind_t::sint)
                    return std::to_string(n->bound.sint);
                if (n->kept && n->bound.kind == yyjson::detail::bound_number::kind_t::uint)
                    return std::to_string(n->bound.uint);
                if (!n->finite || compare(decimal_of(real_literal(n->real)), n->exact) != 0) return std::nullopt;
                return real_literal(n->real);
            }
            return std::string(v.write());
        }

        struct field
        {
            std::string type, name, init;
            settings annotations;
            // The member gets no braces. Clang defines indirect<T>() at T{} before T is complete.
            bool bare = false;
        };

        class generator
        {
            const options& opts;
            documents& sources;
            std::set<std::string> names;
            std::string declarations, specializations;
            std::vector<diagnostic> warnings;
            std::set<std::tuple<location, std::string, std::string, std::string>> warned;
            dialect language = dialect::json_schema;
            std::set<location> visited, presence_objects;
            // The draft-07 objects that keep the presence of their fields, by the resource that holds each.
            std::set<std::pair<const draft7_registry::resource*, location>> draft7_presence;
            std::set<location> dropped_constant_notes;  // draft-07 copies a definition into each use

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
                std::optional<std::string> default_member_init{};
                unsigned height = 0;
                std::optional<value> pending_product{};
            };
            std::map<location, target> targets;
            // Each oneOf with two or more alternatives, which check_unions reads after the generation.
            std::vector<std::pair<location, std::vector<object>>> unions;
            // Depth bookkeeping of docs/json-schema.md: the deepest noted level, the named_type nesting, and the
            // root-body $ref whose expansion is in progress.
            unsigned reached = 0, generating = 0;
            std::optional<location> blame;
            // A shared draft-07 object definition maps to its struct name, and to its property height once complete.
            std::map<std::pair<const draft7_registry::resource*, std::string>,
                     std::pair<std::string, std::optional<unsigned>>>
                draft7_objects;
            std::set<std::string> indirect_targets;
            std::set<std::pair<const draft7_registry::resource*, std::string>> draft7_containers;
            std::string forwards;
            bool uses_vector = false, uses_map = false, uses_bool_flat_map = false;

            std::string qualified(const std::string& name) const
            {
                return (opts.ns.empty() ? "::" : "::" + opts.ns + "::") + name;
            }

            // Draft-07 copies a definition into each use, so the same diagnostic can arise more than once.
            void warn(const location& path, std::string category, std::string operation, std::string message)
            {
                if (!warned.emplace(path.source(), category, operation, message).second) return;
                warnings.push_back({path.source(), std::move(category), std::move(operation), std::move(message)});
            }

            static constexpr auto any_type = "::yyjson::value";
            static constexpr auto element_loss = "the settings of an array element or a map value cannot hold this";
            static constexpr auto constant_loss =
                "the regenerated schema omits the annotations of a constant alternative";
            static constexpr auto omitted = "the regenerated schema omits this comment";

            void lost(const object& schema, std::string_view key, const char* message = element_loss)
            {
                for (const auto op : {"schema-read", "schema-write"})
                    warn(schema.at(key), "metadata-loss", op, message);
            }

            static const value* comment(const object& s)
            {
                const auto* v = s.get("$comment");
                if (v && !v->is_string()) throw schema_error(s.at("$comment"), "expected a string");
                return v;
            }

            // Reports the $comment of a schema that the generated code does not keep.
            void drop_comment(const object& s, const char* message = element_loss)
            {
                if (comment(s)) lost(s, "$comment", message);
            }

            // Adds the annotations. One schema_extend keeps examples and $comment.
            void metadata(const object& schema, settings& annotations, bool element = false)
            {
                for (const auto key : {"title", "description"})
                    if (const auto* v = schema.get(key))
                    {
                        const auto text = v->as_string();
                        if (!text) throw schema_error(schema.at(key), "expected a string");
                        if (element)
                            lost(schema, key);
                        else
                            annotations.push_back(std::string("::yyjson::") + key + "(" + literal(*text) + ")");
                    }
                auto extension = examples(schema, element);
                if (element)
                    drop_comment(schema);
                else if (const auto* v = comment(schema))
                {
                    extension += extension.empty() ? "\"$comment\":" : ",\"$comment\":";
                    extension += v->write();
                }
                if (!extension.empty())
                    annotations.push_back("::yyjson::schema_extend(" + literal("{" + extension + "}") + ")");
            }

            // A schema that holds only $comment accepts every value, as {} does.
            static bool only_comment(const object& s)
            {
                return std::ranges::all_of(s.members, [](const auto& m) { return m.first == "$comment"; });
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
                    // Braces around a document would make a yyjson::value an array of it.
                    const auto init = f.bare                                 ? ""
                                      : f.type == any_type && !f.init.empty() ? " = " + f.init
                                                                              : "{" + f.init + "}";
                    declarations +=
                        "    " + (opts.cpp26 ? attributes(f.annotations) : "") + f.type + " " + f.name + init + ";\n";
                    if (!opts.cpp26 && !f.annotations.empty())
                        annotations.push_back("::yyjson::field(" + literal(f.name) + ", " + join(f.annotations) + ")");
                }
                declarations += "};\n\n";
                if (!opts.cpp26)
                    specializations += "template <>\ninline constexpr auto yyjson::annotations<" + qualified(name) +
                                       "> = ::yyjson::annotate(\n    " + join(annotations, ",\n    ") + ");\n\n";
            }

            target& resolve(const object& s)
            {
                const auto path = sources.resolve(s);
                if (const auto it = targets.find(path); it != targets.end())
                {
                    auto& t = it->second;
                    if (t.pending_product)
                    {
                        t.schema = object(*t.pending_product, path, shape::schema);
                        t.pending_product.reset();
                    }
                    return it->second;
                }
                if (path.document == sources.entry().document)
                    throw schema_error(s.at("$ref"), opts.openapi ? "expected a local components/schemas reference"
                                                                  : "expected # or a local $defs object reference");
                auto [schema, hint] = sources.select(path, language, s.at("$ref"));
                return targets.emplace(path, target{std::move(schema), unique_name(hint, names, opts.ns.empty())})
                    .first->second;
            }

            static bool plain_object(const object& s)
            {
                return !s.nullable && s.get("type") && s.get("type")->as_string() == "object";
            }

            // An object, nullable or not, that declares no key and keeps additional keys open.
            static bool dictionary(const object& s)
            {
                const auto* type = s.get("type");
                if (!type) return false;
                bool found = type->as_string() == "object";
                if (const auto a = type->as_array(); a && a->size() == 2)
                {
                    const auto first = (*a)[0].as_string(), second = (*a)[1].as_string();
                    found = first && second &&
                            ((*first == "object" && *second == "null") || (*first == "null" && *second == "object"));
                }
                auto empty = [&](std::string_view key) {
                    const auto* v = s.get(key);
                    if (!v) return true;
                    if (key == "required") return v->as_array() && v->as_array()->size() == 0;
                    return v->as_object() && v->as_object()->size() == 0;
                };
                const auto* ap = s.get("additionalProperties");
                return found && empty("properties") && empty("required") && empty("dependentRequired") &&
                       !(ap && ap->is_false()) && !s.get("patternProperties");
            }

            std::string map_type(const std::string& value)
            {
                uses_map = true;
                switch (opts.map)
                {
                    case map_container::unordered_map:
                        return "::std::unordered_map<::std::string, " + value + ">";
                    case map_container::flat_map:
                        // std::flat_map needs a random access container, which std::vector<bool> is not.
                        if (value == "bool")
                        {
                            uses_bool_flat_map = true;
                            return "::std::flat_map<::std::string, bool, ::std::less<::std::string>, "
                                   "::std::vector<::std::string>, ::std::deque<bool>>";
                        }
                        return "::std::flat_map<::std::string, " + value + ">";
                    case map_container::map:
                        break;
                }
                return "::std::map<::std::string, " + value + ">";
            }

            // Returns the additionalProperties schema when it gives a type, or nothing when any value is allowed.
            static std::optional<object> additional(const object& s)
            {
                const auto* ap = s.get("additionalProperties");
                if (!ap || ap->is_bool()) return std::nullopt;
                const auto o = ap->as_object();
                if (!o) throw schema_error(s.at("additionalProperties"), "expected a boolean or a schema");
                return object(*ap, s.at("additionalProperties"), shape::schema);
            }

            // Converts the value of a map or of the extra keys; its settings go inside additional_properties(...).
            field map_value(const object& s, const std::string& hint, unsigned depth)
            {
                const auto v = additional(s);
                if (!v) return {"::yyjson::value"};
                const auto value = schema_at(*s.get("additionalProperties"), v->path, language);
                if (only_comment(*v))
                {
                    note(depth, v->path);
                    drop_comment(value);
                    return {"::yyjson::value"};
                }
                return element(value, hint, depth);
            }

            // Whether a schema position in v holds an annotation. A name in a table of schemas is no position.
            bool annotated(value v, const location& path, unsigned depth)
            {
                if (!v.is_object()) return false;
                note(depth, path);
                const object s(v, path, shape::raw);
                for (const auto key : {"title", "description", "$comment", "examples", "default"})
                    if (s.get(key)) return true;
                constexpr std::array<std::string_view, 12> one{
                    "items", "additionalItems", "additionalProperties", "contains", "not", "if", "then", "else",
                    "propertyNames", "unevaluatedItems", "unevaluatedProperties", "contentSchema"};
                constexpr std::array<std::string_view, 5> lists{"items", "prefixItems", "allOf", "anyOf", "oneOf"};
                constexpr std::array<std::string_view, 6> tables{"properties", "patternProperties", "$defs",
                                                                 "definitions", "dependentSchemas", "dependencies"};
                auto in = [](const auto& names, std::string_view key) {
                    return std::ranges::find(names, key) != names.end();
                };
                for (const auto& [key, c] : s.members)
                {
                    const auto at = s.at(key);
                    if (in(one, key) && annotated(c, at, depth + 1)) return true;
                    if (const auto list = c.as_array(); list && in(lists, key))
                    {
                        std::size_t i = 0;
                        for (const auto& e : *list)
                            if (annotated(e, at + "/" + std::to_string(i++), depth + 1)) return true;
                    }
                    if (c.is_object() && in(tables, key))
                    {
                        const object table(c, at, shape::raw);
                        for (const auto& [name, e] : table.members)
                            if (annotated(e, table.at(name), depth + 1)) return true;
                    }
                }
                return false;
            }

            // Checks and reports the members that a map dropped: the patterns under --no-pattern, or the
            // additionalProperties beside a universal pattern. Depth is the nesting level of each member.
            void dropped_patterns(const object& s, unsigned depth)
            {
                const auto& p = *s.patterns;
                const auto extra =
                    std::ranges::find(s.dropped, std::string_view("additionalProperties"), &dropped_member::key);
                const auto* ap = extra == s.dropped.end() ? nullptr : &*extra;
                if (p.kind == pattern_kind::universal)
                {
                    if (ap && ap->schema.is_object())
                        check_unused_schema(object(ap->schema, ap->at, shape::deferred_schema), depth);
                    if (ap && annotated(ap->schema, ap->at, depth))
                        for (const auto op : {"schema-read", "schema-write"})
                            warn(ap->at, "metadata-loss", op,
                                 "the regenerated schema omits additionalProperties, which no key reaches");
                    return;
                }
                for (const auto& e : p.entries)
                {
                    const auto message = "--no-pattern drops this pattern and the schema of its values";
                    warn(e.at, "accepts-invalid", "read", message);
                    warn(e.at, "output-unchecked", "write", message);
                    if (e.schema.is_object()) check_unused_schema(object(e.schema, e.at, shape::deferred_schema), depth);
                }
                if (!ap) return;
                bool checked = ap->schema.is_false();
                if (ap->schema.is_object())
                {
                    const object w(ap->schema, ap->at, shape::deferred_schema);
                    check_unused_schema(w, depth);
                    checked = !only_comment(w);
                }
                if (!checked) return;
                const auto message = "--no-pattern drops the schema of the keys that no pattern matches";
                warn(ap->at, "accepts-invalid", "read", message);
                warn(ap->at, "output-unchecked", "write", message);
            }

            void map_of(field& f, const field& value, const object& s, unsigned depth)
            {
                f.type = map_type(value.type);
                if (s.patterns && s.patterns->kind != pattern_kind::object) dropped_patterns(s, depth + 1);
                if (s.key_pattern && opts.no_pattern)
                {
                    warn(s.key_pattern->at, "accepts-invalid", "read", "--no-pattern drops this pattern");
                    warn(s.key_pattern->at, "output-unchecked", "write", "--no-pattern drops this pattern");
                }
                else if (s.key_pattern)
                    f.annotations.push_back("::yyjson::property_names(::yyjson::pattern(" +
                                            literal(s.key_pattern->text) + "))");
                if (!value.annotations.empty())
                    f.annotations.push_back("::yyjson::additional_properties(" + join(value.annotations) + ")");
            }

            void transparent(const object& s, const std::string& name, unsigned depth,
                             std::optional<std::string>* default_member_init = nullptr)
            {
                auto f = property(s, name + "_value", true, false, depth, default_member_init);
                std::erase(f.annotations, "::yyjson::required");
                f.name = name == "value" ? "value_2" : "value";
                emit(name, {"::yyjson::transparent"}, {f});
            }

            void note(unsigned depth, const location& path)
            {
                if (depth > 100) throw schema_error(blame ? *blame : path, "schema nesting exceeds 100 levels");
                reached = std::max(reached, depth);
            }

            // Only a field keeps title, description, and examples beside its $ref.
            std::string reference(const object& s, bool required, unsigned depth, bool field = false)
            {
                if (field)
                    s.allow({"$ref", "$comment", "title", "description", "examples"});
                else
                    s.allow({"$ref", "$comment"});
                note(depth, s.path);
                auto& t = resolve(s);
                if (t.state == target::active)
                {
                    if (required || !plain_object(t.schema))
                        throw schema_error(s.at("$ref"), "unsupported recursive reference");
                    indirect_targets.insert(t.name);
                    return "::yyjson::indirect<" + qualified(t.name) + ">";
                }
                const auto outer = blame;
                if (generating == 1) blame = s.at("$ref");
                if (t.state == target::fresh)
                    named_type(t, depth + 1);
                else
                    note(depth + 1 + t.height, s.at("$ref"));
                blame = outer;
                return qualified(t.name);
            }

            const target& concrete_target(const object& ref)
            {
                auto* t = &resolve(ref);
                while (t->schema.get("$ref")) t = &resolve(t->schema);
                return *t;
            }

            struct null_shape
            {
                std::string keyword;
                std::size_t index;  // the alternative other than null
            };

            // An anyOf or a oneOf of two alternatives, where one is {"type": "null"}. It checks no other key.
            std::optional<null_shape> null_union_shape(const object& s) const
            {
                if (language == dialect::openapi30) return std::nullopt;
                const auto* any = s.get("anyOf");
                if (!any == !s.get("oneOf")) return std::nullopt;
                const auto list = (any ? any : s.get("oneOf"))->as_array();
                if (!list || list->size() != 2) return std::nullopt;
                const auto is_null = [](value v) {
                    const auto o = v.as_object();
                    if (!o) return false;
                    for (const auto& [key, type] : *o)
                        if (std::string_view(key) == "type") return type.as_string() == "null";
                    return false;
                };
                if (!is_null((*list)[0]) && !is_null((*list)[1])) return std::nullopt;
                return null_shape{any ? "anyOf" : "oneOf", is_null((*list)[1]) ? 0u : 1u};
            }

            struct null_union
            {
                object outer, x;
            };

            // Splits a union with null into the outer schema and the other alternative, and checks their keys.
            std::optional<null_union> null_union_of(const object& s)
            {
                const auto shape = null_union_shape(s);
                if (!shape) return std::nullopt;
                s.allow({shape->keyword, "title", "description", "$comment", "default", "examples"});
                const auto list = *s.get(shape->keyword)->as_array();
                const auto at = [&](std::size_t i) { return s.at(shape->keyword) + "/" + std::to_string(i); };
                const object null(list[1 - shape->index], at(1 - shape->index), shape::schema);
                null.allow({"type", "$comment"});
                drop_comment(null, omitted);
                return null_union{s, schema_at(list[shape->index], at(shape->index), language)};
            }

            // The keyword of an anyOf or a oneOf with a nonempty list, without a type or a $ref beside it.
            static std::optional<std::string> union_list(const object& s)
            {
                const auto* any = s.get("anyOf");
                if (!any == !s.get("oneOf") || s.get("type") || s.get("$ref") || s.untyped_nullable)
                    return std::nullopt;
                const auto list = (any ? any : s.get("oneOf"))->as_array();
                if (!list || list->empty()) return std::nullopt;
                return any ? "anyOf" : "oneOf";
            }

            // A union of two or more alternatives other than a union with null, which kind_union() converts.
            std::optional<std::string> union_shape(const object& s) const
            {
                const auto keyword = union_list(s);
                if (!keyword || s.get(*keyword)->as_array()->size() < 2 || null_union_shape(s)) return std::nullopt;
                return keyword;
            }

            using kind_set = std::set<std::string, std::less<>>;
            // The kinds of each union that a walk finished. A cut at a cycle makes the whole walk unknown, so a
            // finished result holds in each context.
            std::map<location, kind_set> union_kinds;
            // A draft-07 file can sit under two URIs, and each URI resolves its relative references differently.
            using draft7_site = std::pair<const draft7_registry::resource*, location>;
            std::map<draft7_site, kind_set> draft7_union_kinds;

            // The kinds of a type, where integer counts as number, or nothing when the type is not a name or a list.
            static std::optional<kind_set> type_kinds(const object& s)
            {
                const auto* type = s.get("type");
                kind_set found;
                const auto add = [&](value v) {
                    const auto name = v.as_string();
                    if (name) found.emplace(*name == "integer" ? "number" : *name);
                    return name.has_value();
                };
                if (type->is_string())
                    add(*type);
                else if (const auto list = type->as_array(); !list || list->empty() || !std::ranges::all_of(*list, add))
                    return std::nullopt;
                if (s.nullable) found.emplace("null");
                return found;
            }

            // The JSON kinds that a schema accepts, or nothing when they are unknown. Active holds the unions that
            // the walk is inside, so a cycle of unions is unknown.
            std::optional<kind_set> kinds_of(const object& s, std::set<location>& active)
            {
                if (s.get("$ref"))
                {
                    std::set<location> seen;
                    const target* t = &resolve(s);
                    while (t->schema.get("$ref"))
                    {
                        if (!seen.insert(t->schema.path).second) return std::nullopt;
                        t = &resolve(t->schema);
                    }
                    return kinds_of(t->schema, active);
                }
                if (s.get("type")) return type_kinds(s);
                const auto keyword = union_list(s);
                if (!keyword) return std::nullopt;
                if (const auto it = union_kinds.find(s.path); it != union_kinds.end()) return it->second;
                if (!active.insert(s.path).second) return std::nullopt;
                // Each alternative adds a level, so a deeper walk cannot give a type.
                if (active.size() > 100) throw schema_error(s.path, "schema nesting exceeds 100 levels");
                kind_set found;
                std::size_t i = 0;
                for (const auto branches = s.get(*keyword)->as_array(); const auto& v : *branches)
                {
                    const auto k = kinds_of(schema_at(v, s.at(*keyword) + "/" + std::to_string(i++), language), active);
                    if (!k) return std::nullopt;
                    found.insert(k->begin(), k->end());
                }
                active.erase(s.path);
                return union_kinds[s.path] = found;
            }

            template <class Resolve>
            bool tagged_objects(const object& s, const std::string& keyword, const Resolve& resolve_alt)
            {
                std::map<std::string, std::set<std::string>> values;
                std::size_t i = 0;
                for (const auto branches = s.get(keyword)->as_array(); const auto& v : *branches)
                {
                    const auto alt = schema_at(v, s.at(keyword) + "/" + std::to_string(i), language);
                    const auto branch = resolve_alt(alt);
                    if (!branch || !plain_object(*branch)) return false;
                    const auto* props = branch->get("properties");
                    const auto* required = branch->get("required");
                    if (!props || !props->is_object() || !required || !required->is_array()) return false;
                    const object properties(*props, branch->at("properties"), shape::raw);
                    for (const auto keys = required->as_array(); const auto& r : *keys)
                    {
                        const auto key = r.as_string();
                        if (!key) continue;
                        const std::string name(*key);
                        if (i && !values.contains(name)) continue;
                        const auto* raw = properties.get(name);
                        if (!raw || !raw->is_object()) continue;
                        const auto p = schema_at(*raw, properties.at(name), language);
                        if (p.nullable || p.get("$ref") || p.constants || !p.get("type") ||
                            p.get("type")->as_string() != "string")
                            continue;
                        const auto access = [&](const char* k) { return p.get(k) && p.get(k)->is_true(); };
                        if (language == dialect::openapi30 && (access("readOnly") || access("writeOnly"))) continue;
                        const auto* c = p.get("const");
                        const auto* e = p.get("enum");
                        if (!!c == !!e || (c && language == dialect::openapi30)) continue;
                        if (e && (!e->is_array() || e->as_array()->size() != 1)) continue;
                        const auto tag = c ? c->as_string() : (*e->as_array())[0].as_string();
                        if (tag && tag->find('\0') == tag->npos) values[name].emplace(*tag);
                    }
                    ++i;
                    std::erase_if(values, [&](const auto& item) { return item.second.size() != i; });
                    if (values.empty()) return false;
                }
                return i >= 2;
            }

            std::optional<object> tag_branch(const object& alt)
            {
                std::set<location> seen;
                const object* p = &alt;
                while (p->get("$ref"))
                {
                    if (!seen.insert(p->path).second) return std::nullopt;
                    p = &resolve(*p).schema;
                }
                return *p;
            }

            bool tagged_objects(const object& s, const std::string& keyword)
            {
                return tagged_objects(s, keyword, [&](const object& alt) { return tag_branch(alt); });
            }

            template <class Kinds, class Tagged>
            std::vector<object> distinct_alternatives(const object& s, const std::string& keyword, const Kinds& kinds,
                                                      const Tagged& tagged)
            {
                std::vector<object> alts;
                kind_set taken;
                bool disjoint_objects = false;
                for (const auto branches = s.get(keyword)->as_array(); const auto& v : *branches)
                {
                    alts.push_back(schema_at(v, s.at(keyword) + "/" + std::to_string(alts.size()), language));
                    std::set<location> active{s.path};
                    const auto k = kinds(alts.back(), active);
                    if (!k) throw schema_error(alts.back().path, "expected an alternative of known JSON types");
                    for (const auto& kind : *k)
                        if (!taken.insert(kind).second && !disjoint_objects)
                        {
                            if (kind != "object" || !tagged())
                                throw schema_error(alts.back().path, "expected alternatives of distinct JSON types");
                            disjoint_objects = true;
                        }
                }
                return alts;
            }

            // A disjoint oneOf needs no overlap check.
            bool distinct_one_of(const object& s)
            {
                if (union_shape(s) != "oneOf") return false;
                try
                {
                    distinct_alternatives(
                        s, "oneOf",
                        [&](const object& alt, std::set<location>& active) { return kinds_of(alt, active); },
                        [&] { return tagged_objects(s, "oneOf"); });
                    return true;
                }
                catch (const schema_error&)
                {
                    return false;
                }
            }

            // Returns the alternative of a variant: the type, or alt<type, settings...> when it has settings. A
            // setting that holds a std::string_view cannot be a template argument, so a variable holds it.
            std::string alternative(const field& a, const std::string& hint)
            {
                if (a.annotations.empty()) return a.type;
                settings args;
                for (const auto& setting : a.annotations)
                {
                    if (setting.find("::std::string_view(") == std::string::npos)
                    {
                        args.push_back(setting);
                        continue;
                    }
                    const auto name = unique_name(hint + "_setting", names, opts.ns.empty());
                    declarations += "inline constexpr auto " + name + " = " + setting + ";\n\n";
                    args.push_back("&" + qualified(name));
                }
                return "::yyjson::alt<" + a.type + ", " + join(args) + ">";
            }

            // Reports the default of an alternative, which the field cannot hold.
            void alternative_default(const object& alt, bool valid, bool flawed)
            {
                if (!alt.get("default")) return;
                if (!valid || flawed)
                    warn(alt.at("default"), "schema-quality", "schema", "the default does not satisfy its constraints");
                lost(alt, "default", "the regenerated schema omits the default of an alternative");
            }

            static std::string variant_of(const std::string& keyword, const settings& alts)
            {
                return std::string("::yyjson::") + (keyword == "oneOf" ? "one_of_variant<" : "any_of_variant<") +
                       join(alts) + ">";
            }

            // The arguments that construct a union member from its default, and the quality of the default. No
            // arguments mean no initializer, and empty arguments construct the member without one.
            struct default_check
            {
                std::optional<std::string> args;
                bool valid = true, flawed = false;
            };

            static std::string json_kind(const value& v)
            {
                return v.is_null()     ? "null"
                       : v.is_bool()   ? "boolean"
                       : v.is_string() ? "string"
                       : v.is_array()  ? "array"
                       : v.is_object() ? "object"
                                       : "number";
            }

            static default_check prefixed(const std::string& prefix, default_check r)
            {
                if (r.args) r.args = prefix + (r.args->empty() ? "" : ", " + *r.args);
                return r;
            }

            default_check scalar_default(object& schema, const value& d, const location& at, bool* unknown = nullptr)
            {
                schema.members.erase("default");
                schema.members.emplace("default", d);
                schema.origins.insert_or_assign("default", at);
                field f;
                default_check r;
                value_type(schema, "default", false, 0, f, r.args, r.valid, r.flawed, unknown);
                return r;
            }

            // The alternative beside null of a union with null, without the checks of null_union_of().
            std::optional<object> null_child(const object& s) const
            {
                const auto shape = null_union_shape(s);
                if (!shape) return std::nullopt;
                const auto list = *s.get(shape->keyword)->as_array();
                return schema_at(list[shape->index], s.at(shape->keyword) + "/" + std::to_string(shape->index),
                                 language);
            }

            // Checks the default d at of a schema that is not a union. A scalar takes the check of value_type() in a
            // generator that the declarations never see.
            default_check leaf_default(object s, const value& d, const location& at) const
            {
                if (s.null_branch) s.lower_nullable_constants();
                const auto* type = s.get("type");
                auto kind = type ? type->as_string() : std::nullopt;
                bool nullable = s.nullable;
                if (const auto a = type ? type->as_array() : std::nullopt; a && a->size() == 2)
                {
                    const auto first = (*a)[0].as_string(), second = (*a)[1].as_string();
                    if (first && second && ((*first == "null") != (*second == "null")))
                    {
                        nullable = true;
                        kind = *first == "null" ? second : first;
                    }
                }
                const bool map = kind == "object" && dictionary(s);
                if (kind == "object" && !map)
                {
                    if (d.is_null() && nullable) return {""};
                    throw schema_error(at, "object defaults are not supported");
                }
                if (map || kind == "array")
                {
                    if (d.is_null()) return {""};
                    if (map ? d.as_object()->size() != 0 : d.as_array()->size() != 0)
                        throw schema_error(at, map ? "nonempty map defaults are not supported"
                                                   : "nonempty array defaults are not supported");
                    const auto* min = s.get(map ? "minProperties" : "minItems");
                    const auto n = min ? integer(*min) : parsed_integer{};
                    return {nullable ? "::std::in_place" : "", !min || (n.kind == parsed_integer::fits && n.number == 0)};
                }
                generator scratch(opts, sources);
                scratch.language = language;
                auto r = scratch.scalar_default(s, d, at);
                if (r.args && nullable && !d.is_null()) r.args = "::std::in_place, " + *r.args;
                return r;
            }

            // A reference converts to its named type, and a transparent type holds the member in one field.
            default_check reference_default(const object& ref, const value& d, const location& at)
            {
                const auto& t = concrete_target(ref);
                const auto& s = t.schema;
                if (!dictionary(s) &&
                    (plain_object(s) || ((s.get("anyOf") || s.get("oneOf")) &&
                                         object_alternatives(s, s.get("oneOf") ? "oneOf" : "anyOf"))))
                    throw schema_error(at, "object defaults are not supported");
                auto r = member_default(s, d, at);
                const auto type = qualified(t.name);
                // The braces construct the field, so the default of the field in the named type never applies.
                if (r.args)
                    r.args = type + "{decltype(" + type + "::" + (t.name == "value" ? "value_2" : "value") + "){" +
                             *r.args + "}}";
                return r;
            }

            default_check member_default(const object& s, const value& d, const location& at)
            {
                if (const auto child = null_child(s))
                {
                    if (d.is_null()) return {""};
                    if (child->get("$ref")) return prefixed("::std::in_place", reference_default(*child, d, at));
                    if (const auto inner = union_shape(*child); inner && tagged_objects(*child, *inner))
                        return prefixed("::std::in_place", union_default(*child, *inner, d, at));
                    auto copy = *child;
                    copy.nullable = copy.null_branch = true;
                    return leaf_default(std::move(copy), d, at);
                }
                if (s.get("$ref")) return reference_default(s, d, at);
                if (const auto keyword = union_shape(s)) return union_default(s, *keyword, d, at);
                return leaf_default(s, d, at);
            }

            // The JSON kind of the default picks the alternative, whose index the arguments name.
            default_check union_default(const object& s, const std::string& keyword, const value& d,
                                        const location& at)
            {
                const auto kind = json_kind(d);
                if (kind == "object" && tagged_objects(s, keyword))
                    throw schema_error(at, "object defaults are not supported");
                const auto list = *s.get(keyword)->as_array();
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    const auto alt = schema_at(list[i], s.at(keyword) + "/" + std::to_string(i), language);
                    std::set<location> active{s.path};
                    if (const auto k = kinds_of(alt, active); k && k->contains(kind))
                        return prefixed("::std::in_place_index<" + std::to_string(i) + ">", member_default(alt, d, at));
                }
                throw schema_error(at, "expected a default of the JSON type of an alternative");
            }

            std::string kind_variant(const object& s, const std::string& keyword, const std::string& hint,
                                     unsigned depth)
            {
                const auto alts = distinct_alternatives(
                    s, keyword, [&](const object& alt, std::set<location>& active) { return kinds_of(alt, active); },
                    [&] { return tagged_objects(s, keyword); });
                settings types;
                for (std::size_t i = 0; i < alts.size(); ++i)
                {
                    const auto& alt = alts[i];
                    const auto name = hint + "_" + std::to_string(i);
                    note(depth + 1, alt.path);
                    field a;
                    std::optional<std::string> init;
                    bool valid = true, flawed = false;
                    if (const auto u = null_union_of(alt))
                        null_union_type(*u, name, false, depth + 1, a, init, valid, flawed);
                    else if (alt.get("$ref"))
                    {
                        a.type = reference(alt, true, depth + 1);
                        drop_comment(alt, omitted);
                    }
                    else
                        value_type(alt, name, false, depth + 1, a, init, valid, flawed);
                    alternative_default(alt, valid, flawed);
                    types.push_back(alternative(a, name));
                }
                return variant_of(keyword, types);
            }

            void kind_union(object s, const std::string& keyword, const std::string& hint, bool element, unsigned depth,
                            field& f, std::optional<std::string>& init, bool& valid, bool& flawed,
                            bool keep_comment = false)
            {
                if (opts.openapi && s.get("discriminator") && tagged_objects(s, keyword)) drop_discriminator(s);
                s.allow({keyword, "title", "description", "$comment", "examples", "default"});
                if (!keep_comment)
                {
                    drop_comment(s, omitted);
                    s.members.erase("$comment");
                }
                metadata(s, f.annotations, element);
                f.type = kind_variant(s, keyword, hint, depth);
                if (const auto* d = s.get("default"))
                {
                    auto r = union_default(s, keyword, *d, s.at("default"));
                    init = std::move(r.args);
                    valid = r.valid;
                    flawed = r.flawed;
                }
            }

            static void reject_null(const object& x, const object& schema, bool shape)
            {
                const auto* type = schema.get("type");
                bool accepts = schema.nullable || schema.untyped_nullable || shape;
                if (!type)
                    accepts |= any_value(schema);
                else if (const auto list = type->as_array())
                    accepts |= std::ranges::any_of(*list, [](value v) { return v.as_string() == "null"; });
                else
                    accepts |= type->as_string() == "null";
                if (accepts) throw schema_error(x.path, "expected an alternative that rejects null");
            }

            // A struct alternative keeps its own metadata, so only the outer default goes into the copy.
            object nullable_copy(const null_union& u, object x, bool composite)
            {
                x.lower_nullable_constants();
                check_constants(x);
                // The copy drops these keys, so they get the checks that they would get in place.
                for (const auto key : {"title", "description"})
                    if (const auto* v = x.get(key); v && !v->is_string())
                        throw schema_error(x.at(key), "expected a string");
                comment(x);
                checked_examples(x);
                if (x.get("default"))
                {
                    if (composite) throw schema_error(x.at("default"), "object defaults are not supported");
                    x.members.erase("default");
                }
                for (const auto& [key, v] : u.outer.members)
                {
                    if (key == "anyOf" || key == "oneOf" || (composite && key != "default")) continue;
                    if (x.get(key))
                    {
                        lost(x, key, "the outer schema replaces this annotation");
                        x.members.erase(key);
                    }
                    x.members.emplace(key, v);
                    x.origins.insert_or_assign(key, u.outer.at(key));
                }
                x.nullable = x.null_branch = true;
                return x;
            }

            void nullable_alternative_default(const object& x)
            {
                const auto* d = x.get("default");
                if (!d) return;
                bool valid = true, flawed = false;
                if (const auto* type = x.get("type");
                    type && ((type->as_string() == "array" && d->is_array() && !d->as_array()->empty()) ||
                             (dictionary(x) && d->is_object() && !d->as_object()->empty())))
                {
                    std::optional<std::string> init;
                    container_default(x, {}, type->as_string() == "array", false, 0, init, valid, &flawed);
                }
                alternative_default(x, valid, flawed);
            }

            // Sets the type nullable<T> of a union with null, where T is the type of the other alternative.
            void null_union_type(const null_union& u, const std::string& hint, bool element, unsigned depth, field& f,
                                 std::optional<std::string>& init, bool& valid, bool& flawed)
            {
                const auto* d = u.outer.get("default");
                if (u.x.get("$ref"))
                {
                    std::set<location> seen;
                    const target* t = &resolve(u.x);
                    while (t && t->schema.get("$ref"))
                        t = seen.insert(t->schema.path).second ? &resolve(t->schema) : nullptr;
                    // A cycle of aliases reaches reference(), which reports it.
                    if (t && !t->schema.get("anyOf") && !t->schema.get("oneOf"))
                        reject_null(u.x, t->schema, false);
                    if (t && null_union_shape(t->schema)) reject_null(u.x, t->schema, true);
                    if (t && union_shape(t->schema))
                    {
                        std::set<location> active;
                        const auto k = kinds_of(t->schema, active);
                        if (!k || k->contains("null"))
                            throw schema_error(u.x.path, "expected an alternative that rejects null");
                    }
                    if (d && !d->is_null())
                        throw schema_error(u.outer.at("default"), "expected a null default beside a nullable reference");
                    f.type = "::yyjson::nullable<" + reference(u.x, true, depth + 1) + ">";
                    drop_comment(u.x, omitted);
                    metadata(u.outer, f.annotations, element);
                    if (d) init = "";
                    return;
                }
                reject_null(u.x, u.x, null_union_shape(u.x).has_value());
                note(depth + 1, u.x.path);
                if (const auto inner = union_shape(u.x); inner && tagged_objects(u.x, *inner))
                {
                    if (d && !d->is_null())
                        throw schema_error(u.outer.at("default"), "object defaults are not supported");
                    auto copy = nullable_copy(u, u.x, false);
                    copy.members.erase("default");
                    kind_union(copy, *inner, hint, element, depth + 1, f, init, valid, flawed,
                               comment(u.outer) != nullptr);
                    if (const auto* own = u.x.get("default")) union_default(u.x, *inner, *own, u.x.at("default"));
                    f.type = "::yyjson::nullable<" + f.type + ">";
                    if (d) init = "";
                    return;
                }
                const bool composite = u.x.get("type") && u.x.get("type")->as_string() == "object" && !dictionary(u.x);
                value_type(nullable_copy(u, u.x, composite), hint, element, depth + 1, f, init, valid, flawed);
                nullable_alternative_default(u.x);
                if (composite) metadata(u.outer, f.annotations, element);
            }

            void set_presence(field& f, const object& s, bool required, bool keep_presence,
                              const std::optional<std::string>& init, bool valid)
            {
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

                if (s.get("default") && !required && !opts.writing)
                {
                    if (!init)
                        warn(s.at("default"), "metadata-loss", "read", "the field cannot hold this default");
                    else if (keep_presence)
                        warn(s.at("default"), "metadata-loss", "read", "a missing key must remain absent");
                }
            }

            field property(const object& s, const std::string& hint, bool required, bool keep_presence, unsigned depth,
                           std::optional<std::string>* default_member_init = nullptr)
            {
                note(depth, s.path);
                field f;
                if (const auto u = null_union_of(s))
                {
                    std::optional<std::string> init;
                    bool valid = true, flawed = false;
                    null_union_type(*u, hint, false, depth, f, init, valid, flawed);
                    if (default_member_init && init) *default_member_init = f.type + "{" + *init + "}";
                    apply_default(f, s, required, keep_presence, init, valid, flawed);
                    return f;
                }
                if (s.get("$ref"))
                {
                    f.type = reference(s, required, depth, true);
                    metadata(s, f.annotations);
                    const auto& t = concrete_target(s);
                    auto init = t.default_member_init;
                    // A map that is still being generated has no initializer yet, and indirect<M>() holds M().
                    const auto* d = t.schema.get("default");
                    const bool cycle = t.state == target::active && dictionary(t.schema) && d && d->as_object() &&
                                       d->as_object()->size() == 0;
                    if (cycle) init = "";
                    set_presence(f, t.schema, required, keep_presence, required ? std::nullopt : init, true);
                    f.bare = cycle && !f.type.starts_with("::std::optional<");
                    return f;
                }
                std::optional<std::string> init;
                bool valid = true, flawed = false;
                value_type(s, hint, false, depth, f, init, valid, flawed);
                if (default_member_init && init)
                    *default_member_init = f.type == any_type ? f.type + "(" + *init + ")" : f.type + "{" + *init + "}";
                apply_default(f, s, required, keep_presence, init, valid, flawed);
                return f;
            }

            // Gives f its presence and reports the default of s, which value_type() or draft7_nested() checked.
            void apply_default(field& f, const object& s, bool required, bool keep_presence,
                               const std::optional<std::string>& init, bool valid, bool flawed)
            {
                const auto* d = s.get("default");
                set_presence(f, s, required, keep_presence, init, valid);
                if (d && (!valid || flawed))
                    warn(s.at("default"), "schema-quality", "schema", "the default does not satisfy its constraints");
                if (d && (required || !init || !valid || opts.writing || keep_presence))
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(s.at("default"), "metadata-loss", op, "the regenerated schema omits this default");
            }

            // Converts an array element without presence, because its settings go inside items(...).
            field element(const object& s, const std::string& hint, unsigned depth)
            {
                note(depth, s.path);
                field f;
                std::optional<std::string> init;
                bool valid = true, flawed = false;
                if (const auto u = null_union_of(s))
                    null_union_type(*u, hint, true, depth, f, init, valid, flawed);
                else if (s.get("$ref"))
                {
                    f.type = reference(s, false, depth);
                    drop_comment(s);
                    return f;
                }
                else
                    value_type(s, hint, true, depth, f, init, valid, flawed);
                if (s.get("default"))
                {
                    if (!valid || flawed)
                        warn(s.at("default"), "schema-quality", "schema",
                             "the default does not satisfy its constraints");
                    lost(s, "default");
                }
                return f;
            }

            struct bound_keyword
            {
                const value* number;
                bool exclusive;
                location path;
            };

            // The bound of one side of a number, from minimum or maximum, or from its exclusive keyword.
            bound_keyword bound_of(const object& s, bool lower) const
            {
                const std::string_view key = lower ? "minimum" : "maximum";
                const auto ex = lower ? "exclusiveMinimum" : "exclusiveMaximum";
                bound_keyword b{s.get(key), false, s.at(key)};
                if (const auto* v = s.get(ex))
                {
                    if (language == dialect::openapi30)
                    {
                        if (!v->is_bool() || !b.number)
                            throw schema_error(s.at(ex), "expected a boolean with a matching bound");
                        b.exclusive = v->is_true();
                    }
                    else
                    {
                        if (b.number) throw schema_error(s.at(ex), "combined bounds are not supported");
                        b = {v, true, s.at(ex)};
                    }
                }
                return b;
            }

            const value* checked_examples(const object& s) const
            {
                const auto* examples = s.get("examples");
                if (!examples) return nullptr;
                if (language == dialect::openapi30) throw schema_error(s.at("examples"), "not an OpenAPI 3.0 keyword");
                if (!examples->is_array()) throw schema_error(s.at("examples"), "expected an array");
                return examples;
            }

            // Returns the examples member of a schema_extend, or nothing when the schema has none or is an element.
            // The library reads the member again, so one item that a yyjson::value cannot keep drops the whole list.
            std::string examples(const object& s, bool element)
            {
                const auto* examples = checked_examples(s);
                if (!examples) return {};
                if (element)
                {
                    lost(s, "examples");
                    return {};
                }
                std::string member = "\"examples\":[";
                for (const auto list = examples->as_array(); const auto item : *list)
                {
                    const auto text = any_json(item);
                    if (!text)
                    {
                        lost(s, "examples", "the regenerated schema cannot keep the value of an example");
                        return {};
                    }
                    member += (member.back() == '[' ? "" : ",") + *text;
                }
                return member + "]";
            }

            void string_group(const object& s, const std::string& hint, bool element, unsigned depth, field& f,
                              std::optional<std::string>& init, bool& valid, bool& flawed)
            {
                const bool exclusive = s.get("oneOf") != nullptr;
                const auto key = exclusive ? "oneOf" : "anyOf";
                const auto where = s.at(key);
                if (s.nullable || s.null_branch)
                    throw schema_error(where, "nullable string predicates are not supported");
                const auto list = *s.get(key)->as_array();
                if (list.size() > 16) throw schema_error(where, "more than 16 string alternatives");
                auto outer = s;
                outer.string_predicates = false;
                outer.members.erase(key);
                value_type(outer, hint, element, depth, f, init, valid, flawed);
                settings operands;
                unsigned hits = 0, unknown_hits = 0;
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    object op(list[i], where + ("/" + std::to_string(i)), shape::deferred_schema);
                    note(depth + 1, op.path);
                    for (const auto name : {"title", "description", "examples", "$comment"})
                        if (const auto* v = op.get(name))
                        {
                            if (name == std::string_view("examples") ? !v->is_array() : !v->is_string())
                                throw schema_error(op.at(name), "invalid branch annotation");
                            lost(op, name,
                                 op.get("const") ? constant_loss
                                                 : "the regenerated schema omits this branch annotation");
                            op.members.erase(name);
                        }
                    op.members.emplace("type", *s.get("type"));
                    std::size_t bytes = 0;
                    const auto store = [&](const value& v, std::string_view keyword) {
                        const auto str = v.as_string();
                        if (!str) throw schema_error(op.at(keyword), "expected a string");
                        if (str->size() > 256 - bytes)
                            throw schema_error(op.at(keyword), "string operand exceeds the character capacity");
                        bytes += str->size();
                    };
                    if (const auto* c = op.get("const")) store(*c, "const");
                    if (const auto* e = op.get("enum"))
                    {
                        const auto choices = e->as_array();
                        if (choices->size() > 16)
                            throw schema_error(op.at("enum"), "more than 16 operand literals");
                        for (const auto v : *choices) store(v, "enum");
                    }
                    if (const auto* p = op.get("pattern"))
                    {
                        if (opts.no_pattern)
                            throw schema_error(op.at("pattern"), "cannot drop a string alternative's pattern");
                        store(*p, "pattern");
                    }
                    if (const auto* d = s.get("default")) op.members.emplace("default", *d);
                    field branch;
                    std::optional<std::string> ignored_init;
                    bool matched = true, dropped = false, unknown = false;
                    value_type(op, hint, false, depth + 1, branch, ignored_init, matched, dropped, &unknown);
                    operands.push_back("{" + join(branch.annotations) + "}");
                    hits += matched && !unknown;
                    unknown_hits += matched && unknown;
                }
                f.annotations.push_back(std::string("::yyjson::") + (exclusive ? "one_of(" : "any_of(") +
                                        join(operands) + ")");
                if (s.get("default"))
                {
                    if (unknown_hits && (exclusive ? hits <= 1 : hits == 0))
                        throw schema_error(s.at("default"), "cannot check the default against the string predicates");
                    valid &= exclusive ? hits == 1 : hits != 0;
                }
            }

            // Sets the type and the value settings of f. An element loses its metadata instead. valid tells whether
            // the default satisfies the settings of f, and flawed tells whether it breaks a pattern that f drops.
            void value_type(const object& s, const std::string& hint, bool element, unsigned depth, field& f,
                            std::optional<std::string>& init, bool& valid, bool& flawed,
                            bool* unknown_pattern = nullptr)
            {
                check_constants(s);
                if (s.string_predicates) return string_group(s, hint, element, depth, f, init, valid, flawed);
                if (s.constants)
                {
                    for (const auto& at : s.constants->annotations)
                        if (dropped_constant_notes.insert(at).second)
                            for (const auto op : {"schema-read", "schema-write"})
                                warn(at, "metadata-loss", op, constant_loss);
                }
                const auto* type = s.get("type");
                // The null alternative beside a union makes a nullable copy, which keeps the old rejection.
                if (const auto keyword = s.nullable ? std::nullopt : union_shape(s))
                    return kind_union(s, *keyword, hint, element, depth, f, init, valid, flawed);
                if (!type && !any_value(s)) throw schema_error(s.path, "expected a property with a type");
                if (!type)
                {
                    metadata(s, f.annotations, element);
                    f.type = any_type;
                    const auto* d = s.get("default");
                    if (const auto text = d ? any_json(*d) : std::nullopt)
                        init = *text == "null" ? "" : "::yyjson::read(" + literal(*text) + ")";
                    return;
                }
                auto kind = type->as_string();
                bool nullable = s.nullable;
                if (const auto a = type->as_array(); a && a->size() == 2)
                {
                    const auto first = (*a)[0].as_string(), second = (*a)[1].as_string();
                    if (first && second && ((*first == "null") != (*second == "null")))
                    {
                        nullable = true;
                        kind = *first == "null" ? second : first;
                    }
                }

                const auto* d = s.get("default");
                std::int64_t min_length = 0, max_length = std::numeric_limits<std::uint32_t>::max();
                const auto fits_length = [&](std::string_view text) {
                    const auto n = yyjson::detail::code_points(text);
                    return std::cmp_less_equal(min_length, n) && std::cmp_less_equal(n, max_length);
                };
                auto low = std::numeric_limits<std::int64_t>::min();
                auto high = std::numeric_limits<std::int64_t>::max();
                struct number_side
                {
                    parsed_number bound;
                    bool exclusive, lower;
                };
                std::vector<number_side> sides;
                // The library checks a number default as a double, so a default that it judges otherwise has no init.
                std::optional<parsed_number> real_default;
                bool checked = true;
                if (kind == "object")
                {
                    if (dictionary(s))
                    {
                        s.allow({"type", "properties", "required", "dependentRequired", "additionalProperties", "title",
                                 "description", "$comment", "examples", "default", "minProperties", "maxProperties"});
                        metadata(s, f.annotations, element);
                        const auto min_properties = property_count(s, f.annotations);
                        map_of(f, map_value(s, hint + "_value", depth + 1), s, depth);
                        container_default(s, f.type, false, nullable, min_properties, init, valid);
                    }
                    else
                    {
                        if (d && !(nullable && d->is_null()))
                            throw schema_error(s.at("default"), "object defaults are not supported");
                        auto copy = s;
                        copy.members.erase("default");
                        const auto name = unique_name(hint, names, opts.ns.empty());
                        structure(copy, name, depth);
                        f.type = qualified(name);
                    }
                }
                else if (kind == "array")
                {
                    std::int64_t min_items = 0;
                    const auto items = array_header(s, element, f.annotations, min_items);
                    array_of(f, this->element(items, hint + "_item", depth + 1));
                    container_default(s, f.type, true, nullable, min_items, init, valid, &flawed);
                }
                else
                {
                    metadata(s, f.annotations, element);
                    if (language == dialect::openapi30 && s.get("const"))
                        throw schema_error(s.at("const"), "unsupported keyword");
                    if (kind == "integer")
                    {
                        s.allow({"type", "default", "minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum",
                                 "title", "description", "$comment", "examples", "enum", "const"});
                        f.type = "::std::int64_t";
                        const auto n = d ? integer(*d) : parsed_integer{};
                        valid = !d || n.kind != parsed_integer::noninteger;
                        if (n.kind == parsed_integer::fits) init = int_literal(n.number);
                        bool bounded = true;
                        for (const bool lower : {true, false})
                        {
                            const std::string_view key = lower ? "minimum" : "maximum";
                            const auto [bound, exclusive, location] = bound_of(s, lower);
                            if (!bound)
                            {
                                bounded = false;
                                continue;
                            }
                            const auto parsed = integer(*bound);
                            if (parsed.kind != parsed_integer::fits)
                                throw schema_error(location, "expected a signed 64-bit integer bound");
                            const auto b = parsed.number;
                            if (exclusive && b == (lower ? std::numeric_limits<std::int64_t>::max()
                                                         : std::numeric_limits<std::int64_t>::min()))
                                throw schema_error(location, "no representable integer satisfies this bound");
                            if (lower)
                                low = b + exclusive;
                            else
                                high = b - exclusive;
                            if (low > high) throw schema_error(location, "empty integer interval");
                            if (n.kind == (lower ? parsed_integer::below : parsed_integer::above) ||
                                (n.kind == parsed_integer::fits && (n.number < low || n.number > high)))
                                valid = false;
                            f.annotations.push_back(std::string("::yyjson::") + (exclusive ? "exclusive_" : "") +
                                                    std::string(key) + "(" + int_literal(b) + ")");
                        }
                        // A list of values that std::int64_t holds leaves no valid value to reject.
                        if (!bounded && !s.get("enum") && !s.get("const"))
                            warn(s.at("type"), "rejects-valid", "read", "integer values must fit in std::int64_t");
                    }
                    else if (kind == "number")
                    {
                        s.allow({"type", "default", "minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum",
                                 "title", "description", "$comment", "examples", "enum", "const"});
                        f.type = "double";
                        const auto n = d ? number(*d) : std::optional<parsed_number>{};
                        valid = !d || n;
                        real_default = n;
                        checked = valid;
                        std::optional<std::pair<decimal, bool>> lowest;
                        for (const bool lower : {true, false})
                        {
                            const std::string_view key = lower ? "minimum" : "maximum";
                            const auto side = bound_of(s, lower);
                            const auto exclusive = side.exclusive;
                            const auto& location = side.path;
                            if (!side.number) continue;
                            const auto b = number(*side.number);
                            if (!b) throw schema_error(location, "expected a number bound");
                            if (!b->kept)
                                throw schema_error(location, "expected a number bound that a double keeps as written");
                            if (lower)
                                lowest.emplace(b->exact, exclusive);
                            else if (lowest)
                            {
                                const auto order = compare(lowest->first, b->exact);
                                if (order > 0 || (order == 0 && (lowest->second || exclusive)))
                                    throw schema_error(location, "empty number interval");
                            }
                            const auto outside = [&](auto order) {
                                return lower ? order < 0 || (exclusive && order == 0)
                                             : order > 0 || (exclusive && order == 0);
                            };
                            if (n && outside(compare(n->exact, b->exact))) valid = false;
                            if (n && outside(yyjson::detail::compare_bound(n->real, b->bound))) checked = false;
                            f.annotations.push_back(std::string("::yyjson::") + (exclusive ? "exclusive_" : "") +
                                                    std::string(key) + "(" + b->literal + ")");
                            sides.push_back({*b, exclusive, lower});
                        }
                    }
                    else
                    {
                        if (kind == "string")
                        {
                            s.allow({"type", "default", "title", "description", "$comment", "format", "enum", "const",
                                     "examples", "minLength", "maxLength", "pattern"});
                            f.type = "::std::string";
                            valid = !d || d->is_string();
                            if (d && d->is_string()) init = literal(*d->as_string(), "::std::string");
                            for (const std::string_view key : {"minLength", "maxLength"})
                                if (const auto* v = s.get(key))
                                {
                                    const auto n = integer(*v);
                                    if (n.kind != parsed_integer::fits || !std::in_range<std::uint32_t>(n.number))
                                        throw schema_error(s.at(key), "expected an integer from 0 to 4294967295");
                                    (key == "minLength" ? min_length : max_length) = n.number;
                                    if (max_length < min_length)
                                        throw schema_error(s.at(key), "empty string length interval");
                                    f.annotations.push_back(std::string("::yyjson::") +
                                                            (key == "minLength" ? "min_length" : "max_length") + "(" +
                                                            int_literal(n.number) + ")");
                                }
                            if (d && d->is_string()) valid &= fits_length(*d->as_string());
                            if (const auto* fmt = s.get("format"))
                            {
                                const auto text = fmt->as_string();
                                if (!text) throw schema_error(s.at("format"), "expected a format name");
                                if (opts.assert_formats)
                                {
                                    const auto index = yyjson::detail::builtin_format_index(*text);
                                    if (index == std::size(yyjson::detail::builtin_formats))
                                        throw schema_error(s.at("format"), "no built-in checker for this format");
                                    if (init) valid &= yyjson::detail::builtin_formats[index].second(*d->as_string());
                                }
                                f.annotations.push_back(std::string(opts.assert_formats ? "::yyjson::format_assertion("
                                                                                        : "::yyjson::format(") +
                                                        literal(*text) + ")");
                            }
                            if (s.get("pattern")) pattern_of(s, f, d, valid, flawed, unknown_pattern);
                        }
                        else if (kind == "boolean")
                        {
                            s.allow({"type", "default", "title", "description", "$comment", "examples", "enum", "const"});
                            f.type = "bool";
                            valid = !d || d->is_bool();
                            if (d && d->is_bool()) init = d->is_true() ? "true" : "false";
                        }
                        else if (kind == "null")
                        {
                            s.allow({"type", "default", "title", "description", "$comment", "examples"});
                            f.type = "::std::nullptr_t";
                            valid = !d || d->is_null();
                            if (d && valid) init = "nullptr";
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
                const bool text = kind == "string";
                const bool whole = kind == "integer";
                const bool real = kind == "number";
                const std::string many = text    ? "strings"
                                         : whole ? "signed 64-bit integers"
                                         : real  ? "numbers that a double keeps as written"
                                                 : "booleans";
                const std::string one = text    ? "a string without a NUL character"
                                        : whole ? "a signed 64-bit integer"
                                        : real  ? "a number that a double keeps as written"
                                                : "a boolean";
                const std::string bounds = text ? "the length bounds" : "the bounds";
                // A value of enum or const: its literal, its identity under JSON equality, and whether the bounds
                // admit it. JSON equates 1 with 1.0 and 0 with -0, and a double field compares the values as numbers.
                struct constant
                {
                    std::string literal, identity;
                    bool inside = true;
                    yyjson::detail::bound_number bound{};
                };
                const auto null_constant = constant{"nullptr", "nullptr"};
                const auto constant_of = [&](const value& v) -> std::optional<constant> {
                    if (text)
                    {
                        const auto str = v.as_string();
                        if (!str || str->find('\0') != str->npos) return std::nullopt;
                        return constant{literal(*str), literal(*str), fits_length(*str)};
                    }
                    if (whole)
                    {
                        const auto n = integer(v);
                        if (n.kind != parsed_integer::fits) return std::nullopt;
                        return constant{int_literal(n.number), int_literal(n.number), low <= n.number && n.number <= high};
                    }
                    if (real)
                    {
                        const auto n = number(v);
                        // The library compares an integer token with the literal and a real token with the double,
                        // so a value must be the same number in both.
                        if (!n || !n->finite || !n->kept || compare(decimal_of(real_literal(n->real)), n->exact) != 0 ||
                            yyjson::detail::compare_bound(n->real, n->bound) != 0)
                            return std::nullopt;
                        const auto& x = n->exact;
                        constant c{n->literal, (x.negative && !x.digits.empty() ? "-" : "") + x.digits + "e" +
                                                   std::to_string(x.exponent)};
                        c.bound = n->bound;
                        for (const auto& [b, exclusive, lower] : sides)
                        {
                            const auto outside = [&](auto order) {
                                return lower ? order < 0 || (exclusive && order == 0)
                                             : order > 0 || (exclusive && order == 0);
                            };
                            const bool exact = outside(compare(x, b.exact));
                            if (exact != outside(yyjson::detail::compare_bound(n->real, b.bound)))
                                throw schema_error(s.path, "a double judges a value against a bound otherwise");
                            c.inside &= !exact;
                        }
                        return c;
                    }
                    if (!v.is_bool()) return std::nullopt;
                    return constant{v.is_true() ? "true" : "false", v.is_true() ? "true" : "false"};
                };
                const auto default_constant =
                    !d ? std::nullopt : d->is_null() ? std::optional(null_constant) : constant_of(*d);
                const auto is_default = [&](const constant& c) {
                    return default_constant && default_constant->identity == c.identity;
                };
                // Whether the double of the default equals a value, as the library compares it.
                const auto checks_default = [&](const constant& c) {
                    return real_default && c.identity != null_constant.identity &&
                           yyjson::detail::compare_bound(real_default->real, c.bound) == 0;
                };
                if (const auto* e = s.get("enum"))
                {
                    const auto list = e->as_array();
                    if (!list || list->empty()) throw schema_error(s.at("enum"), "expected a nonempty array");
                    if (s.get("format")) throw schema_error(s.at("enum"), "enum with format is not supported");
                    settings values;
                    std::set<std::string> seen;
                    bool contains_default = false, reachable = false, matched = false;
                    for (const auto& item : *list)
                    {
                        const auto c =
                            item.is_null() && nullable && !s.null_branch ? std::optional(null_constant) : constant_of(item);
                        if (!c) throw schema_error(s.at("enum"), "expected " + many + " or a null allowed by the type");
                        if (!seen.insert(c->identity).second) throw schema_error(s.at("enum"), "duplicate value");
                        values.push_back(c->literal);
                        reachable |= c->inside;
                        contains_default |= is_default(*c);
                        matched |= checks_default(*c);
                    }
                    // The null alternative of the union adds null to the values of this enum.
                    if (s.null_branch)
                    {
                        values.emplace_back("nullptr");
                        reachable = true;
                        contains_default |= d && d->is_null();
                    }
                    // The library rejects an enum_ without a value that the bounds admit at compile time.
                    if (!reachable) throw schema_error(s.at("enum"), "no enum value satisfies " + bounds);
                    f.annotations.push_back("::yyjson::enum_(" + join(values) + ")");
                    valid &= !d || contains_default;
                    checked &= matched;
                }
                if (const auto* c = s.get("const"))
                {
                    if (s.get("enum")) throw schema_error(s.at("const"), "const with enum is not supported");
                    if (s.get("format")) throw schema_error(s.at("const"), "const with format is not supported");
                    const auto k = constant_of(*c);
                    if (!k) throw schema_error(s.at("const"), "expected " + one);
                    // const_ rejects null, so the alternative of a union with null takes an enum_ with null.
                    if (s.null_branch)
                        f.annotations.push_back("::yyjson::enum_(" + k->literal + ", nullptr)");
                    else if (!k->inside)
                        throw schema_error(s.at("const"), "the constant does not satisfy " + bounds);
                    else
                        f.annotations.push_back("::yyjson::const_(" + k->literal + ")");
                    valid &= !d || is_default(*k) || (s.null_branch && d->is_null());
                    checked &= checks_default(*k);
                }
                if (real_default && real_default->finite && checked == valid &&
                    compare(decimal_of(real_literal(real_default->real)), real_default->exact) == 0)
                    init = real_literal(real_default->real);
            }

            // The generator checks a default with its own matcher, and the program gives the matcher of a read.
            void pattern_of(const object& s, field& f, const value* d, bool& valid, bool& flawed, bool* unknown)
            {
                const auto text = s.get("pattern")->as_string();
                if (!text) throw schema_error(s.at("pattern"), "expected a regular expression");
                if (text->find('\0') != text->npos)
                    throw schema_error(s.at("pattern"), "a pattern cannot hold a NUL character");
                if (s.get("enum")) throw schema_error(s.at("enum"), "enum with pattern is not supported");
                if (s.get("const")) throw schema_error(s.at("const"), "const with pattern is not supported");
                if (opts.no_pattern)
                {
                    warn(s.at("pattern"), "accepts-invalid", "read", "--no-pattern drops this pattern");
                    warn(s.at("pattern"), "output-unchecked", "write", "--no-pattern drops this pattern");
                }
                else
                    f.annotations.push_back("::yyjson::pattern(" + literal(*text) + ")");
                if (!d || !d->is_string()) return;
                const auto found = ecma::search(*text, *d->as_string());
                if (found == ecma::result::no_match)
                {
                    if (opts.no_pattern)
                        flawed = true;
                    else
                        valid = false;
                }
                // An unknown match decides nothing when the field drops the pattern or the default already fails.
                if (found == ecma::result::unknown && !opts.no_pattern && valid)
                {
                    if (!unknown) throw schema_error(s.at("pattern"), "cannot check the default against this pattern");
                    *unknown = true;
                }
            }

            object array_element(const object& s, const value* items) const
            {
                return items ? schema_at(*items, s.at("items"), language) : object(s.at("items"));
            }

            // Checks the keys of an array and adds its own settings; the caller converts the returned items.
            object array_header(const object& s, bool element, settings& annotations, std::int64_t& min_items)
            {
                s.allow({"type", "items", "title", "description", "$comment", "examples", "minItems", "maxItems",
                         "uniqueItems", "default"});
                const auto* items = s.get("items");
                if (!items && language == dialect::openapi30)
                    throw schema_error(s.at("items"), "arrays require an items schema");
                if (items && !items->is_object() && !(items->is_true() && language != dialect::openapi30))
                    throw schema_error(s.at("items"), "expected an items schema");
                metadata(s, annotations, element);
                std::int64_t minimum = 0;
                for (const std::string_view key : {"minItems", "maxItems"})
                    if (const auto* v = s.get(key))
                    {
                        const auto n = integer(*v);
                        if (n.kind != parsed_integer::fits || !std::in_range<std::uint32_t>(n.number))
                            throw schema_error(s.at(key), "expected an integer from 0 to 4294967295");
                        if (key == "minItems") minimum = n.number;
                        if (n.number < minimum) throw schema_error(s.at(key), "empty array length interval");
                        annotations.push_back(std::string("::yyjson::") +
                                              (key == "minItems" ? "min_items" : "max_items") + "(" +
                                              int_literal(n.number) + ")");
                    }
                if (const auto* v = s.get("uniqueItems"))
                {
                    if (!v->is_bool()) throw schema_error(s.at("uniqueItems"), "expected a boolean");
                    if (v->is_true()) annotations.push_back("::yyjson::unique_items");
                }
                uses_vector = true;
                min_items = minimum;
                return array_element(s, items);
            }

            // Adds min_properties and max_properties of a struct or a map, and returns the lower bound.
            static std::int64_t property_count(const object& s, settings& annotations)
            {
                std::int64_t minimum = 0;
                for (const std::string_view key : {"minProperties", "maxProperties"})
                    if (const auto* v = s.get(key))
                    {
                        const auto n = integer(*v);
                        if (n.kind != parsed_integer::fits || !std::in_range<std::uint32_t>(n.number))
                            throw schema_error(s.at(key), "expected an integer from 0 to 4294967295");
                        if (key == "minProperties") minimum = n.number;
                        if (n.number < minimum) throw schema_error(s.at(key), "empty property count interval");
                        annotations.push_back(std::string("::yyjson::") +
                                              (key == "minProperties" ? "min_properties" : "max_properties") + "(" +
                                              int_literal(n.number) + ")");
                    }
                return minimum;
            }

            default_check array_default(const object& s, bool nullable) const
            {
                const auto at = s.at("default");
                auto item = array_element(s, s.get("items"));
                if (at != s.path + "/default" || item.get("$ref") || item.constants || item.get("anyOf") ||
                    item.get("oneOf"))
                    throw schema_error(at, "nonempty array defaults are not supported");
                const auto [kind, listed] = draft7_registry::kind(item);
                if (kind != "string" && kind != "number" && kind != "integer" && kind != "boolean")
                    throw schema_error(at, "nonempty array defaults are not supported");
                const auto values = *s.get("default")->as_array();
                default_check result;
                if (const auto* min = s.get("minItems"))
                    result.valid &= std::cmp_greater_equal(values.size(), integer(*min).number);
                if (const auto* max = s.get("maxItems"))
                    result.valid &= std::cmp_less_equal(values.size(), integer(*max).number);
                const bool unique = s.get("uniqueItems") && s.get("uniqueItems")->is_true();
                const bool optional = listed || item.nullable;
                // Large initializer lists put a temporary array on the stack, including one string per element.
                const bool table = values.size() > 16;
                const std::string scalar = kind == "string"    ? "::std::string"
                                           : kind == "integer" ? "::std::int64_t"
                                           : kind == "number"  ? "double"
                                                               : "bool";
                const auto element = optional ? "::yyjson::nullable<" + scalar + ">" : scalar;
                const auto type = "::std::vector<" + element + ">";
                generator scratch(opts, sources);
                scratch.language = language;
                std::set<std::string> seen;
                settings args;
                bool unknown = false, holds = true;
                for (const auto v : values)
                {
                    if (unique && result.valid)
                    {
                        const auto key = v.as_raw()      ? "n" + number_key(*v.as_raw())
                                         : v.is_string() ? "s" + std::string(*v.as_string())
                                                         : json_kind(v) + (v.is_true() ? "1" : "0");
                        result.valid &= seen.insert(key).second;
                    }
                    auto r = scratch.scalar_default(item, v, at, &unknown);
                    result.valid &= r.valid;
                    result.flawed |= r.flawed;
                    holds &= r.args.has_value();
                    if (!holds) continue;
                    if (table && v.is_string()) *r.args = literal(*v.as_string());
                    if (optional && table)
                        args.push_back(v.is_null() ? "::std::nullopt" : *r.args);
                    else if (optional)
                        args.push_back(element + "{" + (v.is_null() ? "" : "::std::in_place, " + *r.args) + "}");
                    else
                        args.push_back(std::move(*r.args));
                }
                if (unknown && result.valid)
                    throw schema_error(item.at("pattern"), "cannot check the default against this pattern");
                if (!holds) return result;
                if (!table)
                    result.args = nullable ? type + "{" + join(args) + "}" : join(args);
                else
                {
                    auto descriptor = kind == "string" ? "::std::string_view" : scalar;
                    if (optional) descriptor = "::std::optional<" + descriptor + ">";
                    result.args =
                        "[] { static constexpr " + descriptor + " values[]{\n        " + join(args, ",\n        ") +
                        "};\n        " + type +
                        " out; out.reserve(::std::size(values));\n        for (const auto& v : values) " +
                        (optional ? "{ if (v) out.emplace_back(::std::in_place, *v); else out.emplace_back(); }"
                                  : "out.emplace_back(v);") +
                        "\n        return out; }()";
                }
                return result;
            }

            // The caller wraps a nullable type later and accepts null there, so null is invalid here.
            void container_default(const object& s, const std::string& type, bool array, bool nullable,
                                   std::int64_t min_size, std::optional<std::string>& init, bool& valid,
                                   bool* flawed = nullptr) const
            {
                const auto* d = s.get("default");
                if (!d) return;
                std::size_t size = 0;
                if (array && d->as_array())
                    size = d->as_array()->size();
                else if (!array && d->as_object())
                    size = d->as_object()->size();
                else
                {
                    valid = false;
                    return;
                }
                if (size != 0)
                {
                    if (!array) throw schema_error(s.at("default"), "nonempty map defaults are not supported");
                    auto r = array_default(s, nullable);
                    init = std::move(r.args);
                    valid = r.valid;
                    if (flawed) *flawed = r.flawed;
                    return;
                }
                init = nullable ? type + "{}" : "";
                valid = min_size == 0;
            }

            static void array_of(field& f, const field& item)
            {
                f.type = "::std::vector<" + item.type + ">";
                if (!item.annotations.empty())
                    f.annotations.push_back("::yyjson::items(" + join(item.annotations) + ")");
            }

            void named_type(target& t, unsigned depth)
            {
                note(depth, t.schema.path);
                t.state = target::active;
                const auto outer = std::exchange(reached, depth);
                ++generating;
                if (t.schema.string_predicates)
                    transparent(t.schema, t.name, depth, &t.default_member_init);
                else if (dictionary(t.schema))
                {
                    if (plain_object(t.schema)) forwards += "struct " + t.name + ";\n";
                    transparent(t.schema, t.name, depth, &t.default_member_init);
                }
                else if (plain_object(t.schema))
                {
                    forwards += "struct " + t.name + ";\n";
                    structure(t.schema, t.name, depth);
                }
                else if (!opts.openapi && t.schema.path.document == sources.entry().document &&
                         (t.schema.path != sources.entry() ||
                          (!t.schema.get("$ref") && !t.schema.get("oneOf") && !t.schema.get("anyOf"))))
                    throw schema_error(t.schema.path, "expected an object schema");
                else if (t.schema.get("$ref"))
                {
                    declarations += "using " + t.name + " = " + reference(t.schema, true, depth) + ";\n\n";
                    drop_comment(t.schema, omitted);
                }
                else if (t.schema.get("oneOf") || t.schema.get("anyOf"))
                    union_type(t.schema, t.name, t.schema.get("oneOf") ? "oneOf" : "anyOf", depth,
                               &t.default_member_init);
                else
                    transparent(t.schema, t.name, depth, &t.default_member_init);
                --generating;
                t.height = reached - depth;
                reached = std::max(outer, reached);
                t.state = target::done;
            }

            // Whether each alternative of a named union is an object, which makes the union a variant of objects. The
            // alternatives may overlap. A cycle of aliases reaches reference().
            bool object_alternatives(const object& s, const std::string& keyword)
            {
                const auto list = *s.get(keyword)->as_array();
                bool objects = true;
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    auto alt = schema_at(list[i], s.at(keyword) + "/" + std::to_string(i), language);
                    std::set<location> seen;
                    const object* end = &alt;
                    while (end->get("$ref") && seen.insert(end->path).second) end = &resolve(*end).schema;
                    objects &= end->get("$ref") || plain_object(*end);
                }
                return objects;
            }

            void drop_discriminator(object& s)
            {
                if (opts.openapi && s.get("discriminator"))
                {
                    const object disc(*s.get("discriminator"), s.at("discriminator"), shape::raw);
                    disc.allow({"propertyName", "mapping"});
                    if (!disc.get("propertyName") || !disc.get("propertyName")->is_string())
                        throw schema_error(disc.at("propertyName"), "expected a string");
                    if (const auto* m = disc.get("mapping"))
                        for (const auto& [key, val] : object(*m, disc.at("mapping"), shape::raw).members)
                            if (!val.is_string())
                                throw schema_error(disc.at("mapping") + "/" + pointer_token(key), "expected a string");
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(disc.path, "metadata-loss", op, "the regenerated schema omits the discriminator hint");
                    s.members.erase("discriminator");
                }
            }

            void union_type(object s, const std::string& name, const std::string& keyword, unsigned depth,
                            std::optional<std::string>* default_member_init)
            {
                note(depth, s.path);
                if (s.untyped_nullable) throw schema_error(s.path, "expected a property with a type");
                drop_discriminator(s);
                const auto list = s.get(keyword)->as_array();
                if (!list || list->empty()) throw schema_error(s.at(keyword), "expected a nonempty array");
                const bool objects = object_alternatives(s, keyword);
                // A named union of mixed kinds is a transparent struct, which keeps the metadata as a scalar does.
                if (!objects && list->size() > 1 && (opts.openapi || s.path != sources.entry()))
                {
                    transparent(s, name, depth, default_member_init);
                    return;
                }
                s.allow({keyword, "$comment"});
                drop_comment(s, omitted);
                settings alts;
                std::set<std::string> seen_types;
                std::vector<object> sources_of_alts;
                for (const auto& v : *list)
                {
                    const auto index = std::to_string(alts.size());
                    const auto alt = schema_at(v, s.at(keyword) + "/" + index, language);
                    sources_of_alts.push_back(alt);
                    std::string identity;
                    if (alt.get("$ref"))
                    {
                        alts.push_back(reference(alt, true, depth + 1));
                        drop_comment(alt, omitted);
                        const auto& t = concrete_target(alt);
                        if (!plain_object(t.schema)) throw schema_error(alt.path, "expected an object alternative");
                        identity = qualified(t.name);
                    }
                    else
                    {
                        if (!plain_object(alt)) throw schema_error(alt.path, "expected an object alternative");
                        const auto type = unique_name(name + "_" + index, names, opts.ns.empty());
                        if (dictionary(alt))
                            transparent(alt, type, depth + 1);
                        else
                            structure(alt, type, depth + 1);
                        alts.push_back(qualified(type));
                        identity = alts.back();
                    }
                    if (keyword == "oneOf" && !seen_types.insert(identity).second)
                        throw schema_error(alt.path, "oneOf cannot use the same object type twice");
                }
                declarations += "using " + name +
                                " = ::yyjson::" + (keyword == "oneOf" ? "one_of_variant<" : "any_of_variant<") +
                                join(alts) + ">;\n\n";
                if (keyword == "oneOf" && alts.size() > 1) unions.emplace_back(s.at(keyword), sources_of_alts);
            }

            // The source values of a schema: the kinds other than string, and the strings, where nullopt allows any.
            struct value_domain
            {
                std::set<std::string> kinds;
                std::optional<std::set<std::string>> strings;
                // Each number or boolean value with its kind: boolean, integer for a whole number, or number.
                std::set<std::pair<std::string, std::string>> scalars;
            };

            static std::optional<std::pair<std::string, std::string>> scalar_of(const value& v)
            {
                if (v.is_bool()) return std::pair<std::string, std::string>{"boolean", v.is_true() ? "true" : "false"};
                const auto n = number(v);
                if (!n) return std::nullopt;
                const auto& x = n->exact;
                return std::pair{std::string(x.exponent >= 0 ? "integer" : "number"),
                                 (x.negative && !x.digits.empty() ? "-" : "") + x.digits + "e" + std::to_string(x.exponent)};
            }

            const object& follow(const object& s) { return s.get("$ref") ? concrete_target(s).schema : s; }

            static std::set<std::string> kinds(const object& s)
            {
                std::set<std::string> found;
                if (const auto* type = s.get("type"))
                {
                    if (const auto name = type->as_string())
                        found.emplace(*name);
                    else if (const auto list = type->as_array())
                        for (const auto& v : *list)
                            if (const auto item = v.as_string()) found.emplace(*item);
                }
                return found;
            }

            std::map<std::string, object, std::less<>> properties_of(const object& s) const
            {
                std::map<std::string, object, std::less<>> found;
                if (const auto* props = s.get("properties"))
                {
                    const object properties(*props, s.at("properties"), shape::raw);
                    for (const auto& [key, v] : properties.members)
                        found.emplace(key, schema_at(v, properties.at(key), language));
                }
                return found;
            }

            // The value schemas of the patterns that a struct keeps, in the order of the document.
            std::vector<object> pattern_values(const object& s) const
            {
                std::vector<object> found;
                if (s.patterns && s.patterns->kind == pattern_kind::object && s.get("patternProperties"))
                    for (const auto& e : s.patterns->entries) found.push_back(schema_at(e.schema, e.at, language));
                return found;
            }

            // A struct with a pattern that every key matches, so no key reaches its additionalProperties.
            static bool covered(const object& s)
            {
                return s.patterns && s.patterns->kind == pattern_kind::object && s.get("patternProperties") &&
                       std::ranges::any_of(s.patterns->entries,
                                           [](const auto& e) { return e.text.empty() || e.text == ".*"; });
            }

            std::optional<object> additional_schema(const object& s) const
            {
                const auto* ap = s.get("additionalProperties");
                if (!ap || !ap->is_object()) return std::nullopt;
                return schema_at(*ap, s.at("additionalProperties"), language);
            }

            // Returns the first schema below s, through references, unions, elements, and values, that passes test.
            template <class Test>
            std::optional<location> find(const object& node, const Test& test, std::set<location>& seen)
            {
                const auto& s = follow(node);
                if (!seen.insert(s.path).second) return std::nullopt;
                if (test(s)) return s.path;
                std::vector<object> children;
                for (auto& [key, v] : properties_of(s)) children.push_back(std::move(v));
                for (const auto key : {"oneOf", "anyOf"})
                    if (const auto* list = s.get(key);
                        list && (opts.openapi || (!plain_object(s) && !s.string_predicates)))
                    {
                        std::size_t i = 0;
                        for (const auto branches = list->as_array(); const auto& v : *branches)
                            children.push_back(schema_at(v, s.at(key) + "/" + std::to_string(i++), language));
                    }
                if (const auto* items = s.get("items");
                    items ? (items->is_object() || items->is_true())
                          : language != dialect::openapi30 && kinds(s).contains("array"))
                    children.push_back(array_element(s, items));
                for (auto& v : pattern_values(s)) children.push_back(std::move(v));
                if (auto extra = covered(s) ? std::nullopt : additional_schema(s)) children.push_back(std::move(*extra));
                for (const auto& child : children)
                    if (auto found = find(child, test, seen)) return found;
                return std::nullopt;
            }

            // An integer that std::int64_t can hold only in part, because a bound is missing.
            std::optional<location> narrows(const object& s)
            {
                std::set<location> seen;
                return find(
                    s,
                    [&](const object& t) {
                        const bool v30 = language == dialect::openapi30;
                        return kinds(t).contains("integer") && !t.get("enum") && !t.get("const") &&
                               !((t.get("minimum") || (!v30 && t.get("exclusiveMinimum"))) &&
                                 (t.get("maximum") || (!v30 && t.get("exclusiveMaximum"))));
                    },
                    seen);
            }

            static bool open_extra(const object& s)
            {
                if (covered(s)) return false;
                const auto* ap = s.get("additionalProperties");
                return !ap || ap->is_true() ||
                       (ap->is_object() && only_comment(object(*ap, s.at("additionalProperties"), shape::schema)));
            }

            // Whether a double field of t accepts an integer outside std::int64_t, which a bound must leave in.
            bool wide_number(const object& t) const
            {
                if (!kinds(t).contains("number")) return false;
                const auto admits = [&](const decimal& x) {
                    return std::ranges::all_of(std::array{true, false}, [&](bool lower) {
                        const auto side = bound_of(t, lower);
                        const auto b = side.number ? number(*side.number) : std::nullopt;
                        const auto order = b ? compare(x, b->exact) : 0;
                        return !b || (lower ? order > 0 : order < 0) || (order == 0 && !side.exclusive);
                    });
                };
                const auto huge = [&](const value& v) {
                    const auto n = number(v);
                    return n &&
                           (compare(n->exact, decimal_of("-9223372036854775808")) < 0 ||
                            compare(n->exact, decimal_of("9223372036854775808")) >= 0) &&
                           admits(n->exact);
                };
                if (const auto* c = t.get("const")) return huge(*c);
                if (const auto* e = t.get("enum")) return std::ranges::any_of(*e->as_array(), huge);
                const auto beyond = [&](bool lower) {
                    const auto side = bound_of(t, lower);
                    const auto b = side.number ? number(*side.number) : std::nullopt;
                    if (!b) return true;
                    const auto order =
                        compare(b->exact, decimal_of(lower ? "-9223372036854775809" : "9223372036854775808"));
                    return lower ? order < 0 || (order == 0 && !side.exclusive)
                                 : order > 0 || (order == 0 && !side.exclusive);
                };
                return beyond(true) || beyond(false);
            }

            // Whether s reaches a yyjson::value of extra keys or a double, which keeps an integer outside std::int64_t.
            bool wide(const object& s)
            {
                std::set<location> seen;
                return find(
                           s,
                           [&](const object& t) {
                               return (kinds(t).contains("object") && open_extra(t)) || wide_number(t) ||
                                      (kinds(t).empty() && !t.get("oneOf") && !t.get("anyOf"));
                           },
                           seen)
                    .has_value();
            }

            bool extra_wide(const object& s)
            {
                const auto extra = covered(s) ? std::nullopt : additional_schema(s);
                return open_extra(s) || (extra && wide(*extra)) ||
                       std::ranges::any_of(pattern_values(s), [&](const object& v) { return wide(v); });
            }

            // Returns the integer of i that j can keep outside std::int64_t, below a key that both can match.
            std::optional<location> reach(const object& i, const object& j)
            {
                const auto mine = properties_of(i), theirs = properties_of(j);
                for (const auto& [key, v] : mine)
                    if (auto at = narrows(v))
                        if (const auto it = theirs.find(key); it != theirs.end() ? wide(it->second) : extra_wide(j))
                            return at;
                const auto extra = covered(i) ? std::nullopt : additional_schema(i);
                const auto by_extra = extra ? narrows(*extra) : std::nullopt;
                std::optional<location> by_pattern;
                for (const auto& v : pattern_values(i))
                    if (!by_pattern) by_pattern = narrows(v);
                const auto at = by_extra ? by_extra : by_pattern;
                if (!at || extra_wide(j)) return at;
                // A pattern of i can also check a named key of i, but additionalProperties cannot.
                for (const auto& [key, v] : theirs)
                    if (wide(v) && (by_pattern || !mine.contains(key))) return mine.contains(key) ? by_pattern : at;
                return std::nullopt;
            }

            // The required keys; in OpenAPI 3.0, the common model drops a key with an access mode.
            std::set<std::string> required_of(const object& s, const std::map<std::string, object, std::less<>>& props)
            {
                std::set<std::string> found;
                if (const auto* r = s.get("required"))
                    for (const auto keys = r->as_array(); const auto& v : *keys)
                    {
                        const std::string key(*v.as_string());
                        const auto& p = props.at(key);
                        const auto access = [&](const char* k) { return p.get(k) && p.get(k)->is_true(); };
                        if (language != dialect::openapi30 || !(access("readOnly") || access("writeOnly")))
                            found.insert(key);
                    }
                return found;
            }

            std::optional<value_domain> domain(const object& node)
            {
                std::set<location> seen;
                return domain(node, seen);
            }

            // Seen holds the unions that the walk is inside, so a cycle of unions gives an unknown domain.
            std::optional<value_domain> domain(const object& node, std::set<location>& seen)
            {
                const auto& s = follow(node);
                if (s.string_predicates)
                {
                    value_domain d{{}, std::set<std::string>{}, {}};
                    const auto key = s.get("oneOf") ? "oneOf" : "anyOf";
                    std::size_t i = 0;
                    for (const auto branches = s.get(key)->as_array(); const auto raw : *branches)
                    {
                        const object branch(raw, s.at(key) + ("/" + std::to_string(i++)), shape::raw);
                        if (const auto* c = branch.get("const"))
                            d.strings->emplace(*c->as_string());
                        else if (const auto* e = branch.get("enum"))
                            for (const auto choices = e->as_array(); const auto v : *choices)
                                d.strings->emplace(*v.as_string());
                        else
                            return value_domain{{}, std::nullopt, {}};
                    }
                    return d;
                }
                if (const auto shape = null_union_shape(s))
                {
                    const auto x = (*s.get(shape->keyword)->as_array())[shape->index];
                    auto d =
                        domain(schema_at(x, s.at(shape->keyword) + "/" + std::to_string(shape->index), language), seen);
                    if (d) d->kinds.emplace("null");
                    return d;
                }
                auto k = kinds(s);
                if (const auto keyword = k.empty() ? union_list(s) : std::nullopt)
                {
                    if (!seen.insert(s.path).second) return std::nullopt;
                    value_domain d{{}, std::set<std::string>{}, {}};
                    std::size_t i = 0;
                    for (const auto branches = s.get(*keyword)->as_array(); const auto& v : *branches)
                    {
                        const auto alt =
                            domain(schema_at(v, s.at(*keyword) + "/" + std::to_string(i++), language), seen);
                        if (!alt) return std::nullopt;
                        d.kinds.insert(alt->kinds.begin(), alt->kinds.end());
                        d.scalars.insert(alt->scalars.begin(), alt->scalars.end());
                        if (!alt->strings)
                            d.strings.reset();
                        else if (d.strings)
                            d.strings->insert(alt->strings->begin(), alt->strings->end());
                    }
                    seen.erase(s.path);
                    return d;
                }
                if (k.empty()) return std::nullopt;
                if (s.nullable) k.emplace("null");
                if (k.contains("number")) k.emplace("integer");
                const bool text = k.erase("string") > 0;
                if (const auto* e = s.get("enum"))
                {
                    value_domain d{{}, std::set<std::string>{}, {}};
                    for (const auto choices = e->as_array(); const auto& item : *choices)
                        if (item.is_null() && k.contains("null"))
                            d.kinds.emplace("null");
                        else if (const auto str = item.as_string(); str && text)
                            d.strings->emplace(*str);
                        else if (const auto x = scalar_of(item))
                            d.scalars.insert(*x);
                    return d;
                }
                if (const auto* c = s.get("const"))
                {
                    value_domain d{{}, std::set<std::string>{}, {}};
                    if (const auto str = c->as_string(); str && text)
                        d.strings->emplace(*str);
                    else if (const auto x = scalar_of(*c))
                        d.scalars.insert(*x);
                    return d;
                }
                return value_domain{k, text ? std::nullopt : std::optional(std::set<std::string>{}), {}};
            }

            static bool disjoint(const std::optional<value_domain>& x, const std::optional<value_domain>& y)
            {
                if (!x || !y || std::ranges::any_of(x->kinds, [&](const auto& k) { return y->kinds.contains(k); }))
                    return false;
                const auto meets = [](const value_domain& a, const value_domain& b) {
                    return std::ranges::any_of(
                        a.scalars, [&](const auto& v) { return b.kinds.contains(v.first) || b.scalars.contains(v); });
                };
                if (meets(*x, *y) || meets(*y, *x)) return false;
                if (!x->strings || !y->strings)
                    return (x->strings && x->strings->empty()) || (y->strings && y->strings->empty());
                return std::ranges::none_of(*x->strings, [&](const auto& s) { return y->strings->contains(s); });
            }

            // Whether no value can match both i and j, by a key that one requires and the other cannot hold.
            bool separated(const object& i, const object& j)
            {
                const auto mine = properties_of(i), theirs = properties_of(j);
                auto need = required_of(i, mine);
                const auto need_j = required_of(j, theirs);
                const auto closed = [](const object& s) {
                    return s.get("additionalProperties") && s.get("additionalProperties")->is_false() &&
                           !s.get("patternProperties");
                };
                const auto missing = [](const auto& keys, const auto& props) {
                    return std::ranges::any_of(keys, [&](const auto& k) { return !props.contains(k); });
                };
                if ((closed(j) && missing(need, theirs)) || (closed(i) && missing(need_j, mine))) return true;
                need.insert(need_j.begin(), need_j.end());
                return std::ranges::any_of(need, [&](const auto& k) {
                    return mine.contains(k) && theirs.contains(k) && disjoint(domain(mine.at(k)), domain(theirs.at(k)));
                });
            }

            // A read without the pattern can match two alternatives that the source tells apart by the pattern.
            void check_dropped_patterns(const std::vector<const object*>& alts)
            {
                std::optional<location> dropped;
                const auto has_pattern = [&](const object& t) {
                    const bool relaxed = t.patterns && t.patterns->kind == pattern_kind::relaxed;
                    if (t.get("pattern")) dropped = t.at("pattern");
                    else if (t.key_pattern) dropped = t.key_pattern->at;
                    else if (relaxed) dropped = t.patterns->entries.front().at;
                    return t.get("pattern") || t.key_pattern || relaxed;
                };
                for (std::size_t i = 0; i < alts.size(); ++i)
                    for (std::size_t j = i + 1; j < alts.size(); ++j)
                    {
                        if (separated(*alts[i], *alts[j])) continue;
                        for (const auto* alt : {alts[i], alts[j]})
                        {
                            std::set<location> seen;
                            if (find(*alt, has_pattern, seen))
                                throw schema_error(*dropped,
                                                   "--no-pattern removes a pattern that can tell alternatives " +
                                                       std::to_string(i) + " and " + std::to_string(j) + " apart");
                        }
                    }
            }

            // A oneOf finds one match where the source finds two when one alternative reads an integer outside
            // std::int64_t as invalid and another one keeps it in a yyjson::value. docs/json-schema.md explains it.
            void check_unions()
            {
                for (const auto& [where, sources_of_alts] : unions)
                {
                    std::vector<const object*> alts;
                    for (const auto& alt : sources_of_alts) alts.push_back(&follow(alt));
                    if (opts.no_pattern) check_dropped_patterns(alts);
                    [&] {
                        for (std::size_t i = 0; i < alts.size(); ++i)
                            for (std::size_t j = 0; j < alts.size(); ++j)
                                if (const auto at = i == j ? std::nullopt : reach(*alts[i], *alts[j]);
                                    at && !separated(*alts[i], *alts[j]))
                                {
                                    const auto pair = "alternatives " + std::to_string(std::min(i, j)) + " and " +
                                                      std::to_string(std::max(i, j)) + " if the integer at " +
                                                      at->text() + " is outside std::int64_t";
                                    warn(where, "accepts-invalid", "read",
                                         "the read accepts a value that matches " + pair);
                                    warn(where, "output-unchecked", "write",
                                         "the write can output a value that matches " + pair);
                                    return;
                                }
                    }();
                }
            }

            // Returns the struct of a draft-07 object at depth, and the number of property levels below it.
            std::string draft7_struct(const draft7_registry& draft7, const draft7_registry::resolved& prop,
                                      const location& site, const std::string& hint, bool allow_indirect,
                                      unsigned depth, unsigned& height)
            {
                if (const auto* d = prop.schema.get("default");
                    d && !(draft7_registry::kind(prop.schema).second && d->is_null()))
                    throw schema_error(prop.schema.at("default"), "object defaults are not supported");
                auto schema = prop.schema;
                schema.members.erase("default");
                if (prop.definition.empty())
                {
                    const auto name = unique_name(hint, names, opts.ns.empty());
                    height = structure(schema, name, depth, &draft7, prop.owner);
                    return qualified(name);
                }
                const auto key = std::pair{prop.owner, prop.definition};
                if (const auto it = draft7_objects.find(key); it != draft7_objects.end())
                {
                    if (!it->second.second)
                    {
                        if (!allow_indirect || !plain_object(prop.schema))
                            throw schema_error(site, "unsupported recursive reference");
                        const auto& name = it->second.first;
                        if (indirect_targets.insert(name).second) forwards += "struct " + name + ";\n";
                        height = 0;
                        return "::yyjson::indirect<" + qualified(name) + ">";
                    }
                    height = *it->second.second;
                    note(depth + height, site);
                    return qualified(it->second.first);
                }
                const auto name = unique_name(prop.name, names, opts.ns.empty());
                draft7_objects.emplace(key, std::pair{name, std::optional<unsigned>{}});
                const auto outer = std::exchange(reached, depth);
                height = structure(schema, name, depth, &draft7, prop.owner);
                height = std::max(height, reached - depth);
                reached = std::max(outer, reached);
                draft7_objects[key].second = height;
                return qualified(name);
            }

            // Converts a resolved draft-07 array, map, struct, or scalar at depth without presence. Height receives
            // the number of levels below it. A property receives the checked default in init and valid.
            field draft7_nested(const draft7_registry& draft7, const draft7_registry::resolved& target,
                                const location& site, const std::string& hint, bool element, bool allow_indirect,
                                unsigned depth, unsigned& height, std::optional<std::string>* init = nullptr,
                                bool* valid = nullptr, bool* flawed = nullptr)
            {
                const auto [kind, listed] = draft7_registry::kind(target.schema);
                const bool nullable = listed || target.schema.nullable;
                field f;
                height = 0;
                std::int64_t min_size = 0;
                const bool map = kind == "object" && dictionary(target.schema);
                if (map)
                    f = draft7_map(draft7, target, site, hint, element, depth, height, min_size);
                else if (kind == "object")
                    f.type = draft7_struct(draft7, target, site, hint, allow_indirect, depth, height);
                else if (kind == "array")
                    f = draft7_array(draft7, target, site, hint, element, depth, height, min_size);
                else
                    return this->element(target.schema, hint, depth);
                std::optional<std::string> checked;
                bool fits = true, dropped = false;
                if (map || kind == "array")
                    container_default(target.schema, f.type, kind == "array", nullable, min_size, checked, fits,
                                      &dropped);
                const auto* d = target.schema.get("default");
                if (nullable)
                {
                    f.type = "::yyjson::nullable<" + f.type + ">";
                    if (d && d->is_null())
                    {
                        checked = "";
                        fits = true;
                    }
                }
                if (element && d)
                {
                    if (!fits || dropped)
                        warn(target.schema.at("default"), "schema-quality", "schema",
                             "the default does not satisfy its constraints");
                    lost(target.schema, "default");
                }
                if (init) *init = checked;
                if (valid) *valid = fits;
                if (flawed) *flawed = dropped;
                return f;
            }

            // Resolves the draft-07 schema of an array item or a map value, which must give a type or a reference.
            field draft7_child(const draft7_registry& draft7, const object& child,
                               const draft7_registry::resource* owner, const std::string& hint, unsigned depth,
                               unsigned& height)
            {
                const auto at = child.get("$ref") ? child.at("$ref") : child.path;
                note(depth, at);
                const auto outer = draft7.follow(child, owner);
                if (!child.get("$ref") && !outer.schema.get("type") && !any_value(outer.schema) &&
                    !null_union_shape(outer.schema) && !union_shape(outer.schema))
                    throw schema_error(child.path, "expected a property with a type");
                if (const auto u = null_union_of(outer.schema))
                {
                    std::optional<std::string> init;
                    bool valid = true, flawed = false;
                    return draft7_null_union(draft7, outer, *u, hint, true, depth, height, init, valid, flawed);
                }
                if (const auto keyword = union_shape(outer.schema))
                    return draft7_union(draft7, outer, *keyword, hint, true, depth, height);
                const auto target = draft7.property(child, opts.assert_formats, owner);
                return draft7_nested(draft7, target, at, hint, true, child.get("$ref") != nullptr, depth, height);
            }

            // Converts a draft-07 union with null at depth without presence, as null_union_type() does. An element
            // reports its default here, and a property receives the checked default in init and valid.
            field draft7_null_union(const draft7_registry& draft7, const draft7_registry::resolved& outer,
                                    const null_union& u, const std::string& hint, bool element, unsigned depth,
                                    unsigned& height, std::optional<std::string>& init, bool& valid, bool& flawed)
            {
                const auto site = u.x.get("$ref") ? u.x.at("$ref") : u.x.path;
                auto x = draft7.follow(u.x, outer.owner);
                const auto* type = x.schema.get("type");
                if (type || any_value(x.schema) || null_union_shape(x.schema))
                    reject_null(u.x, x.schema, null_union_shape(x.schema).has_value());
                const auto* d = u.outer.get("default");
                field f;
                height = 0;
                // The alternative adds one level, as in a union of JSON Schema 2020-12.
                note(depth + 1, site);
                // An inline struct, array or map of a shared definition is shared too, under its name.
                if (x.definition.empty() && !outer.definition.empty())
                {
                    const auto keyword = u.outer.get("anyOf") ? "/anyOf/" : "/oneOf/";
                    x.definition = outer.definition + keyword + u.x.path.pointer.substr(u.x.path.pointer.rfind('/') + 1);
                    x.name = outer.name;
                }
                if (const auto inner = union_shape(x.schema);
                    inner && (u.x.get("$ref") || draft7_tagged(draft7, x, *inner)))
                {
                    std::set<draft7_site> active;
                    const auto kinds = draft7_kinds(draft7, u.x, outer.owner, active);
                    if (!kinds || kinds->contains("null"))
                        throw schema_error(u.x.path, "expected an alternative that rejects null");
                    if (d && !d->is_null())
                        throw schema_error(u.outer.at("default"),
                                           u.x.get("$ref") ? "expected a null default beside a nullable reference"
                                                           : "object defaults are not supported");
                    if (u.x.get("$ref") && u.outer.get("examples"))
                        throw schema_error(u.outer.at("examples"), "unsupported keyword");
                    // The field cannot hold the default of the definition, which is reported once here.
                    const auto own = x;
                    x.schema.members.erase("default");
                    x.schema.allow({*inner, "title", "description", "$comment", "examples"});
                    x.schema = nullable_copy(u, std::move(x.schema), false);
                    x.schema.members.erase("default");
                    f = draft7_union(draft7, x, *inner, hint, element, depth + 1, height, comment(u.outer) != nullptr);
                    if (const auto* own_default = own.schema.get("default"))
                    {
                        const auto r = draft7_union_default(draft7, own, *inner, *own_default, own.schema.at("default"));
                        alternative_default(own.schema, r.valid, r.flawed);
                    }
                    f.type = "::yyjson::nullable<" + f.type + ">";
                    if (d && element) lost(u.outer, "default");
                    if (d) init = "";
                    ++height;
                    return f;
                }
                if (type && type->as_string() == "object" && !dictionary(x.schema))
                {
                    if (d && !d->is_null())
                        throw schema_error(u.outer.at("default"), "object defaults are not supported");
                    f.type =
                        "::yyjson::nullable<" + draft7_struct(draft7, x, site, hint, false, depth + 1, height) + ">";
                    metadata(u.outer, f.annotations, element);
                    if (d && element) lost(u.outer, "default");
                    if (d) init = "";
                }
                else
                {
                    draft7.property(x.schema, opts.assert_formats, x.owner);
                    const auto original = std::move(x.schema);
                    x.schema = nullable_copy(u, original, false);
                    if (draft7_registry::kind(x.schema).first == "object" || type->as_string() == "array")
                        f = draft7_nested(draft7, x, site, hint, element, false, depth + 1, height,
                                          element ? nullptr : &init, element ? nullptr : &valid, &flawed);
                    else if (element)
                        f = this->element(x.schema, hint, depth + 1);
                    else
                        value_type(x.schema, hint, false, depth + 1, f, init, valid, flawed);
                    nullable_alternative_default(original);
                }
                ++height;
                return f;
            }

            // The JSON kinds that a draft-07 schema accepts, or nothing when they are unknown, as kinds_of() gives.
            std::optional<kind_set> draft7_kinds(const draft7_registry& draft7, const object& s,
                                                 const draft7_registry::resource* owner, std::set<draft7_site>& active)
            {
                const auto r = draft7.follow(s, owner);
                const auto& x = r.schema;
                if (x.get("type")) return type_kinds(x);
                const auto keyword = union_list(x);
                if (!keyword) return std::nullopt;
                const draft7_site site{r.owner, x.path};
                if (const auto it = draft7_union_kinds.find(site); it != draft7_union_kinds.end()) return it->second;
                if (!active.insert(site).second) return std::nullopt;
                if (active.size() > 100) throw schema_error(x.path, "schema nesting exceeds 100 levels");
                kind_set found;
                std::size_t i = 0;
                for (const auto branches = x.get(*keyword)->as_array(); const auto& v : *branches)
                {
                    const auto alt = schema_at(v, x.at(*keyword) + "/" + std::to_string(i++), language);
                    const auto k = draft7_kinds(draft7, alt, r.owner, active);
                    if (!k) return std::nullopt;
                    found.insert(k->begin(), k->end());
                }
                active.erase(site);
                return draft7_union_kinds[site] = found;
            }

            // Checks a default of a draft-07 union as union_default() does. A reference adds no named type.
            default_check draft7_union_default(const draft7_registry& draft7, const draft7_registry::resolved& outer,
                                               const std::string& keyword, const value& d, const location& at)
            {
                const auto& s = outer.schema;
                const auto kind = json_kind(d);
                if (kind == "object" && draft7_tagged(draft7, outer, keyword))
                    throw schema_error(at, "object defaults are not supported");
                const auto list = *s.get(keyword)->as_array();
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    const auto alt = schema_at(list[i], s.at(keyword) + "/" + std::to_string(i), language);
                    std::set<draft7_site> active{{outer.owner, s.path}};
                    if (const auto k = draft7_kinds(draft7, alt, outer.owner, active); !k || !k->contains(kind))
                        continue;
                    const auto x = draft7.follow(alt, outer.owner);
                    return prefixed("::std::in_place_index<" + std::to_string(i) + ">",
                                    draft7_member_default(draft7, x, d, at));
                }
                throw schema_error(at, "expected a default of the JSON type of an alternative");
            }

            default_check draft7_member_default(const draft7_registry& draft7, const draft7_registry::resolved& x,
                                                const value& d, const location& at)
            {
                if (const auto child = null_child(x.schema))
                {
                    if (d.is_null()) return {""};
                    auto c = draft7.follow(*child, x.owner);
                    if (const auto keyword = union_shape(c.schema))
                        return prefixed("::std::in_place", draft7_union_default(draft7, c, *keyword, d, at));
                    c.schema.nullable = c.schema.null_branch = true;
                    return leaf_default(std::move(c.schema), d, at);
                }
                if (const auto keyword = union_shape(x.schema)) return draft7_union_default(draft7, x, *keyword, d, at);
                return leaf_default(x.schema, d, at);
            }

            bool draft7_tagged(const draft7_registry& draft7, const draft7_registry::resolved& outer,
                               const std::string& keyword)
            {
                return tagged_objects(outer.schema, keyword, [&](const object& alt) -> std::optional<object> {
                    return draft7.follow(alt, outer.owner).schema;
                });
            }

            // Height counts the levels below the union. A nullable wrapper can keep its own comment.
            field draft7_union(const draft7_registry& draft7, const draft7_registry::resolved& outer,
                               const std::string& keyword, const std::string& hint, bool element, unsigned depth,
                               unsigned& height, bool keep_comment = false, std::optional<std::string>* init = nullptr,
                               bool* valid = nullptr, bool* flawed = nullptr)
            {
                const auto& s = outer.schema;
                s.allow({keyword, "title", "description", "$comment", "examples", "default"});
                const auto alts = distinct_alternatives(
                    s, keyword,
                    [&](const object& alt, std::set<location>&) {
                        std::set<draft7_site> active{{outer.owner, s.path}};
                        return draft7_kinds(draft7, alt, outer.owner, active);
                    },
                    [&] { return draft7_tagged(draft7, outer, keyword); });
                field f;
                auto copy = s;
                if (!keep_comment)
                {
                    drop_comment(s, omitted);
                    copy.members.erase("$comment");
                }
                metadata(copy, f.annotations, element);
                settings types;
                height = 0;
                for (std::size_t i = 0; i < alts.size(); ++i)
                {
                    const auto& alt = alts[i];
                    const auto site = alt.get("$ref") ? alt.at("$ref") : alt.path;
                    const auto name = hint + "_" + std::to_string(i);
                    note(depth + 1, site);
                    auto x = draft7.follow(alt, outer.owner);
                    // An inline struct, array or map of a shared definition is shared too, under its name.
                    if (x.definition.empty() && !outer.definition.empty())
                    {
                        x.definition = outer.definition + "/" + keyword + "/" + std::to_string(i);
                        x.name = outer.name + "_" + std::to_string(i);
                    }
                    field a;
                    unsigned below = 0;
                    std::optional<std::string> init;
                    bool valid = true, flawed = false;
                    if (const auto u = null_union_of(x.schema))
                        a = draft7_null_union(draft7, x, *u, name, false, depth + 1, below, init, valid, flawed);
                    else if (const auto inner = union_shape(x.schema))
                        a = draft7_union(draft7, x, *inner, name, false, depth + 1, below, false, &init, &valid,
                                         &flawed);
                    else if (const auto kind = draft7_registry::kind(x.schema).first;
                             kind == "object" || kind == "array")
                        a = draft7_nested(draft7, x, site, name, false, false, depth + 1, below, &init, &valid,
                                          &flawed);
                    else
                        value_type(draft7.property(x.schema, opts.assert_formats, x.owner).schema, name, false,
                                   depth + 1, a, init, valid, flawed);
                    alternative_default(x.schema, valid, flawed);
                    types.push_back(alternative(a, name));
                    height = std::max(height, below + 1);
                }
                f.type = variant_of(keyword, types);
                if (const auto* d = s.get("default"))
                {
                    const auto r = draft7_union_default(draft7, outer, keyword, *d, s.at("default"));
                    if (element)
                    {
                        if (!r.valid || r.flawed)
                            warn(s.at("default"), "schema-quality", "schema",
                                 "the default does not satisfy its constraints");
                        lost(s, "default");
                    }
                    if (init) *init = r.args;
                    if (valid) *valid = r.valid;
                    if (flawed) *flawed = r.flawed;
                }
                return f;
            }

            // Converts a draft-07 array at depth without presence. Height receives the number of levels below it.
            field draft7_array(const draft7_registry& draft7, const draft7_registry::resolved& array,
                               const location& site, const std::string& hint, bool element, unsigned depth,
                               unsigned& height, std::int64_t& min_items)
            {
                note(depth, array.schema.path);
                // The registry forgets the references of each call, so a cycle of container definitions is found here.
                const auto key = std::pair{array.owner, array.definition};
                if (!array.definition.empty() && !draft7_containers.insert(key).second)
                    throw schema_error(site, "unsupported recursive reference");
                field f;
                const auto items = array_header(array.schema, element, f.annotations, min_items);
                unsigned below = 0;
                const auto item = draft7_child(draft7, items, array.owner, hint + "_item", depth + 1, below);
                height = below + 1;
                array_of(f, item);
                draft7_containers.erase(key);
                return f;
            }

            // Converts a draft-07 dictionary at depth without presence. Height receives the number of levels below it,
            // and min_properties the lower bound of its size.
            field draft7_map(const draft7_registry& draft7, const draft7_registry::resolved& map, const location& site,
                             const std::string& hint, bool element, unsigned depth, unsigned& height,
                             std::int64_t& min_properties)
            {
                note(depth, map.schema.path);
                const auto key = std::pair{map.owner, map.definition};
                if (!map.definition.empty() && !draft7_containers.insert(key).second)
                    throw schema_error(site, "unsupported recursive reference");
                map.schema.allow({"type", "properties", "required", "additionalProperties", "title", "description",
                                  "$comment", "examples", "default", "minProperties", "maxProperties"});
                field f;
                metadata(map.schema, f.annotations, element);
                min_properties = property_count(map.schema, f.annotations);
                field value;
                unsigned below = 0;
                const auto v = additional(map.schema);
                if (v && !only_comment(*v))
                    value = draft7_child(draft7, *v, map.owner, hint + "_value", depth + 1, below);
                else
                    value = map_value(map.schema, hint + "_value", depth + 1);
                height = v ? below + 1 : 0;
                map_of(f, value, map.schema, depth);
                draft7_containers.erase(key);
                return f;
            }

            // Takes a boolean deprecated from the schema of a property. Draft-07 ignores it beside a $ref.
            bool deprecated(object& prop, bool draft7)
            {
                const auto* v = prop.get("deprecated");
                if (!v || (draft7 && prop.get("$ref"))) return false;
                if (!v->is_bool()) throw schema_error(prop.at("deprecated"), "expected a boolean");
                const bool flag = v->is_true();
                if (!flag)
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(prop.at("deprecated"), "metadata-loss", op,
                             "the regenerated schema omits the explicit false annotation");
                prop.members.erase("deprecated");
                return flag;
            }

            std::set<std::string> required_groups(const object& s, settings& annotations, unsigned depth)
            {
                std::set<std::string> participating;
                for (const auto keyword : {"oneOf", "anyOf"})
                {
                    const auto* v = s.get(keyword);
                    if (!v) continue;
                    const auto at = s.at(keyword);
                    if (opts.openapi ||
                        (!plain_object(s) &&
                         !(s.null_branch && s.get("type") && s.get("type")->as_string() == "object")) ||
                        !s.get("properties"))
                        throw schema_error(at,
                                           "expected required groups on a JSON Schema object with declared properties");
                    if (s.get("oneOf") && s.get("anyOf"))
                        throw schema_error(at, "expected one required-group combinator");
                    const object fields(*s.get("properties"), s.at("properties"), shape::raw);
                    const auto list = v->as_array();
                    if (!list || list->empty() || list->size() > 16)
                        throw schema_error(at, "expected one to 16 required groups");
                    settings groups;
                    for (std::size_t i = 0; i < list->size(); ++i)
                    {
                        const object group((*list)[i], at + ("/" + std::to_string(i)), shape::deferred_schema);
                        note(depth + 1, group.path);
                        if (group.patterns || group.key_pattern || !group.dropped.empty())
                            throw schema_error(group.path, "unexpected constraint in a required group");
                        group.allow({"required", "properties", "title", "description", "examples", "$comment"});
                        for (const auto name : {"title", "description", "examples", "$comment"})
                            if (const auto* meta = group.get(name))
                            {
                                if (name == std::string_view("examples") ? !meta->is_array() : !meta->is_string())
                                    throw schema_error(group.at(name), "invalid branch annotation");
                                lost(group, name, "the regenerated schema omits this branch annotation");
                            }
                        if (const auto* props = group.get("properties"))
                        {
                            const object table(*props, group.at("properties"), shape::raw);
                            for (const auto& [key, schema] : table.members)
                            {
                                note(depth + 2, table.at(key));
                                if (!fields.get(key))
                                    throw schema_error(table.at(key), "expected an unconstrained declared property");
                                if (schema.is_true()) continue;
                                const object entry(schema, table.at(key), shape::deferred_schema);
                                if (!entry.members.empty() || entry.patterns || entry.key_pattern ||
                                    !entry.dropped.empty())
                                    throw schema_error(entry.path, "expected an unconstrained declared property");
                            }
                        }
                        const auto* r = group.get("required");
                        if (!r || !r->is_array() || r->as_array()->empty())
                            throw schema_error(group.path, "expected a nonempty required list");
                        std::set<std::string_view> unique;
                        settings keys;
                        std::size_t bytes = 0;
                        for (const auto required = r->as_array(); const auto item : *required)
                        {
                            const auto key = item.as_string();
                            if (!key || !fields.get(*key) || !unique.insert(*key).second)
                                throw schema_error(group.at("required"), "expected distinct declared property names");
                            if (key->size() > 254 || (bytes += key->size() + (key->size() < 128 ? 1 : 2)) > 256)
                                throw schema_error(group.at("required"), "required keys exceed the operand capacity");
                            participating.emplace(*key);
                            keys.push_back(literal(*key));
                        }
                        groups.push_back("::yyjson::required(" + join(keys) + ")");
                    }
                    annotations.push_back(std::string("::yyjson::") +
                                          (keyword == std::string_view("oneOf") ? "one_of(" : "any_of(") +
                                          join(groups) + ")");
                }
                return participating;
            }

            // Returns the number of property levels below a draft-07 struct.
            unsigned structure(const object& s, const std::string& name, unsigned depth,
                               const draft7_registry* draft7 = nullptr,
                               const draft7_registry::resource* owner = nullptr)
            {
                unsigned height = 0;
                note(depth, s.path);
                if (s.get("patternProperties") && (!s.patterns || s.patterns->kind != pattern_kind::object))
                    throw schema_error(s.at("patternProperties"), "unsupported keyword");
                if (draft7)
                    s.allow({"type", "properties", "required", "additionalProperties", "patternProperties", "title",
                             "description", "$comment", "examples", "minProperties", "maxProperties", "oneOf",
                             "anyOf"});
                else
                    s.allow({"type", "properties", "required", "additionalProperties", "patternProperties", "title",
                             "description", "$comment", "examples", "dependentRequired", "minProperties",
                             "maxProperties", "oneOf", "anyOf"});
                if (s.patterns && s.get("patternProperties") && s.patterns->entries.size() > 64)
                    throw schema_error(s.patterns->keyword,
                                       "more than 64 patterns need more than the 64 fields of "
                                       "yyjson::pattern_properties");
                bool open = true;
                if (const auto* ap = s.get("additionalProperties"); ap && ap->is_bool())
                    open = ap->is_true();
                else
                    additional(s);
                settings annotations{"::yyjson::reject_missing_keys", "::yyjson::reject_null_as_missing"};
                if (!open) annotations.emplace_back("::yyjson::additional_properties(false)");
                metadata(s, annotations);
                property_count(s, annotations);
                const auto group_keys = required_groups(s, annotations, depth);
                // A struct with min_properties writes every default, so an absent key must stay absent.
                const bool counted = s.get("minProperties") != nullptr;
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
                    const object dependencies(*dep, s.at("dependentRequired"), shape::raw);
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
                    const auto properties = object(*props, s.at("properties"), shape::raw);
                    for (const auto& [key, val] : properties.members)
                    {
                        const auto member = unique_name(key, used);
                        auto prop = schema_at(val, properties.at(key), language);
                        bool needed = required.erase(key) > 0;
                        const bool flagged = deprecated(prop, draft7 != nullptr);
                        const auto add = [&](field f)
                        {
                            if (flagged) f.annotations.push_back("::yyjson::deprecated");
                            if (member != key) f.annotations.push_back("::yyjson::rename(" + literal(key) + ")");
                            f.name = member;
                            fields.push_back(std::move(f));
                        };
                        if (draft7)
                        {
                            const bool keep = group_keys.contains(key) || draft7_presence.contains({owner, s.path}) ||
                                              counted || overlaps(s, key);
                            if (depth >= 100) throw schema_error(prop.path, "schema nesting exceeds 100 levels");
                            const auto site = prop.get("$ref") ? prop.at("$ref") : prop.path;
                            const auto outer = draft7->follow(prop, owner);
                            if (const auto u = null_union_of(outer.schema))
                            {
                                std::optional<std::string> init;
                                bool valid = true, flawed = false;
                                unsigned below = 0;
                                auto f = draft7_null_union(*draft7, outer, *u, name + "_" + member, false, depth + 1,
                                                           below, init, valid, flawed);
                                apply_default(f, u->outer, needed, keep, init, valid, flawed);
                                height = std::max(height, below + 1);
                                add(std::move(f));
                                continue;
                            }
                            if (const auto keyword = union_shape(outer.schema))
                            {
                                unsigned below = 0;
                                std::optional<std::string> init;
                                bool valid = true, flawed = false;
                                auto f = draft7_union(*draft7, outer, *keyword, name + "_" + member, false, depth + 1,
                                                      below, false, &init, &valid, &flawed);
                                apply_default(f, outer.schema, needed, keep, init, valid, flawed);
                                height = std::max(height, below + 1);
                                add(std::move(f));
                                continue;
                            }
                            const bool allow_indirect = !needed && prop.get("$ref");
                            auto target = draft7->property(std::move(prop), opts.assert_formats, owner);
                            const auto kind = draft7_registry::kind(target.schema).first;
                            unsigned below = 0;
                            field f;
                            if (kind == "object" || kind == "array")
                            {
                                std::optional<std::string> init;
                                bool valid = true, flawed = false;
                                f = draft7_nested(*draft7, target, site, name + "_" + member, false, allow_indirect,
                                                  depth + 1, below, &init, &valid, &flawed);
                                apply_default(f, target.schema, needed, keep, init, valid, flawed);
                            }
                            else
                                f = property(target.schema, name + "_" + member, needed, keep, depth + 1);
                            height = std::max(height, below + 1);
                            add(std::move(f));
                            continue;
                        }
                        bool keep =
                            presence.erase(key) > 0 || group_keys.contains(key) || presence_objects.contains(s.path) ||
                            counted || overlaps(s, key);
                        settings access;
                        if (opts.openapi)
                            for (const auto k : {std::string_view("readOnly"), std::string_view("writeOnly")})
                                if (const auto* v = prop.get(k))
                                {
                                    if (!v->is_bool()) throw schema_error(prop.at(k), "expected a boolean");
                                    if (v->is_true())
                                    {
                                        if (!access.empty() && language == dialect::openapi30)
                                            throw schema_error(prop.at(k), "a property cannot have both access modes");
                                        const bool read_only = k == "readOnly";
                                        access.push_back(read_only ? "::yyjson::read_only" : "::yyjson::write_only");
                                        if (needed && language == dialect::openapi30)
                                        {
                                            const std::string role = read_only ? "response" : "request";
                                            warn(prop.at(k), "accepts-invalid", "read:" + role,
                                                 "the common model accepts the missing required property");
                                            warn(prop.at(k), "output-unchecked", "write:" + role,
                                                 "the common model can omit the required property");
                                            needed = false;
                                            keep = true;
                                        }
                                    }
                                    else
                                        for (const auto op : {"schema-read", "schema-write"})
                                            warn(prop.at(k), "metadata-loss", op,
                                                 "the regenerated schema omits the explicit false annotation");
                                    prop.members.erase(std::string(k));
                                }
                        auto f = property(prop, name + "_" + member, needed, keep, depth + 1);
                        f.annotations.insert(f.annotations.end(), access.begin(), access.end());
                        add(std::move(f));
                    }
                }
                if (!required.empty()) throw schema_error(s.at("required"), "required key has no property schema");
                if (s.patterns && s.get("patternProperties"))
                    for (std::size_t i = 0; i < s.patterns->entries.size(); ++i)
                    {
                        const auto& entry = s.patterns->entries[i];
                        const auto member = unique_name("pattern" + std::to_string(i + 1), used);
                        const auto hint = name + "_" + member + "_value";
                        const auto v = schema_at(entry.schema, entry.at, language);
                        field value{any_type};
                        unsigned below = 0;
                        if (only_comment(v))
                        {
                            note(depth + 1, v.path);
                            drop_comment(v);
                        }
                        else if (draft7)
                            value = draft7_child(*draft7, v, owner, hint, depth + 1, below);
                        else
                            value = element(v, hint, depth + 1);
                        height = std::max(height, below + 1);
                        field f{map_type(value.type), member, "",
                                {"::yyjson::pattern_properties(" + literal(entry.text) + ")"}};
                        if (!value.annotations.empty())
                            f.annotations.push_back("::yyjson::additional_properties(" + join(value.annotations) +
                                                    ")");
                        fields.push_back(std::move(f));
                    }
                std::erase_if(presence, [&](const std::string& key) { return overlaps(s, key); });
                if (!presence.empty() && !open)
                    throw schema_error(s.at("dependentRequired"),
                                       "dependency names an undeclared key in a closed object");
                if (open)
                {
                    const auto extra = unique_name("extra", used);
                    const auto hint = name + "_" + extra + "_value";
                    field value;
                    unsigned below = 0;
                    if (const auto v = additional(s); draft7 && v && !only_comment(*v))
                        value = draft7_child(*draft7, *v, owner, hint, depth + 1, below);
                    else
                        value = map_value(s, hint, depth + 1);
                    if (additional(s)) height = std::max(height, below + 1);
                    field f{"", extra, "", {"::yyjson::extra_keys"}};
                    map_of(f, value, s, depth);
                    fields.push_back(std::move(f));
                }
                if (!opts.cpp26 && fields.size() > 100)
                    throw schema_error(s.path, "more than 100 fields require C++26 reflection");
                emit(name, annotations, fields);
                return height;
            }

            // A root $id changes the base URI of each reference, also in a definition that no reference reaches.
            static void check_identified_entry(const object& root)
            {
                static const auto maps = split_names("properties patternProperties $defs dependentSchemas");
                static const auto lists = split_names("allOf anyOf oneOf prefixItems");
                static const auto singles = split_names(
                    "additionalProperties items contains propertyNames unevaluatedItems unevaluatedProperties not if "
                    "then else contentSchema");
                std::vector<std::pair<value, location>> stack;
                const auto inspect = [&](std::string_view key, value v, const location& site) {
                    if (key == "$anchor" || key == "$dynamicAnchor" || (key == "$id" && site != root.at("$id")))
                        throw schema_error(site, "unsupported keyword");
                    if (const auto text = v.as_string(); key == "$ref" && text && !text->empty())
                    {
                        if (!text->starts_with('#')) throw schema_error(site, std::string(rebased_reference));
                        const auto pointer = decode_ref(text->substr(1), site, false);
                        if (!pointer.empty() && !pointer.starts_with('/'))
                            throw schema_error(site, "expected a JSON Pointer fragment");
                    }
                    if (singles.contains(key))
                        stack.emplace_back(v, site);
                    else if (const auto list = v.as_array(); list && lists.contains(key))
                    {
                        std::size_t i = 0;
                        for (const auto& item : *list) stack.emplace_back(item, site + ("/" + std::to_string(i++)));
                    }
                    else if (const auto table = v.as_object(); table && maps.contains(key))
                    {
                        const object entries(v, site, shape::raw);
                        for (const auto& [name, item] : entries.members)
                            stack.emplace_back(item, entries.at(name));
                    }
                };
                for (const auto& [key, v] : root.members)
                    if (!universal_value(root, key)) inspect(key, v, root.at(key));
                for (const auto& d : root.dropped) inspect(d.key, d.schema, d.at);
                while (!stack.empty())
                {
                    const auto [node, path] = stack.back();
                    stack.pop_back();
                    if (const auto o = node.as_object())
                        for (const auto& [k, v] : *o)
                        {
                            const std::string_view key = k;
                            inspect(key, v, path + ("/" + pointer_token(key)));
                        }
                }
            }

            // The additionalProperties that a universal pattern made from its value. The source walks skip it,
            // because they reach the value through the dropped patternProperties.
            static bool universal_value(const object& s, std::string_view key)
            {
                return s.patterns && s.patterns->kind == pattern_kind::universal && key == "additionalProperties";
            }

            // Annotated receives whether a schema position holds an annotation that a regenerated schema can lose.
            void check_unused_schema(const object& schema, unsigned depth)
            {
                note(depth, schema.path);
                auto child = [&](value v, const location& path) {
                    if (!v.is_bool()) check_unused_schema(object(v, path, shape::deferred_schema), depth + 1);
                };
                for (const auto& d : schema.dropped)
                    if (d.key == "patternProperties")
                    {
                        const object entries(d.schema, d.at, shape::raw);
                        for (const auto& [name, entry] : entries.members) child(entry, entries.at(name));
                    }
                    else
                        child(d.schema, d.at);
                auto string_list = [](value v, const location& path, auto accepts) {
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
                    if (universal_value(schema, key)) continue;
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
                             key == "$ref" || key == "$comment")
                    {
                        if (!val.is_string()) throw schema_error(path, "expected a string");
                    }
                    else if (key == "pattern")
                    {
                        const auto text = val.as_string();
                        if (!text) throw schema_error(path, "expected a regular expression");
                        if (text->find('\0') != text->npos)
                            throw schema_error(path, "a pattern cannot hold a NUL character");
                    }
                    else if (key == "examples")
                    {
                        if (!val.is_array()) throw schema_error(path, "expected an array");
                    }
                    else if (key == "required")
                        string_list(val, path, [](auto) { return true; });
                    else if (key == "properties" || key == "$defs" || key == "dependentRequired" ||
                             key == "patternProperties")
                    {
                        const object entries(val, path, shape::raw);
                        if (key == "patternProperties")
                            for (const auto& [name, entry] : entries.members)
                                if (name.find('\0') != std::string::npos)
                                    throw schema_error(path, "a pattern cannot hold a NUL character");
                        for (const auto& [name, entry] : entries.members)
                            if (key == "dependentRequired")
                                string_list(entry, entries.at(name), [](auto) { return true; });
                            else
                                child(entry, entries.at(name));
                    }
                    else if (key == "additionalProperties" || key == "items")
                        child(val, path);
                    else if (key == "uniqueItems")
                    {
                        if (!val.is_bool()) throw schema_error(path, "expected a boolean");
                    }
                    else if (key == "minItems" || key == "maxItems" || key == "minLength" || key == "maxLength" ||
                             key == "minProperties" || key == "maxProperties")
                    {
                        const auto n = integer(val);
                        if (n.kind != parsed_integer::fits || !std::in_range<std::uint32_t>(n.number))
                            throw schema_error(path, "expected an integer from 0 to 4294967295");
                    }
                    else if (key == "anyOf" || key == "oneOf")
                    {
                        const auto list = val.as_array();
                        if (!list || list->empty()) throw schema_error(path, "expected a nonempty array of schemas");
                        std::size_t i = 0;
                        for (const auto& entry : *list) child(entry, path + "/" + std::to_string(i++));
                    }
                }
            }

            // Emits a draft-07 map at the root as a transparent struct, with a default that it cannot hold.
            void draft7_root_map(const draft7_registry& draft7, const draft7_registry::resolved& map,
                                 const location& site, const std::string& name)
            {
                unsigned height = 0;
                std::int64_t min_properties = 0;
                auto f = draft7_map(draft7, map, site, name + "_value", false, 0, height, min_properties);
                std::optional<std::string> init;
                bool valid = true;
                container_default(map.schema, f.type, false, false, min_properties, init, valid);
                if (map.schema.get("default"))
                {
                    if (!valid)
                        warn(map.schema.at("default"), "schema-quality", "schema",
                             "the default does not satisfy its constraints");
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(map.schema.at("default"), "metadata-loss", op, "the regenerated schema omits this default");
                }
                f.name = name == "value" ? "value_2" : "value";
                emit(name, {"::yyjson::transparent"}, {f});
            }

            // Draft-07 ignores each sibling of a root $ref, so the root takes the type of the definition.
            void draft7_root_reference(const object& root, const std::string& name)
            {
                const draft7_registry draft7(root, sources, opts.resources);
                const auto site = root.at("$ref");
                const auto target = draft7.follow(root, draft7.root());
                draft7_discover(draft7, root, draft7.root());
                if (target.schema.string_predicates) return transparent(target.schema, name, 0);
                if (!plain_object(target.schema))
                    throw schema_error(target.schema.get("type") ? target.schema.at("type") : target.schema.path,
                                       "expected a draft-07 object schema");
                if (dictionary(target.schema)) return draft7_root_map(draft7, target, site, name);
                unsigned height = 0;
                const auto type = draft7_struct(draft7, target, site, name, false, 0, height);
                declarations += "using " + name + " = " + type + ";\n\n";
            }

            void draft7_structure(object& root, const std::string& name)
            {
                if (root.get("$ref")) return draft7_root_reference(root, name);
                if (root.string_predicates)
                {
                    if (const auto* defs = root.get("$defs"); defs && !defs->is_object())
                        throw schema_error(root.at("$defs"), "expected an object");
                    const draft7_registry registry(root, sources, opts.resources);
                    if (root.get("$id")) lost(root, "$id", "the regenerated schema omits the draft-07 URI");
                    for (const auto key : {"$id", "definitions", "$defs"}) root.members.erase(key);
                    return transparent(root, name, 0);
                }
                root.allow({"$id", "definitions", "$defs", "type", "properties", "required", "additionalProperties",
                            "patternProperties", "title", "description", "$comment", "examples", "default",
                            "minProperties", "maxProperties", "oneOf", "anyOf"});
                if (!plain_object(root))
                    throw schema_error(root.get("type") ? root.at("type") : root.path,
                                       "expected a draft-07 object schema");
                if (const auto* defs = root.get("$defs"); defs && !defs->is_object())
                    throw schema_error(root.at("$defs"), "expected an object");
                const draft7_registry resource(root, sources, opts.resources);
                if (root.members.erase("$id"))
                {
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(root.at("$id"), "metadata-loss", op, "the regenerated schema omits the draft-07 URI");
                }
                root.members.erase("definitions");
                root.members.erase("$defs");
                draft7_discover(resource, root, resource.root());
                if (dictionary(root)) return draft7_root_map(resource, {root, resource.root(), "", ""}, root.path, name);
                forwards += "struct " + name + ";\n";
                structure(root, name, 0, &resource, resource.root());
            }

            void json_schema(object root)
            {
                bool draft7 = false;
                if (const auto* d = root.get("$schema"))
                {
                    const auto dialect_uri = d->as_string();
                    if (draft7_dialect(*d))
                        draft7 = true;
                    else if (dialect_uri != "https://json-schema.org/draft/2020-12/schema")
                        throw schema_error(root.at("$schema"), "expected JSON Schema 2020-12 or draft-07");
                    root.members.erase("$schema");
                }
                auto name = opts.root;
                if (name.empty())
                {
                    const auto* title = root.get("title");
                    name =
                        unique_name(title && title->is_string() ? *title->as_string() : "Root", names, opts.ns.empty());
                }
                else if (!identifier(name, opts.ns.empty()))
                    throw schema_error(root.path, "invalid C++ root name");
                names.insert(name);
                if (draft7) return draft7_structure(root, name);
                if (!opts.resources.empty()) throw schema_error(root.path, "--resource requires draft-07 input");
                if (const auto* id = root.get("$id"))
                {
                    absolute_id(id->as_string().value_or(""), root.at("$id"));
                    check_identified_entry(root);
                    sources.identify_entry();
                    root.members.erase("$id");
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(root.at("$id"), "metadata-loss", op, "the regenerated schema omits the root URI");
                }
                if (const auto* defs = root.get("$defs"))
                {
                    const object definitions(*defs, root.at("$defs"), shape::raw);
                    for (const auto& [key, val] : definitions.members)
                    {
                        if (val.is_bool()) continue;
                        const auto path = definitions.at(key);
                        auto& t = targets.emplace(path, target{object(val, path, shape::deferred_schema),
                                                               unique_name(key, names, opts.ns.empty())}).first->second;
                        if (t.schema.get("allOf")) t.pending_product.emplace(val);
                    }
                    root.members.erase("$defs");
                }
                auto& t = targets.emplace(sources.entry(), target{std::move(root), name}).first->second;
                discover(t);
                named_type(t, 0);
            }

            // Visits in recursive preorder, so names and errors keep their order. The depth restarts at each target.
            void discover(const target& start)
            {
                struct step
                {
                    std::optional<value> raw;
                    location path;
                    const object* schema = nullptr;
                    bool keep = false;
                    unsigned depth = 0;
                    const char* list = nullptr;
                };
                std::vector<step> stack{{.schema = &start.schema}};
                while (!stack.empty())
                {
                    auto next = std::move(stack.back());
                    stack.pop_back();
                    if (next.list)
                    {
                        const auto list = next.raw->as_array();
                        if (!list) throw schema_error(next.path, "expected an array");
                        for (auto i = list->size(); i-- > 0;)
                            stack.push_back(
                                {(*list)[i], next.path + "/" + std::to_string(i), nullptr, next.keep, next.depth + 1});
                        continue;
                    }
                    std::optional<object> parsed;
                    if (!next.schema) parsed.emplace(schema_at(*next.raw, next.path, language));
                    const auto& s = next.schema ? *next.schema : *parsed;
                    bool keep = next.keep;
                    const bool typed_object = !opts.openapi && plain_object(s);
                    if (const auto* one = s.get("oneOf"); !typed_object && !s.string_predicates && one &&
                                                          one->as_array() && one->as_array()->size() > 1 &&
                                                          !null_union_shape(s) && !distinct_one_of(s))
                        keep = true;
                    if (!(keep ? presence_objects : visited).insert(s.path).second) continue;
                    if (next.depth > 100) throw schema_error(s.path, "schema nesting exceeds 100 levels");
                    for (const auto key : {"anyOf", "oneOf"})
                        if (const auto* v = s.get(key); !typed_object && !s.string_predicates && v)
                            stack.push_back({*v, s.at(key), nullptr, keep, next.depth, key});
                    if (s.get("$ref"))
                    {
                        stack.push_back({std::nullopt, {}, &resolve(s).schema, keep, 0});
                        continue;
                    }
                    // The extra keys come after the patterns, and the patterns after the properties.
                    if (const auto* ap = s.get("additionalProperties"); ap && ap->is_object())
                        stack.push_back({*ap, s.at("additionalProperties"), nullptr, keep, next.depth + 1});
                    if (s.patterns && s.get("patternProperties"))
                    {
                        const auto& entries = s.patterns->entries;
                        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
                            if (it->schema.is_object())
                                stack.push_back({it->schema, it->at, nullptr, keep || entries.size() >= 2,
                                                 next.depth + 1});
                    }
                    if (const auto* props = s.get("properties"))
                    {
                        const object fields(*props, s.at("properties"), shape::raw);
                        for (auto it = fields.members.rbegin(); it != fields.members.rend(); ++it)
                            stack.push_back({it->second, fields.at(it->first), nullptr, keep || overlaps(s, it->first),
                                             next.depth + 1});
                    }
                    else if (const auto* items = s.get("items"); items && items->is_object())
                        stack.push_back({*items, s.at("items"), nullptr, keep || unique_array(s), next.depth + 1});
                }
            }

            // Two elements of an array with uniqueItems differ by a key that a default fills, so the objects below
            // it keep the presence of their fields.
            static bool unique_array(const object& s)
            {
                const auto* v = s.get("uniqueItems");
                return v && v->is_true();
            }

            static bool printable(std::string_view text)
            {
                return std::ranges::all_of(text, [](char c) { return static_cast<unsigned char>(c) - 0x20u < 0x5fu; });
            }

            // The patterns whose search on a printable key std::regex and ecma::search agree on, in any locale. Other
            // escapes of a letter or a digit, a POSIX bracket and an empty class read differently in std::regex.
            static bool common_pattern(std::string_view p)
            {
                if (!printable(p)) return false;
                for (std::size_t i = 0; i < p.size(); ++i)
                {
                    const auto next = p.substr(i + 1, 2);
                    if (p[i] == '\\')
                    {
                        if (next.empty()) return false;
                        const char c = next[0];
                        const bool alnum = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
                        if (alnum && std::string_view("dDwWsSbB").find(c) == std::string_view::npos) return false;
                        ++i;
                    }
                    else if (p[i] == '[' && !next.empty() &&
                             (std::string_view(":.=]").find(next[0]) != std::string_view::npos || next == "^]"))
                        return false;
                }
                return true;
            }

            // Whether a pattern can take a named key, which then keeps its presence. docs/json-schema.md gives the
            // contract on the matcher of the program.
            static bool overlaps(const object& s, std::string_view key)
            {
                if (!s.patterns || s.patterns->kind != pattern_kind::object) return false;
                return !printable(key) || std::ranges::any_of(s.patterns->entries, [&](const auto& entry) {
                           return !common_pattern(entry.text) ||
                                  ecma::search(entry.text, key) != ecma::result::no_match;
                       });
            }

            // Finds the draft-07 objects below an array with uniqueItems before draft7_struct() generates each
            // definition once. A schema that fails here fails again in the generation, which reports it.
            void draft7_discover(const draft7_registry& draft7, const object& start,
                                 const draft7_registry::resource* owner)
            {
                struct step
                {
                    object schema;
                    const draft7_registry::resource* owner;
                    bool keep;
                    unsigned depth;
                };
                std::vector<step> stack{{start, owner, false, 0}};
                std::set<std::pair<const draft7_registry::resource*, location>> ordinary;
                while (!stack.empty())
                {
                    auto next = std::move(stack.back());
                    stack.pop_back();
                    if (next.depth > 100) continue;
                    std::optional<draft7_registry::resolved> r;
                    try
                    {
                        r.emplace(draft7.follow(next.schema, next.owner));
                    }
                    catch (const schema_error&)
                    {
                        continue;
                    }
                    const auto& s = r->schema;
                    if (!(next.keep ? draft7_presence : ordinary).insert({r->owner, s.path}).second) continue;
                    const unsigned depth = r->definition.empty() ? next.depth : 0;
                    const auto push = [&](const value& v, const location& path, bool keep) {
                        if (v.is_object()) stack.push_back({object(v, path, shape::schema), r->owner, keep, depth + 1});
                    };
                    for (const auto key : {"anyOf", "oneOf"})
                        if (const auto* v = s.get(key); !plain_object(s) && !s.string_predicates && v && v->is_array())
                        {
                            std::size_t i = 0;
                            for (const auto branches = v->as_array(); const auto& entry : *branches)
                                push(entry, s.at(key) + "/" + std::to_string(i++), next.keep);
                        }
                    if (const auto* props = s.get("properties"); props && props->is_object())
                    {
                        const object fields(*props, s.at("properties"), shape::raw);
                        for (const auto& [key, val] : fields.members)
                            push(val, fields.at(key), next.keep || overlaps(s, key));
                    }
                    if (s.patterns && s.get("patternProperties"))
                        for (const auto& entry : s.patterns->entries)
                            push(entry.schema, entry.at, next.keep || s.patterns->entries.size() >= 2);
                    if (const auto* ap = s.get("additionalProperties"))
                        push(*ap, s.at("additionalProperties"), next.keep);
                    if (const auto* items = s.get("items"))
                        push(*items, s.at("items"), next.keep || unique_array(s));
                }
            }

            void openapi(const object& doc)
            {
                if (!opts.resources.empty()) throw schema_error(doc.path, "--resource requires draft-07 input");
                language = openapi_version(doc);
                if (!doc.get("components")) throw schema_error(doc.at("components"), "expected components/schemas");
                const object components(*doc.get("components"), doc.at("components"), shape::raw);
                if (!components.get("schemas")) throw schema_error(components.at("schemas"), "expected a schema map");
                const object schemas(*components.get("schemas"), components.at("schemas"), shape::raw);
                std::vector<target*> entries;
                for (const auto& [key, v] : schemas.members)
                {
                    const auto path = schemas.at(key);
                    auto it = targets.emplace(
                        path, target{schema_at(v, path, language), unique_name(key, names, opts.ns.empty())});
                    entries.push_back(&it.first->second);
                }
                for (auto* t : entries) discover(*t);
                for (auto* t : entries)
                    if (t->state == target::fresh) named_type(*t, 0);
            }

        public:
            generator(const options& opts, documents& sources) : opts(opts), sources(sources) {}

            result run(value schema)
            {
                if (!opts.ns.empty())
                {
                    auto rest = std::string_view(opts.ns);
                    bool global = true;
                    for (;;)
                    {
                        const auto sep = rest.find("::");
                        if (!identifier(rest.substr(0, sep), global))
                            throw schema_error(sources.entry(), "invalid C++ namespace");
                        if (sep == rest.npos) break;
                        rest.remove_prefix(sep + 2);
                        global = false;
                    }
                }
                std::set<location> ignored;
                const ignored_keyword_scope scope(ignored);
                const drop_patterns_scope patterns(opts.no_pattern);
                object_products products(schema, sources.entry(), !opts.openapi);
                if (opts.openapi)
                    openapi(object(schema, sources.entry(), shape::raw));
                else
                {
                    // The envelope names are not schema keywords, so a schema object drops them.
                    const object raw(schema, sources.entry(), shape::raw);
                    if (raw.get("openapi") && raw.get("info") &&
                        (raw.get("paths") || raw.get("components") || raw.get("webhooks")))
                        throw schema_error(raw.path, "OpenAPI documents require --input=openapi");
                    json_schema(object(schema, sources.entry(), shape::schema));
                }
                std::string header = "#pragma once\n#include <cstdint>\n";
                if (uses_bool_flat_map) header += "#include <deque>\n#include <functional>\n";
                if (opts.map == map_container::map) header += "#include <map>\n";
                header += "#include <optional>\n#include <string>\n#include <string_view>\n";
                if (uses_map && opts.map == map_container::unordered_map) header += "#include <unordered_map>\n";
                if (uses_vector || uses_bool_flat_map) header += "#include <vector>\n";
                if (uses_map && opts.map == map_container::flat_map)
                    header +=
                        "#include <version>\n#if !defined(__cpp_lib_flat_map) || __cpp_lib_flat_map < 202207L\n"
                        "#error \"this header requires std::flat_map\"\n#else\n#include <flat_map>\n#endif\n";
                header += "#include <cpp_yyjson.hpp>\n\n";
                if (opts.cpp26)
                    header +=
                        "#if !FIELD_RFL_ANNOTATIONS\n#error \"this header requires C++26 annotations\"\n#endif\n\n";
                if (!opts.ns.empty()) header += "namespace " + opts.ns + "\n{\n";
                header += forwards;
                std::string deleters;
                if (!indirect_targets.empty())
                {
                    if (!opts.ns.empty()) header += "}\n";
                    for (const auto& name : indirect_targets)
                    {
                        const auto signature =
                            "template <>\nconstexpr void yyjson::detail::delete_indirect(" + qualified(name) + "* p)";
                        header += signature + ";\n";
                        deleters += signature + " { delete p; }\n";
                    }
                    if (!opts.ns.empty()) header += "\nnamespace " + opts.ns + "\n{\n";
                }
                header += "\n" + declarations;
                if (!opts.ns.empty()) header += "}\n\n";
                header += deleters;
                for (const auto& [path, t] : targets)
                    if (t.state == target::fresh) check_unused_schema(t.schema, 0);
                check_unions();
                for (const auto& site : products.omitted)
                    for (const auto op : {"schema-read", "schema-write"})
                        warn(site, "metadata-loss", op, "the regenerated schema omits this allOf annotation");
                for (const auto& site : ignored)
                    warn(site, "unknown-keyword", "schema",
                         "no dialect defines this keyword, so the generator ignores it");
                return {header + specializations, std::move(warnings)};
            }
        };
    }  // namespace detail
}  // namespace cpp_yyjson_codegen
