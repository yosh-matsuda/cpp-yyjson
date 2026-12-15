# Explore and edit the DOM

Suppose a server configuration contains a `tags` array that your program knows nothing about. You want to change the port and keep everything else. Read the JSON as a **document** (DOM), a tree of JSON values, so you do not have to declare a field for every key.

## Inspect the original and edit a copy

Replace `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run) with this program:

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({
        "host": "localhost",
        "port": 8080,
        "tags": ["web", "prod"]
    })";
    auto doc = yyjson::read(input);
    auto object = doc.as_object();
    if (!object)
    {
        std::cerr << "Expected a configuration object\n";
        return 1;
    }

    for (const auto& [key, value] : *object)
        std::cout << key << " = " << value.write() << '\n';

    auto edited = yyjson::object(doc);
    edited["port"] = 443;
    std::cout << edited.write() << '\n';
}
```

Build and run. The first three lines show the original members. The last line still includes both tags:

```text
host = "localhost"
port = 8080
tags = ["web","prod"]
{"host":"localhost","port":443,"tags":["web","prod"]}
```

The output shows `host` without quotes but keeps the quotes around `"localhost"`. The loop prints the key as text and the value as JSON. To right-align the keys, add `#include <format>`. Replace the output statement inside the loop with this [formatted output](api-references.md#stdformat-support):

```cpp
std::cout << std::format("{:>8} = {}", key, value) << '\n';
```

## Read-only documents and editable copies { #why-make-a-copy }

`yyjson::read(input)` without a template argument returns an immutable document. `as_object()` returns an empty optional if the root is not an object. Once you know it is an object, you can iterate over its members without converting them to C++ types.

`yyjson::object(doc)` copies the object into a mutable one. Assigning to `edited["port"]` replaces the value or adds the key if it was missing. The original document stays unchanged.

If only one field varies in shape, you can [keep that field as JSON inside a struct](mixed.md). To capture arbitrary extra keys in a map, use [`extra_keys`](unknown-keys-and-values.md#keep-unknown-keys).

For [key lookup, traversal and editing recipes](explore-and-edit-json.md), start with the lookup table. In particular, `find()` never inserts a missing key.

If you already have a buffer, you can [write the edited document into it](dom-memory.md#write-into-an-existing-buffer) or [parse a disposable input in situ](dom-memory.md#parse-in-situ). For the tree itself, [choose a DOM allocator](dom-memory.md#choose-a-dom-allocator).
