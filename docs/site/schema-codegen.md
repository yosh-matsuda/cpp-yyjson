# Generate C++ from a schema

`cpp-yyjson-codegen` generates a C++ header from a schema. A **model** is the generated C++ type and its annotations. Choose the model according to [how your program uses JSON](schema-overview.md#choose-a-direction).

This example starts with a **read model**. When the program reads `{"host":"localhost"}`, the generated type supplies the default port, so the program prints `localhost:80`. The [write model](#choose-a-read-or-write-model) lets the program decide whether to send the port number.

If you have an API specification, use the same tool and build steps with [OpenAPI component schemas](#openapi-component-schemas). For YAML, [convert the document to JSON](#convert-yaml-to-json) first.

## Build the CLI

Start in an empty directory with Git, CMake, a C compiler and a [C++20 compiler](installation.md#requirements). These commands use a POSIX shell and a single-configuration generator such as Ninja or Unix Makefiles. They install both the library and CLI in `local` under the current directory. Run the rest of the commands from this directory in the same shell.

```sh
git clone --depth 1 --branch v2.6.0 https://github.com/yosh-matsuda/cpp-yyjson.git
cmake -S cpp-yyjson -B tools-build -DCMAKE_BUILD_TYPE=Release -DCPPYYJSON_BUILD_CODEGEN=ON -DCPPYYJSON_BUILD_TEST=OFF
cmake --build tools-build --config Release
cmake --install tools-build --config Release --prefix "$PWD/local"
export PATH="$PWD/local/bin:$PATH"
cpp-yyjson-codegen --help
```

The library alone does not install the CLI by default. Once you have a header, the program needs only the library.

## JSON Schema input

Save this as `server.json`. The object requires a nonempty `host`, allows a port from 1 to 65535 and rejects other keys.

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "type": "object",
  "properties": {
    "host": {"type": "string", "minLength": 1},
    "port": {"type": "integer", "minimum": 1, "maximum": 65535, "default": 80}
  },
  "required": ["host"],
  "additionalProperties": false
}
```

Generate `incoming.hpp` with `--model=read` (the default). JSON Schema's `default` describes a value. The generated C++ code supplies that value when the key is absent.

```sh
cpp-yyjson-codegen server.json --namespace incoming --root-name Server --model=read -o incoming.hpp
```

Open the header. `incoming::Server` has a `std::string host` and a `std::int64_t port` initialized to `80`. The generated `yyjson::annotations` specify which keys and values the reader accepts.

The default dialect is 2020-12. To try **draft-07** with this example, change the value of `$schema` to `http://json-schema.org/draft-07/schema#` and run the same command. See [draft-07 input](schema-input.md#draft-07-input) for differences in references and supported keywords.

## Compile a consumer

Save `main.cpp` next to `incoming.hpp`:

```cpp
#include "incoming.hpp"
#include <iostream>

int main()
{
    const auto server = yyjson::read<incoming::Server>(
        R"({"host":"localhost"})");
    std::cout << server.host << ':' << server.port << '\n';
}
```

Save this as `CMakeLists.txt`. The generated header includes `cpp_yyjson.hpp`; linking the library target supplies the include directory and the backend.

```cmake
cmake_minimum_required(VERSION 3.16)
project(consumer LANGUAGES CXX)

find_package(cpp_yyjson CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE cpp_yyjson::cpp_yyjson)
```

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$PWD/local"
cmake --build build
./build/consumer
```

```text
localhost:80
```

The executable does not open `server.json`. If the schema changes, regenerate the header and recompile, or [let CMake do both](#generate-the-header-with-cmake).

## Choose a read or write model

The read model stores `80` whether the sender omits `port` or explicitly sends `80`. You can write this model too, but the stored value cannot tell you which input you received.

To control whether the output includes `port`, use the write model. Generate a second header from the **same schema** in a different namespace:

```sh
cpp-yyjson-codegen server.json --namespace outgoing --root-name Server --model=write -o outgoing.hpp
```

Expect two `metadata-loss` warnings about `/properties/port/default`. The write model uses `std::optional<std::int64_t>` to keep the key absent until you set it. If you [export a schema](schema-export.md) from this type, neither its read nor its write schema includes that default.

Replace `main.cpp` with the following program, then run `cmake --build build` and `./build/consumer` again:

```cpp
#include "incoming.hpp"
#include "outgoing.hpp"
#include <iostream>

int main()
{
    const auto input = yyjson::read<incoming::Server>(
        R"({"host":"localhost"})");
    outgoing::Server output{};
    output.host = input.host;
    std::cout << yyjson::write(output, yyjson::with_validation) << '\n';
    output.port = input.port;
    std::cout << yyjson::write(output, yyjson::with_validation) << '\n';
}
```

```text
{"host":"localhost"}
{"host":"localhost","port":80}
```

`with_validation` checks the values your program supplies. A plain write does not. An optional key need not accept JSON `null`; this `port` must be an integer when present.

## Generate the header with CMake

To automate the **first** consumer, go back to the [single-header `main.cpp`](#compile-a-consumer). Change its include to `#include "model.hpp"` so the compiler does not pick up the manually generated `incoming.hpp`. Raise the minimum CMake version in `CMakeLists.txt` to `3.21` and append:

```cmake
cpp_yyjson_generate(consumer server.json
    OUTPUT generated/model.hpp
    NAMESPACE incoming ROOT_NAME Server MODEL read)
```

Run `cmake --build build` again. CMake creates `build/generated/model.hpp`, adds its directory to the include path and tracks changes to the schema and referenced files. Try changing `default` to `443` in `server.json` and rebuilding. The program now prints `localhost:443`.

Use Ninja, Makefiles, Visual Studio or Xcode. See the [CMake arguments and cross-compilation instructions](schema-cmake.md#generating-a-header-with-cmake).

## OpenAPI component schemas

The CLI reads OpenAPI **3.0 or 3.1** JSON. In the other direction, the C++ library [exports OpenAPI 3.1 components](schema-export.md#build-openapi-31-components) only.

**`--model` does not select an HTTP role.** A client reading a response and a server reading a request both use `--model=read`.

In OpenAPI 3.0, a required `readOnly` property is mandatory only in responses. A required `writeOnly` property is mandatory only in requests. The shared model allows omission in both cases, so the CLI warns about the affected direction. In 3.1 the generator keeps the annotation and the `required` list. See the [OpenAPI input rules](schema-input.md#generating-types-from-openapi).

After [building the CLI](#build-the-cli), save this as `api.json`:

```json
{
  "openapi": "3.1.0",
  "info": {"title": "Servers", "version": "1"},
  "paths": {},
  "components": {
    "schemas": {
      "Server": {
        "type": "object",
        "properties": {"host": {"type": "string"}},
        "required": ["host"]
      },
      "Status": {
        "type": "object",
        "properties": {"server": {"$ref": "#/components/schemas/Server"}},
        "required": ["server"]
      }
    }
  }
}
```

```sh
cpp-yyjson-codegen api.json --input=openapi --namespace api -o api.hpp
```

This example also works with `"openapi": "3.0.3"`. Each entry in `components.schemas` supplies a type name, so omit `--root-name`. The CLI generates `api::Server` and `api::Status`, not a document root or an HTTP client. It does not validate paths or operations.

Use this `main.cpp` with the [consumer build](#compile-a-consumer) to print `localhost`:

```cpp
#include "api.hpp"
#include <iostream>

int main()
{
    const auto status = yyjson::read<api::Status>(
        R"({"server":{"host":"localhost"}})");
    std::cout << status.server.host << '\n';
}
```

## Convert YAML to JSON

The CLI accepts JSON only. This example uses a YAML 1.2 parser and the Python converter in the [CLI checkout](#build-the-cli). Run it in a POSIX shell **from the directory containing `cpp-yyjson`**, with `cpp-yyjson-codegen` on `PATH` and Python 3 with `venv` and `pip` available. Save this as `switch.yaml`:

```yaml
openapi: 3.0.3
info: {title: Switch, version: '1'}
paths: {}
components:
  schemas:
    Mode: {type: string, enum: [on, off, 2026-01-01]}
```

```sh
python3 -m venv .venv
.venv/bin/python -m pip install ruamel.yaml
.venv/bin/python cpp-yyjson/tools/codegen/yaml_to_json.py < switch.yaml > switch.json
cpp-yyjson-codegen switch.json --input=openapi --namespace api -o switch.hpp
```

Inspect `switch.json`: `on`, `off` and `2026-01-01` are all strings. The converter uses Python `float` for fractional numbers, so check precision-sensitive bounds and defaults. Convert referenced YAML files too and update their `$ref` paths to name the JSON files. The generated program does not need Python.

## Resolve references across files

For **2020-12** and **OpenAPI**, a relative file path starts in the directory of the document containing the `$ref`. For example, save this as `common.json` next to `server.json`:

```json
{
  "$defs": {
    "Port": {"type": "integer", "minimum": 1, "maximum": 65535}
  }
}
```

Copy the [2020-12 schema](#json-schema-input) to `multi.json`. Replace the schema of `port` with `{"$ref":"common.json#/$defs/Port"}`. Then run:

```sh
cpp-yyjson-codegen multi.json --root-name Server -o multi.hpp --depfile multi.d
```

`multi.d` lists both input files. The referenced constraint now lives in `common.json`. There is no default in this version. For a component in another OpenAPI document of the same dialect, use a reference such as `models.json#/components/schemas/Server`.

The CLI does not fetch URLs. For these two formats, use a file as the entry point when referring to other files, omit a root `$id` in the 2020-12 entry and use JSON Pointers rather than anchors. See [references to other files](schema-cmake.md#references-to-other-files).

For **draft-07**, register each external URI with a local file. For example, a property with `"$ref":"https://schemas.example/common#/definitions/Port"` needs a file such as `legacy-common.json` with `Port` in its top-level `definitions`. Given a draft-07 entry `legacy.json`, run:

```sh
cpp-yyjson-codegen legacy.json --resource https://schemas.example/common legacy-common.json -o legacy.hpp
```

Repeat `--resource URI FILE` as needed. The CLI loads every registered file and does not search for unregistered files. See [draft-07 URI resolution](schema-input.md#register-draft-07-resources).

## Combine schemas and select alternatives

For JSON Schema input, `allOf` can [combine object schemas into one struct](schema-input.md#object-products-in-json-schema). A closed operand must list every property. See [how to fix a closed object that rejects a sibling's key](schema-diagnostics.md#fix-a-closed-object-in-allof).

Use `oneOf` to require exactly one matching branch and `anyOf` to require at least one. The next two examples show how to apply the distinction without a C++ variant.

### Select alternatives by required keys

Save this as `contact.json`:

```json
{
  "type": "object",
  "properties": {"email": {"type": "string"}, "phone": {"type": "string"}},
  "oneOf": [{"required": ["email"]}, {"required": ["phone"]}]
}
```

```sh
cpp-yyjson-codegen contact.json --root-name Contact -o contact.hpp
```

`Contact` has two optional string fields. `yyjson::read<Contact>` accepts `{"phone":"123"}` and rejects both `{}` and `{"email":"a@example.org","phone":"123"}`. Changing `oneOf` to `anyOf` allows both keys together. See [required-key branch limits](schema-input.md#alternatives-of-required-keys).

### Check alternatives on one string

Save this as `code.json`:

```json
{
  "type": "string",
  "oneOf": [{"enum": ["red", "rose"]}, {"minLength": 4}]
}
```

```sh
cpp-yyjson-codegen code.json --root-name Code -o code.hpp
```

`yyjson::read<Code>(R"("red")")` gives you a `Code` with `"red"` in its `value` member. The JSON string `"rose"` matches both branches, so `oneOf` rejects it. Change the operator to `anyOf` and regenerate the header to accept `"rose"` too. See [string branch constraints and limits](schema-input.md#alternatives-on-one-string).

For other inputs, see the [CLI options and limits](codegen-cli.md) or [diagnose a generation failure](schema-diagnostics.md).
