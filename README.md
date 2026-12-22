# cpp-yyjson

[![CI](https://github.com/yosh-matsuda/cpp-yyjson/actions/workflows/tests.yml/badge.svg)](https://github.com/yosh-matsuda/cpp-yyjson/actions/workflows/tests.yml)
[![vcpkg](https://img.shields.io/vcpkg/v/cpp-yyjson)](https://yosh-matsuda.github.io/cpp-yyjson/installation/#vcpkg)

**[Documentation](https://yosh-matsuda.github.io/cpp-yyjson/) · [日本語ドキュメント](https://yosh-matsuda.github.io/cpp-yyjson/ja/)**

cpp-yyjson reads and writes JSON with ordinary C++20 types. A [plain aggregate](https://yosh-matsuda.github.io/cpp-yyjson/rules-structs/#reflection) needs no macros or registration, even when it contains vectors, maps or other structs.

**Get started with vcpkg.** In a project with `vcpkg.json`, run:

```sh
vcpkg add port cpp-yyjson
```

[Run your first example](https://yosh-matsuda.github.io/cpp-yyjson/quick-start/) with vcpkg or CMake FetchContent. Read a server configuration, change the port and write `{"host":"localhost","port":443}`.

[Add to a CMake project](https://yosh-matsuda.github.io/cpp-yyjson/installation/#add-the-library-to-cmake) · [Compare performance](#performance)

*   **Direct Read/Write:** `yyjson::read<T>(json)` can fill a struct as it parses the input. `yyjson::write(t)` can write straight to the output buffer. For [supported types and inputs](https://yosh-matsuda.github.io/cpp-yyjson/direct-read-write/#direct-reads-and-writes-or-a-dom), neither operation needs an intermediate JSON tree.
*   **Partially known JSON:** Keep the fields you know in C++ types and [store a variable payload as JSON](https://yosh-matsuda.github.io/cpp-yyjson/mixed/). For a fully dynamic document, `yyjson::read(json)` gives you a DOM with C++20 ranges.
*   **Validation and schemas:** Declare field constraints once. Use them to [check incoming JSON](https://yosh-matsuda.github.io/cpp-yyjson/annotations/) and [export a JSON Schema](https://yosh-matsuda.github.io/cpp-yyjson/schema-export/) for other applications.

cpp-yyjson builds on [yyjson](https://github.com/ibireme/yyjson). Both APIs share the same [conversion rules](#conversions-and-customization).

The chart compares cpp-yyjson, Glaze and reflect-cpp on seven documents and two short messages. Each library fills the same C++ structs. For cpp-yyjson, the chart compares [direct reads with building a DOM and calling `cast<T>()`](https://yosh-matsuda.github.io/cpp-yyjson/direct-read-write/#direct-vs-dom-timing).

![Read throughput into C++ types](docs/benchmark/images/typed_read_throughput.svg)

[Examples](#examples) · [Installation](#installation) · [Common tasks](#common-tasks) · [Documentation](#documentation)

## Examples

### Read and update a project

This program reads a project into plain structs, adds a release and a download count, and writes the updated JSON:

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>

struct Release
{
    std::string version;
    std::optional<std::string> notes;  // left out of the JSON when it has no value
};

enum class Status
{
    active,
    archived
};

struct Project
{
    std::string name;
    Status status;
    std::vector<Release> releases;
    std::map<std::string, int> downloads;
};

int main()
{
    auto project = yyjson::read<Project>(R"({
        "name": "cpp-yyjson",
        "status": "active",
        "releases": [{"version": "2.0.0", "notes": "new API"}],
        "downloads": {"linux": 120}
    })");

    project.releases.push_back({.version = "2.1.0", .notes = std::nullopt});
    project.downloads["macos"] = 40;

    std::cout << yyjson::write(project) << '\n';
    // -> {"name":"cpp-yyjson","status":"active","releases":[{"version":"2.0.0","notes":"new API"},{"version":"2.1.0"}],"downloads":{"linux":120,"macos":40}}
}
```

Compile-time reflection matches member names to JSON keys. The structs need no macros, base classes or registration. The writer uses the name of each enumerator and turns the map into a JSON object. It omits `notes` from the new release because the optional has no value.

### Locate a conversion error

If the JSON does not fit the target type, `yyjson::bad_cast` identifies the value by its JSON Pointer and position in the text. Each call below throws a separate exception:

```cpp
yyjson::read<Project>(R"({"name":"cpp-yyjson","status":"retired"})");
// bad_cast: the value is not one of the allowed values at /status (line 1, column 31, pos 30); reading Status
yyjson::read<Project>(R"({"name":"cpp-yyjson","downloads":{"linux":"120"}})");
// bad_cast: expected an integer, got a string at /downloads/linux (line 1, column 43, pos 42); reading int
```

### Validate input and export a schema

The annotations below set a minimum length for `email`, limit `age` to 13 through 150 and reject unknown keys. The reader rejects an age of 9. `yyjson::json_schema<Signup>()` uses the same rules to generate the schema:

```cpp
#include "cpp_yyjson_schema.hpp"  // json_schema; it includes cpp_yyjson.hpp

struct Signup
{
    std::string email;
    int age;
};

template <>
inline constexpr auto yyjson::annotations<Signup> =
    yyjson::annotate(yyjson::additional_properties(false),
                     yyjson::field("email", yyjson::min_length(3)),
                     yyjson::field("age", yyjson::minimum(13), yyjson::maximum(150)));

try
{
    yyjson::read<Signup>(R"({"email":"ann@example.com","age":9})");
}
catch (const yyjson::bad_cast& e)
{
    e.message();  // -> "the number is less than the minimum 13"
    e.path();     // -> "/age"
    e.keyword();  // -> "minimum"
}

std::cout << yyjson::json_schema<Signup>().write(yyjson::WriteFlag::PrettyTwoSpaces) << '\n';
// -> {
//      "$schema": "https://json-schema.org/draft/2020-12/schema",
//      "$defs": {
//        "Signup": {
//          "type": "object",
//          "properties": {
//            "email": {
//              "type": "string",
//              "minLength": 3
//            },
//            "age": {
//              "type": "integer",
//              "minimum": 13,
//              "maximum": 150
//            }
//          },
//          "required": [
//            "email",
//            "age"
//          ],
//          "additionalProperties": false
//        }
//      },
//      "$ref": "#/$defs/Signup"
//    }
```

`Signup` remains a plain aggregate. A server can report the [validation error](https://yosh-matsuda.github.io/cpp-yyjson/api-exceptions/#yyjsonbad_cast) to a client with `message()` without including C++ type names or input text.

The example describes the JSON that a client can send. The final `.write()` returns that schema as text. To describe the JSON your program sends, use `json_schema<T>(yyjson::write_direction)`.

One type can have [different input and output schemas](https://yosh-matsuda.github.io/cpp-yyjson/schema-overview/#read-or-write). For example, a server can accept a configuration without a port number but always include the port in its response. When the schemas differ, `yyjson::schema_collection` exports them to OpenAPI 3.1 as `Name-Input` and `Name-Output`. The test suite checks the generated schemas with a JSON Schema validator.

### Inspect a document with C++ ranges

The currency codes below are JSON keys. You can iterate over them with structured bindings, filter the rates with `std::views` and print them with `std::format`. A single `cast<T>` converts the whole object to a map:

```cpp
auto doc = yyjson::read(R"({"USD":1.17,"JPY":172.4,"GBP":0.87})");
auto rates = *doc.as_object();  // as_object() returns std::nullopt for JSON that is not an object

for (const auto& [currency, rate] : rates) std::cout << std::format("{}: {}\n", currency, rate);
// -> USD: 1.17
//    JPY: 172.4
//    GBP: 0.87

auto above_one = rates | std::views::filter([](const auto& kv) { return *kv.second.as_real() > 1.0; }) | std::views::keys;
// a view of the keys "USD" and "JPY"

auto table = rates.cast<std::map<std::string, double>>();  // the whole object as a C++ map
```

## Highlights

*   **Memory reuse:** For a sequence of messages, `read_into` can reuse string and vector capacity. `write(t, out)` can reuse the output string. The [server example](https://yosh-matsuda.github.io/cpp-yyjson/performance/#reuse-the-result-object-and-the-output-string) uses both in one loop.
*   **Replacement and partial updates:** `read_into` replaces the contents of an existing object. `merge_into` applies a [JSON Merge Patch](https://www.rfc-editor.org/rfc/rfc7396). It keeps omitted fields in objects it merges, but [replaces some values as a whole](https://yosh-matsuda.github.io/cpp-yyjson/api-functions/#values-replaced-as-a-whole).
*   **Unknown and missing keys:** By default, an ordinary struct ignores unknown keys and keeps the values from `T()` for missing fields. The [read policy](https://yosh-matsuda.github.io/cpp-yyjson/rules-policies/) `yyjson::strict` rejects missing keys without defaults, duplicate keys and `null` values that would count as missing. To reject unknown keys too, add `yyjson::reject_unknown_keys`. You can also close a struct or mark a field `yyjson::required`.
*   **Diagnostics:** `yyjson::bad_cast` reports the [path and position](https://yosh-matsuda.github.io/cpp-yyjson/rules-errors/#conversion-errors) of the offending value where available.
*   **Field validation:** [Constraints](https://yosh-matsuda.github.io/cpp-yyjson/rules-constraints/) include `yyjson::minimum`, `yyjson::pattern`, `yyjson::items` and `yyjson::one_of`. For `yyjson::pattern`, supply a regular expression engine through [`yyjson::pattern_matcher<>`](https://yosh-matsuda.github.io/cpp-yyjson/rules-formats/#pattern-matcher).
*   **Schema generation:** Export [JSON Schema](https://yosh-matsuda.github.io/cpp-yyjson/schema-overview/) 2020-12 for a C++ type or collect schemas for multiple types in OpenAPI 3.1 with `yyjson::schema_collection`.
*   **Editable documents:** Build `yyjson::object` and `yyjson::array` from containers or initializer lists. Add object members with `emplace` and array elements with `emplace_back`.

## Installation

**[Install with vcpkg](https://yosh-matsuda.github.io/cpp-yyjson/installation/#vcpkg):** In a manifest project, run `vcpkg add port cpp-yyjson`. For the optional code generator, use `vcpkg add port "cpp-yyjson[codegen]"` instead. Configure CMake with the vcpkg toolchain, call `find_package(cpp_yyjson CONFIG REQUIRED)` and link `cpp_yyjson::cpp_yyjson`.

### Build from source

Add the following to your CMake project after defining `my_app`. By default, CMake builds the [bundled backend](#bundled-backend) as a static library. The `cpp_yyjson::cpp_yyjson` target supplies the headers and links the backend:

```cmake
include(FetchContent)
FetchContent_Declare(cpp_yyjson
    GIT_REPOSITORY https://github.com/yosh-matsuda/cpp-yyjson.git
    GIT_TAG v2.7.0
    GIT_SHALLOW TRUE
    GIT_SUBMODULES "")
FetchContent_MakeAvailable(cpp_yyjson)

target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)
cpp_yyjson_enable_lto(my_app)  # optional: optimize the backend together with my_app
```

`GIT_SHALLOW` limits the Git history. `GIT_SUBMODULES ""` skips the benchmark data. Together they reduce the download from about 400 MB to 5 MB. As a subproject, cpp-yyjson does not build tests by default.

For a local clone or an installed package, replace the `FetchContent` block with one of these commands:

```cmake
add_subdirectory(<PATH_TO_CLONE_DIR>/cpp-yyjson ${CMAKE_CURRENT_BINARY_DIR}/cpp-yyjson)
# or
find_package(cpp_yyjson CONFIG REQUIRED)
```

Keep `target_link_libraries` in both cases. Only `FetchContent` and `add_subdirectory` define `cpp_yyjson_enable_lto()`, so omit that call with `find_package`. It enables link-time optimization in the `Release` and `RelWithDebInfo` configurations only.

### External yyjson and manual builds

From 2.7, the bundled SIMD backend can coexist with upstream yyjson. Keep the default if another library uses yyjson. To use upstream yyjson for cpp-yyjson too, install it and configure cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`.

Without CMake, copy `cpp_yyjson.hpp` and the `cpp_yyjson` directory from `include`. For [JSON Schema](https://yosh-matsuda.github.io/cpp-yyjson/schema-overview/) output, also copy `cpp_yyjson_schema.hpp`. With MSVC, enable `/Zc:preprocessor`. Choose one backend:

*   **Bundled:** Copy `include/yyjson_simd.h`, compile `src/yyjson_simd.c` as C and link the resulting object file into your program.
*   **External:** Define `CPPYYJSON_USE_BUNDLED_YYJSON=0` for every translation unit that uses cpp-yyjson. Use the installed yyjson headers and link your program against that library.

If your program also includes `<field_reflection.hpp>`, configure with `-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF`. cpp-yyjson then uses that [external package](https://yosh-matsuda.github.io/cpp-yyjson/api-build/#external-field-reflection), version 1.2.0 or later.

When upgrading from 2.6, remove only the old bundled copy of `yyjson.h` from your include path. Rebuild all consumers with the same backend. Use `yyjson::allocator` for its allocator type and `CPPYYJSON_BACKEND_VERSION_HEX` for its version.

### Requirements

*   C++20 compiler with range support
    *   GCC 13-16
    *   LLVM 17-22
    *   AppleClang 16 (Xcode 16.2), 17 (Xcode 26.3), and 21 (Xcode 26.6)
    *   MSVC `cl` and `clang-cl` on `windows-2022` and `windows-2025`
*   GCC 16 also supports [C++26 reflection](https://yosh-matsuda.github.io/cpp-yyjson/rules-structs/#reflection) with `-std=c++26 -freflection`. This supports structs with base classes or more than 100 fields. You can annotate members and types directly, for example with `[[=yyjson::rename("@context")]]`.
*   For the [bundled backend](#bundled-backend), you need a C compiler. For an external backend, use [yyjson](https://github.com/ibireme/yyjson) 0.6.0 or later. With versions before 0.12.0, `read<T>` and `write` build an intermediate document.

On `windows-2022`, MSVC 19.44 (STL 14.44.35207) reported C2131 during constant evaluation of schema checks in a Debug build with iterator debugging. The program used validated reads and writes with a generated model whose structs had `extra_keys` maps. The Windows test suite uses Release.

### CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `CPPYYJSON_ENABLE_AVX2` | `OFF`, but `ON` when `CPPYYJSON_BUILD_BENCH=ON` on x86-64 | `ON` compiles the backend with AVX2 in addition to SSE2; the binary then requires an AVX2-capable CPU. |
| `CPPYYJSON_USE_BUNDLED_YYJSON` | `ON` | `OFF` uses an external yyjson package instead of the bundled backend. |
| `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION` | `ON` | `OFF` uses an external field-reflection package instead of the bundled header. |
| `CPPYYJSON_BUILD_CODEGEN` | `OFF` | `ON` builds the optional [`cpp-yyjson-codegen` CLI](https://yosh-matsuda.github.io/cpp-yyjson/schema-codegen/#build-the-cli) for JSON Schema and OpenAPI input. |
| `CPPYYJSON_READER_DEPTH_LIMIT`, `CPPYYJSON_WRITER_DEPTH_LIMIT` | Empty (no limit) | Set the yyjson [compile-time options](https://ibireme.github.io/yyjson/doc/doxygen/html/building-and-testing.html#compile-time-options) `YYJSON_SIMD_READER_DEPTH_LIMIT` and `YYJSON_SIMD_WRITER_DEPTH_LIMIT` of the bundled backend. With `CPPYYJSON_USE_BUNDLED_YYJSON=OFF`, these options stop the configuration with an error. |
| `CPPYYJSON_DISABLE_FILE` | `OFF` | `ON` sets the yyjson compile-time option `YYJSON_SIMD_DISABLE_FILE` of the bundled backend. With `CPPYYJSON_USE_BUNDLED_YYJSON=OFF`, this option stops the configuration with an error. |
| `CPPYYJSON_DISABLE_HUGE_PAGES` | `OFF` | `ON` turns off the huge pages of the bundled backend. With `CPPYYJSON_USE_BUNDLED_YYJSON=OFF`, this option stops the configuration with an error. |
| `CPPYYJSON_RECURSION_DEPTH_LIMIT` | Empty (256) | Limits how deeply values of [recursive types](https://yosh-matsuda.github.io/cpp-yyjson/rules-recursive/#recursive-types) are read. `0` removes the limit. |

[Build configuration](https://yosh-matsuda.github.io/cpp-yyjson/api-build/) covers link-time optimization, the options with an external yyjson and building this repository.

<a id="how-do-i"></a>

## Common tasks

| Task | Use |
| --- | --- |
| [Read JSON into a struct and write it back](https://yosh-matsuda.github.io/cpp-yyjson/quick-start/#1-read-and-write-a-struct) | `read<T>(json)`, `write(t)` |
| [Read a JSON file](https://yosh-matsuda.github.io/cpp-yyjson/files-and-formats/#read-a-json-file-into-a-struct) | read the file into a string, then `read<T>` |
| [Use a JSON key other than the member name](https://yosh-matsuda.github.io/cpp-yyjson/field-names-and-defaults/#rename-a-json-key) | `yyjson::rename` in `yyjson::annotations<T>` |
| [Find the value that failed](https://yosh-matsuda.github.io/cpp-yyjson/validation-and-errors/#locate-a-bad-value) | `bad_cast::path()`, `bad_cast::position()` |
| [Choose a variant alternative by a `"type"` member](https://yosh-matsuda.github.io/cpp-yyjson/cpp-type-conversions/#select-a-variant-by-a-tag) | a `std::variant` with `yyjson::internal_tag` |
| [Convert a type of another library, such as a date](https://yosh-matsuda.github.io/cpp-yyjson/cpp-type-conversions/#convert-a-time-point-to-seconds) | a translator, `yyjson::caster<T>` |
| [Look up values in JSON of unknown shape](https://yosh-matsuda.github.io/cpp-yyjson/explore-and-edit-json/#look-up-a-key) | `read(json)` and the DOM |
| [Apply a partial update](https://yosh-matsuda.github.io/cpp-yyjson/updates-and-memory-reuse/#replace-or-patch) | `merge_into(json, t)` |
| [Reject unknown, missing or repeated keys](https://yosh-matsuda.github.io/cpp-yyjson/rules-policies/) | `yyjson::reject_unknown_keys`, `yyjson::reject_missing_keys`, `yyjson::reject_duplicates` |
| [Restrict the values of a field](https://yosh-matsuda.github.io/cpp-yyjson/validation-and-errors/#limit-string-lengths-and-numeric-ranges) | constraints, such as `yyjson::minimum`, in `yyjson::annotations<T>` |
| [Describe the JSON your program reads](https://yosh-matsuda.github.io/cpp-yyjson/schema-export/#generate-a-read-schema) | `yyjson::json_schema<T>()` |
| [Describe the JSON your program writes](https://yosh-matsuda.github.io/cpp-yyjson/schema-export/#describe-the-output) | `yyjson::json_schema<T>(yyjson::write_direction)` |
| [Generate C++ types from JSON Schema](https://yosh-matsuda.github.io/cpp-yyjson/schema-codegen/#choose-a-read-or-write-model) | `cpp-yyjson-codegen` with `--model=read` for incoming JSON or `--model=write` for outgoing JSON |
| [Export schemas for OpenAPI 3.1](https://yosh-matsuda.github.io/cpp-yyjson/schema-options/#openapi-and-schema-collections) | `yyjson::schema_collection` |

The [how-to guides](https://yosh-matsuda.github.io/cpp-yyjson/how-to/) include more examples. The FAQ lists [workarounds for unsupported operations](https://yosh-matsuda.github.io/cpp-yyjson/faq/#limitations).

## Data binding API

The data binding API can convert between JSON text and C++ types without building a document. Some types and read flags [require a document](https://yosh-matsuda.github.io/cpp-yyjson/api-functions/#direct-reads-and-the-fallback-to-a-document). This example uses the `Project` struct defined above:

```cpp
using namespace yyjson;

auto project = read<Project>(R"({"name":"cpp-yyjson","status":"active","releases":[],"downloads":{}})");

auto json = write(project);                       // a yyjson::json_string: a std::string_view that owns its buffer
auto pretty = write(project, WriteFlag::Pretty);  // indented
auto relaxed = read<Project>(R"({"name":"x","status":"active","releases":[],"downloads":{},})", ReadFlag::AllowTrailingCommas);

read_into(R"({"name":"y","status":"active","releases":[],"downloads":{"linux":1}})", project);  // reuses the memory of project
merge_into(R"({"status":"archived"})", project);  // a JSON Merge Patch: changes only "status"
```

The reader throws `yyjson::read_error` for invalid JSON. For valid JSON that does not fit the type, it throws `yyjson::bad_cast`. The [conversion error](https://yosh-matsuda.github.io/cpp-yyjson/rules-errors/#conversion-errors) distinguishes type mismatches from constraint violations.

To build a response from local variables, use [`emit_object` or `emit_array`](https://yosh-matsuda.github.io/cpp-yyjson/api-functions/#emit). You do not need a response struct or a custom caster.

```cpp
auto response = yyjson::emit_object([&](auto& out) {
    out.emplace("name", project.name);
    if (!project.downloads.empty()) out.emplace("downloads", project.downloads);
});
auto body = yyjson::write(response);
```

To send JSON to a stream or compressor in chunks, use [`write_to`](https://yosh-matsuda.github.io/cpp-yyjson/api-functions/#yyjsonwrite_to) instead of `write`:

```cpp
yyjson::write_to(response, [](std::string_view chunk) { std::cout << chunk; });
```

The view is valid only during the callback. A later error cannot retract bytes that the callback already received. With external yyjson before 0.12.0, `write_to` builds the full output before the first callback.

The [Quick start](https://yosh-matsuda.github.io/cpp-yyjson/quick-start/) shows how to read and write a struct. The guides cover [keys and fields](https://yosh-matsuda.github.io/cpp-yyjson/field-names-and-defaults/), [type conversions](https://yosh-matsuda.github.io/cpp-yyjson/cpp-type-conversions/), [error handling](https://yosh-matsuda.github.io/cpp-yyjson/validation-and-errors/) and [memory reuse](https://yosh-matsuda.github.io/cpp-yyjson/updates-and-memory-reuse/).

## DOM API

`read(json)` parses JSON into a read-only document. You can inspect its values and convert individual subtrees to C++ types. To build or edit JSON, use `yyjson::value`, `yyjson::array` or `yyjson::object`:

```cpp
using namespace yyjson;

auto doc = read(R"({"name":"cpp-yyjson","stars":42,"topics":["json","cpp"]})");
auto obj = *doc.as_object();  // as_*() returns std::optional
for (const auto& [key, value] : obj) std::cout << key << " = " << value.write() << '\n';

auto topics = cast<std::vector<std::string>>(obj["topics"]);  // any value converts to a C++ type
topics.push_back("c++20");

auto repo = object{{"name", "cpp-yyjson"}, {"stars", 43}, {"topics", topics}};
repo.emplace("archived", false);
std::cout << repo.write() << '\n';
// -> {"name":"cpp-yyjson","stars":43,"topics":["json","cpp","c++20"],"archived":false}
```

If the read-only object lacks `"topics"`, `obj["topics"]` throws `std::out_of_range`. Use `obj.contains("topics")` to check first. On a non-const `yyjson::object`, `operator[]` inserts a missing member.

Here `repo` [borrows the strings](https://yosh-matsuda.github.io/cpp-yyjson/api-lifetimes/#strings-that-a-mutable-document-is-built-from) in `topics`. Keep their storage alive at a stable address while `repo` uses it. To copy the strings instead, use `yyjson::copy_string`.

If you need the entire object as a C++ type, `read<T>` and `write` can skip the intermediate document. The Guide covers [JSON of any shape](https://yosh-matsuda.github.io/cpp-yyjson/explore-and-edit-json/). The [API reference](https://yosh-matsuda.github.io/cpp-yyjson/reference/#dom-classes) describes the DOM classes.

## Conversions and customization

Both APIs support nested combinations of these types:

*   numbers, `bool` and strings
*   [enumerations](https://yosh-matsuda.github.io/cpp-yyjson/rules-enums/#enumerations), by name or by integer
*   standard containers and maps
*   `std::optional` and smart pointers
*   `std::variant`, also [tagged](https://yosh-matsuda.github.io/cpp-yyjson/rules-tags/#tagged-variants) by a member, and tuples
*   aggregate structs, by [compile-time reflection](https://yosh-matsuda.github.io/cpp-yyjson/rules-structs/#reflection) or [`VISITABLE_STRUCT`](https://yosh-matsuda.github.io/cpp-yyjson/rules-structs/#visitable_struct)
*   [DOM values as fields](https://yosh-matsuda.github.io/cpp-yyjson/rules-dom/#json-values-as-fields)
*   any type with a [user-defined caster](https://yosh-matsuda.github.io/cpp-yyjson/rules-casters/)

Use [annotations](https://yosh-matsuda.github.io/cpp-yyjson/rules-fields/#annotations) to rename keys or enumerators, skip fields, tag variants, set defaults, require keys or constrain values. You can also represent a struct as an array or a single-field struct as the value of its field. Declare these settings in `yyjson::annotations<T>` or, with C++26 reflection, on the members and types themselves.

For a custom representation, a *translator* converts between your type and a type the library already handles. The concepts `yyjson::readable<T>` and `yyjson::writable<T>` check [conversion support](https://yosh-matsuda.github.io/cpp-yyjson/conversions/) at compile time.

## Performance

The benchmarks ran on an Intel Core i9-12900K with GCC 15.2. The executables used `-march=x86-64-v3` and link-time optimization. cpp-yyjson used the [bundled backend](#bundled-backend) with AVX2. The [benchmark report](https://yosh-matsuda.github.io/cpp-yyjson/benchmark-method/#machine-and-build) lists the library versions and build settings, including those of the prebuilt libraries.

`CPPYYJSON_ENABLE_AVX2` enables AVX2 only for the backend. To enable it in `cpp_yyjson.hpp` as well, compile your own code with AVX2 support, for example with `-march=x86-64-v3`.

### Data binding API vs. Glaze and reflect-cpp

cpp-yyjson, [Glaze](https://github.com/stephenberry/glaze) and [reflect-cpp](https://github.com/getml/reflect-cpp) read seven [yyjson_benchmark documents](https://github.com/ibireme/yyjson_benchmark#json-datasets) and two short messages into the same C++ structs. The write benchmark converts those structs back to JSON. Each cell shows the range of ratios across inputs: the other library's time divided by cpp-yyjson's time.

| Operation | vs. Glaze | vs. reflect-cpp |
| --- | --- | --- |
| Read into a new object: `read<T>` | 1.14 - 1.61x | 1.77 - 6.29x |
| Read into a reused object: `merge_into` | 1.13 - 1.64x | - |
| Write into a new string: `write(t)` | 1.16 - 2.55x | 1.71 - 6.26x |
| Write into a reused string: `write(t, out)` | 1.06 - 1.58x | - |

![Read throughput into C++ types](docs/benchmark/images/typed_read_throughput.svg)

![Write throughput from C++ types](docs/benchmark/images/typed_write_throughput.svg)

The reused-object row compares `merge_into` with Glaze because both keep the values of omitted fields. `read_into` resets them instead. A dash means the tested version of reflect-cpp had no equivalent interface for reuse.

The DOM rows in these charts include conversion to or from C++ structs. `read(json).cast<T>()` parses the document and allocates the struct's strings and vectors. The write benchmark builds a document from the struct before serialization. The [per-input results](https://yosh-matsuda.github.io/cpp-yyjson/benchmark-typed/) separate these operations from the [DOM comparison](#dom-api-vs-other-libraries) below.

The [quick start](https://yosh-matsuda.github.io/cpp-yyjson/quick-start/) uses the same `read<T>` and `write(t)` calls as the direct benchmarks. No special mode is required.

### DOM API vs. other libraries

This comparison covers cpp-yyjson, [yyjson](https://github.com/ibireme/yyjson), [simdjson](https://github.com/simdjson/simdjson), [RapidJSON](https://github.com/Tencent/rapidjson/) and [nlohmann-json](https://github.com/nlohmann/json) on ten [yyjson_benchmark documents](https://github.com/ibireme/yyjson_benchmark#json-datasets) from 0.1 MB to 66 MB. A read parses the document and visits every element. A write serializes an existing document. Each cell shows the range of time ratios relative to cpp-yyjson across the ten documents:

|       | vs. yyjson 0.12.0 | vs. simdjson | vs. RapidJSON | vs. nlohmann-json |
| ----- | ----------------- | ------------ | ------------- | ----------------- |
| Read  | 1.1 - 1.8x | 1.1 - 1.6x   | 1.4 - 4.7x    | 8.7 - 24x         |
| Write | 1.2 - 2.5x | 2.4 - 6.0x   | 3.2 - 9.8x    | 3.8 - 34x         |

![Read throughput per document](docs/benchmark/images/read_throughput.svg)

![Write throughput per document](docs/benchmark/images/write_throughput.svg)

The simdjson read uses On Demand for a single forward pass. The write uses `simdjson::to_string` on the DOM. See the [per-document results](https://yosh-matsuda.github.io/cpp-yyjson/benchmark-dom/) and [reproduction instructions](https://yosh-matsuda.github.io/cpp-yyjson/benchmark-method/#reproduce-the-results).

## Bundled backend

cpp-yyjson bundles the [prefixed build of the yyjson 0.13.0 fork](https://github.com/yosh-matsuda/yyjson/tree/7aa78853dbe96c57e1a9ce46158750fc812f7033/simd). Its C functions and types use `yyjson_simd_` instead of `yyjson_`. The C++ namespace remains `yyjson`.

The [DOM benchmark](#dom-api-vs-other-libraries) compared the bundled fork with AVX2 against the prebuilt yyjson 0.12.0 from vcpkg. The speed-ups include upstream changes between 0.12.0 and 0.13.0 and differences in build settings. They do not isolate the effect of each optimization.

| Workload | Why it is faster | Speed-up |
| --- | --- | --- |
| Reading `github_events` and `gsoc-2018`, with many or long strings | strings are scanned 16 or 32 bytes at a time with SSE2/AVX2 | 1.5 - 1.8x |
| Reading pretty-printed (indented) JSON | the indentation of each line is skipped in one step | 1.3 - 1.4x |
| Reading numbers | digits are read four at a time | 1.1x |
| Writing JSON with many or long strings | strings that need no escape are copied in blocks with SSE2/AVX2 | 1.4 - 2.5x |
| Writing floating-point numbers | `double` and `float` are converted to text with C ports of [xjb64 and xjb32](https://github.com/xjb714/xjb), faster shortest round-trip algorithms, which give the same text as yyjson | 1.2 - 1.3x |
| Reading or writing documents of tens of megabytes, on Linux | large blocks are backed by transparent huge pages, which saves most of the page faults | 1.5 - 1.8x |

For other workloads, read and write times were close to those of upstream yyjson. The SSE2 and AVX2 paths target x86-64. AVX2 requires a [build option](#cmake-options). On Linux with glibc, the backend requests transparent huge pages for blocks of 32 MiB or more.

To use the upstream yyjson instead, configure with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`.

## Documentation

*   Get started: [Quick start](https://yosh-matsuda.github.io/cpp-yyjson/quick-start/), [Installation](https://yosh-matsuda.github.io/cpp-yyjson/installation/), [Direct Read/Write](https://yosh-matsuda.github.io/cpp-yyjson/direct-read-write/), [Explore the DOM](https://yosh-matsuda.github.io/cpp-yyjson/dom/)
*   Performance: [Benchmarks](https://yosh-matsuda.github.io/cpp-yyjson/benchmarks/), [Measurement method](https://yosh-matsuda.github.io/cpp-yyjson/benchmark-method/), [Tuning](https://yosh-matsuda.github.io/cpp-yyjson/performance/)
*   [How-to guides](https://yosh-matsuda.github.io/cpp-yyjson/how-to/): [Updates and memory reuse](https://yosh-matsuda.github.io/cpp-yyjson/updates-and-memory-reuse/), [Validation and errors](https://yosh-matsuda.github.io/cpp-yyjson/validation-and-errors/), [Type conversions between C++ and JSON](https://yosh-matsuda.github.io/cpp-yyjson/cpp-type-conversions/)
*   [JSON Schema and code generation](https://yosh-matsuda.github.io/cpp-yyjson/schema-overview/): [Export a schema](https://yosh-matsuda.github.io/cpp-yyjson/schema-export/), [Generate C++ types](https://yosh-matsuda.github.io/cpp-yyjson/schema-codegen/)
*   Reference: [Symbol index](https://yosh-matsuda.github.io/cpp-yyjson/reference/), [Conversion rules](https://yosh-matsuda.github.io/cpp-yyjson/conversions/), [Validation rules](https://yosh-matsuda.github.io/cpp-yyjson/validation/)
*   Help: [FAQ](https://yosh-matsuda.github.io/cpp-yyjson/faq/), [Troubleshooting](https://yosh-matsuda.github.io/cpp-yyjson/troubleshooting/), [Upgrade to 2.7](https://yosh-matsuda.github.io/cpp-yyjson/upgrading/), [Earlier releases](https://yosh-matsuda.github.io/cpp-yyjson/upgrading/#upgrading-across-releases)

The Markdown sources are available in [English](docs/site/index.md) and [Japanese](docs/site-ja/index.md).

## License

cpp-yyjson uses the [MIT License](LICENSE). The bundled backend in `src/yyjson_simd.c` and `include/yyjson_simd.h` derives from [yyjson](https://github.com/ibireme/yyjson), also under the MIT License. Its floating-point formatter is a C port of [xjb](https://github.com/xjb714/xjb), under the [Apache License 2.0](LICENSE-xjb).

## Author

Yoshiki Matsuda ([@yosh-matsuda](https://github.com/yosh-matsuda))
