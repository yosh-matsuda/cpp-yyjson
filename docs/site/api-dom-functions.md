# Read and cast DOM values { #reading-and-casting-dom-values }

Use `read(text)` to keep a document for inspection or repeated conversions. Use [`read<T>(text)`](api-functions.md#yyjsonreadt) when you only need a C++ value. See [Explore and edit JSON](explore-and-edit-json.md) for lookup, traversal and editing examples.

## `yyjson::read`

Returns the [root value](api-dom.md#yyjsonreadervalue) of an immutable document. Brackets in the signatures mark optional arguments, in call order.

```cpp
yyjson::reader::value read(std::string_view json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(const std::string& json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(const char* json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(std::string& json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(char* json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
```

*   `len` limits parsing to the first `len` bytes. If omitted, the parser uses the full string or view, or the length up to the first NUL for a pointer.
*   `alc` is one of the [allocators](api-allocators.md#allocators). Without it, `read` uses the default allocator of yyjson.
*   `flag` is a combination of [`ReadFlag`](api-options.md#yyjsonreadflag) values.

`read` checks `len` only for a `std::string` and a `std::string_view`. For a `char*` or a `const char*`, the string must hold at least `len` bytes.

`alc` can be a temporary `dynamic_allocator` or `pool_allocator`, because the document keeps their memory alive. A `stack_pool_allocator` or an `yyjson::allocator` must be a variable that outlives the document. A temporary of either is a compile error.

### In-place parsing

See [Parse in situ](dom-memory.md#parse-in-situ) for a complete example with a padded `std::string` and multiple flags.

[`ReadFlag::ReadInsitu`](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html#yyjson_read_insitu) lets yyjson modify the input and store pointers into it. Pass writable storage (`std::string&` or `char*`) and the JSON length, excluding padding. Keep the buffer alive and at the same address, and do not reuse or modify it while the document is in use.

Provide at least [`yyjson::padding_size`](https://ibireme.github.io/yyjson/doc/doxygen/html/yyjson_8h.html#abbe8e69f634b1a5a78c1dae08b88e0ef) extra bytes after the text. For a `std::string`, those bytes must be part of `size()`; `reserve()` alone is insufficient. For `char*`, `read` cannot check the padding.

### Parse failures

*   [`yyjson::read_error`](api-exceptions.md#yyjsonread_error) if the text is not valid JSON, or if the allocator runs out of memory.
*   `std::invalid_argument` if `len` is greater than the size of a `std::string` or a `std::string_view`.
*   `std::invalid_argument` if `flag` has `ReadFlag::ReadInsitu` and the string is `const` or a `std::string_view`.
*   `std::invalid_argument` if `flag` has `ReadFlag::ReadInsitu` and a `std::string&` comes without `len`, or is shorter than `len` plus `yyjson::padding_size`.

```cpp
auto doc = yyjson::read(R"({"id":1,"name":"cpp-yyjson"})");
auto obj = *doc.as_object();
std::cout << *obj["id"].as_int() << ", " << *obj["name"].as_string() << std::endl;
// 1, cpp-yyjson
```

## `yyjson::cast`

Converts a JSON value to a C++ type.

```cpp
template <typename T, typename Json, typename... Policies>
T cast(const Json& json, Policies... policies);
```

`json` can be an immutable or mutable DOM value or a caster's [`yyjson::json_view`](api-casters.md#yyjsonjson_view). `yyjson::cast<T>(json, policies...)` and `json.cast<T>(policies...)` use the same [conversion rules](conversions.md#type-conversion-table) and [read policies](api-options.md#read-policies). A failed conversion throws [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast).

Unlike a typed text read, a DOM cast can return borrowed data. If `T` contains a `std::string_view`, keep the [underlying storage](api-lifetimes.md#strings-that-a-document-returns) alive for every use of the view.

```cpp
auto doc = yyjson::read(R"({"x":1,"y":2})");
auto point = yyjson::cast<std::map<std::string, int>>(doc);
// -> {{"x", 1}, {"y", 2}}
```
