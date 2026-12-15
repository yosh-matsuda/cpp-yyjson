# Mutable values, arrays and objects

`yyjson::value`, `array`, `object` and `key_value_pair` are aliases for the corresponding `yyjson::writer` types. Start with an empty container or [copy a parsed subtree](api-references.md#conversion-from-immutable-to-mutable). All three owning classes support [writing to a string](api-dom.md#writing-to-an-owning-string) or [a caller-provided buffer](api-dom.md#writing-into-a-buffer).

**Signature notation**

*   Brackets mark optional arguments. Pass [`copy_string`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object) to copy strings. For assignment, `pair_like<T, yyjson::copy_string_t>` represents a pair such as `std::pair{str, yyjson::copy_string}`.
*   `value_constructible`, `array_constructible` and `object_constructible` describe the constructor requirements below. They are not public concepts. `KeyType` converts to `const char*`, `std::string` or `std::string_view`.
*   `array_iter`, `const_array_iter`, `object_iter` and `const_object_iter` stand for implementation-specific iterator types. `O(N)` marks operations that scan the container.

## `yyjson::value`

A mutable JSON value: `null`, a boolean, a number, a string, an array or an object. It owns its document. A copy shares the document with the original, so a change through one is seen through the other ([Lifetimes](api-lifetimes.md#lifetimes)).

### Value constructors

```cpp
// Exposition-only concepts
template <typename T>
concept value_constructible = std::constructible_from<yyjson::value, T>;
template <typename T>
concept array_constructible = std::ranges::input_range<T> && value_constructible<std::ranges::range_value_t<T>>;
template <typename T>
concept object_constructible = std::ranges::input_range<T> && key_value_like<std::ranges::range_value_t<T>> &&
                               value_constructible<std::tuple_element_t<1, std::ranges::range_value_t<T>>>;

// From primitive types
yyjson::value(std::nullptr_t);
yyjson::value(bool);
yyjson::value(std::unsigned_integral);
yyjson::value(std::signed_integral);
yyjson::value(std::floating_point);
yyjson::value(const std::string&, [yyjson::copy_string_t]);
yyjson::value(std::string_view, [yyjson::copy_string_t]);
yyjson::value(const char*, [yyjson::copy_string_t]);

// From a range of values
template <array_constructible T>
yyjson::value(T&&, [yyjson::copy_string_t]);

// From a range of key-value pairs
template <object_constructible T>
yyjson::value(T&&, [yyjson::copy_string_t]);

// Conversion from any other type that a caster writes, such as a struct
template <typename T>
yyjson::value(T&&, [yyjson::copy_string_t]);

// std::initializer_list
yyjson::value(std::initializer_list<yyjson::value>);
yyjson::value(std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);

// Reader values and writer::const_*_ref yield independent copies.
// Mutable writer references share the node and document.
using reference_types = yyjson::{reader,writer}::[const_]{value,array,object}[_ref];
yyjson::value(const reference_types&);
yyjson::value(reference_types&);
yyjson::value(reference_types&&);

// Default constructor (null)
yyjson::value();

// Copy and move constructors (a copy shares the document)
yyjson::value(const yyjson::value&) = default;
yyjson::value(yyjson::value&&) = default;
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
std::optional<std::string_view> as_string() const;
std::optional<std::string_view> as_raw() const;
std::optional<yyjson::writer::const_array_ref> as_array() const&;
std::optional<yyjson::writer::array_ref> as_array() &;
std::optional<yyjson::writer::array> as_array() &&;
std::optional<yyjson::writer::const_object_ref> as_object() const&;
std::optional<yyjson::writer::object_ref> as_object() &;
std::optional<yyjson::writer::object> as_object() &&;

// operator=
yyjson::value& yyjson::value::operator=(const yyjson::value&);
yyjson::value& yyjson::value::operator=(yyjson::value&&);
template <value_constructible T>
yyjson::value& yyjson::value::operator=(T&&);
template <value_constructible T>
yyjson::value& yyjson::value::operator=(pair_like<T, yyjson::copy_string_t>);
yyjson::value& yyjson::value::operator=(std::initializer_list<yyjson::value>);
yyjson::value& yyjson::value::operator=(std::initializer_list<yyjson::writer::key_value_pair>);

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <yyjson_allocator Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;
```

A range becomes a JSON array, and a range of key-value pairs a JSON object, when a JSON value can be constructed from the value type of the range. The elements are converted recursively, and `yyjson::copy_string` applies to all of them. The other member functions that take values, such as `emplace_back` and `operator=`, convert them in the same way.

The document copies rvalue `std::string` objects, including those inside rvalue ranges, maps and structs. For other strings it normally borrows the characters. See [when to use `copy_string`](api-lifetimes.md#strings-that-a-mutable-document-is-built-from).

**Example**

For a complete example, see [Build JSON without a struct](explore-and-edit-json.md#build-json-without-a-struct).

```cpp
using namespace yyjson;
using namespace std::literals;

// Conversion constructors
auto v_bool = value(true);
auto v_null = value(nullptr);
auto v_int = value(-1);
auto v_real = value(3.14);

// Strings
auto name = "example"s;
auto v_ref = value(name);                // refers to name
auto v_copy = value(name, copy_string);  // copies name
auto v_moved = value(std::move(name));   // copies, because the argument is an rvalue std::string

// Ranges and structs
auto v_array = value(std::vector{1, 2, 3});
auto v_object = value(std::map<std::string, double>{{"pi", 3.14}});

std::cout << v_array.write() << " " << v_object.write() << std::endl;
// [1,2,3] {"pi":3.14}
```

## `yyjson::array`

A mutable JSON array. Construct it from a range of values, or get it from `yyjson::value::as_array()`. It models `std::ranges::forward_range` and `std::ranges::sized_range`. A range whose elements are of its own type, such as `std::filesystem::path`, is not converted to an array, which would nest without end.

### Array constructors

```cpp
// Conversion from range
template <array_constructible T>
yyjson::array(T&&, [yyjson::copy_string_t]);

// std::initializer_list
yyjson::array(std::initializer_list<value>);

// Reader values and writer::const_*_ref yield independent copies.
// Mutable writer references share the node and document.
// Throw yyjson::bad_cast if the JSON value is not an array
using reference_types = yyjson::{reader,writer}::[const_]{value,array}[_ref];
yyjson::array(const reference_types&);
yyjson::array(reference_types&);
yyjson::array(reference_types&&);

// Default constructor (empty array)
yyjson::array();

// Copy and move constructors (a copy shares the document)
yyjson::array(const yyjson::array&) = default;
yyjson::array(yyjson::array&&) = default;
```

### Array operations

```cpp
// STL-like functions
const_array_iter cbegin() const;
const_array_iter cend() const;
const_array_iter begin() const;
const_array_iter end() const;
array_iter begin();
array_iter end();
yyjson::writer::const_value_ref front() const;
yyjson::writer::value_ref front();
yyjson::writer::const_value_ref back() const;
yyjson::writer::value_ref back();
yyjson::writer::const_value_ref operator[](std::size_t) const;  // O(N); the index is not checked
yyjson::writer::value_ref operator[](std::size_t);              // O(N); the index is not checked
std::size_t size() const;
bool empty() const;
void erase(std::size_t);  // O(N)
void clear();

// Insert value_constructible
template <value_constructible T>
array_iter emplace_back(T&&, [yyjson::copy_string_t]);
template <value_constructible T>
array_iter emplace_front(T&&, [yyjson::copy_string_t]);
template <value_constructible T>
array_iter emplace(std::size_t, T&&, [yyjson::copy_string_t]);  // O(N)

// Insert an array or object built from an initializer list
array_iter emplace_back(std::initializer_list<yyjson::value>, [yyjson::copy_string_t]);
array_iter emplace_back(std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);
array_iter emplace_front(std::initializer_list<yyjson::value>, [yyjson::copy_string_t]);
array_iter emplace_front(std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);
array_iter emplace(std::size_t, std::initializer_list<yyjson::value>, [yyjson::copy_string_t]);                       // O(N)
array_iter emplace(std::size_t, std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);     // O(N)

// Insert empty array/object
yyjson::writer::array_ref  emplace_back(yyjson::empty_array_t);
yyjson::writer::object_ref emplace_back(yyjson::empty_object_t);
yyjson::writer::array_ref  emplace_front(yyjson::empty_array_t);
yyjson::writer::object_ref emplace_front(yyjson::empty_object_t);
yyjson::writer::array_ref  emplace(std::size_t, yyjson::empty_array_t);     // O(N)
yyjson::writer::object_ref emplace(std::size_t, yyjson::empty_object_t);    // O(N)

// operator=
yyjson::array& operator=(const yyjson::array&);
yyjson::array& operator=(yyjson::array&&);
template <array_constructible T>
yyjson::array& operator=(T&&);
template <array_constructible T>
yyjson::array& operator=(pair_like<T, yyjson::copy_string_t>);
yyjson::array& operator=(std::initializer_list<yyjson::value>);

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <yyjson_allocator Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
std::ranges::range_value_t<yyjson::array&>       -> yyjson::writer::value_ref
std::ranges::range_value_t<const yyjson::array&> -> yyjson::writer::const_value_ref
```

Check `index < size()` before indexing. `operator[]` is unchecked and takes linear time, so prefer iteration for a full traversal.

The `emplace` functions normally return an iterator. With `yyjson::empty_array` or `yyjson::empty_object`, they return an `array_ref` or `object_ref` to the new container. You can [fill it directly](performance.md#build-documents-with-fewer-insertions) without creating a second document.

An `emplace` function or an initializer list links a `yyjson::value`, `array` or `object` into the array without a copy. This applies only to a value that is not in another container yet. An assignment, such as `arr[0] = v`, copies the value. See [Insert the same value more than once](api-references.md#inserting-the-same-value-more-than-once).

**Example**

```cpp
using namespace yyjson;

// Create a new mutable JSON array from range
auto arr = array(std::vector{1, 2, 3});

// Insert a new value
arr.emplace_back("4");

// Insert an empty array and insert values into it
auto nested = arr.emplace_back(empty_array);
nested.emplace_back(5.0);
nested.emplace_back("6");
nested.emplace_back(7);

std::cout << arr.write() << std::endl;
// [1,2,3,"4",[5.0,"6",7]]

// Range-based for loop
for (auto&& v : arr)
{
    if (v.is_int()) v = *v.as_int() * 2;
}

std::cout << arr.write() << std::endl;
// [2,4,6,"4",[5.0,"6",7]]
```

## `yyjson::object`

A mutable JSON object. Construct it from a range of key-value pairs, or get it from `yyjson::value::as_object()`. It models `std::ranges::forward_range` and `std::ranges::sized_range`, and keeps its members in the order of insertion.

### Object constructors

```cpp
// Conversion from key-value-like range
template <object_constructible T>
yyjson::object(T&&, [yyjson::copy_string_t]);

// std::initializer_list
yyjson::object(std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);

// Reader values and writer::const_*_ref yield independent copies.
// Mutable writer references share the node and document.
// Throw yyjson::bad_cast if the JSON value is not an object
using reference_types = yyjson::{reader,writer}::[const_]{value,object}[_ref];
yyjson::object(const reference_types&);
yyjson::object(reference_types&);
yyjson::object(reference_types&&);

// Default constructor (empty object)
yyjson::object();

// Copy and move constructors (a copy shares the document)
yyjson::object(const yyjson::object&) = default;
yyjson::object(yyjson::object&&) = default;
```

### Object operations

```cpp
// STL-like functions
const_object_iter cbegin() const;
const_object_iter cend() const;
const_object_iter begin() const;
const_object_iter end() const;
const_object_iter find(std::string_view key) const;  // O(N)
object_iter begin();
object_iter end();
object_iter find(std::string_view key);  // O(N)
std::size_t size() const;
bool empty() const;
void erase(std::string_view);  // O(N); erases every member with the key
void clear();
bool contains(std::string_view key) const;  // O(N)

// Access by key
// O(N); throws std::out_of_range if the key is not found
yyjson::writer::const_value_ref operator[](std::string_view) const;
// O(N); inserts null with a copied key if the key is not found
yyjson::writer::value_ref operator[](std::string_view);

// Insert a member without checking for a duplicate key
template <value_constructible ValueType>
object_iter emplace(KeyType&&, ValueType&&, [yyjson::copy_string_t]);
object_iter emplace(KeyType&&, std::initializer_list<yyjson::value>, [yyjson::copy_string_t]);
object_iter emplace(KeyType&&, std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);

// Insert empty array/object
yyjson::writer::array_ref  emplace(KeyType&&, yyjson::empty_array_t,  [yyjson::copy_string_t]);
yyjson::writer::object_ref emplace(KeyType&&, yyjson::empty_object_t, [yyjson::copy_string_t]);

// Insert a member if the key is not present; O(N)
template <value_constructible ValueType>
std::pair<object_iter, bool> try_emplace(KeyType&&, ValueType&&, [yyjson::copy_string_t]);
std::pair<object_iter, bool> try_emplace(KeyType&&, std::initializer_list<yyjson::value>, [yyjson::copy_string_t]);
std::pair<object_iter, bool> try_emplace(KeyType&&, std::initializer_list<yyjson::writer::key_value_pair>, [yyjson::copy_string_t]);

// operator=
yyjson::object& operator=(const yyjson::object&);
yyjson::object& operator=(yyjson::object&&);
template <object_constructible T>
yyjson::object& operator=(T&&);
template <object_constructible T>
yyjson::object& operator=(pair_like<T, yyjson::copy_string_t>);
yyjson::object& operator=(std::initializer_list<yyjson::writer::key_value_pair>);

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <yyjson_allocator Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
using yyjson::writer::key_value_ref_pair = std::pair<yyjson::key_string, yyjson::writer::value_ref>;
using yyjson::writer::const_key_value_ref_pair = std::pair<yyjson::key_string, yyjson::writer::const_value_ref>;
std::ranges::range_value_t<yyjson::object&>       -> yyjson::writer::key_value_ref_pair
std::ranges::range_value_t<const yyjson::object&> -> yyjson::writer::const_key_value_ref_pair
```

| Operation | Behavior |
| --- | --- |
| `find(key)`, `contains(key)` | Look up a key without inserting it. Both scan the object. |
| `obj[key]` | On a miss, a mutable object inserts `null` with a copied key. A `const` object throws `std::out_of_range`. |
| `emplace(key, value)` | Appends a member even if the key already exists. With `empty_array` or `empty_object`, returns a reference to the new container. |
| `try_emplace(key, value)` | Inserts only if the key is absent. The returned `bool` indicates whether insertion took place. |
| `erase(key)` | Removes **all** members with the key. |

**Example**

See [Add, change or remove a member](explore-and-edit-json.md#add-change-or-remove-a-member) and [when insertion shares a node](api-references.md#inserting-the-same-value-more-than-once).

```cpp
using namespace yyjson;

// Create a new mutable JSON object from a key-value-like range
auto obj = object(std::map<std::string, std::map<std::string, int>>{{"key0", {{"a", 0}, {"b", 1}}},
                                                                    {"key1", {{"c", 2}, {"d", 3}}}});

// Insert a new key-value pair
obj.emplace("key2", std::vector{4, 5});

// Insert an empty object and insert key-value pairs into it
auto nested = obj.emplace("key3", empty_object);
nested.emplace("g", 6);
nested.emplace("h", 7);

std::cout << obj.write() << std::endl;
// {"key0":{"a":0,"b":1},"key1":{"c":2,"d":3},"key2":[4,5],"key3":{"g":6,"h":7}}

// Key access and modify
obj["key2"] = std::map<std::string, int>{{"e", 4}, {"f", 5}};

std::cout << obj.write() << std::endl;
// {"key0":{"a":0,"b":1},"key1":{"c":2,"d":3},"key2":{"e":4,"f":5},"key3":{"g":6,"h":7}}
```
