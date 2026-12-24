# Input dialects and generated types

Use this reference to predict the type of a field, decide whether a missing key should get a default, or investigate a [generator diagnostic](schema-diagnostics.md). For a first build, [install the CLI and compile a consumer](schema-codegen.md#build-the-cli).

| Input | Entry point | References to other files |
| --- | --- | --- |
| JSON Schema 2020-12 (default) | [Object, map or string alternatives](#generating-types-from-json-schema) | [Relative files and JSON Pointers](schema-cmake.md#references-to-other-files) |
| JSON Schema draft-07 | [Same root shapes, including a reference to a definition](#draft-07-input) | [Register each URI and file](#register-draft-07-resources) |
| OpenAPI 3.0 or 3.1 | [One type per component schema](#generating-types-from-openapi) | [Relative files and JSON Pointers](schema-cmake.md#references-to-other-files) |

The CLI accepts JSON only. [Convert YAML first](#yaml-input). It generates a header before compilation; the C++ library does not load the schema at run time.

## Generate types from JSON Schema { #generating-types-from-json-schema }

Omit `$schema` or use `https://json-schema.org/draft/2020-12/schema` for 2020-12. The CLI accepts an object root, including a [map](#maps-and-object-properties), or [alternatives on one string](#alternatives-on-one-string). Use `--root-name` to override the name derived from `title` (fallback: `Root`).

Save the [closed `allOf` example](#object-products-in-json-schema) as `record.json`. Generate separate headers if you need different types for incoming and outgoing records:

```sh
cpp-yyjson-codegen record.json --namespace incoming --root-name Record --model=read -o incoming.hpp
cpp-yyjson-codegen record.json --namespace outgoing --root-name Record --model=write -o outgoing.hpp
```

Read with `yyjson::read<incoming::Record>(text)`. For output, construct an `outgoing::Record` and call `yyjson::write(record, yyjson::with_validation)`. Throughout this page, **validated write** means this checked form. A plain write skips constraint checks.

`--model` selects the C++ representation of the data. For example, a read model can supply a [default](#missing-keys-and-defaults) for an optional key. A write model can keep the key absent until you assign a value.

You can then export a **regenerated schema** from the generated type. [Choose the read or write schema](schema-overview.md#choose-a-direction) independently of `--model`. Neither schema necessarily reproduces the original document.

## Generate types from OpenAPI { #generating-types-from-openapi }

Pass `--input=openapi` for an OpenAPI **3.0 or 3.1** JSON document. The reverse operation, [exporting OpenAPI components](schema-export.md#build-openapi-31-components), supports **3.1 only**.

```sh
cpp-yyjson-codegen api.json --input=openapi --namespace api --model=read -o api.hpp
```

**`--model` does not select an HTTP role.** Use the default `read` model for JSON your program receives and `write` for values it constructs. Check any request- or response-specific requirements separately.

| Input | Required property marked `readOnly: true` or `writeOnly: true` |
| --- | --- |
| OpenAPI 3.0 | The shared model allows omission. Warnings name the role that requires the key: response for `readOnly`, request for `writeOnly`. A property cannot set both flags to `true`. |
| OpenAPI 3.1 | The generator preserves the access annotation and the `required` list. An access annotation does not make a required key optional. |

Each entry in `components/schemas` supplies a type name. Do not pass `--root-name`: there is no document root type. Components can refer to each other with `#/components/schemas/Name`. A constrained scalar component becomes a [transparent struct](api-annotations.md#yyjsontransparent) with one field; its JSON representation is the scalar itself.

The CLI rejects unsupported schema constraints. It neither validates paths and operations nor generates HTTP code. A `discriminator` does not change which objects satisfy `anyOf` or `oneOf`; see [tagged objects](#tagged-objects). For a complete document and consumer, see [OpenAPI component schemas](schema-codegen.md#openapi-component-schemas).

## Convert YAML to JSON before generation { #yaml-input }

Use a YAML 1.2 parser such as Python's `ruamel.yaml`. The [conversion walkthrough](schema-codegen.md#convert-yaml-to-json) installs it in a virtual environment. Neither the CLI nor the C++ library needs a YAML parser.

For example, save this as `api.yaml`:

```yaml
openapi: 3.0.3
info: {title: Switch, version: '1'}
paths: {}
components:
  schemas:
    Mode: {type: string, enum: [on, off, 2026-01-01]}
```

Run these commands **at the root of the source checkout** in a POSIX shell, with the CLI on `PATH` and `ruamel.yaml` installed for `python3`:

```sh
python3 tools/codegen/yaml_to_json.py < api.yaml > api.json
cpp-yyjson-codegen api.json --input=openapi --namespace api -o api.hpp
```

The converter preserves `on`, `off` and the unquoted date as strings. It uses Python `float` for fractional numbers, so check precision-sensitive bounds and defaults in the converted file.

## Scalar types and defaults

### Choose a field type

These are the underlying types before wrapping a field for absence or `null`. The same scalar mappings apply to array elements, map values and supported component schemas.

| Schema | C++ type | Restrictions |
| --- | --- | --- |
| `string` | `std::string` | [Lengths, formats, patterns and literals](#strings-enums-and-patterns) |
| `integer` | `std::int64_t` | [Signed 64-bit range](#numeric-types) |
| `number` | `double` | [Rounding and bounds](#number-bounds-and-precision) |
| `boolean` | `bool` | Only JSON booleans |
| `null` | `std::nullptr_t` | No standalone `null` type in OpenAPI 3.0 |
| `{}` | `yyjson::value` | Any JSON value, subject to the [reader's numeric limits](schema-output.md#exceptions) |

A schema containing only `title`, `description`, `$comment`, `default` and `examples` also accepts any value where those keywords are supported. In JSON Schema and OpenAPI 3.1, `true` is equivalent to `{}`. OpenAPI 3.0 has no `true` schema. The CLI rejects `false` as a value schema.

When `type` is missing, the CLI can infer a scalar in two cases:

*   A nonempty `enum` of strings gives `std::string` with `yyjson::enum_`. Both regenerated schemas keep the values. This also works for pattern values and supported reference targets.
*   In JSON Schema and OpenAPI 3.1, a scalar `const` can imply `string`, `boolean` or a signed 64-bit `integer`. `2e0` implies `integer`; `2.5` does not imply a type. Both regenerated schemas and validated writes preserve an integer constant exactly. The reader can round a decimal token before checking it.

Inference does not relax the rules for JSON Schema roots or definitions.

### Missing keys and defaults

`required` controls whether a key must be present. `default` is an annotation in the schema. The CLI can turn it into a C++ initializer, but a default never satisfies a missing required key.

Consider an integer `port` with a valid `default` of `80`, as in the [two-model example](schema-codegen.md#choose-a-read-or-write-model).

| Property | Missing on read | Writing the generated field | Regenerated `default` |
| --- | --- | --- | --- |
| Required, either model | Rejected, even if the member starts at `80` | Always writes the key | Omitted |
| Optional, `--model=read` | Uses `80` with `yyjson::default_` | Normally omits `80`, even if the input supplied it. Use `yyjson::emit_defaults` to include it. | `80` |
| Optional, `--model=write` | Leaves `std::optional<std::int64_t>` empty | Omits an empty field; writes an explicitly assigned `80` | Omitted |

Without a default, an optional field normally uses `std::optional` in both models. A nullable optional field can distinguish absence from [explicit `null`](#nullability).

Some checks depend on **which keys were present**. Even the read model then keeps affected optional keys absent instead of applying defaults. Examples include [required-key alternatives](#alternatives-of-required-keys), [dependencies and property counts](#dependencies-and-property-counts), [overlapping patterns](#overlapping-properties-and-patterns) and [unique array elements](#unique-elements). A shared definition can be affected through a reference.

### Invalid or unrepresentable defaults

Check the [warning class and operation](schema-diagnostics.md#read-a-warning). `schema-quality` means a default violates a constraint. `metadata-loss` identifies a default the field or a regenerated schema cannot preserve. One default can produce both warnings.

For example, an optional `{"enum":["a"],"default":"bad"}` can store `"bad"` as a **sentinel** in the read model. An absent key leaves that value in memory. An explicit `"bad"` fails on read. The writer omits the sentinel even with `yyjson::emit_defaults`. In the write model, assigning `"bad"` explicitly fails a validated write. Neither regenerated schema advertises the invalid default.

If the C++ type cannot hold a supported default, the CLI omits the initializer. An optional field stays optional. Some shapes, such as nonempty map defaults, stop generation instead; see [container defaults](#container-defaults-and-references) and [union defaults](#union-defaults-and-annotations).

For a `yyjson::value` field the initializer can be an expression such as `yyjson::read("[1,2]")`. The CLI writes numbers in their shortest form. Integers from −2⁶³ through 2⁶⁴−1 stay integers. Other numbers must round-trip through the shortest decimal representation of a `double`. A duplicate key, an unrepresentable number or more than 100 levels of arrays and objects prevents initialization.

## Nullability

In generated structs, `std::optional` tracks key presence and `yyjson::nullable<T>` permits a JSON `null` or a value of `T`. An optional property `x` with `{"type":["string","null"]}` and no default generates `std::optional<yyjson::nullable<std::string>>`. It distinguishes `{}`, `{"x":null}` and `{"x":""}`.

| Input | How to allow `null` |
| --- | --- |
| JSON Schema or OpenAPI 3.1 | List one type and `null` in either order, or use a two-branch union as described below. |
| OpenAPI 3.0 | Set `nullable: true` on the schema that explicitly declares `type`. The flag does not extend a `$ref`, `anyOf` or `oneOf`. |

An `enum` still applies to `null`. In OpenAPI 3.0, the flag has no effect if the CLI infers the type instead of reading an explicit declaration. For example, the CLI infers a string from `{"enum":["a"],"nullable":true}`, but only `"a"` is valid. The CLI rejects `nullable: true` without an explicit or inferred type, or beside `anyOf` or `oneOf`. OpenAPI 3.0 ignores siblings of `$ref`. For 3.1, the CLI rejects sibling constraints it cannot represent.

### Two-branch unions with null

For a property, array element or map value, put `{"type":"null"}` beside a schema that rejects `null`. A referenced target must reject it too. The branches are disjoint, so `anyOf` and `oneOf` give the same `yyjson::nullable<T>` in either order.

For example, `{"type":["string","null"],"const":"on"}` rejects `null` because the constant applies to the whole value. `{"anyOf":[{"const":"on"},{"type":"null"}]}` accepts both `"on"` and `null`. The generator represents that pair with `yyjson::enum_` and `nullptr`.

*   The null branch accepts only `type` and `$comment`; the CLI drops the comment. The outer schema accepts only `title`, `description`, `$comment`, `default` and `examples` alongside the operator.
*   Inline [alternatives on one string](#alternatives-on-one-string) beside `null` must convert to a string `enum`. Draft-07 applies the same restriction to a `$ref` to those alternatives. In 2020-12, a `$ref` can instead name a transparent struct that preserves the alternatives.
*   A component becomes a transparent struct with a single field, for example `yyjson::nullable<std::string> value`. A JSON Schema root or a 2020-12 `$defs` entry cannot use this two-branch form.

### Defaults on nullable unions

Put the default on the **outer** schema. All these unions support an outer default of `null`. For a `$ref` beside `null` in 2020-12 or OpenAPI 3.1, that is the only supported default. A struct beside `null` also permits only that outer default and cannot declare an inner `default`.

For scalars, arrays and maps, outer annotations replace inner annotations of the same name. The CLI always drops the inner `default`: it does not apply to an absent property. The field owns the outer annotations; an array element or map value cannot retain all of them. Each replacement or loss produces `metadata-loss` for both schema directions.

## Numeric types

For `integer` and `number`, `minimum` and `maximum` include the endpoint. In JSON Schema and OpenAPI 3.1 use a numeric `exclusiveMinimum` or `exclusiveMaximum` **instead of** the inclusive bound on that side. In OpenAPI 3.0 the exclusive keyword is a boolean alongside the corresponding bound. An empty interval stops generation.

The CLI rejects numeric `format` and `multipleOf`. A `number` can be a property, array element, map value or component, but not a JSON Schema root. A type list containing both `integer` and `number` is unsupported.

### Integer range and `oneOf`

An `integer` and its bounds must fit in `std::int64_t`. Unless `enum` or `const` restricts the possible values, omitting either bound permits integers the generated reader rejects. The CLI warns with `rejects-valid`.

With `oneOf`, losing a match can also **admit an invalid object**. An out-of-range integer could satisfy two schema branches but only one generated branch. The CLI checks for this at `oneOf`:

1.  It compares the same property across branches. One branch contains an integer that lacks a lower bound, an upper bound or both. Another contains a `yyjson::value` or `double` that could retain that integer.
2.  A `double` qualifies if its bounds allow an integer below −2⁶³ or at least 2⁶³. With `enum` or `const`, a listed value must also be such an integer within the bounds.
3.  A required key separates the branches if the other branch forbids it, requires a different type or requires incompatible `enum` or `const` values. An OpenAPI 3.0 access flag that makes the key optional prevents it from separating the branches.

If no required key separates them, the CLI reports `accepts-invalid` for reads and `output-unchecked` for writes. The check is conservative: it does not compare key positions or use `minProperties` or `maxProperties` to prove separation.

### Number bounds and precision

The CLI emits an integral bound in the range of `std::int64_t` or `std::uint64_t` as an integer. The reader compares integer tokens against it exactly. For other bounds, the shortest text of the `double` must represent the same decimal value. Its binary value must not be a whole number in either 64-bit integer range: the reader compares an integer token against that exact binary value.

| Bound | Result |
| --- | --- |
| `0.1`, `1e20` | Accepted as `double` bounds |
| `1.00000000000000001` | Rejected: shortest text loses precision |
| `1e400` | Rejected: outside the range of `double` |
| `-9223372036854776000` | Rejected: rounds to −2⁶³, inside the signed integer range |

A `number` default such as `0.5` can initialize the field only if the shortest decimal text preserves its value and rounding does not change the constraint result. For example, `9007199254740993` loses precision, so the CLI omits the initializer and reports `metadata-loss`.

At run time, a value outside the range of `double` such as `1e400` fails anywhere in the document. Beyond the signed and unsigned 64-bit ranges, rounding can make a bound accept an integer the schema rejects. See [exceptions to the schema guarantees](schema-output.md#exceptions).

## Strings, enums and patterns

### String length

`minLength` and `maxLength` become `yyjson::min_length` and `yyjson::max_length`. Reads and validated writes count Unicode code points, not UTF-8 bytes. These settings apply to properties, array elements and map values.

Length bounds must be integers from 0 through 4294967295. A reversed interval or an `enum` with no permitted value stops generation. An out-of-range default produces `schema-quality`.

### String formats

By default, `format` on a string produces `yyjson::format("name")`: it documents the field without checking the value. Use `--formats=assertion` to emit `yyjson::format_assertion("name")` instead. The CLI checks string defaults, and the generated model checks strings on read and validation. A plain write still skips checks.

| Input | Names accepted with `--formats=assertion` |
| --- | --- |
| All four dialects | `date-time`, `date`, `time`, `ipv4`, `ipv6`, `uri`, `uri-reference`, `uri-template`, `json-pointer`, `relative-json-pointer` |
| JSON Schema 2020-12, OpenAPI 3.0 and 3.1 only | All of the above plus `duration`, `email`, `hostname`, `uuid` |

For example, a string with `format: email` generates an annotation in every dialect. In assertion mode draft-07 rejects that schema; the other three generate a check. Draft-07 and 2020-12 cite different rules for `email` and `hostname`.

Any other name, including `regex` or a custom format, stops generation in assertion mode. The CLI cannot use a [checker supplied by your C++ program](rules-formats.md#formats). Leave assertion mode off to keep such names as annotations. Neither mode supports `format` alongside `enum` or `const`, or on numeric fields.

### Literal values

Use `enum` for a nonempty list of distinct values and `const` for one value. OpenAPI 3.0 accepts only `enum`. The generated `yyjson::enum_` and `yyjson::const_` constrain reads and validated writes of properties, array elements, map values and supported union alternatives.

| Type | Allowed values |
| --- | --- |
| `string` | Strings without NUL characters. Do not combine `enum` or `const` with `pattern` or `format`. |
| `integer` | Signed 64-bit integers |
| `number` | Values a `double` preserves as written, including for integral literals. `9007199254740993` stops generation. |
| `boolean` | `true` or `false` |

The comparison uses JSON numeric equality: an integer `const: 2` accepts `2.0` but rejects `true`. `1` and `1.0` are duplicate `enum` values. Duplicates, `const` alongside `enum`, or bounds excluding every possible value stop generation. A default outside the permitted set produces `schema-quality`.

For a type list including `null` or a 3.0 `nullable: true` schema, `enum` must include `null` to admit it. A non-null `const` excludes it. In a [separate union with `null`](#two-branch-unions-with-null), the non-null branch's `enum` must omit `null`; the CLI adds `nullptr` to the generated values. This can leave `null` as the only possible value if the bounds exclude all other literals.

### Unions of string constants

For [alternatives on one string](#alternatives-on-one-string) in JSON Schema, the CLI preserves the operator. It does not convert to `enum` to bypass a branch limit.

Some other unions of constants do become string enums, for example in OpenAPI 3.1, with a single constant branch, or inside a union with `null`. Each branch can contain only `const`, `"type":"string"`, `title`, `description`, `$comment` and `examples`. The conversion removes duplicate `anyOf` constants and rejects duplicate `oneOf` constants. The string literal restrictions still apply.

### Pattern matchers

For a string property, array element or map value, `pattern` becomes `yyjson::pattern`. Supply a [specialization of `yyjson::pattern_matcher<>`](rules-formats.md#pattern-matcher) before the first read or validation of the type. Without it, compilation fails with a static assertion. A non-string pattern or a pattern containing NUL stops generation.

The CLI checks a string default with its **own** matcher. It uses ECMA-262 with the `u` flag for every input dialect. If your matcher uses a different dialect, a default the CLI accepts can fail at run time. For example, `^.$` matches `"é"` as one Unicode code point, but `std::regex` over UTF-8 bytes sees two bytes.

The CLI matcher does not handle lookaround, named groups, backreferences, `\p` or modifier groups. Its limits are 10000 states, 100 nested groups and 1000000 matching steps. A mismatch produces `schema-quality`. If the matcher cannot decide and the default passes the other constraints, generation stops. Remove the default or consider the trade-offs of `--no-pattern`.

### Omission of pattern checks { #dropping-pattern-checks }

`--no-pattern` removes pattern checks and the need for a C++ matcher. Each dropped pattern produces `accepts-invalid` for reads and `output-unchecked` for writes. Other constraints alone determine whether a default is usable, though a known pattern mismatch still produces `schema-quality`. For object keys this option can also change [which fields the CLI generates](#dropping-key-patterns).

Removing a pattern under `oneOf` can make two branches match instead of one. The reader would then reject a previously valid value. Generation stops unless a [required key separates the branches](#integer-range-and-oneof). The CLI does not analyze which strings a pattern accepts, so it can refuse even a redundant pattern. In [alternatives on one string](#alternatives-on-one-string), any branch pattern rules out `--no-pattern`.

## Arrays

An array with a single `items` schema becomes `std::vector<E>`. A scalar element's constraints go in `yyjson::items`. An inline object becomes a struct, for example `Root_tags_item` for elements of `Root`'s `tags` property. Elements can also be references, nested arrays or supported unions.

`minItems` and `maxItems` constrain length on read and validated write. Each must be an integer from 0 through 4294967295. Without a default, both models distinguish an absent array from `[]`. A nullable array and a nullable element each use `yyjson::nullable` at their own level.

### Missing or unsupported `items`

In JSON Schema and OpenAPI 3.1, omitting `items` gives `std::vector<yyjson::value>`. Within the supported subset it validates like `items: true`. In 2020-12 and OpenAPI 3.1, only the explicit keyword marks items as evaluated. The CLI does not support `unevaluatedItems`. OpenAPI 3.0 requires a schema object for `items`.

The CLI rejects `contains`, `prefixItems` and tuple `items`. Draft-07 `additionalItems` stops generation even without `items`.

An inline union element can be a [union with `null`](#two-branch-unions-with-null), a [union of distinct JSON types or tagged objects](#unions-and-tags), or a reference to a union type. JSON Schema also supports selected [object products and annotation wrappers](#object-products-in-json-schema) with `allOf`. An OpenAPI component or a definition in another file can itself be an array.

### Unique elements

`uniqueItems: true` generates `yyjson::unique_items`. Reads and validated writes reject equal elements. `false` adds no setting. Other values stop generation, even in unused definitions, except that draft-07 skips unused definitions.

Equality compares JSON values. Consider `[{}, {"a":false}]` when `a` defaults to `false`. Applying the default to the first object would make the elements identical. The read model therefore preserves absence for properties at **any depth** below a unique element. The CLI reports `metadata-loss` for the omitted defaults. The [check before writing](rules-checks.md#checking-a-value-before-writing) also considers the text the writer produces for a number.

For unconstrained elements, both omitted `items` and `items: true` inherit the numeric limits of `yyjson::value`:

| Input with `uniqueItems: true` | Generated reader | Arbitrary-precision validator |
| --- | --- | --- |
| `[18446744073709551616,18446744073709551617]` | Rejects: both round to the same value | Accepts |
| `[9007199254740993,9007199254740993.0]` | Accepts: only the decimal token rounds | Rejects |

## Container defaults and references

### Container initialization { #initializing-a-container }

Arrays accept `[]` and maps accept `{}` as defaults. Nullable containers also accept `null`. An empty container default initializes a nullable field to an empty container, not to `null`. Nonempty map defaults are unsupported.

A nonempty array default such as `["a","b"]` requires string, integer, number or boolean elements. The CLI accepts inferred scalar types and nullable scalars. It rejects other element types, including references and unions. The default must belong to the array itself: a nonempty array default on an enclosing `anyOf` or `oneOf` stops generation, and a default inside a branch does not initialize the union.

For example, an optional read-model field `std::vector<std::string> tags{"a","b"}` uses its initializer when the key is absent. A plain write omits that value. Add `yyjson::emit_defaults` to include a valid default. The [usual presence rules](#missing-keys-and-defaults) also apply to required fields and the write model.

### Validation of container defaults { #checking-a-container-default }

The CLI checks the elements, both length bounds and `uniqueItems` using exact decimal values. For integer elements, `[9007199254740993,9007199254740993.0]` violates uniqueness at generation time. A run-time read can round the second token and accept the array. Two identical integer tokens still fail.

*   **Invalid:** `minItems: 1` excludes `[]` and `minProperties: 1` excludes `{}`. The CLI reports `schema-quality`. An optional read-model field can retain the invalid initializer as a sentinel, which the writer omits even with `yyjson::emit_defaults`.
*   **Valid but unrepresentable:** `[9007199254740993]` loses precision for `number` elements. The CLI reports `metadata-loss` and omits the initializer. Neither schema direction includes a default the field cannot keep.

### Recursive references from array elements and map values { #referencing-elements-and-values }

An element or map value `$ref` back to an object still being generated becomes `yyjson::indirect<T>`. An empty array or map ends the recursion, so even a required container can refer back to its own object. A recursive element or value reference to another kind of type stops generation. Draft-07 requires a [named, non-nullable struct](#recursive-draft-07-definitions).

### Array element metadata { #array-element-metadata }

`yyjson::items` cannot hold a title, description, examples or default. The CLI drops these keywords on scalar elements and inner arrays and reports `metadata-loss` in both schema directions. The struct for an inline object element keeps its title, description and examples.

## Maps and object properties

### Predict the generated fields

| Object shape | Generated representation |
| --- | --- |
| Declared properties or `dependentRequired` entries | A struct with fields for the declared properties |
| Open struct | An additional map field `extra` marked `yyjson::extra_keys` for otherwise unmatched keys |
| Closed struct (`additionalProperties: false`) | No `extra` field. The reader rejects unmatched keys. |
| No declared properties, required keys, dependencies or patterns, and not closed | A map, by default `std::map<std::string, V>` |
| Key patterns | A [map with a key constraint](#restricting-map-keys) or a [struct with pattern fields](#routing-keys-to-pattern-fields) |

An empty `properties: {}` or `required: []` does not prevent a map. In 2020-12 and OpenAPI 3.1 the same holds for `dependentRequired: {}`.

`additionalProperties` supplies `V` for both maps and `extra`, just as `items` supplies an array element type. If absent, `true` or `{}`, it gives `yyjson::value`. An inline object can give a struct such as `Root_labels_value` for the values of `Root`'s `labels` property. Constraints on scalar values go in `yyjson::additional_properties`.

A named map (component, 2020-12 `$defs` entry or JSON Schema root) becomes a transparent struct with one field, `value`. So does an inline map alternative in a union of objects. A nullable map uses `yyjson::nullable`; without a default, an optional nullable map distinguishes absence, `null` and `{}` in both models.

Map values have the same restrictions as array elements. Where the value settings cannot hold a title, description, examples or default, the CLI reports `metadata-loss` for both schema directions. An inline map inside an array or another map also loses its own title, description and examples. The CLI rejects `unevaluatedProperties`.

### Choose a map container { #choosing-the-map-container }

`--map` selects the container for maps, including `yyjson::extra_keys`. It does not change validation or the regenerated schemas. The writer emits extra keys after the declared fields.

| Option | Key order on write | Requirements |
| --- | --- | --- |
| `--map=std::map` (default) | Ascending | C++20 |
| `--map=std::unordered_map` | Unspecified | C++20 |
| `--map=std::flat_map` | Ascending | C++23 and a standard library with `<flat_map>`; otherwise the generated header issues `#error`. |

For `std::flat_map` with `bool` values, the generator uses `std::deque<bool>` for storage to meet the random-access container requirements without relying on the `std::vector<bool>` specialization.

### Restrictions on map keys { #restricting-map-keys }

JSON Schema and OpenAPI 3.1 support two ways to restrict keys in an otherwise keyless map. Declare `type: object` or list `object` and `null`. For example, these two schemas both require every key to start with `x-` and every value to be a string:

```json
{
  "type": "object",
  "patternProperties": {"^x-": {"type": "string"}},
  "additionalProperties": false
}
```

```json
{
  "type": "object",
  "propertyNames": {"pattern": "^x-"},
  "additionalProperties": {"type": "string"}
}
```

In the first form, the **single** pattern supplies the value schema. In the second, `propertyNames` contains only `pattern` and `additionalProperties` may be absent, `true` or a schema.

Both generate `yyjson::property_names(yyjson::pattern(...))`. Reads and validated writes check each key with your [pattern matcher](rules-formats.md#pattern-matcher). Export uses `propertyNames` and `additionalProperties` for both forms.

`propertyNames: {"type":"string"}` adds no constraint because JSON keys are strings. The CLI drops it even alongside `properties` or the first form above. Beside `$ref`, 2020-12 and OpenAPI 3.1 reject it; draft-07 and OpenAPI 3.0 ignore it. Other uses of `propertyNames` stop generation. OpenAPI 3.0 supports neither `propertyNames` nor `patternProperties`.

Key patterns cannot contain NUL. Each `patternProperties` value must be a schema object or `true`, never `false`.

### Route keys to fields by pattern { #routing-keys-to-pattern-fields }

!!! warning "Check for missing pattern fields in headers generated by 2.6.0"

    The 2.7.0 CLI fixes this problem. **Updating the library does not change existing headers.** [Regenerate each model and rebuild your program](upgrade-27.md#regenerate-headers).

    With GCC 15.2.0 on Linux, the 2.6.0 Release CLI (`-O3 -DNDEBUG`) generated only `extra` for the schema below. Both `--model=read` and `--model=write` exited successfully without a warning, even with `--warnings-as-errors`. The Debug CLI emitted both `yyjson::pattern_properties` annotations.

    ```json
    {
      "type": "object",
      "patternProperties": {
        "^x-": {"type": "string"},
        "name$": {"type": "string"}
      }
    }
    ```

    `{"x-name":1}` violates both string constraints. The generated read model without the pattern fields accepted it, and `write` with `with_validation` wrote it back. Check the generated annotations and test a value that should fail before relying on the model. The [single-pattern closed map](#restricting-map-keys) retained its key check in both builds.

A special case needs no key check. If `.*` or `""` is the only pattern, the object has no declared properties, required keys or dependencies, and `additionalProperties` is not `false`, **every key matches**. The result is a map whose value type comes from that pattern.

No key reaches `additionalProperties`, so the CLI drops that schema. A `title`, `description`, `examples`, `default` or `$comment` anywhere in it produces `metadata-loss` for both schema directions. The CLI does not treat `.`, `.+` or `^.*$` as universal: `.` misses the empty key, and `^.*$` misses a key ending in a newline.

Other supported combinations produce a struct. Each pattern adds a map field (`pattern1`, `pattern2`, …) with `yyjson::pattern_properties` in document order, after the declared properties. Each map gets its value type from its pattern's schema. The reader checks **every matching pattern**, but stores the key only once:

1.  A declared key goes into its declared field.
2.  An undeclared key matching one or more patterns goes into the first matching pattern field.
3.  Any other key goes into `extra` if the object is open. Otherwise the reader rejects it.

For example, `x-name` matches both `^x-` and `name$`. If `x-name` is undeclared and `^x-` comes first, the first map stores the value, but both value schemas must accept it.

Validated writes check keys and values the same way; plain writes do not. The regenerated schema has both `properties` and `patternProperties`, with `properties: {}` when there are no declared properties. A struct supports at most 64 pattern fields. Without C++26 reflection, all fields together, including pattern fields and `extra`, must fit within 100 fields.

### Overlapping properties and patterns

When a pattern can match a declared property, omitting a field equal to its default may change whether the object satisfies the pattern's schema. The generator preserves absence for affected optional fields by using `std::optional` without the default. This extends to defaults nested inside the property's value, including through `$ref`. Each omission produces `metadata-loss`.

The CLI uses its own matcher to decide whether a key can match. If the result is uncertain, it assumes a match. It also assumes a match for keys outside printable ASCII or patterns outside this common subset:

*   All pattern characters are printable ASCII.
*   A backslash precedes one of `dDwWsSbB` or a non-alphanumeric character.
*   The pattern contains neither `[^]` nor `[` followed by `:`, `.`, `=` or `]`.

Your matcher must agree with ECMA-262 on this subset. The libstdc++ implementation of `std::regex` agreed in tests with random keys and patterns; this does not guarantee agreement for other engines.

A successful read can still fail a validated write. Rounding to `double` can change whether a value satisfies a pattern's schema. Patterns also check every occurrence of a repeated key, while the field stores only one value. See [keys that a pattern matches](validation.md#keys-that-a-pattern-matches) and [schema exceptions](schema-output.md#exceptions).

### Omission of key patterns { #dropping-key-patterns }

`--no-pattern` drops the key constraint on a single-pattern map. A universal map already has no pattern to check, so it keeps its value type.

For a struct with pattern fields, dropping the patterns also drops their value schemas. Without declared properties or `dependentRequired` entries the result is a map of `yyjson::value`. Otherwise the struct keeps its declared fields and gains an `extra` map of `yyjson::value`. Both forms keep `minProperties` and `maxProperties`.

Each dropped pattern produces `accepts-invalid` for reads and `output-unchecked` for writes. The same warnings apply to a dropped `additionalProperties: false` or a dropped `additionalProperties` schema containing a keyword other than `$comment`.

### Dependencies and property counts

A `required` key must have a declared property, even if a pattern matches it. In 2020-12 and OpenAPI 3.1, `dependentRequired` can require additional keys when a trigger key is present. An entry requiring no key other than itself has no effect and is dropped. Optional fields participating in a dependency preserve absence. In a closed object, each key named by a remaining dependency must be declared or match a pattern.

`minProperties` and `maxProperties` become `yyjson::min_properties` and `yyjson::max_properties` on a struct or map. Reads and validated writes check both bounds. The reader counts [JSON object members](validation.md#the-number-of-members-of-a-struct), including a member with `null`.

Each bound must be an integer from 0 through 4294967295. Reversed bounds stop generation. The CLI rejects these keywords on an untyped object, a union or a string. Beside `$ref`, 2020-12 and OpenAPI 3.1 reject them; draft-07 and OpenAPI 3.0 ignore them.

A struct with `minProperties` writes every field that has a value, even one equal to its default. The read model therefore leaves missing optional fields absent and reports `metadata-loss` for each discarded default. `maxProperties` alone does not remove defaults.

## Unions and tags

Use `anyOf` for one or more matching branches and `oneOf` for exactly one. The generated type depends on how the branches can be distinguished.

| Branches | Representation |
| --- | --- |
| One non-null schema and `null` | [`yyjson::nullable<T>`](#two-branch-unions-with-null) |
| Distinct JSON types or tagged structs | `yyjson::any_of_variant` or `yyjson::one_of_variant` |
| Different required keys on one JSON Schema object | [One struct with key checks](#alternatives-of-required-keys) |
| Different constraints on one JSON Schema string | [One `std::string` with branch checks](#alternatives-on-one-string) |

### Distinct JSON types

Properties, array elements, map values and nested alternatives can use unions of distinct JSON types. The CLI distinguishes `null`, `boolean`, `object`, `array`, `string` and `number`. `integer` counts as `number`. An alternative with settings uses `yyjson::alt`.

For example, `{"anyOf":[{"type":"string","minLength":1},{"type":"integer"}]}` becomes `yyjson::any_of_variant<yyjson::alt<std::string, yyjson::min_length(1)>, std::int64_t>`. Only one branch can match any given value, so replacing `anyOf` with `oneOf` changes the variant but not the accepted JSON. The C++ range still applies: `9223372036854775808` fails the integer branch.

A branch can be nullable through a type list, OpenAPI 3.0 `nullable: true` or a union with `null`. It can also be another disjoint union or a `$ref`. Unless a supported tag or a special form above separates the branches, the first repeated JSON type stops generation. An indeterminate type such as `{}` or a cycle of unions also stops generation.

### Tagged objects

Object branches may share a required string property if its value distinguishes them. Each branch must generate a struct with `type: object`, inline or by a supported `$ref`. Give the tag a different string `const` or single-value string `enum` in each struct. OpenAPI 3.0 supports only `enum`. A tag made optional by the common model cannot distinguish branches.

Each struct keeps the tag as a `std::string` field. The variant retains the input operator, and reads and validated writes check the whole branch. An OpenAPI `discriminator` is a hint: the CLI checks its shape but does not use its mapping to select a branch. It omits the hint from both regenerated schemas and reports `metadata-loss`.

To admit `null`, wrap the tagged union and `{"type":"null"}` in a separate two-branch union. The result is `yyjson::nullable<Variant>`.

### Union defaults and annotations

The outer `default` selects a branch by JSON type. Generation stops if no branch accepts that type. A field can start in the selected alternative, for example `yyjson::any_of_variant<std::string, std::int64_t> x{std::in_place_index<1>, 3}`.

The CLI rejects a struct default and a nonempty array or map default on the union itself, even if an array branch supports a nonempty default. Other defaults follow the selected field type's rules. A default violating the branch constraints produces `schema-quality`.

Only `title`, `description`, `$comment`, `default` and `examples` can accompany the operator in these unions. A field keeps the outer title, description and examples; array elements and map values lose them. Each alternative normally keeps its own title, description, `$comment` and examples as a field would.

The CLI drops outer and nested union comments, a `$comment` beside an alternative's `$ref` and each alternative's `default`. It reports `metadata-loss` for both schema directions. An invalid branch default also produces `schema-quality`.

A component or a definition in another file can wrap a union in a transparent struct with one field, `value`. A 2020-12 root or local `$defs` entry must instead be an object or [alternatives on one string](#alternatives-on-one-string).

## Combine object and string schemas { #combining-object-and-string-schemas }

### Combine JSON Schema objects with `allOf` { #object-products-in-json-schema }

For JSON Schema 2020-12 and draft-07, `allOf` can combine objects into one struct. Give each object operand `"type": "object"`, either inline or through a reference to a named definition in the same document. Together, the operands and the outer object must declare at least one property and every name in `required`.

Each object with `"additionalProperties": false` must list **all** the properties in its own `properties`, including optional ones. This rule also applies to the outer object. To list a property that another object defines, use `{}` or `true` for its schema. Only one declaration of each property can supply constraints or annotations.

For example, the second operand below must list `id`. Without that declaration it would forbid `id`, even though the first operand requires it.

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "allOf": [
    {"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]},
    {"type": "object", "properties": {"id": {}, "name": {"type": "string"}}, "additionalProperties": false}
  ]
}
```

If any object is closed, the generated struct rejects unknown keys on read. Otherwise it keeps them in one `yyjson::extra_keys` field. Both schema directions describe the flat object and preserve whether it is closed.

An annotation-only operand can accompany a typed schema or a single local reference. Supported annotations are `title`, `description`, `$comment` and `examples`. The CLI reports `metadata-loss` at each annotation it omits from the generated schemas. A reference does not change the original definition.

Generation stops if a closed object excludes a property that another object declares. The CLI also rejects a schema-valued `additionalProperties`, `patternProperties`, `unevaluatedProperties`, a nested resource or a composition cycle. This subset excludes conditionals and OpenAPI documents.

### Alternatives of required keys

A JSON Schema object with declared properties can have one `oneOf` or `anyOf` with one to 16 branches. Each branch must list distinct declared keys in a nonempty `required` array. Its `properties` entries can only give `{}` or `true` for declared keys. The CLI reports branch annotations that it cannot keep. It rejects other branch constraints.

Each key can use up to 254 UTF-8 bytes. Each branch has 256 bytes for the keys and their lengths. A length takes one byte for a key shorter than 128 bytes and two bytes otherwise.

Each branch matches when the object contains all its keys. An explicit `null` counts as present if the property schema accepts it. For optional keys in these lists, the generator preserves absence even when the schema gives a default. `oneOf` counts identical branches separately. `anyOf` accepts one or more matches. Both generated schemas keep the operator and its required lists.

### Alternatives on one string

The CLI can use one `std::string` for two to 16 `oneOf` or `anyOf` branches in a JSON Schema. Give the outer schema `"type": "string"`, or make each branch imply that type. A string `const`, an `enum` of strings, or `"type": "string"` implies the type. `pattern` and length bounds alone do not.

A branch can constrain the string with `const`, `enum`, `minLength`, `maxLength` or `pattern`. The [scalar rules](#literal-values) still apply: do not combine a pattern with literal values in the same branch. Each branch can contain up to 16 literals. The pattern or all the string literals in one branch can occupy at most 256 UTF-8 bytes. If any branch uses `pattern`, the CLI rejects `--no-pattern`.

The generated schemas keep the counting operator. For example, `"rose"` matches both `{"enum":["red","rose"]}` and `{"minLength":4}`. Thus `anyOf` accepts `"rose"` and `oneOf` rejects it.

The limits also apply when every branch contains a string `const`. The CLI counts duplicate branches separately. It drops branch annotations such as `title` and `description` and reports `metadata-loss`, even when it converts a union to `enum`.

## References and annotations

### Reference resolution { #resolving-a-reference }

For 2020-12 and OpenAPI, relative paths start in the directory of the document containing the `$ref`. Use a file as the entry point for external references. The CLI never fetches a URL. A 2020-12 entry with a root `$id` cannot reference another document.

See the [multi-file example](schema-codegen.md#resolve-references-across-files) and [file and identifier restrictions](schema-cmake.md#references-to-other-files). Draft-07 uses [registered resources](#register-draft-07-resources) instead.

The input dialect also determines whether you can annotate a reference:

| Input | Siblings of `$ref` |
| --- | --- |
| Draft-07 or OpenAPI 3.0 | Ignored, including `default` and `$comment`. |
| 2020-12 or OpenAPI 3.1, property | The field can retain `title`, `description`, `examples`, `$comment` and `deprecated`. A sibling `default` stops generation. |
| 2020-12 or OpenAPI 3.1, other position | `title`, `description`, `examples`, `deprecated` and `default` stop generation, including on elements, map values, alternatives and the root. A supported `$comment` is dropped. |

Property annotations do not change the definition's own annotations. If the reference names a union, the regenerated schema can describe the union inline rather than using `$ref`.

### Examples and comments

JSON Schema and OpenAPI 3.1 support an `examples` array where a schema can have a title. An example can be any JSON value; it need not satisfy the schema and does not affect validation. The CLI preserves examples in both regenerated schemas, unlike [handwritten `yyjson::examples`](schema-customization.md#metadata), which the library checks when exporting.

The CLI normalizes numbers, so `1.0` becomes `1`. The [representation limits for `yyjson::value` defaults](#invalid-or-unrepresentable-defaults) apply to every example. One duplicate key, unrepresentable number or value nested more than 100 levels deep causes the entire array to be dropped. The CLI reports `metadata-loss` for both schema directions.

Non-struct elements and map values lose their examples. In a nullable object type list, the struct keeps the examples and title. Draft-07 has a further restriction for a [nullable reference to a union](#draft-07-input).

In JSON Schema and OpenAPI 3.1, `$comment` must be a string. It changes neither the C++ type nor validation. A value schema containing only `$comment` accepts any value, like `{}`.

*   Structs and properties retain comments, subject to the rules for `$ref` above.
*   A non-struct array element or map value loses its comment. A union normally loses its comment, except that a [union with `null`](#two-branch-unions-with-null) keeps the outer comment on its field.
*   Dropped comments produce `metadata-loss` for both schema directions. OpenAPI 3.0 rejects `$comment` and `examples` in a Schema Object; it ignores siblings of `$ref`.

### Property deprecation { #deprecating-a-property }

`deprecated` must be a boolean on a property. For `true`, the CLI generates `yyjson::deprecated` and both schema directions retain `"deprecated":true`. For `false`, the CLI omits the keyword and reports `metadata-loss` in both directions. The CLI rejects `deprecated` on elements, map values, alternatives, definitions and the root. The [reference rules](#resolving-a-reference) apply beside `$ref`.

### Unknown keywords and vocabularies

The distinction between **unknown** and **unsupported** matters when a schema contains extensions:

*   An unknown keyword such as `markdownDescription` or `x-taplo` normally produces `unknown-keyword`. The CLI ignores the value without traversing it. A `$ref` into that value fails; an `$id` or `$anchor` inside it has no effect. Use `--warnings-as-errors=unknown-keyword` to fail on these warnings.
*   In OpenAPI 3.0 only `x-` extensions qualify for this treatment, except that siblings of `$ref` are ignored. In a JSON Schema [object product](#object-products-in-json-schema), an unknown keyword directly on an object operand stops generation.
*   A known keyword in an unsupported position stops generation. That includes keywords from the wrong dialect, such as `nullable` in 2020-12 and `prefixItems` in draft-07.

The CLI rejects `$vocabulary` at the entry root and at the root of a file selected as a whole by `$ref`. If a 2020-12 or OpenAPI 3.1 reference selects a **definition** in another file, the CLI inspects that file's root vocabulary declaration. It rejects required vocabularies unknown to both 2019-09 and 2020-12.

Even with `--formats=assertion`, the CLI rejects a required 2020-12 `format-assertion` vocabulary or a required 2019-09 `format` vocabulary. The option enables only the [listed string checks](#string-formats).

## Draft-07 input

Set `"$schema":"http://json-schema.org/draft-07/schema#"` at the document root. The final `#` is optional. Without a dialect declaration the CLI assumes 2020-12. For a draft-07 file named `metadata.json`, for example:

```sh
cpp-yyjson-codegen metadata.json --root-name Metadata --model=write -o metadata.hpp
```

### Supported shapes

The root can be an object, [alternatives on one string](#alternatives-on-one-string) or a reference to a definition of either kind. A general union cannot be the root.

*   Scalar properties support `string`, `integer`, `number`, `boolean` and `null`. The [type inference and default rules](#scalar-types-and-defaults), signed 64-bit integer bounds, number bounds, string length bounds, patterns, enums and constants follow 2020-12. The [asserted string formats](#string-formats) form a smaller set.
*   A property, `items` schema, `additionalProperties` schema or definition can list one type and `null`, for example `["string","null"]` or `["null","object"]`. The CLI wraps the type in `yyjson::nullable`. Other type lists stop generation. These positions also support [unions with `null`](#two-branch-unions-with-null), [disjoint types and tagged objects](#unions-and-tags).
*   A `$ref` to a union of distinct JSON types can appear beside `null`. The outer schema permits only `null` as a default and cannot have `examples`. The field inherits the definition's title, description and examples. An outer title or description overrides the inherited one.

### Object and container fields

An inline object with declared properties generates its own struct, such as `Root_child` for the `child` property of `Root`. Nested objects support the same object keywords as the root except `$id`, `definitions` and `$defs`. They can use `required`, `additionalProperties`, titles and descriptions. An open object keeps unknown keys in a map marked `yyjson::extra_keys`.

All references to the same struct definition share a type named after the definition key. An optional struct field uses `std::optional`; omission alone does not allow `null`. A struct default is unsupported, except for `null` on a nullable struct. The CLI rejects unsupported `propertyNames` constraints alongside declared properties.

Objects without declared properties follow the [map rules](#maps-and-object-properties). A map definition is copied into each referring property. [Array elements](#arrays) can have scalar, object or array schemas, a schema with no type or a reference to a definition. [Container defaults](#container-defaults-and-references) follow the shared rules.

For an element reference, the CLI copies a scalar, array or map definition into the element settings. It drops a scalar definition's title, description, examples and default. It also drops the title, description and examples of referenced arrays, maps and unions of distinct JSON types. Each dropped annotation produces `metadata-loss`.

### References to local definitions { #referencing-local-definitions }

Use `{"$ref":"#/definitions/Count"}` to refer to an entry in the root `definitions` object. Draft-07 does not define `$defs`, but a JSON Pointer can select a root entry such as `#/$defs/Count`. A selected entry follows the `definitions` rules. The CLI does not check unused `$defs` entries. Identical names in the two objects identify separate types.

The last definition in a chain supplies the type, constraints, annotations and default. Draft-07 ignores siblings of `$ref`, including `default` and `$id`. For optional fields the write model still distinguishes an absent value from an explicit default.

A root reference such as `{"$ref":"#/definitions/Config"}` also ignores its siblings, including `$id`. Without `--root-name`, the CLI still derives the C++ root name from the entry's `title`. The shape of the referenced definition determines how the name appears:

| Target | Generated root |
| --- | --- |
| Object with declared properties | Alias for the struct named after the definition key |
| Map | Struct with the root name, just like a map root |
| Alternatives on one string | Transparent struct with the root name |

### Register draft-07 resources

Register a retrieval URI and local JSON file for each external document. For example, a property referencing `https://schemas.example/limits#/definitions/Count` can use:

```sh
cpp-yyjson-codegen metadata.json --resource https://schemas.example/limits local/limits.json -o metadata.hpp
```

Repeat `--resource URI FILE` for each resource. The CLI loads **every** registered file, even unused ones. Each must contain a JSON object and may omit the draft-07 declaration. Registration works with the entry schema on standard input. The CLI does not search for other files or fetch URLs.

1.  Use absolute retrieval URIs and root `$id` values, with no fragment or an empty fragment.
2.  For a relative reference, the current document's root `$id` is the base. A registered document without `$id` uses its retrieval URI. An entry without `$id` or with a root `$ref` has no base. Use absolute or fragment-only references there.
3.  Match the registered URI spelling. The CLI resolves `.` and `..` path segments but preserves percent escapes in the resource URI.
4.  Select a top-level `definitions` or `$defs` entry by JSON Pointer. Anchors, document-root targets and alias-only cycles stop generation. A reference chain can contain at most 100 references.

Registration rejects duplicate retrieval URIs, identifiers shared by different files, registered files with a root `$ref` and nested `$id` keywords in schema positions. Without registration, nested identifiers on the reference path still stop generation.

A regenerated JSON Schema uses 2020-12. It omits the entry's `$id` and reports `metadata-loss` in both schema directions. An entry with a root `$ref` gives no such report because draft-07 ignores its `$id`.

### Recursive draft-07 definitions

A `$ref` can point back to a named, non-nullable struct `T` that the CLI is still generating. An optional property then uses `std::optional<yyjson::indirect<T>>`. An array item or map value uses `yyjson::indirect<T>`, even inside a required container. This includes values of `additionalProperties` and supported `patternProperties` in a struct.

The reference **closing** the cycle determines whether generation succeeds. Suppose `A` has an optional `B`, and `B` has a required `A`. Starting at `A` fails at the required property. Starting at `B` succeeds because the optional property closes the cycle.

A direct union alternative, including a reference beside `null`, cannot close a cycle. A back-reference to a nullable struct or an array, map or union definition under expansion also stops generation.

Draft-07 allows 100 levels of nested properties, `items` schemas, `additionalProperties` objects and union alternatives, including the non-null branch beside `null`. The limit on alias chains is separate.

## Nesting depth

For 2020-12 and OpenAPI, generated types may nest at most 100 levels below the root or each component. Deeper input stops generation with `schema nesting exceeds 100 levels`. For draft-07, see [recursive definitions](#recursive-draft-07-definitions).

*   A property, `items` schema, `additionalProperties` object or `patternProperties` value adds one level. So does each `anyOf` or `oneOf` alternative and each `$ref`. Each use of a shared component or `$defs` entry counts at the depth of that use.
*   String constant branches add one level when the CLI retains `oneOf` or `anyOf`, but none when it converts the union to `enum`.
*   A `$ref` that becomes `yyjson::indirect` adds no levels.

In a cycle, traversal order determines which reference becomes `yyjson::indirect`. OpenAPI generation starts at each unreached component in name order. JSON Schema 2020-12 generation starts at the root. Property names and the order of union alternatives also affect traversal, so renaming a property can change the result.

## Compiler limits

The default header targets C++20. `--cpp26` requires compiler support for C++26 annotations, and [`std::flat_map`](#choosing-the-map-container) requires C++23 library support. Patterns need a [matcher in the consumer](#pattern-matchers).

Text such as a pattern, title, description, key or default becomes a string literal. To avoid MSVC error `C2026` for literals longer than 16380 single-byte characters, the CLI splits long text into adjacent literals of at most 1024 characters. For split text or any text containing NUL it emits `std::string_view` or `std::string` with an explicit byte count. Before C++26 this avoids copying long text one character at a time during constant evaluation.

Other compiler limits can still affect generated headers:

| Toolchain | Limit to check |
| --- | --- |
| Clang with `-pedantic-errors` | One text longer than 65536 bytes can trigger `-Woverlength-strings`. |
| GCC | The library reads field keys and `enum` values byte by byte during constant evaluation. A value longer than 262144 bytes can reach the default `-fconstexpr-loop-limit`. |
| Clang 17–21 with libstdc++ 15 | With the default bracket depth of 256, a generated `oneOf` or `anyOf` of 300 tagged alternatives exceeds the fold-expression limit in `std::variant`. |
