# JSON Schema and code generation

A C++ type describes a value in memory. A JSON Schema describes the JSON that programs exchange. One C++ type can have different rules for the JSON your program reads and the JSON it writes.

**Input JSON** → `read<T>` → **C++ value** → `write` → **Output JSON**

## Why input and output can differ { #read-or-write }

A server accepts a configuration without a port number but always includes the port in its response. The [example `Server` type](schema-export.md) declares `80` as the default for `port` with `yyjson::default_`.

**Input:** Both configurations give the same C++ value. In either case, `server.port` is `80`.

*   `{"host":"localhost"}`
*   `{"host":"localhost","port":80}`

**Output:** The server uses `yyjson::emit_defaults` to include the port even when it equals `80`. Both inputs produce the same response:

```json
{"host":"localhost","port":80}
```

The **read schema** lets the sender omit `port`. The **write schema** tells the recipient that `port` is always present. A single rule would either reject the first input or leave the recipient unsure whether to expect `port`.

The schemas can also be identical. Without `yyjson::emit_defaults`, the writer normally omits `port` when it equals `80`. Both schemas then allow the key to be absent.

Other differences can come from [policies for unknown keys](schema-output.md#read-and-write-schemas) or a [custom conversion](schema-customization.md#casters) that reads a number and writes a string.

## Choose the direction for your program { #choose-a-direction }

Read and write refer to **what your program does with JSON at run time**. For the same HTTP request, the client writes JSON and the server reads it. For the response, the roles reverse.

| What your program does | Export a schema from C++ | Generate a C++ type from a schema |
| --- | --- | --- |
| Read JSON into a C++ value | [`yyjson::json_schema<T>()`](schema-export.md#generate-a-read-schema) | `--model=read` (default) |
| Write a C++ value as JSON | [`yyjson::json_schema<T>(yyjson::write_direction)`](schema-export.md#describe-the-output) | `--model=write` |

**If you have a C++ type**, match the schema to the call that handles the data. Pass the same read policies as for `read<T>`. If you write with `emit_defaults`, include it in the write schema call too.

**If you have a schema**, the [model](schema-codegen.md#choose-a-read-or-write-model) determines how the generated C++ type represents the data. Both options generate a C++ header.

For example, start both models from the **same schema** that makes `port` optional and sets its default to `80`. The read model supplies `80` if the input omits `port`. The write model lets you omit `port` or send `80` explicitly. If the schema lists `port` in `required`, neither model makes it optional.

## Start from an existing definition { #starting-point }

| What you have | What you can generate |
| --- | --- |
| A C++ type and its annotations | [JSON Schema 2020-12](schema-export.md) |
| Several C++ types | [OpenAPI 3.1 schema components](schema-export.md#build-openapi-31-components) |
| JSON Schema 2020-12 or draft-07 | [A C++ header with types and annotations](schema-codegen.md#json-schema-input) |
| OpenAPI 3.0 or 3.1 | [C++ types for the component schemas](schema-codegen.md#openapi-component-schemas) |

Export uses only the C++ library. To generate C++, [build the optional CLI](schema-codegen.md#build-the-cli) and give it JSON ([convert YAML first](schema-codegen.md#convert-yaml-to-json)). Compile the generated header into your program. There is no schema to load at run time.

## Scope of validation { #what-gets-checked }

The reader can accept more than the [read schema describes](schema-output.md#what-the-schema-guarantees). A plain write skips constraint checks. Use `yyjson::write(value, yyjson::with_validation)` to check the value before writing.

The CLI supports [a subset of each dialect](codegen-cli.md#supported-input-and-limits). Check its [warnings](schema-diagnostics.md#read-a-warning) before relying on a generated type. The two conversions are not inverses: for example, the CLI cannot read the exported schema of a [variant with an internal tag](schema-customization.md#variants).
