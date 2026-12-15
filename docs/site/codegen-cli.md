# `cpp-yyjson-codegen` command-line reference

Generate a C++ header from one JSON document. See [Build the CLI](schema-codegen.md#build-the-cli) for installation and a complete consumer.

```text
cpp-yyjson-codegen <schema.json|-> [options]
```

Use `-` to read JSON from standard input. The header goes to standard output unless you specify `-o`. Diagnostics go to standard error.

## Options

Use the spelling shown: `--model=write` takes an equals sign, while `--namespace api` takes a separate argument.

| Option | Effect |
| --- | --- |
| `-h`, `--help` | Print usage and exit. |
| `--input=json-schema`, `--input=openapi` | Select JSON Schema (default) or an OpenAPI document. Both must be JSON. |
| `--model=read`, `--model=write` | Use `read` (default) for JSON your program receives and `write` for JSON it sends. The [model](schema-codegen.md#choose-a-read-or-write-model) affects how the generated fields represent missing keys. It does not select an [HTTP role](schema-input.md#generating-types-from-openapi). |
| `--namespace NS` | Put declarations in a namespace such as `app::api`. The default is the global namespace. |
| `--root-name NAME` | Set the JSON Schema root type name. Otherwise the CLI derives a C++ name from `title`, or uses `Root` when there is no title. Not allowed with `--input=openapi`. |
| `--map=std::map`, `--map=std::unordered_map`, `--map=std::flat_map` | Select the dictionary container, including for `extra_keys`. The default is `std::map`. `std::flat_map` requires C++23 and library support. |
| `--cpp26` | Emit annotations on declarations. Requires C++26 annotation support in the consumer. The default generates C++20 code. |
| `--formats=assertion` | Check string formats on read and validation. By default `format` is an annotation. Names outside the [CLI list for the input dialect](schema-input.md#string-formats) stop generation in assertion mode. |
| `--no-pattern` | Drop pattern checks where supported. This avoids a [pattern matcher](rules-formats.md#pattern-matcher) but can weaken validation and produces warnings. Some [alternatives](schema-input.md#dropping-pattern-checks) cannot be generated this way. |
| `--resource URI FILE` | Register a local file under an absolute retrieval URI for [draft-07 input](schema-codegen.md#resolve-references-across-files) only. Repeat for each resource. |
| `--warnings-as-errors` | Fail generation on any warning. |
| `--warnings-as-errors=CLASS,...` | Fail only on the selected [warning classes](schema-diagnostics.md#read-a-warning), for example `--warnings-as-errors=accepts-invalid,output-unchecked`. Other warnings still appear. |
| `-o HEADER`, `--output HEADER` | Write the header to a file. A schema error or promoted warning leaves an existing header unchanged. |
| `--depfile PATH` | Write a Make-style dependency rule for the generated header. Requires `-o` or `--output`. |
| `--cmake-stamp PATH` | Use the CMake stamp as the dependency rule's target. Requires `--depfile`. The [CMake helper](schema-cmake.md#generating-a-header-with-cmake) supplies this option. |

Keep header, depfile and stamp paths distinct from each other and from the input files. To generate during a CMake build, use [`cpp_yyjson_generate`](schema-codegen.md#generate-the-header-with-cmake).

## Exit status

| Status | Meaning |
| --- | --- |
| `0` | Success, including help and generation with unpromoted warnings. |
| `1` | Invalid JSON, a schema or generation error, or a promoted warning. [Diagnose a failure](schema-diagnostics.md). |
| `2` | A command-line or tool error, such as an unknown option, failure to open the entry file or failure to write the header. |

## Supported input and limits

The CLI generates types for a subset of each dialect. A successful generation does not validate the whole specification. For the other direction, C++ [exports](schema-export.md) JSON Schema 2020-12 or OpenAPI 3.1 Schema Objects only.

If your schema uses multiple `patternProperties`, check for [missing pattern fields in 2.6.0](schema-input.md#routing-keys-to-pattern-fields). The generator can omit the checks without producing a warning.

| Input | How to select it | Starting point |
| --- | --- | --- |
| JSON Schema 2020-12 | Default. The explicit `$schema` is `https://json-schema.org/draft/2020-12/schema`. | [An object root](schema-codegen.md#json-schema-input), including a map, or supported [alternatives on one string](schema-input.md#alternatives-on-one-string). |
| JSON Schema draft-07 | Set `$schema` to `http://json-schema.org/draft-07/schema#` (final `#` optional). | [An object, alternatives on one string, or a reference to a definition of either kind](schema-input.md#draft-07-input). |
| OpenAPI 3.0 or 3.1 | `--input=openapi` and the document's `openapi` version. | [One named type per `components/schemas` entry](schema-codegen.md#openapi-component-schemas). No document root, paths or operations. Check the [rules for `readOnly` and `writeOnly`](schema-input.md#generating-types-from-openapi). |

*   **Objects:** Declared properties become fields. An open object can keep additional keys in an [`extra_keys` map](schema-input.md#maps-and-object-properties). A closed object rejects them. Without C++26 reflection, a struct can have at most 100 fields, including extra and pattern fields.
*   **Values:** `integer` maps to `std::int64_t` and `number` to `double`. Check [range and precision](schema-input.md#numeric-types) and [defaults](schema-input.md#scalar-types-and-defaults). An [array](schema-input.md#arrays) with a single `items` schema becomes a `std::vector`. Tuple `items`, `prefixItems` and `contains` are unsupported.
*   **Composition:** JSON Schema supports selected forms of [`allOf`, `anyOf` and `oneOf`](schema-codegen.md#combine-schemas-and-select-alternatives). These are not general-purpose combinations of arbitrary schemas.
*   **Depth:** For 2020-12 and OpenAPI the limit is 100 levels below the root or each component. Properties, array items, schema-valued `additionalProperties`, pattern values, alternatives and references can each add a level. A reference that becomes `yyjson::indirect` does not. See the [nesting rules](schema-input.md#nesting-depth) and [draft-07 limits](schema-input.md#draft-07-input).
*   **Compilation:** Check the [compiler limits](schema-input.md#compiler-limits) for long literals and large variants. Some settings also require a newer C++ standard or a pattern matcher.
*   **Files:** The CLI does not fetch remote documents or parse YAML. [Convert YAML to JSON](schema-codegen.md#convert-yaml-to-json) and [resolve references locally](schema-codegen.md#resolve-references-across-files).
