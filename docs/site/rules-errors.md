# Error reporting and diagnostics

The functions of the library report a failure with one of these exceptions:

| Exception | Thrown by | When |
| --- | --- | --- |
| `yyjson::read_error` | `yyjson::read`, `read<T>`, `read_into`, `merge_into` | The text is not JSON, or not as the `ReadFlag`s relax it, or memory cannot be allocated. `what()` tells the position, such as `at line 1, column 7, pos 6`, and `code()` returns the `yyjson_read_code`. |
| `yyjson::bad_cast` | `cast<T>`, `read<T>`, `read_into`, `merge_into`, the constructors of `yyjson::array` and `yyjson::object` from a value | A JSON value does not convert to the C++ type, or exceeds the [recursion limit](rules-recursive.md#recursive-types). It tells the [path and the position](#conversion-errors) of the value. |
| `yyjson::write_error` | `write`, the `write` member functions, the conversion of a struct with `yyjson::as_array` into a document, the constructors of mutable values | The value cannot be written, such as NaN without `WriteFlag::AllowInfAndNan` or a struct with [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) that has an empty `std::optional` before a value. A value of an enum that is written by its names and has no name cannot be written either. `yyjson::validate` also throws this exception for such an enum. Or a buffer is too small, or memory cannot be allocated. `code()` returns the `yyjson_write_code`. |
| `std::invalid_argument` | `yyjson::read` | The length given is longer than a `std::string` or a `std::string_view`. The library cannot check the length given with a `char*` or a `const char*`. |
| `std::invalid_argument` | `yyjson::read` | `ReadFlag::ReadInsitu` is given with a string that is const. With a `std::string`, the length is not given, or the string does not hold `YYJSON_PADDING_SIZE` bytes after the length. The library cannot check the padding of a `char*`. |
| `std::invalid_argument` | `read<T>`, `read_into`, `merge_into` | `ReadFlag::ReadInsitu` is given. These functions read a const string. |
| `std::invalid_argument` | `write`, the constructors of mutable values, `yyjson::validate` | A [tagged variant](rules-tags.md#tagged-variants) cannot be written with its tag: an alternative of an internal tag is not a JSON object, or a [field that holds the tag](rules-tags.md#a-field-that-holds-the-tag) names another alternative. An adjacent tag field cannot accompany an unnamed `std::monostate`. A map of extra or pattern keys cannot hold the key of a field or tag. A [`yyjson::indirect`](rules-recursive.md#recursive-types) holds no value after a move. |
| `std::logic_error` | [Direct `write`](api-build.md#backend-versions) | A caster appends to an outer [emitter](rules-casters.md#writing-members-with-an-emitter) while the function given to `emplace_object` or `emplace_array` runs. |
| `std::out_of_range` | `operator[]` of an object, except an object of the DOM API that is mutable and not const; `operator[]` of a `json_object_view` or a `json_array_view` | The key or the index is not there. In a caster, this exception goes to the caller of `read<T>` or `cast<T>` as `std::out_of_range`. |
| `std::format_error` | `std::vformat` with a JSON value or a `yyjson::json_string` | The format specification is not empty, such as `{:q}`. With `std::format`, such a specification is a compile error. |
| `std::bad_alloc` | the functions that allocate memory | Memory cannot be allocated. A read can also report this as a `read_error`, and a write as a `write_error`. |

The next sections describe the errors of reading and converting:

*   [Read errors](#read-errors): the text is not valid JSON.
*   [Conversion errors](#conversion-errors): a JSON value does not convert to the C++ type.
*   [Compile errors](#compile-errors): a C++ type does not convert at all.

## Read errors

`yyjson::read`, `read<T>`, `read_into` and `merge_into` throw `yyjson::read_error` when the text is not valid JSON. `what()` tells the reason and the position of the error. `code()` returns the [`yyjson_read_code`](https://ibireme.github.io/yyjson/doc/doxygen/html/yyjson_8h.html), so a program can tell a failed allocation, `YYJSON_READ_ERROR_MEMORY_ALLOCATION`, from malformed text without parsing the message:

```cpp
try
{
    auto val = yyjson::read(R"({"a":1,})");
}
catch (const yyjson::read_error& e)
{
    e.what();  // "Read JSON error: trailing comma is not allowed at line 1, column 7, pos 6"
    e.code();  // YYJSON_READ_ERROR_JSON_STRUCTURE
}
```

[`ReadFlag`](api-options.md#yyjsonreadflag) relaxes what valid JSON means, such as `ReadFlag::AllowTrailingCommas`.

## Conversion errors

`what()` of a `yyjson::bad_cast` has four parts:

1.  A description in the words of JSON, such as `expected an integer, got a string`. For a number out of range, `what()` gives the conversion error and the input number, as in `the number is greater than the maximum 255, got 3000`.
2.  The path of the value from the value being cast, after ` at `.
3.  The position in the text, in parentheses, when `read<T>`, `read_into` or `merge_into` read the text.
4.  A note for the developer, after `; `. It names the C++ type, such as `reading int` or `reading the key "age" of User`. The compiler spells the type, such as `std::__cxx11::basic_string<char>`.

When a number exceeds the C++ type's range, `message()` reports a tighter declared bound on that side, including an exclusive bound. `what()` keeps the conversion error for the type. For other library conversion errors, `what()` starts with `message()`.

`message()` contains no C++ type, path, position, or text taken from the input. It can name a declared key or bound, even when the input contains the same spelling. For example, a renamed field supplies its declared JSON name. A key that `extra_keys` captures or `pattern_properties` matches comes from the input.

For a struct's own `dependent_required`, the message names the trigger and lists all keys that the failed rule requires, including any present keys. At other positions, the message does not name these keys. See the [reference](api-exceptions.md#yyjsonbad_cast) for examples and the size limit on dependency and required group lists.

The wording can change between releases. Use `kind()`, `keyword()`, `path()`, and `position()` for program logic and localization. A `bad_cast` that a [user-defined caster](rules-casters.md#user-defined-casters) constructs keeps its own text in `what()` and gives a generic `message()`.

```cpp
struct Item { int x; };
struct Doc { std::vector<Item> items; };

try
{
    auto doc = yyjson::read<Doc>(R"({"items":[{"x":1},{"x":"a"}]})");
}
catch (const yyjson::bad_cast& e)
{
    e.what();      // "expected an integer, got a string at /items/1/x (line 1, column 24, pos 23); reading int"
    e.message();   // "expected an integer, got a string"
    e.kind();      // yyjson::error_kind::type
    e.path();      // "/items/1/x"
    e.position();  // yyjson::text_position{.line = 1, .column = 24, .pos = 23}
}
```

```cpp
namespace yyjson
{
    struct text_position
    {
        std::size_t line = 0;    // from 1
        std::size_t column = 0;  // from 1, in characters
        std::size_t pos = 0;     // from 0, in bytes
        bool operator==(const text_position&) const = default;
    };

    class bad_cast : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
        const char* what() const noexcept override;
        std::string_view path() const noexcept;
        std::optional<text_position> position() const noexcept;
        error_kind kind() const noexcept;
        std::string message() const;
        std::string_view keyword() const noexcept;
    };
}
```

*   `path()` is a [JSON Pointer](https://www.rfc-editor.org/rfc/rfc6901) from the value that `cast`, `read<T>`, `read_into` or `merge_into` was called on: an index for an element of an array, a key for a member of an object, with `~` written as `~0` and `/` as `~1`. It is empty for that value itself. A key that an object has more than once is named by the same path for each of its members, while the position tells which one failed.
*   `position()` is where the value starts in the text: the line and the column, counted as `yyjson_locate_pos` counts them, with a character for each UTF-8 sequence and without the byte order mark, and the offset `pos` in bytes from the start of the string. A document cast by `cast` has no text and gives no position, nor does a text read with `ReadFlag::AllowExtWhitespace` or `ReadFlag::Json5`, whose whitespace could not be told from a value, or one with a comment or a single-quoted string before the value.
*   In `what()`, the control characters of a key are written as `\u0000` to `\u001f`, since a C string ends at a null character. The path of each alternative in the note of a variant uses the same form. `path()` holds the key as it is.
*   A `bad_cast` that a [user-defined caster](rules-casters.md#user-defined-casters) throws gets the path of the value given to the caster, and that of the values its `from_json` casts in turn.
*   The `bad_cast` of the [recursion limit](rules-recursive.md#recursive-types) has no path, which would be as long as the values are deep, and no position. Neither has a `bad_cast` thrown while writing.

## Compile errors

A type converts in a direction only if each of its fields and elements does; the [types that do not convert](conversions.md#types-that-do-not-convert) list the common exceptions. Three concepts tell whether a type converts, for a `static_assert` or to constrain a template of your own:

*   `yyjson::readable<T>`: `yyjson::read<T>` can read `T`.
*   `yyjson::writable<T>`: `yyjson::write` can write `T`.
*   `yyjson::castable<Json, T>`: `yyjson::cast<T>` can read `T` from a JSON value of type `Json`.

```cpp
struct Event
{
    std::string name;
    std::chrono::seconds duration;
};

static_assert(yyjson::readable<Event>);
static_assert(!yyjson::writable<Event>);  // a duration is not written
```

Calling `yyjson::write`, `yyjson::read<T>`, `yyjson::read_into` or `yyjson::merge_into` with a type that cannot be converted in that direction calls a deleted overload. Its template argument `cannot_be_written` or `cannot_be_read` names the path from `T` to the first field or element that cannot be converted, with these types of the namespace `yyjson::diagnostic`:

| Type | Meaning |
| --- | --- |
| `field<Struct, name<N>{"member"}, Cause>` | the field `member` of `Struct`, named as declared rather than by its JSON key, cannot be converted, because of `Cause` |
| `element<Container, Cause>` | the elements, the values of a map, the alternatives of a variant or the value of an optional or a pointer in `Container` cannot be converted, because of `Cause` |
| `caster_result<T, Cause>` | the value that the caster of `T` returns cannot be written, because of `Cause`. It is named only when `yyjson::write` calls the caster of `T`, and the value holds a type that holds itself through a class derived from a container. It is not named when a caster of the user converts a part of the value, or when a part of the value converts to a string and holds such a type. See [Recursion through a derived container](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container) |
| `not_writable<T>`, `not_readable<T>` | `T` itself cannot be converted, and none of its fields or elements is the reason |

For example, writing the following `P` gives this error with GCC, which shows that the field `d` of the elements of the field `items` is a `std::chrono::seconds`:

```cpp
struct Inner
{
    int x;
    std::chrono::seconds d;
};
struct P
{
    int a;
    std::vector<Inner> items;
};

auto json = yyjson::write(P{});
```

```text
error: use of deleted function 'yyjson::json_string yyjson::write(const T&, WriteFlag) [with T = P; cannot_be_written = diagnostic::field<P, diagnostic::name<5>{"items"}, diagnostic::element<std::vector<Inner>, diagnostic::field<Inner, diagnostic::name<1>{"d"}, diagnostic::not_writable<std::chrono::duration<long int> > > > >]'
```

Clang names the same type in its note on the deleted candidate. In C++26 mode, a compiler with deleted-function message support also explains what `cannot_be_written` names. The DOM API, such as `yyjson::value(t)` and `yyjson::cast<T>`, rejects such a type with an error of its `requires` clause, which does not name the field. Check the type with `yyjson::write` or `yyjson::read<T>` to find the field.

The fields of a [recursive type](rules-recursive.md#recursive-types) are checked as well, through every type that it reaches: `yyjson::readable` and `yyjson::writable` are false for a recursive type with a field that cannot be converted, and `yyjson::read<T>` and `yyjson::write` name that field as above. `yyjson::castable<Json, T>` and the DOM API check one level of a recursive type only, so for such a type their compile error comes from inside the library, at the field that cannot be converted.
