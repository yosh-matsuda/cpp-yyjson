#pragma once

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include "resource_uri.hpp"
#include "schema_input.hpp"

namespace cpp_yyjson_codegen::detail
{
    namespace fs = std::filesystem;

    inline std::string decode_ref(std::string_view text, const location& site, bool file)
    {
        std::string decoded;
        for (std::size_t i = 0; i < text.size(); ++i)
        {
            auto c = text[i];
            if (c == '%')
            {
                unsigned byte;
                const auto hex = text.substr(i + 1, 2);
                const auto end = hex.data() + hex.size();
                const auto parsed = std::from_chars(hex.data(), end, byte, 16);
                if (hex.size() != 2 || parsed.ec != std::errc() || parsed.ptr != end)
                    throw schema_error(site, "invalid percent escape");
                c = static_cast<char>(byte);
                if (file && c == '/') throw schema_error(site, "encoded path separator in reference");
                i += 2;
            }
            if (file && (static_cast<unsigned char>(c) < 32 || c == '\\' || c == ':'))
                throw schema_error(site, "expected a relative file reference");
            decoded += c;
        }
        return decoded;
    }

    inline std::string absolute_id(std::string_view text, const location& site)
    {
        const auto hash = text.find('#');
        if (!yyjson::detail::formats::uri(text) || (hash != text.npos && hash + 1 != text.size()))
            throw schema_error(site, "expected an absolute URI without a nonempty fragment");
        return resolve_uri({}, text.substr(0, hash));
    }

    inline constexpr std::string_view rebased_reference =
        "references to other documents are not supported beside a root $id";

    class documents
    {
        std::map<fs::path, std::string> identities;
        std::map<std::string, yyjson::reader::value> external;
        std::set<fs::path> inputs;
        // Built on the first lookup into a document, so later lookups do not rebuild its definitions object.
        // The values borrow from `external`, and `select` validates only the definition that it returns.
        std::map<std::pair<std::string, dialect>, std::map<std::string, std::pair<std::string, value>>> indexes;
        const std::string entry_name;
        fs::path entry_file;
        bool identified = false;

    public:
        documents(const std::string& input) : entry_name(input == "-" ? "<stdin>" : input)
        {
            if (input != "-")
            {
                entry_file = fs::canonical(input);
                identities.emplace(entry_file, entry_name);
                inputs.insert(entry_file);
                inputs.emplace(fs::absolute(input));
            }
        }

        location entry() const { return {entry_name, ""}; }
        // A root $id changes the base URI, so the entry can no longer name a file by its location.
        void identify_entry() { identified = true; }
        const auto& dependencies() const { return inputs; }

        location resolve(const object& schema)
        {
            const auto site = schema.at("$ref");
            const auto ref = schema.get("$ref")->as_string();
            if (!ref) throw schema_error(site, "expected a reference string");
            const auto hash = ref->find('#');
            const auto file = ref->substr(0, hash);
            if (identified && !file.empty() && schema.path.document == entry_name)
                throw schema_error(site, std::string(rebased_reference));
            auto pointer = hash == ref->npos ? "" : decode_ref(ref->substr(hash + 1), site, false);
            if (!pointer.empty() && pointer.front() != '/')
                throw schema_error(site, "expected a JSON Pointer fragment");
            if (file.empty()) return {schema.path.document, pointer};
            if (entry_file.empty()) throw schema_error(site, "external references require a named input file");
            if (file.front() == '/' || file.find('?') != file.npos)
                throw schema_error(site, "expected a relative file reference without a query");
            const auto decoded = decode_ref(file, site, true);
            const auto base = schema.path.document == entry_name ? entry_file : fs::path(schema.path.document);
            const auto path = base.parent_path() / std::u8string(decoded.begin(), decoded.end());
            return {load(path, site), pointer};
        }

        std::string load(const fs::path& path, const location& site)
        {
            std::error_code ec;
            const auto id = fs::canonical(path, ec);
            if (ec) throw schema_error(site, "cannot resolve " + path.generic_string() + ": " + ec.message());
            inputs.insert(fs::absolute(path));
            inputs.insert(id);
            if (const auto it = identities.find(id); it != identities.end()) return it->second;
            const auto name = id.string();
            std::ifstream in(path, std::ios::binary);
            if (!in) throw schema_error(site, "cannot open " + name);
            const std::string text(std::istreambuf_iterator<char>(in), {});
            if (in.bad()) throw schema_error(site, "cannot read " + name);
            try
            {
                external.emplace(name, yyjson::read(text, yyjson::ReadFlag::NumberAsRaw));
            }
            catch (const yyjson::read_error& e)
            {
                throw schema_error({name, ""}, e.what());
            }
            identities.emplace(id, name);
            return name;
        }

        object external_root(const std::string& name) const { return object(external.at(name), {name, ""}, shape::raw); }

        // A required vocabulary that the standard does not define can give a keyword a meaning that the
        // generator does not know. The assertion of format needs a check that the generator omits.
        static void check_vocabulary(const object& root)
        {
            static const std::set<std::string_view> standard{
                "https://json-schema.org/draft/2020-12/vocab/core",
                "https://json-schema.org/draft/2020-12/vocab/applicator",
                "https://json-schema.org/draft/2020-12/vocab/unevaluated",
                "https://json-schema.org/draft/2020-12/vocab/validation",
                "https://json-schema.org/draft/2020-12/vocab/meta-data",
                "https://json-schema.org/draft/2020-12/vocab/format-annotation",
                "https://json-schema.org/draft/2020-12/vocab/content",
                "https://json-schema.org/draft/2019-09/vocab/core",
                "https://json-schema.org/draft/2019-09/vocab/applicator",
                "https://json-schema.org/draft/2019-09/vocab/validation",
                "https://json-schema.org/draft/2019-09/vocab/meta-data",
                "https://json-schema.org/draft/2019-09/vocab/content"};
            const object vocabularies(*root.get("$vocabulary"), root.at("$vocabulary"), shape::raw);
            for (const auto& [uri, required] : vocabularies.members)
            {
                if (!required.is_bool()) throw schema_error(vocabularies.at(uri), "expected a boolean");
                if (required.is_true() && !standard.contains(uri))
                    throw schema_error(vocabularies.at(uri), "unsupported required vocabulary");
            }
        }

        std::pair<object, std::string> select(const location& where, dialect language, const location& site)
        {
            auto root = external_root(where.document);
            if (root.get("$id")) throw schema_error(root.at("$id"), "reference rebasing with $id is not supported");
            const bool api = root.get("openapi") && root.get("info") &&
                             (root.get("components") || root.get("paths") || root.get("webhooks"));
            if (api && openapi_version(root) != language)
                throw schema_error(root.at("openapi"), "external document uses a different dialect");
            if (!api && root.get("$schema"))
            {
                if (language == dialect::openapi30 ||
                    (language == dialect::json_schema &&
                     root.get("$schema")->as_string() != "https://json-schema.org/draft/2020-12/schema"))
                    throw schema_error(root.at("$schema"), "unsupported schema dialect");
                check_dialect(root, "$schema");
            }
            if (!api && language != dialect::openapi30 && root.get("$vocabulary")) check_vocabulary(root);
            if (where.pointer.empty() && !api)
            {
                auto s = schema_at(external.at(where.document), where, language);
                if (language != dialect::openapi30)
                {
                    s.members.erase("$schema");
                    s.members.erase("$defs");
                }
                return {std::move(s), fs::path(where.document).stem().string()};
            }
            auto index = indexes.find({where.document, language});
            if (index == indexes.end())
            {
                if (api && root.get("components")) root = object(*root.get("components"), root.at("components"), shape::raw);
                const auto key = api ? "schemas" : "$defs";
                std::map<std::string, std::pair<std::string, value>> pointers;
                if ((api || language != dialect::openapi30) && root.get(key))
                {
                    const object definitions(*root.get(key), root.at(key), shape::raw);
                    for (const auto& [name, val] : definitions.members)
                        pointers.emplace(definitions.at(name).pointer, std::pair{name, val});
                }
                index = indexes.emplace(std::pair{where.document, language}, std::move(pointers)).first;
            }
            if (const auto it = index->second.find(where.pointer); it != index->second.end())
                return {schema_at(it->second.second, where, language), it->second.first};
            throw schema_error(site, "unsupported or unresolved reference to " + where.text());
        }
    };
}  // namespace cpp_yyjson_codegen::detail
