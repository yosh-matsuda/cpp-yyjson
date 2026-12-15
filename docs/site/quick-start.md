# Quick start

This program reads a server configuration, changes the port from `8080` to `443` and prints the updated JSON. A second run shows how to locate a type error in the input.

You need Git, CMake 3.16 or later, a C compiler and a [C++20 compiler](installation.md#requirements). Create an empty directory for the two files below.

## 1. Read and write a struct

Save this as `main.cpp`. `read<Server>` matches the JSON keys `host` and `port` to the members of `Server`. You can then change `server.port` without navigating a JSON tree.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

int main()
{
    const auto input =
        R"({"host":"localhost","port":8080})";
    try
    {
        auto server = yyjson::read<Server>(input);
        server.port = 443;
        std::cout << yyjson::write(server) << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
```

## 2. Build and run

Save this as `CMakeLists.txt` next to `main.cpp`. CMake fetches cpp-yyjson 2.6.0 and builds its bundled C backend. Linking the target also enables C++20.

```cmake
cmake_minimum_required(VERSION 3.16)
project(server_config LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(cpp_yyjson
    GIT_REPOSITORY
        https://github.com/yosh-matsuda/cpp-yyjson.git
    GIT_TAG v2.6.0
    GIT_SHALLOW TRUE
    GIT_SUBMODULES "")
FetchContent_MakeAvailable(cpp_yyjson)

add_executable(server_config main.cpp)
target_link_libraries(server_config
    PRIVATE cpp_yyjson::cpp_yyjson)
```

Run these commands in the same directory:

=== "Linux / macOS"

    ```sh
    cmake -S . -B build
    cmake --build build
    ./build/server_config
    ```

=== "Windows (Visual Studio)"

    ```powershell
    cmake -S . -B build
    cmake --build build --config Release
    .\build\Release\server_config.exe
    ```

The host stays the same and the port changes from `8080` to `443`:

```json
{"host":"localhost","port":443}
```

## 3. Try a type error

Replace the declaration of `input` in `main.cpp` with this one. The only change inside the JSON is the pair of quotes around `8080`:

```cpp
const auto input =
    R"({"host":"localhost","port":"8080"})";
```

Build and run again. The program prints a diagnostic and exits with status 1:

```text
expected an integer, got a string at /port (line 1, column 28, pos 27); reading int
```

`/port` identifies the value that failed to convert. The JSON is valid, but the string `"8080"` cannot initialize an `int`. Remove the quotes and rebuild to restore the working example. To handle malformed JSON too, [catch `yyjson::read_error` separately](validation-and-errors.md#distinguish-syntax-errors-from-type-errors).

!!! note "Misspelled keys"

    Change `"port"` to `"prot"` and comment out `server.port = 443;`. The program prints `{"host":"localhost","port":80}`. It ignores the unknown key `prot`, so `port` keeps its initializer. The original assignment would have hidden the typo.

    To [reject unknown keys](direct-read-write.md#reject-unexpected-input), pass `yyjson::reject_unknown_keys` to `read<Server>`. `yyjson::strict` alone does not reject unknown keys. To keep them, use [a field with `extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) or [edit the DOM](dom.md).

## Next steps

*   **Known input format:** [Read nested structs and containers](direct-read-write.md), then [require a port and limit its range](annotations.md).
*   **Other settings to preserve:** To preserve all settings, including unknown keys, [edit a copy of the document](dom.md). If you need only the contents of one field, [keep that field as JSON](mixed.md).
*   **Existing schema:** [Generate the C++ types](schema-codegen.md) instead of declaring them by hand.

For a specific task, such as [loading the configuration from disk](files-and-formats.md#read-a-json-file-into-a-struct), use the [how-to index](how-to.md).
