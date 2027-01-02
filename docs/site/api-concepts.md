# Concepts

Use a concept to decide whether a function can accept a **C++ type**. To check a particular JSON value at run time, use `as_object()`, `as_array()` or a [conversion](api-dom-functions.md#yyjsoncast).

| Question | Check |
| --- | --- |
| Can I read text into `T` or write a `T`? | [`readable<T>` or `writable<T>`](#yyjsonreadablet-yyjsonwritablet) |
| Can I convert from a particular source type? | [`castable<Json, T>`](#yyjsoncastablejson-t) |
| Is this a DOM type? | [`json_value`, `json_object`, `json_array`](#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array) |
| Why can't a read populate a reflected field? | [Field assignment checks](#yyjsonfield_assignable-yyjsonall_fields_castable) |
| Can I pass my allocator to a DOM operation? | [`allocator_like`](#yyjsonallocator_like) |

## `yyjson::readable<T>`, `yyjson::writable<T>`

[`read<T>`](api-functions.md#yyjsonreadt) requires `readable<T>`. [`write`](api-functions.md#yyjsonwrite) and [`validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) require `writable<T>`.

```cpp
template <typename T>
concept readable = /* see below */;
template <typename T>
concept writable = /* see below */;
```

*   `readable<T>` checks that `T` is not a reference and is move-constructible. It checks `castable<yyjson::reader::const_value_ref, T>` and the conversions of types that `T` holds. It also checks for borrowed values such as `std::string_view` and `yyjson::json_view`, with the limits below. `yyjson::read_into` and `yyjson::merge_into` also need `T` to be move-assignable and not `const`.
*   `writable<T>` checks whether the writer can construct a `yyjson::value` from `const T&`. DOM value types also pass this check. The concept also checks the fields and elements of the recursive types that `T` holds. If `to_json` accepts only `T&&`, `yyjson::value(T{})` can compile even though `writable<T>` is false.
*   `yyjson::write(t)` requires `writable<T>`, but the concept does not compile the body of the write. If a caster result contains an unwritable recursive type, `writable<T>` can return true even though the write fails to compile. The type in the result can recur through an ordinary or derived container.
*   `writable<T>` can also return false when `yyjson::value(t)` compiles for a `const T&`. For example, a `final` caster with a template `to_json` can construct the DOM value despite an unwritable recursive field. See [Recursion through a derived container](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container).
*   In two cases, `readable<T>` or `writable<T>` can fail to compile instead of being false. In the first case, a constraint of a caster requires `readable` or `writable` of the type that the caster converts. A constraint that requires it of a type that holds that type has the same effect. `writable` does not reach such a caster when an earlier field of a reflected struct cannot be written. In the second case, a type holds itself only through the value that `to_json` of a caster returns.

### Limits of the ownership check

When the reader uses a [derived range](rules-structs.md#reflection), it does not inspect the storage fields of a user-defined container. Its insertion function must copy any strings the container keeps after the read.

Reflection constructs each key in `extra_keys` and `pattern_properties` maps from the JSON member name. A key of type `std::string_view` borrows that name. A user-defined key can also borrow it, even if its `from_json` caster would return a key with permanent storage. `read<T>`, `read_into` and `merge_into` can leave borrowed keys dangling even when `readable<T>` is true. Examples include:

*   A non-`final` caster has only `from_json(T&, const yyjson::reader::const_value_ref&)`. When the reader constructs a whole `T` by reflection, the check skips its reflected fields, including its `extra_keys` map.
*   A reflected aggregate has an `extra_keys` field and also supports insertion as a range of key-value pairs. Even if the whole-object conversion is ambiguous, the reader can still fill a field of this type by reflection.
*   A `final` caster has only an in-place `from_json` that the reader calls for a field. At the root or in a vector, the reader can instead use reflection and store borrowed keys.

The check does not inspect the value that a caster stores. If `from_json(T&, U)` keeps a `U` that holds a `std::string_view`, `readable<T>` is true and `read<T>` leaves the view dangling. See [how a wrapper template can reject such a `U`](rules-casters.md#wrapper-templates).

The check can also miss borrowed mapped values in `extra_keys` and `pattern_properties` maps. For text reads, use keys and mapped values that own any strings they keep. For example, use `std::string` for a string key. To keep borrowed keys or values, parse a document and call `doc.cast<T>()`. In the second example, `T` is the type that holds the field. Keep the document alive for every use of those keys and values. A cast constructs a new value, so it does not apply a patch as `merge_into` does.

See [Conversion rules](conversions.md#type-conversion-table) and [Compile errors](rules-errors.md#compile-errors).

## `yyjson::castable<Json, T>`

Checks whether [`yyjson::cast<T>(json)`](api-dom-functions.md#yyjsoncast) is well-formed for a source of type `Json`. A cast can borrow from its source, so `castable` can be true when `readable` is false.

```cpp
template <typename Json, typename T>
concept castable = requires(Json json) {
    { yyjson::cast<T>(json) };
};
```

```cpp
static_assert(yyjson::readable<std::vector<int>>);
static_assert(!yyjson::readable<std::string_view>);
static_assert(yyjson::castable<yyjson::reader::value, std::string_view>);
static_assert(yyjson::writable<std::map<std::string, int>>);
```

## `yyjson::json_value`, `yyjson::json_object`, `yyjson::json_array`

Use `yyjson::json_value` for a helper that accepts both parsed and mutable DOM values. Use the narrower concepts when the function needs object or array operations. For example, a lookup helper can accept both a read-only object reference and a mutable object without duplicating the lookup code.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

template <yyjson::json_object Object>
bool has_port(const Object& object)
{
    return object.contains("port");
}

int main()
{
    auto doc = yyjson::read(R"({"port":443})");
    static_assert(yyjson::json_value<decltype(doc)>);
    static_assert(!yyjson::json_object<decltype(doc)>);
    auto object = doc.as_object();
    if (!object)
    {
        std::cerr << "Expected an object\n";
        return 1;
    }
    yyjson::object edited(doc);
    edited.erase("port");
    std::cout << std::boolalpha << has_port(*object) << '\n';
    std::cout << has_port(edited) << '\n';
}
```

```text
true
false
```

`doc` has the same static type whether the input is `{}` or `[]`. The concept cannot tell which one was read. On an lvalue document, `as_object()` returns an optional `reader::const_object_ref`, which satisfies `json_object`.

| Concept | Reader types | Writer types |
| --- | --- | --- |
| `json_value<T>` | DOM values, arrays, objects and their references | DOM values, arrays, objects and their references |
| `json_object<T>` | Exactly `reader::const_object_ref` | `object`, `object_ref`, `const_object_ref` |
| `json_array<T>` | Exactly `reader::const_array_ref` | `array`, `array_ref`, `const_array_ref` |

In 2.8 the owning `reader::object` and `reader::array` satisfy `json_value` but **not** the narrower concepts. If you deduce a forwarding reference, test `std::remove_cvref_t<T>` to strip references and qualifiers. A caster's [`json_view`](api-casters.md#yyjsonjson_view) is not a DOM type.

## `yyjson::field_assignable`, `yyjson::all_fields_castable`

When diagnosing a [deleted read overload](rules-errors.md#compile-errors), distinguish constructing a value from assigning it to an existing member. For example, an integer converts to `int`, but the reader cannot assign it to a `const int` field.

```cpp
struct Server { int port; };
using Source = yyjson::reader::const_value_ref;
static_assert(yyjson::field_assignable<Source, int>);
static_assert(!yyjson::field_assignable<Source, const int>);
static_assert(yyjson::all_fields_castable<yyjson::reader::const_object_ref, Server>);
```

`field_assignable<Json, T>` checks one destination field. It accounts for C arrays and for a caster that [fills the field in place](rules-casters.md#reading-into-an-existing-field). `all_fields_castable<Json, T>` applies the field checks to a reflected struct with a `json_object` source. These are lower-level checks: they do not establish that a complete text read is possible, especially for recursive types or borrowed strings. Constrain application code with `readable<T>` or `castable<Json, T>` when that is the operation you need.

<a id="yyjsonyyjson_allocator"></a>

## `yyjson::allocator_like`

`yyjson::allocator_like<T>` checks whether the DOM API supports an allocator type. The previous name `yyjson::yyjson_allocator<T>` remains available. The following types satisfy the concept:

*   one of the [allocator classes](api-allocators.md#allocators);
*   a class whose `ptr()` returns a `std::shared_ptr<yyjson::allocator>` or a `yyjson::allocator*`;
*   `yyjson::allocator`, the C backend's table of allocation callbacks and their context.

Pass a named `yyjson::allocator` that [outlives the result](api-lifetimes.md#written-strings-and-allocators). The concept alone does not check the lifetime.
