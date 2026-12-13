# Benchmark results

Full results for the benchmarks summarised in the [README](../../README.md#performance). They cover the two APIs of cpp-yyjson separately: the [DOM API](#dom-api), which reads JSON into a document and writes documents, against other JSON libraries on ten documents, and the [data binding API](#data-binding-api), which reads JSON into C++ types and writes them, against [Glaze](https://github.com/stephenberry/glaze) and [reflect-cpp](https://github.com/getml/reflect-cpp) on seven of them and on two small messages cut out of them.

1.  [Method](#method)
    1.  [Read path diagnostics](#read-path-diagnostics)
    1.  [What is compared](#what-is-compared)
2.  [DOM API](#dom-api)
    1.  [Read performance](#read-performance)
    2.  [Write performance](#write-performance)
3.  [Data binding API](#data-binding-api)

## Method

**Environment.** The benchmarks, compiled with GCC 15.2.0, ran on Ubuntu 26.04.1 LTS with Linux 7.0.0-44-generic. The Intel Core i9-12900K used its 8 P-cores and the `performance` governor, with E-cores, Hyper-Threading and Turbo Boost disabled. Each result is the median of at least 11 repetitions on [google benchmark](https://github.com/google/benchmark) v1.9.5. The runner targets a relative standard error of 0.5% for the median and stops at 101 repetitions. Every benchmark runs in its own process.

**Precision.** Four writes exceeded the target after 101 repetitions. For `write(t)`, the estimated relative standard error was 0.51% on `github_events`, 0.87% on `github_event` and 0.62% on `twitter_status`. For `glz::write`, it was 0.52% on `github_event`. The comparisons between libraries use the medians before the logs round them.

**Libraries.** The vcpkg manifest (baseline `cd61e1e`) provides [yyjson](https://github.com/ibireme/yyjson) 0.12.0, [simdjson](https://github.com/simdjson/simdjson) 4.6.4, [rapidjson](https://github.com/Tencent/rapidjson/) 2025-02-26, [nlohmann-json](https://github.com/nlohmann/json) 3.12.0#2, [Glaze](https://github.com/stephenberry/glaze) 7.8.3 and [reflect-cpp](https://github.com/getml/reflect-cpp) 0.25.0. The datasets are those of [yyjson_benchmark](https://github.com/ibireme/yyjson_benchmark#json-datasets). The December 13, 2026 run measured cpp-yyjson and kept the results for the other libraries from December 9 and 10.

**Build.** All benchmark executables are built with `-O3`, `-march=x86-64-v3` and link-time optimization; they share the measured code, so a flag given to one of them would show up as a difference between the libraries. cpp-yyjson uses the bundled backend with AVX2 enabled, optimized together with the benchmark. [rapidjson](https://github.com/Tencent/rapidjson/) and [nlohmann-json](https://github.com/nlohmann/json) are header-only and compiled with the same options. [simdjson](https://github.com/simdjson/simdjson) and [yyjson](https://github.com/ibireme/yyjson) are the prebuilt vcpkg libraries, built without `-march=x86-64-v3` or link-time optimization; only the inline part of `yyjson.h` is compiled into the benchmark. Glaze is header-only and needs C++23, so its rows come from an executable of its own, built with the same options. reflect-cpp reads and writes JSON through yyjson, the prebuilt vcpkg library above, so its rows also come from an executable of their own, without the bundled backend; its templates are compiled into the benchmark with the same options, and the cpp-yyjson it checks its results against is compiled on that yyjson as well. simdjson 4.6.4 exports its API-misuse checks (`SIMDJSON_DEVELOPMENT_CHECKS`) to release builds; the benchmarks remove them from the inlined code, which includes all of On Demand and the DOM serializer, except its formatting of reals.

<a id="allocator"></a>**Allocator.** glibc's allocator is left at its defaults, except that each process frees one 16 MiB block before measuring. That raises glibc's dynamic `mmap` and trim thresholds as in any long-running program; without it, whether a fresh allocator returned its memory to the kernel after every parse depended on what the process had freed before, and some rows doubled. Blocks above 32 MiB are still mapped afresh on every allocation. For those blocks the bundled backend, and only it, calls `madvise(MADV_HUGEPAGE)` (Linux with glibc; disabled by `YYJSON_DISABLE_HUGE_PAGES`), which in Ubuntu's default `madvise` mode cuts their page faults by up to 512 times. The rows of `fgo` and `otfcc` with a fresh allocator therefore reflect this platform; elsewhere, and for the other libraries, reusing the allocator is what avoids the faults.

The benchmark programs are in [`test`](../../test), and [`run_benchmarks.sh`](run_benchmarks.sh) reproduces the results and the charts. The raw logs are [cpp_yyjson_bench_read.log](../../test/cpp_yyjson_bench_read.log), [yyjson_bench_read.log](../../test/yyjson_bench_read.log), [cpp_yyjson_bench_write.log](../../test/cpp_yyjson_bench_write.log), [yyjson_bench_write.log](../../test/yyjson_bench_write.log), [cpp_yyjson_bench_typed.log](../../test/cpp_yyjson_bench_typed.log), [glaze_bench_typed.log](../../test/glaze_bench_typed.log) and [reflectcpp_bench_typed.log](../../test/reflectcpp_bench_typed.log). All times are in `ms`, except those of the data binding API, which are in `µs`.

### Read path diagnostics

On 64-bit x86 or Arm Linux, a test build with the bundled backend provides two optional targets. Use a build without LTO. These diagnostics do not contribute to the charts. The following commands assume Ninja Multi-Config:

```sh
cmake --build build --config Release --target count_read_paths bench_read_paths
build/test/Release/count_read_paths translated 100000 last
build/test/Release/bench_read_paths translated 100000 last
```

For a single-configuration generator such as Ninja or Unix Makefiles, configure with `-DCMAKE_BUILD_TYPE=Release`. Omit `--config Release` from the build command. Run both programs from `build/test/` instead of `build/test/Release/`.

Run one case per process. Give the case name and a positive count. The input contains an array under `values` and a trailing `id`. The programs check the result or the expected diagnostic.

| Case | Count | What the reader does |
| --- | --- | --- |
| `partial`, `local` | Spins | Skip the array and read `id` directly or through a DOM caster |
| `spins`, `variant`, `caster` | Spins | Read alternating 1 and -1 into bytes, variants or elements with a DOM caster |
| `sparse`, `translated`, `sink` | Terms | Read `[1.5,0,1]` terms into a vector, through a translator or into a registered sink |
| `dense`, `nested` | Rows | Read 100 integers per row without constraints or with nested `items` |

For `sparse`, `translated`, `sink` and `nested`, append `first`, `middle` or `last` to violate `maximum` in that row. Omit the argument for valid input.

`bench_read_paths` reports the time for one read in nanoseconds, excluding input construction, result checks and result destruction. Repeat the process on an idle machine before comparing times. Both programs report the process peak RSS from `VmHWM` in KiB, including input construction.

`count_read_paths` uses linker probes instead of timing. `initial_dom` reports whether the type selects a whole document before reading. `attempts` counts calls to `yyjson_read_opts`, including retries and diagnostic reads. `requested_bytes` sums the input lengths, which can overlap. `failed_offsets` sums the reported offsets of failed attempts. `documents` counts successful parses and `largest_dom_bytes` gives the largest input span that one parse consumed.

For these compact inputs, compare `largest_dom_bytes` with `input_bytes` to distinguish a field document from a whole document. A whole document with `initial_dom=0` can indicate a retry. `allocations` and `allocation_bytes` count requests to `malloc`, `calloc`, `realloc` and ordinary throwing `new` and `new[]` during the read. They exclude calls inside shared libraries and count the full requested size of each reallocation, not the change in live memory.

### What is compared

Each library is compared through the interface it offers for the task, and only where that interface does the same work as cpp-yyjson:

*   **DOM API, on the ten documents.** A library takes part when it reads a whole document into a value tree that the caller can walk in any order, or writes such a tree back to JSON text: [yyjson](https://github.com/ibireme/yyjson), [simdjson](https://github.com/simdjson/simdjson) (its DOM, and On Demand as its fastest way of reading), [rapidjson](https://github.com/Tencent/rapidjson/) and [nlohmann-json](https://github.com/nlohmann/json). Every reading row visits every element and checks the counts and sums it collects; every writing row checks once that its output is valid JSON with as many elements at the top level as the document. A library appears in the reused sections only when it has a public way to reuse its parser, allocator or output buffer.
*   **DOM API, building documents.** Only the [yyjson](https://github.com/ibireme/yyjson) C API, one row per code path of the C++ layer, to show what that layer costs.
*   **Data binding API.** Libraries that read JSON into C++ structs and write them back without a hand-written mapping per member: [Glaze](https://github.com/stephenberry/glaze) and [reflect-cpp](https://github.com/getml/reflect-cpp), on the same structs.

Glaze also has a generic JSON value, `glz::generic`, which would qualify for the DOM API comparison. It is left out because it is not the interface Glaze is designed around, and Glaze is compared on the data binding API instead. Why `simdjson::to_json` is not on the data binding API is explained under [Write performance](#write-performance).

## DOM API

The [README](../../README.md#dom-api-vs-other-libraries) gives the slowest and the fastest of the ten documents. The 48.8 MB `fgo` and the 66.4 MB `otfcc` account for most of the total time. By total read time, cpp-yyjson is 1.68x faster than [yyjson](https://github.com/ibireme/yyjson), 2.15x faster than [simdjson](https://github.com/simdjson/simdjson) DOM, 2.29x faster than [rapidjson](https://github.com/Tencent/rapidjson/) and 9.54x faster than [nlohmann-json](https://github.com/nlohmann/json). By total write time, it is 1.59x faster than [yyjson](https://github.com/ibireme/yyjson), 3.98x faster than [rapidjson](https://github.com/Tencent/rapidjson/), 4.58x faster than [simdjson](https://github.com/simdjson/simdjson) and 7.19x faster than [nlohmann-json](https://github.com/nlohmann/json). Only the two large documents receive the [huge-page advice](#allocator) of the bundled backend. On prepared buffers, cpp-yyjson is 1.33x ahead of [simdjson](https://github.com/simdjson/simdjson) On Demand with fresh parsers and allocators, and 1.19x with them reused.

### Read performance

Each measurement parses a document and visits all of its elements. The parsing methods of the libraries are not interchangeable, because some require a buffer that is writable, padded and safe to destroy, so the charts are separated by what the caller can guarantee about the input:

*Read-only fixed-length input*
: A plain read-only string, as received from a file or a network. In-situ parsing needs a copy first, and rows marked `copy + in-situ` or `copy + pad` include that copy and its padding in the measured time.

*Caller-prepared writable/padded buffer*
: The caller already owns a buffer that may be destroyed, so its preparation is not measured. [rapidjson](https://github.com/Tencent/rapidjson/) needs no padding for in-situ parsing; [yyjson](https://github.com/ibireme/yyjson) and [simdjson](https://github.com/simdjson/simdjson) do.

Each chart is further split into a new parser/allocator per parse and a reused one, as in a server that reads many documents. cpp-yyjson and [yyjson](https://github.com/ibireme/yyjson) size a pool allocator from the input length, [rapidjson](https://github.com/Tencent/rapidjson/) takes allocators that are cleared after each parse, and a [simdjson](https://github.com/simdjson/simdjson) parser is reusable. [nlohmann-json](https://github.com/nlohmann/json) allocates every value separately and has no parser to reuse, so it appears only in the first section and only on the read-only input. In the reused section of the read-only input, every library also reuses the buffer it copies the input into, so the two sections differ only in the reuse.

[simdjson](https://github.com/simdjson/simdjson) offers "DOM" and "On Demand". On Demand is faster but is a forward-only iterator over a padded input, so it appears only as a padded row.

#### Read-only fixed-length input

<img src="images/read_canada_fixed_input.svg" width="48%"></img>
<img src="images/read_citm_catalog_fixed_input.svg" width="48%"></img>
<img src="images/read_fgo_fixed_input.svg" width="48%"></img>
<img src="images/read_github_events_fixed_input.svg" width="48%"></img>
<img src="images/read_gsoc-2018_fixed_input.svg" width="48%"></img>
<img src="images/read_lottie_fixed_input.svg" width="48%"></img>
<img src="images/read_otfcc_fixed_input.svg" width="48%"></img>
<img src="images/read_poet_fixed_input.svg" width="48%"></img>
<img src="images/read_twitter_fixed_input.svg" width="48%"></img>
<img src="images/read_twitterescaped_fixed_input.svg" width="48%"></img>

#### Caller-prepared writable/padded buffer

<img src="images/read_canada_prepared_input.svg" width="48%"></img>
<img src="images/read_citm_catalog_prepared_input.svg" width="48%"></img>
<img src="images/read_fgo_prepared_input.svg" width="48%"></img>
<img src="images/read_github_events_prepared_input.svg" width="48%"></img>
<img src="images/read_gsoc-2018_prepared_input.svg" width="48%"></img>
<img src="images/read_lottie_prepared_input.svg" width="48%"></img>
<img src="images/read_otfcc_prepared_input.svg" width="48%"></img>
<img src="images/read_poet_prepared_input.svg" width="48%"></img>
<img src="images/read_twitter_prepared_input.svg" width="48%"></img>
<img src="images/read_twitterescaped_prepared_input.svg" width="48%"></img>

#### Findings

**Against [yyjson](https://github.com/ibireme/yyjson).** cpp-yyjson reads the string-heavy `gsoc-2018` and `github_events` in 55% and 67% of the time of yyjson. It takes 73% and 77% on the indented `citm_catalog` and `twitter`, and 88% on the number-heavy `canada`. On `fgo` and `otfcc` it takes 56% and 60%, mostly because of the huge pages. With the allocator reused on both sides it takes 90% and 96%. The SIMD string paths account for most of the gain on the string-heavy documents. The bundled parser skips predicted indentation on the indented documents, and link-time optimization saves a few percent throughout.

**Against [simdjson](https://github.com/simdjson/simdjson).** On a prepared buffer cpp-yyjson is ahead of On Demand by 9% on `twitter` to 51% on `twitterescaped`. With the parser and allocator reused, the range is 7% to 50%. The margin on `fgo` and `otfcc` is 44% and 28% fresh against 16% and 20% reused. The huge pages account for the difference. The prebuilt simdjson library selects its SIMD kernels at run time and uses the full instruction set of this machine.

**Against [nlohmann-json](https://github.com/nlohmann/json).** cpp-yyjson takes 4% to 11% of the time, the least on the string-heavy `github_events` and the most on `otfcc`. nlohmann-json allocates every value, string and container separately.

**Reusing the allocator** saves about 18% on `fgo` and `otfcc` (55.0 to 44.9 ms and 122.1 to 100.1 ms). It saves little time on the eight smaller documents. Only the large documents need blocks that glibc maps afresh on every parse.

**In-situ parsing** pays off only when the caller already owns the buffer. On a read-only input the copy cancels most of the gain on the eight smaller documents. It costs 26% and 16% on `fgo` and `otfcc`, because the copy is a `std::string` that gets no huge pages.

### Write performance

Writing is measured in two ways:

*Document serialization*
: The ten datasets are parsed outside the measurement, and each library turns its own document back into JSON text. These charts compare cpp-yyjson with the other libraries.

*Document building*
: An array or object of 1,000,000 elements is built and serialized. These charts compare cpp-yyjson only with the [yyjson](https://github.com/ibireme/yyjson) C API, one row per code path of the interface, to show what the C++ layer costs.

[simdjson](https://github.com/simdjson/simdjson) serializes its DOM with `simdjson::to_string` and takes part in the first. Its builder for C++ values, `simdjson::to_json`, is not compared on the [data binding rows](#data-binding-api): it writes a struct only through C++26 reflection, which the other executables are not built with, simdjson 4.6.4 does not compile a `std::optional` member, and 5.0 still writes a `std::variant` member as `{}`.

#### Document serialization

Each chart is split into a new output buffer per write, which is what `dump()`-style interfaces do, and a reused one. cpp-yyjson and [yyjson](https://github.com/ibireme/yyjson) reuse an allocator and [rapidjson](https://github.com/Tencent/rapidjson/) its `StringBuffer`; [nlohmann-json](https://github.com/nlohmann/json) and [simdjson](https://github.com/simdjson/simdjson) always return a new `std::string` and appear only in the first section.

<img src="images/write_canada_document.svg" width="48%"></img>
<img src="images/write_citm_catalog_document.svg" width="48%"></img>
<img src="images/write_fgo_document.svg" width="48%"></img>
<img src="images/write_github_events_document.svg" width="48%"></img>
<img src="images/write_gsoc-2018_document.svg" width="48%"></img>
<img src="images/write_lottie_document.svg" width="48%"></img>
<img src="images/write_otfcc_document.svg" width="48%"></img>
<img src="images/write_poet_document.svg" width="48%"></img>
<img src="images/write_twitter_document.svg" width="48%"></img>
<img src="images/write_twitterescaped_document.svg" width="48%"></img>

#### Document building

The cpp-yyjson rows are labelled by the API used:

*cpp-yyjson*
: A new document for each iteration.

*cpp-yyjson single*
: The same with one allocator reused across iterations.

*cpp-yyjson range*
: A whole range converted into an array in one call instead of appended element by element.

*cpp-yyjson reflection* / *cpp-yyjson macro*
: A user-defined struct converted by compile-time field reflection or by `VISITABLE_STRUCT` registration.

The `*_string` and `*_string_copy` charts differ in whether the strings are referenced or copied into the document. `array_string` and `array_long_string` write the same number of characters, a million strings of about six characters against ninety thousand of sixty-four, so they differ only in the length of a string.

<img src="images/write_array_int64.svg" width="48%"></img>
<img src="images/write_array_double.svg" width="48%"></img>
<img src="images/write_array_double_append.svg" width="48%"></img>
<img src="images/write_array_string.svg" width="48%"></img>
<img src="images/write_array_string_copy.svg" width="48%"></img>
<img src="images/write_array_long_string.svg" width="48%"></img>
<img src="images/write_array_long_string_copy.svg" width="48%"></img>
<img src="images/write_array_tuple.svg" width="48%"></img>
<img src="images/write_array_object.svg" width="48%"></img>
<img src="images/write_object_range.svg" width="48%"></img>
<img src="images/write_object_append.svg" width="48%"></img>
<img src="images/write_object_append_string_copy.svg" width="48%"></img>

#### Findings

**Serialization.** cpp-yyjson writes the documents in 17% to 41% of the time of [simdjson](https://github.com/simdjson/simdjson). It takes 10% to 31% of the time of [rapidjson](https://github.com/Tencent/rapidjson/) and 3% to 27% of that of [nlohmann-json](https://github.com/nlohmann/json). Against [yyjson](https://github.com/ibireme/yyjson) it takes 40% on `gsoc-2018`, whose long strings gain from the SIMD string writer. It takes 63% and 73% on the string-heavy `github_events` and `poet`. On the number-only `canada` it takes 75%, with the [xjb64](https://github.com/xjb714/xjb) double writer of the bundled backend.

`fgo` and `otfcc`, at 57% and 66% of yyjson's time, gain mostly from the huge pages of their output buffers. On the other four documents cpp-yyjson takes 76% to 86% of yyjson's time. Reusing the output buffer saves 12% on `fgo` (22.4 to 19.8 ms) and 9% on `otfcc` (45.1 to 41.1 ms). It makes little difference elsewhere.

**Building.** On `array_double_append`, cpp-yyjson takes 0.8% longer than the C API. Converting a whole range in one call takes 14% less time on `array_string` and 2% less on `array_int64`. It counts the elements first and writes them into one block instead of appending one at a time. `array_double` takes 15% less time, mostly because of the double writer of the bundled backend. SIMD string copies in the backend save 75% on `array_long_string` and 49% on `array_long_string_copy`.

`array_tuple`, `array_object`, `object_range`, `object_append` and `object_append_string_copy` build documents with blocks over 32 MiB. They take 9% to 47% less time than the C API, mostly because of huge pages. These rows do not isolate the cost of the interface.

**Choice of API.** Copying strings is a visible cost: `array_string_copy` takes 2.5 times as long as `array_string`, so referencing the strings is worthwhile when their lifetime allows it. Reflection costs no more than `VISITABLE_STRUCT` registration. Reusing the allocator makes no difference here, because these documents are built once per iteration and the allocator is not the bottleneck.

## Data binding API

cpp-yyjson, [Glaze](https://github.com/stephenberry/glaze) and [reflect-cpp](https://github.com/getml/reflect-cpp) read seven of the documents into C++ structs and write the structs back to JSON. The structs are in [`test/bench_typed.hpp`](../../test/bench_typed.hpp) and are the same for all three libraries: they have a member for every key of the document, so no library gains by skipping values, and a key that is not a valid member name, such as `@context` or `public`, is mapped by `yyjson::annotations`, by `glz::meta<T>::rename_key` and by a reflect-cpp processor. A key that only some of the objects have is a `std::optional`, which every library leaves out when it is empty, and a key whose value may be null is a `std::variant<std::monostate, T>`, whose `std::monostate` every library reads from null and writes as null. `twitter` and `twitterescaped` share one struct. `canada` is read a second time into each of three other coordinate types: `float`, `std::variant<std::int64_t, double>`, and, with its coordinates rounded and written as reals such as `-65.0`, `std::int64_t`. Glaze and reflect-cpp do not read a real into an integer, so only cpp-yyjson measures the last.

Two short messages show the fixed cost of a call that the larger documents hide. `github_event` is the first event of `github_events` (1.1 KB) and `twitter_status` is the first status of `twitter` (2.5 KB). Both omit whitespace between tokens. To reduce timing overhead, the benchmark times 100 reads together and reports the time per read. Every row checks once that it read the same object as cpp-yyjson's `read<T>`, or wrote JSON that reads back into it.

Two options of Glaze are changed from their defaults to make the work equal. Reading sets `error_on_unknown_keys = false`, because cpp-yyjson ignores a key that the struct does not have, and writing sets `escape_control_characters = true`, because cpp-yyjson escapes control characters in strings, which JSON requires.

The rows are labelled by the API used:

*cpp-yyjson read&lt;T&gt;* / *cpp-yyjson write(t)*
: The data binding API, which reads into a new object and writes into a new string.

*cpp-yyjson DOM: read + cast&lt;T&gt;* / *cpp-yyjson DOM: value(t).write()*
: The DOM API, which reads a document and casts it, or builds a document from the object and writes it. This is how cpp-yyjson converted C++ types before the data binding API.

*cpp-yyjson read_into* / *cpp-yyjson merge_into*
: Reading into the object of the previous iteration, which reuses the capacity of its strings and vectors. `read_into` resets what the document does not have, and `merge_into` keeps it.

*cpp-yyjson write(t, out)* / *cpp-yyjson DOM: value(t).write(alc)*
: Writing into the string of the previous iteration, or building the document with a reused allocator.

*Glaze glz::read* / *Glaze glz::write*
: `glz::read` into a new object or the object of the previous iteration, and `glz::write` into a new or a reused `std::string`. A reused Glaze object keeps the members that the document does not have, as `merge_into` does, so `merge_into` is its counterpart.

*reflect-cpp rfl::json::read* / *reflect-cpp rfl::json::write*
: `rfl::json::read<T>`, which reads the text into a yyjson document and fills a new object from it, and `rfl::json::write`, which builds a yyjson document from the object and writes it into a new `std::string`. They follow the path of the DOM API rows of cpp-yyjson. reflect-cpp has no read into an existing object, and writes either into a new string or into a `std::ostream`, so it has no reused rows. It reads and writes with its default options, which ignore unknown keys and leave out an empty `std::optional`, as cpp-yyjson does, and with two additions: the processor `rfl::DefaultIfMissing`, because reflect-cpp otherwise rejects the payloads of `github_events` that leave out the nullable key `ref`, and a parser for `std::monostate` that reads and writes null, which reflect-cpp otherwise reads and writes as an empty object.

### Reading into C++ types

<img src="images/typed_read_canada.svg" width="48%"></img>
<img src="images/typed_read_citm_catalog.svg" width="48%"></img>
<img src="images/typed_read_twitter.svg" width="48%"></img>
<img src="images/typed_read_twitterescaped.svg" width="48%"></img>
<img src="images/typed_read_poet.svg" width="48%"></img>
<img src="images/typed_read_github_events.svg" width="48%"></img>
<img src="images/typed_read_gsoc-2018.svg" width="48%"></img>
<img src="images/typed_read_github_event.svg" width="48%"></img>
<img src="images/typed_read_twitter_status.svg" width="48%"></img>

### Writing from C++ types

<img src="images/typed_write_canada.svg" width="48%"></img>
<img src="images/typed_write_citm_catalog.svg" width="48%"></img>
<img src="images/typed_write_twitter.svg" width="48%"></img>
<img src="images/typed_write_twitterescaped.svg" width="48%"></img>
<img src="images/typed_write_poet.svg" width="48%"></img>
<img src="images/typed_write_github_events.svg" width="48%"></img>
<img src="images/typed_write_gsoc-2018.svg" width="48%"></img>
<img src="images/typed_write_github_event.svg" width="48%"></img>
<img src="images/typed_write_twitter_status.svg" width="48%"></img>

### Other number types

<img src="images/typed_read_canada_float.svg" width="48%"></img>
<img src="images/typed_write_canada_float.svg" width="48%"></img>
<img src="images/typed_read_canada_variant.svg" width="48%"></img>
<img src="images/typed_write_canada_variant.svg" width="48%"></img>
<img src="images/typed_read_canada_integral_reals.svg" width="48%"></img>
<img src="images/typed_write_canada_integral_reals.svg" width="48%"></img>

### Findings

**Reading.** `read<T>` reads every document faster than `glz::read`, from 1.13x on the number-only `canada` to 1.57x on `citm_catalog`. The speed-ups on the two messages are 1.29x and 1.46x. Both libraries spend most of the time on `canada` converting decimal numbers, which leaves the least to gain. Reading a document and casting it beats `glz::read` on six of the seven documents and on `github_event`. On `twitter_status`, reading and casting takes 1.4% longer than `glz::read`.

Into a reused object, `merge_into` is 1.12x to 1.65x faster than Glaze. On six documents, `read_into` is within 1% of `merge_into`. It takes 5% longer on `gsoc-2018` and 10% longer on `github_event`. On `twitter_status` it takes 5% less time. Reusing the object with `merge_into` saves 9% to 45% on the six documents with strings. It saves 5% on `canada`, whose vectors of numbers cost little to allocate.

**Writing.** `write(t)` writes every document faster than `glz::write`, from 1.16x on `canada` to 2.50x on `gsoc-2018`. The speed-ups on the two messages are 1.39x and 1.20x. Reusing the output string saves cpp-yyjson 15% on `github_events`, 17% on `twitterescaped`, 4% on `citm_catalog` and less than 3% on the other documents. It saves 40% and 30% on the messages. Reuse saves Glaze 9% to 40%. With a reused buffer, `write(t, out)` is 1.06x to 1.52x faster than Glaze.

**Messages.** `read<T>` reads `github_event` in 0.728 µs and `twitter_status` in 1.27 µs, against 0.937 µs and 1.84 µs for `glz::read`. `write(t)` writes them in 0.227 µs and 0.553 µs, against 0.316 µs and 0.664 µs for `glz::write`. On `github_event`, the [2.5.0 results](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.5.0/test/cpp_yyjson_bench_typed.log) were 0.695 µs for `read<T>` and 0.215 µs for `write(t)`.

**Against the DOM API.** On the seven documents and two messages, the data binding API takes 68% to 91% of the time of reading and casting. It takes 37% to 85% of the time of building a document and writing it. Reading the document alone, without the cast, is faster than `read<T>` on every document and message except `canada`. `read<T>` also allocates strings and vectors for the result. With reuse, `read_into` beats the document read alone on `canada`, `citm_catalog`, `poet` and `gsoc-2018`.

The DOM rows depend on how the compiler lays out its code more than the other rows do. Adding `twitter_status` to the executable without changing cpp-yyjson made the DOM read rows of `twitter` and `twitterescaped` 3.5% slower. Between two measurements, the DOM write rows took up to 14% longer. The function that writes the document compiled to the same instructions at a different address.

**Other number types.** The data binding API reads these faster than Glaze as well. Into `float`, `read<T>` is 1.16x faster than `glz::read` and `merge_into` 1.13x faster than a reused Glaze object. Into `std::variant<std::int64_t, double>`, the speed-ups are 1.14x and 1.13x. `write(t)` writes the floats 1.48x and the variants 1.17x faster than `glz::write`.

Reading the rounded reals into `std::int64_t` takes `read<T>` 70% of the time of `read(json).cast<T>()`. Writing those integer coordinates with `write(t)` takes 181 µs, down from 376 µs in 2.5.0. This is 25% of the time of `value(t).write()` in 2.6.0.

**Against reflect-cpp.** On the seven documents and two messages, reflect-cpp reads the text into a yyjson document and fills the object from it. Reading takes 1.4x to 4.1x the time of `read(json).cast<T>()` and 1.8x to 6.0x the time of `read<T>`. It is slowest against cpp-yyjson on `twitter` and `twitter_status`. Writing takes it 1.5x to 2.9x the time of `value(t).write()` and 1.7x to 5.8x the time of `write(t)`. It is also slower than Glaze on these rows, by 1.4x to 4.1x in reading and 1.5x to 3.7x in writing.
