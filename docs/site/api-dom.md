# DOM classes and read-only values

[`yyjson::read`](api-dom-functions.md#yyjsonread) returns an immutable `reader::value`. Use `as_*` to test and extract a value, `inspect` to visit it, or [`cast<T>`](api-dom-functions.md#yyjsoncast) to apply the [C++ conversion rules](conversions.md). To edit a document or subtree, [copy it into a mutable value](api-references.md#conversion-from-immutable-to-mutable).

`reader::array` and `reader::object` own their documents. The corresponding [`const_*_ref` classes](api-references.md#reference-classes) borrow them. In the signatures below, `O(N)` marks operations that scan elements or members. Iterator names stand for implementation-specific types.

## `yyjson::reader::value`

An immutable JSON value that owns its document. `yyjson::read` returns it. A copy shares the document with the original ([Lifetimes](api-lifetimes.md#lifetimes)).

### Constructors

```cpp
yyjson::reader::value() = delete;
yyjson::reader::value(const yyjson::reader::value&) = default;
yyjson::reader::value(yyjson::reader::value&&) = default;
```

### Value operations

```cpp
// Check the type of JSON
bool is_null() const;       // null
bool is_true() const;       // true
bool is_false() const;      // false
bool is_bool() const;       // bool
bool is_uint() const;       // std::uint64_t
bool is_sint() const;       // std::int64_t
bool is_int() const;        // std::uint64_t/std::int64_t
bool is_real() const;       // double
bool is_num() const;        // std::uint64_t/std::int64_t/double
bool is_string() const;     // string
bool is_array() const;      // array
bool is_object() const;     // object
bool is_container() const;  // array/object
bool is_raw() const;        // number text read with NumberAsRaw/BignumAsRaw

// Get the content of the JSON value
std::optional<std::nullptr_t> as_null() const;
std::optional<bool> as_bool() const;
std::optional<std::uint64_t> as_uint() const;  // an integer that is not negative
std::optional<std::int64_t> as_sint() const;   // an integer that fits std::int64_t
std::optional<std::int64_t> as_int() const;    // any integer, without an overflow check
std::optional<double> as_real() const;
std::optional<double> as_num() const;
std::optional<std::string_view> as_string() const&;
std::optional<std::string> as_string() &&;
std::optional<std::string_view> as_raw() const&;
std::optional<std::string> as_raw() &&;
std::optional<yyjson::reader::const_array_ref> as_array() const&;
std::optional<yyjson::reader::array> as_array() &&;
std::optional<yyjson::reader::const_object_ref> as_object() const&;
std::optional<yyjson::reader::object> as_object() &&;

// Inspect the JSON value with a type-safe variant or visitor
yyjson::reader::value_variant inspect() const;
template <typename Visitor>
decltype(auto) inspect(Visitor&& visitor) const;

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;
```

The `as_*` functions return `std::nullopt` when the value has another type. `as_uint` and `as_sint` also return `std::nullopt` when the integer does not fit their type. `as_int` does not check this: it returns an integer above `INT64_MAX` as a negative number. On an rvalue, `as_string`, `as_raw`, `as_array` and `as_object` return owning types, which stay valid after the value is destroyed.

### Output to an owning string { #writing-to-an-owning-string }

`write()` and `write(alc)` return a [`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string). Pass a [`WriteFlag`](api-options.md#yyjsonwriteflag) last to control formatting. These overloads also apply to arrays, objects and [mutable values](api-mutable.md).

A temporary `dynamic_allocator` or `pool_allocator` is safe: the output retains its storage. Pass a `stack_pool_allocator` or `yyjson::allocator` as an lvalue that [outlives the result](api-lifetimes.md#written-strings-and-allocators). A value that cannot be serialized, such as NaN with the default flags, raises [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error).

### Output to a buffer { #writing-into-a-buffer }

`write(std::span<char>)` writes into your buffer without allocating. It returns a `std::string_view` that remains valid until you overwrite or release the buffer. This overload requires the bundled backend or [external yyjson 0.13.0 or later](api-build.md#backend-versions).

```cpp
auto v = yyjson::read("[1,2,3]");
auto buffer = std::vector<char>(v.write_max_memory_usage(yyjson::WriteFlag::Pretty));
std::string_view json = v.write(std::span(buffer), yyjson::WriteFlag::Pretty);
```

Pass the same flags to `write_max_memory_usage` and `write`. Computing the bound can allocate temporary storage. The bound allows worst-case space for each value and can be several times the final text size. Even the exact output length plus one byte may be too small. If space runs out, `write` throws `yyjson::write_error` without writing past the end of the buffer. See [how to handle a fixed-size buffer](dom-memory.md#write-into-an-existing-buffer).

### Type inspection

`inspect()` returns the content of the value as a `yyjson::reader::value_variant`. Branch on the JSON type once with `std::visit`, instead of trying one `as_*` function after another. `inspect(visitor)` calls the visitor directly without building a variant. Use it to [distinguish a numeric ID from a name](explore-and-edit-json.md#handle-several-kinds-of-json-value). For a fixed shape, `as_*` and `cast<T>` are simpler.

```cpp
namespace yyjson::reader
{
    using value_variant = std::variant<std::nullptr_t,
                                       bool,
                                       std::uint64_t,
                                       std::int64_t,
                                       double,
                                       std::string_view,
                                       const_array_ref,
                                       const_object_ref>;
}
```

*   Arrays and objects are given as reference classes, and strings as `std::string_view`. They refer to the document of the value.
*   A non-negative integer is given as `std::uint64_t` and a negative integer as `std::int64_t`. To handle all integers alike, handle both alternatives.
*   A raw number (below) is given as `bool` `false`, because `value_variant` has no alternative for it.

[`yyjson::overloaded`](api-utilities.md#yyjsonoverloaded) combines lambdas into a visitor.

### Raw numbers

`ReadFlag::NumberAsRaw` preserves the original text of every number. `ReadFlag::BignumAsRaw` alone preserves only integers outside both 64-bit integer ranges and numbers too large for a finite `double`. Use `is_raw()` to identify these values and `as_raw()` to get their text. `write()` copies that text unchanged. The predefined casters throw `yyjson::bad_cast` for raw numbers.

```cpp
auto doc = yyjson::read(R"([1.5, 123456789012345678901234567890])", yyjson::ReadFlag::BignumAsRaw);
auto arr = *doc.as_array();
arr[0].as_real();  // -> 1.5
arr[1].as_raw();   // -> "123456789012345678901234567890"
```

**Example**

For a complete lookup example, see [Look up a key](explore-and-edit-json.md#look-up-a-key).

```cpp
using namespace yyjson;

std::string_view json_str = R"(
{
    "id": 1,
    "pi": 3.141592,
    "name": "café",
    "array": [0, 1, 2, 3, 4],
    "currency": {
        "USD": 129.66,
        "EUR": 140.35,
        "GBP": 158.72
    },
    "success": true
})";

auto val = read(json_str);
std::cout << val.write(WriteFlag::Pretty) << std::endl;
// {
//     "id": 1,
//     "pi": 3.141592,
//     "name": "café",
//     "array": [
//         0,
//         1,
//         2,
//         3,
//         4
//     ],
//     "currency": {
//         "USD": 129.66,
//         "EUR": 140.35,
//         "GBP": 158.72
//     },
//     "success": true
// }
```

## `yyjson::reader::array`, `yyjson::reader::const_array_ref`

On success, `value::as_array()` returns an optional containing a borrowed `const_array_ref` for an lvalue or an owning `array` for an rvalue. Both model `std::ranges::forward_range` and `std::ranges::sized_range`. Check `index < size()` before using `operator[]`; the index is unchecked.

### Array constructors

```cpp
yyjson::reader::array() = delete;
yyjson::reader::array(const yyjson::reader::array&) = default;
yyjson::reader::array(yyjson::reader::array&&) = default;
// Throw yyjson::bad_cast if the value is not an array
explicit yyjson::reader::array(const yyjson::reader::value&);
explicit yyjson::reader::array(yyjson::reader::value&&);

yyjson::reader::const_array_ref() = delete;
yyjson::reader::const_array_ref(const yyjson::reader::const_array_ref&) = default;
yyjson::reader::const_array_ref(yyjson::reader::const_array_ref&&) = default;
// Throw yyjson::bad_cast if the value is not an array
explicit yyjson::reader::const_array_ref(yyjson::reader::const_value_ref);
```

### Array operations

```cpp
// STL-like functions
yyjson::reader::const_array_iter cbegin() const;
yyjson::reader::const_array_iter begin() const;
yyjson::reader::const_array_iter cend() const;
yyjson::reader::const_array_iter end() const;
yyjson::reader::const_value_ref front() const;
yyjson::reader::const_value_ref back() const;                   // O(N) if the array holds an array or an object
yyjson::reader::const_value_ref operator[](std::size_t) const;  // the same; the index is not checked
std::size_t size() const;
bool empty() const;

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string (inherited)
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (inherited, for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
std::ranges::iterator_t<yyjson::reader::const_array_ref> -> yyjson::reader::const_array_iter
std::ranges::range_value_t<yyjson::reader::const_array_ref> -> yyjson::reader::const_value_ref
```

**Example**

For nested arrays, see [Walk every value](explore-and-edit-json.md#walk-every-value). Before C++23, take care with [temporaries in range-based loops](api-lifetimes.md#owning-and-reference-classes).

```cpp
using namespace yyjson;

std::string_view json_str = R"([0, "1", 2.0])";
auto val = read(json_str);
assert(val.is_array());

// Before C++23 (P2718R0), the std::optional that as_array() returns is destroyed
// before the loop body runs, so bind its value in the init-statement:
// for (const auto& v : *val.as_array()) { ... }             // undefined behavior
for (const auto arr = *val.as_array(); const auto& v : arr)  // OK
{
    std::cout << v.write() << std::endl;
}
// 0
// "1"
// 2.0
```

## `yyjson::reader::object`, `yyjson::reader::const_object_ref`

On success, `value::as_object()` returns an optional containing a borrowed `const_object_ref` for an lvalue or an owning `object` for an rvalue. Both model `std::ranges::forward_range` and `std::ranges::sized_range`. Iteration preserves input order. For a missing key, `find` returns `end()` and `operator[]` throws `std::out_of_range`.

### Object constructors

```cpp
yyjson::reader::object() = delete;
yyjson::reader::object(const yyjson::reader::object&) = default;
yyjson::reader::object(yyjson::reader::object&&) = default;
// Throw yyjson::bad_cast if the value is not an object
explicit yyjson::reader::object(const yyjson::reader::value&);
explicit yyjson::reader::object(yyjson::reader::value&&);

yyjson::reader::const_object_ref() = delete;
yyjson::reader::const_object_ref(const yyjson::reader::const_object_ref&) = default;
yyjson::reader::const_object_ref(yyjson::reader::const_object_ref&&) = default;
// Throw yyjson::bad_cast if the value is not an object
explicit yyjson::reader::const_object_ref(yyjson::reader::const_value_ref);
```

### Object operations

```cpp
// STL-like functions
yyjson::reader::const_object_iter cbegin() const;
yyjson::reader::const_object_iter begin() const;
yyjson::reader::const_object_iter cend() const;
yyjson::reader::const_object_iter end() const;
yyjson::reader::const_object_iter find(std::string_view key) const;     // O(N)
yyjson::reader::const_value_ref operator[](std::string_view key) const; // O(N); throws std::out_of_range if the key is not found
std::size_t size() const;
bool empty() const;
bool contains(std::string_view key) const;  // O(N)

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string (inherited)
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (inherited, for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
using yyjson::reader::const_key_value_ref_pair = std::pair<yyjson::key_string, yyjson::reader::const_value_ref>;
std::ranges::iterator_t<yyjson::reader::const_object_ref> -> yyjson::reader::const_object_iter
std::ranges::range_value_t<yyjson::reader::const_object_ref> -> yyjson::reader::const_key_value_ref_pair
```

**Example**

See [Choose a lookup](explore-and-edit-json.md#choose-a-lookup) for the differences between read-only and mutable objects.

```cpp
using namespace yyjson;

std::string_view json_str = R"({"USD": 129.66, "EUR": 140.35, "GBP": 158.72})";
auto val = read(json_str);
assert(val.is_object());

auto obj = *val.as_object();
std::cout << *obj["USD"].as_real() << std::endl;
std::cout << *obj["EUR"].as_real() << std::endl;
std::cout << *obj["GBP"].as_real() << std::endl;
// 129.66
// 140.35
// 158.72
```
