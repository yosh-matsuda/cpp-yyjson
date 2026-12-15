# JSON Schema keywords

The tables below list the keywords of [JSON Schema 2020-12](https://json-schema.org/draft/2020-12) that check a value. They give the settings and the types of cpp-yyjson that read the same JSON. The C++ library does not load a schema at run time. Use the [optional CLI](schema-input.md#generating-types-from-json-schema) to generate C++ types from a supported schema, or use the tables to declare the constraints yourself. To write the schema of a C++ type, use [`yyjson::json_schema<T>`](json-schema.md).

## Numbers and strings

| Keyword | cpp-yyjson | Difference |
| --- | --- | --- |
| `minimum`, `maximum` | `yyjson::minimum(m)`, `yyjson::maximum(m)` | an integer type checks the value after the conversion. A real checks the JSON number. |
| `exclusiveMinimum`, `exclusiveMaximum` | `yyjson::exclusive_minimum(m)`, `yyjson::exclusive_maximum(m)` | the numbers of 2020-12. |
| `multipleOf` | `yyjson::multiple_of(m)` | decided exactly on the shortest decimal of the number. |
| `minLength`, `maxLength` | `yyjson::min_length(n)`, `yyjson::max_length(n)` | none. |
| `pattern` | `yyjson::pattern("regex")`, more than once for more than one `pattern` in `allOf` | the dialect of the engine of the [pattern matcher](rules-formats.md#pattern-matcher). |
| `format` | `yyjson::format("name")`, or `yyjson::format_assertion("name")` to check it | `yyjson::format_assertion` checks the [formats](rules-formats.md#formats) of the table, `regex` with the pattern matcher, and the other formats with `yyjson::format_checker<>`. |
| `const`, `enum` | `yyjson::const_(v)`, `yyjson::enum_(v...)`, or an [enumeration](rules-enums.md#enumerations) | compared as JSON values. Objects and arrays are given as `yyjson::json_text`. |

## Arrays

| Keyword | cpp-yyjson | Difference |
| --- | --- | --- |
| `items` | `yyjson::items(settings...)` | `items: false` is a tuple or a `std::array`, `yyjson::max_items`, or `yyjson::items(false)` on a struct with [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array). |
| `prefixItems` | `yyjson::prefix_items(...)`, a tuple, or the fields of a struct with `yyjson::as_array` | a tuple reads only an array of exactly as many elements as it has. |
| `contains`, `minContains`, `maxContains` | `yyjson::contains(settings...)`, `yyjson::min_contains(n)`, `yyjson::max_contains(n)` | `contains` with a `$ref` is `yyjson::matches<T>` on values of the DOM. |
| `minItems`, `maxItems` | `yyjson::min_items(n)`, `yyjson::max_items(n)` | none. |
| `uniqueItems` | `yyjson::unique_items`, or a set | `yyjson::unique_items` compares JSON values. A set keeps one of equal elements, and `yyjson::reject_duplicates` rejects the repeated one. An alternative of a [`yyjson::one_of_variant`](rules-variants.md#exactly-one-alternative) does not match an array with a repeated element. |

## Objects

| Keyword | cpp-yyjson | Difference |
| --- | --- | --- |
| `properties` | the fields of a struct, or `yyjson::property("key", settings...)` on a struct, in its conditions or at a [struct position](rules-conditions.md#keywords-of-an-object-at-a-field) | a key is the name of the member, or its [`yyjson::rename`](rules-fields.md#json-keys). A map takes no `yyjson::property` yet. |
| `required` | `yyjson::required("key", ...)`, `yyjson::required` on a field, or `yyjson::reject_missing_keys` for every field | without them, a field whose key is missing keeps its value in `T()`. A map takes no `yyjson::required("key", ...)` yet. |
| `additionalProperties: false` | `yyjson::additional_properties(false)` on a struct, in its conditions or at a struct position, or the read policy `yyjson::reject_unknown_keys` | without them, a struct ignores a key that names no field. |
| `additionalProperties` with a schema | `yyjson::additional_properties(settings...)` on a map or on a struct, or a field of [`yyjson::extra_keys`](validation.md#keys-that-no-field-names) with it | without `yyjson::extra_keys`, a struct ignores a key that names no field. |
| `patternProperties` | a field of [`yyjson::pattern_properties("regex")`](validation.md#keys-that-a-pattern-matches), with `yyjson::additional_properties(settings...)` and `yyjson::property_names(settings...)` | the engine of the patterns is the [pattern matcher](rules-formats.md#pattern-matcher). A write does not check that a key of a map matches its pattern. |
| `propertyNames` | `yyjson::property_names(settings...)` on a struct, in its conditions, at a struct position or on a map | none. |
| `minProperties`, `maxProperties` | `yyjson::min_properties(n)`, `yyjson::max_properties(n)` on a struct, in its conditions, at a struct position or on a map | none. |
| `dependentRequired` | `yyjson::dependent_required("key", {"keys"...})` on a struct, in its conditions or at a struct position | none. |

## Schema composition { #combining-schemas }

| Keyword | cpp-yyjson | Difference |
| --- | --- | --- |
| `allOf` | the constraints of one field, which all apply, or `yyjson::all_of(...)` | none. |
| `anyOf` | `yyjson::any_of(...)`, or `std::variant` or [`yyjson::any_of_variant`](api-utilities.md#yyjsonany_of_variant-yyjsonalt) for alternatives of different types | a `std::variant` reads the first alternative that accepts the value. |
| `oneOf` | `yyjson::one_of(...)`, [`yyjson::one_of_variant`](api-utilities.md#yyjsonone_of_variant) for alternatives of different types, or a [tagged variant](rules-tags.md#tagged-variants) | a tag names the alternative. An untagged `std::variant` does not check that only one alternative accepts the value. |
| `not` | `yyjson::not_(...)` | none. |
| `if`, `then`, `else` | `yyjson::if_then_else(...)` | none. |
| `$ref`, `$defs` | a C++ type, or `yyjson::matches<T>` on a value of the DOM | a definition with constraints that is not an object is a struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field). |
