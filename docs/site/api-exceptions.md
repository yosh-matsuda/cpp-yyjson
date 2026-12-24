# Exceptions

All three cpp-yyjson exceptions derive from `std::runtime_error`. Catch the specific exception to distinguish [syntax errors from conversion failures](validation-and-errors.md#distinguish-syntax-errors-from-type-errors).

| Exception | Failure | Diagnostic |
| --- | --- | --- |
| [`read_error`](#yyjsonread_error) | Parsing or parser allocation | `code()`, `what()` |
| [`bad_cast`](#yyjsonbad_cast) | Conversion or validation | `kind()`, `path()`, `position()`, `keyword()`, `message()`, `what()` |
| [`write_error`](#yyjsonwrite_error) | Serialization or insufficient output space | `code()`, `what()` |

The following `std::logic_error` exceptions indicate invalid arguments or operations:

*   `std::invalid_argument`: `yyjson::read` gets a `len` or a `ReadInsitu` flag that the string does not agree with ([`yyjson::read`](api-dom-functions.md#yyjsonread)). `read<T>`, `read_into` and `merge_into` get `ReadInsitu`. A write or `yyjson::validate` finds a [tag or key conflict](api-functions.md#yyjsonvalidate-yyjsonwith_validation). A `yyjson::indirect` that holds no value after a move is written or checked with `yyjson::validate`.
*   `std::out_of_range`: on a read-only object, `operator[]` throws for a missing key. In contrast, `find` returns `end()`. On a [caster view](api-casters.md#yyjsonjson_view), subscripting also throws for a missing key or an out-of-range index. On a [non-const mutable object](api-mutable.md#object-operations), `operator[]` inserts a missing key. DOM arrays do not check indices.
*   `std::logic_error`: a callback appends to an outer [emitter](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter) while writing a nested value, or a [schema collection](api-schema.md#yyjsonschema_collection) lookup requests a type not registered in that direction.

The library also throws these standard exceptions:

*   `std::format_error`: `std::vformat` gets a format specification that the JSON classes do not accept ([`std::format` support](api-references.md#stdformat-support)). With `std::format`, such a specification is a compile error.
*   `std::bad_alloc`: the memory runs out in a case that `yyjson::read_error` and `yyjson::write_error` do not cover, for example while a value is converted.

## `yyjson::read_error`

The parser rejected the input or could not allocate memory.

```cpp
std::uint32_t code() const noexcept;
```

`what()` gives the reason and position of the error. `code()` returns the error code as a `std::uint32_t`. Check for `yyjson::ReadErrorCode::MemoryAllocation` to distinguish an allocation failure from malformed input without parsing the message. A `read_error` constructed from a message alone returns `yyjson::ReadErrorCode::Success`.

```cpp
try
{
    auto doc = yyjson::read("[1,");
}
catch (const yyjson::read_error& e)
{
    std::cout << e.what() << std::endl;
    // Read JSON error: unexpected end of data at line 1, column 4, pos 3
}
```

With an external yyjson older than 0.10.0, the position is given as `at pos 3` only.

## `yyjson::write_error`

Serialization can fail because of the value or the available space:

*   A non-finite number with the default [write flags](api-options.md#yyjsonwriteflag).
*   An empty `std::optional` before a later element in an [`as_array` struct](api-annotations.md#yyjsonas_array-yyjsonextra_items).
*   An unnamed enumerator when the [enum format](api-annotations.md#yyjsonenum_format-yyjsonenumerator) requires a name. `code()` returns `yyjson::WriteErrorCode::InvalidValueType`. `validate`, `value(t)` and `object(t)` can report the same error.
*   An exhausted allocator or an undersized [output buffer](api-dom.md#writing-into-a-buffer).

```cpp
std::uint32_t code() const noexcept;
```

`code()` returns the error code as a `std::uint32_t`. A `write_error` that is constructed from a message alone returns `yyjson::WriteErrorCode::Success`.

## `yyjson::bad_cast`

`cast`, conversion operators and typed reads throw `bad_cast` if the JSON value cannot be converted to the requested C++ type. Two other operations can also throw it:

*   [`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) finds a constraint violation. Checks on the C++ value have no input position.
*   The constructor of an array class or an object class gets a JSON value of another kind. Then `what()` is like `expected an array, got a number`, and it has no note.

```cpp
class bad_cast : public std::runtime_error
{
public:
    const char* what() const noexcept override;
    std::string_view path() const noexcept;
    std::optional<text_position> position() const noexcept;
    error_kind kind() const noexcept;
    std::string message() const;
    std::string_view keyword() const noexcept;
};

enum class error_kind : std::uint8_t
{
    type, out_of_range, size, unknown_key, missing_key, duplicate, null, unknown_enum, tag,
    no_alternative, ambiguous_alternative, keyword, recursion_limit, other
};

struct text_position
{
    std::size_t line = 0;
    std::size_t column = 0;
    std::size_t pos = 0;

    bool operator==(const text_position&) const = default;
};
```

*   `message()` describes the failure in the words of JSON. Its wording can change between releases. It contains no C++ type, path, position, or text taken from the input. The table below gives examples. For a `bad_cast` that a caster constructs with its own text, `message()` gives a generic message. The two read-back failures of `yyjson::validate` in the row `other` give the same message.

    A declaration can supply a renamed field's JSON name, a literal required key, a key in a required group, or a numeric bound. The message uses the declaration even when the input contains the same spelling. A key that `extra_keys` captures or `pattern_properties` matches at run time is input. The message does not quote it.

    The message quotes declared key names as JSON strings and preserves UTF-8. For a struct's `one_of` or `any_of`, the message lists the groups only when each subschema requires keys and checks nothing else. For a struct's own `dependent_required`, it names the trigger and lists every key that the failed rule requires. Some keys in that list can be present. At other positions, `dependent_required` gives a generic message.

    If a group list or dependency exceeds 256 bytes after escaping, the message omits its names. The count includes quotes, brackets, and separators. For `dependent_required`, count the quoted trigger, a comma and space, and the bracketed list.
*   `what()` usually starts with the message. For `out_of_range`, it gives the conversion error and the input number, as in `the number is greater than the maximum 255, got 3000`. If a declared bound is tighter on that side, `message()` gives the declared bound instead. The path follows after ` at `, and the position follows in parentheses. A note for the developer follows after `; `. The note names the C++ type, such as `reading int` or `reading the key "age" of User`. `what()` leaves out each part that is not known. A `bad_cast` that a caster constructs keeps its own text in place of the message.

    ```text
    expected an integer, got a string at /items/1/x (line 1, column 24, pos 23); reading int
    ```

*   `path()` returns the JSON Pointer (RFC 6901) to the value, from the value that the cast started at, such as `/users/3/name`. The path and position identify the reported failure. Another failure can occur earlier in the text.
*   When `read<T>`, `read_into` or `merge_into` can locate the failing value in the text, `position()` gives its location. This includes failures within a member or element that a `json_view` caster selects. `line` and `column` start at 1, and `pos` counts bytes from 0. A DOM cast gives no text position.
*   `kind()` returns the category of the failure. A program can select its response by the category, and need not parse `what()`.
*   `keyword()` returns the JSON Schema keyword that the value does not satisfy, such as `maxLength`. It is empty when `kind()` is not `error_kind::keyword`.

| `kind()` | The failure | Example `message()` |
| --- | --- | --- |
| `type` | The JSON value is of a kind that the C++ type does not read, such as a string for an `int`, or a number that is not an integer for an `int`. | `expected an integer, got a string`. The accepted kinds come from the C++ type. |
| `out_of_range` | The number does not fit in the C++ type. A tighter declared bound supplies the limit in `message()`. | `the number is greater than the maximum 4294967294` |
| `size` | The array has another number of elements than a `std::array`, a C array, a `std::tuple` or a `std::pair`, or more elements than a range of fixed capacity holds. A struct with `yyjson::as_array` holds at most its other fields and the capacity of such a range in its field of `yyjson::extra_items`. The object has another number of members than a `std::array`, a C array or a `std::tuple` of key-value pairs, or more members than a range of fixed capacity holds. | `expected an array of 2 elements`, or `of at most 2 elements` for a range of fixed capacity. `expected an object of 2 members`, or `of at most 2 members`, for an object. |
| `unknown_key` | The object has a key that the struct does not take, under `yyjson::reject_unknown_keys` or in a [closed struct](validation.md#closed-structs). A map field with [`decimal_keys` or `key_caster`](api-annotations.md#map-keys) cannot convert a key. In a struct with `yyjson::as_array`, the array has an element after the fields. | `the object has a key that is not allowed`, or `the array has an element that is not allowed` |
| `missing_key` | The object does not have a key that the struct requires: the key of a field with [`yyjson::required`](api-annotations.md#yyjsonrequired) in every read, or the key of a field without a default under `yyjson::reject_missing_keys` or `yyjson::strict`. In a struct with `yyjson::as_array`, the array has no element for a required field. | `the required key "expression" is missing`, or `a required element is missing` |
| `duplicate` | The object has a key two times, or a set reads an element two times, under `yyjson::reject_duplicates` or `yyjson::strict`. In every read, two keys of a map field with [`decimal_keys` or `key_caster`](api-annotations.md#map-keys) convert to the same key. [Validation](rules-checks.md#duplicate-output-keys) finds that the output would repeat a key. | `the object has a duplicate key`, or `the array has a duplicate element` |
| `null` | The value is null for a `std::optional` field, which reads null as a missing key, under `yyjson::reject_null_as_missing` or `yyjson::strict`. The value is null at an element of a `std::optional` field of a struct with `yyjson::as_array`, in every read. `merge_into` under `yyjson::reject_missing_keys` gets null for a key that the struct requires. A null for a type that does not read null, such as `int`, gives `type`. | `the value must not be null` |
| `unknown_enum` | The string names no enumerator. A number for an enumeration that reads only names gives `type`. | `the value is not one of the allowed values` |
| `tag` | The tag of a tagged variant is not there or is not a string, or it names no alternative that the read can make. | `the tag "type" names no alternative`, `the tag "type" is not a string`, `the object has no tag "type"` or `the object has no value for the tag "type"`. `"type"` is the key of the tag, which the type gives. |
| `no_alternative` | No alternative of a `std::variant`, a `yyjson::any_of_variant` or a `yyjson::one_of_variant` reads the value. | `no alternative accepts the value` |
| `ambiguous_alternative` | Two or more alternatives of a `yyjson::one_of_variant` read the value. | `the value matches more than one alternative` |
| `keyword` | The value does not satisfy a [constraint](rules-constraints.md#constraints). `keyword()` tells which. | `the string is longer than the maximum length 8` or `the object has "card" but does not have all required keys ["address", "postal"]` |
| `recursion_limit` | The value is nested deeper than the [recursion limit](rules-recursive.md#recursive-types). | `the value is nested too deeply` |
| `other` | A caster constructed the `bad_cast` with its own text. Or `yyjson::validate` found a value that the read of the written JSON does not give back: an empty `std::optional` field that a read fills with its default, or a key of a map field that a read puts into another field or into no field. | `the value is not valid` |

`keyword()` gives the name of the keyword in JSON Schema 2020-12, as the [table of keywords](rules-keywords.md#json-schema-keywords) relates them to the constraints. Two constraints are not keywords of JSON Schema: `yyjson::satisfies` gives `satisfies`, and `yyjson::matches<T>` gives `matches`. When a value does not satisfy a combinator, such as `yyjson::not_`, `yyjson::any_of` or `yyjson::one_of`, `keyword()` names the combinator, not a constraint in it. When a value does not satisfy `yyjson::if_then_else`, `keyword()` is `then` or `else`, as the condition selects. When a combinator holds another combinator, the outer one gives the name. `yyjson::required` in a combinator or in a condition gives `required`. The keys that `yyjson::dependent_required` requires give `dependentRequired`.

See [Conversion errors](rules-errors.md#conversion-errors) for examples.
