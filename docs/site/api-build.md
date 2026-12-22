# Build configuration

See [Installation](installation.md) for a minimal consumer project. To generate C++ from a schema, [install the CLI](installation.md#generate-c-from-a-schema). Follow the [CLI](codegen-cli.md) or [CMake](schema-cmake.md) instructions.

## Compiler support

Use a C++20 compiler and standard library with ranges support. The bundled backend also needs a C compiler. The 2.7.0 release covers these toolchains:

*   GCC 13–16 and Clang 17–22
*   AppleClang 16 (Xcode 16.2), 17 (Xcode 26.3) and 21 (Xcode 26.6)
*   MSVC `cl` and `clang-cl` on `windows-2022` and `windows-2025`

GCC 16 also supports [C++26 reflection](rules-structs.md#reflection) with `-std=c++26 -freflection`. With MSVC 19.44 and STL 14.44.35207 on `windows-2022`, a Debug build with iterator debugging can report C2131 during constant evaluation of schema checks. This affected validated reads and writes of generated models containing `extra_keys` maps. The Windows test suite uses Release.

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `CPPYYJSON_ENABLE_AVX2` | `OFF`, but `ON` when `CPPYYJSON_BUILD_BENCH=ON` on x86-64 | `ON` compiles the backend with AVX2 in addition to SSE2; the binary then requires an AVX2-capable CPU. |
| `CPPYYJSON_USE_BUNDLED_YYJSON` | `ON` | `OFF` uses an external yyjson package instead of the bundled backend. |
| `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION` | `ON` | `OFF` uses an [external field-reflection package](#external-field-reflection) instead of the bundled header. |
| `CPPYYJSON_BUILD_CODEGEN` | `OFF` | Build the optional [`cpp-yyjson-codegen` CLI](codegen-cli.md) for JSON Schema and OpenAPI input. |
| `CPPYYJSON_READER_DEPTH_LIMIT`, `CPPYYJSON_WRITER_DEPTH_LIMIT` | Empty (no limit) | Set `YYJSON_SIMD_READER_DEPTH_LIMIT` and `YYJSON_SIMD_WRITER_DEPTH_LIMIT` on the bundled backend. |
| `CPPYYJSON_DISABLE_FILE` | `OFF` | Define `YYJSON_SIMD_DISABLE_FILE` on the bundled backend. |
| `CPPYYJSON_DISABLE_HUGE_PAGES` | `OFF` | Disable huge pages on the bundled backend. |
| `CPPYYJSON_RECURSION_DEPTH_LIMIT` | Empty (256) | Limits how deeply values of [recursive types](rules-recursive.md#recursive-types) are read. `0` removes the limit. |
| `CPPYYJSON_BUILD_TEST` | `ON` for a top-level build, otherwise `OFF` | Build the test suite. |
| `CPPYYJSON_BUILD_BENCH` | `OFF` | Build tests and benchmarks. |
| `CPPYYJSON_CHECK_CONSUMER_WARNINGS` | `OFF` | Build the direct-include warning check described [below](#building-this-repository). |

## Link-time optimization

`cpp_yyjson_enable_lto(<target>)` enables link-time optimization for `<target>` and for the backend. The backend then also keeps machine code beside the bitcode, with `-ffat-lto-objects`, so that targets without link-time optimization can still link it. GCC and Clang 18 or later support that option. With Clang 17 or earlier and with MSVC, call `cpp_yyjson_enable_lto()` for every target in the build that links cpp-yyjson; otherwise the link fails with `file format not recognized`.

`cpp_yyjson_enable_lto` is available when cpp-yyjson is added with `add_subdirectory` or `FetchContent`, but not with `find_package`. It enables link-time optimization only in the `Release` and `RelWithDebInfo` configurations. If the compiler does not support link-time optimization, it gives a CMake warning and changes nothing. With an external yyjson, it enables link-time optimization only for `<target>`.

## Options with an external yyjson

With `CPPYYJSON_USE_BUNDLED_YYJSON=OFF`, setting a positive reader or writer depth limit or enabling either `CPPYYJSON_DISABLE_*` switch causes a configuration error.

For the bundled backend, `CPPYYJSON_READER_DEPTH_LIMIT`, `CPPYYJSON_WRITER_DEPTH_LIMIT` and `CPPYYJSON_DISABLE_FILE` define the corresponding yyjson [compile-time options](https://ibireme.github.io/yyjson/doc/doxygen/html/building-and-testing.html#compile-time-options) with the prefix `YYJSON_SIMD_`, both for the backend and for your code.

`CPPYYJSON_DISABLE_HUGE_PAGES` also requires the bundled backend. It defines `YYJSON_SIMD_DISABLE_HUGE_PAGES` only for the backend, because only the bundled yyjson has this option.

With an external yyjson:

*   define the `YYJSON_*` option when you build yyjson instead;
*   also define `YYJSON_READER_DEPTH_LIMIT` for your code, because `read<T>`, `read_into` and `merge_into` apply the limit that the header sees.

`CPPYYJSON_RECURSION_DEPTH_LIMIT` works with either backend.

## Backend versions

The bundled backend is based on upstream yyjson 0.13.0 and supports every function and flag in this reference. A note such as `for yyjson >= v0.13.0` applies only when cpp-yyjson is built with an external yyjson.

Use `CPPYYJSON_BACKEND_VERSION_HEX` to check the backend that cpp-yyjson uses. For example, `#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000D00` selects the [DOM buffer overload](dom-memory.md#write-into-an-existing-buffer). `yyjson::yyjson_required_version` is the minimum accepted version (`0x000600`, or 0.6.0), not the version in use.

The data binding API reads and writes directly only with the bundled backend or an external yyjson 0.12.0 or later. With an older external yyjson:

*   `read<T>` reads a document and casts it;
*   `read_into` assigns the result of `read<T>`, and reuses no memory;
*   `merge_into` merges a document;
*   `write` builds a document and writes it.

The additional document can increase runtime and memory use. A caster that takes [`json_view`](api-casters.md#yyjsonjson_view) requires 0.12.0 or later even when casting from a DOM. For older backends, use a [DOM parameter](rules-casters.md#reading-a-json-value-in-a-caster).

## External field-reflection { #external-field-reflection }

cpp-yyjson uses [field-reflection](https://github.com/yosh-matsuda/field-reflection) to find the names of fields and enumerators. From 2.8, the bundled copy is `cpp_yyjson/field_reflection.hpp`. An installation therefore does not replace the `field_reflection.hpp` of a separate field-reflection package. The bundled path is an implementation detail. Do not include it directly.

If your program also includes `<field_reflection.hpp>`, configure cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF`. The two copies cannot be used in one translation unit. This option is independent of `CPPYYJSON_USE_BUNDLED_YYJSON`.

With `OFF`, cpp-yyjson requires field-reflection 1.2.0 or later:

*   As a subproject, cpp-yyjson uses an existing `field_reflection::field_reflection` target. Otherwise, it looks for the CMake package.
*   An installed cpp-yyjson package looks for field-reflection when you call `find_package(cpp_yyjson)`. Link only `cpp_yyjson::cpp_yyjson`.
*   Without CMake, define `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=0` in every translation unit that includes cpp-yyjson. Add the directory of the external header to the include path.

Versions before 2.8 installed `field_reflection.hpp` next to `cpp_yyjson.hpp`. If you upgrade in the same prefix, remove that file before you install field-reflection. If you copy the headers by hand, copy the `cpp_yyjson` directory too.

## Backend migration from 2.6 { #backend-migration }

In 2.7, the bundled C API uses `yyjson_simd.h` and `yyjson_simd_` names. Upstream `yyjson.h` can now appear in the same translation unit. Its `YYJSON_VERSION_HEX` describes upstream yyjson only. Rebuild all consumers together.

| In 2.6 | In 2.7 with either backend |
| --- | --- |
| `yyjson_alc` | [`yyjson::allocator`](api-concepts.md#yyjsonallocator_like) |
| `yyjson::yyjson_allocator<T>` | `yyjson::allocator_like<T>` (the old name still works) |
| `YYJSON_PADDING_SIZE` | `yyjson::padding_size` |
| `YYJSON_READ_ERROR_MEMORY_ALLOCATION` | `yyjson::ReadErrorCode::MemoryAllocation` |
| `YYJSON_WRITE_ERROR_INVALID_PARAMETER` | `yyjson::WriteErrorCode::InvalidParameter` |

`yyjson::allocator` names `yyjson_simd_alc` with the bundled backend and `yyjson_alc` with an external backend. These are distinct types. Do not cast pointers between them. To reuse the callbacks of an existing `yyjson_alc` named `pool`, copy them with their context:

```cpp
yyjson::allocator callbacks{pool.malloc, pool.realloc, pool.free, pool.ctx};
auto doc = yyjson::read(input, callbacks);
```

The copy does not own the pool. Keep `callbacks` and the pool's storage [alive until you release the result](api-lifetimes.md#written-strings-and-allocators).

Without CMake, compile `src/yyjson_simd.c` as C and include `yyjson_simd.h` with the C++ headers. Keep the `cpp_yyjson` directory next to `cpp_yyjson.hpp`. For external yyjson, define `CPPYYJSON_USE_BUNDLED_YYJSON=0` before including cpp-yyjson and link upstream yyjson instead.

## Build this repository { #building-this-repository }

These features apply to the source tree, not the [vcpkg port](installation.md#vcpkg).

The `vcpkg.json` manifest of this repository installs only GoogleTest by default. To build the repository with the vcpkg toolchain and other dependencies, add one of these options:

*   `-DVCPKG_MANIFEST_FEATURES=system-yyjson -DCPPYYJSON_USE_BUNDLED_YYJSON=OFF` for the external yyjson. The feature only installs yyjson, and the second option makes the build use it;
*   `-DVCPKG_MANIFEST_FEATURES=bench` for the benchmark libraries.

With GCC or Clang and the bundled backend, set `-DCPPYYJSON_CHECK_CONSUMER_WARNINGS=ON` to build the `consumer_warnings` target. It compiles one sample consumer that includes the bundled headers directly, with `-I` instead of `-isystem`. The target checks that consumer with `-Wall -Wextra -Wpedantic -Werror`.
