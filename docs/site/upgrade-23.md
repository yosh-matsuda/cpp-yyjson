# Upgrade from 2.2 to 2.3 { #upgrading-from-22-to-23 }

Version 2.3 adds a [C++ code generator](schema-codegen.md) for JSON Schema and OpenAPI. For existing programs, first check whether you can still read your stored JSON. Then recompile calls to `yyjson::read<T>` and `yyjson::write`: `yyjson::readable` and `yyjson::writable` check more conversions in 2.3.

| If your program uses… | Start here |
| --- | --- |
| Maps with custom keys, bounded ranges or positional structs | [Stored JSON and array limits](#stored-json-and-array-limits) |
| String views, derived containers or reused destinations | [Values returned by a read](#values-returned-by-a-read) |
| Overlapping alternatives or casters with side effects | [Variant selection](#variant-selection) |
| Custom conversions, especially `final` casters | [Casters, annotations and read checks](#casters-annotations-and-read-checks) |
| Recursive containers or dispatch based on `writable<T>` | [Recursive types and write checks](#recursive-types-and-write-checks) |

## Stored JSON and array limits

### Maps with a `final` caster for the key

**Convert saved objects to arrays of pairs before reading them with 2.3** if the map key is a string-convertible class with a `final` user-defined caster. For example, `{"a":1}` becomes `[["a",1]]` even if the caster writes a string. With a numeric key, 2.2 could write invalid JSON such as `{42:7}`. Regenerate that data from the original source; 2.3 writes `[[42,7]]`.

The reader now expects the array and calls `from_json` for each key. Version 2.2 constructed the key from the member name. Both read and write schemas now describe an array of pairs.

Maps with `std::string` or `std::string_view` keys keep their object form. If an external format requires an object, [translate the map](conversions.md#conversions-that-may-surprise) to one with `std::string` keys.

### Fixed-capacity ranges

`boost::container::small_vector` can now grow past its inline capacity. `boost::container::static_vector` still has a fixed limit. To impose a limit on a growing container, declare an explicit constraint.

The reader treats a range as [bounded](conversions.md#values-that-do-not-convert) only if `capacity()` is static. It takes the limit from `T::static_capacity` or a constant expression `T::capacity()`. Update stored schemas: bounded ranges now have `maxItems` or `maxProperties`. A stricter explicit maximum still applies.

Check tests for these size errors:

| Input | Diagnostic |
| --- | --- |
| Oversized array | `expected an array of at most N elements` |
| Oversized object | `expected an object of at most N members` |

The reader counts JSON elements or members, including duplicate names. For a positional struct with bounded `extra_items`, `N` includes all preceding positions and the error names the struct. For a fixed-size range of pairs, a wrong member count takes precedence over a member conversion error.

### Positional structs in input ranges { #reading-positional-structs-inside-ranges }

The reader can now read `yyjson::as_array` elements without building a document. When testing `max_items`, count **all** input elements, even those a trailing range discards. An array that previously fit after discarding elements can now fail. For a field with a caster, check [constraints](validation.md) on both the field and the caster's type. Either can reject the input.

### Trailing sentinels in positional arrays

If you use a default that violates a field's constraints to mark an absent position, make sure consumers accept a shorter array. In an [`as_array` struct](rules-fields.md#a-struct-as-a-json-array), the writer now omits trailing fields equal to such a sentinel, even with `emit_defaults`. A sentinel of `-1` can turn `[1,-1]` into `[1]`. When another element follows, the writer keeps the sentinel at its original index. The write schema can now have a smaller `minItems`.

If the format requires the position, use a value that satisfies its constraints. If a write-only struct without a default constructor stops compiling with `as_array` and `default_`, use `default_from<f>`.

### Order of `should_omit` calls in positional arrays

The writer checks the omittable suffix from right to left. For two omittable fields `a` and `b`, 2.2 called `should_omit` on `a` first; 2.3 calls it on `b` first. If field casters share state or record call order, make each omission decision depend only on the field value.

### Validation of omitted positions

`validate` and `write` with `with_validation` skip the constraint on an omitted trailing sentinel. They reject two other omissions:

*   **Missing required position:** Supply the element and check that its caster does not omit it.
*   **An empty optional that reads back with a nonempty default:** Store that default or change the declared default.

See [Validation before writing](rules-checks.md#checking-a-value-before-writing).

### Numbers that compare equal after writing

If an array mixes integers and floating-point values, `unique_items` can now reject distinct C++ numbers that represent the same JSON number after writing. This includes DOM values and fields of an `as_array` struct.

| C++ value | Written JSON |
| --- | --- |
| Integer `1000000000000000100` | `1000000000000000100` |
| `double` `1000000000000000128.0` | `1000000000000000100.0` |

A declared default containing this duplicate can disappear from both schemas. An object writer can omit that field even with `emit_defaults`. Keep large exact integers as integers and test defaults and constructed arrays with `yyjson::validate`. See [Constraints of elements](rules-constraints.md#constraints-of-elements).

## Values returned by a read

### Borrowed strings in derived ranges and annotated maps

Use `std::string` for any text the result must keep, including keys and values in `extra_keys` and `pattern_properties` maps. To borrow strings instead, [cast from a `yyjson::reader::value`](api-functions.md#yyjsonreadt) that outlives every view. Keeping the original JSON text alive does not keep a temporary document alive.

For example, `read<Views>` no longer compiles for `struct Views : std::vector<std::string_view> {};`. Version 2.2 could return views into storage that the reader had already released. The ownership check now also inspects the keys and values of annotated maps filled by reflection. This affects `readable`, `read<T>`, `read_into` and `merge_into`.

**`readable<T>` is not a guarantee of ownership.** The check can still miss borrowed keys or values, including `std::string_view` and `const char*`. The library cannot inspect all the storage in a custom range. If the range owns its elements, copy each string on insertion. See [Limits of the ownership check](api-concepts.md#limits-of-the-ownership-check).

### Views inside a caster

If your caster examines more than one view while constructing an owning result, check the values it copies:

*   A translator that copies escaped strings from an `extra_keys` or `pattern_properties` map can now receive `A,B` where 2.2 gave it `B,B`.
*   A caster that reads `[1,2]` through a vector of `json_view` can now see both elements. A DOM cast to a vector or map of views can succeed where 2.2 threw `bad_cast`.

Use [the views](rules-casters.md#reading-a-json-value-in-a-caster) during the caster call and copy any data the result must keep.

### Field values and errors when reading text

Typed text reads now agree with document casts in more cases. When reusing a destination with `read_into`, check the resulting **values** as well as whether the read succeeded.

| Case | What to expect in 2.3 |
| --- | --- |
| `std::optional` field with `default_from<f>` | Each `null` accepted as missing calls `f()`. With a default of `77`, `{"t":null,"t":5,"t":null}` gives `77`. Version 2.2 kept `5`. |
| `indirect` field containing an optional set | A first occurrence of `null` can preserve the initializer from `T()`. In 2.2, `read_into` could keep the previous destination value instead. |
| Map whose comparator treats `"z"` and `"a"` as equivalent | For `{"a":1}`, `read_into` replaces the old key `"z"` with `"a"`. Version 2.2 could keep `"z"`. A `merge_into` patch still updates the value under the existing key. |

See [`null` in a `std::optional`](validation.md#null-in-a-stdoptional). If your type has [custom conversions or constraints](rules-constraints.md#values-that-a-caster-reads), also check these cases:

*   **Caster overloads:** For a field of an `as_array` struct, the text reader can now call the in-place `from_json` where 2.2 called the value-returning overload. An array element's caster can supply the converted value where 2.2 filled the fields directly.
*   **Copies:** A read into a vector field can avoid copying a converted element. If the copy constructor throws, a read that propagated the exception in 2.2 can now succeed.
*   **Numeric constraints:** The reader can check the original JSON number instead of the caster's representation. A write-only caster that writes `1` as `101` no longer makes input `1` pass `minimum(50)`. A `minimum(2)` condition can require another field for input `3` even when `from_json` returns `1`.
*   **Error order:** For a constrained fixed-size or bounded range, the reader can reject the size with `bad_cast` before calling an element caster. Version 2.2 could propagate the caster's exception first. Test size errors separately from conversion errors.

### Constraints inside derived ranges

If reading a constrained element or merging a patch into a derived map now throws `yyjson::bad_cast`, compare the input with the full rule:

*   Check **every** matching [`pattern_properties` rule](validation.md#keys-that-a-pattern-matches). With overlapping patterns, one can reject an element because a required member is missing.
*   Compare an object-valued `const_` with the **full JSON object**, including extra members the C++ element discards.
*   For `merge_into`, check [conditions on the merged value](rules-conditions.md#conditions-between-fields). A merged element can satisfy two branches of `one_of`. A retained element can also fail validation when the patch changes only a sibling field.

## Variant selection

### Alternative selection when reading text

For [untagged variants](rules-variants.md#untagged-variants), test the selected index as well as acceptance. A text read can now select an earlier alternative after a repeated field with an adjacent tag or a `null` optional. An in-place caster can also read an alternative that 2.2 rejected. Version 2.2 could crash while checking a variant field that used an adjacent tag or read `null` through a pointer caster.

For [`one_of_variant`](rules-variants.md#exactly-one-alternative), supply fields that distinguish exactly one alternative. A read can now throw `bad_cast` because two alternatives match or because none does. A pattern that also matches a named field can reveal a second match. Even with `reject_duplicates`, a missing field can disqualify an alternative during counting.

| Input or type | Why selection can change |
| --- | --- |
| `{"s":null}` | A struct can retain the default in an `indirect` field containing an optional set. If a map also accepts the object, `one_of_variant` rejects the ambiguity where 2.2 could select the map. |
| An array of pairs or a string | A constrained field containing a sequence of pairs can accept an array of pairs. A range with a string constructor can accept a JSON string. Either can now take precedence over a later match. |
| Array larger than a range's fixed capacity | The reader can try the next alternative where 2.2 could call `push_back` and propagate `std::length_error`. |
| Map field with `reject_duplicates` | `"a"` and `"b"` are distinct JSON names even if the C++ comparator checks only their lengths. The reader can accept the map where 2.2 could skip its alternative. |

### Alternative selection in ranges and annotated maps

`one_of_variant` counts matches with its own policies. It now applies the caller's policies to the selected alternative inside more containers. Check the **inner** variant if an alternative contains one in a class range, an `extra_keys` map or a `pattern_properties` map.

For example, with a derived vector of `variant<set<int>, vector<int>>`, `[[1,1]]` can now select the inner set at index 0. Version 2.2 selected the vector at index 1. If the choice must be independent of read policies, give the alternatives distinct JSON forms.

### Caster calls and exceptions during variant selection

Keep side effects out of casters, predicates, pattern matchers, format checkers and field initializers used during variant trials. Act on the selected alternative after the read.

When an untagged alternative can call application code, the text reader [uses a document to select the alternative](api-functions.md#direct-reads-and-the-fallback-to-a-document). It can skip a caster or predicate that threw in 2.2, or propagate an exception a 2.2 text read never raised.

*   In a `one_of_variant` trial, an earlier alternative's field initializer can now throw where 2.2 selected a later match. Conversely, after a match the reader can skip a later alternative whose initializer threw in 2.2.
*   Two wide structs can require different string constants for the same member. If each lists that member once, the reader can now skip constructing the other struct after a match. This also applies to a document cast and to `validate`.

## Casters, annotations and read checks

### Read policies for types read by a `final` caster { #read-policies-on-a-type-that-a-final-caster-reads }

If a `final` caster reads `T`, remove `reject_unknown_keys`, `reject_missing_keys`, `reject_duplicates`, `reject_null_as_missing` and `strict` from `yyjson::annotations<T>`. Version 2.2 accepted these policies; 2.3 rejects them at compile time. This includes read-only casters and casters that read an integer.

Pass the [policy](rules-policies.md#read-policies) to the read call instead. To limit it to a struct that `from_json` takes as a parameter, annotate that parameter type.

### Constraints and schemas for `final` casters

If a `final` caster changes the JSON kind, member names or element count, check constraints against the JSON in **each direction** and regenerate both schemas.

*   **Reading:** Bounds such as `min_items` now check the caster's JSON input. Version 2.2 could count elements in the converted C++ range instead.
*   **Validated writing:** The check applies to the JSON that `to_json` produces, skipping fields it does not write.
*   **Compilation:** A keyword for a JSON kind that the caster neither reads nor writes now causes a compile error.

For example, a struct that translates to and from `int` can change from an object schema to an integer schema. Version 2.2 accepted `min_properties(1)` on that struct or on a field of that type. Version 2.3 rejects both. Remove the keyword or replace it with a constraint for the JSON kind the caster reads or writes. In `yyjson::annotations<T>`, put a numeric or string constraint in a combinator such as `yyjson::all_of(yyjson::minimum(0))`.

See [Values that a caster reads](rules-constraints.md#values-that-a-caster-reads) and [Casters in JSON Schema](schema-customization.md#casters).

### Closed objects and `final` casters

If a `final` caster defines both `from_json` and `to_json`, declare the allowed JSON names with `property` alongside `additional_properties(false)`. The library no longer infers those names from reflected fields. Without any `property` declarations, only an empty object passes. A read or validated write can now throw `bad_cast` for a name that 2.2 accepted.

With a read-only caster, `additional_properties(false)` still accepts reflected field names without `property` declarations.

### Internal tags in closed structs that a caster reads

If a caster casts an [internally tagged object](rules-tags.md#internal-tag) to a struct with `additional_properties(false)`, `read<T>` and `merge_into` can now accept the tag. Version 2.2 could throw `bad_cast` at the tag even when a document cast succeeded. Check the payload fields in the caster. A map that reads the whole object still receives the tag as a member.

### An unusable `from_json` in a `final` caster

A `final` caster with a single unusable signature, such as `static T from_json(int, int)`, can now make `readable<T>` false. A read that used reflected fields in 2.2 can stop compiling. Declare a [supported `from_json` overload](rules-casters.md#user-defined-casters), or remove the unusable function to let reflection read the type.

### `readable` for a mapped value with an unusable caster

If you use [`readable`](api-concepts.md#yyjsonreadablet-yyjsonwritablet) to select an overload for a struct with an `extra_keys` or `pattern_properties` map, check the mapped value's caster. Its `from_json` must be able to construct or fill the value. Otherwise `readable` can now be false where 2.2 returned true even though the read did not compile.

### Read-only casters for range elements

When reading a constrained container of ranges, check the value returned by each element's `from_json`. Even if a read-only caster is not `final`, a text read can now call it where 2.2 filled the container directly. For example, the caster can turn `[0,1]` into an empty range where 2.2 kept both elements.

## Recursive types and write checks

### Writes and queries for recursive containers

If you dispatch with `if constexpr (yyjson::writable<T>)`, compile each selected branch and check its output. The [concept](api-concepts.md#yyjsonreadablet-yyjsonwritablet) does not compile the body of `write`. For recursive containers and structs holding them, the result can change in either direction:

| Case | Possible change in 2.3 |
| --- | --- |
| Recursive map with unwritable keys | `true` → `false` |
| Caster for an entry of a map with integer keys | `false` → `true` |
| Struct with an unwritable recursive field and a `final` caster with one usable `to_json` | The struct can now be writable. |

### Compile failures despite a successful `writable` check { #a-writable-check-that-selects-a-write-that-cannot-compile }

On GCC, `writable<T>` can change from false to true even though `yyjson::write(t)` does not compile. Clang rejected the query in 2.2 because a constraint depended on itself. Even in 2.2, a caster returning an unwritable recursive struct could pass the query and fail the write.

Inspect the caster's **return type** for an unwritable field inside a recursive derived range. This can happen with an overloaded or templated `to_json`, or when another field of the result has a caster. Return a type whose elements the writer can convert.

### Overloaded or templated `to_json` in a `final` caster { #overloaded-or-templated-writers-in-a-final-caster }

Version 2.2 could write a struct through an overloaded or templated `to_json` despite an unwritable recursive field. For example, the field type might contain a raw pointer and a derived vector of its own children.

With a `final` caster, `writable<T>` can now be false and `yyjson::write(t)` can stop compiling even though the DOM constructor can still call the caster. Declare a [single `to_json(const T&)`](rules-casters.md#user-defined-casters) or remove `final` from the caster.

### A string conversion beside an unwritable recursive field

Suppose `Sack` holds a derived vector of recursive elements with an unwritable field. On GCC, 2.2 could use the conversion to `std::string_view` to write `Sack` as `"ok"` and its enclosing struct as `{"sack":"ok"}`. Clang rejected both writes in 2.2 because a constraint depended on itself. In 2.3 both structs fail the `writable` check.

To preserve the string in both places, [define a caster](rules-casters.md#user-defined-casters) that calls the conversion:

```cpp
template <>
struct yyjson::caster<Sack>
{
    static std::string_view to_json(const Sack& sack) { return static_cast<std::string_view>(sack); }
};
```

### A recursive map whose caster returns an array

Check maps whose values refer back to the map through a container with an unwritable element or variant alternative. For example, suppose the mapped struct in `Berries` holds `std::vector<std::variant<int*, Berries>>`. On GCC, 2.2 called the map caster and wrote `[7]`. Clang rejected the write in 2.2 because a constraint depended on itself. In 2.3, `writable<Berries>` is false when the caster returns `std::vector<int>`.

Use an [in-place caster](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container) to write the same array:

```cpp
template <>
struct yyjson::caster<Berries>
{
    static void to_json(yyjson::writer::value_ref v, const Berries&) { v = std::vector<int>{7}; }
};
```

### Recursive ranges in caster return values { #writes-through-a-caster-result-that-contains-a-recursive-range }

On GCC, 2.2 could write a range element by element despite an unwritable caster result. If that result contains a [recursive derived range](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container) with an unwritable field such as a raw pointer, the write can now fail to compile. A map of such elements can also lose its fallback to the map caster. A nested string conversion in a caster result may no longer apply.

Return a representation whose elements the writer can convert. Test the actual `write` call on the outer container.

### Caster constraints that depend on the same conversion

If GCC rejects a `writable<T>` query that returned true in 2.2, inspect the `to_json` constraints inside the recursive derived container. Version 2.2 could answer the outer query without checking the inner caster. In 2.3, the compiler can reach a constraint that requires `writable` for the caster's own argument.

Give the caster a concrete parameter such as `const T&`. Do not require the conversion the caster itself defines.

**Next:** [Upgrade from 2.3 to 2.4](upgrade-24.md)
