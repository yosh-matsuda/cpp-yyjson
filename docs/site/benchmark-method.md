# Benchmark method and reproduction

The [comparison tables](benchmarks.md) and charts use the **median elapsed time** of each operation in the 2.8.0 release. Individual timings in tables and charts use up to four significant digits. Summaries can use fewer digits. Ratios use the unrounded medians.

## Operations under test { #what-is-compared }

| Measurement | Starts with | Work in the timed operation |
| --- | --- | --- |
| [Typed read](benchmark-typed.md#reading-into-c-types) | JSON text | Populate a C++ object, including its strings and containers |
| [Typed write](benchmark-typed.md#writing-from-c-types) | A populated C++ object | Produce a JSON string, including any intermediate document |
| [Document read](benchmark-dom.md#read-performance) | JSON text | Parse and visit every element, collecting counts and sums |
| [Document serialization](benchmark-dom.md#document-serialization) | An existing tree | Produce a JSON string |
| [Document building](benchmark-dom.md#document-building) | C++ data | Construct a document and serialize it |

**Typed reads and writes:** The [C++ models](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/bench_typed.hpp) have a member for every key. Each benchmark run checks one result outside the timed interval. For reads, it compares the result with a reference object. For writes, it reads the output back and compares it with that object.

Each executable builds its reference object with `yyjson::read(json)` followed by `yyjson::cast<T>`. In the reflect-cpp executable, both reflect-cpp and the reference conversion use the same external yyjson from vcpkg.

For the two short messages, the benchmark times batches of 100 reads and reports the time per message. It destroys newly created C++ objects after timing each batch.

Glaze converts directly. reflect-cpp builds a yyjson document and converts between the document and the C++ object. The benchmark includes cpp-yyjson's equivalent DOM path as well as its direct API. The C++20 build does not use simdjson's C++26 reflection-based struct writer.

**Document reads and writes:** simdjson On Demand traverses in order, whereas the DOM APIs also allow revisiting values in arbitrary order. On Demand is therefore a separate read column and has no serialization result. For the document writers, the check parses the output and verifies the top-level kind and element count. This is a weaker test than comparing the full typed result.

The [input documents](https://github.com/ibireme/yyjson_benchmark#json-datasets) vary in size, indentation, string content and numeric density. `github_event` is the first object in `github_events`. `twitter_status` is the first element of `twitter.statuses`. Both messages are serialized without whitespace between tokens.

## Source data

The release includes the seven text logs below. Look for rows ending in `_median` and read the **Time** column, not **CPU**. The tables and charts use the same runs, with the extra precision available in Google Benchmark's `real_time` before it rounds the logs. If you repeat the measurements, the script also produces local JSON files.

| Suite | Result files | Table unit |
| --- | --- | --- |
| C++ types | [cpp-yyjson](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/cpp_yyjson_bench_typed.log), [Glaze](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/glaze_bench_typed.log), [reflect-cpp](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/reflectcpp_bench_typed.log) | µs |
| Document reads | [cpp-yyjson and other C++ readers](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/cpp_yyjson_bench_read.log), [yyjson C](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/yyjson_bench_read.log) | ms |
| Document writes | [cpp-yyjson and other C++ writers](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/cpp_yyjson_bench_write.log), [yyjson C](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/yyjson_bench_write.log) | ms |

The typed and document suites number inputs differently. Match the file name at the end of each log row or consult the [dataset and series mappings](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/docs/benchmark/plot_benchmarks.py). For example, in the typed suite `/7` denotes one GitHub event:

| Series | What it measures |
| --- | --- |
| `typed_read_cpp_yyjson_direct` | `read<T>(json)` |
| `typed_read_cpp_yyjson` | `read(json).cast<T>()` |
| `typed_read_cpp_yyjson_dom` | `read(json)` alone |
| `typed_read_cpp_yyjson_single` | DOM read with a reused pool, then cast to a **new** C++ object |

The throughput charts divide the same byte count by each library's median time for a given input. For reads, this is the input size. For writes, it is the size of the JSON that cpp-yyjson produces. Other writers can emit different numbers of bytes, so the charts compare elapsed times on a common scale rather than actual output sizes.

## Machine and build

The runs used GCC 15.2.0 on Ubuntu 26.04.1 LTS, Linux 7.0.0-44-generic. The Intel Core i9-12900K ran on its eight P-cores with the `performance` governor. E-cores, Hyper-Threading and Turbo Boost were disabled. The cpp-yyjson results are from December 31, 2026. For the other libraries, the document results are from December 16 and the typed results are from December 17.

The benchmark executables used `-O3`, `-march=x86-64-v3` and link-time optimization. That does not mean that every library was compiled with those options. The vcpkg baseline was `cd61e1e`.

| Library | Version | How it was built |
| --- | --- | --- |
| cpp-yyjson | 2.8.0 | Bundled [yyjson fork](acknowledgements.md#yyjson) based on 0.13.0, with AVX2 and link-time optimization |
| [yyjson](https://github.com/ibireme/yyjson) | 0.12.0 | Prebuilt, without `-march=x86-64-v3` or link-time optimization |
| [simdjson](https://github.com/simdjson/simdjson) | 4.6.4 | Prebuilt with the same limitations; the benchmark disables `SIMDJSON_DEVELOPMENT_CHECKS` in inline code |
| [RapidJSON](https://github.com/Tencent/rapidjson/) | 2025-02-26 | Header-only, compiled with the benchmark |
| [nlohmann-json](https://github.com/nlohmann/json) | 3.12.0#2 | Header-only, compiled with the benchmark |
| [Glaze](https://github.com/stephenberry/glaze) | 7.8.3 | Header-only, in a separate C++23 executable |
| [reflect-cpp](https://github.com/getml/reflect-cpp) | 0.25.0 | Separate executable linked to the prebuilt yyjson 0.12.0 |

## Precision

Each case runs in its own process with [Google Benchmark](https://github.com/google/benchmark) 1.9.5. The runner starts at 11 repetitions and targets a relative standard error of 0.5% for the median. Three cases still exceeded that target at the limit of 101 repetitions:

*   `write(t)` on `github_events`: 0.62%
*   `write(t)` on `twitter_status`: 0.57%
*   `glz::write` on `github_event`: 0.51%

The target measures spread within a run. It does not account for changes between builds or machines.

## Allocator

Before timing, each process frees a 16 MiB allocation. This raises glibc's dynamic `mmap` and trim thresholds, so the allocation history of a previous test does not decide whether a new parser returns its memory to the kernel after each call.

Blocks above 32 MiB still require fresh mappings. On Linux with glibc, the bundled backend requests `MADV_HUGEPAGE` for large blocks. With Ubuntu's `madvise` policy this can reduce page faults. The effect is most visible on `fgo` and `otfcc`, especially with a new allocator. Compare the [reused allocations](benchmark-dom.md#read-findings) before extrapolating to a long-running server.

## Reproduce the results

Use an idle machine and a dedicated checkout of `v2.8.0`. The [measurement script](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/docs/benchmark/run_benchmarks.sh) updates the logs, JSON results and charts in that checkout. A full run replaces existing results. The published tables describe the release, not your local run.

On Linux, set `VCPKG_ROOT` to your vcpkg installation. On x86-64 the benchmark executables require an x86-64-v3 CPU. Run these commands from the checkout root:

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_FEATURES=bench -DCPPYYJSON_BUILD_BENCH=ON
bash docs/benchmark/run_benchmarks.sh --scope all --build --preflight
```

Once the checks pass, run `bash docs/benchmark/run_benchmarks.sh --scope all`. The default scope measures only cpp-yyjson. Use `--help` to see the filters and output options.

## Read path diagnostics

To find out whether a read built a temporary DOM, see the [worked example](read-paths.md#check-the-path-with-diagnostics). On 64-bit x86 or Arm Linux, use a test build with the bundled backend and without LTO. These diagnostics do not contribute to the charts. For Ninja Multi-Config:

```sh
cmake --build build --config Release --target count_read_paths bench_read_paths
build/test/Release/count_read_paths translated 100000 last
build/test/Release/bench_read_paths translated 100000 last
```

For Ninja or Unix Makefiles, configure with `-DCMAKE_BUILD_TYPE=Release`, omit `--config Release` and run the programs from `build/test/`. Run one case per process. Each input has an array under `values` and a trailing `id`. The count must be positive.

| Case | Count | Operation |
| --- | --- | --- |
| `partial`, `local` | Spins | Skip the array and read `id` directly or through a DOM caster |
| `spins`, `variant`, `caster` | Spins | Read alternating 1 and -1 into bytes, variants or elements with a DOM caster |
| `sparse`, `translated`, `sink` | Terms | Read `[1.5,0,1]` terms into a vector, through a translator or into a registered sink |
| `dense`, `nested` | Rows | Read 100 integers per row without constraints or with nested `items` |

For `sparse`, `translated`, `sink` and `nested`, append `first`, `middle` or `last` to violate `maximum` in that row. Omit the argument for valid input.

Both programs check the result or the expected diagnostic. They report peak RSS from `VmHWM` in KiB, including input construction.

`bench_read_paths` times a single read in nanoseconds. It excludes input construction, result checks and result destruction. For timing comparisons, repeat each case on an idle machine with a new process for each run.

`count_read_paths` uses linker probes instead of timing:

*   `initial_dom` records whether the type selected a whole document before reading. `attempts` counts calls to `yyjson_simd_read_opts`, including retries and diagnostic reads.
*   `requested_bytes` sums the input lengths, which can overlap. `failed_offsets` sums the reported offsets of failed attempts.
*   `documents` counts successful parses. `largest_dom_bytes` is the largest number of input bytes consumed by a single successful parse. Compare it with `input_bytes` to distinguish a field from the whole document. A whole document with `initial_dom=0` can indicate a retry.
*   `allocations` and `allocation_bytes` count requests to `malloc`, `calloc`, `realloc` and ordinary throwing `new` and `new[]` during the read. They exclude calls inside shared libraries and count the full requested size of each reallocation, not the change in live memory.
