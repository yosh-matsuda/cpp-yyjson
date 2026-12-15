# Field names, defaults and null

Use a field annotation to change a JSON key or omit a member. If you need to tell a missing key from `null`, [choose the field type first](#compare-missing-keys-and-null).

## Rename a JSON key

The JSON key `@id` is not a valid C++ name. Map it to `id` in both directions by defining `yyjson::annotations<Profile>` after the struct and before its first conversion.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Profile
{
    int id;
};

template <>
inline constexpr auto yyjson::annotations<Profile> =
    yyjson::annotate(yyjson::field("id", yyjson::rename("@id")));

int main()
{
    auto profile = yyjson::read<Profile>(R"({"@id":42})");
    std::cout << profile.id << '\n';
    std::cout << yyjson::write(profile) << '\n';
}
```

```text
42
{"@id":42}
```

`field` takes the C++ member name. `rename` replaces the JSON key; it does not add a second spelling that the reader accepts.

## Map snake_case to camelCase

There is no global naming policy. Rename just the fields whose names differ. Here `id` needs no annotation.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Profile
{
    int id;
    std::string first_name;
    std::string last_name;
};

template <>
inline constexpr auto yyjson::annotations<Profile> = yyjson::annotate(
    yyjson::field("first_name", yyjson::rename("firstName")),
    yyjson::field("last_name", yyjson::rename("lastName")));

int main()
{
    Profile profile{42, "Ada", "Lovelace"};
    std::cout << yyjson::write(profile) << '\n';
}
```

```json
{"id":42,"firstName":"Ada","lastName":"Lovelace"}
```

Each JSON key must be unique. If two fields end up with the same key, the conversion fails to compile.

## Skip a member

Use `yyjson::skip` for local state that should neither come from the input nor appear in the output.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Profile
{
    int id;
    bool cached = false;
};

template <>
inline constexpr auto yyjson::annotations<Profile> =
    yyjson::annotate(yyjson::field("cached", yyjson::skip));

int main()
{
    auto profile = yyjson::read<Profile>(R"({"id":42,"cached":true})");
    std::cout << std::boolalpha << profile.cached << '\n';
    std::cout << yyjson::write(profile) << '\n';
}
```

```text
false
{"id":42}
```

The reader treats `cached` as an unknown key. By default it ignores the key and the field keeps its initializer. With [`reject_unknown_keys`](direct-read-write.md#reject-unexpected-input), this input throws `yyjson::bad_cast`.

## Compare missing keys and null

Read `{}` or `{"limit":null}` into a `Settings` struct with one field, `limit`. Each cell shows the **C++ state → output value** with no read policies. “Omitted” means `write` produces `{}`. A `bad_cast` means the read fails.

| Field | Missing key | Explicit `null` |
| --- | --- | --- |
| Initializer only | `3` → `3` | `bad_cast` |
| With [`default_`](#supply-a-default-for-a-missing-key) | `3` → omitted | `bad_cast` |
| [`optional`](#omit-an-empty-optional-field) | Empty → omitted | Empty → omitted |
| [`optional` of `nullable`](#preserve-an-explicit-null) | Empty → omitted | Inner empty → `null` |

The first two rows both start with an integer value of `3`. Under `strict`, an initializer alone does not allow omission, but `default_` does. The last two rows use optional fields without initializers. Both allow omission under `strict`. All four preserve `{"limit":0}` because zero is a value.

## Supply a default for a missing key

An initializer such as `int limit = 3` supplies the value when an ordinary read finds no key. Add `yyjson::default_` if a [strict read](direct-read-write.md#reject-unexpected-input) should also accept a missing key.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Settings
{
    int limit = 3;
};

template <>
inline constexpr auto yyjson::annotations<Settings> =
    yyjson::annotate(yyjson::field("limit", yyjson::default_));

int main()
{
    auto settings = yyjson::read<Settings>("{}", yyjson::strict);
    std::cout << settings.limit << '\n';
    std::cout << yyjson::write(settings) << '\n';
    std::cout << yyjson::write(settings, yyjson::emit_defaults) << '\n';
}
```

```text
3
{}
{"limit":3}
```

`write` omits a field equal to its declared default, even if the input explicitly supplied `3`. Use `emit_defaults` to include it. A default does not make `null` a valid integer. To reject a missing key even without `strict`, [mark the field as required](validation-and-errors.md#require-one-field).

## Use a different default for JSON input

Local jobs start with no retries, but older configuration files assume three retries when the key is absent. `default_from` lets you preserve that file format without changing what `Job{}` means in C++.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Job
{
    int retries = 0;
};

int file_default() { return 3; }

template <>
inline constexpr auto yyjson::annotations<Job> =
    yyjson::annotate(yyjson::field("retries", yyjson::default_from<file_default>));

int main()
{
    auto loaded = yyjson::read<Job>("{}", yyjson::strict);
    std::cout << loaded.retries << '\n';
    std::cout << yyjson::write(loaded) << '\n';
    std::cout << yyjson::write(Job{}) << '\n';
}
```

```text
3
{}
{"retries":0}
```

The writer omits `3` but must send `0` to override the file default. Use a function that always returns the same value: the library can cache it for comparison. If the two defaults should agree, prefer [`default_`](#supply-a-default-for-a-missing-key).

## Omit an empty optional field

Use `std::optional<int>` without an initializer when a missing key and `null` should both mean “no limit”. With `yyjson::strict`, a missing key is still allowed but `null` is rejected. To keep `null` as a distinct value, [use an optional of `nullable`](#preserve-an-explicit-null).

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>

struct Settings
{
    std::optional<int> limit;
};

int main()
{
    auto settings = yyjson::read<Settings>(R"({"limit":null})");
    std::cout << yyjson::write(settings) << '\n';
    settings.limit = 0;
    std::cout << yyjson::write(settings) << '\n';
}
```

```text
{}
{"limit":0}
```

An empty optional is omitted as an object field. In an array, its position is preserved as `null`.

## Preserve an explicit null

Use `std::optional<yyjson::nullable<int>>` when the caller can leave the limit unspecified, clear it explicitly or set a number. The outer optional records whether the key was present. The inner `nullable` records whether it held a number.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>

struct Settings
{
    std::optional<yyjson::nullable<int>> limit;
};

int main()
{
    const char* inputs[] = {"{}", R"({"limit":null})", R"({"limit":0})"};
    for (auto input : inputs)
    {
        auto settings = yyjson::read<Settings>(input);
        if (!settings.limit)
            std::cout << "missing";
        else if (!settings.limit->has_value())
            std::cout << "null";
        else
            std::cout << settings.limit->value();
        std::cout << " -> " << yyjson::write(settings) << '\n';
    }
}
```

```text
missing -> {}
null -> {"limit":null}
0 -> {"limit":0}
```

These [three states](#compare-missing-keys-and-null) describe `read<Settings>`. With [`merge_into`](direct-read-write.md#replace-or-patch), a missing key keeps the current value and `null` resets this field to an empty optional.
