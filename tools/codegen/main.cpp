#include <fstream>
#include <iostream>
#include <iterator>
#include "codegen.hpp"
#include "output.hpp"

namespace
{
    constexpr std::string_view usage =
        "Usage: cpp-yyjson-codegen <schema.json|-> [options]\n"
        "  --input=json-schema|openapi  Select the JSON input format (default: json-schema)\n"
        "  --model=read|write       Select the model (default: read)\n"
        "  --map=std::map|std::unordered_map|std::flat_map\n"
        "                           Select the dictionary container (default: std::map)\n"
        "  --namespace <ns>         Set the C++ namespace\n"
        "  --root-name <name>       Set the root type name\n"
        "  --cpp26                  Use C++26 annotations on declarations\n"
        "  --formats=assertion      Check built-in string formats when reading and validating\n"
        "  --no-pattern             Drop pattern; the program needs no regular expression matcher\n"
        "  --resource URI FILE      Register a local draft-07 resource (repeatable)\n"
        "  --warnings-as-errors[=class,...]\n"
        "                           Fail generation on the selected warnings\n"
        "  -o, --output <header>    Write a file instead of standard output\n"
        "  --depfile <path>         Write the header's input dependencies (requires -o)\n"
        "  --cmake-stamp <path>     Target of a CMake stamp dependency rule (requires --depfile)\n";

    int fail(std::string_view message)
    {
        std::cerr << "cpp-yyjson-codegen: " << message << '\n';
        return 2;
    }
}  // namespace

int main(int argc, char** argv)
{
    cpp_yyjson_codegen::options opts;
    std::string input, output, depfile, stamp;
    bool promote_all = false;
    std::set<std::string_view> promoted;
    for (int i = 1; i < argc; ++i)
    {
        const auto arg = std::string_view(argv[i]);
        if (arg == "--help" || arg == "-h")
        {
            std::cout << usage;
            return 0;
        }
        if (arg == "--cmake-stamp")
        {
            if (++i == argc || !*argv[i]) return fail("--cmake-stamp needs a value");
            stamp = argv[i];
        }
        else if (arg == "--resource")
        {
            if (argc - i <= 2 || !*argv[i + 1] || !*argv[i + 2]) return fail("--resource needs URI and FILE");
            opts.resources.emplace_back(argv[i + 1], argv[i + 2]);
            i += 2;
        }
        else if (arg == "--namespace" || arg == "--root-name" || arg == "-o" || arg == "--output" || arg == "--depfile")
        {
            if (++i == argc || !*argv[i]) return fail(std::string(arg) + " needs a value");
            (arg == "--namespace"   ? opts.ns
             : arg == "--root-name" ? opts.root
             : arg == "--depfile"   ? depfile
                                    : output) = argv[i];
        }
        else if (arg == "--input=openapi" || arg == "--input=json-schema")
            opts.openapi = arg == "--input=openapi";
        else if (arg == "--model=read" || arg == "--model=write")
            opts.writing = arg == "--model=write";
        else if (arg == "--map=std::map")
            opts.map = cpp_yyjson_codegen::map_container::map;
        else if (arg == "--map=std::unordered_map")
            opts.map = cpp_yyjson_codegen::map_container::unordered_map;
        else if (arg == "--map=std::flat_map")
            opts.map = cpp_yyjson_codegen::map_container::flat_map;
        else if (arg == "--cpp26")
            opts.cpp26 = true;
        else if (arg == "--formats=assertion")
            opts.assert_formats = true;
        else if (arg == "--no-pattern")
            opts.no_pattern = true;
        else if (arg == "--warnings-as-errors")
            promote_all = true;
        else if (arg.starts_with("--warnings-as-errors="))
        {
            auto list = arg.substr(std::string_view("--warnings-as-errors=").size());
            for (;;)
            {
                const auto sep = list.find(',');
                const auto name = list.substr(0, sep);
                if (name != "metadata-loss" && name != "schema-quality" && name != "accepts-invalid" &&
                    name != "rejects-valid" && name != "output-unchecked" && name != "unknown-keyword")
                    return fail("unknown warning class: " + std::string(name));
                promoted.insert(name);
                if (sep == list.npos) break;
                list.remove_prefix(sep + 1);
            }
        }
        else if (arg.starts_with('-') && arg != "-")
            return fail("unknown option " + std::string(arg));
        else if (input.empty())
            input = arg;
        else
            return fail("more than one schema is given");
    }
    if (input.empty()) return fail(usage);
    if (!depfile.empty() && output.empty()) return fail("--depfile needs -o");
    if (!stamp.empty() && depfile.empty()) return fail("--cmake-stamp needs --depfile");
    if (opts.openapi && !opts.root.empty()) return fail("--root-name cannot be used with --input=openapi");
    std::ifstream file;
    if (input != "-")
    {
        file.open(input, std::ios::binary);
        if (!file) return fail("cannot open " + input);
    }
    auto& in = input == "-" ? std::cin : file;
    const std::string text(std::istreambuf_iterator<char>(in), {});
    if (in.bad()) return fail("cannot read " + input);
    const auto source = input == "-" ? "<stdin>" : input;
    try
    {
        const auto doc = yyjson::read(text, yyjson::ReadFlag::NumberAsRaw);
        using namespace cpp_yyjson_codegen::detail;
        documents sources(input);
        const auto r = generator(opts, sources).run(doc);
        bool failed = false;
        for (const auto& w : r.warnings)
        {
            const auto error = promote_all || promoted.contains(w.category);
            std::cerr << w.path.text() << (error ? ": error [" : ": warning [") << w.category << "] [" << w.operation
                      << "]: " << w.message << '\n';
            failed |= error;
        }
        if (failed) return 1;
        if (output.empty())
        {
            if (!(std::cout << r.header << std::flush)) return fail("cannot write standard output");
        }
        else
        {
            const auto same_file = [](const fs::path& a, const fs::path& b) {
                return !a.empty() && !b.empty() &&
                       (fs::weakly_canonical(fs::absolute(a)) == fs::weakly_canonical(fs::absolute(b)) ||
                        (fs::exists(a) && fs::exists(b) && fs::equivalent(a, b)));
            };
            if (same_file(output, depfile)) return fail("header and depfile must be different files");
            if (same_file(stamp, output) || same_file(stamp, depfile)) return fail("stamp must be a separate file");
            for (const auto& dependency : sources.dependencies())
            {
                if (same_file(output, dependency) || same_file(depfile, dependency) || same_file(stamp, dependency))
                    return fail("output would replace an input schema");
            }
            pending_file header(output);
            header.write(r.header);
            if (!depfile.empty())
            {
                pending_file deps(depfile);
                deps.write(dependency_rule(stamp.empty() ? output : stamp, sources.dependencies(), !stamp.empty()));
                deps.publish();
            }
            header.publish();
        }
    }
    catch (const cpp_yyjson_codegen::schema_error& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
    catch (const yyjson::read_error& e)
    {
        std::cerr << source << ": " << e.what() << '\n';
        if (opts.openapi)
            std::cerr << "OpenAPI input must be JSON. Convert YAML to JSON with a YAML 1.2 parser first "
                         "(see https://yosh-matsuda.github.io/cpp-yyjson/schema-input/#yaml-input).\n";
        return 1;
    }
    catch (const std::runtime_error& e)
    {
        return fail(e.what());
    }
}
