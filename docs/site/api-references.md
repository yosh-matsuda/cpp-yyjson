# References, strings and DOM operations

For signatures, see [read-only values](api-dom.md) and [mutable values](api-mutable.md). For a working example of copying a subtree before editing it, see [Edit an independent copy](explore-and-edit-json.md#edit-an-independent-copy).

## Reference classes

The member functions of the JSON classes return *reference classes*, which refer to a value in a document without owning the document:

| Namespace | Value | Array | Object |
| --- | --- | --- | --- |
| `yyjson::reader` | `const_value_ref` | `const_array_ref` | `const_object_ref` |
| `yyjson::writer` | `value_ref`, `const_value_ref` | `array_ref`, `const_array_ref` | `object_ref`, `const_object_ref` |

A reference class has the same member functions as the owning class of the same kind; the `const_` classes have only the `const` ones. Assigning to a `value_ref` changes the value in the document that it refers to.

To keep a subtree beyond the [lifetime of a reference](api-lifetimes.md#owning-and-reference-classes), construct a mutable owner (`yyjson::value`, `array` or `object`). The source type determines whether the new owner shares the original node:

| Source | Result of construction |
| --- | --- |
| `reader::const_*_ref` | An independent copy of the subtree in a new mutable document. |
| `writer::const_*_ref` | An independent deep copy, even though the original document is mutable. |
| `writer::value_ref`, `writer::array_ref`, `writer::object_ref` | A shared node and document. Changes through either owner affect the other. |

```cpp
using namespace yyjson;

auto doc = read(R"({"point":{"x":1,"y":2}})");
auto point = object((*doc.as_object())["point"]);  // a mutable copy
point["x"] = 10;

std::cout << point.write() << " " << doc.write() << std::endl;
// {"x":10,"y":2} {"point":{"x":1,"y":2}}
```

## `yyjson::json_string`, `yyjson::key_string`

Two classes derived from `std::string_view`:

*   `yyjson::json_string` holds the JSON text that a `write` function returns. It owns the buffer, and its copies share it, so the text stays valid as long as one copy exists. It converts implicitly to `std::string`, so the result can initialize a `std::string`, be assigned to one, or be passed where a `std::string` is expected; each conversion copies the text. A `json_string` written with a `dynamic_allocator` or a `pool_allocator` keeps the allocator alive; one written with a `stack_pool_allocator` or an `yyjson::allocator` does not ([Lifetimes](api-lifetimes.md#lifetimes)).
*   `yyjson::key_string` is the first element of each pair you get when iterating over an object. It borrows the key. `explicit operator const char*() const` returns a pointer to its characters. Keys are NUL-terminated except when a `std::string_view` supplied without `yyjson::copy_string` has no terminating NUL. [`std::format`](#stdformat-support) accepts the same options as for `std::string_view`.

```cpp
using namespace yyjson;

auto text = read(R"({"a":1})").write();  // the document is destroyed here, the text is not
std::cout << text << std::endl;
// {"a":1}
```

## `yyjson::copy_string`, `yyjson::empty_array`, `yyjson::empty_object`

Tag values that the constructors and the insertion functions of the mutable classes take.

```cpp
struct copy_string_t {} inline constexpr copy_string;
struct empty_array_t {} inline constexpr empty_array;
struct empty_object_t {} inline constexpr empty_object;
```

*   `yyjson::copy_string` makes the document copy the strings that it is built from, instead of referring to them; see [Lifetimes](api-lifetimes.md#lifetimes).
*   `yyjson::empty_array` and `yyjson::empty_object` insert an empty array or object and return a reference to it, as the `emplace` functions of [`yyjson::array`](api-mutable.md#yyjsonarray) and [`yyjson::object`](api-mutable.md#yyjsonobject) show.

```cpp
auto str = std::string("temporary");
auto obj = yyjson::object();
obj.emplace("name", str, yyjson::copy_string);
auto items = obj.emplace("items", yyjson::empty_array);
items.emplace_back(1);
str.clear();
std::cout << obj.write() << std::endl;
// {"name":"temporary","items":[1]}
```

## Comparison

```cpp
template <typename L, typename R>  // JSON values: DOM classes and reference classes, immutable or mutable
bool operator==(const L& left, const R& right);
```

`operator==` compares JSON content, not document identity:

*   Numbers compare by their value. An integer and a real number are equal when they are the same number exactly, so `1` and `1.0` are equal and `9007199254740993` and `9007199254740992.0` are not. `0.0` and `-0.0` are equal, and NaN, which yyjson reads only with `yyjson::ReadFlag::AllowInfAndNan`, is equal to nothing.
*   Strings compare byte for byte. A raw number from `ReadFlag::NumberAsRaw` or `ReadFlag::BignumAsRaw` compares equal only to another raw value with the same text. The [constraints](rules-constraints.md#values-of-several-json-kinds) `const_`, `enum_` and `unique_items` instead compare raw numbers numerically.
*   Arrays are equal when they have the same elements in the same order.
*   Objects are equal when they have the same members in any order. A member of one object matches a member of the other with the same name and an equal value. If an object repeats a name, the other object must hold each of those members as many times.

An immutable value compares with a mutable one, and an owning class with a reference class. `!=` is the negation. A JSON value does not compare with a C++ value; [cast](api-dom-functions.md#yyjsoncast) it first. Comparing two objects of n members takes time proportional to n when their members are in the same order, and to n log n otherwise. A name that repeats k times adds time proportional to k².

```cpp
using namespace yyjson;

auto doc = read(R"({"id":1,"tags":["a","b"]})");
auto obj = object{{"tags", array{"a", "b"}}, {"id", 1.0}};
std::cout << std::boolalpha << (doc == obj) << std::endl;
// true
```

## `std::format` support

cpp-yyjson specializes `std::formatter` for the JSON classes and the reference classes. They format as compact JSON text, as `write()` gives:

```cpp
using namespace yyjson;

auto obj = object{{"a", 1}, {"b", "text"}};
std::cout << std::format("{}", obj) << std::endl;
// {"a":1,"b":"text"}
```

`yyjson::key_string`, the key of an object member, is formattable with the same options as `std::string_view`:

```cpp
using namespace yyjson;

auto doc = read(R"({"a":1,"bc":[2]})");
for (const auto obj = *doc.as_object(); const auto& [key, value] : obj)
{
    std::cout << std::format("{:>3}: {}", key, value) << std::endl;
}
//   a: 1
//  bc: [2]
```

`yyjson::json_string`, the string that `write` returns, is formattable with the empty format specification `{}` only, as in `std::format("{}", yyjson::write(x))`.

## Conversion from immutable to mutable

To change a document that `yyjson::read` returned, construct a mutable class from it. This copies the document.

```cpp
using namespace yyjson;

auto doc = read(R"({"id":1,"name":"café","tags":["a","b"]})");
auto obj = object(doc);
obj["name"] = "tea";
obj["tags"].as_array()->emplace_back("c");
std::cout << obj.write() << std::endl;
// {"id":1,"name":"tea","tags":["a","b","c"]}
```

## Insert the same value more than once { #inserting-the-same-value-more-than-once }

For a mutable `yyjson::value`, `array` or `object`, insertion and assignment have different effects:

*   `emplace` functions and initializer lists link a node that does not yet belong to a container. Subsequent changes to the source appear in that container.
*   Inserting an already linked node copies its current value.
*   Assigning to a member or element, as in `obj["a"] = v` or `arr[0] = v`, always copies the value.

```cpp
using namespace yyjson;

auto v = value(1);
auto arr = array();
arr.emplace_back(v);  // links v into arr
arr.emplace_back(v);  // copies v
v = 2;
std::cout << arr.write() << std::endl;
// [2,1]
```
