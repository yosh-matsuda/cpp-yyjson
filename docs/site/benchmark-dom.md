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
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.447 | 2.785 | 3.390 | 3.079 | 29.88 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5970 | 0.8217 | 1.324 | 0.7444 | 8.533 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 54.96 | 98.28 | 133.1 | 126.0 | 603.5 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01924 | 0.02887 | 0.08958 | 0.02398 | 0.4544 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9322 | 1.687 | 3.838 | 1.056 | 14.89 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5016 | 0.5345 | 0.9516 | 0.6340 | 6.163 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 203.1 | 277.0 | 260.8 | 1062 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.295 | 4.251 | 1.375 | 15.82 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2405 | 0.3079 | 0.8385 | 0.2778 | 4.887 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3109 | 0.3711 | 1.004 | 0.4915 | 4.818 |

=== "Reused"

    cpp-yyjson and yyjson reuse a memory pool sized from the input length. RapidJSON reuses the value and parse allocators and calls `Clear()` on both after each parse. simdjson reuses its parser. nlohmann-json has no reusable parser in this comparison.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.457 | 2.795 | 3.399 | 3.084 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5951 | 0.8224 | 1.283 | 0.7411 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 44.93 | 49.81 | 100.8 | 65.37 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01939 | 0.02889 | 0.08495 | 0.02385 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9285 | 1.683 | 3.555 | 1.064 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5023 | 0.5326 | 0.9676 | 0.6321 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.7 | 196.1 | 173.7 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.200 | 1.294 | 3.952 | 1.383 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2377 | 0.3087 | 0.8086 | 0.2838 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3096 | 0.3689 | 0.9928 | 0.4911 |

=== "Copy, fresh"

    cpp-yyjson, yyjson and RapidJSON parse the copy in place. Both simdjson APIs receive a padded copy.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.448 | 2.784 | 3.565 | 3.082 | 3.266 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5944 | 0.8143 | 1.277 | 0.7463 | 0.6450 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 69.29 | 96.90 | 127.0 | 126.5 | 90.08 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01921 | 0.02890 | 0.06127 | 0.02390 | 0.02357 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9348 | 1.686 | 2.561 | 1.059 | 1.012 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5018 | 0.5354 | 0.8113 | 0.6376 | 0.5612 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 142.0 | 201.7 | 262.5 | 261.6 | 174.2 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.294 | 2.841 | 1.375 | 1.306 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2365 | 0.3067 | 0.5733 | 0.2796 | 0.2570 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3092 | 0.3735 | 0.6870 | 0.4899 | 0.4549 |

=== "Copy, reused"

    As in **Copy, fresh**, but the parser or allocator and the destination buffer for the copy are reused. The bytes are still copied on every read.

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.454 | 2.795 | 3.545 | 3.076 | 3.260 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.6011 | 0.8142 | 1.278 | 0.7426 | 0.6410 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 45.04 | 49.70 | 78.40 | 63.33 | 52.48 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01928 | 0.02913 | 0.06080 | 0.02346 | 0.02268 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9284 | 1.684 | 2.546 | 1.056 | 1.012 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5017 | 0.5330 | 0.8171 | 0.6342 | 0.5591 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.0 | 103.9 | 162.2 | 159.2 | 118.9 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.207 | 1.283 | 2.841 | 1.377 | 1.311 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2393 | 0.3096 | 0.5631 | 0.2778 | 0.2551 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3095 | 0.3754 | 0.6819 | 0.4888 | 0.4555 |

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
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.344 | 2.681 | 3.465 | 2.974 | 3.158 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5131 | 0.7341 | 1.194 | 0.6665 | 0.5661 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 48.69 | 77.23 | 106.7 | 106.2 | 70.16 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01788 | 0.02754 | 0.06034 | 0.02314 | 0.02127 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7721 | 1.519 | 2.390 | 0.9077 | 0.8540 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4905 | 0.5230 | 0.8005 | 0.6261 | 0.5526 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 114.0 | 174.2 | 236.6 | 233.6 | 147.2 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.038 | 1.122 | 2.676 | 1.211 | 1.137 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2140 | 0.2857 | 0.5507 | 0.2510 | 0.2322 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2886 | 0.3520 | 0.6698 | 0.4649 | 0.4348 |

=== "Reused"

    | Input | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.346 | 2.685 | 3.448 | 2.981 | 3.160 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5121 | 0.7394 | 1.206 | 0.6633 | 0.5627 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 42.36 | 47.15 | 75.98 | 60.51 | 49.19 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01793 | 0.02763 | 0.05963 | 0.02268 | 0.02128 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7652 | 1.521 | 2.387 | 0.9056 | 0.8573 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4917 | 0.5250 | 0.8064 | 0.6231 | 0.5521 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 96.51 | 100.4 | 158.3 | 155.4 | 115.4 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.029 | 1.118 | 2.665 | 1.214 | 1.147 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2140 | 0.2855 | 0.5383 | 0.2500 | 0.2312 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2898 | 0.3547 | 0.6656 | 0.4642 | 0.4362 |

### Read findings

The two largest documents, `fgo` (48.8 MB) and `otfcc` (66.4 MB), account for most of the total time. On read-only input, reusing the allocator cut cpp-yyjson's time on `fgo` from 55.0 to 44.9 ms. Making a copy just to parse in place took 69.3 ms with fresh storage, whereas an already prepared buffer took 48.7 ms.

For a **single pass over all ten prepared inputs**, the medians sum to 168.34 ms for cpp-yyjson and 224.35 ms for simdjson On Demand with fresh storage. With reuse the sums were 144.54 and 171.54 ms. On Demand took 1.33× and 1.19× as long respectively. These ratios compare totals, not the average of ten per-document ratios.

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

=== "Reused storage"

    cpp-yyjson and yyjson reuse an allocator; RapidJSON reuses its `StringBuffer`. The other writers return a new string.

    | Input | cpp-yyjson | yyjson | RapidJSON |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.884 | 2.535 | 6.522 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1829 | 0.2127 | 0.8359 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 19.77 | 25.54 | 105.0 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006968 | 0.01115 | 0.06824 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4133 | 1.040 | 2.667 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2867 | 0.3346 | 0.9059 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 41.02 | 51.79 | 142.0 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2946 | 0.4009 | 2.734 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09569 | 0.1260 | 0.7964 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1363 | 0.1621 | 0.8133 |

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
    | [array_double](benchmark/images/write_array_double.svg) | 6.362 | 7.523 | Reused: 6.406 |
    | [array_double_append](benchmark/images/write_array_double_append.svg) | 14.47 | 14.38 | Range: 12.69 |
    | [array_int64](benchmark/images/write_array_int64.svg) | 4.636 | 4.765 | Reused: 4.622 |
    | [array_long_string](benchmark/images/write_array_long_string.svg) | 0.6399 | 2.515 | — |
    | [array_long_string_copy](benchmark/images/write_array_long_string_copy.svg) | 1.466 | 2.911 | — |
    | [array_object](benchmark/images/write_array_object.svg) | 62.96 | 108.1 | Macro: 63.03 |
    | [array_string](benchmark/images/write_array_string.svg) | 7.639 | 8.967 | Reused: 7.701 |
    | [array_string_copy](benchmark/images/write_array_string_copy.svg) | 19.16 | 19.56 | — |
    | [array_tuple](benchmark/images/write_array_tuple.svg) | 45.50 | 60.52 | — |
    | [object_append](benchmark/images/write_object_append.svg) | 27.18 | 30.78 | — |
    | [object_append_string_copy](benchmark/images/write_object_append_string_copy.svg) | 32.52 | 36.01 | — |
    | [object_range](benchmark/images/write_object_range.svg) | 16.05 | 30.45 | — |

    The fourth column reports a second cpp-yyjson implementation where one was measured. “Reused” means a reused allocator; “range” converts all elements in one call. For `array_object` the main column uses reflection and the alternative uses `VISITABLE_STRUCT`. The `_copy` cases copy strings into the document instead of borrowing them.

    Five cases allocate blocks larger than 32 MiB: `array_tuple`, `array_object`, `object_range`, `object_append` and `object_append_string_copy`. On the benchmark machine, [transparent huge pages](benchmark-method.md#allocator) can affect these times. The differences do not isolate the cost of the C++ interface.

### Write findings

*   **Serialization:** On `gsoc-2018` the bundled writer took 0.413 ms, versus 1.04 ms for yyjson. On `canada`, where the input consists largely of coordinates, the times were 1.88 and 2.53 ms. The bundled writer uses a [C port of xjb](acknowledgements.md#xjb) for floating-point numbers.
*   **Buffer reuse:** On `fgo` a reused output allocator reduced the median from 22.4 to 19.8 ms. On `otfcc` it fell from 45.2 to 41.0 ms. These inputs are large enough for [huge-page behavior](benchmark-method.md#allocator) to affect the comparison.
*   **Construction:** Appending doubles one at a time took 14.47 ms in C++ and 14.38 ms in C. Passing a range reduced the C++ time to 12.69 ms. Copying the short strings took about 2.5 times as long as borrowing them. Only borrow strings whose [storage stays valid](api-lifetimes.md#strings-that-a-mutable-document-is-built-from).

## Impact of large documents on total time { #how-much-do-the-largest-documents-matter }

Adding one median for each of the ten documents gives the time estimates below. Reads use fixed, read-only input and a fresh parser or allocator. Writes serialize an existing tree into a new buffer. Each multiplier divides the library's total by cpp-yyjson's total for the same operation, before rounding.

| Library | Read and visit (ms) | Relative | Serialize (ms) | Relative |
| --- | ---: | ---: | ---: | ---: |
| cpp-yyjson | 183.32 | 1.00× | 70.88 | 1.00× |
| yyjson | 309.20 | 1.69× | 113.19 | 1.60× |
| RapidJSON | 425.83 | 2.32× | 289.13 | 4.08× |
| simdjson DOM | 394.48 | 2.15× | 324.24 | 4.57× |
| simdjson On Demand | 271.81 | 1.48× | — | — |
| nlohmann-json | 1750.44 | 9.55× | 512.68 | 7.23× |

`fgo` (48.8 MB) and `otfcc` (66.4 MB) account for **96.6% of cpp-yyjson's read total**. For short messages, the individual timings and the [single-message results](benchmark-typed.md#data-binding-findings) are more useful than the total.
