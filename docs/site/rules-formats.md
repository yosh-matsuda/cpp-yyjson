# Patterns and formats

## Pattern matcher

`yyjson::pattern` matches a string with a regular expression engine that the program gives. [`yyjson::pattern_properties`](validation.md#keys-that-a-pattern-matches) matches the names of the members with the same engine. The library has no engine. Specialize `yyjson::pattern_matcher<>` before the first read of a struct that has a pattern. The specialization needs:

*   A constructor from the `std::string_view` of the pattern. The string is in static storage, and the matcher can keep it.
*   A `const` call operator. It takes the `std::string_view` of a string, and returns whether the pattern matches somewhere in it, as `pattern` of JSON Schema does.

```cpp
#include <regex>

template <>
struct yyjson::pattern_matcher<>
{
    std::regex regex;
    explicit pattern_matcher(std::string_view pattern) : regex(pattern.begin(), pattern.end()) {}
    bool operator()(std::string_view s) const { return std::regex_search(s.begin(), s.end(), regex); }
};

struct Product
{
    std::string code;
};
template <>
inline constexpr auto yyjson::annotations<Product> =
    yyjson::annotate(yyjson::field("code", yyjson::pattern("^[A-Z]{3}-[0-9]{4}$")));

yyjson::read<Product>(R"({"code":"abc"})");
// throws: the string does not match the pattern "^[A-Z]{3}-[0-9]{4}$" at /code (line 1, column 9, pos 8); reading the key "code" of Product
```

*   Each pattern constructs its matcher once, on its first check. Every read on every thread then uses that matcher. Thus the call operator must be safe to call at the same time from more than one thread, as `std::regex_search` on a `const std::regex` is.
*   An exception from the constructor, such as `std::regex_error`, goes out of the read.
*   The specialization is one for the whole program. Each translation unit that reads a pattern must see the same specialization.
*   The dialect of the patterns is that of the engine. JSON Schema names ECMA-262.
*   `std::regex` in the example matches the bytes of UTF-8. Thus `.` matches one byte of a character outside ASCII. ECMA-262 with the `u` flag matches the whole character. `std::regex` also rejects some syntax of later editions of ECMA-262, such as named groups and lookbehind. Its constructor then throws `std::regex_error`.

## Formats

`yyjson::format("name")` is an annotation, as `format` is in JSON Schema 2020-12 by default. It checks nothing. `yyjson::format_assertion("name")` checks a string field by the grammar of the format `name`, as the vocabulary "format-assertion" does. The library checks these formats:

| Format | Grammar | Accepts |
| --- | --- | --- |
| `date-time` | RFC 3339 `date-time` | `2024-05-01T12:00:00Z`, `2024-05-01t12:00:00.5+09:00` |
| `date` | RFC 3339 `full-date` | `2024-02-29`, a day that the month has |
| `time` | RFC 3339 `full-time` | `12:00:00Z`, `23:59:60Z`. An offset or `Z` is necessary |
| `duration` | RFC 3339 Appendix A | `P1Y2M`, `PT1H30M`, `P2W` |
| `email` | RFC 5321 `Mailbox` | `ann@example.com`, `"a b"@example.com`, `ann@[192.0.2.1]` |
| `hostname` | RFC 1123, with the A-labels of RFC 5891 | `example.com`, `xn--bcher-kva.example` |
| `ipv4` | RFC 791 dotted decimal | `192.0.2.1`, without leading zeros |
| `ipv6` | RFC 4291 | `2001:db8::1`, `::ffff:192.0.2.1`, without a zone |
| `uri` | RFC 3986 `URI` | `https://example.com/a?b#c`, with a scheme |
| `uri-reference` | RFC 3986 `URI-reference` | `../a`, `#frag`, a URI |
| `uri-template` | RFC 6570 | `https://example.com/{id}{?q*}` |
| `uuid` | RFC 9562 | `123e4567-e89b-12d3-a456-426614174000`, of any version |
| `json-pointer` | RFC 6901 | `/a/b~1c`, the empty string |
| `relative-json-pointer` | draft-handrews-relative-json-pointer-01 | `0`, `1/a`, `2#` |

`regex` uses the [pattern matcher](#pattern-matcher). A string has the format when the constructor of the matcher returns without an exception. For this format, the constructor must throw for a string that is not a regular expression, as the constructor of `std::regex` does. It gets a string of the read, so it must copy the string. A `std::bad_alloc` from it goes out of the read.

The program checks the other formats, such as `idn-email`, `iri` or a format of its own. Specialize `yyjson::format_checker<>` before the first read of a struct that has one. The specialization needs a constructor from the `std::string_view` of the name of the format. It also needs a `const` call operator that takes the `std::string_view` of a string and returns whether the string has the format. Each format constructs its checker once, and every read on every thread uses it. With a `yyjson::format_checker<>` of the program, the library still checks the formats in the table above and `regex` itself.

```cpp
template <>
struct yyjson::format_checker<>
{
    std::string_view name;
    explicit format_checker(std::string_view name) : name(name) {}
    bool operator()(std::string_view s) const
    {
        if (name == "sku") return s.size() == 8 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; });
        return false;
    }
};

struct Item
{
    std::string sku;
};
template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("sku", yyjson::format_assertion("sku")));

yyjson::read<Item>(R"({"sku":"abc"})");
// throws: the string does not have the format "sku" at /sku (line 1, column 8, pos 7); reading the key "sku" of Item
```

A `yyjson::format_assertion` without the specialization that it needs is a compile error: a `pattern` or the format `regex` without `yyjson::pattern_matcher<>`, and another format without `yyjson::format_checker<>`.
