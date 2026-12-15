# Direct Read/Write { #read-and-write-c-types }

The **data binding API** can read JSON directly into C++ fields and write those fields directly to an output buffer. This path, **Direct Read/Write**, skips the intermediate DOM. The library selects it automatically for [supported types and inputs](#direct-reads-and-writes-or-a-dom).

| Operation | Function |
| --- | --- |
| Read a new value | [`read<T>`](#read-a-nested-configuration) |
| Replace a value | [`read_into`](#replace-or-patch) |
| Apply a patch | [`merge_into`](#replace-or-patch) |
| Write JSON | [`write`](#write-formatted-json) |

## Read a nested configuration

Replace `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run). The server now has a list of tags and an optional deployment mode.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>
#include <vector>

struct Server
{
    std::string host;
    int port = 80;
};

enum class Mode { dev, prod };

struct Config
{
    Server server;
    std::vector<std::string> tags;
    std::optional<Mode> mode;
};

int main()
{
    const auto input = R"({
        "server": {"host": "localhost", "port": 8080},
        "tags": ["web"]
    })";
    auto config = yyjson::read<Config>(input);
    config.mode = Mode::prod;
    std::cout << yyjson::write(config) << '\n';
}
```

```json
{"server":{"host":"localhost","port":8080},"tags":["web"],"mode":"prod"}
```

The nested JSON object becomes a `Server` and the array becomes a `std::vector`. The missing `mode` leaves the optional empty, as would `"mode":null` for this type. Assigning `Mode::prod` makes `write` emit the enum name as a string. The [replacement and patch examples](#replace-or-patch) show how an update can clear or preserve `mode`.

## Direct Read/Write vs. DOM conversion { #direct-vs-dom-timing }

`read<T>` can fill the result as it parses the input. `read(json).cast<T>()` builds a document first, then converts it to `T`. In the other direction, `write(t)` can produce JSON without first building a document from `t`.

The [cpp-yyjson 2.6.0 benchmarks](benchmark-typed.md) include a 1.1 KB message called `github_event`. These are [median times](benchmark-method.md) for the same input and C++ type, with a new result object or output string on each call.

| Operation | Direct | Via DOM |
| --- | ---: | ---: |
| [Read into a C++ object](benchmark-typed.md#reading-into-c-types) | 0.7002 µs | 0.8897 µs |
| [Write a JSON string](benchmark-typed.md#writing-from-c-types) | 0.1808 µs | 0.5263 µs |

The [quick start](quick-start.md) uses the same calls with a small server configuration. Its [message loop](quick-start.md#try-with-server) reuses the result object and output string. For larger records, `read_into` can [reuse vector storage](updates-and-memory-reuse.md#reuse-a-c-object) and `write(t, out)` can [reuse the output buffer](updates-and-memory-reuse.md#reuse-the-output-string).

## Replacement and partial updates { #replace-or-patch }

The current port is `8080`. A new message supplies only a host name. Add the following lines after the first `std::cout` in `main`. The two copies of `config` let you compare the same input against the same starting state.

```cpp
const auto update = R"({"server":{"host":"edge"}})";
auto replacement = config;
yyjson::read_into(update, replacement);
std::cout << yyjson::write(replacement) << '\n';

auto patched = config;
yyjson::merge_into(update, patched);
std::cout << yyjson::write(patched) << '\n';
```

The first line still shows the original configuration. These two lines follow, replacement first and patch second:

```text
{"server":{"host":"edge","port":80},"tags":[]}
{"server":{"host":"edge","port":8080},"tags":["web"],"mode":"prod"}
```

*   **Full replacement with `read_into`:** The result is the same as `read<Config>(update)`, but the reader can reuse storage in the destination. The missing port gets its initializer, `80`. The empty vector becomes `[]`. The optional is empty, so `write` omits `mode`.
*   **JSON Merge Patch with `merge_into`:** Only the host changes here. To reset the port to `80`, send `{"server":{"port":null}}`. An array in a patch replaces the entire array, so `{"tags":[]}` clears the tags.

Here the copies make the comparison possible. In a loop, pass the same destination to each call to [reuse its storage](updates-and-memory-reuse.md#reuse-a-c-object). If a call throws, the destination remains valid but its contents are unspecified. Update a copy if you need to retain the last good configuration.

## Write formatted JSON

`auto text = yyjson::write(config);` gives you compact JSON. Keep the returned `yyjson::json_string` alive for as long as you need its text. A `std::string_view` alone would not keep that buffer alive.

To print just the server with two spaces of indentation, add this at the end of `main`:

```cpp
std::string output;
yyjson::write(config.server, output, yyjson::WriteFlag::PrettyTwoSpaces);
std::cout << output << '\n';
```

```json
{
  "host": "localhost",
  "port": 8080
}
```

Each call overwrites `output` and can reuse its capacity. Keep the destination separate from the data you write. A value that cannot be written, such as infinity with the default flags, causes `yyjson::write_error`. To check field constraints before writing, use [validation on write](validation-and-errors.md#validate-before-writing).

## Reject unexpected input

By default, `read<Config>` ignores unknown keys. To catch a setting that `Server` does not recognize, use `reject_unknown_keys`. Add `strict` to reject missing required keys and duplicates too. Replace the body of `main` with this example:

```cpp
const auto input = R"({
    "server": {"host": "localhost", "port": 8080, "debug": true},
    "tags": ["web"]
})";
try
{
    auto config = yyjson::read<Config>(
        input, yyjson::strict, yyjson::reject_unknown_keys);
    std::cout << yyjson::write(config) << '\n';
}
catch (const yyjson::read_error& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
catch (const yyjson::bad_cast& e)
{
    if (!e.path().empty()) std::cerr << e.path() << ": ";
    std::cerr << e.message() << '\n';
    return 1;
}
```

```text
/server/debug: the object has a key that is not allowed
```

Malformed JSON throws `read_error`. This input is valid JSON, but the extra key violates the policy. `bad_cast` identifies it by its JSON Pointer, `/server/debug`. With `strict` alone, this read succeeds and `debug` disappears from the output.

Remove `debug` and try each change separately with both policies:

| Change inside `server` | Diagnostic |
| --- | --- |
| Omit `port` | `/server: the required key "port" is missing` |
| Supply `port` twice | `/server/port: the object has a duplicate key` |
| Use `"port":"8080"` | `/server/port: expected an integer, got a string` |

The C++ initializer `int port = 80` does not make the key optional under `strict`. To allow a missing port, [declare its default](field-names-and-defaults.md#supply-a-default-for-a-missing-key). The `std::optional` field `mode` can still be absent. Even without [read policies](rules-policies.md#read-policies), the reader rejects `"8080"` for `port` because it expects an integer, not a string.

## Direct reads and writes vs. the DOM { #direct-reads-and-writes-or-a-dom }

Direct reads and writes require the [bundled backend or yyjson 0.12.0 and later](installation.md#use-an-existing-yyjson). Some types and input flags require a [temporary document on read](api-functions.md#direct-reads-and-the-fallback-to-a-document). A caster that writes into a DOM reference needs a [temporary document on write](api-functions.md#direct-output-and-temporary-documents).

To keep keys you cannot name in advance, [edit the DOM](dom.md) or [capture extra keys in a map](unknown-keys-and-values.md#keep-unknown-keys). If only one field varies in shape, [mix C++ and JSON values](mixed.md).
