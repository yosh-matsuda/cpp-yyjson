# Unknown keys and values

A new key can be a harmless addition, a setting you must preserve, or a typo. Choose how to handle it before reading the document: once a struct discards a key, writing that struct cannot bring it back.

## Extra keys: ignore, keep or reject { #ignore-keep-or-reject-extra-keys }

Suppose you need `owner.login`, but the server also sends `owner.id`. What should happen to `id`?

```json
{"owner":{"login":"ada","id":42}}
```

| Goal | Result for `id` |
| --- | --- |
| [Read only `login`](#read-selected-fields) | Ignored and absent from the output |
| [Keep extra keys](#keep-unknown-keys) | Stored in a map and written back under `owner` |
| [Reject extra keys](#reject-unknown-keys) | `bad_cast` at `/owner/id` |

If **all the keys vary**, [read a map](#read-arbitrary-keys-into-a-map). If **one key has different kinds of values**, [keep that field as JSON](#keep-a-field-as-json). To edit a document without defining any structs, [use the DOM](dom.md).

## Read selected fields

Declare just the fields on the path to the value you need. By default, `read` ignores unknown keys at every level of these structs.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Owner
{
    std::string login;
};

struct Repo
{
    Owner owner;
};

int main()
{
    auto repo = yyjson::read<Repo>(
        R"({"owner":{"login":"ada","id":42}})");
    std::cout << repo.owner.login << '\n';
    std::cout << yyjson::write(repo) << '\n';
}
```

```text
ada
{"owner":{"login":"ada"}}
```

`write` only sees the C++ object. If you need to send `id` back to the server, [capture it during the read](#keep-unknown-keys). If its presence is an error, [reject it](#reject-unknown-keys).

## Keep unknown keys

Add a map to the struct **where the extra keys occur**. Here `id` is inside `owner`, so `Owner` needs the map, not `Repo`. Use `yyjson::value` as the mapped type to accept any JSON value.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

struct Owner
{
    std::string login;
    std::map<std::string, yyjson::value> extra;
};

template <>
inline constexpr auto yyjson::annotations<Owner> =
    yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));

struct Repo
{
    Owner owner;
};

int main()
{
    auto repo = yyjson::read<Repo>(
        R"({"owner":{"login":"ada","id":42}})");
    std::cout << repo.owner.extra.at("id").write() << '\n';
    repo.owner.login = "ada-l";
    std::cout << yyjson::write(repo) << '\n';
}
```

```text
42
{"owner":{"login":"ada-l","id":42}}
```

The map entries appear alongside `login`, not under a new `"extra"` key. The writer emits the extra keys after the declared fields in map order. Do not insert `"login"` into the map yourself: the name collision causes `write` to throw `std::invalid_argument`.

If you do not need to write the extra keys back, you can [ignore or reject them](#ignore-keep-or-reject-extra-keys). If there are no fixed fields, [read the whole object into a map](#read-arbitrary-keys-into-a-map).

## Accept keys with a prefix

An API accepts extension keys such as `x-region` but should reject a misspelled `region`. A catch-all `extra_keys` map would accept both. Instead, route just the matching keys into a map with `pattern_properties` and reject everything else with `reject_unknown_keys`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <regex>
#include <string>
#include <string_view>

template <>
struct yyjson::pattern_matcher<>
{
    std::regex expression;

    explicit pattern_matcher(std::string_view pattern)
        : expression(pattern.begin(), pattern.end()) {}

    bool operator()(std::string_view key) const
    {
        return std::regex_search(key.begin(), key.end(), expression);
    }
};

struct Service
{
    std::string name;
    std::map<std::string, std::string> extensions;
};

template <>
inline constexpr auto yyjson::annotations<Service> = yyjson::annotate(
    yyjson::field("extensions", yyjson::pattern_properties("^x-")));

int main()
{
    const char* inputs[] = {
        R"({"name":"api","x-region":"east"})",
        R"({"name":"api","region":"east"})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto service = yyjson::read<Service>(
                input, yyjson::reject_unknown_keys);
            std::cout << service.extensions.at("x-region") << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
east
/region: the object has a key that is not allowed
```

`regex_search` matches anywhere, so `^` anchors the prefix. Define the [matcher](rules-formats.md#pattern-matcher) in a shared header before using the annotations. To constrain **every key in a map** without routing keys to different fields, use [`property_names`](rules-constraints.md#uniqueness-positions-match-counts-and-key-names). If patterns overlap, [every matching pattern checks the value](validation.md#overlapping-patterns), even though only one field stores it.

## Reject unknown keys

Pass `yyjson::reject_unknown_keys` to `read<Repo>` to check the nested `Owner` as well as `Repo`. `yyjson::strict` alone accepts unknown keys.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Owner
{
    std::string login;
};

struct Repo
{
    Owner owner;
};

int main()
{
    const auto input = R"({"owner":{"login":"ada","id":42}})";
    try
    {
        auto repo = yyjson::read<Repo>(input, yyjson::reject_unknown_keys);
        std::cout << repo.owner.login << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
    }
}
```

```text
/owner/id: the object has a key that is not allowed
```

Keys handled by an [`extra_keys` map](#keep-unknown-keys) are accepted even with this policy. To reject missing or repeated keys too, [combine the policy with `strict`](direct-read-write.md#reject-unexpected-input).

## Read arbitrary keys into a map

When every key is a user name and every value is a score, the whole object is a map. You do not need an `extra_keys` annotation.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

int main()
{
    using Scores = std::map<std::string, int>;
    auto scores = yyjson::read<Scores>(R"({"ada":42,"lin":31})");
    for (const auto& [name, score] : scores)
        std::cout << name << ": " << score << '\n';
}
```

```text
ada: 42
lin: 31
```

The names can vary, but each score must convert to `int`. Use `std::map<std::string, yyjson::value>` if the values can also vary in shape. If some keys have dedicated C++ fields, [capture only the remaining keys](#keep-unknown-keys).

## Keep a field as JSON

The key `params` is known, but one method takes an array and another takes an object. Use a `yyjson::value` field to keep either shape while reading the method name as a string.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Request
{
    std::string method;
    yyjson::value params;
};

int main()
{
    const char* inputs[] = {
        R"({"method":"add","params":[1,2]})",
        R"({"method":"lookup","params":{"id":42}})"
    };
    for (auto input : inputs)
    {
        auto request = yyjson::read<Request>(input);
        std::cout << request.method << ": "
                  << request.params.write() << '\n';
    }
}
```

```text
add: [1,2]
lookup: {"id":42}
```

`params` [owns its JSON value](mixed.md#what-does-the-field-keep). It does not [capture extra keys](#keep-unknown-keys) alongside `method` and `params`. Once you recognize the method, you can [convert just its arguments](#convert-an-array-to-a-vector).

## Convert an array to a vector

Once you know the expected shape, call `cast<T>()` on the field. The vector below is a separate C++ value. Appending to it does not modify the JSON array.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Request
{
    std::string method;
    yyjson::value params;
};

int main()
{
    auto request = yyjson::read<Request>(
        R"({"method":"add","params":[1,2]})");
    auto numbers = request.params.cast<std::vector<int>>();
    numbers.push_back(3);
    std::cout << yyjson::write(numbers) << '\n';
    std::cout << yyjson::write(request) << '\n';
}
```

```text
[1,2,3]
{"method":"add","params":[1,2]}
```

If `params` is not an array or an element cannot convert to `int`, the cast throws `yyjson::bad_cast`. If you want to edit the [JSON field](#keep-a-field-as-json) itself, `request.params.as_array()` returns an optional reference to the mutable array. Check that it holds a value before calling `emplace_back` on the array.
