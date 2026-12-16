# Lifetimes

Keep the document alive while using a DOM reference. If the document borrows text, keep that storage alive too. By contrast, [`read<T>`](api-functions.md#yyjsonreadt) expects an owning result, subject to the [limits of the ownership check](api-concepts.md#limits-of-the-ownership-check), and `write(t)` returns an owning string.

## Owning and reference classes

Copying a `yyjson::reader::value`, `reader::array` or `reader::object` keeps the same document alive. It does not duplicate the JSON.

[Reference classes](api-references.md#reference-classes), such as the `const_object_ref` that `as_object()` returns for an lvalue, do not own the document. A reference must not outlive the owning value that it came from. Calling `as_object()` on an rvalue returns an owning class instead:

```cpp
using namespace yyjson;

auto doc = read(R"({"a":1})");
auto ref = *doc.as_object();                  // reader::const_object_ref: valid while doc lives
auto obj = *read(R"({"b":2})").as_object();  // reader::object: keeps its document alive
std::cout << ref.write() << " ";
std::cout << obj.write() << std::endl;
// {"a":1} {"b":2}
```

In C++20, `for (const auto& v : *doc.as_array())` has undefined behavior: the temporary `std::optional` is destroyed before iteration. C++23 [extends the lifetime of the temporary](https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2022/p2718r0.html). The following idiom works in both versions and checks that `doc` is an array:

```cpp
if (auto array = doc.as_array())
{
    for (const auto& value : *array)
        std::cout << value.write() << '\n';
}
```

Copy-constructing a mutable `yyjson::value`, `array` or `object` shares the node: changes through either owner are visible to both. For an independent copy, explicitly construct from a [read-only reference class](api-references.md#reference-classes), for example `yyjson::object(yyjson::writer::const_object_ref(obj))`.

## Strings that a document returns

A `std::string_view` from `as_string()` on an lvalue, `as_raw()` or an object key borrows the underlying characters. Normally the parsed document owns them. With [`ReadFlag::ReadInsitu`](api-dom-functions.md#in-place-parsing), they can instead reside in the input buffer. Mutable documents can also borrow strings from your code. Copy the text to `std::string` before releasing or reusing its storage.

## Input strings for mutable documents { #strings-that-a-mutable-document-is-built-from }

Mutable constructors and insertion functions normally borrow strings. Keep their characters alive and at a stable address, or pass [`yyjson::copy_string`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object) to copy them into the document. An rvalue `std::string` is copied automatically, including one inside an rvalue range, map or struct.

```cpp
using namespace yyjson;

struct Tag
{
    std::string name;
};

auto tag = Tag{"red"};
auto refers = object(tag);
auto copies = object(tag, copy_string);
tag.name[0] = 'b';
tag.name[1] = 'l';
tag.name[2] = 'u';

std::cout << refers.write() << std::endl;
// {"name":"blu"}
std::cout << copies.write() << std::endl;
// {"name":"red"}
```

`refers` sees the new bytes because changing individual characters leaves the buffer in place. The DOM stores the original length: resizing the string can leave that length stale, and reallocating or destroying the buffer invalidates the pointer. The same borrowing rules apply to keys passed to `emplace`. In contrast, a missing key inserted by [mutable `operator[]`](api-mutable.md#yyjsonobject) is copied.

## Written strings and allocators

A [`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string) owns its buffer and can outlive the document. A plain `std::string_view` into that result does not keep the buffer alive. The [span overload](api-dom.md#writing-into-a-buffer) returns a view into your own buffer instead.

| Allocator | Kept alive by the documents and strings made with it |
| --- | --- |
| `dynamic_allocator`, `pool_allocator` | Yes |
| `stack_pool_allocator`, an `yyjson::allocator` | No: the program must keep the allocator alive and unchanged while they are in use |
