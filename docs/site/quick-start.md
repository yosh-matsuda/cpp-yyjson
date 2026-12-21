# Quick start

Read a server configuration into a plain C++ struct, change the port from `8080` to `443` and write the updated JSON. The example uses [Direct Read/Write](direct-read-write.md). There is no separate mode to enable.

Start in an empty directory with Git, CMake 3.16 or later, a C compiler and a [C++20 compiler](installation.md#requirements). If you already use vcpkg, choose **vcpkg** in [step 2](#2-build-and-run). Otherwise, **FetchContent** downloads cpp-yyjson for you. For an existing project, [add cpp-yyjson to your CMake target](installation.md#add-the-library-to-cmake) instead.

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

Choose one method. Both use the bundled SIMD backend and enable C++20 through `cpp_yyjson::cpp_yyjson`.

=== "vcpkg"

    Set `VCPKG_ROOT` to your vcpkg directory and add that directory to `PATH`. Next to `main.cpp`, create the manifest and add the port once:

    ```sh
    vcpkg new --application
    vcpkg add port cpp-yyjson
    ```

    If vcpkg cannot find the port, [check your registry baseline](installation.md#vcpkg).

    Save this as `CMakeLists.txt` next to `main.cpp`:

    ```cmake
    cmake_minimum_required(VERSION 3.16)
    project(server_config LANGUAGES CXX)

    find_package(cpp_yyjson CONFIG REQUIRED)
    add_executable(server_config main.cpp)
    target_link_libraries(server_config
        PRIVATE cpp_yyjson::cpp_yyjson)
    ```

    Configure CMake with the vcpkg toolchain. It installs the dependencies from the manifest.

    === "Linux / macOS"

        ```sh
        cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
        cmake --build build
        ./build/server_config
        ```

    === "Windows (Visual Studio)"

        ```powershell
        cmake -S . -B build "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
        cmake --build build --config Release
        .\build\Release\server_config.exe
        ```

=== "FetchContent"

    Save this as `CMakeLists.txt` next to `main.cpp`. CMake fetches cpp-yyjson 2.7.0 from GitHub and builds it as part of your project.

    ```cmake
    cmake_minimum_required(VERSION 3.16)
    project(server_config LANGUAGES C CXX)

    include(FetchContent)
    FetchContent_Declare(cpp_yyjson
        GIT_REPOSITORY
            https://github.com/yosh-matsuda/cpp-yyjson.git
        GIT_TAG v2.7.0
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

## 3. Reuse the same struct { #try-with-server }

Start each example from the [original program](#1-read-and-write-a-struct). Keep `Server` and `CMakeLists.txt` unchanged. After each edit, [build and run](#2-build-and-run) again.

=== "Memory reuse"

    For a stream of configurations, keep the result and output string between reads. Replace the contents of the `try` block with:

    ```cpp
    Server server;
    std::string out;
    for (const auto json : {input, R"({"host":"edge"})"})
    {
        yyjson::read_into(json, server);
        yyjson::write(server, out);
        std::cout << out << '\n';
    }
    ```

    ```text
    {"host":"localhost","port":8080}
    {"host":"edge","port":80}
    ```

    `read_into` can [reuse storage](performance.md#reuse-the-result-object-and-the-output-string) without retaining old field values. The second input omits `port`, so the port returns to `80`. For a [partial update](direct-read-write.md#replace-or-patch) that keeps `8080`, use `merge_into` instead.

=== "Validation and schema"

    Add this rule between the definition of `Server` and `main`. It requires `port` and limits its range.

    ```cpp
    template <>
    inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
        yyjson::field("port", yyjson::required,
                      yyjson::minimum(1), yyjson::maximum(65535)));
    ```

    Change `8080` in the input to `0`. The reader now rejects the configuration at `/port` before the program can assign `443`.

    To export the same rule as JSON Schema, replace `#include "cpp_yyjson.hpp"` with `#include "cpp_yyjson_schema.hpp"`. Keep the annotation and replace the entire body of `main` with:

    ```cpp
    std::cout << yyjson::json_schema<Server>().write(
        yyjson::WriteFlag::PrettyTwoSpaces) << '\n';
    ```

    `json_schema<Server>()` describes the JSON you can pass to `read<Server>`. The `.write()` call returns the schema as text. The schema lists `port` in `required` and sets `minimum` to `1` and `maximum` to `65535`.

    What if the program accepts a missing `port` but always writes the port number? See [why the same type can have two schemas](schema-overview.md#read-or-write).

## Locate a type error { #3-try-a-type-error }

In the [original program](#1-read-and-write-a-struct), replace the declaration of `input` in `main.cpp` with this one. The only change inside the JSON is the pair of quotes around `8080`:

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

*   **Existing project:** [Link your CMake target](installation.md#add-the-library-to-cmake) and try a [default-initializable aggregate](rules-structs.md#reflection) from your application. For a default-constructible class with its own constructor, [register the public fields](cpp-type-conversions.md#register-a-class-with-a-constructor). If the JSON keys differ from the member names, [map them with annotations](field-names-and-defaults.md#rename-a-json-key).
*   **Known input format:** [Read nested structs and containers](direct-read-write.md), then [require fields and limit their values](annotations.md).
*   **Variable input format:** To preserve unknown keys, [edit a copy of the document](dom.md). If only one field varies, [keep that field as JSON](mixed.md).
*   **Performance:** [Compare direct reads and writes with DOM conversion](benchmarks.md#read-and-write-c-structs).
*   **Existing schema:** [Generate the C++ types](schema-codegen.md) instead of declaring them by hand.

For a specific task, such as [loading the configuration from disk](files-and-formats.md#read-a-json-file-into-a-struct), use the [how-to index](how-to.md).
