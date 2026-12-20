# Generate a header with CMake { #generating-a-header-with-cmake }

`cpp_yyjson_generate()` runs the CLI during a consumer build and tracks schema dependencies. The default installation contains only the library. With [vcpkg](installation.md#vcpkg), select the `codegen` feature and skip the source build below.

To install the CLI from source, run these commands from the cpp-yyjson source root with your chosen installation prefix:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCPPYYJSON_BUILD_CODEGEN=ON -DCPPYYJSON_BUILD_TEST=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix /path/to/prefix
```

Configure your project with the vcpkg toolchain or set `CMAKE_PREFIX_PATH` to your installation prefix. For a complete consumer project, see [Generate the header with CMake](schema-codegen.md#generate-the-header-with-cmake). Call `cpp_yyjson_generate()` in the directory that defines the target:

```cmake
cmake_minimum_required(VERSION 3.21)
project(example LANGUAGES CXX)
find_package(cpp_yyjson CONFIG REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE cpp_yyjson::cpp_yyjson)
cpp_yyjson_generate(example schema.json OUTPUT generated/model.hpp
                    NAMESPACE api ROOT_NAME Message MODEL write)
```

`MODEL write` selects a type for JSON that `example` sends. For JSON it receives, use `MODEL read` (the default). [The model affects how the type handles missing keys](schema-codegen.md#choose-a-read-or-write-model). `OUTPUT` names the header in either case.

The function adds the header and its include directory to `example`. Use `#include "model.hpp"` in `main.cpp`. Relative input paths start in the current source directory. Relative output paths start in the current binary directory. Without `OUTPUT`, the header name is the input name up to its first dot, followed by `.hpp`.

| CMake argument | CLI equivalent or effect |
| --- | --- |
| `MODEL read` or `MODEL write` | `--model=read` (default) or `--model=write` |
| `INPUT json-schema` or `INPUT openapi` | `--input=json-schema` (default) or `--input=openapi` |
| `NAMESPACE ns`, `ROOT_NAME name` | `--namespace ns`, `--root-name name` |
| `RESOURCES uri file [uri file ...]` | One `--resource URI FILE` per draft-07 resource. Relative file paths start in the current source directory. |
| `CPP26`, `FORMATS assertion` | `--cpp26`, `--formats=assertion` |
| `NO_PATTERN` | `--no-pattern` |
| `MAP std::unordered_map` | `--map=std::unordered_map`. `std::flat_map` needs C++23. |
| `WARNINGS_AS_ERRORS` | `--warnings-as-errors` |
| `WARNINGS_AS_ERRORS metadata-loss rejects-valid` | `--warnings-as-errors=metadata-loss,rejects-valid` |
| `PRIVATE` (default), `PUBLIC`, `INTERFACE` | Visibility of the generated include directory |
| `DEPENDS file...` | Additional build dependencies |

Warning promotion applies only to generation. A promoted warning stops the build and leaves the existing header unchanged. `yyjson::strict` controls a read at run time.

Quote each resource file path that contains spaces. `RESOURCES` does not accept semicolons or generator expressions in a URI or file path.

The function invokes the same executable as the CLI. It needs CMake 3.21 or later with Ninja, Makefiles, Visual Studio or Xcode. The library alone keeps its existing CMake requirements.

When cross-compiling, the vcpkg `codegen` feature supplies the host CLI and sets `CPPYYJSON_CODEGEN_EXECUTABLE` unless you override it. For other cross-compilation setups, set `CPPYYJSON_CODEGEN_EXECUTABLE` to a matching CLI built for the host.

## References to other files

For 2020-12 and OpenAPI input, a relative `$ref` starts in the directory of the referring document. For example, `../common/types.json#/$defs/Item` selects a definition in a JSON Schema file. `models.json#/components/schemas/Item` selects an OpenAPI component of the same dialect. A relative filename without a fragment selects the schema at the file root. The CLI loads referenced files as JSON and does not fetch URLs. In these dialects, it does not resolve anchors, use `$id` to change the base URI, or resolve external references from standard input.

For a **2020-12 entry with `$id`**, use fragment-only references. The root `$id` must be an absolute URI with no fragment or an empty fragment. The CLI rejects any URI before `#` in a `$ref`, even if it repeats the root `$id`. Both regenerated schemas omit that identifier and the CLI reports `metadata-loss`.

The CLI also rejects `$id`, `$anchor` and `$dynamicAnchor` in nested schemas of a 2020-12 entry, including unused definitions. For **draft-07**, use `RESOURCES` with the [URI registration rules](schema-input.md#register-draft-07-resources) instead.

The CMake function tracks transitive references. Editing a referenced file regenerates the header on the next build. Avoid `#` and `$` in filenames for the CMake function: CMake can drop their depfile escapes. A JSON Pointer fragment such as `#/$defs/Item` does not form part of the filename. For another build system, `--depfile model.d -o model.hpp` writes a Make-style dependency rule.
