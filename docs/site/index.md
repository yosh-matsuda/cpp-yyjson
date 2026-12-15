---
title: Overview
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.6**
{ .version }

# JSON for C++20

[Read JSON into a plain struct](direct-read-write.md), change a field and write it back. Member names become JSON keys. No macros or registration needed.

Built on [yyjson](https://github.com/ibireme/yyjson), a high-performance JSON library for C.
{ .credit }

[Quick start :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[How-to guides](how-to.md){ .md-button }
[Benchmarks](benchmarks.md){ .md-button }
{ .actions }

</div>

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

</div>

## Common tasks { #what-do-you-want-to-do }

<div class="grid cards" markdown>

-   :lucide-braces: **Edit arbitrary JSON**

    Change a server's port without dropping settings your program doesn't recognize.

    [Explore and edit the DOM](dom.md)

-   :lucide-list-checks: **Validate input**

    Require a field, limit its range and report exactly which value failed.

    [Add constraints](annotations.md) · [Report errors](validation-and-errors.md#locate-a-bad-value)

-   :lucide-file-code: **Start with a schema**

    Generate C++ types from a supported JSON Schema or from OpenAPI component schemas.

    [JSON Schema](schema-codegen.md#json-schema-input) · [OpenAPI 3.0 or 3.1](schema-codegen.md#openapi-component-schemas)

-   :lucide-file-output: **Publish a schema**

    Export separate schemas for the JSON a C++ type accepts and the JSON it produces.

    [Export JSON Schema](schema-export.md) · [OpenAPI 3.1](schema-export.md#build-openapi-31-components)

</div>

## Data to keep when reading JSON { #how-much-of-the-document-do-you-need }

*   **A few fields:** [Declare only the fields you need](unknown-keys-and-values.md#read-selected-fields) in your struct. By default, the reader ignores other keys.
*   **Only the payload varies:** Use a C++ type for the outer object. [Keep the payload as JSON](mixed.md) until you know how to interpret it.
*   **Every key, including future additions:** [Store extra keys and their values in a map](unknown-keys-and-values.md#keep-unknown-keys) so you can write them back.

## Index and related topics { #find-a-specific-answer }

[Symbol index](reference.md) · [Schema or C++ first?](schema-overview.md) · [Troubleshooting](troubleshooting.md) · [Upgrade to 2.6](upgrading.md) · [Libraries and licenses](acknowledgements.md)
