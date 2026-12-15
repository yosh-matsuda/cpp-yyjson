# JSON Schema and code generation

Start with the definition you maintain.

| What you have | What you can generate |
| --- | --- |
| A C++ type and its annotations | [JSON Schema 2020-12](schema-export.md) |
| Several C++ types | [OpenAPI 3.1 schema components](schema-export.md#build-openapi-31-components) |
| JSON Schema 2020-12 or draft-07 | [A C++ header with types and annotations](schema-codegen.md#json-schema-input) |
| OpenAPI 3.0 or 3.1 | [C++ types for the component schemas](schema-codegen.md#openapi-component-schemas) |

Export uses only the C++ library. To generate C++, [build the optional CLI](schema-codegen.md#build-the-cli) and give it JSON ([convert YAML first](schema-codegen.md#convert-yaml-to-json)). Compile the generated header into your program. There is no schema to load at run time.

## Read and write models { #read-or-write }

The direction depends on whether **your program** reads or writes JSON. A client writes a request that a server reads. `--model` does not select an [HTTP role](schema-input.md#generating-types-from-openapi).

*   **Read:** `yyjson::json_schema<T>()` describes input. Pass the same policies as for `read<T>`.
*   **Write:** `yyjson::json_schema<T>(yyjson::write_direction)` describes output.

When the CLI generates C++ types, the direction can affect how they handle defaults. Suppose a server configuration schema makes `port` optional and sets its default to `80`. With `--model=read` (the CLI default), the generated type supplies `80` if the input omits `port`. With `--model=write`, you can [omit `port` or send `80` explicitly](schema-codegen.md#choose-a-read-or-write-model).

## Scope of validation { #what-gets-checked }

The reader can accept more than the [exported schema describes](schema-output.md#what-the-schema-guarantees). A plain write skips constraint checks. Use `yyjson::write(value, yyjson::with_validation)` to check output.

The CLI supports [a subset of each dialect](codegen-cli.md#supported-input-and-limits). Check its [warnings](schema-diagnostics.md#read-a-warning) before relying on a generated type. The two conversions are not inverses: for example, the CLI cannot read the exported schema of a [variant with an internal tag](schema-customization.md#variants).
