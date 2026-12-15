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
    | [canada](benchmark/images/typed_read_canada.svg) | 1906 | 2355 | 2148 | 3342 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.1 | 689.9 | 821.2 | 1636 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 322.1 | 404.3 | 461.6 | 1557 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 433.9 | 476.3 | 635.8 | 1583 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1319 | 1741 | 1948 | 2787 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.06 | 46.29 | 59.97 | 128.6 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1749 | 1980 | 3395 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.7002 | 0.8897 | 0.9366 | 2.041 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.274 | 1.840 | 1.844 | 7.622 |

=== "Write"

    [![Write throughput from C++ types, in GB/s](benchmark/images/typed_write_throughput.svg)](benchmark/images/typed_write_throughput.svg)

    **Write time (µs):** cpp-yyjson uses `write(t)`. Via DOM includes both building and serializing the document with cpp-yyjson.

    | Input | cpp-yyjson | Via DOM | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1984 | 2312 | 2292 | 3406 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 123.5 | 339.7 | 166.7 | 624.9 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.84 | 187.8 | 144.1 | 420.2 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.86 | 188.1 | 143.7 | 417.6 |
    | [poet](benchmark/images/typed_write_poet.svg) | 499.4 | 872.2 | 904.0 | 2233 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.727 | 16.01 | 13.35 | 38.66 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 360.5 | 662.9 | 910.0 | 1905 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1808 | 0.5263 | 0.3158 | 1.031 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5303 | 1.173 | 0.6639 | 2.331 |

`github_event` and `twitter_status` are single messages from `github_events` and `twitter`. For the 1.1 KB `github_event` message, cpp-yyjson 2.6.0 took **0.700 µs** to read directly into a C++ struct. Parsing into a DOM and converting it to the same struct took **0.890 µs**. Parsing alone took **0.364 µs**, but that leaves the result in the DOM.

Each input name links to a chart that also shows results for a reused object or output buffer. On `gsoc-2018`, keeping a result object between reads reduced the median from 1,407 to 811 µs with `read_into`. On `canada`, the same change saved only about 5%. See [reused objects and DOM stages](benchmark-typed.md#reading-into-c-types), [reused output strings](benchmark-typed.md#writing-from-c-types) and [alternative coordinate types](benchmark-typed.md#other-number-types).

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
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.451 | 2.785 | 3.402 | 3.088 | 3.267 | 29.90 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5965 | 0.8156 | 1.314 | 0.7436 | 0.6462 | 8.605 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 55.05 | 98.26 | 132.8 | 125.7 | 89.85 | 601.8 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01927 | 0.02885 | 0.08997 | 0.02410 | 0.02261 | 0.4527 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9330 | 1.687 | 3.853 | 1.056 | 1.009 | 14.87 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5022 | 0.5346 | 0.9584 | 0.6346 | 0.5601 | 6.175 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 202.7 | 271.4 | 260.2 | 173.9 | 1063 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.211 | 1.291 | 4.266 | 1.374 | 1.307 | 15.80 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2392 | 0.3120 | 0.8213 | 0.2779 | 0.2555 | 4.674 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3108 | 0.3730 | 0.9946 | 0.4927 | 0.4562 | 4.601 |

=== "Serialize"

    [![Serialization throughput on ten documents, in GB/s](benchmark/images/write_throughput.svg)](benchmark/images/write_throughput.svg)

    **Serialization time (ms):** The simdjson writer uses its DOM.

    | Input | cpp-yyjson | yyjson | RapidJSON | nlohmann-json | simdjson |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.884 | 2.527 | 6.544 | 7.091 | 7.384 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1831 | 0.2128 | 0.8525 | 1.263 | 0.5495 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 22.42 | 39.40 | 113.7 | 192.7 | 125.7 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.007002 | 0.01112 | 0.06845 | 0.1639 | 0.03227 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4140 | 1.040 | 2.617 | 12.80 | 2.464 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2874 | 0.3346 | 0.9156 | 1.212 | 0.8163 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 45.14 | 68.80 | 153.1 | 281.6 | 185.2 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2937 | 0.4012 | 2.714 | 9.984 | 1.603 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09611 | 0.1263 | 0.7876 | 1.420 | 0.3325 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1370 | 0.1617 | 0.7825 | 1.419 | 0.3325 |

For different input or allocation conditions, see [in-situ parsing and prepared buffers](benchmark-dom.md#caller-prepared-writablepadded-buffer), [reused output buffers](benchmark-dom.md#document-serialization) and [building a document from scratch](benchmark-dom.md#document-building).

To change one field without losing unknown keys, [edit a copy of the document](dom.md). If only one part varies, [keep that field as JSON in a C++ struct](mixed.md).

## Factors that affect the comparison { #what-affects-the-comparison }

*   **Input preservation:** Copying an input to parse it in place can cost more than the parsing time it saves. The [DOM results](benchmark-dom.md#read-only-fixed-length-input) include the cost of the copy when the original must survive.
*   **Memory reuse:** On the 48.8 MB `fgo` document, a fresh read took 55.0 ms for cpp-yyjson and 98.3 ms for yyjson. Reusing the allocators narrowed that gap to 44.9 vs. 49.8 ms. The bundled backend requests [transparent huge pages](benchmark-method.md#allocator) for large allocations on this Linux system.
*   **Build and machine:** These are medians of at least 11 repetitions on an Intel Core i9-12900K with GCC 15.2. The prebuilt yyjson and simdjson libraries did not use the executables' `-march=x86-64-v3` or link-time optimization. The [measurement method and source data](benchmark-method.md) include the build settings for each library.

See [Tune performance](performance.md) for ways to reuse memory. To check whether `read<T>` builds a DOM, see [Direct reads and temporary documents](read-paths.md).
