#include <charconv>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include "cpp_yyjson.hpp"

#ifdef CPPYYJSON_TEST_PARSER_BYTES
#include "read_probe.hpp"

namespace
{
    struct Requests
    {
        std::size_t count = 0;
        std::size_t bytes = 0;
    };
    Requests requests;
    bool counting = false;

    void account(std::size_t bytes)
    {
        if (!counting) return;
        ++requests.count;
        requests.bytes += bytes;
    }
}  // namespace

extern "C"
{
    void* __real_malloc(std::size_t);
    void* __real_calloc(std::size_t, std::size_t);
    void* __real_realloc(void*, std::size_t);
    void* __real__Znwm(std::size_t);
    void* __real__Znam(std::size_t);

    void* __wrap_malloc(std::size_t n)
    {
        account(n);
        return __real_malloc(n);
    }
    void* __wrap_calloc(std::size_t count, std::size_t n)
    {
        account(count * n);
        return __real_calloc(count, n);
    }
    void* __wrap_realloc(void* p, std::size_t n)
    {
        account(n);
        return __real_realloc(p, n);
    }
    void* __wrap__Znwm(std::size_t n)
    {
        account(n);
        return __real__Znwm(n);
    }
    void* __wrap__Znam(std::size_t n)
    {
        account(n);
        return __real__Znam(n);
    }
}
#endif

namespace
{
    struct Term
    {
        double coefficient;
        std::vector<std::uint32_t> indices;
    };
    using Terms = std::vector<Term>;
    struct Translated
    {
        Terms terms;
    };
    struct Sink
    {
        Terms terms;
    };
    struct DocumentInt
    {
        int value;
    };
    template <typename T>
    struct Response
    {
        T values;
        int id;
    };
    struct Partial
    {
        int id;
    };
    struct Matrix
    {
        std::vector<std::vector<std::uint32_t>> values;
        int id;
    };
    struct Local
    {
        DocumentInt id;
    };
}  // namespace

template <>
inline constexpr auto yyjson::annotations<Term> = yyjson::annotate(
    yyjson::as_array, yyjson::field("indices", yyjson::extra_items, yyjson::items(yyjson::maximum(4294967294u))));
template <>
inline constexpr auto yyjson::annotations<Matrix> =
    yyjson::annotate(yyjson::field("values", yyjson::items(yyjson::items(yyjson::maximum(4294967294u)))));
template <>
struct yyjson::caster<Translated>
{
    static Translated from_json(Terms rows) { return {std::move(rows)}; }
};
template <>
struct yyjson::caster<DocumentInt>
{
    static DocumentInt from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<int>()}; }
};
template <>
struct yyjson::array_sink<Sink>
{
    using value_type = Term;
    static void append(Sink& out, Term row) { out.terms.push_back(std::move(row)); }
};

namespace
{
    void require(bool ok)
    {
        if (!ok) throw std::runtime_error("unexpected read result or diagnostic");
    }

    std::size_t peak_rss_kib()
    {
        std::ifstream status("/proc/self/status");
        std::string line;
        while (std::getline(status, line))
            if (line.starts_with("VmHWM:")) return std::stoull(line.substr(6));
        throw std::runtime_error("cannot read VmHWM from /proc/self/status");
    }

    template <typename T, typename Check>
    void measure(std::string_view input, const std::string& path, Check check)
    {
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        read_probe::parses = {};
        counting = true;
        const auto finish = [] { counting = false; };
#else
        using Clock = std::chrono::steady_clock;
        Clock::time_point end;
        const auto finish = [&] { end = Clock::now(); };
        const auto start = Clock::now();
#endif
        try
        {
            const auto result = yyjson::read<T>(input);
            finish();
            require(path.empty() && check(result));
        }
        catch (const yyjson::bad_cast& e)
        {
            finish();
            require(!path.empty() && e.kind() == yyjson::error_kind::keyword && e.keyword() == "maximum" &&
                    e.path() == path && e.position() && e.position()->pos == input.find("4294967295"));
        }
        std::printf("input_bytes=%zu max_rss_KiB=%zu ", input.size(), peak_rss_kib());
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        const auto& p = read_probe::parses;
        std::printf(
            "initial_dom=%d attempts=%zu requested_bytes=%zu documents=%zu largest_dom_bytes=%zu "
            "failed_offsets=%zu allocations=%zu allocation_bytes=%zu\n",
            int(yyjson::reader::detail::direct_reader::reads_documents<T>), p.attempts, p.requested, p.documents,
            p.largest, p.failed_offsets, requests.count, requests.bytes);
#else
        std::printf("read_ns=%lld\n",
                    static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()));
#endif
    }

    void run(std::string_view name, std::size_t n, std::string_view failure)
    {
        const bool sparse = name == "sparse" || name == "translated" || name == "sink";
        const bool dense = name == "dense" || name == "nested";
        const auto bad = failure == "first" ? 0 : failure == "middle" ? n / 2 : failure == "last" ? n - 1 : n;
        if (failure != "valid" && (bad == n || !(sparse || name == "nested")))
            throw std::invalid_argument("invalid failure position for this case");
        if (!sparse && !dense && name != "partial" && name != "local" && name != "spins" && name != "caster" &&
            name != "variant")
            throw std::invalid_argument("unknown case");
        std::string input = R"({"values":[)";
        input.reserve(40 + n * (dense ? 202 : sparse ? 10 : 3));
        for (std::size_t i = 0; i < n; ++i)
        {
            if (i) input += ',';
            if (sparse)
                input += i == bad ? "[1.5,0,4294967295]" : "[1.5,0,1]";
            else if (dense)
            {
                input += '[';
                for (int j = 0; j < 99; ++j) input += "0,";
                input += i == bad ? "4294967295]" : "1]";
            }
            else
                input += i % 2 ? "-1" : "1";
        }
        input += R"(],"id":7})";
        const std::string path = bad == n ? "" : "/values/" + std::to_string(bad) + (dense ? "/99" : "/2");
        const auto terms = [n](const Terms& rows) {
            return rows.size() == n && rows.back().indices.size() == 2 && rows.back().indices.back() == 1;
        };
        const auto matrix = [n](const auto& result) {
            return result.id == 7 && result.values.size() == n && result.values.back().size() == 100 &&
                   result.values.back().back() == 1;
        };
        if (name == "partial")
            measure<Partial>(input, path, [](const auto& r) { return r.id == 7; });
        else if (name == "local")
            measure<Local>(input, path, [](const auto& r) { return r.id.value == 7; });
        else if (name == "spins")
            measure<Response<std::vector<std::int8_t>>>(input, path, [n](const auto& r) {
                return r.id == 7 && r.values.size() == n && r.values.back() == (n % 2 ? 1 : -1);
            });
        else if (name == "caster")
            measure<Response<std::vector<DocumentInt>>>(input, path, [n](const auto& r) {
                return r.values.size() == n && r.values.back().value == (n % 2 ? 1 : -1);
            });
        else if (name == "variant")
            measure<Response<std::vector<std::variant<int, std::string>>>>(input, path, [n](const auto& r) {
                return r.values.size() == n && std::get<int>(r.values.back()) == (n % 2 ? 1 : -1);
            });
        else if (name == "sparse")
            measure<Response<Terms>>(input, path, [&](const auto& r) { return terms(r.values); });
        else if (name == "translated")
            measure<Response<Translated>>(input, path, [&](const auto& r) { return terms(r.values.terms); });
        else if (name == "sink")
            measure<Response<Sink>>(input, path, [&](const auto& r) { return terms(r.values.terms); });
        else if (name == "dense")
            measure<Response<decltype(Matrix::values)>>(input, path, matrix);
        else
            measure<Matrix>(input, path, matrix);
    }
}  // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc < 3 || argc > 4) throw std::invalid_argument("usage: CASE COUNT [valid|first|middle|last]");
        const std::string_view count(argv[2]);
        std::size_t n = 0;
        const auto end = count.data() + count.size();
        const auto result = std::from_chars(count.data(), end, n);
        if (result.ec != std::errc{} || result.ptr != end || !n || n > (std::string().max_size() - 40) / 202)
            throw std::invalid_argument("invalid count");
#ifdef CPPYYJSON_TEST_PARSER_BYTES
        counting = true;
        (void)yyjson::read("[0]");
        counting = false;
        if (read_probe::parses.largest != 3 || !requests.count) throw std::runtime_error("linker probes inactive");
        requests = {};
#endif
        run(argv[1], n, argc == 4 ? argv[3] : "valid");
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
