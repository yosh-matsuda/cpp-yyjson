# Data binding functions

Use these functions when you know the C++ type. For a complete example, see [Direct Read/Write](direct-read-write.md). If the shape varies or you need only part of the input, [parse a document and cast individual values](api-dom-functions.md).

| Call | Result |
| --- | --- |
| [`read<T>(text)`](#yyjsonreadt) | Returns a new `T`. |
| [`read_into(text, t)`](#yyjsonread_into-yyjsonmerge_into) | Replaces `t` and can reuse its storage. |
| [`merge_into(patch, t)`](#yyjsonread_into-yyjsonmerge_into) | Updates `t` with a JSON Merge Patch. |
| [`write(t)` or `write(t, out)`](#yyjsonwrite) | Returns an owning string or overwrites `out`. |
| [`emit_object(fn)` or `emit_array(fn)`](#emit) | Returns a writable value that calls `fn` during serialization. |
| [`write_to(t, sink)`](#yyjsonwrite_to) | Sends JSON to a callback in chunks. |
| [`validate(t)` or `write(t, with_validation)`](#yyjsonvalidate-yyjsonwith_validation) | Checks output constraints, optionally producing JSON. |

Data binding and the DOM use the same [conversion rules](conversions.md). `write(t)` produces the same text as `value(t).write()`. `read<T>(json)` produces the same value as `read(json).cast<T>()` unless an object has [repeated keys](validation.md#repeated-keys). The test suite compares the two read paths on [JSONTestSuite](https://github.com/nst/JSONTestSuite), real documents and random inputs.

The data binding API reads and writes directly only with the bundled backend or an external yyjson 0.12.0 or later; see [Backend versions](api-build.md#backend-versions).

## `yyjson::read<T>`

Parses one JSON value and returns a new `T`. The root can be a scalar, as in `read<int>("42")`.

```cpp
template <typename T, typename... Policies>
T read(std::string_view json_string, Policies... policies);
template <typename T, typename... Policies>
T read(std::string_view json_string, ReadFlag flag, Policies... policies);
```

`T` must be [readable](api-concepts.md#yyjsonreadablet-yyjsonwritablet). Pass an optional [`ReadFlag`](api-options.md#yyjsonreadflag) before any [read policies](api-options.md#read-policies), such as `yyjson::strict`. Other arguments in `Policies` are a compile error.

Throws:

*   [`yyjson::read_error`](api-exceptions.md#yyjsonread_error) for invalid JSON.
*   [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast) if the JSON cannot be converted to `T`. Use `path()` and `position()` to [locate the failure](rules-errors.md#conversion-errors).
*   `std::invalid_argument` if `flag` has `ReadFlag::ReadInsitu`. The function cannot parse a `std::string_view` in place.

```cpp
using namespace yyjson;

struct Point
{
    int x;
    int y;
};

auto points = read<std::vector<Point>>(R"([{"x":1,"y":2},{"x":3,"y":4}])");
// -> {{1, 2}, {3, 4}}
```

**String ownership:** The parser's storage may disappear when the call returns. `read<T>`, `read_into` and `merge_into` check for borrowed results such as `std::string_view` and `const char*`. Use `std::string` for stored text. To borrow strings, [cast from a document](api-dom-functions.md#yyjsoncast) and keep it alive. A [translator](rules-casters.md#translator) may take `std::string_view` for the duration of `from_json`.

The check includes `extra_keys` and `pattern_properties` maps but cannot detect every borrowed value. In particular, custom ranges must copy any strings they retain. See [Limits of the ownership check](api-concepts.md#limits-of-the-ownership-check).

### Direct reads and the fallback to a document

For a quick way to predict the path for a particular input, see [Direct reads and temporary documents](read-paths.md). The direct reader handles:

*   numbers, strings, `bool`, `nullptr`, ranges, maps and the other [standard library types](rules-standard.md#standard-library-types);
*   structs that the compile-time reflection or the `VISITABLE_STRUCT` macro converts;
*   an untagged `std::variant` that needs no user callbacks, or a [tagged variant](rules-tags.md#tagged-variants) whose tag selects an alternative;
*   a tuple-like type from an array, or from an object when each element is a key-value pair;
*   a [translator `from_json`](rules-casters.md#translator), read as its parameter type and then converted;
*   a `from_json` that takes a [`yyjson::json_view`](rules-casters.md#reading-a-json-value-in-a-caster), which is given a view of the string. The view is valid until that `from_json` returns.

#### When only a field needs a document

A user-defined `from_json` that takes a DOM value needs a document. So does a tuple of key-value pairs whose keys are not `std::string`. The reader can use a temporary document for that value alone. For such elements of a range or map, or alternatives of a `std::variant`, it can parse the whole input into one document. The reader can read `yyjson::as_array` elements directly when their positions and trailing elements need no document.

For a root struct with multiple fields and no constraints, `read<T>` and `read_into` can parse a container field into its own document. This applies to `std::vector` and `std::deque` elements and to values of `std::map` and `std::unordered_map` with `std::string` keys. The element or mapped value must use a DOM caster. For example, the reader can parse a vector of custom values into one document and read a large sibling array of integers directly. If the input omits the vector, the reader needs no document for it.

Other fields, required keys, read policies or a registered sink can still require a document for the whole input. This optimization does not apply to `merge_into` or to a range of such structs.

#### Custom ranges and variants

For eligible custom ranges at the root, the direct reader checks syntax before the first `push_back`. It can cast an individual element through a document. A registered [read-only array sink](conversions.md#read-only-array-sinks) receives its elements from a document for the whole input.

A non-standard range alone does not require a document. A fallback can repeat calls to `push_back`, even when the read succeeds. For a range with external effects, register `array_sink<T>` to use `append` without replay during fallback.

An untagged `std::variant`, `yyjson::any_of_variant` or `yyjson::one_of_variant` uses a document if any alternative, including a nested type, can invoke one of these callbacks:

*   a user-defined `from_json`, or a `yyjson::with_caster`;
*   a predicate of `yyjson::satisfies`, the function of a `yyjson::default_from`, or a `yyjson::matches`, whose type can have a caster of the program;
*   the `yyjson::pattern_matcher<>` of a `yyjson::pattern`, a `yyjson::pattern_properties` or the format "regex";
*   the `yyjson::format_checker<>` of another `yyjson::format_assertion` that the library does not check.

A DOM cast can rule out an alternative by its keys or field types without running a callback. Trying that alternative directly could let a callback throw on input that `cast<T>` would accept.

For a plain root struct with multiple fields, `read<T>` and `read_into` can limit the document to an untagged `std::variant` or `yyjson::any_of_variant`. The variant must be the last member in the input object. The reader checks that the object ends before it tries the alternatives. Earlier members then need no replay. Read policies, required fields, constraints and `merge_into` can still require the whole document.

#### Constraints, retries and errors

Some [constraints](rules-checks.md#the-cost-of-constraints) need a document to compare JSON values. A direct read can also count the elements of a set or the members of a map before checking a size bound. That extra pass needs no document.

Whether `read<T>` reads directly also depends on `flag`; see [Flags of `yyjson::read<T>`](api-options.md#flags-of-yyjsonreadt).

For supported strict JSON, `read<T>` can report a conversion failure without building a document. For example, it can identify the element that violates a numeric `items` bound. It can still scan the text to check syntax.

`cast<T>` rejects the same values. If valid JSON has multiple conversion errors, `read<T>` and `read_into` do not guarantee which one they report. A document cast can reject object keys or a property count before converting fields. `cast<T>` and `merge_into` can also check the whole object before its fields.

For invalid JSON, `read<T>` retries with the DOM parser and reports its `yyjson::read_error`. Some valid inputs also require a retry and a cast, such as a number with six or more exponent digits or a repeated field tagged with `adjacent_tag`.

A retry can call `from_json` more than once for the same value. If the callback itself throws, the exception propagates without retrying that call. Constructors, conversions, container operations and allocations may throw on only one path. For example, the direct reader can construct an untagged alternative that a DOM cast skips.

## `yyjson::read_into`, `yyjson::merge_into`

Use `read_into` for a **replacement** and `merge_into` for a **patch**. Both update a non-`const`, move-assignable `T` in place. See [Updates and memory reuse](updates-and-memory-reuse.md) for examples.

```cpp
template <typename T, typename... Policies>
void read_into(std::string_view json_string, T& t, Policies... policies);
template <typename T, typename... Policies>
void read_into(std::string_view json_string, T& t, ReadFlag flag, Policies... policies);

template <typename T, typename... Policies>
void merge_into(std::string_view json_string, T& t, Policies... policies);
template <typename T, typename... Policies>
void merge_into(std::string_view json_string, T& t, ReadFlag flag, Policies... policies);
```

`read_into` uses the same [direct reads and fallback to a document](#direct-reads-and-the-fallback-to-a-document) as [`read<T>`](#yyjsonreadt). `merge_into` can need a document for the whole input where `read_into` needs one only for a container or variant field.

Both functions accept the same [read policies](api-options.md#read-policies). `merge_into` applies them to the [patch](rules-policies.md#what-the-policies-check). Both can reuse string storage and range elements. For `std::string` keys, `read_into` can reuse map nodes with standard `std::less`, `std::greater` or `std::equal_to` comparisons.

**On failure**, both functions can throw the same exceptions as [`read<T>`](#yyjsonreadt). The target remains valid, but its contents are unspecified. If you need to preserve the original on a failed replacement, read a new value first.

### Replacement

`read_into` gives `t` the same value as `t = read<T>(json_string, flag, policies...)`. A field's default comes from a value-initialized `T()` unless a [default provider](api-annotations.md#yyjsondefault_-yyjsondefault_from) supplies it.

*   A field that the JSON object does not have gets its default.
*   A key of a map that the JSON object does not have is erased.
*   A range gets exactly the elements of the JSON array.

### Merge patches

`merge_into` follows [JSON Merge Patch (RFC 7396)](https://www.rfc-editor.org/rfc/rfc7396), with the typed exceptions below. It merges a JSON object into:

*   a struct that the compile-time reflection or the `VISITABLE_STRUCT` macro converts;
*   a map with unique `std::string` keys;
*   the alternative that a [tagged variant](rules-tags.md#tagged-variants) holds;
*   a `std::optional` or a `yyjson::indirect` of one of them that holds a value.

There is no previous value for an empty `std::optional`, a valueless `yyjson::indirect`, a new map key or a field omitted by `yyjson::write(t)` (for example, one equal to its declared default). In these cases `merge_into` removes `null` members recursively from the patch object, then reads a new value with all the checks of `read<T>`. Arrays retain their `null` elements.

A tag that names another alternative of a [tagged variant](rules-tags.md#tagged-variants) replaces the value. `merge_into` reads the new alternative from the JSON object, as it reads an empty `std::optional`. The members of the old alternative do not carry over. This is an exception to RFC 7396, which keeps the members that the object does not name.

Each member of the JSON object is merged into the field or the map value that its key names:

*   `null` gives a field its default and erases a key from a map.
*   A JSON object is merged in the same way, or read as above when the field or the key has no value.
*   Any other value replaces the field or the map value, as `read_into` reads it. A JSON array therefore replaces a range as a whole.

Fields and keys that the object does not name keep their values. If a key appears twice in an object, which of its members are applied, and in which order, is [unspecified](validation.md#repeated-keys).

For a constrained struct, `merge_into` serializes `t` once and [checks the merged object](rules-checks.md#how-constraints-are-checked) before changing `t`. The result must pass the same constraints as a read of that object, including checks on fields absent from the patch.

If the JSON string is not an object, `merge_into` reads it into `t` as `read_into` does. Thus a `null` throws `yyjson::bad_cast` for a struct or a map, and sets a `std::optional` of a struct or a map to `std::nullopt`.

```cpp
using namespace yyjson;

struct Config
{
    std::string name;
    int retries = 3;
    std::map<std::string, int> limits;
};

auto config = Config{"a", 5, {{"cpu", 2}, {"memory", 4}}};
merge_into(R"({"retries":null,"limits":{"cpu":8,"memory":null,"disk":1}})", config);
// -> {"a", 3, {{"cpu", 8}, {"disk", 1}}}
read_into(R"({"name":"b"})", config);
// -> {"b", 3, {}}
```

### Values replaced as a whole

The following values are reset to their defaults and then replaced:

*   A field converted by a user-defined caster, a [translator](rules-casters.md#translator) or an [in-place translator](rules-casters.md#reading-into-an-existing-field), since the caster reads the whole value.
*   A struct with a field that cannot be move-assigned, such as `std::atomic`. It is read as `read<T>` reads it.
*   A `yyjson::object` field. The JSON object replaces it as a whole.

Merging the same JSON string twice gives the same result as merging it once; `merge_into` relies on this when it falls back to a document after a direct read that failed halfway. The exception is a string with a [key twice](validation.md#repeated-keys) in an object. Its result is unspecified.

!!! note
    With Clang and libstdc++, `std::is_default_constructible_v` is `false` for a struct that has a default member initializer, a defaulted `operator==` and a `std::map` of its own type. `merge_into` then replaces such a struct instead of merging into it. Removing the default member initializer or the defaulted `operator==` avoids this.

## `yyjson::write`

Serializes a [writable](api-concepts.md#yyjsonreadablet-yyjsonwritablet) value. The default is compact JSON. For indentation and escaping, pass a [`WriteFlag`](api-options.md#yyjsonwriteflag). To check constraints, pass [`with_validation`](#yyjsonvalidate-yyjsonwith_validation) last.

```cpp
template <typename T>
json_string write(const T& t, WriteFlag flag = WriteFlag::NoFlag);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag = WriteFlag::NoFlag);

template <typename T>
json_string write(const T& t, emit_defaults_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, emit_defaults_t);
template <typename T>
void write(const T& t, std::string& out, emit_defaults_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, emit_defaults_t);
```

*   **Without `out`**, the result is a [`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string) that owns the output buffer.
*   **With `out`**, `write` replaces the contents of the string and reuses its capacity. Do not pass `out` as `t` or let `t` contain a view or pointer into `out`.

With the same flags, `write(t, flag)` and `write(t, out, flag)` produce the same bytes as `value(t).write(flag)`.

When the direct writer needs more capacity in `out`, the string copies its existing bytes to a larger buffer. For one large output into a fresh buffer, `write(t)` can be faster. Reuse `out` for repeated writes.

<a id="output-capacity"></a>If you know the output size, call `out.reserve` with a larger number before writing. Before each value, the writer makes room for the longest text that the value could need. For a string, that is 6 bytes for each input byte, plus a small constant. For a number, it is at most 48 bytes. If that room is missing, the capacity of `out` can double or grow further, even when the final text would fit. A reused string keeps the larger capacity.

If serialization fails with [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error), the overloads above leave `out` empty. A failed [validation check](#yyjsonvalidate-yyjsonwith_validation) leaves the previous text intact.

[`yyjson::emit_defaults`](api-annotations.md#yyjsonemit_defaults) includes fields normally omitted because they equal a declared default. Empty optional fields and [sentinels](api-annotations.md#yyjsondefault_-yyjsondefault_from) remain omitted from objects. The tag applies to every struct in the call, including those serialized by a caster.

```cpp
using namespace yyjson;

struct Point
{
    int x;
    int y;
};

auto json = write(std::vector<Point>{{1, 2}, {3, 4}});
// -> [{"x":1,"y":2},{"x":3,"y":4}]

auto batches = std::vector<std::vector<Point>>{{{1, 2}}, {{3, 4}, {5, 6}}};
auto out = std::string();
for (const auto& points : batches)
{
    write(points, out);
    std::cout << out << std::endl;
}
// [{"x":1,"y":2}]
// [{"x":3,"y":4},{"x":5,"y":6}]
```

### Direct output and temporary documents

The writer serializes these types directly into the output buffer:

*   numbers, strings, `bool`, `nullptr`, ranges, maps and the other [standard library types](rules-standard.md#standard-library-types);
*   structs that the compile-time reflection or the `VISITABLE_STRUCT` macro converts;
*   the values of `yyjson::reader` and `yyjson::value`;
*   the value that a user-defined `to_json` returns, and the output of a `to_json` that takes an [emitter](rules-casters.md#writing-members-with-an-emitter).

A user-defined `to_json` that [fills](rules-casters.md#writing-into-a-json-value-in-a-caster) a `writer::value_ref`, `writer::array_ref` or `writer::object_ref` needs a document. The objects that such casters convert are built in one temporary document, and the objects around them are still written directly. The writer frees that document and starts a new one once it holds a megabyte, so the memory of a large write does not grow with the number of such objects. See [Write casters that convert C++ values](performance.md#write-casters-that-convert-c-values) for the cost.

## `yyjson::emit_object`, `yyjson::emit_array` { #emit }

Use a callback to build an object or array from local variables without a dedicated struct or caster. The callback decides **what to write**. Choose **where to send the bytes** with [`write`](#yyjsonwrite) or [`write_to`](#yyjsonwrite_to).

```cpp
const std::vector<int> scores{7, -1, 9};
auto accepted = yyjson::emit_array([&](yyjson::array_emitter& out) {
    for (int score : scores)
        if (score >= 0) out.emplace_back(score);
});
auto report = yyjson::emit_object([&](yyjson::object_emitter& out) {
    out.emplace("count", scores.size());
    out.emplace("accepted", accepted);
});

auto array = yyjson::write(accepted);
auto object = yyjson::write(report);
```

```json
[7,9]
```

```json
{"count":3,"accepted":[7,9]}
```

Both functions store the callback by value without calling it. They copy an lvalue and can move an rvalue. The writer calls the stored callback through a `const` reference and passes the corresponding [emitter](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter) by reference. Keep anything captured by reference alive until the last write. Use the emitter only during the call.

Each write of the root calls its callback synchronously. You can reuse the result with `write(report, out)` or pass it to `write_to(report, sink)`. The writer propagates callback exceptions. A sink can receive bytes before the callback finishes. You can also construct a DOM with `yyjson::value(report)`.

The result is [writable but not readable](api-concepts.md#yyjsonreadablet-yyjsonwritablet). The [write schema](api-schema.md#yyjsonjson_schema-yyjsonschema_options) describes only the object or array kind. As with an emitter in a caster, `with_validation` does not inspect the C++ values passed to `emplace` or `emplace_back`. If those values have constraints, [validate them](#yyjsonvalidate-yyjsonwith_validation) before writing.

## `yyjson::write_to`

Use `write_to` to send JSON to a file or compressor as the writer produces it. The input can be a [writable](api-concepts.md#yyjsonreadablet-yyjsonwritablet) C++ value or a DOM value.

```cpp
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, WriteFlag flag = WriteFlag::NoFlag);
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, emit_defaults_t);
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, WriteFlag flag, emit_defaults_t);
```

`write_to` calls `sink` synchronously with each nonempty chunk in order. The callback takes a `std::string_view` and returns `void`. The view is valid only until the callback returns. Do not modify the input from the callback.

The chunks together contain the same bytes as [`write`](#yyjsonwrite) with the same options. Do not rely on the chunk size or boundaries. A boundary can fall inside a JSON token or a UTF-8 character.

### Write to a file { #write-to-a-file }

Enable stream exceptions so that a failed write stops serialization.

```cpp
#include <cpp_yyjson.hpp>
#include <fstream>
#include <vector>

void save(const std::vector<int>& ids)
{
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open("ids.json", std::ios::binary);
    yyjson::write_to(ids, [&](std::string_view chunk) {
        file.write(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    });
    file.close();
}
```

If serialization or the callback throws, `write_to` propagates the exception. It cannot retract bytes that the callback already received. If you need [validation](#yyjsonvalidate-yyjsonwith_validation) before sending any bytes, use `write(t, with_validation)` instead. `write_to` does not accept `with_validation`.

The direct writer reuses a buffer instead of storing the entire JSON text. [Some casters](#direct-output-and-temporary-documents) still need a temporary document. With an external yyjson older than 0.12.0, `write_to` builds the entire output before it calls `sink`.

## `yyjson::validate`, `yyjson::with_validation`

Call `validate(t)` to check [constraints](api-constraints.md#constraints) without requesting output. Call `write(t, yyjson::with_validation)` to check and serialize in one operation. Both require a [writable](api-concepts.md#yyjsonreadablet-yyjsonwritablet) type.

```cpp
template <typename T>
void validate(const T& t);
template <typename T>
void validate(const T& t, emit_defaults_t);

inline constexpr with_validation_t with_validation{};

template <typename T>
json_string write(const T& t, with_validation_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, with_validation_t);

template <typename T>
json_string write(const T& t, emit_defaults_t, with_validation_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, emit_defaults_t, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, emit_defaults_t, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, emit_defaults_t, with_validation_t);
```

Validation applies the same constraints as a read of the resulting JSON. Match the options to the intended output: `validate(t, emit_defaults)` checks the representation produced by `write(t, emit_defaults)`. If validation succeeds, `with_validation` does not change the output for the same write options.

*   For objects, validation checks keys, member counts, conditions and entries from `extra_keys` and `pattern_properties`. It rejects duplicate keys, including those from a `std::multimap`.
*   For `as_array` structs and user-defined casters, constraints apply to the emitted array or the JSON produced by `to_json`.
*   For untagged variants, another alternative can accept the JSON even if the active alternative fails. A `one_of_variant` requires exactly one match.

### Validation failures

*   A constraint violation raises [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast). `path()` identifies the first rejected value by JSON Pointer. For checks on the C++ value, `position()` is empty and `what()` omits the text position. A key that would be read into a different field has its own diagnostic.
*   If serialization would also fail, `write` with `with_validation` reports the serialization error in preference to `bad_cast`. Examples include `yyjson::write_error` for a NaN with default flags and `std::invalid_argument` for an [adjacent tag](api-annotations.md#yyjsoninternal_tag-yyjsonadjacent_tag) that conflicts with the active alternative.
*   `validate` itself throws `std::invalid_argument` for tag and key conflicts before checking constraints on that object. An internal tag needs an object and cannot replace a different tag value. A field that holds an adjacent tag must name the active alternative. The write must omit that field for an unnamed `std::monostate`. A map of `yyjson::extra_keys` or `yyjson::pattern_properties` must not hold the key of a field or tag.
*   A failed check leaves `out` unchanged, even when a serialization error takes precedence. When validation needs to read back the serialized text, `write` uses a separate string and swaps it into `out` only after the check succeeds. Otherwise, after validation succeeds, [ordinary write semantics](#yyjsonwrite) apply.

See [validation order and cost](rules-checks.md#checking-a-value-before-writing) for read-back checks and [Validate before writing](validation-and-errors.md#validate-before-writing) for a complete example.

```cpp
struct Item
{
    std::string name;
    int count = 0;
};
template <>
inline constexpr auto yyjson::annotations<Item> = yyjson::annotate(yyjson::field("count", yyjson::minimum(0)));

auto items = std::vector<Item>{{"a", 1}, {"b", -1}};
yyjson::validate(items);
// throws yyjson::bad_cast: the number is less than the minimum 0 at /1/count; reading the key "count" of Item

auto out = std::string("previous");
yyjson::write(items, out, yyjson::with_validation);
// throws the same yyjson::bad_cast, and out stays "previous"
```
