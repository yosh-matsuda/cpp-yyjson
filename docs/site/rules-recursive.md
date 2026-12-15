# Recursive types

A struct may hold values of its own type, in a range, a map, a `yyjson::indirect`, a `std::unique_ptr`, a `std::shared_ptr` or a `std::variant`, or in another struct that holds it in turn. Such a recursive type converts from and to JSON as any other struct does, with the compile-time reflection, the `VISITABLE_STRUCT` macro or a user-defined caster:

```cpp
using namespace yyjson;

struct Tree
{
    int value;
    std::vector<Tree> children;
};

auto tree = read<Tree>(R"({"value":1,"children":[{"value":2,"children":[]}]})");
// -> Tree{1, {Tree{2, {}}}}
auto json = write(tree);
// -> {"value":1,"children":[{"value":2,"children":[]}]}
```

Each level of a recursive type is read by a call of its own, so a JSON string nested deeply enough would overflow the stack. To prevent that, reading counts the values of recursive types that are nested one inside the other on the current thread. It throws `yyjson::bad_cast` when there are more than `CPPYYJSON_RECURSION_DEPTH_LIMIT`, which is 256 by default. The limit applies to `cast`, `read<T>`, `read_into` and `merge_into` alike. Details of the count:

*   Only values of a recursive type are counted. The nesting of other types is fixed by their definitions.
*   Each value of a struct counts once. The pre-defined casters that hold it, such as `std::shared_ptr<Tree>`, are not counted. In types that hold each other, such as `A` holding a `B` that holds an `A`, both `A` and `B` count.
*   A type is recognized as recursive through the fields that the compile-time reflection or the `VISITABLE_STRUCT` macro finds, and through the template arguments of a class. A class with a user-defined caster whose fields are not visible this way is not counted, even if its caster reads values of its own type, so that caster has to limit the depth itself.
*   Writing is not limited, because the depth of the output is that of the C++ object. The values must not form a cycle, such as a `std::shared_ptr` that points back to an object that holds it: writing such a value recurses until the stack overflows.

An untagged `std::variant` tries its alternatives in turn, and reads the value again with the next alternative when one fails. Suppose two or more of its alternatives hold the variant again and accept the same kind of JSON value, such as two structs that both read a JSON object. Then each level of nesting can double the time to read a value whose innermost part fails. Reading therefore limits this backtracking:

*   Over the variants nested one inside the other, the number of such alternatives that accept the value is multiplied. The product may be at most 256: 8 levels of variants with two such alternatives, or 5 levels with three.
*   Beyond that, the variant throws `yyjson::bad_cast` as soon as one of those alternatives fails, without trying the next one.
*   A value that the first of those alternatives to be tried reads is still read at any depth up to `CPPYYJSON_RECURSION_DEPTH_LIMIT`.

To read deeper values of such a variant, [tag it](rules-tags.md#tagged-variants), so that it reads only the alternative that the tag names.

To change the limit, define `CPPYYJSON_RECURSION_DEPTH_LIMIT` before including `cpp_yyjson.hpp`, or set the CMake variable of the same name, which defines it for every target that links cpp-yyjson. `0` removes both the limit of depth and the limit of backtracking. Every translation unit of a program must see the same value.

## Fields of the enclosing type { #fields-of-the-type-that-holds-them }

A struct cannot hold a member of its own type by value. A range holds any number of such values. To hold one, use [`yyjson::indirect<T>`](api-utilities.md#yyjsonindirect). It keeps a value of `T` on the heap, and a copy of it holds a copy of that value. It is read and written as the value of `T`. Unlike a `std::unique_ptr`, it leaves the struct that holds it copyable, and it holds a value until a move takes it:

```cpp
using namespace yyjson;

struct Expr
{
    std::string op;
    std::optional<indirect<Expr>> lhs;
    std::optional<indirect<Expr>> rhs;
};

auto expr = read<Expr>(R"({"op":"+","lhs":{"op":"1"},"rhs":{"op":"2"}})");
auto copy = expr;        // copies the operands too
(*copy.lhs)->op = "x";   // expr is unchanged
auto json = write(expr);
// -> {"op":"+","lhs":{"op":"1"},"rhs":{"op":"2"}}
```

*   `indirect<T>` reads the JSON values that `T` reads, and not null. For a key that may be absent, wrap it in a `std::optional`, as any other value. For null, use `std::variant<std::monostate, indirect<T>>`.
*   After a move, an `indirect` holds no value. Writing it throws `std::invalid_argument` with the message `yyjson::indirect<T> has been moved from and holds no value to write`. `yyjson::validate` throws the same exception. Reading into it gives it a new value.
*   Its default constructor makes `T()` on the heap and is `explicit`, as that of `std::indirect` is. A struct with a field of `indirect<U>` is therefore value-initialized as `S()`, which `read<S>` does, but not as `S{}`, and `std::default_initializable<S>` is false. A field of `indirect<S>` in `S` itself makes `S()` construct without end. Put it in a `std::optional`, in a `std::variant` whose first alternative ends, or in a range.
*   A class `T` is constructed from a `T` or a class derived from it. Other arguments go after `std::in_place`, as in `indirect<std::string>(std::in_place, "text")`. This is the one place where the interface differs from `std::indirect`, whose constructor takes any argument that `T` is constructible from. The reflection of C++20 counts the fields of a struct by asking whether the struct is constructible from such arguments. A member that holds the struct through `std::indirect` then asks the same question about the struct again, which fails to compile.

`std::indirect` of C++26 is read and written in the same way. `yyjson::indirect` stays the class of the library under every standard. The [reflection](rules-structs.md#reflection) of C++20 can fail to compile for a struct that holds itself through `std::indirect`, because of the constructor of `std::indirect`. For example, it fails when that member is the first one. The reflection of C++26 (`-freflection`) and `VISITABLE_STRUCT` convert such a struct. Use `yyjson::indirect` in code that has to compile with the reflection of C++20.

## Recursion through a derived container { #a-type-that-holds-itself-through-a-derived-container }

A type can hold itself through a class derived from a standard container, such as `Twigs` below. The writer follows the container elements. To stop the recursion, `writable` does not check the same fields again. This affects the choice of conversion when a recursive element has an unwritable field:

```cpp
struct Twig;
struct Twigs : std::vector<Twig> {};
struct Twig
{
    int* raw;  // cannot be written
    Twigs kids;
};
```

*   A struct that holds `Twigs` and converts to `std::string_view` can fail the `writable` check. On GCC, version 2.2 wrote the string. Clang rejected the write because a constraint depended on itself. To keep the string, give the struct a caster that calls its string conversion.
*   Suppose that a struct holds a `Twig` and has a `final` caster. If `to_json` has overloads or is a template, `writable` can return false. Version 2.2 wrote the struct with the caster. Declare one `to_json`, or remove `final`.
*   Suppose that `to_json` of `T` returns a container of structs that hold `Twigs`. If `to_json` has overloads or is a template, `writable<T>` can return true even though `yyjson::write(t)` does not compile. The same can happen when the result contains another field with a user-defined caster. On GCC, version 2.2 returned false and could write a map of `T` through the map caster. Clang rejected the query because a constraint depended on itself.
*   If part of the caster result converts to a string, version 2.2 on GCC could write that part as the string. In 2.3, `writable<T>` can return true even though writing `T` or its enclosing type fails to compile.
*   If the caster's return value contains `T` again, `writable<T>` itself does not compile.
*   Suppose that a range has a single `to_json` that returns a container of structs that hold `Twigs`. `writable` can return false even when the elements of the original range are writable. On GCC, version 2.2 could skip the caster and write those elements.
*   A recursive map can fail the write check even when its caster returns a vector of writable elements. The path back to the map can pass through another derived container or through an ordinary container. For example, the mapped struct of `Berries` can hold `std::vector<std::variant<int*, Berries>>`. Version 2.2 on GCC wrote this map through its caster. Clang rejected the write because a constraint depended on itself. To keep the array, assign the vector to `yyjson::writer::value_ref` in an in-place caster.
*   A user-defined caster can have a template `to_json` that requires `yyjson::writable` of its argument. If a recursive derived container contains that type, `writable` of an outer type can fail to compile. Version 2.2 on GCC could skip the constraint when the caster of an outer type wrote the value. Declare `to_json` as a function that takes `const T&`.
