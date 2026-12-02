#include "test_common.hpp"

// NOLINTBEGIN

#if YYJSON_VERSION_HEX >= 0x000C00
TEST(DirectReader, PowersOfFive)
{
    // the table of the reader, computed again as its comment describes
    using yyjson::reader::detail::pow5_128_max;
    using yyjson::reader::detail::pow5_128_min;
    constexpr int words = 28;  // 2^1728, which divided by 5^342 leaves more than the bits needed
    using big = std::array<std::uint64_t, words>;
    const auto bit_length = [](const big& a, int used) {
        for (int i = used - 1; i >= 0; --i)
        {
            if (a[static_cast<std::size_t>(i)] != 0)
                return i * 64 + 64 - std::countl_zero(a[static_cast<std::size_t>(i)]);
        }
        return 0;
    };
    // the 64 bits from bit `pos`, which may be negative
    const auto bits_at = [](const big& a, int pos) {
        const auto word = [&](int i) { return i >= 0 && i < words ? a[static_cast<std::size_t>(i)] : 0; };
        const int i = pos >= 0 ? pos / 64 : -((-pos + 63) / 64);
        const int b = pos - i * 64;
        return word(i) >> b | (b != 0 ? word(i + 1) << (64 - b) : 0);
    };
    const auto mul5 = [](big& a, int& used) {
        auto carry = std::uint64_t{0};
        for (int i = 0; i < used; ++i)
        {
            auto& w = a[static_cast<std::size_t>(i)];
            const auto lo = (w & 0xFFFFFFFFu) * 5 + carry;
            const auto hi = (w >> 32) * 5 + (lo >> 32);
            w = (hi << 32) | (lo & 0xFFFFFFFFu);
            carry = hi >> 32;
        }
        if (carry != 0) a[static_cast<std::size_t>(used++)] = carry;
    };
    const auto div5 = [](big& a, int& used) {
        auto rem = std::uint64_t{0};
        for (int i = used - 1; i >= 0; --i)
        {
            auto& w = a[static_cast<std::size_t>(i)];
            const auto hi = (rem << 32) | (w >> 32);
            const auto lo = ((hi % 5) << 32) | (w & 0xFFFFFFFFu);
            w = ((hi / 5) << 32) | (lo / 5);
            rem = lo % 5;
        }
        if (a[static_cast<std::size_t>(used - 1)] == 0) --used;
    };
    auto table = std::vector<std::uint64_t>(2 * (pow5_128_max - pow5_128_min + 1));
    const auto store = [&](int q, std::uint64_t hi, std::uint64_t lo) {
        table[static_cast<std::size_t>(2 * (q - pow5_128_min))] = hi;
        table[static_cast<std::size_t>(2 * (q - pow5_128_min) + 1)] = lo;
    };
    auto p = big();
    p[0] = 1;
    auto p_used = 1;
    for (int q = 0; q <= pow5_128_max; ++q, mul5(p, p_used))
    {
        const int top = bit_length(p, p_used) - 128;
        store(q, bits_at(p, top + 64), bits_at(p, top));
    }
    // floor(2^b / 5^n) + 1 with b = z + 127 for n <= 27 and b = 2z + 128 beyond, where z is the bit
    // length of 5^n, truncated to 128 bits: floor(2^b / 5^n) is the quotient of 2^1728 shifted right
    constexpr int k = (words - 1) * 64;
    auto f = big();
    f[words - 1] = 1;
    auto f_used = words;
    p = big();
    p[0] = 1;
    p_used = 1;
    for (int n = 1; n <= -pow5_128_min; ++n)
    {
        div5(f, f_used);
        mul5(p, p_used);
        const int z = bit_length(p, p_used);
        const int low = k - (n <= 27 ? z + 127 : 2 * z + 128);  // the lowest bit of the quotient
        const int top = bit_length(f, f_used) - 128;            // the lowest bit kept of it
        auto hi = bits_at(f, top + 64);
        auto lo = bits_at(f, top);
        // adding 1 changes the kept bits only if all the bits below them are ones
        auto carry = true;
        for (int i = low; carry && i < top; i += 64)
        {
            const int n_bits = std::min(64, top - i);
            const auto mask = n_bits == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << n_bits) - 1;
            carry = (bits_at(f, i) & mask) == mask;
        }
        if (carry && ++lo == 0 && ++hi == 0) hi = std::uint64_t{1} << 63;  // 2^128 truncated
        store(-n, hi, lo);
    }
    EXPECT_TRUE(std::ranges::equal(table, yyjson::reader::detail::pow5_128_table));
}
#endif

namespace
{
    // whether every real of a JSON array can be converted to I; converting one out of range is undefined
    template <std::integral I>
    bool reals_fit(const std::string& json)
    {
        try
        {
            const auto upper = std::ldexp(1.0, std::numeric_limits<I>::digits);
            const auto lower = std::is_signed_v<I> ? -upper : -1.0;
            return std::ranges::all_of(*yyjson::read(json).as_array(), [&](const auto& v) {
                if (!v.is_real()) return true;
                const auto x = *v.as_real();
                return x > lower && x < upper;
            });
        }
        catch (const yyjson::read_error&)
        {
            return true;
        }
    }
}  // namespace

TEST(DirectReader, Numbers)
{
    using namespace yyjson;

    const auto numbers = std::vector<std::string>{
        "0", "-0", "1", "-1", "9", "10", "01", "-01", "00", "1.", "1e", "1e+", "-", ".5", "+1", "1.5", "-1.5", "0.0",
        "-0.0", "1.5e3", "1.5E-3", "1e400", "-1e400", "1e-400", "4.9e-324", "2.2250738585072014e-308",
        "1.7976931348623157e308", "0.1", "0.30000000000000004", "9007199254740993", "9007199254740993.0",
        "1.00000000000000011102230246251565404236316680908203125", "123456789012345678901234567890",
        "2147483647", "2147483648", "-2147483648", "-2147483649", "4294967295", "4294967296",
        "9223372036854775807", "9223372036854775808", "-9223372036854775808", "-9223372036854775809",
        "18446744073709551615", "18446744073709551616", "-18446744073709551616", "true", "null", "\"1\"", "1.5.3",
        "1.5-2", "1..5", "0.5.", "-.5", "1.2345678901234567", "12345678.12345678901", "0.0000000000000001"};
    for (const auto& number : numbers)
    {
        // as the last value, and followed by enough characters for the vector loads of the reader
        const auto padding = std::string(40, ' ');
        for (const auto& json : {"[" + number + "]", "[" + number + padding + ",1" + padding + "]"})
        {
            expect_direct_read<std::vector<double>>(json);
            expect_direct_read<std::vector<float>>(json);
            if (reals_fit<std::int64_t>(json)) expect_direct_read<std::vector<std::int64_t>>(json);
            if (reals_fit<std::uint64_t>(json)) expect_direct_read<std::vector<std::uint64_t>>(json);
            if (reals_fit<int>(json)) expect_direct_read<std::vector<int>>(json);
            if (reals_fit<std::int8_t>(json)) expect_direct_read<std::vector<std::int8_t>>(json);
            expect_direct_read<std::vector<bool>>(json);
            expect_direct_read<std::vector<std::optional<double>>>(json);
        }
    }

    using numbers_tuple = std::tuple<double, std::uint32_t, bool>;
    for (const auto* json : {"[1.25e-2,4294967295,true]", "[-0.0,0,false]", "[1,4294967296,true]", "[1.0x,2,true]",
                             "[1,2.5,false]", "[1,2]", "[1,2,true,4]"})
        expect_direct_read<numbers_tuple>(json);

    // every length of the integer part and of the fraction around the bounds of the short form of reals
    for (auto n1 = 1; n1 <= 10; ++n1)
    {
        for (auto n2 = 0; n2 <= 20; ++n2)
        {
            for (const auto* sign : {"", "-"})
            {
                for (const auto* suffix : {"", "e5", "E-2", "x", ".7"})
                {
                    auto number = std::string(sign);
                    for (auto i = 0; i < n1; ++i) number += static_cast<char>('1' + (i * 7 + n2) % 9);
                    if (n2 > 0) number += '.';
                    for (auto i = 0; i < n2; ++i) number += static_cast<char>('0' + (i * 3 + n1) % 10);
                    number += suffix;
                    const auto padded = "[" + number + "," + std::string(40, ' ') + "1]";
                    const auto direct = expect_direct_read<std::vector<double>>(padded);
                    if (*suffix != 'x' && *suffix != '.')
                    {
                        EXPECT_TRUE(direct) << padded;
                    }
                    expect_direct_read<std::vector<double>>("[" + number + "]");
                    expect_direct_read<std::vector<std::array<double, 2>>>("[[" + number + "," + number + "]," +
                                                                           std::string(40, ' ') + "[1,2]]");
                }
            }
        }
    }
    // integers of every length as elements of an array, which read one or two digits apart from longer ones, followed
    // by each character that ends or continues them
    for (auto n = 1; n <= 21; ++n)
    {
        for (const auto* sign : {"", "-"})
        {
            for (const auto* next : {",", "]", " ,", "x,", ".,", ".5,", "e1,", "0,"})
            {
                auto number = std::string(sign);
                for (auto i = 0; i < n; ++i) number += static_cast<char>('1' + (i * 5 + n) % 9);
                for (const auto& json : {"[" + number + next + "1," + std::string(40, ' ') + "2]",
                                         "[" + number + next + "1]"})
                {
                    expect_direct_read<std::vector<double>>(json);
                    if (reals_fit<std::int64_t>(json))
                    {
                        expect_direct_read<std::vector<std::int64_t>>(json);
                        expect_direct_read<std::array<std::int64_t, 3>>(json);
                    }
                    if (reals_fit<std::uint64_t>(json)) expect_direct_read<std::vector<std::uint64_t>>(json);
                    if (reals_fit<std::int8_t>(json)) expect_direct_read<std::vector<std::int8_t>>(json);
                }
            }
        }
    }
    // an exponent beyond the range of doubles that leading zeros of the fraction bring back into it, or not
    for (const auto zeros : {100, 99990, 100000, 999990})
    {
        for (const auto* exponent : {"e100", "e99990", "e100000", "e1000000", "e1000300", "e-1000000"})
        {
            const auto json = "[0." + std::string(static_cast<std::size_t>(zeros), '0') + "1" + exponent + "]";
            expect_direct_read<std::vector<double>>(json);
            expect_direct_read<KeyLengths>(R"({"a":1,"x":)" + json + "}");
        }
    }
}

TEST(DirectReader, FloatsNearHalfway)
{
    // a `float` is the double nearest to the number rounded to `float`, also for numbers of many digits that lie
    // next to the point halfway between two floats, where rounding the number directly may differ
    auto texts = std::vector<std::string>{};
    for (auto f = 1e-3F; f < 1e8F; f *= 1.0013F)
    {
        const auto half = (static_cast<double>(f) + static_cast<double>(std::nextafter(f, 2 * f))) / 2;
        char buffer[64];
        const auto integer_digits = std::snprintf(buffer, sizeof(buffer), "%.0f", std::floor(half));
        std::snprintf(buffer, sizeof(buffer), "%.*f", std::min(16, 19 - integer_digits), half);
        auto text = std::string(buffer);
        for (const auto delta : {0, 1, -1})
        {
            auto t = text;
            auto& last = t.back();
            if (last + delta >= '0' && last + delta <= '9') last = static_cast<char>(last + delta);
            texts.push_back(t);
            texts.push_back("-" + t);
        }
    }
    auto json = std::string("[");
    for (const auto& t : texts) json += t + ",";
    json.back() = ']';
    expect_direct_read<std::vector<float>>(json + std::string(40, ' '));
    const auto floats = yyjson::read<std::vector<float>>(json + std::string(40, ' '));
    ASSERT_EQ(floats.size(), texts.size());
    for (std::size_t i = 0; i < texts.size(); ++i)
    {
        EXPECT_EQ(floats[i], static_cast<float>(std::strtod(texts[i].c_str(), nullptr))) << texts[i];
    }
}

TEST(DirectReader, Strings)
{
    using namespace yyjson;

    // every kind of escape and of invalid text, at every position of a vector load
    auto pieces = std::vector<std::string>{
        "a", "\\\"", "\\\\", "\\/", "\\b", "\\f", "\\n", "\\r", "\\t", "\\u0041", "\\u00e9", "\\u20AC",
        "\\ud83d\\ude00", "\\ud83d", "\\ude00", "\\uD800\\u0041", "\\u0000", "\\uZZZZ", "\\x", "\\", "\xc3\xa9",
        "\xe3\x81\x82", "\xf0\x9f\x98\x80", "\xc3", "\xff", "\xed\xa0\x80", "\x01", "\x1f", "\x7f", "\t",
        "\\u\"", "\\u00\"1", "\\\x01", "\\\xc3\xa9", "\\u3042\\u3044\\u3046\\u3048\\u304a\\u304b\\u304d\\u304f"};
    // a quote after a run of backslashes ends the string when the run is even, across the end of a vector as well
    for (const auto run : {1, 2, 3, 4, 15, 16, 17, 31, 32, 33, 63, 64})
    {
        pieces.push_back(std::string(static_cast<std::size_t>(run), '\\') + "\"");
        pieces.push_back(std::string(static_cast<std::size_t>(run), '\\') + "\\u0041");
    }
    for (const auto& piece : pieces)
    {
        for (auto before = std::size_t{0}; before < 40; ++before)
        {
            const auto text = std::string(before, 'x') + piece + std::string(before % 7, 'y');
            const auto arr = "[\"" + text + "\",\"" + text + "z\"" + std::string(before % 5 * 10, ' ') + "]";
            const auto obj = "{\"" + text + "\":\"v\",\"k\":\"" + text + "\"}";
            for (const auto flag : {ReadFlag::NoFlag, ReadFlag::AllowInvalidUnicode})
            {
                expect_direct_read<std::vector<std::string>>(arr, flag);
                expect_direct_read<std::map<std::string, std::string>>(obj, flag);
            }
        }
    }
    EXPECT_TRUE((expect_direct_read<std::vector<std::string>>(
        R"(["a\"b\\c\/\b\f\n\r\t\u0041\u00e9\u20ac\ud83d\ude00"])")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::string>>(R"(["", "a", ""])")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::string>>("[\"" + std::string(1000, 'z') + "\"]")));
    EXPECT_TRUE((expect_direct_read<std::map<std::string, int>>(R"({"a\nb":1,"\u0041":2,"a":3,"a":4})")));
    // text of every length between escapes, and a backslash before every character
    for (auto gap = std::size_t{0}; gap <= 70; ++gap)
    {
        EXPECT_TRUE((expect_direct_read<std::vector<std::string>>(
            "[\"\\n" + std::string(gap, 'x') + "\\t" + std::string(gap, 'y') + "\\u00e9" + std::string(gap, 'z') +
            "\"]")));
    }
    for (auto c = 0; c < 256; ++c)
    {
        expect_direct_read<std::vector<std::string>>("[\"" + std::string(40, 'x') + "\\" +
                                                     std::string(1, static_cast<char>(c)) + "1234\"]");
    }
    expect_direct_read<std::vector<std::string>>("[\"a\xff\"]");
    expect_direct_read<std::vector<std::string>>("[\"a\xff\"]", ReadFlag::AllowInvalidUnicode);

    // the escapes of a value that a struct skips are checked as well
    for (const auto& piece : pieces)
    {
        for (const auto& json : {R"({"a":1,"x":")" + piece + R"("})", R"({"a":1,"x":{")" + piece + R"(":1}})",
                                 R"({"a":1,"x":[1,")" + piece + R"("]})"})
        {
            expect_direct_read<KeyLengths>(json);
        }
    }
}

TEST(DirectReader, Structs)
{
    using namespace yyjson;

    for (const auto* json : {
             R"({"i":1,"j":2.5,"k":"s"})", R"({"k":"s","j":2.5,"i":1})", R"({"i":1})", R"({})",
             R"({"x":{"y":[1,{"z":null}],"w":"\"}"},"i":1,"q":[[],{}]})", R"({"\u0069":3,"k":"\u0041"})",
             R"({"i":1,"i":2})", R"( { "i" : 1 , "j" : 2 } )", "{\n  \"i\": 1,\n  \"k\": \"s\"\n}",
             R"({"i":1,"j":2.5,"k":"s","x":0,"i":2})", R"({"i":1,"k":"s","j":2.5})"})
    {
        EXPECT_TRUE((expect_direct_read<ReflectionRecord>(json))) << json;
        EXPECT_TRUE((expect_direct_read<VisitableRecord>(json))) << json;
        EXPECT_TRUE((expect_direct_read<std::vector<ReflectionRecord>>(std::format("[{},{}]", json, json)))) << json;
    }
    for (const auto* json : {R"({"i":"s"})", R"({"i":1.5})", R"({"k":1})", R"({"i":null})", R"({"i":[1]})", R"([1])",
                             R"({"i":1,})", R"({"i" 1})", R"({"i":1}})", R"({i:1})", R"({"i":1)", R"({"i":tru})"})
    {
        expect_direct_read<ReflectionRecord>(json);
        expect_direct_read<VisitableRecord>(json);
    }

    auto many = std::string("{");
    for (auto i = 1; i <= 30; ++i) many += std::format("{}\"f{:02}\":{}", i == 1 ? "" : ",", i, i);
    EXPECT_TRUE((expect_direct_read<ManyFields>(many + "}")));
    EXPECT_TRUE((expect_direct_read<ManyFields>(R"({"f30":1,"f01":2,"f15":3,"f16":4})")));

    // the names that the reader compares with the text in one or two loads, and their neighbours
    for (const auto* key : {"a", "b", "", "bb", "bbb", "fifteen_chars_x", "fifteen_chars_", "fifteen_chars_xy",
                            "sixteen_chars_xx", "sixteen_chars_x", "sixteen_chars_xxx", "seventeen_chars_x",
                            "seventeen_chars_", "seventeen_chars_xy", "fifteen_chars_y",
                            "thirty_one_chars_xxxxxxxxxxxxxx", "thirty_one_chars_xxxxxxxxxxxxx",
                            "thirty_one_chars_xxxxxxxxxxxxxxx", "thirty_one_chars_xxxxxxxxxxxxxy",
                            "thirty_one_charsxxxxxxxxxxxxxxx", "thirty_two_chars_xxxxxxxxxxxxxxx",
                            "thirty_two_chars_xxxxxxxxxxxxxx", "thirty_two_chars_xxxxxxxxxxxxxxxx",
                            "thirty_two_chars_xxxxxxxxxxxxxxy", "\\u0061", "v"})
    {
        // the members before the key make the reader expect the field after them, which it compares the key with
        for (const auto* before : {"", R"("a":1,"bb":2,)",
                                   R"("a":1,"bb":2,"fifteen_chars_x":3,"sixteen_chars_xx":4,"seventeen_chars_x":5,)",
                                   R"("a":1,"bb":2,"fifteen_chars_x":3,"sixteen_chars_xx":4,"seventeen_chars_x":5,)"
                                   R"("thirty_one_chars_xxxxxxxxxxxxxx":6,)"})
        {
            for (const auto* after : {"", R"(,"a":7)", R"(,"bb":8,"fifteen_chars_x":9)",
                                      R"(,"thirty_one_chars_xxxxxxxxxxxxxx":10,"thirty_two_chars_xxxxxxxxxxxxxxx":11)"})
            {
                for (const auto padding : {0, 40})
                {
                    const auto json = std::format(R"({{{}"{}":1{}}}{})", before, key, after,
                                                  std::string(static_cast<std::size_t>(padding), ' '));
                    EXPECT_TRUE((expect_direct_read<KeyLengths>(json) || std::string_view(key) == "v")) << json;
                }
            }
        }
    }

    EXPECT_TRUE((expect_direct_read<X>(R"({"a":1,"b":null,"c":"s"})")));
    EXPECT_TRUE((expect_direct_read<X>(R"({"a":1,"b":2.5})")));
    EXPECT_TRUE((expect_direct_read<Z>(R"({"c":"z","a":1})")));
    EXPECT_TRUE((expect_direct_read<std::vector<Z>>(R"([{"a":1},{"a":2,"b":3}])")));
    EXPECT_TRUE(
        (expect_direct_read<NullableField>(R"({"optional_value":null,"nullable_value":null,"tri_state":null})")));
    EXPECT_TRUE((expect_direct_read<NullableField>(R"({"optional_value":1,"nullable_value":2,"tri_state":3})")));
    EXPECT_TRUE((expect_direct_read<Shape>(R"({"name":"s","origin":{"x":1,"y":2,"valid":true}})")));
    EXPECT_TRUE((expect_direct_read<CounterRecord>(R"({"name":"c","hits":3})")));
}

TEST(DirectReader, Containers)
{
    using namespace yyjson;

    EXPECT_TRUE((expect_direct_read<std::vector<int>>("[]")));
    EXPECT_TRUE((expect_direct_read<std::vector<int>>(" [ 1 , 2 ,3 ] ")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::vector<int>>>("[[],[1],[2,3]]")));
    EXPECT_TRUE((expect_direct_read<std::list<std::string>>(R"(["a","b"])")));
    EXPECT_TRUE((expect_direct_read<std::array<int, 2>>("[1,2]")));
    expect_direct_read<std::array<int, 2>>("[1]");
    expect_direct_read<std::array<int, 2>>("[1,2,3]");
    EXPECT_TRUE((expect_direct_read<std::vector<std::array<double, 2>>>("[[1.5,2],[3,4.25]]")));
    expect_direct_read<std::vector<std::array<double, 2>>>("[[1.5,2],[3]]");
    EXPECT_TRUE((expect_direct_read<std::map<std::string, std::vector<double>>>(R"({"a":[1.5],"b":[]})")));
    EXPECT_TRUE((expect_direct_read<std::unordered_map<std::string, int>>(R"({"a":1,"b":2})")));
    EXPECT_TRUE((expect_direct_read<std::tuple<int, std::string, double>>(R"([1,"a",2.5])")));
    expect_direct_read<std::tuple<int, std::string>>(R"([1,"a",2.5])");
    expect_direct_read<std::vector<std::optional<std::vector<int>>>>("[null,[1]]");
    EXPECT_TRUE((expect_direct_read<std::vector<std::optional<int>>>("[null,1]")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::shared_ptr<int>>>("[null,1]")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::variant<std::monostate, int, std::string>>>(R"([null,1,"s"])")));
    // the alternatives of the elements of a fixed-size range are emplaced into them
    using Number = std::variant<std::int64_t, double>;
    EXPECT_TRUE((expect_direct_read<std::array<Number, 2>>("[1,2.5]")));
    EXPECT_TRUE((expect_direct_read<std::vector<std::array<Number, 2>>>("[[1.5,-2],[3,4]]")));
    expect_direct_read<std::array<Number, 2>>("[1]");
    expect_direct_read<std::array<Number, 2>>("[1,2,3]");
    expect_direct_read<std::array<Number, 2>>(R"([1,"a"])");
    EXPECT_TRUE((expect_read_into(std::array<Number, 2>{Number(0.5), Number(std::int64_t{7})}, "[1,2.5]")));
    expect_read_into(std::array<Number, 2>{Number(0.5), Number(std::int64_t{7})}, "[1]");
    EXPECT_TRUE((expect_direct_read<std::vector<ReadPoint>>("[[1,2],[3,4]]")));
    expect_direct_read<std::vector<ReadPoint>>("[[1,2],[3]]");
    EXPECT_TRUE((expect_direct_read<ReadRecord>(
        R"({"name":"r","points":[[1,2]],"tag":"t","series":{"s":[0.5]},"keys":{"a":1,"v":[2]},"note":"n",)"
        R"("pair":[1,"p"]})")));
    EXPECT_TRUE((expect_direct_read<ReadRecord>(R"({"tag":1,"keys":null,"note":null})")));
    expect_direct_read<ReadRecord>(R"({"tag":1.5})");

    // the text that the reader leaves to the document, and invalid text
    for (const auto* json : {"1", "\"s\"", "null", "", " ", "[", "]", "[1,]", "[1 2]", "[1]x", "[1] [2]", "[1]]",
                             "[tru]", "[nul]", "[1,2", "{\"a\":1,}", "[1/*c*/]", "[\"a\" \"b\"]"})
    {
        expect_direct_read<std::vector<int>>(json);
        expect_direct_read<std::map<std::string, int>>(json);
        expect_direct_read<std::vector<int>>(json, ReadFlag::AllowComments);
        expect_direct_read<std::vector<int>>(json, ReadFlag::AllowTrailingCommas);
    }
}

TEST(DirectReader, ScalarRoots)
{
    using namespace yyjson;

    EXPECT_TRUE((expect_direct_read<int>("42")));
    EXPECT_TRUE((expect_direct_read<int>(" \n-7\t")));
    EXPECT_TRUE((expect_direct_read<double>("1.5e300")));
    EXPECT_TRUE((expect_direct_read<std::uint64_t>("18446744073709551615")));
    EXPECT_TRUE((expect_direct_read<std::string>(R"("a\"b\u00e9")")));
    EXPECT_TRUE((expect_direct_read<std::string>(std::format(R"( "{}" )", std::string(100, 'x')))));
    EXPECT_TRUE((expect_direct_read<bool>("true")));
    EXPECT_TRUE((expect_direct_read<bool>("false")));
    EXPECT_TRUE((expect_direct_read<std::optional<int>>("null")));
    EXPECT_TRUE((expect_direct_read<std::nullptr_t>("null")));
    EXPECT_TRUE((expect_direct_read<std::variant<std::monostate, int, std::string>>(R"("s")")));
    EXPECT_TRUE((expect_direct_read<std::variant<std::monostate, int, std::string>>("null")));
    // a text that ends right after the root, without the terminating null character
    EXPECT_TRUE((expect_direct_read<int>(std::string_view("123", 2))));
    EXPECT_TRUE((expect_direct_read<std::string>(std::string_view(R"("ab"x)", 4))));
    EXPECT_TRUE((expect_direct_read<bool>(std::string_view("truex", 4))));

    // invalid text, and values of another kind than T
    for (const auto* json : {"1 2", "1]", "01", "1.", "-", "1e", "tru", "nul", "truex", "\"a", "\"a\" \"b\"", "\"\\x\"",
                             "1e999", "[1]x", "nan", "Infinity"})
    {
        expect_direct_read<int>(json);
        expect_direct_read<double>(json);
        expect_direct_read<std::string>(json);
        expect_direct_read<std::optional<bool>>(json);
    }
    for (const auto* json : {"1", "\"s\"", "true", "null"})
    {
        expect_direct_read<std::vector<int>>(json);
        expect_direct_read<ReadRecord>(json);
        expect_direct_read<int>(json);
        expect_direct_read<std::string>(json);
    }

    EXPECT_TRUE(expect_read_into(5, "6"));
    EXPECT_TRUE(expect_read_into(std::string("long enough to have a capacity of its own"), R"("s")"));
    EXPECT_TRUE(expect_read_into(std::optional<int>(1), "null"));
    auto i = 1;
    merge_into("2", i);
    EXPECT_EQ(i, 2);

#if YYJSON_VERSION_HEX >= 0x000C00
    // a value that a caster reads from a document of its own
    using reader::detail::direct_reader;
    for (const auto* json : {"1.5", "-2", "\"s\""})
    {
        const char* first;
        const char* last;
        const auto root = direct_reader::find_root(json, ReadFlag::NoFlag, first, last);
        ASSERT_EQ(root, direct_reader::root_kind::scalar);
        if (*json == '"')
        {
            EXPECT_EQ(direct_reader(root, first, last, ReadFlag::NoFlag).read_root<DocumentOf<std::string>>(),
                      DocumentOf<std::string>{"s"});
        }
        else
        {
            EXPECT_EQ(direct_reader(root, first, last, ReadFlag::NoFlag).read_root<DocumentOf<double>>(),
                      DocumentOf<double>{std::stod(json)});
        }
    }
#endif
}

#if YYJSON_VERSION_HEX >= 0x000C00
TEST(DirectReader, RelaxingFlags)
{
    using namespace yyjson;

    // the flags that only allow more text read strict JSON without a document, and leave the rest to it
    for (const auto flag : {ReadFlag::AllowComments, ReadFlag::AllowTrailingCommas, ReadFlag::AllowInfAndNan,
                            ReadFlag::AllowBom, ReadFlag::AllowExtNumber, ReadFlag::AllowExtEscape,
                            ReadFlag::AllowExtWhitespace, ReadFlag::AllowSingleQuotedStr, ReadFlag::AllowUnquotedKey,
                            ReadFlag::Json5, ReadFlag::AllowComments | ReadFlag::AllowInvalidUnicode})
    {
        EXPECT_TRUE((expect_direct_read<std::vector<double>>("[1, 2.5]", flag)));
        EXPECT_TRUE((expect_direct_read<ReadRecord>(R"({"name":"r","points":[[1,2]],"tag":"t"})", flag)));
        EXPECT_TRUE((expect_direct_read<std::string>(R"("a\n")", flag)));
        EXPECT_TRUE((expect_direct_read<double>("-1e-5", flag)));
        for (const auto* json : {"[1,2,]", "[1/*c*/,2]", "/*c*/[1]", "[1]//c", "[1,\n// c\n2]", "{\"a\":1,}", "[1e999]",
                                 "[NaN,-Infinity]", "[inf]", "1e999", "nan", "\xEF\xBB\xBF[1]", "\xEF\xBB\xBF 1",
                                 " \xEF\xBB\xBF[1]", "[0x10,+1,.5]", "['a']", "{a:1}", "[\"\\x41\"]", "[1\v]"})
        {
            expect_direct_read<std::vector<double>>(json, flag);
            expect_direct_read<std::map<std::string, int>>(json, flag);
            expect_direct_read<std::vector<std::string>>(json, flag);
            expect_direct_read<double>(json, flag);
        }
    }
    EXPECT_TRUE((expect_direct_read<std::vector<int>>("\xEF\xBB\xBF [1]", ReadFlag::AllowBom)));
    EXPECT_TRUE(
        (expect_direct_read<int>("\xEF\xBB\xBF"
                                 "1",
                                 ReadFlag::AllowBom)));
    EXPECT_TRUE(expect_read_into(std::vector<int>{3}, "\xEF\xBB\xBF[1]", ReadFlag::AllowBom));

    // the flags that change what the text reads as are left to the document
    for (const auto flag :
         {ReadFlag::NumberAsRaw, ReadFlag::BignumAsRaw, ReadFlag::AllowComments | ReadFlag::NumberAsRaw})
    {
        EXPECT_EQ((read_directly<std::vector<int>>("[1]", flag)), std::nullopt);
        EXPECT_EQ((read_directly<int>("1", flag)), std::nullopt);
        expect_direct_read<std::vector<std::string>>("[1, 18446744073709551616]", flag);
        expect_direct_read<std::vector<int>>("[1] [2]", flag);
    }
}
#endif

TEST(DirectReader, EmptyArrayFields)
{
    using namespace yyjson;

    // fields whose default values are not empty
    for (const auto* json : {R"({"v":[],"s":[],"l":[],"nested":[]})", "{\"v\":[ ],\"s\":[\n],\"nested\":[[]]}",
                             R"({"v":[1],"s":[2,3],"m":{"a":1},"nested":[[],[6]]})", R"({"v":[] })"})
    {
        EXPECT_TRUE((expect_direct_read<EmptyArrays>(json))) << json;
        EXPECT_TRUE((expect_direct_read<std::vector<EmptyArrays>>("[" + std::string(json) + "]"))) << json;
    }
    for (const auto* json : {R"({"v":[]x})", R"({"v":[])", R"({"v":[)", R"({"v":[})", R"({"v":[],})", R"({"v":{}})",
                             R"({"v":null})", R"({"s":[1,]})", R"({"m":[]})"})
    {
        expect_direct_read<EmptyArrays>(json);
        expect_direct_read<std::vector<EmptyArrays>>("[" + std::string(json) + "]");
    }
}

TEST(DirectReader, BoolFields)
{
    using namespace yyjson;

    for (const auto* json : {R"({"a":true,"b":false,"c":true})", R"({"a":false,"b":true,"c":false})",
                             R"({"c":null,"b":false })", R"({"b" : false})"})
    {
        EXPECT_TRUE((expect_direct_read<BoolFields>(json))) << json;
        EXPECT_TRUE((expect_direct_read<std::vector<BoolFields>>("[" + std::string(json) + "]"))) << json;
    }
    for (const auto* json : {R"({"a":tru})", R"({"a":fals})", R"({"a":true)", R"({"a":false)", R"({"a":t)",
                             R"({"a":f)", R"({"a":truex})", R"({"a":falsee})", R"({"a":True})", R"({"a":null})",
                             R"({"a":1})", R"({"a":"true"})", R"({"b":tRue})", R"({"b":fAlse})"})
    {
        expect_direct_read<BoolFields>(json);
        expect_direct_read<std::vector<BoolFields>>("[" + std::string(json) + "]");
    }
}

TEST(DirectReader, Indentation)
{
    using namespace yyjson;

    // the white space before the keys and the elements, which the reader predicts to be as long as the one before
    // the previous key or element: the same run, runs of other lengths around the size of a vector register, other
    // white space characters, and a character that is not white space within the predicted run
    auto state = std::uint32_t{12345};
    const auto next = [&](std::uint32_t n) {
        state = state * 1103515245u + 12345u;
        return (state >> 16) % n;
    };
    const auto make_run = [&](std::size_t length) {
        auto run = std::string();
        for (auto i = std::size_t{0}; i < length; ++i) run += i == 0 ? '\n' : " \t\r "[next(4)];
        return run;
    };
    for (auto round = 0; round < 400; ++round)
    {
        auto run = make_run(next(40));
        // whether each of the object, the strings and the records is valid
        bool valid[3] = {true, true, true};
        const auto ws = [&](int text) {
            const auto choice = next(20);
            if (choice < 12) return run;
            if (choice < 19) run = make_run(choice < 16 ? next(40) : run.size() + next(3) - (run.empty() ? 0 : 1));
            else if (!run.empty())
            {
                auto broken = run;
                broken[next(static_cast<std::uint32_t>(broken.size()))] = 'x';
                valid[text] = false;
                return broken;
            }
            return run;
        };
        const auto count = 1 + next(6);
        auto object = std::string("{");
        auto strings = std::string("[");
        auto records = std::string("[");
        for (auto i = 0u; i < count; ++i)
        {
            const auto* comma = i == 0 ? "" : ",";
            object += std::format("{}{}\"{}\":{}", comma, ws(0), "iju"[next(3)], i);
            strings += std::format("{}{}\"s{}\"", comma, ws(1), i);
            records += std::format("{}{}{{{}\"i\":{},", comma, ws(2), ws(2), i);
            records += std::format("{}\"k\":\"t\"{}}}", ws(2), ws(2));
        }
        object += ws(0) + "}";
        strings += ws(1) + "]";
        records += ws(2) + "]";
        EXPECT_EQ((expect_direct_read<std::map<std::string, int>>(object)), valid[0] || !reads_directly) << object;
        EXPECT_EQ((expect_direct_read<ReflectionRecord>(object)), valid[0] || !reads_directly) << object;
        EXPECT_EQ((expect_direct_read<std::vector<std::string>>(strings)), valid[1] || !reads_directly) << strings;
        EXPECT_EQ((expect_direct_read<std::vector<ReflectionRecord>>(records)), valid[2] || !reads_directly)
            << records;
    }
}

TEST(DirectReader, MapMemberOrder)
{
    using namespace yyjson;

    // members in the order of the map, the reverse, a mix, and duplicate keys, whose first value is kept
    constexpr auto n = 150;
    auto orders = std::vector<std::vector<std::pair<std::string, int>>>(5);
    for (auto i = 0; i < n; ++i)
    {
        orders[0].emplace_back(std::to_string(i), i);
        orders[1].emplace_back(std::to_string(n - 1 - i), i);
        orders[2].emplace_back(std::to_string(i * 37 % n), i);
        orders[3].emplace_back(std::format("k{:03}", i), i);
        orders[4].emplace_back(std::to_string(i % 7 * 3 % 10), i);
    }
    auto run = [&]<typename T>(std::type_identity<T>) {
        for (const auto& members : orders)
        {
            auto json = std::string("{");
            auto expected = T();
            for (const auto& [key, value] : members)
            {
                json += std::format(R"({}"{}":{})", json.size() == 1 ? "" : ",", key, value);
                expected.emplace(key, value);
            }
            json += "}";
            EXPECT_EQ(read(json).cast<T>(), expected) << json;
            EXPECT_EQ(read<T>(json), expected) << json;
        }
    };
    run(std::type_identity<std::map<std::string, int>>());
    run(std::type_identity<std::map<std::string, int, std::greater<>>>());
    run(std::type_identity<std::multimap<std::string, int>>());
    run(std::type_identity<std::unordered_map<std::string, int>>());
    static_assert(detail::hinted_map<std::map<std::string, int>>);
    static_assert(!detail::hinted_map<std::multimap<std::string, int>>);
    static_assert(!detail::hinted_map<std::unordered_map<std::string, int>>);
}

TEST(DirectReader, DocumentOfWholeText)
{
    using namespace yyjson;
#if YYJSON_VERSION_HEX >= 0x000C00
    using reader::detail::direct_reader;

    // the types that the reader would read through a document for each element of a range or a map are read
    // through a document of the whole text
    static_assert(!direct_reader::reads_documents_in_loop<ReflectionRecord>);
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<ReflectionRecord>>);
    static_assert(!direct_reader::reads_documents_in_loop<ReadPoint>);
    static_assert(!direct_reader::reads_documents_in_loop<CounterRecord>);
    static_assert(!direct_reader::reads_documents_in_loop<std::shared_ptr<ReadPoint>>);
    static_assert(direct_reader::reads_documents_in_loop<std::vector<ReadPoint>>);
    static_assert(direct_reader::reads_documents_in_loop<std::map<std::string, ReadPoint>>);
    static_assert(direct_reader::reads_documents_in_loop<std::vector<CounterRecord>>);
    static_assert(direct_reader::reads_documents_in_loop<std::vector<std::shared_ptr<ReadPoint>>>);
    static_assert(direct_reader::reads_documents_in_loop<ReadRecord>);
    // a recursive type is visited once
    static_assert(!direct_reader::reads_documents_in_loop<ReadChain>);
    static_assert(direct_reader::reads_documents_in_loop<std::vector<ReadChain>>);
    // and so is a type that many paths reach
    static_assert(!direct_reader::reads_documents_in_loop<DiamondChain<diamond_depth>>);
#endif

    expect_direct_read<std::vector<CounterRecord>>(R"([{"name":"a","hits":1},{"hits":2}])");
    expect_direct_read<std::vector<CounterRecord>>(R"([{"name":"a","hits":"1"}])");
    expect_direct_read<std::map<std::string, ReadPoint>>(R"({"a":[1,2],"b":[3,4]})");
    expect_direct_read<std::map<std::string, ReadPoint>>(R"({"a":[1,2],"b":[3]})");
    expect_direct_read<std::vector<std::shared_ptr<ReadPoint>>>(R"([null,[1,2]])");

    // a recursive type
#if YYJSON_VERSION_HEX >= 0x000C00
    for (const auto* json : {R"({"point":[1,2],"next":{"point":[3,4],"next":null}})", R"({"point":[1,2]})"})
    {
        const auto expected = read(json).cast<ReadChain>();
        EXPECT_EQ(read<ReadChain>(json), expected) << json;
        const auto direct =
            reader::detail::direct_reader(json, json + std::strlen(json) - 1, ReadFlag::NoFlag).read_root<ReadChain>();
        EXPECT_EQ(direct, expected) << json;
        EXPECT_EQ(read<std::vector<ReadChain>>(std::format("[{},{}]", json, json)),
                  (std::vector<ReadChain>{expected, expected}))
            << json;
    }
    EXPECT_THROW((void)read<std::vector<ReadChain>>(R"([{"point":[1,2],"next":{"point":[3]}}])"), bad_cast);

    expect_direct_read<DiamondChain<diamond_depth>>(R"({"a":[{"b":[{"a":[]}]}],"b":[]})");
#endif
}

#if YYJSON_VERSION_HEX >= 0x000C00
TEST(DirectReader, LocalDocuments)
{
    using namespace yyjson;
    using reader::detail::direct_reader;

    // the reader reads each value that a caster takes on a document from a copy of the text that it makes a chunk
    // at a time, and the values that end beyond the chunk again from a longer one
    // from a buffer that ends at the closing bracket, for the address sanitizer to see a read beyond it
    const auto direct = []<typename T>(std::type_identity<T>, const std::string& json) {
        const auto text = std::make_unique_for_overwrite<char[]>(json.size());
        std::memcpy(text.get(), json.data(), json.size());
        return direct_reader(text.get(), text.get() + json.size() - 1, ReadFlag::NoFlag).read_root<T>();
    };
    const auto check = [&]<typename T>(std::type_identity<T> type, const std::string& json) {
        const auto expected = read(json).cast<T>();
        EXPECT_EQ(direct(type, json), expected) << json.substr(0, 80);
        EXPECT_EQ(read<T>(json), expected) << json.substr(0, 80);
    };
    using alternatives = std::variant<yyjson::array, std::vector<yyjson::value>>;
    EXPECT_THROW((void)read<alternatives>("[[1]"), yyjson::read_error);

    // numbers that a chunk may cut short, from every offset in the text, and a number longer than a chunk
    check(std::type_identity<std::vector<DocumentOf<double>>>{},
          std::format("[1,1.{}e-5,2]", std::string(10000, '0')));
    for (auto pad = 0; pad < 24; ++pad)
    {
        auto json = std::string("[") + std::string(static_cast<std::size_t>(pad), ' ');
        for (auto i = 0; i < 2000; ++i) json += std::format("{}{},", i % 7 == 0 ? "-" : "", 1234567890123LL + i);
        json += "-1.5e300]";
        check(std::type_identity<std::vector<DocumentOf<double>>>{}, json);
        check(std::type_identity<std::vector<DocumentOf<std::int64_t>>>{},
              json.substr(0, json.size() - 9) + "0]");
    }

    // strings with escapes, which yyjson unescapes in its copy, before and after values longer than the chunk
    {
        auto json = std::string("[");
        for (auto i = 0; i < 300; ++i)
        {
            json += i % 50 == 25 ? std::format(R"("{}\u00e9\n",)", std::string(static_cast<std::size_t>(i) * 300, 'x'))
                                 : std::format(R"("a\"b\\{}\u3042",)", i);
        }
        json += R"("end")" "]";
        check(std::type_identity<std::vector<DocumentOf<std::string>>>{}, json);
    }
    // and in the part of a value longer than the chunk that yyjson reads before it finds the chunk too short
    {
        auto json = std::string("[");
        for (auto i = 0; i < 40; ++i)
        {
            json += "[";
            for (auto j = 0; j < (i % 8 + 1) * 150; ++j) json += std::format(R"("a\"b\\{}\u3042",)", j);
            json += R"("end"],)";
        }
        json += "[]]";
        check(std::type_identity<std::vector<DocumentOf<std::vector<std::string>>>>{}, json);
    }

    // containers, in a map, the last of which ends at the closing bracket of the root
    {
        auto json = std::string("{");
        for (auto i = 0; i < 200; ++i)
            json += std::format(R"("k{}":[{},{}{}] ,)", i, i, std::string(static_cast<std::size_t>(i % 9) * 40, ' '), i);
        json += R"("last":[1,2]})";
        check(std::type_identity<std::map<std::string, DocumentOf<std::vector<int>>>>{}, json);
    }

    // values whose document grows past 1 MiB, which grows at once to the size for the rest of the text, and a
    // short value between them in the block that the first one leaves
    {
        auto json = std::string("[[");
        for (auto i = 0; i < 300000; ++i) json += std::format("{},", i % 10);
        json += "0],[1],[";
        for (auto i = 0; i < 200000; ++i) json += std::format("{},", i % 7);
        json += "0]]";
        check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, json);
    }

    // the root itself, and a value that is the whole of the root
    check(std::type_identity<DocumentOf<std::vector<int>>>{}, "[1,2]");
    check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, "[[1,2]]");
    check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, "[]");

    // a value that yyjson rejects fails the reader, and `read<T>` throws as reading a document does
    for (const auto* json : {R"([[1,2],[1,2})", R"([[1,2],[1,2])", R"([[1,2],[1,)", R"([[1,2],tru])", R"([[1,2],"a])",
                             R"([[1,2],[1,2]x])", R"([[1,2],01])"})
    {
        const auto text = std::string(json);
        EXPECT_THROW(direct(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, text),
                     reader::detail::direct_read_failure)
            << json;
        EXPECT_THROW((void)read<std::vector<DocumentOf<std::vector<int>>>>(text), read_error) << json;
    }
}

// an element that a constructor for any type would take in place of the value that its caster reads
struct TakesAny
{
    int value = 0;
    TakesAny() = default;
    explicit TakesAny(int v) : value(v) {}
    template <typename U>
        requires(!std::same_as<std::remove_cvref_t<U>, TakesAny> && !std::same_as<std::remove_cvref_t<U>, int>)
    TakesAny(U&&) : value(-1)
    {
    }
    bool operator==(const TakesAny&) const = default;
};

template <>
struct yyjson::caster<TakesAny>
{
    template <typename Json>
    static TakesAny from_json(const Json& json)
    {
        return TakesAny(cast<int>(json));
    }
};

TEST(DirectReader, ElementsInPlace)
{
    // the elements that casters read are constructed in place, but not by a constructor that takes any type
    const auto direct = []<typename T>(std::type_identity<T>, std::string_view json) {
        return yyjson::reader::detail::direct_reader(json.data(), json.data() + json.size() - 1,
                                                     yyjson::ReadFlag::NoFlag)
            .read_root<T>();
    };
    EXPECT_EQ(direct(std::type_identity<std::vector<TakesAny>>{}, "[1,2,3]"),
              (std::vector<TakesAny>{TakesAny(1), TakesAny(2), TakesAny(3)}));
    EXPECT_EQ(direct(std::type_identity<std::vector<std::vector<TakesAny>>>{}, "[[1],[2,3]]"),
              (std::vector<std::vector<TakesAny>>{{TakesAny(1)}, {TakesAny(2), TakesAny(3)}}));
    EXPECT_EQ(yyjson::read<std::vector<TakesAny>>("[1,2,3]"),
              (std::vector<TakesAny>{TakesAny(1), TakesAny(2), TakesAny(3)}));
}

// The capacity of `BoundedVector`, given as `boost::container::static_vector` gives it, or as
// `std::inplace_vector` does
template <std::size_t N, bool Boost>
struct BoundedCapacity
{
    static constexpr std::size_t static_capacity = N;
    static std::size_t capacity() noexcept { return N; }
};
template <std::size_t N>
struct BoundedCapacity<N, false>
{
    static constexpr std::size_t capacity() noexcept { return N; }
};

// A range that throws, as those two do, when it would grow past N
template <typename T, std::size_t N, bool Boost>
class BoundedVector : public BoundedCapacity<N, Boost>
{
    std::array<T, N> data_{};
    std::size_t size_ = 0;

    void grow(std::size_t n) const
    {
        if (n <= N) return;
        if constexpr (Boost)
            throw std::length_error("full");
        else
            throw std::bad_alloc();
    }

public:
    using value_type = T;

    T* begin() noexcept { return data_.data(); }
    T* end() noexcept { return data_.data() + size_; }
    const T* begin() const noexcept { return data_.data(); }
    const T* end() const noexcept { return data_.data() + size_; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
    T& operator[](std::size_t i) noexcept { return data_[i]; }
    void reserve(std::size_t n) const { grow(n); }
    void push_back(const T& v)
    {
        grow(size_ + 1);
        data_[size_++] = v;
    }
    template <typename... Args>
    T& emplace_back(Args&&... args)
    {
        grow(size_ + 1);
        return data_[size_++] = T(std::forward<Args>(args)...);
    }
    T* erase(T* first, T* last) noexcept
    {
        size_ = static_cast<std::size_t>(std::move(last, end(), first) - begin());
        return first;
    }
};

// A range that grows past its `static_capacity`, as `boost::container::small_vector` does
class GrowingVector
{
    std::vector<int> data_;

public:
    static constexpr std::size_t static_capacity = 2;
    using value_type = int;
    std::size_t capacity() const noexcept { return data_.capacity(); }
    auto begin() const noexcept { return data_.begin(); }
    auto end() const noexcept { return data_.end(); }
    std::size_t size() const noexcept { return data_.size(); }
    void clear() noexcept { data_.clear(); }
    void push_back(int v) { data_.push_back(v); }
};

// A map of two members at most, whose `emplace` keeps the first value of a key
class BoundedMap
{
    std::array<std::pair<std::string, int>, 2> data_{};
    std::size_t size_ = 0;

public:
    using value_type = std::pair<std::string, int>;
    static constexpr std::size_t capacity() noexcept { return 2; }
    const value_type* begin() const noexcept { return data_.data(); }
    const value_type* end() const noexcept { return data_.data() + size_; }
    value_type* begin() noexcept { return data_.data(); }
    value_type* end() noexcept { return data_.data() + size_; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
    void push_back(const value_type& kv) { emplace(kv.first, kv.second); }
    template <typename K>
    void emplace(K&& key, int value)
    {
        if (std::ranges::any_of(*this, [&](const value_type& kv) { return kv.first == key; })) return;
        if (size_ == 2) throw std::length_error("full");
        data_[size_++] = {std::string(std::forward<K>(key)), value};
    }
};

// bounded ranges whose elements the read keeps for a keyword that needs the text of each one
struct HalvesHolder
{
    BoundedVector<std::tuple<std::string, double>, 2, true> m;
};
template <>
inline constexpr auto yyjson::annotations<HalvesHolder> =
    yyjson::annotate(yyjson::field("m", yyjson::additional_properties(yyjson::multiple_of(0.5))));
struct HalfRest
{
    double a = 0;
    BoundedVector<double, 2, true> rest;
};
template <>
inline constexpr auto yyjson::annotations<HalfRest> = yyjson::annotate(
    yyjson::as_array, yyjson::field("rest", yyjson::extra_items, yyjson::items(yyjson::multiple_of(0.5))));

// elements after the positions kept in a bounded range
template <bool Boost>
struct BoundedRest
{
    int a = 0;
    BoundedVector<int, 2, Boost> rest;
};
template <bool Boost>
inline constexpr auto yyjson::annotations<BoundedRest<Boost>> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
template <bool Boost>
struct HoldsBoundedRest
{
    BoundedRest<Boost> r;
};

template <bool Boost>
void expect_bounded_reads()
{
    using ints = BoundedVector<int, 2, Boost>;
    const auto exceeds = [](const std::string& error) {
        return error.starts_with("bad cast: expected an array of at most 2 elements");
    };
    EXPECT_TRUE(expect_direct_read<ints>("[]"));
    EXPECT_TRUE(expect_direct_read<ints>("[1,2]"));
    EXPECT_TRUE(expect_direct_read<std::vector<ints>>("[[1],[2,3]]"));
    EXPECT_TRUE(expect_read_into(ints(), "[1,2]"));

    // the direct reader fails before the range throws, and `read<T>` throws the `bad_cast` that the cast gives
    EXPECT_FALSE(expect_direct_read<ints>("[1,2,3]"));
    EXPECT_FALSE(expect_direct_read<std::vector<ints>>("[[1],[2,3,4]]"));
    EXPECT_TRUE(exceeds(read_or_error([] { return yyjson::read<ints>("[1,2,3]"); })));
    EXPECT_TRUE(exceeds(read_or_error([] { return yyjson::read<std::vector<ints>>("[[1],[2,3,4]]"); })));
    auto full = ints();
    full.push_back(1);
    full.push_back(2);
    EXPECT_FALSE(expect_read_into(full, "[3,4,5]"));
    EXPECT_TRUE(exceeds(read_or_error([&] {
        yyjson::read_into("[3,4,5]", full);
        return full;
    })));

    // a variant passes over the range for an array beyond its capacity
    EXPECT_TRUE((expect_direct_read<std::vector<std::variant<ints, std::vector<int>>>>("[[1],[1,2,3],[]]")));

    // the elements after the positions of a struct read as an array, which fail at the array
    EXPECT_EQ(yyjson::read<BoundedRest<Boost>>("[0,1,2]").rest.size(), 2);
    EXPECT_FALSE(expect_direct_read<BoundedRest<Boost>>("[0,1,2,3]"));
    constexpr auto json = std::string_view(R"({"r":[0,1,2,3]})");
    const auto bad_cast_of = [](const auto& f) {
        try
        {
            f();
        }
        catch (const yyjson::bad_cast& e)
        {
            return e;
        }
        ADD_FAILURE() << "no exception";
        return yyjson::bad_cast("no exception");
    };
    const auto head = std::string("expected an array of at most 3 elements at /r");
    const auto note = std::format("; reading {}", yyjson::detail::type_name<BoundedRest<Boost>>());
    const auto read = bad_cast_of([&] { (void)yyjson::read<HoldsBoundedRest<Boost>>(json); });
    const auto into = bad_cast_of([&] {
        auto t = HoldsBoundedRest<Boost>();
        yyjson::read_into(json, t);
    });
    for (const auto& e : {read, into})
    {
        EXPECT_EQ(e.what(), head + " (line 1, column 6, pos 5)" + note);
        EXPECT_EQ(e.path(), "/r");
        EXPECT_EQ(e.position(), (yyjson::text_position{1, 6, 5}));
    }
    const auto cast = bad_cast_of([&] { (void)yyjson::read(json).cast<HoldsBoundedRest<Boost>>(); });
    EXPECT_EQ(cast.what(), head + note);
    EXPECT_EQ(cast.path(), "/r");
    const auto filled = yyjson::read<HoldsBoundedRest<Boost>>(R"({"r":[0,1,2]})");
    EXPECT_EQ(filled.r.rest.size(), 2);
    EXPECT_EQ(yyjson::read(R"({"r":[0,1,2]})").template cast<HoldsBoundedRest<Boost>>().r.rest.size(), 2);

    // an object of more members than the capacity fails before its members, as the cast of a document checks
    using members = BoundedVector<std::tuple<std::string, int>, 2, Boost>;
    const auto members_note = std::format("; reading {}", yyjson::detail::type_name<members>());
    for (const auto* object : {R"({"a":1,"b":2,"c":3})", R"({"a":"x","b":2,"c":3})"})
    {
        const auto direct = bad_cast_of([&] { (void)yyjson::read<members>(object); });
        EXPECT_EQ(direct.what(), "expected an object of at most 2 members (line 1, column 1, pos 0)" + members_note);
        const auto document = bad_cast_of([&] { (void)yyjson::read(object).template cast<members>(); });
        EXPECT_EQ(document.what(), "expected an object of at most 2 members" + members_note);
    }
    const auto two = yyjson::read<members>(R"({"a":1,"b":2})");
    ASSERT_EQ(two.size(), 2);
    EXPECT_EQ(*two.begin(), std::tuple(std::string("a"), 1));
    EXPECT_EQ(yyjson::read(R"({"a":1,"b":2})").template cast<members>().size(), 2);
    // a variant passes over the range to the next alternative
    using either = std::variant<members, std::map<std::string, int>>;
    EXPECT_EQ(yyjson::read<either>(R"({"a":1,"b":2,"c":3})").index(), 1);
    EXPECT_EQ(yyjson::read(R"({"a":1,"b":2,"c":3})").template cast<either>().index(), 1);
}

TEST(DirectReader, VariantsBySize)
{
    // a variant passes over a tuple or a `std::array` of another size
    using term = std::variant<std::tuple<double, std::uint32_t>, std::tuple<double, std::uint32_t, std::uint32_t>,
                              std::array<std::string, 3>, std::vector<double>>;
    EXPECT_TRUE(expect_direct_read<std::vector<term>>(R"([[1.5,0],[1.5,0,3],["a","b","c"],[1.5,0,3,4],[]])"));
    expect_direct_read<std::vector<term>>(R"([[1.5,"0"],[1.5,0,"3"]])");

    // an array that holds a container is not counted before the alternative is tried
    using nested = std::variant<std::tuple<std::vector<int>, int>, std::vector<std::vector<int>>>;
    EXPECT_TRUE(expect_direct_read<std::vector<nested>>("[[[1,2],3],[[1],[2],[3]],[[1],[2]]]"));
}

TEST(DirectReader, BoundedRanges)
{
    expect_bounded_reads<true>();
    expect_bounded_reads<false>();

    // the error of `yyjson::read<T>` and of the cast of a document, which must be the same
    const auto errors = [](auto type, std::string_view json, const auto&... policies) {
        using T = typename decltype(type)::type;
        auto messages = std::array<std::string, 2>();
        try
        {
            (void)yyjson::read<T>(json, policies...);
        }
        catch (const yyjson::bad_cast& e)
        {
            messages[0] = what_without_position(e);
        }
        try
        {
            (void)yyjson::read(json).template cast<T>(policies...);
        }
        catch (const yyjson::bad_cast& e)
        {
            messages[1] = what_without_position(e);
        }
        EXPECT_EQ(messages[0], messages[1]) << json;
        return messages[0];
    };

    // the capacity counts each member of the object, also one of a key given before
    const auto map_note = std::format("; reading {}", yyjson::detail::type_name<BoundedMap>());
    EXPECT_EQ(errors(std::type_identity<BoundedMap>{}, R"([["a",1],["a",2],["b",3]])"),
              "expected an array of at most 2 elements" + map_note);
    for (const auto* json : {R"({"a":1,"a":2,"b":3})", R"({"a":1,"b":3,"a":2})"})
        EXPECT_EQ(errors(std::type_identity<BoundedMap>{}, json), "expected an object of at most 2 members" + map_note);
    for (const auto& map :
         {yyjson::read<BoundedMap>(R"({"a":1,"a":2})"), yyjson::read(R"({"a":1,"a":2})").cast<BoundedMap>()})
    {
        ASSERT_EQ(map.size(), 1);
        EXPECT_EQ(map.begin()->second, 1);
    }
    // a duplicate key within the capacity is a duplicate, and an object over the capacity is too large first
    using members = BoundedVector<std::tuple<std::string, int>, 2, true>;
    const auto members_note = std::format("; reading {}", yyjson::detail::type_name<members>());
    EXPECT_EQ(errors(std::type_identity<members>{}, R"({"a":1,"a":2})", yyjson::reject_duplicates),
              "the object has a duplicate key at /a" + members_note);
    EXPECT_EQ(errors(std::type_identity<members>{}, R"({"a":1,"a":2,"b":3})", yyjson::reject_duplicates),
              "expected an object of at most 2 members" + members_note);

    // the read that keeps each element for a keyword checks the capacity as the read without the keyword
    const auto halves_note = std::format("; reading {}", yyjson::detail::type_name<decltype(HalvesHolder::m)>());
    EXPECT_EQ(yyjson::read<HalvesHolder>(R"({"m":{"a":0.5,"b":1}})").m.size(), 2);
    if constexpr (reads_directly)
    {
        EXPECT_TRUE(read_directly<HalvesHolder>(R"({"m":{"a":0.5,"b":1}})", yyjson::ReadFlag::NoFlag));
        EXPECT_TRUE(read_directly<HalfRest>("[1,0.5,1]", yyjson::ReadFlag::NoFlag));
    }
    EXPECT_EQ(errors(std::type_identity<HalvesHolder>{}, R"({"m":{"a":0.3}})"),
              "the number is not a multiple of 0.5 at /m/a; reading an element of the value at the key \"m\" of "
              "HalvesHolder");
    for (const auto* json : {R"({"m":{"a":0.5,"b":1,"c":1.5}})", R"({"m":{"a":"x","b":1,"c":1.5}})"})
        EXPECT_EQ(errors(std::type_identity<HalvesHolder>{}, json),
                  "expected an object of at most 2 members at /m" + halves_note);
    const auto half_note = std::format("; reading {}", yyjson::detail::type_name<HalfRest>());
    EXPECT_EQ(yyjson::read<HalfRest>("[1,0.5,1]").rest.size(), 2);
    for (const auto* json : {"[1,0.5,1,1.5]", R"([1,0.5,1,"x"])"})
        EXPECT_EQ(errors(std::type_identity<HalfRest>{}, json), "expected an array of at most 3 elements" + half_note);
    EXPECT_EQ(errors(std::type_identity<HalfRest>{}, "[1,0.3]"),
              "the number is not a multiple of 0.5 at /1; reading an element of HalfRest");

    // a `static_capacity` alone does not bound a range whose `capacity()` is not static
    static_assert(!yyjson::detail::bounded_range<GrowingVector>);
    for (const auto& v : {yyjson::read<GrowingVector>("[1,2,3]"), yyjson::read("[1,2,3]").cast<GrowingVector>()})
        EXPECT_TRUE(std::ranges::equal(v, std::vector{1, 2, 3}));
}

// structs whose read the reader leaves to a document for some texts, and a struct that reads any object
struct DeferredI
{
    int i = 0;
    bool operator==(const DeferredI&) const = default;
};
struct DeferredO
{
    int o = 0;
    bool operator==(const DeferredO&) const = default;
};
struct DeferredAdjacent
{
    std::variant<DeferredI, DeferredO> v;
    bool operator==(const DeferredAdjacent&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredAdjacent> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "o"})));
struct DeferredCode
{
    int c = 0;
    bool operator==(const DeferredCode&) const = default;
};
template <>
struct yyjson::caster<DeferredCode>
{
    static DeferredCode from_json(int v) { return {v}; }
    static int to_json(const DeferredCode& v) { return v.c; }
};
struct DeferredCodeField
{
    std::optional<DeferredCode> x = DeferredCode{1};
    bool operator==(const DeferredCodeField&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredCodeField> = yyjson::annotate(yyjson::field("x", yyjson::minimum(0)));
// a comparison of its own, which keeps the caster below from specializing a type that other tests may use
struct DeferredLess : std::less<int>
{
};
using deferred_set = std::optional<std::set<int, DeferredLess>>;
struct DeferredSet
{
    deferred_set s;
    bool operator==(const DeferredSet&) const = default;
};
template <>
struct yyjson::caster<deferred_set>
{
    static deferred_set from_json(const std::vector<int>& v) { return std::set<int, DeferredLess>(v.begin(), v.end()); }
    static std::vector<int> to_json(const deferred_set& v)
    {
        return v ? std::vector<int>(v->begin(), v->end()) : std::vector<int>();
    }
};
template <>
inline constexpr auto yyjson::annotations<DeferredSet> = yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
// an array whose matrix the reader reads with a record, which its constrained neighbour asks for
struct DeferredMatrix
{
    double m[1][1]{};
    std::set<int> s;
    bool operator==(const DeferredMatrix&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredMatrix> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
struct DeferredOpen
{
    std::optional<int> z;
    bool operator==(const DeferredOpen&) const = default;
};
// a value that only the `from_json` that reads into it makes, which the reader does not call for a field that it
// keeps the record of
struct DeferredInPlace
{
    int v = 0;
    bool operator==(const DeferredInPlace&) const = default;
};
template <>
struct yyjson::caster<DeferredInPlace>
{
    static DeferredInPlace from_json(const yyjson::reader::const_value_ref&) { throw yyjson::bad_cast("no value"); }
    static void from_json(DeferredInPlace& t, const yyjson::reader::const_value_ref&) { t.v = 5; }
    static int to_json(const DeferredInPlace& t) { return t.v; }
};
struct DeferredInPlaceRow
{
    DeferredInPlace u;
    double d = 0;
    bool operator==(const DeferredInPlaceRow&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredInPlaceRow> =
    yyjson::annotate(yyjson::as_array, yyjson::field("d", yyjson::multiple_of(0.5)));
struct DeferredInPlaceField
{
    std::variant<DeferredInPlaceRow, int> r;
    bool operator==(const DeferredInPlaceField&) const = default;
};
// a struct that takes the key of the tag of the enclosing variant only from the object with that tag
struct DeferredClosed
{
    DeferredInPlaceRow row;
    bool operator==(const DeferredClosed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<DeferredClosed> = yyjson::annotate(yyjson::additional_properties(false));
using DeferredTagged = std::variant<std::variant<DeferredClosed, int>, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredTagged> = yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
// a caster that casts a view of the object with the tag
struct DeferredViaView
{
    std::variant<DeferredClosed, int> v;
    bool operator==(const DeferredViaView&) const = default;
};
template <>
struct yyjson::caster<DeferredViaView>
{
    static DeferredViaView from_json(yyjson::json_view j) { return {j.cast<std::variant<DeferredClosed, int>>()}; }
};
using DeferredViewTagged = std::variant<DeferredViaView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredViewTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
// a range whose elements the counting of a `yyjson::one_of_variant` rejects, which the call's policies do not
struct DeferredPair
{
    int a = 0;
    int b = 0;
    bool operator==(const DeferredPair&) const = default;
};
struct DeferredSingle
{
    int a = 0;
    bool operator==(const DeferredSingle&) const = default;
};
// a range of the user, whose elements the walk of the types does not reach from a class derived from it
template <typename E>
class DeferredOpaque
{
public:
    using value_type = E;
    auto begin() const { return items_.begin(); }
    auto end() const { return items_.end(); }
    void push_back(E e) { items_.push_back(std::move(e)); }
    const E& operator[](std::size_t i) const { return items_[i]; }

private:
    std::vector<E> items_;
};
struct DeferredPairs : DeferredOpaque<std::variant<DeferredPair, int>>
{
};
// casters that cast views of the elements by the three ways that may leave them to documents
struct DeferredViewPair
{
    DeferredPair p;
};
template <>
struct yyjson::caster<DeferredViewPair>
{
    static DeferredViewPair from_json(yyjson::json_view j) { return {j.cast<DeferredPair>()}; }
};
struct DeferredBorrowedPair
{
    std::string a;
};
template <>
struct yyjson::caster<DeferredBorrowedPair>
{
    static DeferredBorrowedPair from_json(yyjson::json_view j)
    {
        struct borrowed
        {
            std::string_view a;
            std::string_view b;
        };
        return {std::string(j.cast<borrowed>().a)};
    }
};
struct DeferredLookups
{
    DeferredPair p;
};
template <>
struct yyjson::caster<DeferredLookups>
{
    static DeferredLookups from_json(yyjson::json_view j)
    {
        auto o = *j.as_object();
        // enough lookups for the object view to look up the keys in a document
        for (int i = 0; i < 10; ++i)
        {
            (void)o["k2"];
            (void)o["k1"];
        }
        return {o["k1"].cast<DeferredPair>()};
    }
};
// ranges that derive a range of the user, which the policies of a `yyjson::one_of_variant` do not reach
struct DeferredViewPairs : DeferredOpaque<DeferredViewPair>
{
};
struct DeferredBorrowedPairs : DeferredOpaque<DeferredBorrowedPair>
{
};
struct DeferredLookupsRange : DeferredOpaque<DeferredLookups>
{
};
// a caster that casts the view of the object with the tag to a view, and casts that view later
struct DeferredReturnedView
{
    DeferredClosed c;
    bool operator==(const DeferredReturnedView&) const = default;
};
template <>
struct yyjson::caster<DeferredReturnedView>
{
    static DeferredReturnedView from_json(yyjson::json_view j)
    {
        auto v = j.cast<std::variant<yyjson::json_view, std::pair<std::string_view, std::string_view>>>();
        return {std::get<0>(v).cast<DeferredClosed>()};
    }
};
using DeferredReturnedTagged = std::variant<DeferredReturnedView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredReturnedTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"in", "b"}));
struct DeferredBorrowedDefaults
{
    std::string_view a = {};
    std::string_view b = {};
};
struct DeferredBorrowedSingle
{
    std::string_view a = {};
};
// casters of views whose casts differ between the policies of the counting and of the call
struct DeferredDuplicateView
{
};
template <>
struct yyjson::caster<DeferredDuplicateView>
{
    static DeferredDuplicateView from_json(yyjson::json_view j)
    {
        if (j.cast<std::variant<std::map<std::string, std::string_view>, yyjson::value>>().index() == 0)
            throw yyjson::bad_cast("read as a map");
        return {};
    }
};
struct DeferredDuplicateViews : DeferredOpaque<DeferredDuplicateView>
{
};
struct DeferredChoiceView
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceView>
{
    static DeferredChoiceView from_json(yyjson::json_view j)
    {
        return {j.cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>()
                    .index()};
    }
};
struct DeferredChoiceViews : DeferredOpaque<DeferredChoiceView>
{
};
struct DeferredChoiceOptional
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceOptional>
{
    static DeferredChoiceOptional from_json(std::optional<yyjson::json_view> j)
    {
        return {j->cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>()
                    .index()};
    }
};
struct DeferredChoiceOptionals : DeferredOpaque<DeferredChoiceOptional>
{
};
struct DeferredChoiceValue
{
    std::size_t index = 0;
};
template <>
struct yyjson::caster<DeferredChoiceValue>
{
    static DeferredChoiceValue from_json(yyjson::value v)
    {
        return {v.cast<std::variant<std::vector<DeferredBorrowedDefaults>, std::vector<DeferredBorrowedSingle>>>()
                    .index()};
    }
};
struct DeferredChoiceValues : DeferredOpaque<DeferredChoiceValue>
{
};
// casters that cast the view of the object with the tag to a type that holds a view
struct DeferredOptionalView
{
    DeferredClosed c;
    bool operator==(const DeferredOptionalView&) const = default;
};
template <>
struct yyjson::caster<DeferredOptionalView>
{
    static DeferredOptionalView from_json(yyjson::json_view j)
    {
        return {j.cast<std::optional<yyjson::json_view>>()->cast<DeferredClosed>()};
    }
};
struct DeferredViewHolder
{
    yyjson::json_view v;
    std::string_view s;
};
template <>
struct yyjson::caster<DeferredViewHolder>
{
    static DeferredViewHolder from_json(yyjson::json_view j) { return {j, "s"}; }
};
struct DeferredHeldView
{
    DeferredClosed c;
    bool operator==(const DeferredHeldView&) const = default;
};
template <>
struct yyjson::caster<DeferredHeldView>
{
    static DeferredHeldView from_json(yyjson::json_view j)
    {
        return {j.cast<DeferredViewHolder>().v.cast<DeferredClosed>()};
    }
};
using DeferredHoldersTagged = std::variant<DeferredOptionalView, DeferredHeldView, bool>;
template <>
inline constexpr auto yyjson::annotations<DeferredHoldersTagged> =
    yyjson::annotate(yyjson::internal_tag("t", {"opt", "held", "b"}));

// The variants with T first read `json` as a document does, and std::variant takes the alternative `index`.
template <typename T>
void expect_deferred_alternative(std::string_view json, std::size_t index)
{
    EXPECT_EQ(expect_direct_read<T>(json), !reads_directly) << json;
    EXPECT_EQ((expect_direct_read<std::variant<T, DeferredOpen>>(json)), !reads_directly) << json;
    EXPECT_EQ((expect_direct_read<yyjson::any_of_variant<T, DeferredOpen>>(json)), !reads_directly) << json;
    EXPECT_EQ((expect_direct_read<yyjson::one_of_variant<T, DeferredOpen>>(json)), !reads_directly) << json;
    EXPECT_EQ((yyjson::read<std::variant<T, DeferredOpen>>(json).index()), index) << json;
}

TEST(DirectReader, AlternativesLeftToDocuments)
{
    // a value that the reader leaves to a document does not make a variant pass over its alternative
    expect_deferred_alternative<DeferredAdjacent>(R"({"t":"i","v":{"i":1},"v":{"i":2}})", 0);
    expect_deferred_alternative<DeferredCodeField>(R"({"x":null})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1,1]})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1,2]})", 0);
    expect_deferred_alternative<DeferredSet>(R"({"s":[1]})", 1);

    // the alternatives that `yyjson::one_of_variant` tries match the same
    const auto* matrix = "[[[1]],[1,2]]";
    using rows = std::tuple<std::vector<std::vector<double>>, std::vector<int>>;
    EXPECT_EQ(expect_direct_read<DeferredMatrix>(matrix), !reads_directly);
    EXPECT_EQ((expect_direct_read<std::variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((expect_direct_read<yyjson::any_of_variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((expect_direct_read<yyjson::one_of_variant<DeferredMatrix, rows>>(matrix)), !reads_directly);
    EXPECT_EQ((yyjson::read<std::variant<DeferredMatrix, rows>>(matrix).index()), 0);
    EXPECT_EQ((std::get<0>(yyjson::read<yyjson::any_of_variant<DeferredMatrix, rows>>(matrix)).s), std::set<int>({1, 2}));
    try
    {
        (void)yyjson::read<yyjson::one_of_variant<DeferredMatrix, rows>>(matrix);
        ADD_FAILURE();
    }
    catch (const yyjson::bad_cast& e)
    {
        // the name of the tuple depends on the compiler
        const auto what = what_without_position(e);
        EXPECT_TRUE(what.starts_with("the value matches more than one alternative; reading yyjson::one_of_variant<"))
            << what;
        EXPECT_TRUE(what.ends_with(">: the alternatives 0 and 1 match")) << what;
    }

    // a variant that no alternative reads without a document goes to the document that reads it
    using in_place = std::variant<DeferredInPlaceRow, int>;
    const auto row = yyjson::read("[7,1]").cast<DeferredInPlaceRow>();
    EXPECT_EQ(yyjson::read<DeferredInPlaceRow>("[7,1]"), row);
    using overlap = std::variant<DeferredInPlaceRow, std::vector<int>>;
    using any = yyjson::any_of_variant<DeferredInPlaceRow, std::vector<int>>;
    EXPECT_EQ(std::get<0>(yyjson::read<overlap>("[7,1]")), row);
    EXPECT_EQ(std::get<0>(yyjson::read<any>("[7,1]")), row);
    EXPECT_EQ(expect_direct_read<in_place>("[7,1]"), !reads_directly);
    EXPECT_EQ(expect_direct_read<DeferredInPlaceField>(R"({"r":[7,1]})"), !reads_directly);
    EXPECT_EQ(yyjson::read<in_place>("[7,1]"), in_place(DeferredInPlaceRow{{5}, 1}));
    EXPECT_EQ(expect_direct_read<in_place>("[7,0.3]"), !reads_directly);
    // the document that decides it reads the value with the tags and the policies of the reader
    EXPECT_EQ(expect_direct_read<DeferredTagged>(R"({"t":"in","row":[7,1]})"), !reads_directly);
    EXPECT_EQ(yyjson::read<DeferredTagged>(R"({"t":"in","row":[7,1]})").index(), 0);
    const auto view_tagged = DeferredViewTagged(DeferredViaView{DeferredClosed{{{5}, 1}}});
    EXPECT_EQ(yyjson::read(R"({"t":"in","row":[7,1]})").cast<DeferredViewTagged>(), view_tagged);
    EXPECT_EQ(yyjson::read<DeferredViewTagged>(R"({"t":"in","row":[7,1]})"), view_tagged);
    using pairs = yyjson::one_of_variant<DeferredPairs, std::vector<DeferredSingle>>;
    EXPECT_EQ(expect_direct_read<pairs>(R"([{"a":1}])"), !reads_directly);
    EXPECT_EQ(yyjson::read<pairs>(R"([{"a":1}])").index(), 1);
    // the casters of views read their documents under the counting of a `yyjson::one_of_variant` too
    using view_pairs = yyjson::one_of_variant<DeferredViewPairs, int>;
    using borrowed_pairs = yyjson::one_of_variant<DeferredBorrowedPairs, int>;
    using lookups = yyjson::one_of_variant<DeferredLookupsRange, int>;
    EXPECT_THROW((void)yyjson::read(R"([{"a":1}])").cast<view_pairs>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<view_pairs>(R"([{"a":1}])"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"([{"a":"x"}])").cast<borrowed_pairs>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<borrowed_pairs>(R"([{"a":"x"}])"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read(R"([{"k1":{"a":1},"k2":0}])").cast<lookups>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<lookups>(R"([{"k1":{"a":1},"k2":0}])"), yyjson::bad_cast);
    EXPECT_EQ(yyjson::read<view_pairs>(R"([{"a":1,"b":2}])").index(), 0);
    // a view that the caster keeps reads the object with the tag as the caster's own view does
    const auto returned_closed = DeferredClosed{{{5}, 1}};
    const auto returned = DeferredReturnedTagged(DeferredReturnedView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"in","row":[7,1]})").cast<DeferredReturnedTagged>(), returned);
    EXPECT_EQ(yyjson::read<DeferredReturnedTagged>(R"({"t":"in","row":[7,1]})"), returned);
    // the policies of the call, besides those of counting, leave the casters of views to a document
    using duplicate_views = yyjson::one_of_variant<DeferredDuplicateViews, int>;
    EXPECT_THROW((void)yyjson::read(R"([{"a":"x","a":"y"}])").cast<duplicate_views>(yyjson::reject_duplicates),
                 yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<duplicate_views>(R"([{"a":"x","a":"y"}])", yyjson::reject_duplicates),
                 yyjson::bad_cast);
    using choice_views = yyjson::one_of_variant<DeferredChoiceViews, int>;
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_views>(yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_views>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_views>())[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_views>(R"([[{"a":"x"}]])"))[0].index, 0);
    // casters that do not take a view cast under the policies of the call, as the cast reads the choice again
    using choice_optionals = yyjson::one_of_variant<DeferredChoiceOptionals, int>;
    EXPECT_EQ(
        std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_optionals>(yyjson::reject_duplicates))[0].index, 0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_optionals>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index,
              0);
    using choice_values = yyjson::one_of_variant<DeferredChoiceValues, int>;
    EXPECT_EQ(std::get<0>(yyjson::read(R"([[{"a":"x"}]])").cast<choice_values>(yyjson::reject_duplicates))[0].index,
              0);
    EXPECT_EQ(std::get<0>(yyjson::read<choice_values>(R"([[{"a":"x"}]])", yyjson::reject_duplicates))[0].index, 0);
    const auto optional_view = DeferredHoldersTagged(DeferredOptionalView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"opt","row":[7,1]})").cast<DeferredHoldersTagged>(), optional_view);
    EXPECT_EQ(yyjson::read<DeferredHoldersTagged>(R"({"t":"opt","row":[7,1]})"), optional_view);
    const auto held_view = DeferredHoldersTagged(DeferredHeldView{returned_closed});
    EXPECT_EQ(yyjson::read(R"({"t":"held","row":[7,1]})").cast<DeferredHoldersTagged>(), held_view);
    EXPECT_EQ(yyjson::read<DeferredHoldersTagged>(R"({"t":"held","row":[7,1]})"), held_view);

    // the reader still reads the values that it does not leave
    using adjacent = std::variant<DeferredAdjacent, DeferredOpen>;
    EXPECT_TRUE(expect_direct_read<adjacent>(R"({"t":"i","v":{"i":1}})"));
    EXPECT_EQ(yyjson::read<adjacent>(R"({"t":"o","v":{"o":2}})"), adjacent(DeferredAdjacent{DeferredO{2}}));
    // a variant whose alternative a caster of the program reads is left to the document
    using code = std::variant<DeferredCodeField, DeferredOpen>;
    EXPECT_FALSE(expect_direct_read<code>(R"({"x":3})"));
    EXPECT_FALSE(expect_direct_read<code>(R"({"x":-3})"));
    EXPECT_EQ(yyjson::read<code>(R"({"x":-3})").index(), 1);
}

// a set that a caster of its own makes from null too
struct NullSetLess : std::less<int>
{
};
using null_set_pointer = std::shared_ptr<std::set<int, NullSetLess>>;
template <>
struct yyjson::caster<null_set_pointer>
{
    static null_set_pointer from_json(const std::optional<std::vector<int>>& v)
    {
        using set = std::set<int, NullSetLess>;
        return std::make_shared<set>(v ? set(v->begin(), v->end()) : set{1, 2});
    }
    static std::vector<int> to_json(const null_set_pointer& v)
    {
        return v ? std::vector<int>(v->begin(), v->end()) : std::vector<int>();
    }
};
struct RecordedNullVariant
{
    std::variant<null_set_pointer, int> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedNullVariant> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedNullCondition
{
    null_set_pointer s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedNullCondition> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct RecordedAdjacent
{
    std::variant<std::set<int>, int> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedAdjacent> =
    yyjson::annotate(yyjson::field("s", yyjson::adjacent_tag("t", {"set", "int"})),
                     yyjson::if_then_else(yyjson::if_(yyjson::property("s", yyjson::min_items(2))),
                                          yyjson::then(yyjson::required("k"))));
struct RecordedIndirect
{
    yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set<int>{1, 2}};
};
template <>
inline constexpr auto yyjson::annotations<RecordedIndirect> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedPointer
{
    std::shared_ptr<std::set<int>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedPointer> = yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedDuplicate
{
    std::optional<std::set<int>> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedDuplicate> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct RecordedDuplicateVariant
{
    std::optional<std::variant<std::set<int>, int>> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedDuplicateVariant> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct NullOptionalLess : std::less<int>
{
};
using null_optional = std::optional<std::variant<std::set<int, NullOptionalLess>, int>>;
template <>
struct yyjson::caster<null_optional>
{
    static null_optional from_json(const std::optional<std::vector<int>>& v)
    {
        using set = std::set<int, NullOptionalLess>;
        return null_optional(std::in_place, v ? set(v->begin(), v->end()) : set{1, 2});
    }
    static std::vector<int> to_json(const null_optional&) { return {}; }
};
struct RecordedUserOptional
{
    null_optional s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedUserOptional> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
using null_set_variant = yyjson::indirect<std::variant<null_set_pointer, int>>;
struct RecordedElements
{
    std::vector<null_set_variant> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedElements> =
    yyjson::annotate(yyjson::field("s", yyjson::items(yyjson::min_items(2))));
struct RecordedValues
{
    std::map<std::string, null_set_variant> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedValues> =
    yyjson::annotate(yyjson::field("s", yyjson::additional_properties(yyjson::min_items(2))));
struct RecordedOptionalElements
{
    std::vector<std::optional<null_set_pointer>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedOptionalElements> =
    yyjson::annotate(yyjson::field("s", yyjson::items(yyjson::min_items(2))));
struct RecordedPosition
{
    std::variant<null_set_pointer, int> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
struct RecordedIndirectPosition
{
    yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set<int>{1, 2}};
};
template <>
inline constexpr auto yyjson::annotations<RecordedIndirectPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
struct RecordedEmptyVariant
{
    std::variant<std::monostate, std::set<int>> s;
    std::variant<std::shared_ptr<std::set<int>>, int> p;
};
template <>
inline constexpr auto yyjson::annotations<RecordedEmptyVariant> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)), yyjson::field("p", yyjson::min_items(2)));
struct RecordedEmptyPosition
{
    std::variant<std::monostate, std::set<int>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedEmptyPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));

TEST(DirectReader, RecordsLeftToDocuments)
{
    // a value made from null has no record of an array, and a value with an adjacent tag has none either
    expect_deferred_alternative<RecordedNullVariant>(R"({"s":null})", 0);
    expect_deferred_alternative<RecordedNullCondition>(R"({"s":null})", 1);
    // `yyjson::one_of_variant` reads it with the policies of counting, which a later test checks
    EXPECT_EQ(expect_direct_read<RecordedIndirect>(R"({"s":null})"), !reads_directly);
    EXPECT_EQ((expect_direct_read<std::variant<RecordedIndirect, DeferredOpen>>(R"({"s":null})")), !reads_directly);
    EXPECT_EQ((yyjson::read<std::variant<RecordedIndirect, DeferredOpen>>(R"({"s":null})").index()), 0);
    expect_deferred_alternative<RecordedAdjacent>(R"({"t":"set","s":[1,2]})", 1);
    expect_deferred_alternative<RecordedAdjacent>(R"({"s":[1,2],"t":"set"})", 1);
    expect_deferred_alternative<RecordedAdjacent>(R"({"t":"set","s":[1,2],"k":1})", 0);
    expect_deferred_alternative<RecordedAdjacent>(R"({"s":[1],"t":"set"})", 0);
    EXPECT_EQ(*std::get<0>(yyjson::read<RecordedNullVariant>(R"({"s":null})").s),
              (std::set<int, NullSetLess>{1, 2}));
    EXPECT_EQ(**yyjson::read<RecordedIndirect>(R"({"s":null})").s, (std::set<int>{1, 2}));
    expect_deferred_alternative<RecordedUserOptional>(R"({"s":null})", 1);
    expect_deferred_alternative<RecordedElements>(R"({"s":[null]})", 0);
    expect_deferred_alternative<RecordedValues>(R"({"s":{"a":null}})", 0);
    expect_deferred_alternative<RecordedPosition>("[null]", 0);
    expect_deferred_alternative<RecordedIndirectPosition>("[null]", 0);
    EXPECT_EQ((yyjson::read<std::variant<RecordedOptionalElements, DeferredOpen>>(R"({"s":[null]})").index()), 0);

    // the document checks the conditions against the first member of a key
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1],"s":[1,2]})", 0);
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1,2],"s":[1]})", 1);
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1,2],"s":null})", 1);
    expect_deferred_alternative<RecordedDuplicateVariant>(R"({"s":[1],"s":[1,2]})", 0);
    expect_deferred_alternative<RecordedDuplicateVariant>(R"({"s":[1,2],"s":null})", 1);

    // the reader still reads a null that leaves the field without a value, and the values that are not null
    EXPECT_TRUE(expect_direct_read<RecordedPointer>(R"({"s":null})"));
    EXPECT_TRUE(expect_direct_read<RecordedPointer>(R"({"s":[1,2]})"));
    EXPECT_TRUE((expect_direct_read<std::variant<RecordedPointer, DeferredOpen>>(R"({"s":[1]})")));
    EXPECT_FALSE(expect_direct_read<RecordedNullVariant>(R"({"s":[1,2]})"));
    EXPECT_TRUE(expect_direct_read<RecordedIndirect>(R"({"s":[3,4]})"));
    EXPECT_TRUE(expect_direct_read<RecordedDuplicate>(R"({"s":null,"k":1})"));
    EXPECT_TRUE((expect_direct_read<std::variant<RecordedDuplicate, DeferredOpen>>(R"({"s":[1,2]})")));
    EXPECT_TRUE(expect_direct_read<RecordedDuplicate>(R"({"s":[1,2],"k":1})"));
    // the caster of `null_set_pointer` leaves its variants to the document
    EXPECT_FALSE(expect_direct_read<RecordedElements>(R"({"s":[[1,2],3]})"));
    EXPECT_FALSE(expect_direct_read<RecordedPosition>("[[1,2]]"));
    EXPECT_TRUE(expect_direct_read<RecordedEmptyVariant>(R"({"s":null,"p":null})"));
    EXPECT_TRUE(expect_direct_read<RecordedEmptyPosition>("[null]"));
}

// an exception of the program, which a variant would throw from an alternative that the document does not try
struct ProgramThrows
{
    int v = 0;
    bool operator==(const ProgramThrows&) const = default;
};
template <>
struct yyjson::caster<ProgramThrows>
{
    static ProgramThrows from_json(int) { throw std::runtime_error("thrown by the caster"); }
    static int to_json(const ProgramThrows& t) { return t.v; }
};
inline bool program_check(int) { throw std::runtime_error("thrown by the check"); }
struct ProgramInt
{
    int x = 0;
};
struct ProgramText
{
    std::string x;
};
// a caster reads a value of the map of extra keys, and a predicate the first field
struct ProgramExtra
{
    int x = 0;
    std::map<std::string, ProgramThrows> extra;
};
template <>
inline constexpr auto yyjson::annotations<ProgramExtra> = yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));
struct ProgramChecked
{
    int y = 0;
    int x = 0;
};
template <>
inline constexpr auto yyjson::annotations<ProgramChecked> =
    yyjson::annotate(yyjson::field("y", yyjson::satisfies<program_check>));
struct ProgramFirst
{
    ProgramThrows y;
    int x = 0;
};
// a predicate of the values of the extra keys, a type that a field must match, and a range that hides its elements
struct ProgramExtraChecked
{
    int x = 0;
    std::map<std::string, int> extra;
};
template <>
inline constexpr auto yyjson::annotations<ProgramExtraChecked> = yyjson::annotate(
    yyjson::field("extra", yyjson::extra_keys, yyjson::additional_properties(yyjson::satisfies<program_check>)));
struct ProgramMatched
{
    yyjson::value y;
    int x = 0;
};
template <>
inline constexpr auto yyjson::annotations<ProgramMatched> =
    yyjson::annotate(yyjson::field("y", yyjson::matches<ProgramThrows>));
class ProgramBag
{
    std::vector<ProgramThrows> v_;

public:
    using value_type = ProgramThrows;
    auto begin() const { return v_.begin(); }
    auto end() const { return v_.end(); }
    void push_back(ProgramThrows t) { v_.push_back(t); }
};
struct ProgramBagged
{
    ProgramBag y;
    int x = 0;
};
struct ProgramWider
{
    int y = 0;
    int x = 0;
    int z = 0;
};

namespace
{
    // the index that a read gives, or what it throws
    template <typename F>
    std::string program_outcome(F&& read)
    {
        try
        {
            const auto v = read();
            if constexpr (requires { v.index(); })
                return std::to_string(v.index());
            else
                return std::to_string(v.size()) + ":" + std::to_string(v[0].index());
        }
        catch (const std::exception& e)
        {
            return e.what();
        }
    }
    template <typename T>
    void expect_program_outcome(std::string_view json, std::string_view expected)
    {
        EXPECT_EQ(program_outcome([&] { return yyjson::read(json).template cast<T>(); }), expected) << json;
        EXPECT_EQ(program_outcome([&] { return yyjson::read<T>(json); }), expected) << json;
    }
}  // namespace

TEST(DirectReader, VariantsThatCallTheProgram)
{
    // the document sees that "x" is not a number before it calls the caster or the predicate
    const auto text = R"({"y":0,"x":"ok"})";
    expect_program_outcome<std::variant<ProgramInt, ProgramExtra, ProgramText>>(text, "2");
    expect_program_outcome<std::variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramChecked, ProgramText>>(text, "1");
    expect_program_outcome<yyjson::one_of_variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<yyjson::any_of_variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<std::vector<std::variant<ProgramExtra, ProgramText>>>(R"([{"y":0,"x":"ok"}])", "1:1");
    expect_program_outcome<std::variant<std::vector<ProgramExtra>, std::vector<ProgramText>>>(R"([{"y":0,"x":"ok"}])",
                                                                                              "1");
    expect_program_outcome<std::variant<ProgramExtraChecked, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramMatched, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramBagged, ProgramText>>(R"({"y":[0],"x":"ok"})", "1");
    EXPECT_FALSE((expect_direct_read<std::variant<ProgramExtra, ProgramText>>(text)));
    // the document ranks the alternative with more keys first
    const auto wider = R"({"y":0,"x":1,"z":2})";
    expect_program_outcome<std::variant<ProgramFirst, ProgramWider>>(wider, "1");
    expect_program_outcome<yyjson::any_of_variant<ProgramFirst, ProgramWider>>(wider, "1");
    // an alternative that the document tries throws on both paths
    expect_program_outcome<std::variant<ProgramExtra, ProgramText>>(R"({"y":0,"x":1})", "thrown by the caster");
    expect_program_outcome<std::variant<ProgramFirst, ProgramWider>>(R"({"y":0,"x":1})", "thrown by the caster");
    // a variant that calls no code of the program is still read without a document
    EXPECT_TRUE((expect_direct_read<std::variant<ProgramInt, ProgramText>>(text)));
    EXPECT_TRUE((expect_direct_read<std::variant<ProgramInt, ProgramWider>>(wider)));
}

#endif

// NOLINTEND
