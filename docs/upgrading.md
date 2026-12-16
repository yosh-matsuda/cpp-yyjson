[Documentation](README.md) › Upgrading

# Upgrading from 2.6 to 2.7

**Regenerate headers with `cpp-yyjson-codegen` 2.7.0.** The 2.6.0 Release CLI could omit `patternProperties` constraints without a warning. A library update cannot restore missing fields or annotations in existing headers. Run the CLI again with the original schema and options for each model you use. Then rebuild the programs that include those headers. See the [commands and example](site/upgrading.md#regenerate-headers).

**Rebuild all consumers with the same backend.** The bundled C API now uses `yyjson_simd.h`, `src/yyjson_simd.c` and the `yyjson_simd_` prefix. Remove the old bundled `yyjson.h` from your include path. Keep any upstream installation. The C++ namespace is still `yyjson`. For portable allocator types, use `yyjson::allocator` and `yyjson::allocator_like`. See the [C API migration table](site/api-build.md#backend-migration).

# Upgrading from 2.5 to 2.6

**Some schemas that generated a header in 2.5 now exceed the 100-level nesting limit.** If generation stops with `schema nesting exceeds 100 levels`, check the deepest use of each shared definition.

The CLI now counts string alternatives and `properties` inside required groups at each use of a shared draft-07 struct. For both draft-07 and 2020-12, the depth check also counts schemas that the CLI checks but omits under `patternProperties` or `additionalProperties`. In 2.5, a shallow first use could hide a later use that exceeded 100 levels.

If an alternative combines string constants with `null`, the enclosing union of distinct JSON types can now have a string default. The read model normally uses the default for a missing optional field. The write model preserves the absence of that field.

The CLI can now combine [closed objects in `allOf`](json-schema.md#object-products-in-json-schema). Each closed object must list every property in the result. Use `{}` or `true` to list a property that another operand defines.

In a caster, use [checked container views](conversions.md#reading-a-json-value-in-a-caster) to require an object or an array. The existing `as_object()` and `as_array()` still return `std::nullopt` for a different JSON kind.

For some root structs, `read<T>` and `read_into` can now [build a document for one field](reference.md#direct-reads-and-the-fallback-to-a-document) instead of the whole input. `merge_into` does not use this optimization. The reader can also report some [numeric `items` violations](validation.md#the-cost-of-constraints) without a document.

# Upgrading from 2.4 to 2.5

When a number exceeds the range of its C++ type, `bad_cast::message()` now reports a tighter declared bound on that side. For example, a `std::uint32_t` field with `maximum(4294967294u)` reports `the number is greater than the maximum 4294967294` for `4294967296`.

Only the message changes. `kind()` remains `out_of_range`, and `keyword()` remains empty. `what()`, `path()` and `position()` keep their previous behavior.

For JSON Schema 2020-12 and draft-07, the CLI now keeps `oneOf` and `anyOf` for [supported string alternatives](json-schema.md#alternatives-on-one-string). Generated headers and regenerated schemas can now contain the operator instead of an `enum`. Each occurrence counts separately. For example, `oneOf` with `"red"`, `"red"` and `"blue"` as constants now generates code that rejects `"red"` and accepts `"blue"`.

**Some schemas that worked in 2.4 now stop generation for both models.** The CLI accepts at most 16 branches in this form and 256 UTF-8 bytes of literal and pattern text per branch. Each branch adds one level toward the nesting limit of 100. These limits apply even when every branch contains only a string `const`. OpenAPI input keeps its previous behavior.

If you only need a list of distinct string values, use an explicit `enum` in the input schema. For example, replace `{"oneOf":[{"const":"red"},{"const":"blue"}]}` with `{"type":"string","enum":["red","blue"]}`. Do not make this substitution for a `oneOf` with duplicate constants or for branches with other constraints. It can change which values the schema accepts.

# Upgrading from 2.4.0 to 2.4.1

The reader again reads ordinary ranges directly, including Boost containers and classes derived from standard containers. A field of such a type no longer makes the reader build a document for the whole input.

If `push_back` has effects outside the range, a fallback to a document can repeat those effects. This can happen even when the read succeeds. To prevent repeated delivery during fallback, specialize [`yyjson::array_sink<T>`](conversions.md#read-only-array-sinks) and put the operation in `append`.

Registration makes `T` read-only. A readable `one_of_variant` cannot contain a registered sink in an alternative. An `extra_items` tail still uses `clear` and `push_back`, not `append`.

# Upgrading from 2.3 to 2.4

## Conversion error messages

**What changed.** `bad_cast::message()` can now name a missing key, list required key groups, or give an integer bound. For a struct's own `dependent_required`, it can name the trigger and list the keys that the failed rule requires. `what()` starts with the new message for each of these failures.

| Failure | 2.3 example | 2.4 example |
| --- | --- | --- |
| Missing object key | `a required key is missing` | `the required key "expression" is missing` |
| No group matches | `the value satisfies none of the subschemas of oneOf` | `the object has all the keys of none of ["sparse"], ["dense"]` |
| Multiple groups match | `the value satisfies more than one subschema of oneOf` | `the object has all the keys of more than one of ["sparse"], ["dense"]` |
| A dependency fails | `the object does not have all the keys that dependentRequired requires` | `the object has "card" but does not have all required keys ["address", "postal"]` |
| Integer below its bound | `the number is out of range` | `the number is less than the minimum 0` |
| Integer above its bound | `the number is out of range` | `the number is greater than the maximum 4294967295` |

**Who is affected.** Tests that compare `message()` or `what()` with exact text can fail after this update.

**What to do.** Use `kind()` and `keyword()` for program logic and localization. Use `path()` and `position()` for the location. See [Conversion errors](validation.md#conversion-errors) for the message contract.

On a direct text read, a failed `json_view` cast now reports the path of the failing value within the selected member or element. When the read can locate that value in the text, `position()` identifies it. For example, with the default flags, casting `id` in `{"id":"x"}` to `int` gives `/id` at byte 6. A DOM cast gives the path but no text position.

## Inputs with multiple conversion errors

In 2.4.0, `read<T>` and `read_into` use a document for structs that contain a user-defined range or a read-only array sink. The document cast checks object keys and property counts before converting fields. It can report a duplicate, unknown or missing key, or a property count violation, before an earlier field conversion error.

For example, suppose `r` is a user-defined range of `int` and `n` is an `int`. With `reject_duplicates`, both versions reject `{"r":[true],"n":1,"n":1}`. Versions 2.3 and 2.4.1 report `type` at `/r/0` (byte 6). Version 2.4.0 reports `duplicate` at `/n` (byte 22). To test a specific diagnostic, use an input with only that violation.

## Copying a string from a temporary reader value

For a JSON string, `yyjson::reader::value::as_string() &&` copies the text into an owning string. If the copy runs out of memory, the caller now receives `std::bad_alloc`. The lvalue overload still returns a view and remains `noexcept`.

For the rvalue overload, `noexcept(std::move(v).as_string())` now gives `false`. If you store a pointer to this overload, remove `noexcept` from the member pointer type.

## Linking writer DOM values

When a writer array or object retains a value from another document, the allocation can throw `std::bad_alloc`. This affects `emplace_back`, `emplace_back_no_iter`, `emplace_front`, indexed `emplace`, object `emplace` and `emplace_no_iter`, and `try_emplace` on a miss. It also applies to initializer lists, with or without `copy_string`.

Move assignment of `yyjson::value`, `yyjson::array`, `yyjson::object`, or their mutable references can throw for the same reason. Their same-type move constructors remain `noexcept`.

DOM conversions that construct an owning writer value can also throw `std::bad_alloc`. Examples include converting a reader value or writer reference to an owner and converting a writer array or object to `yyjson::value`. On an owning writer value, `as_array() &&` and `as_object() &&` can throw. Borrowing accessors remain `noexcept`.

## Array delivery and read-only sinks

In 2.4.0, the reader avoids repeated calls to `push_back` through a DOM fallback. Those calls can still have external effects. Separate variant trials or explicit casts can deliver the same input again.

Existing ranges need no adapter. To read a JSON array into a non-range type, specialize `yyjson::array_sink<T>` with `value_type` and a static `append` function. See [Read-only array sinks](conversions.md#read-only-array-sinks).

## Compiler and standard library changes

When a C++26 standard library gives `std::optional` iterators, cpp-yyjson still uses the optional conversion. Writer arrays and objects no longer accept an optional as a range for construction or assignment.

Only in C++26 mode can a compiler with deleted-function message support show the library's deletion reason. With GCC and UBSan, required-key annotations can now use long keys from named static arrays in constant expressions.

# Upgrading from 2.2 to 2.3

Version 2.3 adds a [C++ code generator](../tools/codegen) for JSON Schema and OpenAPI. It also checks more conversions in `yyjson::readable` and `yyjson::writable`. This section lists changes that can affect a program that compiled with 2.2.

## Fixed-capacity ranges

**What changed.** A bounded range must have a static `capacity()` function. It gets the limit from `T::static_capacity` or a constant expression `T::capacity()`. A `boost::container::small_vector` can now grow past its inline capacity. A `boost::container::static_vector` still has a fixed limit.

An oversized array reports `expected an array of at most N elements`. An oversized object reports `expected an object of at most N members`. For a positional struct with bounded `extra_items`, `N` includes the preceding positions. The error names the struct. The reader counts JSON elements or members, including duplicate names. A wrong member count takes precedence over a member conversion error for fixed-size ranges of pairs.

**Who is affected.** Generated schemas now include `maxItems` or `maxProperties` for bounded ranges. A stricter explicit maximum still applies.

**What to do.** Update stored schemas and tests that compare error messages. To limit a growing container, declare an explicit constraint. See [Values that do not convert](conversions.md#values-that-do-not-convert).

## Reading positional structs inside ranges

**What changed.** The reader can now read `yyjson::as_array` elements without a document. Array constraints count input elements even when a trailing range discards values. A field constraint and the constraints of its caster type both apply.

**Who is affected.** A positional struct with a trailing range can now reject an array that exceeds its declared `max_items`. A caster field can now reject input that violates its type constraints.

**What to do.** Include discarded elements in test inputs. Check inputs against both field and type constraints. See [Validation](validation.md).

## Maps with a `final` caster for the key

**What changed.** A map can change from `{"a":1}` to `[["a",1]]` even when the key caster writes a string. For a numeric key, 2.2 could write invalid JSON such as `{42:7}`. Version 2.3 writes `[[42,7]]`. The reader now expects the array and calls `from_json` for each key. Version 2.2 constructed the key from the member name. Both schema directions now describe an array of pairs.

**Who is affected.** A program whose map uses a string-convertible key class with a `final` user-defined caster. Maps with `std::string` or `std::string_view` keys keep their object form.

**What to do.** Convert saved objects to arrays of pairs before reading them with 2.3. If 2.2 wrote invalid JSON, regenerate it from the original data. If an external format requires an object, translate the map to a map with `std::string` keys. See [Conversions that may surprise](conversions.md#conversions-that-may-surprise).

## Trailing sentinels in positional arrays

**What changed.** In an `as_array` struct, the writer now omits trailing fields equal to a declared sentinel, even with `emit_defaults`. For example, a sentinel of `-1` can change `[1,-1]` to `[1]`. Before a later element, the writer keeps the sentinel at its index. The write schema can give a smaller `minItems`.

**Who is affected.** A program that uses an invalid default to represent a missing position. A write-only struct without a default constructor can also stop compiling with `as_array` and `default_`.

**What to do.** Let readers accept the shorter array. If the format requires a position, use a value that satisfies its constraints. For a write-only struct without a default constructor, use `default_from<f>`. See [A struct as a JSON array](conversions.md#a-struct-as-a-json-array).

## Order of `should_omit` calls in positional arrays

**What changed.** The writer now checks the omittable suffix from the last position toward the first. For two omittable fields `a` and `b`, 2.2 called `should_omit` on `a` first. Version 2.3 calls it on `b` first.

**Who is affected.** A positional array whose field casters share state or record the order of `should_omit` calls.

**What to do.** Make each omission decision depend only on the field value. See [A struct as a JSON array](conversions.md#a-struct-as-a-json-array).

## Validation of omitted positions

**What changed.** Validation skips the constraint on a trailing sentinel that the writer omits. It rejects a missing required position. It also rejects an empty optional whose omitted position would read back with a nonempty default. These checks affect `validate` and `write` with `with_validation`.

**Who is affected.** A program that validates positional arrays with sentinels, a caster that omits a required field, or a default for an optional field.

**What to do.** Supply each required element. If omission gives a nonempty default on read, store that default or change the default. See [Checking a value before writing](validation.md#checking-a-value-before-writing).

## Numbers that compare equal after writing

**What changed.** The `unique_items` check can now reject distinct C++ numbers that write the same JSON numeric value. For example, the integer `1000000000000000100` and the `double` `1000000000000000128.0` write as `1000000000000000100` and `1000000000000000100.0`. A declared default containing this duplicate can disappear from both schemas. An object writer can omit that field even with `emit_defaults`.

**Who is affected.** A program that validates mixed integer and floating-point elements, including DOM values and fields of an `as_array` struct.

**What to do.** For large exact integers, keep the elements as integers. Test defaults and constructed arrays with `yyjson::validate`. See [Constraints of elements](validation.md#constraints-of-elements).

## Borrowed strings in derived ranges and annotated maps

**What changed.** `read<Views>` no longer compiles for `struct Views : std::vector<std::string_view> {};`. Version 2.2 could return views into storage that the read released. The check also inspects keys and values in `extra_keys` and `pattern_properties` maps that reflection fills. It affects `readable`, `read<T>`, `read_into` and `merge_into`. Even when `readable<T>` is true, some text reads can return keys or values that point into the released document. A JSON string that stays alive does not keep that document alive. See [Limits of the ownership check](reference.md#limits-of-the-ownership-check).

**Who is affected.** A program that keeps `std::string_view` or `const char*` in one of these results. The library cannot inspect all storage inside a custom range.

**What to do.** Store `std::string`, or cast from a `yyjson::reader::value` that outlives every view. If a custom range owns its elements, copy each string on insertion. See [`yyjson::read<T>`](reference.md#yyjsonreadt).

## Views inside a caster

**What changed.** A translator that copies escaped strings from an annotated map can now receive `A,B` where 2.2 gave it `B,B`. A caster that reads `[1,2]` through a vector of `json_view` can now see both elements. A DOM cast to a vector or map of views can now succeed where 2.2 threw `bad_cast`.

**Who is affected.** A caster that examines more than one view or borrows strings from `extra_keys` or `pattern_properties` while it builds an owning result.

**What to do.** Use the views during the caster call. Copy data that the result must keep. See [Reading a JSON value in a caster](conversions.md#reading-a-json-value-in-a-caster).

## Constraints inside derived ranges

**What changed.** Overlapping `pattern_properties` can now reject an element that lacks a required member. An object-valued `const_` can reject extra members that the C++ element discards. `merge_into` can reject a patch because the merged element satisfies two branches of `one_of`. It can also reject a retained element when the patch changes only a sibling field. Each failure throws `yyjson::bad_cast`.

**Who is affected.** A program that reads constrained elements through a derived range or merges a patch into a derived map.

**What to do.** Check the input against every matching pattern. Compare a constant with the full JSON value. For a merge, check retained fields together with the patch. See [Keys that a pattern matches](validation.md#keys-that-a-pattern-matches) and [Conditions between fields](validation.md#conditions-between-fields).

## Alternative selection in ranges and annotated maps

**What changed.** `one_of_variant` counts matches with its own policies. It now applies the caller's policies to the selected alternative inside more containers. For a derived vector of `variant<set<int>, vector<int>>`, `[[1,1]]` can now select the inner set at index 0. Version 2.2 selected the vector at index 1.

**Who is affected.** A program whose `one_of_variant` alternative contains another variant inside a class range, an `extra_keys` map or a `pattern_properties` map.

**What to do.** Check which inner alternative your code consumes. If the choice must not depend on read policies, give the alternatives distinct JSON forms. See [Exactly one alternative](conversions.md#exactly-one-alternative).

## Alternative selection when reading text

**What changed.** A text read can now select an earlier alternative after encountering a repeated adjacent-tagged field or a `null` optional. An in-place caster can now read an alternative that 2.2 rejected. Version 2.2 could also crash while checking a variant field that read `null` through a pointer caster or used an adjacent tag. For `one_of_variant`, the read can now throw `bad_cast` because two alternatives match or because none matches. A pattern that also matches a named field can reveal a second match. Even with `reject_duplicates`, a missing field can disqualify an alternative during counting.

*   For `{"s":null}`, a struct can retain the default in an `indirect` field containing an optional set. If a map also accepts the object, `one_of_variant` now rejects the ambiguity. Version 2.2 could select the map.
*   A constrained field containing a sequence of pairs can accept an array of pairs. A range with a string constructor can accept a JSON string. In both cases, a text read can now select that alternative where 2.2 selected a later one.
*   If an array exceeds the fixed capacity of a range, the reader can try the next alternative. Version 2.2 could call `push_back` and propagate its `std::length_error` instead.
*   With `reject_duplicates`, a map field can now accept distinct member names that its C++ comparator considers equivalent. For example, `"a"` and `"b"` are distinct JSON names even when the comparator checks only their lengths. Version 2.2 could skip the alternative that held the map.

**Who is affected.** A program that reads overlapping alternatives, including constrained arrays, sequences of pairs, and objects with default-initialized fields.

**What to do.** Supply fields that distinguish exactly one alternative. Test the selected index as well as acceptance. See [Untagged variants](conversions.md#untagged-variants) and [Exactly one alternative](conversions.md#exactly-one-alternative).

## Caster calls and exceptions during variant selection

**What changed.** When an untagged alternative can call program code, the text reader uses a document to select the alternative. It can skip a caster or predicate that threw in 2.2. It can also propagate an exception that a 2.2 text read did not raise.

*   In a `one_of_variant` trial, an earlier alternative's field initializer can now throw where 2.2 selected a later match. Conversely, after a match, the reader can skip a later alternative whose initializer threw in 2.2.
*   Two wide structs can require different string constants for the same member. If each struct lists that member once, a read can now skip constructing the other struct after a match. This also applies to a document cast and to `validate`.

**Who is affected.** A program that relies on side effects or exceptions from a caster, predicate, pattern matcher, format checker or field initializer during a variant trial.

**What to do.** Keep side effects out of trial conversions. Act on the selected alternative after the read. See [Direct reads and the fallback to a document](reference.md#direct-reads-and-the-fallback-to-a-document).

## Field values and errors when reading text

**What changed.** A typed text read can now produce the same field value or exception as a document cast where 2.2 gave a different result:

*   An optional field with `default_from<f>` now calls `f()` for each `null` it accepts as missing. With a default of `77`, `{"t":null,"t":5,"t":null}` now gives `77`. Version 2.2 kept `5`.
*   On the first occurrence of an `indirect` field containing an optional set, `null` can preserve its initializer from `T()`. Version 2.2 could keep the previous destination value in `read_into` instead.
*   If a map treats `"z"` and `"a"` as equivalent, `read_into` now replaces the old key `"z"` with `"a"` for `{"a":1}`. Version 2.2 could keep `"z"`. A `merge_into` patch still updates the value under the existing key.
*   For a field of an `as_array` struct, the text reader can now call the in-place `from_json` where 2.2 called the value-returning overload. A caster for an array element can now supply its converted value where 2.2 filled its fields directly.
*   A read into a vector field can now avoid copying a converted element. If the element's copy constructor throws, the read can now succeed where 2.2 propagated the exception.
*   A numeric constraint can now check the original JSON number instead of the caster's representation. A write-only caster that writes `1` as `101` no longer makes input `1` pass `minimum(50)`. A `minimum(2)` condition can now require another field for input `3` even when `from_json` returns `1`.
*   For a constrained fixed-size or bounded range, the reader can now reject the size with `bad_cast` before calling an element caster. Version 2.2 could call the caster first and propagate its exception.

**Who is affected.** A program that reads these fields from text or reuses a destination with `read_into`.

**What to do.** Check the resulting field values, including defaults and reused fields. Test size errors separately from element conversion errors. See [`null` in a `std::optional`](validation.md#null-in-a-stdoptional) and [Values that a caster reads](validation.md#values-that-a-caster-reads).

## Internal tags in closed structs that a caster reads

**What changed.** A caster that casts an internally tagged object to a closed struct can now accept the tag during `read<T>` and `merge_into`. Version 2.2 could throw `bad_cast` at the tag even though a document cast succeeded.

**Who is affected.** A program whose tagged alternative uses a caster to read the object as a struct with `additional_properties(false)`.

**What to do.** Check the payload fields in the caster. A map that reads the whole object still receives the tag as a member. See [Internal tag](conversions.md#internal-tag).

## Closed objects and `final` casters

**What changed.** With both `from_json` and `to_json`, a `final` caster no longer gets allowed property names from reflected fields. Without a `property` declaration, `additional_properties(false)` accepts only an empty object in this case. A read or validated write can now throw `bad_cast` for a name that 2.2 accepted.

**Who is affected.** A program that closes an object and supplies a `final` caster for both directions. With a read-only caster, `additional_properties(false)` still accepts reflected field names without `property` declarations.

**What to do.** Use `additional_properties(false)` with `property` declarations for the names in the JSON object. See [Values that a caster reads](validation.md#values-that-a-caster-reads).

## Read policies on a type that a `final` caster reads

**What changed.** If a `final` caster reads `T`, a read policy in `yyjson::annotations<T>` now causes a compile error. Version 2.2 accepted these annotations. This applies to `reject_unknown_keys`, `reject_missing_keys`, `reject_duplicates`, `reject_null_as_missing` and `strict`.

**Who is affected.** A program that annotates any type a `final` caster reads. The rule also applies to a read-only caster and to a caster that reads an integer.

**What to do.** Remove the policy from `yyjson::annotations<T>`. Pass it to the read call. To apply the policy only to a struct that `from_json` takes, annotate that parameter type instead. See [Read policies](validation.md#read-policies).

## Constraints and schemas for `final` casters

**What changed.** Bounds such as `min_items` now check the caster's JSON input. Version 2.2 could count elements in the converted C++ range instead. A validated write checks the JSON that `to_json` produces and skips fields that it does not write. The read and write schemas now describe the conversion in each direction. A keyword for a JSON kind that the caster neither reads nor writes now causes a compile error.

**Who is affected.** A program whose `final` caster changes the JSON kind, member names or element count. For example, a struct that translates to and from `int` can change from an object schema to an integer schema. Version 2.2 accepted `min_properties(1)` on that struct or on a field of that type. Version 2.3 rejects both.

**What to do.** Remove the keyword or replace it with a constraint for the JSON kind that the caster reads or writes. In `yyjson::annotations<T>`, put a constraint of a number or a string in a combinator, such as `yyjson::all_of(yyjson::minimum(0))`. Regenerate schemas in both directions. See [Values that a caster reads](validation.md#values-that-a-caster-reads) and [Casters in JSON Schema](json-schema.md#casters).

## An unusable `from_json` in a `final` caster

**What changed.** If a `final` caster declares a single `from_json` with an unusable signature, `readable<T>` can now be false. A read that used reflected fields in 2.2 can stop compiling.

**Who is affected.** A program whose caster declares a function such as `static T from_json(int, int)`.

**What to do.** Declare a supported `from_json` overload. If reflection should read the type, remove the unusable function. See [User-defined casters](conversions.md#user-defined-casters).

## Read-only casters for range elements

**What changed.** A text read can now call a range element's `from_json` where 2.2 filled its container directly. For example, a caster can turn `[0,1]` into an empty range where 2.2 kept two elements.

**Who is affected.** A program that reads a constrained container of ranges with read-only casters. The caster need not be `final`.

**What to do.** Check the value that `from_json` returns for each element. See [Values that a caster reads](validation.md#values-that-a-caster-reads).

## `readable` for a mapped value with an unusable caster

**What changed.** `readable<T>` can now return false for a struct whose annotated map has a value type with an unusable `from_json`. Version 2.2 could return true even though the read did not compile.

**Who is affected.** A program that uses `readable` to select an overload for a struct with an `extra_keys` or `pattern_properties` map.

**What to do.** Check the caster of the mapped value. Give it a `from_json` that can construct or fill the value. See [`readable` and `writable`](reference.md#yyjsonreadablet-yyjsonwritablet).

## Writes and queries for recursive containers

**What changed.** A recursive map with unwritable keys can change from `writable<T> == true` to `false`. A caster for the entry of a map with integer keys can change the answer from false to true. A `final` caster with one usable `to_json` can now make a struct with an unwritable recursive field writable.

**Who is affected.** A program that uses `writable` to select an overload for a recursive container or a struct that holds one.

**What to do.** Compile the write as well as the query. Check the output of the selected overload. See [`readable` and `writable`](reference.md#yyjsonreadablet-yyjsonwritablet).

## A `writable` check that selects a write that cannot compile

**What changed.** On GCC, `writable<T>` can change from false to true even though `yyjson::write(t)` does not compile. Version 2.2 on Clang rejected the query because a constraint depended on itself.

**Who is affected.** A program that dispatches with `if constexpr (yyjson::writable<T>)`. The caster result can contain an unwritable field behind a recursive derived range. Examples include an overloaded or templated `to_json`, or a result with another field that has a caster.

**What to do.** Return a type whose elements the writer can write. Compile the selected branch for each supported type. Even in 2.2, a caster returning an unwritable recursive struct could pass the query and fail the write. See [`readable` and `writable`](reference.md#yyjsonreadablet-yyjsonwritablet).

## Overloaded or templated writers in a `final` caster

**What changed.** Version 2.2 could write a struct through an overloaded or templated `to_json` despite an unwritable recursive field. With a `final` caster, `writable<T>` can now return false and `yyjson::write(t)` can stop compiling. The DOM constructor can still call the caster.

**Who is affected.** A struct with a field of an unwritable recursive type. For example, the field type can contain a raw pointer and a derived vector of its own children.

**What to do.** Declare one `to_json(const T&)`, or remove `final` from the caster. See [User-defined casters](conversions.md#user-defined-casters).

## A string conversion beside an unwritable recursive field

**What changed.** On GCC, version 2.2 could write a struct through its conversion to `std::string_view` despite an unwritable recursive field. For example, it wrote `Sack` as `"ok"` and its enclosing struct as `{"sack":"ok"}`. Version 2.2 on Clang rejected both writes because a constraint depended on itself. In 2.3, both structs fail the `writable` check.

**Who is affected.** A struct such as `Sack` that holds a derived vector of recursive elements with an unwritable field.

**What to do.** Give the struct a caster that calls its string conversion. The same caster preserves the string inside the enclosing object. See [User-defined casters](conversions.md#user-defined-casters).

```cpp
template <>
struct yyjson::caster<Sack>
{
    static std::string_view to_json(const Sack& sack) { return static_cast<std::string_view>(sack); }
};
```

## A recursive map whose caster returns an array

**What changed.** Consider a map `Berries` whose mapped struct holds `std::vector<std::variant<int*, Berries>>`. On GCC, version 2.2 called the map caster and wrote `[7]`. Version 2.2 on Clang rejected the write because a constraint depended on itself. In 2.3, `writable<Berries>` is false when the caster returns `std::vector<int>`.

**Who is affected.** A map whose values lead back to the map through a container with an unwritable element or variant alternative.

**What to do.** Use an in-place caster to write the same array. See [A type that holds itself through a derived container](conversions.md#a-type-that-holds-itself-through-a-derived-container).

```cpp
template <>
struct yyjson::caster<Berries>
{
    static void to_json(yyjson::writer::value_ref v, const Berries&) { v = std::vector<int>{7}; }
};
```

## Writes through a caster result that contains a recursive range

**What changed.** On GCC, version 2.2 could write a range element by element despite an unwritable caster result. The write can now fail to compile. A map of elements with such a caster can also lose its fallback to the map caster. A caster result can lose a nested conversion to a string.

**Who is affected.** A caster that returns a type containing a recursive derived range with an unwritable field, such as a raw pointer.

**What to do.** Return a representation whose elements the writer can convert. Test the actual `write` call on the outer container. See [A type that holds itself through a derived container](conversions.md#a-type-that-holds-itself-through-a-derived-container).

## Caster constraints that depend on the same conversion

**What changed.** On GCC, an outer `writable<T>` query that returned true in 2.2 can stop compiling. The compiler can now reach a `to_json` constraint that requires `writable` of its own argument.

**Who is affected.** A program that supplies a constrained caster inside a recursive derived container. Version 2.2 could answer the outer query without checking the inner caster.

**What to do.** Give the caster a concrete parameter such as `const T&`. Avoid requiring the conversion that the caster itself defines. See [`readable` and `writable`](reference.md#yyjsonreadablet-yyjsonwritablet).

# Upgrading from 2.1 to 2.2

Version 2.2 adds constraints, read policies and JSON Schema. This page lists the changes in behavior that can affect a program that compiled with 2.1. Each item tells what changed, which programs it affects, and what to do.

## The text of `bad_cast::what()`

**What changed.** The text of `yyjson::bad_cast::what()` now starts with the text of `message()`. The path and the position follow, and a note for the developer ends it:

```text
2.1: int is not constructible from JSON string at /x/a/k (line 1, column 37, pos 36)
2.2: expected an integer, got a string at /x/a/k (line 1, column 37, pos 36); reading int
```

A `bad_cast` that your caster throws keeps its text at the start of `what()`, and its `message()` is `the value is not valid`.

**Who is affected.** A program or a test that compares the text of `what()`.

**What to do.** Compare `kind()`, `path()` and `position()`, or compare `message()`. See [Conversion errors](validation.md#conversion-errors).

## Exceptions in an untagged variant

**What changed.** If an alternative of an untagged `std::variant` throws `yyjson::bad_cast`, the variant tries the next alternative, as in 2.1. Another exception, such as a `std::logic_error` that your caster throws, now leaves the read. In 2.1, the variant tried the next alternative. When no alternative reads the value, the read can call a caster again to explain a failure it did not record.

**Who is affected.** A program with a caster for an alternative of an untagged variant. The caster throws an exception other than `bad_cast` for a value that it does not accept.

**What to do.** Make the caster throw `yyjson::bad_cast` for a value that it does not accept. See [Untagged variants](conversions.md#untagged-variants).

## A field caster in a skipped struct alternative

**What changed.** If a member has a kind its field never reads, a DOM cast of an untagged variant can skip the struct. For example, a string cannot fill an `int` field. In 2.1, a caster for an earlier member could run and throw `std::logic_error` before the cast reached that field. The variant caught the exception and tried the next alternative. In 2.2, the cast can select the same alternative without calling the caster.

**Who is affected.** A program that relies on a field caster's side effects while a variant tries its alternatives.

**What to do.** Act on the selected alternative after the cast. See [Untagged variants](conversions.md#untagged-variants).

## Reading an object as a single pair

**What changed.** Both versions reject `read<std::pair<std::string, int>>(R"({"a":1})")`. In 2.1, `what()` said the pair `is not constructible from JSON`. In 2.2, `message()` is `expected an array, got an object`.

**Who is affected.** A program or test that compares the diagnostic for a pair.

**What to do.** To read one pair, supply an array such as `["a",1]`. To identify a type mismatch, compare `kind()` with `yyjson::error_kind::type`.

## Writing a tag beside an unnamed `std::monostate`

**What changed.** A written adjacent tag field beside an unnamed `std::monostate` now makes `write` throw `std::invalid_argument`, even for `""`. For a string alternative named `s`, 2.1 wrote `{"kind":"s","d":null}`. Reading it back failed because the string could not read `null`.

**Who is affected.** A struct stores the tag in a field that the write does not omit. Reading `{"d":null}` can leave an empty tag that `write` rejects.

**What to do.** To omit the empty tag, declare `yyjson::field("kind", yyjson::default_, yyjson::min_length(1))`. Alternatively, name `std::monostate` in `ids` and set the tag field to that name. See [A field that holds the tag](conversions.md#a-field-that-holds-the-tag).

## An enumerator value without a name

**What changed.** For a value of an enumeration that has no name, such as `static_cast<Color>(7)`, `write` now throws `yyjson::write_error` instead of `yyjson::bad_cast`. `yyjson::value(t)` and the other constructors of the DOM do the same.

**Who is affected.** A program that catches `bad_cast` around a write of such a value.

**What to do.** Catch `yyjson::write_error`. To write such a value, give the enumeration `yyjson::enum_format::integer` or `yyjson::enum_format::name_or_integer`. See [Formats and renamed enumerators](conversions.md#formats-and-renamed-enumerators).

## `null` in a new value of `merge_into`

**What changed.** `merge_into` removes the members whose value is `null` from each object of a patch that gives a new value. A new value has no object before the merge. Examples are a new member of a map, an empty `std::optional` and a new alternative of a tagged variant. Thus:

*   A new member of a `std::map<std::string, yyjson::value>` gets `{"a":1}` from `{"k":{"z":null,"a":1}}`. 2.1 kept `"z":null`. The same holds for a new value that is a range of pairs, such as `std::vector<std::pair<std::string, std::optional<int>>>`.
*   A switch of a tagged variant reads `{"type":"circle","r":null}` as a circle with the default `r`. 2.1 threw `bad_cast`.

**Who is affected.** A program that merges a patch with `null` into a value that the patch makes new, and that keeps the `null` or expects the exception.

**What to do.** Do not expect the `null` members in the new value, and do not expect `bad_cast` for such a switch. See [Apply a partial update](guide.md#apply-a-partial-update).

## `null` for a variant with an adjacent tag

**What changed.** Consider a field `body` with `yyjson::adjacent_tag("t", ...)`. `merge_into` of `{"body":null}` now throws `bad_cast`, because the tag `t` stays and names an alternative without a value. 2.1 cleared the field.

**Who is affected.** A program that clears such a field with `{"body":null}`.

**What to do.** Give `{"body":null,"t":null}` to remove the value and its tag. See [Tagged variants with `read_into` and `merge_into`](conversions.md#tagged-variants-with-read_into-and-merge_into).

## C++26 annotations on a struct

**What changed.** With C++26 static reflection, the library now reads the annotations on a struct. A setting of a member on a struct, such as `struct [[=yyjson::skip]] S`, fails to compile. 2.1 ignored it.

**Who is affected.** A program that compiles with C++26 static reflection and puts a setting of a member on a struct.

**What to do.** Remove the setting from the struct, or move it to the member that it is for. See [C++26 annotations](conversions.md#c26-annotations).
