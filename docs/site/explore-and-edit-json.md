# Explore and edit JSON

Looking up a missing key can change a document. `yyjson::read` gives you a read-only tree. After you [make an editable copy](#edit-an-independent-copy), `operator[]` on a non-const object inserts missing keys.

## Choose a lookup

| Operation on an object | If the key is missing |
| --- | --- |
| `contains(key)` | Returns `false` |
| [`find(key)`](#look-up-a-key) | Returns `end()` |
| `obj[key]` on a read-only object | Throws `std::out_of_range` |
| [`obj[key]` on a mutable, non-const object](#add-change-or-remove-a-member) | Inserts the key with value `null` |

## Look up a key

Use `find` to distinguish a missing key from a value of the wrong type without inserting anything. Here `as_uint()` accepts a nonnegative integer, including zero.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const char* inputs[] = {"{}", R"({"port":"80"})", R"({"port":80})"};
    for (auto input : inputs)
    {
        auto doc = yyjson::read(input);
        auto obj = doc.as_object();
        if (!obj)
        {
            std::cout << "not an object\n";
            continue;
        }
        auto it = obj->find("port");
        if (it == obj->end())
            std::cout << "missing\n";
        else if (auto port = (*it).second.as_uint())
            std::cout << *port << '\n';
        else
            std::cout << "not an unsigned integer\n";
    }
}
```

```text
missing
not an unsigned integer
80
```

`as_uint()` checks the integer range, not whether the port is valid. To enforce a port range, [add constraints](validation-and-errors.md#limit-string-lengths-and-numeric-ranges). Each key lookup scans the object; use one `find` instead of `contains` followed by `operator[]` when you also need the value.

## Handle several kinds of JSON value

Suppose a lookup accepts either a numeric ID or a user name. With `inspect` you can handle each kind directly without converting the input to a common type. The string `"42"` remains a name, distinct from the number `42`.

```cpp
#include "cpp_yyjson.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>

int main()
{
    auto doc = yyjson::read(R"([42,"42",false])");
    auto items = doc.as_array().value();
    for (const auto& item : items)
    {
        item.inspect(yyjson::overloaded{
            [](std::uint64_t id) { std::cout << "id: " << id << '\n'; },
            [](std::string_view name) { std::cout << "name: " << name << '\n'; },
            [](const auto&) { std::cout << "unsupported\n"; }
        });
    }
}
```

```text
id: 42
name: 42
unsupported
```

The visitor accepts only nonnegative integers as IDs. To accept negative integers too, add a `std::int64_t` overload. The name borrows the document's storage. If you read [numbers as raw text](files-and-formats.md#preserve-integers-larger-than-64-bits), check `is_raw()` **before** calling `inspect`: the [visitor has no raw-number alternative](api-dom.md#type-inspection).

For one expected kind, a single `as_*` call is simpler. To keep a typed result after the document is gone, consider [reading a variant](recursive-and-variant-types.md#choose-between-untagged-alternatives).

## Walk every value

Objects and arrays are ranges. The recursive function `walk` visits each container and prints scalar values in document order.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

void walk(yyjson::reader::const_value_ref value)
{
    if (auto object = value.as_object())
    {
        for (const auto& member : *object)
            walk(member.second);
    }
    else if (auto array = value.as_array())
    {
        for (const auto& item : *array)
            walk(item);
    }
    else
    {
        std::cout << value.write() << '\n';
    }
}

int main()
{
    auto doc = yyjson::read(R"({"ports":[80,443],"tls":{"cert":null}})");
    walk(doc);
}
```

```text
80
443
null
```

Keep the owning document alive. In C++20, store the optional returned by `as_array()` or `as_object()` before iterating over its contents. The recursive example assumes a bounded nesting depth; use an explicit stack for deeply nested documents.

## Edit an independent copy

Construct a mutable object from a read-only document to copy the tree, including nested arrays.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    auto original = yyjson::read(R"({"ports":[80]})");
    auto edited = yyjson::object(original);
    edited["ports"].as_array().value().emplace_back(443);
    std::cout << original.write() << '\n';
    std::cout << edited.write() << '\n';
}
```

```text
{"ports":[80]}
{"ports":[80,443]}
```

Here the input is known to contain an array. For arbitrary input, [check the key and type first](#look-up-a-key). Copying a mutable object with `auto other = edited;` shares its document. For an independent copy of that object, use `yyjson::object other{yyjson::writer::const_object_ref(edited)};`.

## Add, change or remove a member

Use `try_emplace` to supply a value only if a key is missing. Assign through `operator[]` to set it unconditionally.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    yyjson::object server{{"port", 80}, {"debug", true}};
    server.try_emplace("port", 8080);
    server.try_emplace("host", "localhost");
    std::cout << server.write() << '\n';
    server["port"] = 443;
    server.erase("debug");
    std::cout << server.write() << '\n';
}
```

```text
{"port":80,"debug":true,"host":"localhost"}
{"port":443,"host":"localhost"}
```

`emplace` can add a duplicate key. `erase` removes every member with that name. For updates to a C++ struct rather than a DOM object, see [Replacement and partial updates](direct-read-write.md#replace-or-patch).

## Build JSON without a struct

Use `empty_array` to create a child array and append to it in place. Use `copy_string` when a source string may change or go out of scope before the document.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

int main()
{
    yyjson::object server;
    std::string host = "localhost";
    server.emplace("host", host, yyjson::copy_string);
    host.clear();

    auto ports = server.emplace("ports", yyjson::empty_array);
    ports.emplace_back(80);
    ports.emplace_back(443);
    std::cout << server.write() << '\n';
}
```

```json
{"host":"localhost","ports":[80,443]}
```

Without `copy_string`, the document would refer to the characters of the lvalue `host`. String literals live for the entire program. See [string lifetimes](api-lifetimes.md#strings-that-a-mutable-document-is-built-from).

## Compare two JSON values

Use `==` on the values, not on the text returned by `write()`. Object key order does not matter. Array order does.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    auto a = yyjson::read(R"({"id":1,"ports":[80,443]})");
    auto b = yyjson::read(R"({"ports":[80,443],"id":1.0})");
    auto c = yyjson::read(R"({"id":1,"ports":[443,80]})");
    std::cout << std::boolalpha << (a == b) << '\n' << (a == c) << '\n';
}
```

```text
true
false
```

`1` and `1.0` represent the same number exactly. You can also [compare an immutable value with a mutable one](api-references.md#comparison). If a struct has a `yyjson::object` member, defining `operator==` with `= default` compares that member by content.

## Print a DOM value

Stream `value.write()` to print JSON by itself. Use `std::format` to embed a value in a message.

```cpp
#include "cpp_yyjson.hpp"
#include <format>
#include <iostream>

int main()
{
    auto doc = yyjson::read(R"({"host":"localhost"})");
    std::cout << doc.write() << '\n';
    std::cout << std::format("Server: {}", doc) << '\n';
}
```

```text
{"host":"localhost"}
Server: {"host":"localhost"}
```

Both forms use compact JSON. For indentation, [pretty-print the document](files-and-formats.md#pretty-print-json).
