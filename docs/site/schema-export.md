# Export JSON Schema from a C++ type

Use one C++ type to tell callers what JSON they can send and what JSON they can expect back. In this example, callers can omit `port` from a server configuration. The server [always includes it in the response](#describe-the-output).

[Read and write](schema-overview.md#read-or-write) refer to the configuration, not the schema document. The header `cpp_yyjson_schema.hpp` includes the usual data binding API. You do not need the code generator.

## Generate a read schema

Use this as `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run). Build and run it with the same commands. The program prints a JSON Schema 2020-12 document.

```cpp
#include "cpp_yyjson_schema.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::schema_name("Server"),
    yyjson::field("host", yyjson::required, yyjson::min_length(1)),
    yyjson::field("port", yyjson::default_,
                  yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    auto schema = yyjson::json_schema<Server>(yyjson::reject_unknown_keys);
    std::cout << schema.write(yyjson::WriteFlag::PrettyTwoSpaces) << '\n';
}
```

`json_schema<Server>` describes the input to `read<Server>`. The call to `schema.write` returns that description as text. The root `$ref` points to `#/$defs/Server`. Look inside that definition for these rules (shown compactly):

```json
{
  "type": "object",
  "properties": {
    "host": {"type": "string", "minLength": 1},
    "port": {"type": "integer", "minimum": 1, "maximum": 65535, "default": 80}
  },
  "required": ["host"],
  "additionalProperties": false
}
```

*   `yyjson::required` makes the reader reject a missing `host`. `min_length(1)` also rejects `""`.
*   `yyjson::default_` makes `port` optional in the schema. Remove that annotation and `port` joins `required`, even though `int port = 80` still supplies the value for `default`. See [required keys and defaults](schema-output.md#required-keys-and-defaults).
*   `yyjson::reject_unknown_keys` closes the object. Pass the same policy to `yyjson::read<Server>(text, yyjson::reject_unknown_keys)` to reject a misspelled key such as `prot`.

`json_schema` returns a `yyjson::object`. Write the **whole** object to a file so that the references and definitions stay together. See [schema names](schema-customization.md#names-of-types), [metadata](schema-customization.md#metadata) and the [mapping from constraints to keywords](rules-keywords.md#json-schema-keywords).

## Generate a write schema { #describe-the-output }

To describe the server's response, keep the `Server` definition and replace the call that creates `schema`:

```cpp
auto schema = yyjson::json_schema<Server>(
    yyjson::write_direction, yyjson::emit_defaults);
```

| Schema | `required` | Can the JSON omit `port`? |
| --- | --- | --- |
| Read | `["host"]` | Yes. The reader supplies `80`. |
| Write with `emit_defaults` | `["host","port"]` | No. The writer includes `80` too. |
| Write without `emit_defaults` | `["host"]` | Yes. The writer omits `port` for `80`. |

`yyjson::write(server, yyjson::emit_defaults, yyjson::with_validation)` checks the value and writes `port` even when it is `80`. If you omit `emit_defaults` from `write`, omit it from the write schema call too.

Do not pass a read policy such as `reject_unknown_keys` with `write_direction`. See [read and write schemas](schema-output.md#read-and-write-schemas) and the [`json_schema` options](api-schema.md#yyjsonjson_schema-yyjsonschema_options).

## Check what another validator will enforce

Some rules carry over directly. For example, the [remote backup rule](validation-recipes.md#require-a-field-when-another-field-is-true) exports `if` and `then`, so a JSON Schema 2020-12 validator can require `bucket` when `remote` is `true`.

Test the same inputs with `read<T>` and the validator that will consume your schema, especially where they can disagree:

*   A [caster](schema-customization.md#casters) can reject values of its input type. The exporter can describe the type and [constraints on the input array](validation-recipes.md#check-the-input-array-and-the-converted-value), but it cannot translate a `satisfies` predicate into JSON Schema.
*   `format` and `format_assertion` produce the same keyword. [Try an invalid date](validation-recipes.md#reject-an-invalid-calendar-date) to check whether your validator enforces it.
*   A `pattern` can match different strings in two regular expression engines. For example, `^.$` matches one byte with the [C++ `std::regex` matcher](rules-formats.md#pattern-matcher), but one Unicode code point with a Unicode-aware ECMAScript engine. Include a multibyte character such as `é` in your test cases.

For rules that other services must enforce, prefer [constraints with a schema keyword](rules-keywords.md). See [what the schema guarantees](schema-output.md#what-the-schema-guarantees) for the limits in each direction.

## Build OpenAPI 3.1 components

Suppose a request contains a `Server` and the response contains the same `Server` plus a status. Keep the includes, `Server` and its annotations above. Replace `main` with the following struct and function:

```cpp
struct Status
{
    Server server;
    bool online = false;
};

int main()
{
    auto result = yyjson::schema_collection(yyjson::emit_defaults)
                      .add<Server>()
                      .add<Server>(yyjson::write_direction)
                      .add<Status>(yyjson::write_direction)
                      .build();

    std::cout << result.schemas().write() << '\n';
    std::cout << result.schema<Server>().write() << '\n';
    std::cout << result.schema<Status>(yyjson::write_direction).write() << '\n';
}
```

The program prints three JSON objects, one per line:

1.  Put the first object under `components.schemas` in your OpenAPI 3.1 document. It contains `Server-Input`, `Server-Output` and `Status`. Only the output requires `port`, because the collection applies `emit_defaults` to writes.
2.  Use `{"$ref":"#/components/schemas/Server-Input"}` as the request body schema.
3.  Use `{"$ref":"#/components/schemas/Status"}` as the response body schema. Its `server` refers to `Server-Output`.

The collection defaults to OpenAPI 3.1. It shares a definition when both directions agree. It does not create paths, operations or an OpenAPI 3.0 document. To export a single Schema Object, pass `yyjson::openapi_3_1` to `json_schema<T>`.

See [`schema_collection`](api-schema.md#yyjsonschema_collection) for the API and [collections](schema-options.md#openapi-and-schema-collections) for the naming and lookup rules. If you already have an OpenAPI document, [generate C++ types from its components](schema-codegen.md#openapi-component-schemas).

## Keep a public schema name stable

Suppose clients refer to `#/$defs/Timeout`, but you want to rename the C++ struct. Set `schema_name` explicitly so the public name no longer depends on the C++ identifier. You can also document the unit without changing the data format.

```cpp
#include "cpp_yyjson_schema.hpp"
#include <iostream>

struct WaitPolicy
{
    int seconds;
};

template <>
inline constexpr auto yyjson::annotations<WaitPolicy> = yyjson::annotate(
    yyjson::schema_name("Timeout"),
    yyjson::field("seconds", yyjson::required,
                  yyjson::minimum(1), yyjson::maximum(60),
                  yyjson::description("Wait time in seconds"),
                  yyjson::examples("15"),
                  yyjson::schema_extend(R"({"x-unit":"s"})")));

int main()
{
    auto schema = yyjson::json_schema<WaitPolicy>();
    std::cout << schema["$ref"].write() << '\n';
    std::cout << yyjson::write(WaitPolicy{15}) << '\n';
}
```

```text
"#/$defs/Timeout"
{"seconds":15}
```

The description, example and `x-unit` extension belong to the schema, not the payload. Pass [examples as JSON text](schema-customization.md#metadata): `"15"` in the C++ source represents the JSON number `15`. Export checks the example against the field constraints.

Use `schema_extend` to add keywords, or [`schema` to replace the generated schema](schema-customization.md#declared-schemas). Neither installs a runtime check. Here `required` rejects `{}`, and `minimum` and `maximum` enforce the bounds when `seconds` is present.
