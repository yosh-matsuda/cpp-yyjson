# Schema rules and guarantees

The C++ library derives a schema from a type and its [annotations](rules-fields.md#annotations). The [read and write schemas](schema-overview.md#read-or-write) answer different questions: what can a sender supply, and what can a recipient expect?

## JSON Schema

| Call | Guarantee, subject to the [exceptions](schema-output.md#exceptions) |
| --- | --- |
| `yyjson::json_schema<T>()` | If JSON satisfies this schema, `yyjson::read<T>` accepts it with the same policies. The reader can accept more. |
| `yyjson::json_schema<T>(yyjson::write_direction)` | If `yyjson::validate` accepts the value, `yyjson::write` produces JSON that satisfies this schema with the same write options. A plain write does not validate. |

Include `cpp_yyjson_schema.hpp` (it includes `cpp_yyjson.hpp`). The result is a [`yyjson::object`](api-mutable.md#yyjsonobject); call its `write()` member for the schema text. See the [runnable export example](schema-export.md).

`json_schema<T>` exports [JSON Schema 2020-12](https://json-schema.org/draft/2020-12) by default. Pass `yyjson::openapi_3_1` for an OpenAPI 3.1 Schema Object or use [`yyjson::schema_collection`](schema-options.md#openapi-and-schema-collections) for `components/schemas`. Draft-07 and OpenAPI 3.0 are [CLI input dialects](codegen-cli.md#supported-input-and-limits) only.

## Detailed rules

*   **Interpret an exported schema:** [definitions](schema-output.md#generating-a-schema), [directions and policies](schema-output.md#read-and-write-schemas), [required keys and defaults](schema-output.md#required-keys-and-defaults), [guarantees and exceptions](schema-output.md#what-the-schema-guarantees).
*   **Customize the output:** [type names](schema-customization.md#names-of-types), [metadata](schema-customization.md#metadata), [declared schemas](schema-customization.md#declared-schemas), [options](schema-options.md#options) and [formats](schema-options.md#formats).
*   **Check a type mapping:** [variants](schema-customization.md#variants), [casters](schema-customization.md#casters) and [`yyjson::matches<T>`](schema-customization.md#yyjsonmatchest).
*   **Diagnose export failures:** [limits](schema-options.md#limits) and [errors](schema-options.md#errors).

To generate C++ types from a schema, [build the CLI](schema-codegen.md#build-the-cli) or [generate a header with CMake](schema-cmake.md#generating-a-header-with-cmake). The input rules cover [JSON Schema 2020-12](schema-input.md#generating-types-from-json-schema), [draft-07](schema-input.md#draft-07-input) and [OpenAPI](schema-input.md#generating-types-from-openapi).
