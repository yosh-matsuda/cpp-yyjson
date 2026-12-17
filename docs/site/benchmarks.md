# Benchmarks

**Comparisons and measurements:** [C++ structs](#read-and-write-c-structs) · [Documents](#visit-or-serialize-a-document) · [Method](benchmark-method.md)

**Implementation guides:** [Tune performance](performance.md) · [Direct reads and temporary documents](read-paths.md) · [Try Direct Read/Write](#try-direct-read-write)

The charts show **throughput in GB/s** (higher is better). The tables show **median time per operation** (lower is better). Select a chart to enlarge it.

## C++ struct reads and writes { #read-and-write-c-structs }

Each library reads or writes all fields of the same structs. Each call creates a new object or output string.

=== "Read"

    [![Read throughput into C++ types, in GB/s](benchmark/images/typed_read_throughput.svg)](benchmark/images/typed_read_throughput.svg)

    **Read time (µs):** cpp-yyjson uses `read<T>`. Via DOM includes both parsing and `cast<T>()` with cpp-yyjson.

    | Input | cpp-yyjson | Via DOM | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1874 | 2357 | 2130 | 3309 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.4 | 691.4 | 827.2 | 1673 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 321.4 | 404.2 | 457.7 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 430.4 | 476.1 | 635.8 | 1602 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1318 | 1729 | 1943 | 2821 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.10 | 47.46 | 59.88 | 126.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1757 | 2002 | 3410 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.6894 | 0.8960 | 0.9669 | 2.044 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.238 | 1.860 | 1.829 | 7.794 |

=== "Write"

    [![Write throughput from C++ types, in GB/s](benchmark/images/typed_write_throughput.svg)](benchmark/images/typed_write_throughput.svg)

    **Write time (µs):** cpp-yyjson uses `write(t)`. Via DOM includes both building and serializing the document with cpp-yyjson.

    | Input | cpp-yyjson | Via DOM | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1979 | 2320 | 2299 | 3394 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 119.5 | 337.5 | 167.9 | 619.1 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 73.47 | 189.6 | 143.2 | 416.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.19 | 189.3 | 144.0 | 416.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 356.2 | 875.4 | 898.0 | 2229 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.481 | 15.94 | 13.43 | 38.63 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 358.8 | 663.1 | 914.6 | 1918 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1833 | 0.5223 | 0.3300 | 1.045 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5329 | 1.168 | 0.6568 | 2.319 |

`github_event` and `twitter_status` are single messages from `github_events` and `twitter`. For the 1.1 KB `github_event` message, cpp-yyjson 2.7.0 took **0.689 µs** to read directly into a C++ struct. Parsing into a DOM and converting it to the same struct took **0.896 µs**. Parsing alone took **0.363 µs**, but that leaves the result in the DOM.

Each input name links to a chart that also shows results for a reused object or output buffer. On `gsoc-2018`, keeping a result object between reads reduced the median from 1,407 to 821 µs with `read_into`. On `canada`, the same change saved only about 5%. See [reused objects and DOM stages](benchmark-typed.md#reading-into-c-types), [reused output strings](benchmark-typed.md#writing-from-c-types) and [alternative coordinate types](benchmark-typed.md#other-number-types).

### Try Direct Read/Write { #try-direct-read-write }

The [quick start](quick-start.md) uses the same `read<T>` and `write(t)` calls as the cpp-yyjson column. The library selects the direct path automatically for [supported types and inputs](direct-read-write.md#direct-reads-and-writes-or-a-dom). For a sequence of messages, [reuse the result object and output string](quick-start.md#try-with-server).

## Document traversal and serialization { #visit-or-serialize-a-document }

These operations do not construct application structs. We compared the [fork of yyjson 0.13.0](acknowledgements.md#yyjson) bundled with cpp-yyjson against standalone yyjson 0.12.0 from vcpkg. The fork used AVX2 and link-time optimization. The results reflect differences in [versions and build settings](#what-affects-the-comparison) as well as the C++ interface.

The read starts with a fixed-length, read-only buffer and a fresh parser or allocator. It visits every element. The simdjson On Demand path copies and pads the input inside the timed region and traverses it once, **in order**. Use the simdjson DOM column if you need random access. The write starts with an existing document and creates a new output buffer.

=== "Read and visit"

    [![Read throughput on ten read-only inputs, in GB/s](benchmark/images/read_throughput.svg)](benchmark/images/read_throughput.svg)

    **Read and visit time (ms):** The simdjson bars show On Demand. The table also includes the simdjson DOM.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand | nlohmann-json |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.447 | 2.785 | 3.390 | 3.079 | 3.266 | 29.88 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5970 | 0.8217 | 1.324 | 0.7444 | 0.6450 | 8.533 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 54.96 | 98.28 | 133.1 | 126.0 | 90.08 | 603.5 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01924 | 0.02887 | 0.08958 | 0.02398 | 0.02357 | 0.4544 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9322 | 1.687 | 3.838 | 1.056 | 1.012 | 14.89 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5016 | 0.5345 | 0.9516 | 0.6340 | 0.5612 | 6.163 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 203.1 | 277.0 | 260.8 | 174.2 | 1062 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.295 | 4.251 | 1.375 | 1.306 | 15.82 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2405 | 0.3079 | 0.8385 | 0.2778 | 0.2570 | 4.887 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3109 | 0.3711 | 1.004 | 0.4915 | 0.4549 | 4.818 |

=== "Serialize"

    [![Serialization throughput on ten documents, in GB/s](benchmark/images/write_throughput.svg)](benchmark/images/write_throughput.svg)

    **Serialization time (ms):** The simdjson writer uses its DOM.

    | Input | cpp-yyjson | yyjson | RapidJSON | nlohmann-json | simdjson |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.883 | 2.534 | 6.545 | 7.094 | 7.439 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1830 | 0.2131 | 0.8422 | 1.276 | 0.5602 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 22.40 | 39.43 | 116.7 | 193.7 | 125.7 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006989 | 0.01105 | 0.06863 | 0.1632 | 0.03202 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4133 | 1.040 | 2.669 | 12.80 | 2.477 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2867 | 0.3345 | 0.9145 | 1.216 | 0.8180 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 45.18 | 68.94 | 157.1 | 283.6 | 185.0 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2946 | 0.4001 | 2.678 | 9.965 | 1.598 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09602 | 0.1263 | 0.8123 | 1.406 | 0.3342 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1372 | 0.1627 | 0.7966 | 1.405 | 0.3346 |

For different input or allocation conditions, see [in-situ parsing and prepared buffers](benchmark-dom.md#caller-prepared-writablepadded-buffer), [reused output buffers](benchmark-dom.md#document-serialization) and [building a document from scratch](benchmark-dom.md#document-building).

To change one field without losing unknown keys, [edit a copy of the document](dom.md). If only one part varies, [keep that field as JSON in a C++ struct](mixed.md).

## Factors that affect the comparison { #what-affects-the-comparison }

*   **Input preservation:** Copying an input to parse it in place can cost more than the parsing time it saves. The [DOM results](benchmark-dom.md#read-only-fixed-length-input) include the cost of the copy when the original must survive.
*   **Memory reuse:** On the 48.8 MB `fgo` document, a fresh read took 55.0 ms for cpp-yyjson and 98.3 ms for yyjson. Reusing the allocators narrowed that gap to 44.9 vs. 49.8 ms. The bundled backend requests [transparent huge pages](benchmark-method.md#allocator) for large allocations on this Linux system.
*   **Build and machine:** These are medians of at least 11 repetitions on an Intel Core i9-12900K with GCC 15.2. The prebuilt yyjson and simdjson libraries did not use the executables' `-march=x86-64-v3` or link-time optimization. The [measurement method and source data](benchmark-method.md) include the build settings for each library.

See [Tune performance](performance.md) for ways to reuse memory. To check whether `read<T>` builds a DOM, see [Direct reads and temporary documents](read-paths.md).
