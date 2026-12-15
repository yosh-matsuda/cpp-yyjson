# Data binding benchmarks

The read benchmark measures the time to parse JSON and convert it to a **C++ object**. The write benchmark measures the time to produce a **JSON string** from a C++ object. The [DOM benchmarks](benchmark-dom.md) include a separate measurement for parsing JSON and visiting every element without a C++ model.

The [models](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/bench_typed.hpp) account for every key, including names such as `@context` and `public`. The seven documents and two short messages use the same fields across libraries. The last three rows repeat `canada` with [different coordinate types](#other-number-types).

Each chart compares **median time per operation in microseconds** for one input. Shorter bars are faster. Each chart has its own scale. Select a chart to enlarge it, or switch tabs for the tables. A dash means there was no comparable measurement, not zero time.

## Read performance for C++ types { #reading-into-c-types }

The [server configuration example](quick-start.md) uses `read<T>` to create a new object. Its [message loop](quick-start.md#try-with-server) uses `read_into` to reuse an existing one.

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Read into a C++ object](benchmark/images/typed_read_canada.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada.svg)
    - [![citm_catalog: Read into a C++ object](benchmark/images/typed_read_citm_catalog.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_citm_catalog.svg)
    - [![twitter: Read into a C++ object](benchmark/images/typed_read_twitter.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitter.svg)
    - [![twitterescaped: Read into a C++ object](benchmark/images/typed_read_twitterescaped.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitterescaped.svg)
    - [![poet: Read into a C++ object](benchmark/images/typed_read_poet.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_poet.svg)
    - [![github_events: Read into a C++ object](benchmark/images/typed_read_github_events.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_github_events.svg)
    - [![gsoc-2018: Read into a C++ object](benchmark/images/typed_read_gsoc-2018.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_gsoc-2018.svg)
    - [![github_event: Read into a C++ object](benchmark/images/typed_read_github_event.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_github_event.svg)
    - [![twitter_status: Read into a C++ object](benchmark/images/typed_read_twitter_status.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitter_status.svg)
    - [![canada (float): Read into a C++ object](benchmark/images/typed_read_canada_float.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada_float.svg)
    - [![canada (variant): Read into a C++ object](benchmark/images/typed_read_canada_variant.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada_variant.svg)
    - [![canada (integer): Read into a C++ object](benchmark/images/typed_read_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_read_canada_integral_reals.svg)

    </div>

=== "New object"

    `read<T>` returns a new object. The DOM path first parses a document, then calls `cast<T>()`. Glaze and reflect-cpp also produce a new object per read.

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
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1759 | 2376 | 2039 | 3293 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2310 | 3095 | 2634 | 7928 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 968.3 | 1390 | — | — |

=== "Reused object"

    `read_into` resets omitted fields. `merge_into` and Glaze keep them, so those two columns are comparable for partial updates. Each iteration reads the same input. There is no equivalent reused-object row for reflect-cpp.

    | Input | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1809 | 1809 | 2028 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 475.3 | 477.5 | 637.9 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 221.9 | 221.7 | 312.4 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 321.6 | 321.6 | 488.4 |
    | [poet](benchmark/images/typed_read_poet.svg) | 999.1 | 999.5 | 1252 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 25.76 | 25.85 | 33.00 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 811.0 | 782.9 | 1296 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5200 | 0.4726 | 0.5476 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.063 | 1.109 | 1.431 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1699 | 1700 | 1923 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2157 | 2156 | 2450 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 882.6 | 882.6 | — |

=== "DOM stages"

    The charts compare `read<T>` with two ways to parse and call `cast<T>()`. All three produce a new C++ object. Only **Pool + cast** reuses the parser's memory pool.

    **Parse only** measures `read(json)` separately, including destruction of the temporary document. It does not produce a C++ object.

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_canada.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada.svg)
    - [![citm_catalog: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_citm_catalog.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_citm_catalog.svg)
    - [![twitter: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_twitter.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitter.svg)
    - [![twitterescaped: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_twitterescaped.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitterescaped.svg)
    - [![poet: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_poet.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_poet.svg)
    - [![github_events: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_github_events.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_github_events.svg)
    - [![gsoc-2018: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_gsoc-2018.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_gsoc-2018.svg)
    - [![github_event: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_github_event.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_github_event.svg)
    - [![twitter_status: Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_twitter_status.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitter_status.svg)
    - [![canada (float): Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_canada_float.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_float.svg)
    - [![canada (variant): Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_canada_variant.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_variant.svg)
    - [![canada (integer): Direct read, DOM conversion and parsing alone](benchmark/images/typed_stages_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_integral_reals.svg)

    </div>

    | Input | Parse only | Parse + cast | Pool + cast |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_stages_canada.svg) | 2212 | 2355 | 2353 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 496.6 | 689.9 | 681.2 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 196.1 | 404.3 | 402.1 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 264.7 | 476.3 | 475.0 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1105 | 1741 | 1725 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.52 | 46.29 | 46.01 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 884.6 | 1749 | 1730 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3643 | 0.8897 | 0.8513 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8945 | 1.840 | 1.786 |
    | [canada (float)](benchmark/images/typed_stages_canada_float.svg) | 2212 | 2376 | 2378 |
    | [canada (variant)](benchmark/images/typed_stages_canada_variant.svg) | 2211 | 3095 | 3116 |
    | [canada (integer)](benchmark/images/typed_stages_canada_integral_reals.svg) | 1057 | 1390 | 1380 |

### Missing fields on input { #what-the-reader-does-with-missing-fields }

Glaze reads with `error_on_unknown_keys = false`. For the GitHub event payloads, reflect-cpp uses `rfl::DefaultIfMissing` so an absent `ref` is accepted. The models distinguish an absent key (`std::optional`) from a JSON `null` (`std::variant<std::monostate, T>`). A reflect-cpp parser maps `std::monostate` to `null` instead of `{}`.

For independent messages, [replace the previous object](updates-and-memory-reuse.md#replace-or-patch). Otherwise a missing key can carry a value from one record into the next. For partial updates, `merge_into` and Glaze both retain omitted fields when they reuse an object. The benchmark does not test whether the two operations agree on every JSON Merge Patch.

## Write performance for C++ types { #writing-from-c-types }

`write(t)` returns a new string. For repeated writes, [`write(t, out)` reuses the capacity of `out`](updates-and-memory-reuse.md#reuse-the-output-string).

=== "Charts"

    <div class="benchmark-gallery" markdown="1">

    - [![canada: Write a C++ object](benchmark/images/typed_write_canada.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada.svg)
    - [![citm_catalog: Write a C++ object](benchmark/images/typed_write_citm_catalog.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_citm_catalog.svg)
    - [![twitter: Write a C++ object](benchmark/images/typed_write_twitter.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitter.svg)
    - [![twitterescaped: Write a C++ object](benchmark/images/typed_write_twitterescaped.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitterescaped.svg)
    - [![poet: Write a C++ object](benchmark/images/typed_write_poet.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_poet.svg)
    - [![github_events: Write a C++ object](benchmark/images/typed_write_github_events.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_github_events.svg)
    - [![gsoc-2018: Write a C++ object](benchmark/images/typed_write_gsoc-2018.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_gsoc-2018.svg)
    - [![github_event: Write a C++ object](benchmark/images/typed_write_github_event.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_github_event.svg)
    - [![twitter_status: Write a C++ object](benchmark/images/typed_write_twitter_status.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitter_status.svg)
    - [![canada (float): Write a C++ object](benchmark/images/typed_write_canada_float.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada_float.svg)
    - [![canada (variant): Write a C++ object](benchmark/images/typed_write_canada_variant.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada_variant.svg)
    - [![canada (integer): Write a C++ object](benchmark/images/typed_write_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_write_canada_integral_reals.svg)

    </div>

=== "New string"

    `write(t)` writes the C++ object to a new string. The DOM benchmark times `object(t).write()` or `array(t).write()`, depending on the root type. Each call builds one document and serializes it.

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
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1750 | 2060 | 2595 | 3763 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2031 | 2569 | 2369 | 3422 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 180.7 | 718.2 | — | — |

=== "Reused storage"

    The direct writer and Glaze overwrite an existing string. The DOM writer builds a new document but reuses an allocator for its output. The benchmark has no reused-string result for reflect-cpp.

    | Input | `write(t, out)` | Via DOM | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1979 | 2321 | 2087 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 120.4 | 339.5 | 131.3 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.06 | 187.8 | 102.5 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 71.83 | 187.7 | 102.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 489.6 | 788.8 | 548.1 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.427 | 15.96 | 10.69 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 357.4 | 588.3 | 546.0 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1379 | 0.4706 | 0.2001 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3974 | 1.136 | 0.5365 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1692 | 2063 | 2416 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2019 | 2584 | 2166 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 175.2 | 722.2 | — |

Glaze enables `escape_control_characters` to produce valid JSON for control characters. The benchmark checks that each writer's output reads back into the reference object. Equal values need not have identical JSON text.

## Alternative coordinate types { #other-number-types }

`canada` contains coordinate pairs. The usual model stores each coordinate as a `double`. The three additional measurements change that choice:

*   **Float** keeps the same input and stores coordinates as `float`.
*   **Variant** uses `std::variant<std::int64_t, double>`. The reader must select an alternative for each coordinate.
*   **Integer** changes the input too. Coordinates are rounded and written as reals such as `-65.0`. cpp-yyjson accepts these as integers; Glaze and reflect-cpp do not. The integer writer then emits `-65`. This is not a lossless shortcut for the original coordinates.

## Data binding findings

*   **Small messages:** `github_event` is a 1.1 KB event; `twitter_status` is a 2.5 KB status. Both have whitespace between tokens removed. The reader times 100 calls together and reports the time per call. Reusing a string for `github_event` reduced write time from 0.181 to 0.138 µs. The [2.5.0 result](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.5.0/test/cpp_yyjson_bench_typed.log) for a new string was 0.215 µs.
*   **String-heavy inputs:** Reusing the output string reduced write time by about 15% on `github_events` and 18% on `twitterescaped`, but by less than 3% on each of the other five documents. Input size alone is a poor guide to the benefit of reuse.
*   **Coordinates:** Reading `canada` directly took 1,906 µs, versus 2,355 µs for a DOM read and cast. On the rounded integer input, `write(t)` took 181 µs, down from 376 µs in 2.5.0.

Treat small differences cautiously. In a separate build, adding the `twitter_status` case changed the DOM read times for `twitter` and `twitterescaped` by 3.5% without changing the library. The [method and raw measurements](benchmark-method.md) describe the build, precision and checks.
