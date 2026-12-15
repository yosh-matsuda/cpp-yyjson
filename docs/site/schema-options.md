# OpenAPI, options and limits

## OpenAPI and schema collections

Use `yyjson::schema_collection` to build the `components/schemas` object of an [OpenAPI 3.1 document](schema-export.md#build-openapi-31-components). A collection exports schemas; to read an existing 3.0 or 3.1 document, use the [code generator](schema-codegen.md#openapi-component-schemas).

*   The constructor takes the read policies, `yyjson::emit_defaults`, a dialect and `yyjson::schema_collection::options`. The read policies apply to the read schemas, and `yyjson::emit_defaults` applies to the write schemas. The default dialect is OpenAPI 3.1, and the default prefix of `$ref` is `#/components/schemas/`.
*   `add<T>()` adds the read schema of `T`. `add<T>(yyjson::write_direction)` adds the write schema. In a template, write `c.template add<T>()`.
*   `build()` returns a `result`. `result::schemas()` contains all definitions, including dependencies, without `$schema`. `result::schema<T>()` returns the schema for an explicitly added type and direction, usually a `$ref`.
*   Looking up a type or direction you did not add throws `std::logic_error`. In the example below, `Marker` refers to `Point` in both directions, but the collection registers `Point` explicitly only for output.
*   When the read and write schemas of a type differ, the definitions are `Name-Input` and `Name-Output`. When they are the same, the type has one definition.

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};

struct Marker
{
    std::string label;
    Point at;
    int size = 1;
};

template <>
inline constexpr auto yyjson::annotations<Point> = yyjson::annotate(yyjson::schema_name("Point"));
template <>
inline constexpr auto yyjson::annotations<Marker> =
    yyjson::annotate(yyjson::schema_name("Marker"), yyjson::field("size", yyjson::default_));

const auto collected = yyjson::schema_collection(yyjson::emit_defaults)
                           .add<Marker>()
                           .add<Marker>(yyjson::write_direction)
                           .add<Point>(yyjson::write_direction)
                           .build();
collected.schema<Marker>().write();
// -> {"$ref":"#/components/schemas/Marker-Input"}
collected.schema<Marker>(yyjson::write_direction).write();
// -> {"$ref":"#/components/schemas/Marker-Output"}
collected.schemas().write();
// -> {"Marker-Input":{"type":"object","properties":{"label":{"type":"string","default":""},
//       "at":{"$ref":"#/components/schemas/Point","default":{"x":0,"y":0}},
//       "size":{"type":"integer","format":"int32","minimum":-2147483648,"maximum":2147483647,"default":1}},
//       "required":["label","at"]},
//     "Marker-Output":{..., "required":["label","at","size"]},
//     "Point":{"type":"object","properties":{"x":{"type":"integer","format":"int32",...,"default":0},
//       "y":{"type":"integer","format":"int32",...,"default":0}},"required":["x","y"]}}
collected.schema<Point>();
// throws std::logic_error: yyjson::schema_collection::result::schema: Point was not added for read
```

`yyjson::emit_defaults` changes only the write schemas. Thus `Marker` has two definitions, and `Point` has one.

## Options

`yyjson::schema_options` sets the options of `json_schema`:

| Member | Default | Effect |
| --- | --- | --- |
| `id` | empty | The `$id` of the schema. An empty `id` gives no `$id`. |
| `ref_prefix` | `"#/$defs/"` | The prefix of each `$ref` to a definition. The definitions stay in `$defs`. |

```cpp
yyjson::json_schema<shop::Item>(yyjson::schema_options{.id = "https://example.com/item.json"});
```

`yyjson::schema_collection::options` has the member `ref_prefix`, with the default `"#/components/schemas/"`.

## Formats

The dialect decides `$schema` and the `format` of number types:

| Dialect | `$schema` | `format` of a number type |
| --- | --- | --- |
| `yyjson::json_schema_2020_12` (default of `json_schema`) | `https://json-schema.org/draft/2020-12/schema` | none |
| `yyjson::openapi_3_1` (default of `schema_collection`) | none | `int32` for an integer type up to 31 value bits, `int64` up to 63 value bits, none for `std::uint64_t`. `float` for `float`, `double` for `double`. |

Both `yyjson::format("name")` and `yyjson::format_assertion("name")` export `"format": "name"`. Only `format_assertion` checks the string in C++. An external validator sees no distinction and may check both or neither. See [exceptions](schema-output.md#exceptions).

When generating C++ from a schema, `--formats=assertion` accepts a [dialect-specific list of string formats](schema-input.md#string-formats). It does not enable numeric formats such as `int64`.

## Limits

*   The library writes JSON Schema 2020-12 and the schema objects of OpenAPI 3.1 only.
*   Metadata is not allowed on an element, a key or a subschema.
*   The library does not change a `$ref` in a [declared schema](schema-customization.md#declared-schemas).
*   The C++ library does not load schemas at run time. [Build the CLI](schema-codegen.md#build-the-cli) to generate C++ types before compilation.

## Errors

`json_schema` and `build()` throw `std::invalid_argument` in these cases:

*   The read rejects an example. The message is like `json_schema: the example "x" of Bad::a is not read: expected an integer, got a string; reading int`.
*   A declared schema is not a JSON object or a boolean. The message is like `json_schema: the yyjson::schema of Bad2::a is not an object or a boolean`.
*   The text of `yyjson::schema_extend` is not a JSON object. The message is like `json_schema: the yyjson::schema_extend of X1::a is not an object`.
*   The text of a declared schema is not JSON. The message is like `json_schema: the yyjson::schema of X3::a is not JSON: Read JSON error: unexpected end of data at line 1, column 2, pos 1`.
*   A field with `yyjson::adjacent_tag` has `yyjson::examples`. The message is like `json_schema: the example 1 of AT::v is not read: a field with yyjson::adjacent_tag reads its tag beside the value`.
*   A [caster](schema-customization.md#casters) converts a value that holds its own type again. The message is like `json_schema: the caster of T converts a value that holds the type again, which has no name in $defs`.
*   Two types have the same name. The message is like `json_schema: t1::Same and t2::Same have the same yyjson::schema_name "Same"`.

These are compile errors:

*   A read policy with `yyjson::write_direction`, or `yyjson::emit_defaults` without it.
*   `yyjson::write_direction`, `yyjson::emit_defaults` or `yyjson::schema_options` twice, or two dialects.
*   A character other than `[A-Za-z0-9._-]` in `yyjson::schema_name`, or `yyjson::schema_name` on a field.
*   `yyjson::schema` and `yyjson::schema_extend` on the same field, type or `yyjson::alt` alternative.
*   Metadata on a position that [does not take it](schema-customization.md#metadata).
