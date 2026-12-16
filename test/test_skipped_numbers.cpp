#include "test_common.hpp"

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
namespace
{
    struct Projection
    {
        int id = 0;
    };

    template <bool Find>
    struct ViewProjection
    {
        int id = 0;
    };

    template <typename F>
    std::string outcome(F&& read)
    {
        try
        {
            return std::format("value {}", read().id);
        }
        catch (const yyjson::read_error& e)
        {
            return std::format("read_error {} {}", e.code(), e.what());
        }
        catch (const yyjson::bad_cast& e)
        {
            const auto p = e.position();
            return std::format("bad_cast {} {} {}", static_cast<int>(e.kind()), e.path(),
                               p ? std::format("{}:{}:{}", p->pos, p->line, p->column) : "no position");
        }
    }

    template <typename T>
    void compare(std::string_view json, yyjson::ReadFlag flag)
    {
        EXPECT_EQ(outcome([&] { return yyjson::read<T>(json, flag); }),
                  outcome([&] { return yyjson::detail::cast_text<T>(json, flag); }));
    }
}  // namespace

template <bool Find>
struct yyjson::caster<ViewProjection<Find>>
{
    static ViewProjection<Find> from_json(yyjson::json_view v)
    {
        const auto obj = *v.as_object();
        if constexpr (Find)
        {
            if (const auto i = obj.find("id"); i != obj.end())
                return {i->second.cast<int>()};
        }
        else
        {
            for (const auto& [key, val] : obj)
                if (key == "id") return {val.cast<int>()};
        }
        return {};
    }
};

TEST(Differential, SkippedNumbers)
{
    using enum yyjson::ReadFlag;
    const std::vector<std::string> tokens{"0",
                                          "-0",
                                          "7",
                                          "-123456",
                                          "0.0e+0",
                                          "01",
                                          "-01",
                                          "-00.5",
                                          "-.",
                                          "-1.",
                                          "1.2.3",
                                          "-",
                                          "1.",
                                          ".5",
                                          "1e",
                                          "1e+",
                                          "1e999",
                                          "-1e999",
                                          "1e308",
                                          "123456789.12345678",
                                          "-0.123456789",
                                          "1e-999",
                                          "0e100000",
                                          "18446744073709551615",
                                          "18446744073709551616",
                                          "-9223372036854775808",
                                          "-9223372036854775809",
                                          "123456789012345678",
                                          "123456789012345678.0",
                                          "0." + std::string(500, '1'),
                                          std::string(308, '9'),
                                          std::string(309, '9'),
                                          std::string(500, '9'),
                                          "inf",
                                          "-Infinity",
                                          "NaN"};
    for (const auto flag : {NoFlag, AllowInfAndNan, BignumAsRaw, NumberAsRaw, AllowExtNumber})
        for (const auto& token : tokens)
            for (const auto& json :
                 {R"({"ignored":)" + token + "}", R"({"ignored":)" + token + R"(,"id":7})",
                  R"({"ignored":[{"n":)" + token + R"(}],"id":7})", R"({"id":"wrong","ignored":)" + token + "}"})
            {
                SCOPED_TRACE(std::format("{} {}", static_cast<unsigned>(flag), json));
                compare<Projection>(json, flag);
                compare<ViewProjection<false>>(json, flag);
                compare<ViewProjection<true>>(json, flag);
            }
}

TEST(Differential, SkippedNumberAtBufferEnd)
{
    for (const auto token : {"0", "-0", "12345678", "123456789", "1234567890", "0.5", "-0.12345678",
                             "123456789.12345678", "0.123456789", "1e308"})
        for (int spaces = 0; spaces <= 9; ++spaces)
        {
            const auto json = std::string(R"({"ignored":)") + token + std::string(spaces, ' ') + "}";
            auto bytes = std::make_unique_for_overwrite<char[]>(json.size());
            std::memcpy(bytes.get(), json.data(), json.size());
            const auto result = read_root_directly({bytes.get(), json.size()}, yyjson::ReadFlag::NoFlag, [](auto& r) {
                return std::to_string(r.template read_root<Projection>().id);
            });
            EXPECT_EQ(result, "0") << json;
        }
}

TEST(Differential, SkippedNumberArrayPrefix)
{
    using enum yyjson::ReadFlag;
    for (const auto flag : {NoFlag, AllowInfAndNan, BignumAsRaw, NumberAsRaw, AllowExtNumber, AllowComments,
                            AllowTrailingCommas, AllowExtWhitespace, Json5})
        for (const auto tail : {"0,1", " 12", "/*comment*/2", "-0", "00,2", "0.5,01", "1.2.3", "123456789",
                                "18446744073709551616", "1e999", "NaN", "1,", ",2", ".", "1e+", "[1,2]",
                                "0.,2", "1.,2", "0.123456789,2"})
            for (const auto id : {"7", "\"wrong\""})
            {
                const auto array = std::format("[123456,0,1,12345678,1.23456789,{},12345678,0,12345678,0]", tail);
                const auto json = std::format(R"({{"id":{},"ignored":{}}})", id, array);
                SCOPED_TRACE(std::format("{} {}", static_cast<unsigned>(flag), json));
                compare<Projection>(json, flag);
                compare<ViewProjection<false>>(json, flag);
                compare<ViewProjection<true>>(json, flag);
                const auto lookup = std::format(R"({{"ignored":{},"id":{}}})", array, id);
                compare<Projection>(lookup, flag);
                compare<ViewProjection<false>>(lookup, flag);
                compare<ViewProjection<true>>(lookup, flag);
            }
    for (const auto token : {"-0", "-12345678.12345678", "-01", "--1", "- 1", "-", "-1.", "-.1", "1e", "-1E+99",
                             "-1e999", "\f1", "[1,-2]", "[3e1,\x01]"})
    {
        const auto json = std::format(R"({{"ignored":[0,1,9,123456,-2, {},-12345678.12345678,0],"id":7}})", token);
        SCOPED_TRACE(json);
        compare<Projection>(json, NoFlag);
    }
    const std::string full = R"({"ignored":[0,1,9,123456,-0, -12345678.12345678,0]})";
    for (std::size_t n = 1; n <= full.size(); ++n)
    {
        auto bytes = std::make_unique_for_overwrite<char[]>(n);
        std::memcpy(bytes.get(), full.data(), n);
        compare<Projection>({bytes.get(), n}, NoFlag);
    }
    for (const auto prefix : {"", "0,1,9,-", "0,1,123456,\n  -"})
        for (int spaces = 0; spaces < 32; ++spaces)
        {
            const auto json =
                std::format(R"({{"ignored":[{}12345678.12345678,0]{} }})", prefix, std::string(spaces, ' '));
            auto bytes = std::make_unique_for_overwrite<char[]>(json.size());
            std::memcpy(bytes.get(), json.data(), json.size());
            const auto result = read_root_directly({bytes.get(), json.size()}, NoFlag, [](auto& r) {
                return std::to_string(r.template read_root<Projection>().id);
            });
            EXPECT_EQ(result, "0") << json;
        }
}
#endif
