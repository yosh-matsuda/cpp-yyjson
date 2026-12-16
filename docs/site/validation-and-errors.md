# Validation and errors

If the input fails to parse, check its syntax. If valid JSON does not fit the C++ model, the [JSON Pointer and source position](#locate-a-bad-value) identify the offending value. After editing a C++ object, [validate before writing](#validate-before-writing) to check that it still meets the constraints.

## Look up a diagnostic

| Diagnostic excerpt | What to check |
| --- | --- |
| `unexpected end of data` | `read_error`: [check for a missing `}` or truncated input](#distinguish-syntax-errors-from-type-errors). |
| `expected an integer, got a string` | `bad_cast`: [find the field](#locate-a-bad-value) and use `443` instead of `"443"`. |
| `the required key "host" is missing` | `bad_cast`: [supply the key](#require-one-field) or [declare a default](field-names-and-defaults.md#supply-a-default-for-a-missing-key) if it can be omitted. |
| `the object has a duplicate key` | `bad_cast`: [send the key only once](#reject-missing-or-duplicate-keys). |
| `a key that is not allowed` | `bad_cast`: [check the spelling or capture extra keys](unknown-keys-and-values.md#ignore-keep-or-reject-extra-keys). |
| `shorter than the minimum length` | `bad_cast`: [check the string length](#limit-string-lengths-and-numeric-ranges). |
| `greater than the maximum` | `bad_cast`: [check the numeric range](#limit-string-lengths-and-numeric-ranges) or [validate before writing](#validate-before-writing). |
| `nan or inf number is not allowed` | `write_error`: [choose how to write non-finite numbers](files-and-formats.md#read-and-write-nan-and-infinity). |

These are excerpts from 2.6 diagnostics. For program logic, use `read_error::code()`, `bad_cast::kind()` or `write_error::code()` rather than parsing the wording, which can change between releases.

If the compiler reports `cannot_be_read` or `cannot_be_written`, [check the C++ type](#check-a-type-at-compile-time) before changing the JSON.

## Reject missing or duplicate keys

By default, a struct can accept missing and repeated keys. Pass `reject_missing_keys` and `reject_duplicates` together or use just the check you need.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port = 80;
};

int main()
{
    const char* inputs[] = {
        "{}",
        R"({"port":80,"port":443})",
        R"({"port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(
                input, yyjson::reject_missing_keys, yyjson::reject_duplicates);
            std::cout << server.port << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
the required key "port" is missing
the object has a duplicate key
443
```

The initializer `= 80` is not a [declared default](field-names-and-defaults.md#supply-a-default-for-a-missing-key). `yyjson::strict` includes both checks and also rejects `null` when it would be treated as a missing optional field. To [reject unknown keys](unknown-keys-and-values.md#reject-unknown-keys), add `yyjson::reject_unknown_keys` separately.

## Require one field

Use `yyjson::required` on `host` to require it on every `read<Server>` without requiring the caller to pass a policy. The port can still be omitted.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

template <>
inline constexpr auto yyjson::annotations<Server> =
    yyjson::annotate(yyjson::field("host", yyjson::required));

int main()
{
    const char* inputs[] = {"{}", R"({"host":"localhost"})"};
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << yyjson::write(server) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
the required key "host" is missing
{"host":"localhost","port":80}
```

`required` checks presence. An empty string is present. To reject `""` too, add `yyjson::min_length(1)` to the same field.

## Limit string lengths and numeric ranges

Use `min_length` and `max_length` for strings, and `minimum` and `maximum` for inclusive numeric bounds. `keyword()` identifies the rule that rejected the value.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::field("host", yyjson::min_length(1), yyjson::max_length(32)),
    yyjson::field("port", yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    const char* inputs[] = {
        R"({"host":"","port":443})",
        R"({"host":"localhost","port":65536})",
        R"({"host":"localhost","port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << server.host << ':' << server.port << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << " (" << e.keyword()
                      << "): " << e.message() << '\n';
        }
    }
}
```

```text
/host (minLength): the string is shorter than the minimum length 1
/port (maximum): the number is greater than the maximum 65535
localhost:443
```

Each failing read reports one error, not a list. The constraints check values that are present. To reject a missing field as well, [require the key](#require-one-field).

## Validate before writing

Your program can change a field after a successful read. Plain `write` does not recheck its constraints. Use `validate` to check a C++ object without producing output, or `write` with `with_validation` to check and serialize it in one call.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port;
};

template <>
inline constexpr auto yyjson::annotations<Server> =
    yyjson::annotate(yyjson::field("port", yyjson::maximum(65535)));

int main()
{
    Server server{65536};
    try
    {
        yyjson::validate(server);
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
    }

    server.port = 443;
    std::cout << yyjson::write(server, yyjson::with_validation) << '\n';
}
```

```text
/port: the number is greater than the maximum 65535
{"port":443}
```

`validate` checks the JSON representation of the object. It can report a path but has no input text position. Writing a value that JSON cannot represent, such as [infinity with the default flags](files-and-formats.md#read-and-write-nan-and-infinity), can still throw `yyjson::write_error`.

## Distinguish syntax errors from type errors

Catch `yyjson::read_error` for malformed input and `yyjson::bad_cast` for JSON that cannot be converted to the requested type. The first input lacks a closing brace. The second has a quoted number.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port;
};

int main()
{
    const char* inputs[] = {
        R"({"port":443)",
        R"({"port":"443"})",
        R"({"port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << server.port << '\n';
        }
        catch (const yyjson::read_error& e)
        {
            std::cout << "read_error: " << e.what() << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << "bad_cast: " << e.message() << '\n';
        }
    }
}
```

```text
read_error: Read JSON error: unexpected end of data at line 1, column 12, pos 11
bad_cast: expected an integer, got a string
443
```

Add the missing `}` to the first input and remove the quotes around `443` in the second. Both now match the third input, `{"port":443}`, and print `443`.

A `read_error` can also report an allocation failure. Check `e.code() == yyjson::ReadErrorCode::MemoryAllocation` before attributing the failure to the input. For a `bad_cast`, `e.kind() == yyjson::error_kind::type` identifies a type mismatch.

## Locate a bad value

Use `path()` to find a value in a nested structure. If you read from text, `position()` can also tell you where to look in the original input.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Server
{
    int port;
};

int main()
{
    const auto input = R"([
  {"port":80},
  {"port":"443"}
])";
    try
    {
        auto servers = yyjson::read<std::vector<Server>>(input);
        std::cout << servers.size() << " servers\n";
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
        if (auto p = e.position())
            std::cout << "line " << p->line << ", column " << p->column
                      << ", byte " << p->pos << '\n';
    }
}
```

```text
/1/port: expected an integer, got a string
line 3, column 11, byte 27
```

The JSON Pointer `/1/port` names `port` in the second array element. Remove the quotes around `443` there and the program prints `2 servers`. Lines and columns start at 1; byte offsets start at 0. The root has an empty path. A [DOM cast](mixed.md) has no input text position.

## Check a type at compile time

If a compiler diagnostic mentions `cannot_be_read` or `cannot_be_written`, look for the field name inside `yyjson::diagnostic::field`. Test the two directions separately with `readable<T>` and `writable<T>`.

```cpp
#include "cpp_yyjson.hpp"
#include <chrono>
#include <iostream>

struct Event
{
    std::chrono::seconds duration;
};

static_assert(yyjson::readable<Event>);
static_assert(!yyjson::writable<Event>);

int main()
{
    auto event = yyjson::read<Event>(R"({"duration":30})");
    std::cout << event.duration.count() << " seconds\n";
}
```

```text
30 seconds
```

In 2.7, `std::chrono::seconds` reads an integer but has no built-in writer. If you add `std::cout << yyjson::write(event);` inside `main`, GCC reports `cannot_be_written` and names `duration` in `diagnostic::field`. The exact message depends on the compiler.

To try a type that works in both directions, change the field to `int duration;`, remove `!` from the second `static_assert` and print `event.duration` instead of `event.duration.count()`. To keep the duration type, [write a caster](caster.md). The concepts check the C++ type, not a particular input.
