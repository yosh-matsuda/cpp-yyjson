# Utilities

## `yyjson::nullable`

Use `nullable<T>` when an empty field should appear as JSON `null`. To distinguish a missing key from an explicit `null`, see [Preserve an explicit null](field-names-and-defaults.md#preserve-an-explicit-null).

```cpp
template <typename T>
class nullable
{
public:
    using value_type = T;

    constexpr nullable() noexcept;                    // empty
    constexpr nullable(std::nullopt_t) noexcept;      // empty
    template <typename U = T>
    constexpr explicit(!std::is_convertible_v<U, T>) nullable(U&& u);
    template <typename... Us>
    constexpr explicit nullable(std::in_place_t, Us&&... us);

    constexpr nullable& operator=(std::nullopt_t) noexcept;
    template <typename U = T>
    constexpr nullable& operator=(U&& u);

    constexpr bool has_value() const noexcept;
    constexpr explicit operator bool() const noexcept;
    constexpr const T& operator*() const& noexcept;   // and the overloads for T&, const T&& and T&&
    constexpr const T* operator->() const noexcept;
    constexpr T* operator->() noexcept;
    constexpr const T& value() const&;                // throws std::bad_optional_access when empty; and the other overloads
    template <typename U>
    constexpr T value_or(U&& u) const&;               // and the overload for &&

    constexpr void reset() noexcept;
    template <typename... Us>
    constexpr T& emplace(Us&&... us);
    constexpr void swap(nullable& other) noexcept(std::is_nothrow_swappable_v<std::optional<T>>);
    friend constexpr void swap(nullable& lhs, nullable& rhs) noexcept(noexcept(lhs.swap(rhs)));
};
template <typename T>
nullable(T) -> nullable<T>;

// == and <=> with std::nullopt and with nullable<U>: an empty nullable is equal to an empty one and less than a value
// == with a value of U
```

`nullable<T>` supports a subset of the `std::optional<T>` interface. Its [conversion rules](rules-fields.md#default-values-and-required-keys) differ:

*   `null` gives an empty `nullable`, and an empty `nullable` is written as `null`. This is the same at every position: the root, a field, an element, a value of a map and an element of a tuple.
*   As a field of a struct, the key is not optional. Under [`yyjson::reject_missing_keys`](api-options.md#read-policies), an object without the key is rejected, as for a field of `T`. Without the policy, the field keeps its initializer.
*   `std::optional<yyjson::nullable<T>>` as a field tells three states: the key is absent (`std::nullopt`), the value is `null` (an empty `nullable`), and the value is a `T`.

`nullable<std::optional<U>>` and `nullable<nullable<U>>` are compile errors.

```cpp
struct Profile
{
    std::string name;
    yyjson::nullable<std::string> email;
    std::optional<yyjson::nullable<int>> age;
};

auto p = yyjson::read<Profile>(R"({"name":"Ann","email":null,"age":null})");
// -> p.email is empty, p.age holds an empty nullable
yyjson::write(Profile{"Bob", std::nullopt, std::nullopt});  // -> {"name":"Bob","email":null}
```

## `yyjson::indirect`

For a copyable recursive model, see [Copy a recursive configuration without sharing nodes](recursive-and-variant-types.md#copy-a-chain-of-fallbacks).

Stores a `T` on the heap so a [recursive struct](rules-recursive.md#fields-of-the-type-that-holds-them) can contain a value of its own type. The JSON representation is the same as for `T`.

```cpp
template <typename T>
class indirect
{
public:
    using value_type = T;
    using pointer = T*;
    using const_pointer = const T*;

    constexpr explicit indirect();                    // holds T()
    constexpr indirect(const indirect& other);        // copies the value
    constexpr indirect(indirect&& other) noexcept;    // other holds no value afterwards
    template <typename U = T>
    constexpr explicit indirect(U&& u);               // T(std::forward<U>(u)); a class T from T or a class derived from T only
    template <typename... Us>
    constexpr explicit indirect(std::in_place_t, Us&&... us);
    template <typename I, typename... Us>
    constexpr explicit indirect(std::in_place_t, std::initializer_list<I> il, Us&&... us);
    constexpr ~indirect();

    constexpr indirect& operator=(const indirect& other);
    constexpr indirect& operator=(indirect&& other) noexcept;
    template <typename U = T>
    constexpr indirect& operator=(U&& u);             // a class T from T or a class derived from T only

    constexpr const T& operator*() const& noexcept;   // and the overloads for T&, const T&& and T&&
    constexpr const_pointer operator->() const noexcept;
    constexpr pointer operator->() noexcept;
    constexpr bool valueless_after_move() const noexcept;

    constexpr void swap(indirect& other) noexcept;
    friend constexpr void swap(indirect& lhs, indirect& rhs) noexcept;
};
template <typename T>
indirect(T) -> indirect<T>;

// ==, <=> of two indirects and of an indirect and a value, by the values they hold;
// one that holds no value compares equal to another that holds none and less than any other
template <typename T>
struct std::hash<yyjson::indirect<T>>;  // when std::hash<T> is enabled
```

The interface follows C++26 `std::indirect` without allocator support, with one additional restriction. For a class type `T`, direct construction and assignment accept only `T` or a derived class. Pass other constructor arguments after `std::in_place`. This avoids a recursive constructibility check during C++20 reflection: `std::indirect` would ask whether `T` accepts the same argument that reflection is already testing.

*   `T` may be incomplete where `indirect<T>` is the type of a member.
*   After a move, dereferencing the `indirect` is undefined. Writing it throws `std::invalid_argument`, and reading into it gives it a new value.
*   The default constructor is `explicit`. A struct with a member of `indirect<U>` is value-initialized as `S()`, not `S{}`.
*   `std::indirect` is read and written in the same way. `yyjson::indirect` is not an alias of it under C++26.

```cpp
struct Expr
{
    std::string op;
    std::optional<yyjson::indirect<Expr>> lhs;
};

auto expr = Expr{.op = "-", .lhs = yyjson::indirect<Expr>(Expr{.op = "1", .lhs = std::nullopt})};
yyjson::write(expr);  // -> {"op":"-","lhs":{"op":"1"}}

auto text = yyjson::indirect<std::string>(std::in_place, "text");  // not from "text" alone: std::string is a class
```

## `yyjson::with_caster`

Uses `X` to customize conversion of a particular `T` without changing other uses of `T`. See [A caster for one field](rules-casters.md#a-caster-for-one-field).

```cpp
template <typename T, typename X>
class with_caster
{
public:
    using value_type = T;
    using caster_type = X;

    T value;

    constexpr with_caster() = default;
    template <typename U = T>
    constexpr explicit(!std::is_convertible_v<U, T>) with_caster(U&& u);  // not from a with_caster or std::in_place
    constexpr with_caster(std::initializer_list<E> list);                 // when T has a value_type E and takes such a list
    template <typename... Args>
    constexpr explicit with_caster(std::in_place_t, Args&&... args);

    constexpr T& operator*() & noexcept;          // and the overloads for const T& and T&&
    constexpr T* operator->() noexcept;           // and the overload for const T*
    constexpr operator T&() & noexcept;
    constexpr operator const T&() const& noexcept;
    constexpr operator T() &&;
};

// == and <=> of two with_casters of the same T and X, and of a with_caster and a value of U, by the values;
// == and <=> of with_casters of another T or X are deleted
template <typename T, typename X>
struct std::hash<yyjson::with_caster<T, X>>;               // when std::hash<T> is enabled
template <typename T, typename X, typename CharT>
struct std::formatter<yyjson::with_caster<T, X>, CharT>;   // formats the value as std::formatter<T, CharT> does
// std::basic_common_reference: the common reference of T and U, so that with_caster<int, X> and int are comparable
```

`X` supplies [static caster functions](api-casters.md#yyjsoncastert): `from_json`, `to_json` or both, and optionally `should_omit` and `presence_type`. A missing direction uses the normal conversion for `T`.

*   The wrapper has the size of `T`. It is trivial when `T` is, but it is not an aggregate.
*   The reference that `operator*`, `operator->` and the conversions to a reference return refers to `value`. A compiler can warn when a reference binds to the value of a temporary wrapper, such as `const std::string& s = make().password;`.
*   `with_caster<with_caster<T, X>, Y>` is a compile error.
*   The formatter formats the value, not the JSON that `X` writes.
*   A `with_caster<std::string, X>` has no common reference with a `std::string_view`, because a `std::string` and a `std::string_view` have none.

```cpp
yyjson::with_caster<int, Hex> h = 26;
yyjson::write(h);                                         // -> "1a"
yyjson::read<yyjson::with_caster<int, Hex>>(R"("ff")");  // -> holds 255
auto less = h < 30;                                       // -> true
std::format("{}", h);                                     // -> "26"
```

## `yyjson::any_of_variant`, `yyjson::alt`

Like `anyOf` in JSON Schema, `any_of_variant` lets you set [constraints on each alternative](rules-variants.md#alternatives-with-constraints).

The [account lookup example](recursive-and-variant-types.md#choose-between-untagged-alternatives) shows how `std::variant`, `any_of_variant` and `one_of_variant` handle requests that contain both an ID and a name.

```cpp
template <typename T, auto... Settings>
struct alt;  // declared only

template <typename... As>
struct any_of_variant : std::variant</* T of each A */...>
{
    using variant_type = std::variant</* T of each A */...>;
    using variant_type::variant_type;
    using variant_type::operator=;
};

// std::variant_size and std::variant_alternative of any_of_variant<As...> are those of variant_type
```

*   Each `A` of `As` is a type `T` or `yyjson::alt<T, settings...>`. `yyjson::alt<T>` is `T`.
*   Use the same settings as for a field of type `T`: [constraints](api-constraints.md#constraints), [element constraints](api-constraints.md#constraints-of-elements), [combinators](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of), [`yyjson::matches<T>`](api-constraints.md#yyjsonmatchest) and, for structs, object keywords.
*   Refer to a JSON key with [`yyjson::property("key", s...)`](api-annotations.md#yyjsonproperty) or [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired). This works for structs, `yyjson::value`, `yyjson::object` and variants with struct alternatives, subject to the [rules for nested objects](rules-conditions.md#keywords-of-an-object-at-a-field). Neither `yyjson::field` nor the bare `yyjson::required` tag is valid inside `yyjson::alt`.
*   Inside `yyjson::alt`, `yyjson::additional_properties(false)` accepts only the keys named by `yyjson::property` in that alternative and any tag keys.
*   Pass a setting by value or by pointer to a `constexpr` variable. Before C++26, use a pointer for settings made from a `std::string_view` variable and for `yyjson::dependent_required`.
*   A read tries the alternatives as an untagged `std::variant` does. An alternative reads a value only if the value converts to `T` and satisfies its settings. `write` does not check the settings. [`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) and a `write` with `with_validation` check them.
*   If no alternative reads the value, the read throws `yyjson::bad_cast`. The message gives the reason of each alternative, as in [Untagged variants](rules-variants.md#untagged-variants).
*   These are compile errors: `yyjson::alt` at another position, `yyjson::alt` in `yyjson::alt`, `yyjson::required` directly in `yyjson::alt`, `yyjson::rename` in `yyjson::field` in `yyjson::alt`, and `yyjson::internal_tag` or `yyjson::adjacent_tag` on the variant.

The setting [`yyjson::any_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) is a different feature, which constrains the value of a field.

```cpp
using Id = yyjson::any_of_variant<yyjson::alt<int, yyjson::minimum(1)>, yyjson::alt<std::string, yyjson::max_length(8)>>;

auto id = yyjson::read<Id>(R"("ab")");  // -> holds "ab", id.index() is 1
yyjson::write(Id(std::in_place_index<0>, 7));  // -> 7
```

## `yyjson::one_of_variant`

A variant whose value must match exactly one alternative, as `oneOf` of JSON Schema. See [Exactly one alternative](rules-variants.md#exactly-one-alternative).

```cpp
template <typename... As>
struct one_of_variant : std::variant</* T of each A */...>
{
    using variant_type = std::variant</* T of each A */...>;
    using variant_type::variant_type;
    using variant_type::operator=;
};

// std::variant_size and std::variant_alternative of one_of_variant<As...> are those of variant_type
```

*   The template arguments, `yyjson::alt`, the write and the compile errors are those of [`yyjson::any_of_variant`](#yyjsonany_of_variant-yyjsonalt).
*   An alternative matches a value if it reads the value under `yyjson::reject_missing_keys`, `yyjson::reject_null_as_missing` and its own policies, and the value satisfies its settings. Of the policies of the call, only `yyjson::reject_unknown_keys` changes the match: it closes every struct that the alternatives read. Thus a plain read of an alternative alone can accept a value that the variant rejects.
*   The read gives the only alternative that matches, and applies the policies of the call to it. If no alternative or two alternatives match, the read throws `yyjson::bad_cast`. If no alternative matches, the message gives the reason of each alternative.
*   If the direct reader cannot tell whether another alternative matches, it reads through a document. After a match, the reader skips alternatives that cannot match the same value. For example, two structs can require different string constants for a key that each struct lists only once. The reader does not run the constructors of skipped alternatives. A stricter policy on the call can require a second read of the selected alternative. For recursive variants, this read counts toward the [backtracking limit](rules-recursive.md#recursive-types).
*   An alternative can read only values that another alternative reads. When the library proves it, the alternative is a compile error. The library compares null, booleans, numbers, strings and arrays by their bounds. It compares structs by their keys and the bounds of their fields, and other types by their kinds of JSON values. It does not compare the elements of arrays. The setting `yyjson::one_of` takes such subschemas.

```cpp
using Range = yyjson::one_of_variant<yyjson::alt<int, yyjson::minimum(0)>, yyjson::alt<int, yyjson::maximum(10)>>;

yyjson::read<Range>("-1").index();  // -> 1
yyjson::read<Range>("5");           // throws yyjson::bad_cast: the value matches more than one alternative
```

## `yyjson::overloaded`

Combines lambdas into one function object, for `std::visit` and the `inspect(visitor)` member function.

```cpp
template <typename... Ts>
struct overloaded : Ts...
{
    using Ts::operator()...;
};
```

It resolves a call as the common overloaded-lambda helper does:

```cpp
auto val = yyjson::read(R"({"id":1,"name":"cpp-yyjson","ok":true})");
auto obj = *val.as_object();

auto id = std::visit(yyjson::overloaded{
                         [](std::uint64_t value) { return std::to_string(value); },
                         [](std::int64_t value) { return std::to_string(value); },
                         [](const auto&) { return std::string(); }
                     },
                     obj["id"].inspect());

auto name = std::visit(yyjson::overloaded{
                           [](std::string_view value) { return std::string(value); },
                           [](const auto&) { return std::string(); }
                       },
                       obj["name"].inspect());

std::cout << id << ", " << name << std::endl;
// 1, cpp-yyjson
```

It also supports recursive visitors. If no lambda matches the arguments of a call, `overloaded` calls itself again with itself as the first argument, which a lambda takes as a `self` parameter. Store a recursive visitor in a non-`const` object, because `self` is passed as `overloaded&`.

```cpp
using namespace yyjson;

// Count the values in a document
auto count = std::size_t{0};
auto walk = overloaded{
    [&](auto& self, reader::const_value_ref value) -> void {
        ++count;
        value.inspect(self);
    },
    [](auto&, auto) {},
    [](auto& self, reader::const_array_ref array) {
        for (const auto child : array)
        {
            self(child);
        }
    },
    [](auto& self, reader::const_object_ref object) {
        for (const auto& [key, child] : object)
        {
            self(child);
        }
    }
};

auto doc = yyjson::read(R"({"items":[1,{"nested":[2,3]}]})");
// Pass a reference: a reader::value would match the catch-all lambda exactly
walk(reader::const_value_ref(doc));
std::cout << count << std::endl;
// 7
```
