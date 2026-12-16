# Installation

For a new project, the [Quick start](quick-start.md) gives you a complete program and CMake build. For an existing project, choose **one** of the three ways below to provide the `cpp_yyjson::cpp_yyjson` target.

## Requirements

Use CMake 3.16 or later and a C++20 compiler with ranges support. The default build also needs a C compiler for [yyjson](acknowledgements.md#yyjson). The library is not header-only.

The [tested toolchains](api-build.md#compiler-support) include GCC 13–16, Clang 17–22, AppleClang and MSVC. The examples use C++20 and do not require C++26 reflection.

## Add the library to CMake

Place one of these snippets after `project(...)` in your `CMakeLists.txt`.

=== "Fetch a release"

    CMake uses Git to fetch the release. The empty submodule list skips the benchmark data.

    ```cmake
    include(FetchContent)
    FetchContent_Declare(cpp_yyjson
        GIT_REPOSITORY https://github.com/yosh-matsuda/cpp-yyjson.git
        GIT_TAG v2.6.0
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

    If you installed cpp-yyjson with CMake, load its exported target:

    ```cmake
    find_package(cpp_yyjson CONFIG REQUIRED)
    ```

    If CMake cannot find the package, pass `-DCMAKE_PREFIX_PATH=/path/to/prefix` when configuring your project. Use the installation prefix, not the include directory.

After your `add_executable` or `add_library` call, link the target. Replace `my_app` with your target's name:

```cmake
target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)
```

This supplies the include path, enables C++20 and links the backend. Include `cpp_yyjson.hpp` for data binding and the DOM, or `cpp_yyjson_schema.hpp` for those APIs plus JSON Schema output.

## Use an existing yyjson

From 2.7, the [bundled backend](acknowledgements.md) and upstream yyjson can coexist. If another dependency uses yyjson, you can keep the default. To share its yyjson library, configure the **source build** of cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`. An installed cpp-yyjson package already has its backend selected.

Use the same backend in all translation units that include cpp-yyjson. If you use C names directly, see [migration from 2.6](api-build.md#backend-migration).

External yyjson 0.6.0 or later is supported. Use 0.12.0 or later for direct reads and writes. With older versions, the library builds an intermediate document. See [backend versions](api-build.md#backend-versions).

## Generate C++ from a schema

Enable `-DCPPYYJSON_BUILD_CODEGEN=ON` in the source build for the optional `cpp-yyjson-codegen` CLI. It generates types from [JSON Schema](schema-codegen.md#json-schema-input) or [OpenAPI](schema-codegen.md#openapi-component-schemas). You do not need the CLI to export a schema from a C++ type.
