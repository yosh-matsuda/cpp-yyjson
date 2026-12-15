# Files and formats

Read a single configuration file as a string. For a log with one record per line, [process JSON Lines](#read-json-lines) without loading the whole file. The [Quick start build](quick-start.md#2-build-and-run) uses the bundled backend; external yyjson versions support [different sets of flags](api-options.md#flags-and-read-policies).

## Read a JSON file into a struct

`yyjson::read<T>` takes JSON text, not a file name. This example reads a **regular file that stays unchanged during the read**. Save `server.json` in the directory where you run the program:

```json
{"host":"localhost","port":8080}
```

```cpp
#include "cpp_yyjson.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

struct Server
{
    std::string host;
    int port;
};

int main()
{
    const auto path = "server.json";
    std::ifstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path, std::ios::binary);
    const auto size = std::filesystem::file_size(path);
    if (!std::in_range<std::streamsize>(size) || size > std::string{}.max_size())
        throw std::length_error("server.json is too large to read at once");
    std::string text(static_cast<std::size_t>(size), '\0');
    file.read(text.data(), static_cast<std::streamsize>(text.size()));

    auto server = yyjson::read<Server>(text);
    std::cout << server.host << ':' << server.port << '\n';
}
```

```text
localhost:8080
```

The size check prevents narrowing the file length. Enabling `failbit` makes a short read throw `std::ios_base::failure` instead of passing a partial buffer to the parser. For malformed JSON or a value of the wrong type, see [handling input errors](validation-and-errors.md#distinguish-syntax-errors-from-type-errors).

## Write JSON to a file

Serialize the value **before** opening the file so a conversion error cannot truncate an existing file. This example creates or replaces `server-out.json` in the working directory.

```cpp
#include "cpp_yyjson.hpp"
#include <fstream>
#include <string>

struct Server
{
    std::string host;
    int port;
};

int main()
{
    const Server server{"localhost", 443};
    auto text = yyjson::write(
        server, yyjson::WriteFlag::NewlineAtEnd);
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open("server-out.json", std::ios::binary);
    file << text;
    file.close();
}
```

`server-out.json` contains one line, including a final newline:

```json
{"host":"localhost","port":443}
```

`text` owns the output buffer. Closing the stream explicitly lets the program detect a failure while flushing the last bytes. A failed write can still leave a partial file.

## Pretty-print JSON

To indent an existing JSON string without defining a struct, read it into a [DOM](dom.md) and write the document with `PrettyTwoSpaces`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({"host":"localhost","port":8080})";
    auto doc = yyjson::read(input);
    auto flag = yyjson::WriteFlag::PrettyTwoSpaces;
    std::cout << doc.write(flag) << '\n';
}
```

```json
{
  "host": "localhost",
  "port": 8080
}
```

Use `WriteFlag::Pretty` for four spaces. If you already have a C++ object, [format it directly](direct-read-write.md#write-formatted-json) without parsing it first.

## Write ASCII-only JSON

Suppose a recipient accepts only ASCII bytes. `EscapeUnicode` lets you keep a name such as `café` without changing the value the recipient decodes. This example starts with an escaped character so the C++ source itself is ASCII.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    using yyjson::WriteFlag;
    auto doc = yyjson::read(R"({"path":"/caf\u00e9"})");
    std::cout << doc.write() << '\n';
    std::cout << doc.write(WriteFlag::EscapeUnicode) << '\n';
    auto flags = WriteFlag::EscapeUnicode | WriteFlag::LowercaseHex
               | WriteFlag::EscapeSlashes;
    std::cout << doc.write(flags) << '\n';
}
```

```text
{"path":"/café"}
{"path":"/caf\u00E9"}
{"path":"\/caf\u00e9"}
```

The three outputs [compare equal as JSON](explore-and-edit-json.md#compare-two-json-values), but not as byte strings. Use the last two flags only if the recipient cares about the spelling of escapes. `LowercaseHex` needs the bundled backend or external yyjson 0.13.0 or later.

## Read JSON Lines

JSON Lines stores one complete JSON value per line. Build and run this program to read records from standard input:

```cpp
#include "cpp_yyjson.hpp"
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>

struct Event
{
    int id;
    std::string type;
};

int main()
{
    Event event{};
    std::string line;
    std::size_t number = 0;
    while (std::getline(std::cin, line))
    {
        ++number;
        if (line.find_first_not_of(" \t\r") == std::string::npos)
            continue;
        try
        {
            yyjson::read_into(line, event);
        }
        catch (const std::runtime_error& e)
        {
            std::cerr << "Line " << number
                      << ": " << e.what() << '\n';
            return 1;
        }
        std::cout << event.id << ' ' << event.type << '\n';
    }
    if (std::cin.bad() || !std::cin.eof())
        throw std::runtime_error("Cannot read standard input");
}
```

Paste these two records:

```text
{"id":1,"type":"start"}
{"id":2,"type":"stop"}
```

Press Enter after the second record. At the start of the next line, press Ctrl+D on Linux or macOS. In a Windows console, press Ctrl+Z and then Enter. If you redirect a file to standard input, the loop stops at the end of the file.

The program prints:

```text
1 start
2 stop
```

This loop skips blank lines, including those ending in CRLF, but counts them when reporting errors. Insert a blank line between the records and change `2` to `"two"`. The program prints `1 start`, then reports `Line 3:` and stops. The `line 1` inside the diagnostic refers to the single record passed to the reader.

[`read_into`](direct-read-write.md#replace-or-patch) can reuse the object's storage, but replaces its contents on each read. For a single document spread across several lines, [read the whole file](#read-a-json-file-into-a-struct).

## Accept comments, trailing commas or JSON5

Enable only the extensions your input needs. For a configuration with comments and a trailing comma, combine two flags. For JSON5 syntax such as unquoted keys and single-quoted strings, use `Json5`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    using yyjson::ReadFlag;
    auto a = yyjson::read(R"({
        // Local development
        "port": 8080,
    })", ReadFlag::AllowComments | ReadFlag::AllowTrailingCommas);
    auto b = yyjson::read("{host: 'localhost'}", ReadFlag::Json5);
    std::cout << a.write() << '\n' << b.write() << '\n';
}
```

```text
{"port":8080}
{"host":"localhost"}
```

The flags affect reading only. Writing these documents produces standard JSON without comments. Both `read` and `read<T>` accept the flags.

To allow only unquoted keys and single-quoted strings in `b`, replace `ReadFlag::Json5` with `ReadFlag::AllowUnquotedKey | ReadFlag::AllowSingleQuotedStr`. The example still works, but the reader now rejects `{port:0x50}`. Use the [input syntax table](api-options.md#choose-the-input-syntax) to select only the extensions your producer uses.

## Preserve integers larger than 64 bits

An integer outside both the signed and unsigned 64-bit ranges can lose digits when converted to `double`. Use `BignumAsRaw` to keep the original digits of an ID.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({"id":123456789012345678901234567890})";
    auto doc = yyjson::read(input, yyjson::ReadFlag::BignumAsRaw);
    auto id = (*doc.as_object())["id"];
    if (auto digits = id.as_raw()) std::cout << *digits << '\n';
    std::cout << doc.write() << '\n';
}
```

```text
123456789012345678901234567890
{"id":123456789012345678901234567890}
```

The ID is still a JSON number, not a quoted string. `as_raw()` returns a view into the document. With `BignumAsRaw`, an ordinary 64-bit integer is not raw. Use `ReadFlag::NumberAsRaw` to keep every number as text. In a struct, [store a raw number in a `yyjson::value` field](mixed.md) rather than a C++ integer or string.

## Read and write NaN and infinity

Standard JSON has no `NaN` or infinity. If the producer sends these values, enable `AllowInfAndNan` on read. To send valid JSON to another application, write them as `null`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

int main()
{
    auto values = yyjson::read<std::vector<double>>(
        "[1.5,NaN,Infinity,-Infinity]", yyjson::ReadFlag::AllowInfAndNan);
    auto text = yyjson::write(
        values, yyjson::WriteFlag::InfAndNanAsNull);
    std::cout << text << '\n';
}
```

```json
[1.5,null,null,null]
```

The three `null` values no longer distinguish NaN from either infinity. Use `WriteFlag::AllowInfAndNan` only if the receiver accepts non-standard JSON. Without either write flag, writing these values throws `yyjson::write_error`.

Do not combine `AllowInfAndNan` with `NumberAsRaw` if you need this conversion. A DOM read with both flags keeps `NaN` as raw text. Even with `InfAndNanAsNull`, the writer copies that text unchanged, producing `NaN` rather than `null`.
