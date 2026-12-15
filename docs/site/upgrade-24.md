# Upgrade from 2.3 to 2.4 { #upgrading-from-23-to-24 }

Check tests that compare [diagnostic text](#conversion-error-messages) or expect [one error before another](#inputs-with-multiple-conversion-errors). If your code relies on `noexcept`, review the changes to [reader strings](#copying-a-string-from-a-temporary-reader-value) and [writer DOM values](#linking-writer-dom-values). For custom ranges, read the [2.4.1 follow-up](upgrade-241.md) as well.

## Conversion error messages

`bad_cast::message()` can now name a missing key, list required key groups or give an integer bound. For a struct's own `dependent_required`, it can name the trigger and list the keys that the failed rule requires. `what()` starts with the new message for each of these failures.

| Failure | 2.3 example | 2.4 example |
| --- | --- | --- |
| Missing object key | `a required key is missing` | `the required key "expression" is missing` |
| No group matches | `the value satisfies none of the subschemas of oneOf` | `the object has all the keys of none of ["sparse"], ["dense"]` |
| Multiple groups match | `the value satisfies more than one subschema of oneOf` | `the object has all the keys of more than one of ["sparse"], ["dense"]` |
| A dependency fails | `the object does not have all the keys that dependentRequired requires` | `the object has "card" but does not have all required keys ["address", "postal"]` |
| Integer below its bound | `the number is out of range` | `the number is less than the minimum 0` |
| Integer above its bound | `the number is out of range` | `the number is greater than the maximum 4294967295` |

Use `kind()` and `keyword()` for program logic and localization. To test the location, compare `path()` and `position()` instead of the full text. See [Conversion errors](rules-errors.md#conversion-errors) for the message contract.

On a direct text read, a failed `json_view` cast now reports the path of the failing value within the selected member or element. When the read can locate that value in the text, `position()` identifies it. For example, with the default flags, casting `id` in `{"id":"x"}` to `int` gives `/id` at byte 6. A DOM cast gives the path but no text position.

## Inputs with multiple conversion errors

In 2.4.0, `read<T>` and `read_into` use a document for structs that contain a user-defined range or a read-only array sink. The document cast checks object keys and property counts before converting fields. It can report a duplicate, unknown or missing key, or a property count violation, before an earlier field conversion error.

For example, suppose `r` is a user-defined range of `int` and `n` is an `int`. With `reject_duplicates`, all three versions reject `{"r":[true],"n":1,"n":1}`. Versions 2.3 and 2.4.1 report `type` at `/r/0` (byte 6). Version 2.4.0 reports `duplicate` at `/n` (byte 22).

To test both diagnostics reliably, use two inputs: `{"r":[true],"n":1}` for the type error and `{"r":[1],"n":1,"n":1}` for the duplicate.

## String copies from temporary reader values { #copying-a-string-from-a-temporary-reader-value }

For a JSON string, `yyjson::reader::value::as_string() &&` copies the text into an owning string. If the copy runs out of memory, the caller now receives `std::bad_alloc`. The lvalue overload still returns a view and remains `noexcept`.

For the rvalue overload, `noexcept(std::move(v).as_string())` now gives `false`. If you store a pointer to this overload, remove `noexcept` from the member pointer type.

## Writer DOM operations that can throw { #linking-writer-dom-values }

Review `noexcept` wrappers around the following operations. When a writer array or object retains a value from another document, an allocation can throw `std::bad_alloc`.

*   **Insertion:** `emplace_back`, `emplace_back_no_iter`, `emplace_front`, indexed `emplace`, object `emplace` and `emplace_no_iter`, and `try_emplace` on a miss. This also applies to initializer lists, with or without `copy_string`.
*   **Move assignment:** `yyjson::value`, `yyjson::array`, `yyjson::object` and their mutable references. Their same-type move constructors remain `noexcept`.
*   **Conversions to owning writer values:** for example, converting a reader value or writer reference to an owner, or a writer array or object to `yyjson::value`. On an owning writer value, `as_array() &&` and `as_object() &&` can throw. Borrowing accessors remain `noexcept`.

## Array delivery and read-only sinks

In 2.4.0, the reader uses a document for user-defined ranges from the start. This avoids repeating `push_back` calls when a direct read switches to a DOM cast. Separate variant trials or explicit casts can still deliver the same input again. [Version 2.4.1 restores direct reads for ordinary ranges](upgrade-241.md).

Existing ranges need no adapter. To read a JSON array into a non-range type, specialize `yyjson::array_sink<T>` with `value_type` and a static `append` function. See [Read-only array sinks](conversions.md#read-only-array-sinks).

## Compiler and standard library changes

When a C++26 standard library gives `std::optional` iterators, cpp-yyjson still uses the optional conversion. Writer arrays and objects no longer accept an optional as a range for construction or assignment.

A compiler that supports messages on deleted functions shows the library's deletion reason only in C++26 mode. With GCC and UBSan, required-key annotations can now use long keys from named static arrays in constant expressions.

**Next:** [Upgrade from 2.4.0 to 2.4.1](upgrade-241.md)
