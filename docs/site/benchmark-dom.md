# DOM benchmarks

[Read and visit](#read-performance) · [Serialize](#document-serialization) · [Build and serialize](#document-building) · [Totals across documents](#how-much-do-the-largest-documents-matter) · [Data binding benchmarks](benchmark-typed.md)

cpp-yyjson uses a [fork of yyjson](acknowledgements.md#yyjson). The packaged yyjson and the fork differ in version, compiler options and allocation behavior. The [benchmark method](benchmark-method.md) describes the build and input data.

Times are **medians in milliseconds**. Shorter bars are faster. Each chart has its own scale. Select a chart to enlarge it, or switch tabs for the tables. A dash means there is no corresponding measurement.

## Read performance

Each run visits every element and checks counts and sums. A DOM allows later lookups in any order. simdjson On Demand makes a forward pass; a fast traversal does not imply it can answer arbitrary lookups at the same cost.

### Read-only fixed-length input

Use these results for input that the parser may not overwrite. **Fresh** and **Reused** pass the original string to the library. The two **Copy** tabs include the time to make a writable or padded copy.

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Read-only input](benchmark/images/read_canada_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_canada_fixed_input.svg)
    - [![citm_catalog: Read-only input](benchmark/images/read_citm_catalog_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_citm_catalog_fixed_input.svg)
    - [![fgo: Read-only input](benchmark/images/read_fgo_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_fgo_fixed_input.svg)
    - [![github_events: Read-only input](benchmark/images/read_github_events_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_github_events_fixed_input.svg)
    - [![gsoc-2018: Read-only input](benchmark/images/read_gsoc-2018_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_gsoc-2018_fixed_input.svg)
    - [![lottie: Read-only input](benchmark/images/read_lottie_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_lottie_fixed_input.svg)
    - [![otfcc: Read-only input](benchmark/images/read_otfcc_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_otfcc_fixed_input.svg)
    - [![poet: Read-only input](benchmark/images/read_poet_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_poet_fixed_input.svg)
    - [![twitter: Read-only input](benchmark/images/read_twitter_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_twitter_fixed_input.svg)
    - [![twitterescaped: Read-only input](benchmark/images/read_twitterescaped_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_twitterescaped_fixed_input.svg)

    </div>

=== "Fresh"

    Each read creates a parser or allocator. The simdjson column uses its DOM API.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | nlohmann-json |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.451 | 2.785 | 3.402 | 3.088 | 29.90 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5965 | 0.8156 | 1.314 | 0.7436 | 8.605 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 55.05 | 98.26 | 132.8 | 125.7 | 601.8 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01927 | 0.02885 | 0.08997 | 0.02410 | 0.4527 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9330 | 1.687 | 3.853 | 1.056 | 14.87 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5022 | 0.5346 | 0.9584 | 0.6346 | 6.175 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 202.7 | 271.4 | 260.2 | 1063 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.211 | 1.291 | 4.266 | 1.374 | 15.80 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2392 | 0.3120 | 0.8213 | 0.2779 | 4.674 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3108 | 0.3730 | 0.9946 | 0.4927 | 4.601 |

=== "Reused"

    cpp-yyjson and yyjson reuse a memory pool sized from the input length. RapidJSON reuses the value and parse allocators and calls `Clear()` on both after each parse. simdjson reuses its parser. nlohmann-json has no reusable parser in this comparison.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.457 | 2.798 | 3.400 | 3.077 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5957 | 0.8127 | 1.292 | 0.7391 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 44.95 | 49.84 | 101.1 | 65.40 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01941 | 0.02890 | 0.08513 | 0.02380 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9328 | 1.692 | 3.399 | 1.062 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5025 | 0.5333 | 0.9669 | 0.6337 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.7 | 196.8 | 173.5 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.200 | 1.289 | 3.896 | 1.388 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2385 | 0.3098 | 0.8076 | 0.2773 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3090 | 0.3730 | 0.9645 | 0.4922 |

=== "Copy, fresh"

    cpp-yyjson, yyjson and RapidJSON parse the copy in place. Both simdjson APIs receive a padded copy.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.449 | 2.786 | 3.537 | 3.071 | 3.267 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5941 | 0.8155 | 1.271 | 0.7456 | 0.6462 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 69.53 | 96.76 | 126.9 | 125.8 | 89.85 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01900 | 0.02889 | 0.06129 | 0.02378 | 0.02261 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9350 | 1.686 | 2.553 | 1.057 | 1.009 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5020 | 0.5350 | 0.8108 | 0.6383 | 0.5601 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 142.2 | 201.3 | 265.2 | 260.3 | 173.9 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.206 | 1.299 | 2.844 | 1.374 | 1.307 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2393 | 0.3114 | 0.5726 | 0.2773 | 0.2555 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3081 | 0.3700 | 0.6882 | 0.4901 | 0.4562 |

=== "Copy, reused"

    As in **Copy, fresh**, but the parser or allocator and the destination buffer for the copy are reused. The bytes are still copied on every read.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.453 | 2.795 | 3.601 | 3.085 | 3.278 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.6065 | 0.8145 | 1.280 | 0.7409 | 0.6408 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 45.08 | 49.74 | 78.54 | 63.35 | 52.36 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01929 | 0.02899 | 0.06076 | 0.02390 | 0.02241 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9274 | 1.689 | 2.542 | 1.060 | 1.011 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5007 | 0.5335 | 0.8143 | 0.6362 | 0.5574 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.8 | 162.8 | 158.7 | 119.1 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.209 | 1.284 | 2.817 | 1.374 | 1.309 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2389 | 0.3093 | 0.5706 | 0.2778 | 0.2564 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3082 | 0.3741 | 0.6927 | 0.4889 | 0.4565 |

### Caller-prepared buffers: writable, padded or both { #caller-prepared-writablepadded-buffer }

These times exclude buffer preparation. cpp-yyjson, yyjson and RapidJSON modify the input. The first two require padding; RapidJSON does not. simdjson reads a padded buffer. The two simdjson columns distinguish DOM construction from On Demand traversal.

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Prepared input buffer](benchmark/images/read_canada_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_canada_prepared_input.svg)
    - [![citm_catalog: Prepared input buffer](benchmark/images/read_citm_catalog_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_citm_catalog_prepared_input.svg)
    - [![fgo: Prepared input buffer](benchmark/images/read_fgo_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_fgo_prepared_input.svg)
    - [![github_events: Prepared input buffer](benchmark/images/read_github_events_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_github_events_prepared_input.svg)
    - [![gsoc-2018: Prepared input buffer](benchmark/images/read_gsoc-2018_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_gsoc-2018_prepared_input.svg)
    - [![lottie: Prepared input buffer](benchmark/images/read_lottie_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_lottie_prepared_input.svg)
    - [![otfcc: Prepared input buffer](benchmark/images/read_otfcc_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_otfcc_prepared_input.svg)
    - [![poet: Prepared input buffer](benchmark/images/read_poet_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_poet_prepared_input.svg)
    - [![twitter: Prepared input buffer](benchmark/images/read_twitter_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_twitter_prepared_input.svg)
    - [![twitterescaped: Prepared input buffer](benchmark/images/read_twitterescaped_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_twitterescaped_prepared_input.svg)

    </div>

=== "Fresh"

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.346 | 2.681 | 3.424 | 2.976 | 3.170 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5179 | 0.7395 | 1.193 | 0.6661 | 0.5653 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 48.59 | 77.06 | 106.5 | 105.8 | 70.06 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01807 | 0.02755 | 0.06005 | 0.02268 | 0.02118 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7653 | 1.519 | 2.398 | 0.9029 | 0.8493 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4915 | 0.5237 | 0.8024 | 0.6255 | 0.5501 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 114.2 | 175.1 | 237.4 | 232.0 | 146.7 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.043 | 1.118 | 2.677 | 1.210 | 1.139 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2145 | 0.2838 | 0.5578 | 0.2519 | 0.2340 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2883 | 0.3503 | 0.6721 | 0.4650 | 0.4358 |

=== "Reused"

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.344 | 2.685 | 3.499 | 2.981 | 3.169 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5138 | 0.7317 | 1.203 | 0.6630 | 0.5633 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 42.34 | 47.22 | 75.88 | 60.52 | 49.21 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01783 | 0.02762 | 0.05959 | 0.02245 | 0.02136 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7679 | 1.522 | 2.388 | 0.9076 | 0.8618 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4921 | 0.5240 | 0.8054 | 0.6245 | 0.5528 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 96.44 | 100.2 | 158.7 | 155.1 | 115.3 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.038 | 1.117 | 2.673 | 1.213 | 1.146 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2145 | 0.2852 | 0.5403 | 0.2498 | 0.2304 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2905 | 0.3522 | 0.6752 | 0.4638 | 0.4355 |

### Read findings

The two largest documents, `fgo` (48.8 MB) and `otfcc` (66.4 MB), account for most of the total time. On read-only input, reusing the allocator cut cpp-yyjson's time on `fgo` from 55.0 to 44.9 ms. Making a copy just to parse in place took 69.5 ms with fresh storage, whereas an already prepared buffer took 48.6 ms.

For a **single pass over all ten prepared inputs**, the medians sum to 168.48 ms for cpp-yyjson and 223.74 ms for simdjson On Demand with fresh storage. With reuse the sums were 144.46 and 171.50 ms. On Demand took 1.33× and 1.19× as long respectively. These ratios compare totals, not the average of ten per-document ratios.

## Write performance

### Document serialization

The benchmark parses each document outside the timed region. Each library serializes its own tree. simdjson uses `simdjson::to_string` on its DOM, not On Demand.

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Document serialization](benchmark/images/write_canada_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_canada_document.svg)
    - [![citm_catalog: Document serialization](benchmark/images/write_citm_catalog_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_citm_catalog_document.svg)
    - [![fgo: Document serialization](benchmark/images/write_fgo_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_fgo_document.svg)
    - [![github_events: Document serialization](benchmark/images/write_github_events_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_github_events_document.svg)
    - [![gsoc-2018: Document serialization](benchmark/images/write_gsoc-2018_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_gsoc-2018_document.svg)
    - [![lottie: Document serialization](benchmark/images/write_lottie_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_lottie_document.svg)
    - [![otfcc: Document serialization](benchmark/images/write_otfcc_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_otfcc_document.svg)
    - [![poet: Document serialization](benchmark/images/write_poet_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_poet_document.svg)
    - [![twitter: Document serialization](benchmark/images/write_twitter_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_twitter_document.svg)
    - [![twitterescaped: Document serialization](benchmark/images/write_twitterescaped_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_twitterescaped_document.svg)

    </div>

=== "New output buffer"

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

=== "Reused storage"

    cpp-yyjson and yyjson reuse an allocator; RapidJSON reuses its `StringBuffer`. The other writers return a new string.

    | Input | cpp-yyjson | yyjson | RapidJSON |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.882 | 2.534 | 6.520 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1831 | 0.2125 | 0.8351 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 19.79 | 25.54 | 103.4 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006961 | 0.01115 | 0.06826 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4129 | 1.041 | 2.615 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2870 | 0.3343 | 0.9015 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 41.08 | 51.80 | 148.6 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2943 | 0.4012 | 2.741 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09582 | 0.1259 | 0.7848 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1366 | 0.1625 | 0.7885 |

### Document building

These tests include **both construction and serialization**. They compare C++ operations with the upstream yyjson C API. Most cases build one million elements. The long-string cases use 92,013 strings of 64 characters each, about the same total character count as the million short strings. The number of insertions and the length of each string both change.

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![array_double: Document construction and serialization](benchmark/images/write_array_double.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_double.svg)
    - [![array_double_append: Document construction and serialization](benchmark/images/write_array_double_append.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_double_append.svg)
    - [![array_int64: Document construction and serialization](benchmark/images/write_array_int64.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_int64.svg)
    - [![array_long_string: Document construction and serialization](benchmark/images/write_array_long_string.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_long_string.svg)
    - [![array_long_string_copy: Document construction and serialization](benchmark/images/write_array_long_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_long_string_copy.svg)
    - [![array_object: Document construction and serialization](benchmark/images/write_array_object.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_object.svg)
    - [![array_string: Document construction and serialization](benchmark/images/write_array_string.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_string.svg)
    - [![array_string_copy: Document construction and serialization](benchmark/images/write_array_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_string_copy.svg)
    - [![array_tuple: Document construction and serialization](benchmark/images/write_array_tuple.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_tuple.svg)
    - [![object_append: Document construction and serialization](benchmark/images/write_object_append.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_append.svg)
    - [![object_append_string_copy: Document construction and serialization](benchmark/images/write_object_append_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_append_string_copy.svg)
    - [![object_range: Document construction and serialization](benchmark/images/write_object_range.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_range.svg)

    </div>

=== "Times (ms)"

    | Case | cpp-yyjson | yyjson | Alternative (ms) |
    | --- | ---: | ---: | ---: |
    | [array_double](benchmark/images/write_array_double.svg) | 6.378 | 7.516 | Reused: 6.424 |
    | [array_double_append](benchmark/images/write_array_double_append.svg) | 14.49 | 14.37 | Range: 12.71 |
    | [array_int64](benchmark/images/write_array_int64.svg) | 4.650 | 4.758 | Reused: 4.636 |
    | [array_long_string](benchmark/images/write_array_long_string.svg) | 0.6378 | 2.515 | — |
    | [array_long_string_copy](benchmark/images/write_array_long_string_copy.svg) | 1.476 | 2.910 | — |
    | [array_object](benchmark/images/write_array_object.svg) | 63.03 | 108.0 | Macro: 63.08 |
    | [array_string](benchmark/images/write_array_string.svg) | 7.679 | 8.957 | Reused: 7.697 |
    | [array_string_copy](benchmark/images/write_array_string_copy.svg) | 19.19 | 19.65 | — |
    | [array_tuple](benchmark/images/write_array_tuple.svg) | 45.62 | 60.47 | — |
    | [object_append](benchmark/images/write_object_append.svg) | 27.28 | 30.65 | — |
    | [object_append_string_copy](benchmark/images/write_object_append_string_copy.svg) | 32.40 | 35.79 | — |
    | [object_range](benchmark/images/write_object_range.svg) | 16.10 | 30.47 | — |

    The fourth column reports a second cpp-yyjson implementation where one was measured. “Reused” means a reused allocator; “range” converts all elements in one call. For `array_object` the main column uses reflection and the alternative uses `VISITABLE_STRUCT`. The `_copy` cases copy strings into the document instead of borrowing them.

    Five cases allocate blocks larger than 32 MiB: `array_tuple`, `array_object`, `object_range`, `object_append` and `object_append_string_copy`. On the benchmark machine, [transparent huge pages](benchmark-method.md#allocator) can affect these times. The differences do not isolate the cost of the C++ interface.

### Write findings

*   **Serialization:** On `gsoc-2018` the bundled writer took 0.414 ms, versus 1.04 ms for yyjson. On `canada`, where the input consists largely of coordinates, the times were 1.88 and 2.53 ms. The bundled writer uses a [C port of xjb](acknowledgements.md#xjb) for floating-point numbers.
*   **Buffer reuse:** On `fgo` a reused output allocator reduced the median from 22.4 to 19.8 ms. On `otfcc` it fell from 45.1 to 41.1 ms. These inputs are large enough for [huge-page behavior](benchmark-method.md#allocator) to affect the comparison.
*   **Construction:** Appending doubles one at a time took 14.49 ms in C++ and 14.37 ms in C. Passing a range reduced the C++ time to 12.71 ms. Copying the short strings took about 2.5 times as long as borrowing them. Only borrow strings whose [storage stays valid](api-lifetimes.md#strings-that-a-mutable-document-is-built-from).

## Impact of large documents on total time { #how-much-do-the-largest-documents-matter }

Adding one median for each of the ten documents gives the time estimates below. Reads use fixed, read-only input and a fresh parser or allocator. Writes serialize an existing tree into a new buffer. Each multiplier divides the library's total by cpp-yyjson's total for the same operation, before rounding.

| Library | Read and visit (ms) | Relative | Serialize (ms) | Relative |
| --- | ---: | ---: | ---: | ---: |
| cpp-yyjson | 183.38 | 1.00× | 70.87 | 1.00× |
| yyjson | 308.82 | 1.68× | 113.02 | 1.59× |
| RapidJSON | 419.84 | 2.29× | 282.10 | 3.98× |
| simdjson DOM | 393.52 | 2.15× | 324.44 | 4.58× |
| simdjson On Demand | 271.31 | 1.48× | — | — |
| nlohmann-json | 1749.60 | 9.54× | 509.64 | 7.19× |

`fgo` (48.8 MB) and `otfcc` (66.4 MB) account for **96.6% of cpp-yyjson's read total**. For short messages, the individual timings and the [single-message results](benchmark-typed.md#data-binding-findings) are more useful than the total.
