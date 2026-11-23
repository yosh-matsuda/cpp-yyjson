#pragma once

#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <stdexcept>

namespace cpp_yyjson_codegen::detail
{
    inline std::string depfile_path(const std::filesystem::path& path, bool cmake)
    {
        std::string out;
        for (const char c : std::filesystem::absolute(path).generic_string())
        {
            if (cmake && (c == '#' || c == '$'))
                throw std::runtime_error("CMake cannot track '#' or '$' in a depfile path: " + path.string());
            if (c == '\n' || c == '\r' || c == '\t' || c == '\\')
                throw std::runtime_error("unsupported character in depfile path: " + path.string());
            if (c == ' ' || c == '#') out += '\\';
            if (c == '$') out += '$';
            out += c;
        }
        return out;
    }

    inline std::string dependency_rule(const std::filesystem::path& output,
                                       const std::set<std::filesystem::path>& files, bool cmake)
    {
        auto rule = depfile_path(output, cmake) + ":";
        for (const auto& file : files) rule += " " + depfile_path(file, cmake);
        return rule + "\n";
    }

    class pending_file
    {
        std::filesystem::path destination, directory, staged;

    public:
        explicit pending_file(std::filesystem::path dest) : destination(std::move(dest))
        {
            if (std::filesystem::exists(destination) && !std::filesystem::is_regular_file(destination))
                throw std::runtime_error("not a regular output file: " + destination.string());
            std::random_device random;
            do
            {
                directory = destination.parent_path() / (".cpp-yyjson-codegen-" + std::to_string(random()));
                staged = directory / "output";
            } while (!std::filesystem::create_directory(directory));
        }
        pending_file(const pending_file&) = delete;
        pending_file& operator=(const pending_file&) = delete;
        ~pending_file()
        {
            std::error_code ec;
            std::filesystem::remove(staged, ec);
            std::filesystem::remove(directory, ec);
        }
        void write(const std::string& data) const
        {
            std::ofstream out(staged, std::ios::binary);
            out << data;
            out.close();
            if (!out) throw std::runtime_error("cannot write " + destination.string());
        }
        void publish() const { std::filesystem::rename(staged, destination); }
    };
}  // namespace cpp_yyjson_codegen::detail
