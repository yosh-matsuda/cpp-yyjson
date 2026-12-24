# Code generation errors and warnings { #diagnose-a-generation-failure }

Run the [CLI](schema-codegen.md#build-the-cli) on the input file and read the first diagnostic on standard error. A path such as `record.json#/allOf/1/additionalProperties` identifies the file and a JSON Pointer **in the schema**. It does not refer to a record your program tried to read.

## Fix a closed object in `allOf`

Save this as `record.json`. The intent is to require `id`, allow `name` and reject every other key.

```json
{
  "allOf": [
    {
      "type": "object",
      "properties": {"id": {"type": "string"}},
      "required": ["id"]
    },
    {
      "type": "object",
      "properties": {"name": {"type": "string"}},
      "additionalProperties": false
    }
  ]
}
```

```sh
cpp-yyjson-codegen record.json --root-name Record -o record.hpp
```

The command exits with status 1:

```text
record.json#/allOf/1/additionalProperties: closed object excludes an allOf property
```

Array indices start at zero, so `/allOf/1` is the **second** object. Its `additionalProperties: false` allows only keys that it declares itself. The first object requires `id`, but the second forbids it. No record can satisfy both.

Replace the second object with:

```json
{
  "type": "object",
  "properties": {"id": {}, "name": {"type": "string"}},
  "additionalProperties": false
}
```

Run the command again. The empty schema `{}` lists `id` without adding another constraint. The first object still requires a string. The resulting `Record` accepts `{"id":"42"}` and rejects `{"id":"42","other":1}`. See the [complete supported example and `allOf` restrictions](schema-input.md#object-products-in-json-schema).

## Read a warning

Generation can succeed without preserving every rule. For example, save this as `typo.json`:

```json
{
  "type": "object",
  "properties": {"host": {"type": "string", "minLenght": 1}}
}
```

```sh
cpp-yyjson-codegen typo.json -o host.hpp
```

```text
typo.json#/properties/host/minLenght: warning [unknown-keyword] [schema]: no dialect defines this keyword, so the generator ignores it
```

The first bracket names the **warning class**. The second names the **operation** affected. Here the generator ignored a keyword in the input schema, so the generated reader accepts an empty host. Change `minLenght` to `minLength` and regenerate the header.

| Warning class | What to check |
| --- | --- |
| `unknown-keyword` | Is a keyword misspelled, or is it an extension you can ignore? |
| `schema-quality` | Does a `default` violate the property's constraints? |
| `metadata-loss` | Would you need the omitted metadata if you exported the generated type as a schema? See the [write model example](schema-codegen.md#choose-a-read-or-write-model). |
| `rejects-valid` | Can the input contain a valid value outside the C++ type's range, such as an integer above `INT64_MAX`? |
| `accepts-invalid` | Can the reader accept data the schema rejects, for example after dropping a pattern? |
| `output-unchecked` | Does the generated write model lack a check that your output needs? Even `with_validation` cannot check an omitted rule. |

`read` and `write` concern data conversion, while `schema-read` and `schema-write` concern the schemas you can export from the generated type. One input location can produce several warnings.

## Fail the build on selected warnings

To prevent the typo from reaching the compiler, run this on the **uncorrected** file:

```sh
cpp-yyjson-codegen typo.json --warnings-as-errors=unknown-keyword -o host.hpp
```

The diagnostic now says `error [unknown-keyword]`. The command exits with status 1 and leaves any existing `host.hpp` unchanged. Check the exit status before compiling. `--warnings-as-errors` without a list promotes all warnings. This option does not change how `yyjson::read<T>` handles data.

## Find the next check

| Symptom | Next step |
| --- | --- |
| The model accepts a value that violates `patternProperties` | Check the generated header for `pattern_properties` annotations. The 2.6.0 Release CLI omitted both annotations in the [two-pattern example](schema-input.md#routing-keys-to-pattern-fields). [Regenerate the header with 2.7.0 and rebuild](upgrade-27.md#regenerate-headers). |
| `OpenAPI documents require --input=openapi` | [Use OpenAPI mode](schema-codegen.md#openapi-component-schemas) and omit `--root-name`. For a JSON parse error on YAML, [convert it first](schema-codegen.md#convert-yaml-to-json). |
| A `$ref` cannot be resolved | [Check the referring directory or draft-07 URI registration](schema-codegen.md#resolve-references-across-files). |
| `schema nesting exceeds 100 levels` | [Check the depth of the generated types](codegen-cli.md#supported-input-and-limits). Moving a nested schema into a referenced definition does not reset the 2020-12 depth count. |
| Compilation fails on a pattern | [Provide a pattern matcher](rules-formats.md#pattern-matcher) before using the type. `--no-pattern` changes which values the model accepts. |
| The compiled program rejects JSON | [Locate the bad value in the input](validation-and-errors.md#locate-a-bad-value). For an exception while exporting a schema, check [schema export errors](schema-options.md#errors). |
