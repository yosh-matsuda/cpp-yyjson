# Installation

For a new project, the [Quick start](quick-start.md) gives you a complete program and CMake build. For an existing project, use [vcpkg](#vcpkg) or choose another [CMake setup](#add-the-library-to-cmake).

## Requirements

Use CMake 3.16 or later and a C++20 compiler with ranges support. The default build also needs a C compiler for [yyjson](acknowledgements.md#yyjson). The library is not header-only.

The [tested toolchains](api-build.md#compiler-support) include GCC 13–16, Clang 17–22, AppleClang and MSVC. The examples use C++20 and do not require C++26 reflection.

## Install with vcpkg { #vcpkg }

The [cpp-yyjson 2.7.0 port](https://github.com/microsoft/vcpkg/tree/master/ports/cpp-yyjson) builds the bundled SIMD backend as a static library. vcpkg installs `field-reflection` as a dependency.

For a new manifest project, run `vcpkg new --application` in your project directory. If you already have `vcpkg.json`, use it. Choose one command:

| Installation | Manifest mode | Classic mode |
| --- | --- | --- |
| Library | `vcpkg add port cpp-yyjson` | `vcpkg install cpp-yyjson` |
| Library and host CLI | `vcpkg add port "cpp-yyjson[codegen]"` | `vcpkg install "cpp-yyjson[codegen]"` |

If your manifest uses a registry baseline that predates the port, run `vcpkg x-update-baseline`. Review the changes to other dependencies before you commit the update.

In [the CMake setup below](#add-the-library-to-cmake), choose **Use an installed package**. The vcpkg port is `cpp-yyjson`. The CMake package is `cpp_yyjson`.

Set `VCPKG_ROOT` to your vcpkg directory. In a POSIX shell, configure your project with the vcpkg toolchain:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build
```

In manifest mode, the toolchain installs the dependencies during CMake configuration.

## Add the library to CMake

Place one of these snippets after `project(...)` in your `CMakeLists.txt`.

=== "Fetch a release"

    CMake uses Git to fetch the release. The empty submodule list skips the benchmark data.

    ```cmake
    include(FetchContent)
    FetchContent_Declare(cpp_yyjson
        GIT_REPOSITORY https://github.com/yosh-matsuda/cpp-yyjson.git
        GIT_TAG v2.7.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES "")
    FetchContent_MakeAvailable(cpp_yyjson)
    ```

=== "Use a checkout"

    If you already have a copy of the source tree at `vendor/cpp-yyjson`, build it as part of your project:

    ```cmake
    add_subdirectory(vendor/cpp-yyjson)
    ```

=== "Use an installed package"

    If you installed cpp-yyjson with vcpkg or CMake, load its exported target:

    ```cmake
    find_package(cpp_yyjson CONFIG REQUIRED)
    ```

    For vcpkg, use the [toolchain file](#vcpkg). For a custom installation prefix, pass `-DCMAKE_PREFIX_PATH=/path/to/prefix` when configuring your project. Use the installation prefix, not the include directory.

After your `add_executable` or `add_library` call, link the target. Replace `my_app` with your target's name:

```cmake
target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)
```

This supplies the include path, enables C++20 and links the backend. Include `cpp_yyjson.hpp` for data binding and the DOM, or `cpp_yyjson_schema.hpp` for those APIs plus JSON Schema output.

## Use an existing yyjson

From 2.7, the [bundled backend](acknowledgements.md) and upstream yyjson can coexist. If another dependency uses yyjson, you can keep the default. To share its yyjson library, configure the **source build** of cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`. An installed cpp-yyjson package already has its backend selected.

Use the same backend in all translation units that include cpp-yyjson. If you use C names directly, see [migration from 2.6](api-build.md#backend-migration).

External yyjson 0.6.0 or later is supported. Use 0.12.0 or later for direct reads and writes. With older versions, the library builds an intermediate document. See [backend versions](api-build.md#backend-versions).

If your program also uses field-reflection, [select the external package](api-build.md#external-field-reflection).

## Generate C++ from a schema

The optional `cpp-yyjson-codegen` CLI generates types from [JSON Schema](schema-codegen.md#json-schema-input) or [OpenAPI](schema-codegen.md#openapi-component-schemas). Select the [`codegen` feature in vcpkg](#vcpkg) or enable `-DCPPYYJSON_BUILD_CODEGEN=ON` in a source build. You do not need the CLI to export a schema from a C++ type.
