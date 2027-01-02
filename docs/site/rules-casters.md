# User-defined casters

A user-defined caster converts a type that the [built-in conversions](conversions.md) do not handle, or converts it in another way. Specialize `yyjson::caster<X>` and give it the static member functions below. See [Write your first caster](caster.md) for a complete example.

The caster usually takes precedence over the other conversions of the type. For example, a recursive map can fail the write check even when its caster returns an array. See [Recursion through a derived container](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container). To convert one field in another way and keep the conversion of its type elsewhere, see [A caster for one field](#a-caster-for-one-field).

Some needs are met without a caster:

| Purpose | Without a caster |
| --- | --- |
| Give a struct JSON keys other than its field names, or skip fields | [`yyjson::annotations`, C++26 annotations or `VISITABLE_STRUCT`](rules-fields.md#annotations) |
| Tell the alternatives of a `std::variant` by a member that names them | [`internal_tag` or `adjacent_tag`](rules-tags.md#tagged-variants) |
| Keep a part of the JSON as it is | a field of [`yyjson::value`](rules-dom.md#json-values-as-fields) |

The forms of a caster are listed below in the order to choose them:

| Purpose | Form | Direction |
| --- | --- | --- |
| Convert to and from another type, such as a struct to a string | [translator](#translator): `X from_json(U)` and `U to_json(const X&)` | read and write |
| Read into a field that cannot be copied or moved | [in-place translator](#reading-into-an-existing-field): `void from_json(X&, U)` | read |
| Write members that depend on the value | [emitter](#writing-members-with-an-emitter): `void to_json(object_emitter&, const X&)` | write |
| Leave a field out of the JSON object | [`should_omit`](#omitting-a-field-with-no-value): `bool should_omit(const X&)` | write |
| Let the JSON leave out a field of the type | [`presence_type`](#presence-type): `using presence_type = std::optional<T>` | read |
| Decide how to read a value from its content, such as an object of keys known only at run time | [`from_json` that takes a `json_view`](#reading-a-json-value-in-a-caster) | read |
| The same, with the DOM API | [`from_json` that takes a JSON value](#reading-a-json-value-in-a-caster) | read |

Casters that convert C++ values or read a [`yyjson::json_view`](#reading-a-json-value-in-a-caster) can avoid a temporary document. A caster that takes a DOM value also works with the data binding API, but that API reads the value through a document. Both APIs give the same result if no object has duplicate keys and the emitter follows its [rules](#writing-members-with-an-emitter).

Some rules apply to all forms:

*   A caster needs only the functions that are used: `from_json` to read the type, `to_json` to write it. The two do not have to be symmetric.
*   The casters apply recursively. The value that a translator returns and the values given to an emitter are converted with their own casters.
*   `to_json` may take a parameter pack `Ts... ts` after the value. It receives `yyjson::copy_string` when a document is told to copy the strings that it is given; see [Lifetimes](api-lifetimes.md#lifetimes). Only a `to_json` that [fills a JSON value](#writing-into-a-json-value-in-a-caster) needs it. A translator and an emitter can leave it out: the value that a translator returns is converted with the `copy_string` of the call, and an emitter copies the strings that it is given.

## Translator

A translator converts `X` to and from another type `U` that cpp-yyjson already handles. `to_json` returns the value to write, and `from_json` takes the value that was read:

```cpp
#include <charconv>
#include <format>
using namespace yyjson;

struct Color
{
    std::uint8_t r, g, b;
};

template <>
struct yyjson::caster<Color>
{
    // "#rrggbb"
    static Color from_json(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#') throw yyjson::bad_cast("Color is not constructible from JSON");
        const auto byte = [&](std::size_t i)
        {
            const auto* first = hex.data() + i;
            auto v = std::uint8_t();
            const auto [end, ec] = std::from_chars(first, first + 2, v, 16);
            if (ec != std::errc() || end != first + 2) throw yyjson::bad_cast("Color is not constructible from JSON");
            return v;
        };
        return {byte(1), byte(3), byte(5)};
    }
    static std::string to_json(const Color& c)
    {
        return std::format("#{:02x}{:02x}{:02x}", c.r, c.g, c.b);
    }
};

auto colors = read<std::vector<Color>>(R"(["#ff8000","#000000"])");
// -> {{255, 128, 0}, {0, 0, 0}}
auto json = write(colors);
// -> ["#ff8000","#000000"]
auto arr = array(colors);  // the DOM API uses the same caster
auto first = cast<Color>(arr[0]);
// -> {255, 128, 0}
```

`cast<Color>(json)` is then `caster<Color>::from_json(cast<std::string_view>(json))`, and `yyjson::read<Color>` reads the string straight into the parameter. The value that `to_json` returns can be anything that `yyjson::value` can be constructed from, including a `yyjson::value`, which is written as it is. To avoid a copy of a large member, see [what `to_json` returns](#what-to_json-returns).

The parameter of `from_json` can have any type that `cast` converts a JSON value to:

*   A struct or a range of structs that mirrors the JSON, which `from_json` converts to `X`. This converts between two shapes of data.
*   A type with a translator of its own.
*   [`yyjson::value`, `yyjson::object` or `yyjson::array`](rules-dom.md#json-values-as-fields), which receives a copy of the JSON value that `X` can keep.

The parameter can be taken by value, by `const&` or by `&&`, and a non-const lvalue reference is given the value that was read. A `std::string_view` refers to the JSON string only during the call.

The library finds the type of the parameter from the type of the function, which brings these rules:

*   There is one function of each form. The type of the parameter cannot be found for two functions of the same form, such as `from_json(int)` and `from_json(double)`, nor for a function template.
*   A `from_json` that takes a JSON value of the DOM API, such as `const reader::const_value_ref&` or a template parameter, is the [form that takes a JSON value](#reading-a-json-value-in-a-caster), not a translator. When the caster has both, that form is used. A parameter of type `yyjson::value`, `yyjson::object` or `yyjson::array` makes a translator, since these types own their documents.
*   A caster whose `from_json` cannot be called in any form is a compile error, and so is a parameter of type `X`.

### Return a value or refer to one { #what-to_json-returns }

The type that `to_json` returns decides whether the writer copies your data. An owning type hands over a value. A type that only refers to data lets the writer read your object in place.

| Return | What the writer does | Use it for |
| --- | --- | --- |
| A value, such as `std::string`, `std::vector<T>` or a struct | Takes the value | Data that `to_json` creates |
| `const T&` | Copies the object and writes the copy | The same as a value |
| `std::string_view` or `const char*` | Reads the characters in place | A string member |
| `std::span<const T>` | Reads the elements in place | An array in contiguous memory, or a part of it |
| Another view, such as `std::views::filter` or `std::views::transform` | Reads the elements that the view gives | Some of the elements, or converted elements |
| `std::cref(x)` | Reads `x` in place, as its own type | A struct, a type with its own caster or settings, or a type that you do not know |

For example, a view leaves out the hidden tracks without a second vector:

```cpp
struct Track
{
    std::string title;
    bool hidden = false;
};
struct Album
{
    std::vector<Track> tracks;
};

template <>
struct yyjson::caster<Album>
{
    static auto to_json(const Album& album)
    {
        return album.tracks | std::views::filter([](const Track& t) { return !t.hidden; });
    }
};

auto json = yyjson::write(Album{{{"Intro"}, {"Demo", true}}});
// -> [{"title":"Intro","hidden":false}]
```

A wrapper that holds any type can return `std::cref`. The value inside is then written with its own caster and [settings](api-annotations.md):

```cpp
template <typename T>
struct Tracked
{
    T value{};
    int changes = 0;
};

template <typename T>
struct yyjson::caster<Tracked<T>>
{
    static auto to_json(const Tracked<T>& t)
    {
        return std::cref(t.value);
    }
};

auto text = yyjson::write(Tracked<Track>{{"Intro"}});
// -> {"title":"Intro","hidden":false}
auto list = yyjson::write(Tracked<std::vector<int>>{{1, 2}});
// -> [1,2]
```

Choose in this order:

1.  Return a value if `to_json` creates it.
2.  Return a view if the JSON holds only a part of your data, or a converted form of it.
3.  Return `std::cref` if the JSON holds an existing object as it is. For a string member, `std::string_view` has the same effect.

An object that you refer to must stay valid and unchanged while the writer reads it:

*   `yyjson::write` reads it until the call returns.
*   A [document](api-lifetimes.md#strings-that-a-mutable-document-is-built-from), such as `yyjson::value(t)`, refers to its strings for as long as you use the document. To copy the strings, pass `yyjson::copy_string`. If `t` is a temporary object, the document copies the strings that its casters return. It does not copy the strings behind a smart pointer, so pass `yyjson::copy_string` for them. A caster that [fills a JSON value](#writing-into-a-json-value-in-a-caster) must copy its strings with `yyjson::copy_string` itself.

`std::cref` takes no C array. Return a `std::span` for one.

Two mistakes leave the writer with invalid data:

*   **Do not refer to a local variable of `to_json`.** The variable is destroyed when the function returns. Return it by value.
*   **Do not refer to a buffer that the caster uses again.** A nested value can call the same caster, which then changes the buffer while the writer still reads the outer value. Return the buffer by value or by `const T&`, which copies it.

A view of a container does not use a caster or the settings of the container type itself. `std::cref` does. A `std::reference_wrapper` has this meaning only as the result of `to_json`, and only from version 2.8.

## Read into an existing field { #reading-into-an-existing-field }

`from_json` has an in-place form, which fills an object that exists instead of returning a new one:

```cpp
static void from_json(X& field, U value);
```

Use it for a field that cannot be copied or moved and therefore cannot be returned, such as `std::atomic<int>` or a proxy object that stands for another member:

```cpp
template <>
struct yyjson::caster<std::atomic<int>>
{
    static void from_json(std::atomic<int>& field, int value)
    {
        field = value;
    }
    static int to_json(const std::atomic<int>& field)
    {
        return field.load();
    }
};
```

The library calls the in-place form where it already owns the object: for a field of a struct that the compile-time reflection converts or that the `VISITABLE_STRUCT` macro registers. Any other value, such as the root value or an element of a container, is read by giving `X()` to the in-place form, if `X` is default constructible and movable. Otherwise the caster needs the form that returns `X`. When the caster has both forms, a field uses the in-place form, and any other value uses the form that returns `X`.

An in-place form can store the value in another member of the same struct, as a proxy object does. `yyjson::read_into` keeps a value that `from_json` stores this way, as `yyjson::read<T>` does. For this, it assigns the fields of `T()` to the struct before it reads.

A field is read in this order:

1.  `caster<field_type>::from_json(field, json)`, if the caster has it. This is the in-place form of a `from_json` that takes the JSON value itself, described in [Read a JSON value in a caster](#reading-a-json-value-in-a-caster). `std::optional` uses this form to read JSON null as a missing key and a JSON object into the value of the field in place.
2.  `caster<field_type>::from_json(field, cast<U>(json))`, the in-place translator, if the caster has it.
3.  `cast<field_type>`, which calls the `from_json` that returns the value if the caster has it, and a pre-defined conversion otherwise.

The struct that holds such a field must still be movable, because `cast` and `yyjson::read<T>` return the struct by value, and `yyjson::read<T>` needs it default constructible as well. Write the copy or move operations by hand when a field does not have them:

```cpp
struct Counter
{
    std::string name;
    std::atomic<int> hits;

    Counter() = default;
    Counter(const Counter& other) : name(other.name), hits(other.hits.load()) {}
    Counter& operator=(const Counter& other)
    {
        name = other.name;
        hits = other.hits.load();
        return *this;
    }
};
VISITABLE_STRUCT(Counter, name, hits);

auto counter = yyjson::read<Counter>(R"({"name":"b","hits":9})");
// -> Counter{.name = "b", .hits = 9}
```

## Write members with an emitter { #writing-members-with-an-emitter }

`to_json` can write the members of a JSON object, or the elements of a JSON array, one by one through an *emitter*. Use it when the members depend on the value. The first parameter is `yyjson::object_emitter&` to write a JSON object or `yyjson::array_emitter&` to write a JSON array:

```cpp
struct Shape
{
    std::string kind;
    std::optional<double> radius;
    std::vector<std::string> tags;
};

template <>
struct yyjson::caster<Shape>
{
    static void to_json(yyjson::object_emitter& out, const Shape& s)
    {
        out.emplace("kind", s.kind);
        if (s.radius) out.emplace("r", *s.radius);
        out.emplace_array("tags", [&](yyjson::array_emitter& tags) {
            for (const auto& t : s.tags) tags.emplace_back(t);
        });
    }
};

auto json = yyjson::write(Shape{"circle", 1.5, {"a", "b"}});
// -> {"kind":"circle","r":1.5,"tags":["a","b"]}
```

| `object_emitter` | `array_emitter` |
| --- | --- |
| `emplace(key, value)` | `emplace_back(value)` |
| `emplace_object(key, [](object_emitter&) {...})` | `emplace_back_object([](object_emitter&) {...})` |
| `emplace_array(key, [](array_emitter&) {...})` | `emplace_back_array([](array_emitter&) {...})` |
| `emplace_members(value)` | No equivalent: arrays have no named members. |

The value is anything that `yyjson::value` can be constructed from, so the casters apply to it recursively. The function given to `emplace_object` or `emplace_array` fills the nested object or array.

The same emitter works with both APIs. With [`yyjson::write`](api-functions.md#yyjsonwrite), it writes the members straight to the string. With `yyjson::value`, `yyjson::object` and the other ways to build a document, it adds them to the document. Either way, the emitter copies every key and string that it is given, so a caster may emplace a local string. `emplace`, `emplace_object`, `emplace_array`, `emplace_members` and `emplace_back` accept `yyjson::copy_string` as a last argument, which changes nothing.

`emplace_members` appends the members of the JSON object that its value is written as, instead of one member whose value it is. The value is a struct that the [compile-time reflection](rules-structs.md#reflection) or the `VISITABLE_STRUCT` macro writes, a type whose caster writes through `object_emitter`, or a range of key-value pairs such as `std::map`. The fields of a struct are written as in any other object of it: a field that holds no value is [omitted](#omitting-a-field-with-no-value), and `yyjson::field` renames, skips and tags them. Any other type, such as a number, an array, a type whose caster takes `yyjson::writer::object_ref&` or a translator, does not compile:

```cpp
struct Params
{
    int timeout = 1000;
    std::optional<int> num_gpus;
};

struct Request
{
    Params params;
    std::vector<std::vector<double>> terms;
};

template <>
struct yyjson::caster<Request>
{
    static void to_json(yyjson::object_emitter& out, const Request& r)
    {
        out.emplace_members(r.params);
        out.emplace_array("sparse_objective", [&](yyjson::array_emitter& a) {
            for (const auto& t : r.terms) a.emplace_back(t);
        });
    }
};

auto json = yyjson::write(Request{{.timeout = 500}, {{1.5, 0, 1}, {2.0, 1}}});
// -> {"timeout":500,"sparse_objective":[[1.5,0.0,1.0],[2.0,1.0]]}
```

A member is written when it is emplaced:

*   An emitter cannot remove, replace or read what it wrote, and it does not check for a duplicate key, also between the members that `emplace_members` appends and the others. Decide what to write before emplacing it.
*   Inside a nested callback, append only through its parameter (`tags` in the example). Appending to the outer emitter (`out`) throws `std::logic_error` in both direct writes and DOM construction.

For a single object or array, [`emit_object` and `emit_array`](api-functions.md#emit) let you use the same emitters without a caster. In both forms, the writer converts the values you append but does not validate their C++ constraints.

An emitter writes a JSON object or a JSON array. To write a value whose JSON kind depends on the value, such as a string or an object, use a translator that returns a `std::variant` instead.

An emitter only writes. A caster with an emitter reads the type with a translator `from_json`, or with no `from_json` as the compile-time reflection reads it.

## Omit a field with no value { #omitting-a-field-with-no-value }

If a `std::optional` field holds no value, the writer omits it from the JSON object. In the [reflection example](rules-structs.md#reflection), the writer omits field `b` of struct `X` for this reason.

Another type gets the same treatment from its caster. The static member function `should_omit` returns `true` for a value that the JSON object must not hold. For a type `maybe<T>` of a program:

```cpp
template <typename T>
struct maybe
{
    bool has_value = false;
    T value{};
    explicit operator bool() const { return has_value; }
    const T& operator*() const { return value; }
};

template <typename T>
struct yyjson::caster<maybe<T>>
{
    static bool should_omit(const maybe<T>& m)
    {
        return !m;
    }
    static T to_json(const maybe<T>& m)
    {
        return *m;
    }
};

struct Config
{
    int port = 8080;
    maybe<std::string> host;
};

auto json = yyjson::write(Config());
// -> {"port":8080}
```

This applies both to a struct that the compile-time reflection converts and to a struct that the `VISITABLE_STRUCT` macro registers.

`std::optional` needs no work, because the library gives `caster<std::optional<T>>` a `should_omit`. A specialization of your own for a `std::optional` type replaces the one that the library gives. Define `should_omit` and the in-place `from_json(T&, json_view)` in it as well, to keep the behavior of a `std::optional` field.

A caster that has `should_omit` and no `to_json` is enough for a type that the compile-time reflection already writes. The reflection continues to write the value, and `should_omit` only decides whether the field appears.

## Let the JSON leave out a field { #presence-type }

A `std::optional<int>` field may be absent from the JSON, even under [`yyjson::strict`](rules-policies.md#read-policies). A field whose type has a caster normally may not. The library sees only the type of the field and does not know what the caster holds. The caster says so with `presence_type`:

```cpp
template <typename T>
struct Setting
{
    T value{};
    bool from_user = false;
};

template <typename T>
struct yyjson::caster<Setting<T>>
{
    using presence_type = T;

    static auto to_json(const Setting<T>& s)
    {
        return std::cref(s.value);
    }
    static void from_json(Setting<T>& s, T value)
    {
        s.value = std::move(value);
        s.from_user = true;
    }
    static bool should_omit(const Setting<T>& s)
    requires requires { yyjson::caster<T>::should_omit(s.value); }
    {
        return yyjson::caster<T>::should_omit(s.value);
    }
};

struct Options
{
    Setting<int> port;
    Setting<std::optional<int>> threads;
};

auto options = yyjson::read<Options>(R"({"port":80})", yyjson::strict);
auto text = yyjson::write(options);
// -> {"port":80}
yyjson::read<Options>(R"({"threads":4})", yyjson::strict);
// throws: the required key "port" is missing (line 1, column 1, pos 0); reading the key "port" of Options
```

`presence_type` names a type. The library then decides whether the key may be left out, and whether `null` means a missing key, as it does for a field of that type. Here `threads` follows the rules of `std::optional<int>`, and `port` follows the rules of `int`.

It changes only how a struct reads a field of the caster's type:

| JSON of `threads` | Read policies | Without `presence_type` | With `presence_type = std::optional<int>` |
| --- | --- | --- | --- |
| No key | none | The field keeps its initial value | The same |
| No key | `yyjson::reject_missing_keys` or `yyjson::strict` | Error | The field keeps its initial value |
| `null` | none | `from_json` receives an empty `std::optional` | The field keeps its initial value, and `from_json` is not called |
| `null` | `yyjson::reject_null_as_missing` or `yyjson::strict` | `from_json` receives an empty `std::optional` | Error |
| `4` | any | `from_json` receives `4` | The same |

The last column is what a plain `std::optional<int>` field does.

*   **The value still goes through the caster.** `presence_type` does not convert anything. `from_json` can take another type, such as a `std::string_view` for a `presence_type` of `std::optional<int>`.
*   **A `null` that means a missing key does not call `from_json`.** If your `from_json` must run for `null`, for example to call a setter, do not declare `presence_type`.
*   **The written JSON does not change.** Add [`should_omit`](#omitting-a-field-with-no-value) to leave out an empty value. Without it, an empty value is written as `null`, which `yyjson::strict` then rejects. `yyjson::validate` does not report this.
*   **Array elements, map values and the root always go to `from_json`**, also for `null`. They have no key to leave out.
*   **In a struct with [`yyjson::as_array`](api-annotations.md#yyjsonas_array-yyjsonextra_items), `null` at the element is always an error**, as for a `std::optional` field. Such a field needs `should_omit`, or the array that you write cannot be read back.
*   `yyjson::merge_into` reads `null` for the field as it does for a field of the named type.
*   The [JSON Schema](json-schema.md) of a struct for reading lists a key in `required`, and accepts `null`, by the same rules. The schema for writing still allows any `null` that `to_json` can return.

Name any complete type that a field can have. In most wrappers, it is the type of the value inside:

| `presence_type` | Under `yyjson::strict` |
| --- | --- |
| `int`, `std::string` or another type without a default | The key is required, as without a declaration |
| `std::optional<int>` | The key may be left out, and `null` is an error |
| `std::optional<std::optional<int>>` | The key may be left out, and `null` is a value that `from_json` receives |
| Another type whose caster has a `presence_type`, or a [transparent struct](rules-fields.md#a-struct-as-the-value-of-its-field) | As for the type inside |

A chain of declarations that leads back to the same type is a compile error. So is [`yyjson::required`](api-annotations.md#yyjsonrequired) on a field that `presence_type` lets the JSON leave out. A [`with_caster<T, X>`](api-utilities.md#yyjsonwith_caster) field uses the `presence_type` of `X`. `presence_type` has a meaning only from version 2.8. Earlier versions ignore it.

## Write a caster for a wrapper template { #wrapper-templates }

The library cannot see what a class with private members holds. It knows only the name of the type and its caster. Two habits keep a wrapper template safe:

```cpp
template <typename Owner, typename T>
class Field
{
    T value_{};

public:
    const T& get() const { return value_; }
    void set(T value) { value_ = std::move(value); }
};

template <typename Owner, typename T>
struct yyjson::caster<Field<Owner, T>>
{
    static const T& to_json(const Field<Owner, T>& field)
    {
        return field.get();
    }
    static void from_json(Field<Owner, T>& field, T value)
    {
        static_assert(yyjson::readable<T>, "T keeps a view of the JSON");
        field.set(std::move(value));
    }
};

struct User
{
    Field<User*, int> id;
    Field<User*, std::string> name;
};

auto user = yyjson::read<User>(R"({"id":7,"name":"Ann"})");
auto text = yyjson::write(user);
// -> {"id":7,"name":"Ann"}
```

**Check that the value owns its data.** `from_json` keeps `value` after it returns. If `T` holds a `std::string_view`, the view can point into JSON that `read<T>` frees. `yyjson::readable` of the wrapper does not report this, because a caster may also use a view only during the call. The `static_assert` stops the compilation instead. It also finds a view inside a struct that `T` holds.

*   Put the check in the body of `from_json`. In a `requires` clause, it fails to compile for a type that holds itself.
*   `readable<Field<...>>` stays true. The error appears where the program reads the type.
*   The check also rejects `doc.cast<T>()`, which can borrow from a document that you keep. Leave the check out if your users need such a cast, and document the lifetime.

**Pass a type that is only a tag as a pointer.** Here `User` names the owner, and a `Field` holds no `User`. The library assumes that a class with private members holds its template arguments that are classes. With `Field<User, int>`, it would take `User` for a [recursive type](rules-recursive.md). Then `castable` can be true for a type that cannot be read, and some conversions do not compile. `User*` avoids this.

## Skip every field of a type { #skipping-every-field-of-a-type }

Declare `static constexpr bool skip = true` in the caster of a type that never belongs to the JSON, such as a cache or a callback. Every reflected struct then neither reads nor writes its fields of this type, as if each field had [`yyjson::skip`](api-annotations.md#yyjsonskip):

```cpp
struct Cache
{
    std::map<int, double> values;
};

template <>
struct yyjson::caster<Cache>
{
    static constexpr bool skip = true;
};

struct Model
{
    int order = 2;
    Cache cache;
};

auto json = yyjson::write(Model());
// -> {"order":2}
```

*   The caster needs no other function.
*   `skip` must have exactly the type `bool`. A function, an enumerator or an integer named `skip` has no effect.
*   `read_into` gives the field its value in `T()`, as for a field with `yyjson::skip`. `merge_into` keeps the value that the field has.
*   The field takes no other setting, such as `yyjson::rename`.
*   `skip` applies only to the fields of a struct that the compile-time reflection converts. `VISITABLE_STRUCT` lists its fields itself.

## Read a JSON value in a caster { #reading-a-json-value-in-a-caster }

The [view classes](api-casters.md#yyjsonjson_view) require the bundled backend or external yyjson 0.12.0 or later. The DOM form below works with older backends too.

`from_json` can take the JSON value itself as a `yyjson::json_view` and return `X`. Use it when a caster decides how to read a value from its content, such as an object whose keys are known only at run time, or a union that a [tagged variant](rules-tags.md#tagged-variants) cannot describe:

```cpp
template <>
struct yyjson::caster<X>
{
    static X from_json(yyjson::json_view json)
    {
        const auto obj = json.cast<yyjson::json_object_view>();
        auto result = X();
        for (const auto& [key, value] : obj)
        {
            if (key == "a")
                result.a = value.cast<decltype(result.a)>();
            else if (key == "b")
                result.b = value.cast<decltype(result.b)>();
            else if (key == "c")
                result.c = value.cast<decltype(result.c)>();
        }
        return result;
    }
};
```

A `json_view` is a read-only view of a JSON value:

*   It has the reading functions of `yyjson::reader::const_value_ref`: `is_*`, `as_*` and `cast<U>()`.
*   To require an object or an array, use `cast<yyjson::json_object_view>()` or `cast<yyjson::json_array_view>()`. A different JSON kind throws `yyjson::bad_cast` with `kind() == yyjson::error_kind::type`.
*   To try a kind without an exception, use `as_object()` or `as_array()`. A different kind gives an empty `std::optional`. Both forms give the same views, with iterators, `size()`, `empty()`, `operator[]` and `cast<U>()`.
*   `cast<U>()` can also give a container of views, such as `std::vector<yyjson::json_view>` or `std::map<std::string, yyjson::json_view>`. These views are valid as long as the view that the caster takes.
*   The view of an object also has `find(key)` and `contains(key)`, which find the first member of the key.
*   `operator[]` throws `std::out_of_range` for an index or a key that is not there.
*   The view, and the strings that it gives, are valid until the caster returns. This also holds for a view that the caster of an inner type keeps in the value that it returns: the outer caster must not use that view. When the inner caster returns, the cast of a mutable document frees the copy of the inner value.

Both APIs give the caster a view. If `cast<U>()` fails within a selected member or element, the error path identifies the failing value. Only a text read that can locate the value also gives a position.

*   `cast` gives a view of the value in the document. The value of a mutable document, such as a `yyjson::value`, is first copied into an immutable document, which is freed when the caster returns. The path of a `yyjson::bad_cast` from the copy names the value in the mutable document.
*   On a supported direct read, `yyjson::read<T>` gives a view of the string, even for elements of a range or map. The view reads what the caster requests. After the caster returns, the reader checks the rest of the value for syntax errors. The caster can use `cast<U>()` to read a selected value as `U`. See [Key lookup](performance.md#key-lookup) for the cost.

`from_json` can also take the JSON value of the DOM API, as a template parameter:

```cpp
template <typename Json>
static X from_json(const Json& json);
```

The result is the same as with `cast`, but `yyjson::read<T>` builds a document for this form. A `json_view` or a [translator](#translator) can avoid that document on a supported direct read. Enclosing types and read flags can still require one. See [Write casters that convert C++ values](performance.md#write-casters-that-convert-c-values). A caster that keeps the JSON value can be a translator from [`yyjson::value`](rules-dom.md#json-values-as-fields).

The parameter can also be the value of one DOM API only, such as `const yyjson::reader::const_value_ref&` or `const yyjson::writer::const_value_ref&`. If the other API casts, the caster gets a copy of the value in a document of its own API. The copy is freed when the caster returns, so the result must not refer to it. The path of a `yyjson::bad_cast` from the copy names the value in the original document. `yyjson::read<T>` gives such a caster a value of the reader API.

Both forms have an in-place form that fills a field, as the [in-place translator](#reading-into-an-existing-field) does:

```cpp
static void from_json(X& field, yyjson::json_view json);
template <typename Json>
static void from_json(X& field, const Json& json);
```

## Write into a JSON value in a caster { #writing-into-a-json-value-in-a-caster }

`to_json` can also fill a JSON value of the DOM API that it takes as its first parameter: `writer::object_ref&`, `writer::array_ref&` or `writer::value_ref&`. `yyjson::write` then builds a temporary document for each value that the caster fills. Prefer an [emitter](#writing-members-with-an-emitter) for a JSON object or array, and a [translator](#translator) for any other value, which both APIs use without a document.

A caster is given an emitter only when its `to_json` takes none of these three reference types. A template such as `template <typename V> static void to_json(V& out, const X& x)` is therefore given `writer::object_ref&`.

The document that such a `to_json` fills refers to the strings that it is given as lvalues, unless it is told to copy them; it copies a `std::string` given as an rvalue. Pass `ts...` on with the strings of the value, so that they are copied when the caller asks for `copy_string`, and move a local string or give it `copy_string`, because the local is destroyed when `to_json` returns:

```cpp
struct Account
{
    std::string name;
    std::string domain;
    int id;
};

template <>
struct yyjson::caster<Account>
{
    template <typename... Ts>
    static void to_json(yyjson::writer::object_ref& obj, const Account& a, Ts... ts)
    {
        obj.emplace("name", a.name, ts...);              // a string of the value
        auto label = a.name + "@" + a.domain;
        obj.emplace("label", std::move(label));          // a local string, moved
        auto id = std::to_string(a.id);
        obj.emplace(id, a.domain, yyjson::copy_string);  // a local key, copied
    }
};
```

The same applies to a translator that returns a `yyjson::value`, `yyjson::object` or `yyjson::array`: the strings it refers to must outlive the return, so move or copy a local string into it. The strings of the value it returns are copied into the document of the caller, so a translator does not need `ts...`.

## A caster for one field

A specialization of `yyjson::caster<T>` changes the conversion of `T` everywhere. To convert only one field, or the elements of one range, in another way, give the field the type [`yyjson::with_caster<T, X>`](api-utilities.md#yyjsonwith_caster). It holds a `T` and converts it with the class `X`, which has the static member functions of a caster for `T`. The other values of type `T` keep their conversion:

```cpp
#include <charconv>
#include <format>

struct Hex
{
    static std::string to_json(int v) { return std::format("{:x}", v); }
    static int from_json(std::string_view s)
    {
        auto v = 0;
        const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
        if (ec != std::errc() || end != s.data() + s.size()) throw yyjson::bad_cast("int is not constructible from JSON");
        return v;
    }
};

struct Mask
{
    static std::string to_json(const std::string&) { return "***"; }
};

struct Account
{
    yyjson::with_caster<int, Hex> id;
    yyjson::with_caster<std::string, Mask> password;
    std::vector<yyjson::with_caster<int, Hex>> keys;
    int level = 0;
};

auto json = yyjson::write(Account{255, "pw", {10, 11}, 1});
// -> {"id":"ff","password":"***","keys":["a","b"],"level":1}
auto account = yyjson::read<Account>(R"({"id":"1f","password":"secret","keys":["c"]})");
// -> id 31, password "secret", keys {12}
int& id = account.id;  // the wrapper converts to a reference to the value that it holds
```

The rules:

*   `X` takes the forms of a caster: a [translator](#translator), an [in-place translator](#reading-into-an-existing-field), an [emitter](#writing-members-with-an-emitter), a `from_json` that takes a [`json_view` or a JSON value](#reading-a-json-value-in-a-caster), and a `to_json` that [fills a JSON value](#writing-into-a-json-value-in-a-caster). If `X` is an incomplete type, or has neither `from_json` nor `to_json`, `yyjson::readable` and `yyjson::writable` of the wrapper are `false`. A read or a write of the wrapper is then a compile error.
*   If `X` has a `to_json` that cannot take a `const T&`, `yyjson::writable` of the wrapper is `false`. In that case, `yyjson::write(w)` does not compile. If `X` has a `from_json` that gives no `T`, `yyjson::readable` of the wrapper is `false`.
*   If `X` is `final`, the library finds a `to_json` or a `from_json` with overloads or a template only when it can call it with `T`. Suppose that such a function cannot convert `T`, and that `X` converts `T` in the other direction. Then the library ignores the function. That direction converts `T` as the caster of `T` does, as version 2.2 did.
*   Suppose `w` is a `with_caster<int, X>` and `X` writes `"converted"`. Both `yyjson::value v(w)` and `yyjson::value v = w` write `"converted"`: the forwarding constructor is not `explicit`. Assignment (`v = w`) also writes `"converted"`. For an empty `yyjson::array arr`, `arr.emplace_back({w})` gives `[["converted"]]`: the list contains the converted value.
*   A `with_caster<yyjson::value, X>` lvalue can convert directly to `yyjson::value&`. Suppose `w` holds `42` and `X` writes `"converted"`. Direct initialization and assignment still write `"converted"`. But `yyjson::value v = w` copies the held value `42`, and `arr.emplace_back({w})` gives `[[42]]` in an initially empty array.
*   `arr.emplace_back(yyjson::empty_array)` takes the `empty_array_t` tag and appends `[]`. For a `with_caster<empty_array_t, X>` argument, the forwarding overload uses `X` when `X` writes a string. If `X` only accepts an `int` for writing, the wrapper converts to the tag and the fixed-type overload appends `[]`.
*   A direction that `X` leaves out converts `T` as the caster of `T` does. In the example, `Mask` has no `from_json`, so `password` reads the JSON string as it is. Such a field does not read back what it writes: `"***"` is read as `"***"`.
*   `merge_into` replaces the whole `T` when `X` has no `from_json`, as for a [translator](#translator).
*   A field of the wrapper is omitted when `X` has [`should_omit`](#omitting-a-field-with-no-value) and it returns `true`. The `should_omit` of the caster of `T` is not called.
*   [`yyjson::default_`](rules-fields.md#default-values-and-required-keys) compares the `T` values, not the JSON that `X` writes. With `Mask`, a password other than the default is written, though its JSON is the same `"***"`. `yyjson::default_from<&f>` takes a function that returns the wrapper type.
*   To make the key optional, put the wrapper inside: `std::optional<yyjson::with_caster<T, X>>`, or `yyjson::nullable<...>` for `null`. In `yyjson::with_caster<std::optional<T>, X>`, `X` converts the whole `std::optional`, and the field has no default: its key is required, as for any other type.
*   A map whose keys are wrappers is written as an array of `[key, value]` pairs, as maps whose keys have a user-defined caster are.
*   An exception that `X` throws reaches the caller as it is. A `yyjson::bad_cast` gets the path of the field, such as `/id`, as in any caster. In an untagged variant, only a `yyjson::bad_cast` makes the variant try the next alternative.
*   The field takes the [constraints](rules-constraints.md#constraints). `yyjson::satisfies<f>` takes a function of the wrapper type or of `T`. A keyword of a JSON kind, such as `yyjson::max_length`, checks the JSON value that `X` reads, as in [Values that a caster reads](rules-constraints.md#values-that-a-caster-reads).
