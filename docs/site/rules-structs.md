# Structs

A struct converts to a JSON object whose keys are the names of its fields. The library finds the fields in one of two ways:

*   [Reflection](#reflection) finds them at compile time, with no registration. It applies to an aggregate.
*   [`VISITABLE_STRUCT`](#visitable_struct) registers them by a macro. It applies to a struct or class whose fields are public, such as one with a constructor of its own, and takes precedence over reflection.

## Reflection

The compile-time reflection converts a C++ struct to and from a JSON object by its field names, with no caster and no registration. [field-reflection](https://github.com/yosh-matsuda/field-reflection), which is included in this library, provides it:

```cpp
using namespace yyjson;

struct X
{
    int a;
    std::optional<double> b;
    std::string c = "default";
};

auto reflectable = X{.a = 1, .b = std::nullopt, .c = "x"};
auto serialized = object(reflectable);
// -> {"a":1,"c":"x"}

auto deserialized = cast<X>(serialized);
// -> X{.a = 1, .b = std::nullopt, .c = "x"}
```

A struct is converted when it satisfies the `field_reflection::field_namable` concept and the type of every field is convertible. In practice, the struct has to be

*   an [aggregate type](https://en.cppreference.com/w/cpp/types/is_aggregate): all its fields are public, and it declares no constructor and no virtual function;
*   default initializable.

A struct with a constructor of its own and public fields can be registered with [`VISITABLE_STRUCT`](#visitable_struct) instead, and one with private fields needs a [user-defined caster](rules-casters.md#user-defined-casters).

The other conditions depend on the C++ standard. C++26 static reflection is used with GCC 16 and `-std=c++26 -freflection`, unless the macro `FIELD_RFL_DISABLE_STD_REFLECTION` is defined to keep the C++20 rules:

| Feature | C++20 | C++26 reflection |
| --- | --- | --- |
| Base classes | not converted | converted, base fields first |
| Number of fields | at most 100 | any |
| `const` member | written, not read | written, not read |
| Reference member | not converted | written, not read |
| Enumerators converted by [name](rules-enums.md#enumerations) | values in [-128, 128] unless widened | all |
| Settings of a field written on the member | no, use [`yyjson::annotations`](rules-fields.md#annotations) | [C++26 annotations](rules-fields.md#c26-annotations) |

*   A struct that is written but not read, such as one with a `const` member, fails to compile where it is read, by `cast<T>`, `yyjson::read<T>` or any other function.
*   With C++26, `yyjson::annotations` of a derived class can rename the fields of its base classes as well.
*   A reflected struct with `begin()` and `end()` is still a JSON object of its fields. `std::array` converts to a JSON array.
*   An unannotated aggregate that only wraps a single input range base uses range conversion in both C++20 and C++26. It must itself be an input range and have no data members of its own.

A field that is a C array, such as `int a[3]` or `double m[2][3]`, converts to and from a JSON array as `std::array` does: a JSON array with more or fewer elements throws `yyjson::bad_cast`. A field that is a `char` array is an array of integers, as `std::array<char, N>` is; use `std::string` for text. These rules apply to the fields of a struct registered with `VISITABLE_STRUCT` as well. Only a `char` array given to `value` or `write` itself is a string, as a string literal is, and the string ends at the first NUL character or at the end of the array.

```cpp
struct Matrix
{
    char tag[2];
    double m[2][2];
};

auto json = yyjson::write(Matrix{{'a', 'b'}, {{1.0, 2.0}, {3.0, 4.0}}});
// -> {"tag":[97,98],"m":[[1.0,2.0],[3.0,4.0]]}
```

An empty struct, such as `struct Tag {};`, converts to and from `{}`, and the members of a JSON object read into it are ignored. The empty classes of the standard library and of cpp-yyjson keep their own meanings: `std::monostate` is JSON null, for example.

## `VISITABLE_STRUCT`

Use `VISITABLE_STRUCT` for a [class with a constructor and public fields](cpp-type-conversions.md#register-a-class-with-a-constructor), a struct with more than 100 fields under C++20, or a type where only some fields belong in JSON. The macro accepts up to 1365 fields. It specializes `yyjson::visit_struct<T>` and takes precedence over reflection. Registration requires a default constructor even for writing alone; otherwise a `static_assert` fails.

To change the [reflection example](#reflection), put the registration immediately after the definition of `X`, before any conversion. Now `c` never appears in JSON, and reading leaves it at its initializer:

```cpp
// register the fields except `c`
VISITABLE_STRUCT(X, a, b);

auto visitable = X{.a = 1, .b = std::nullopt, .c = "x"};
auto serialized = object(visitable);
// -> {"a":1}

auto deserialized = cast<X>(serialized);
// -> X{.a = 1, .b = std::nullopt, .c = "default"}
```
