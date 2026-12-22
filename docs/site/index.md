---
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.7**
{ .version }

# JSON for C++20

[Direct Read/Write](direct-read-write.md) can convert between JSON and C++ values without an intermediate tree. Use the [DOM](dom.md) to inspect and edit JSON without defining a struct.

You can also [combine both approaches](mixed.md). Use C++ types for the fields you know and keep fields whose format varies as JSON.

Built on [yyjson](https://github.com/ibireme/yyjson), a high-performance JSON library for C.
{ .credit }

[Quick start :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[Add to CMake](installation.md#add-the-library-to-cmake){ .md-button }
[Benchmarks](benchmarks.md){ .md-button }
{ .actions }

</div>

=== "Direct Read/Write"

    ```cpp
    struct Server
    {
        std::string host;
        int port = 80;
    };

    const auto input =
        R"({"host":"localhost","port":8080})";
    auto server = yyjson::read<Server>(input);
    server.port = 443;
    std::cout << yyjson::write(server);
    // {"host":"localhost","port":443}
    ```

=== "DOM"

    ```cpp
    const auto input =
        R"({"host":"localhost","port":8080})";
    auto doc = yyjson::read(input);
    auto edited = yyjson::object(doc);
    edited["port"] = 443;
    std::cout << edited.write();
    // {"host":"localhost","port":443}
    ```

    `read(input)` returns a read-only document. [Edit a copy](dom.md#inspect-the-original-and-edit-a-copy) to keep the original intact.

</div>

## Features { #what-do-you-want-to-do }

<div class="grid cards features" markdown>

-   :lucide-box: **Data binding without macros**

    For [aggregates](rules-structs.md#reflection) like `Server`, field names become JSON keys without registration. You can declare [only the fields you need](unknown-keys-and-values.md#read-selected-fields) and ignore the rest.

    [Nested structs](cpp-type-conversions.md#read-and-write-nested-structs) · [Rename fields](field-names-and-defaults.md#rename-a-json-key)

-   :lucide-braces: **C++ types and the DOM**
    { #how-much-of-the-document-do-you-need }

    Keep a field of variable shape as a `yyjson::value` inside a struct. Convert it later with `cast<T>()` or write it back as JSON.

    [Mix C++ and JSON](mixed.md) · [Keep unknown keys](unknown-keys-and-values.md#keep-unknown-keys)

-   :lucide-arrow-left-right: **Type conversions between C++ and JSON**

    Represent a struct as a JSON object or array. Define a custom conversion for a type or a single field.

    [Conversion options](cpp-type-conversions.md#choose-a-conversion) · [Write a caster](caster.md)

-   :lucide-recycle: **Memory reuse**

    Keep the result object and output string across calls. With the DOM API, you can reuse an allocator across documents.

    [Reuse buffers](quick-start.md#try-with-server) · [Reuse a DOM allocator](performance.md#reuse-an-allocator-with-the-dom-api)

-   :lucide-list-checks: **Data validation**

    Declare required fields and value ranges alongside the type. Use the JSON Pointer in a validation error to locate the invalid value.

    [Add constraints](annotations.md) · [Locate a bad value](validation-and-errors.md#locate-a-bad-value)

-   :lucide-file-code: **JSON Schema and code generation**

    Describe [input and output](schema-overview.md#read-or-write) with one C++ type. Or generate C++ types from JSON Schema or OpenAPI component schemas.

    [C++ to schema](schema-export.md) · [Schema to C++](schema-codegen.md)

</div>

## Performance { #performance }

=== "Read"

    The chart compares two ways to read JSON with cpp-yyjson: directly into a struct or through the DOM. Glaze and reflect-cpp read the same fields. Each call creates a new object. Taller bars mean higher throughput in GB/s.

    [![Read throughput for seven documents and two short messages](benchmark/images/typed_read_throughput.svg){ loading=lazy width=980 height=432 }](benchmark/images/typed_read_throughput.svg)

=== "Write"

    The chart compares two ways to write JSON with cpp-yyjson: directly from a struct or through the DOM. Glaze and reflect-cpp write the same fields. Each call creates a new output string. Taller bars mean higher throughput in GB/s.

    [![Write throughput for seven documents and two short messages](benchmark/images/typed_write_throughput.svg){ loading=lazy width=980 height=432 }](benchmark/images/typed_write_throughput.svg)

cpp-yyjson 2.7.0 · Intel Core i9-12900K · GCC 15.2 · [Measurement method](benchmark-method.md)

[Compare reads and writes](benchmarks.md) · [Tune performance](performance.md) · [When a read needs a DOM](read-paths.md)

## Documentation { #find-a-specific-answer }

[Quick start](quick-start.md) · [How-to guides](how-to.md) · [JSON Schema and code generation](schema-overview.md) · [API reference](reference.md)

[FAQ](faq.md) · [Troubleshooting](troubleshooting.md) · [Upgrade to 2.7](upgrading.md) · [Libraries and licenses](acknowledgements.md)
