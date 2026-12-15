---
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.6**
{ .version }

# JSON for C++20

Read and write JSON with C++ structs, vectors and enums. A [plain aggregate](rules-structs.md#reflection) like `Server` needs no macros or registration. [Direct Read/Write](direct-read-write.md) can skip the intermediate DOM in both directions.

Built on [yyjson](https://github.com/ibireme/yyjson), a high-performance JSON library for C.
{ .credit }

[Try it :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[Add to CMake](installation.md#add-the-library-to-cmake){ .md-button }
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

-   :lucide-zap: **Read and write JSON faster**

    Convert between JSON and C++ values without an intermediate DOM. For repeated calls, reuse the result object and output buffer.

    [Direct Read/Write](direct-read-write.md) · [Timings](direct-read-write.md#direct-vs-dom-timing) · [Reuse storage](quick-start.md#try-with-server)

-   :lucide-list-checks: **Validate input**

    Require fields, limit values to a range and locate the field that failed a check.

    [Add constraints](annotations.md) · [Report errors](validation-and-errors.md#locate-a-bad-value)

-   :lucide-braces: **Work with JSON of unknown shape**

    Inspect and edit a document without defining a struct. If only one field varies, keep that field as JSON.

    [Edit a document](dom.md) · [Mix C++ and JSON](mixed.md)

-   :lucide-file-code: **Generate C++ types or schemas**

    Describe [what your program accepts and what it sends](schema-overview.md#read-or-write) with one C++ type. Or generate types from JSON Schema or OpenAPI component schemas.

    [C++ to schema](schema-export.md) · [Schema to C++](schema-codegen.md)

</div>

[All how-to guides :lucide-arrow-right:](how-to.md)

## Data to keep when reading JSON { #how-much-of-the-document-do-you-need }

*   **A few fields:** [Declare only the fields you need](unknown-keys-and-values.md#read-selected-fields) in your struct. By default, the reader ignores other keys.
*   **Only the payload varies:** Use a C++ type for the outer object. [Keep the payload as JSON](mixed.md) until you know how to interpret it.
*   **Every key, including future additions:** [Store extra keys and their values in a map](unknown-keys-and-values.md#keep-unknown-keys) so you can write them back.

## Index and related topics { #find-a-specific-answer }

[Symbol index](reference.md) · [Schema or C++ first?](schema-overview.md) · [Troubleshooting](troubleshooting.md) · [Upgrade to 2.6](upgrading.md) · [Libraries and licenses](acknowledgements.md)
