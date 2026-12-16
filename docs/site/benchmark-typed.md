# Data binding benchmarks

The read benchmark measures the time to parse JSON and convert it to a **C++ object**. The write benchmark measures the time to produce a **JSON string** from a C++ object. The [DOM benchmarks](benchmark-dom.md) include a separate measurement for parsing JSON and visiting every element without a C++ model.

The [models](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/test/bench_typed.hpp) account for every key, including names such as `@context` and `public`. The seven documents and two short messages use the same fields across libraries. The last three rows repeat `canada` with [different coordinate types](#other-number-types).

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
    | [canada](benchmark/images/typed_read_canada.svg) | 1944 | 2352 | 2124 | 3310 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 522.1 | 688.5 | 823.8 | 1667 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 322.1 | 400.8 | 457.2 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 434.9 | 475.6 | 635.2 | 1595 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1314 | 1720 | 1966 | 2797 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.28 | 45.74 | 60.13 | 127.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1424 | 1748 | 2003 | 3401 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.7051 | 0.8965 | 0.9600 | 2.029 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.255 | 1.842 | 1.830 | 7.746 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1757 | 2372 | 2027 | 3281 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2306 | 3101 | 2609 | 8280 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 968.7 | 1388 | — | — |

=== "Reused object"

    `read_into` resets omitted fields. `merge_into` and Glaze keep them, so those two columns are comparable for partial updates. Each iteration reads the same input. There is no equivalent reused-object row for reflect-cpp.

    | Input | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1860 | 1851 | 2004 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 474.2 | 477.6 | 637.7 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 221.6 | 221.8 | 311.4 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 321.0 | 321.0 | 483.5 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1004 | 1007 | 1273 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 25.51 | 25.43 | 32.92 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 824.9 | 793.8 | 1368 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.4992 | 0.4745 | 0.5619 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.053 | 1.116 | 1.416 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1708 | 1715 | 1906 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2148 | 2151 | 2437 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 880.8 | 880.9 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2208 | 2352 | 2353 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 491.7 | 688.5 | 684.8 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 194.0 | 400.8 | 400.5 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 267.3 | 475.6 | 475.7 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1108 | 1720 | 1719 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.81 | 45.74 | 47.44 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 876.5 | 1748 | 1737 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3640 | 0.8965 | 0.8430 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.9034 | 1.842 | 1.784 |
    | [canada (float)](benchmark/images/typed_stages_canada_float.svg) | 2207 | 2372 | 2373 |
    | [canada (variant)](benchmark/images/typed_stages_canada_variant.svg) | 2208 | 3101 | 3109 |
    | [canada (integer)](benchmark/images/typed_stages_canada_integral_reals.svg) | 1058 | 1388 | 1386 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1982 | 2318 | 2295 | 3399 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 122.5 | 339.2 | 174.5 | 620.9 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 71.78 | 188.5 | 143.0 | 416.3 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 86.92 | 189.3 | 143.3 | 416.9 |
    | [poet](benchmark/images/typed_write_poet.svg) | 517.1 | 880.1 | 903.3 | 2227 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.308 | 16.03 | 13.40 | 38.82 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 352.5 | 665.6 | 910.7 | 1913 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1805 | 0.5228 | 0.3244 | 1.039 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5402 | 1.172 | 0.6736 | 2.338 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1756 | 2070 | 2592 | 3767 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2036 | 2584 | 2374 | 3432 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 181.6 | 720.1 | — | — |

=== "Reused storage"

    The direct writer and Glaze overwrite an existing string. The DOM writer builds a new document but reuses an allocator for its output. The benchmark has no reused-string result for reflect-cpp.

    | Input | `write(t, out)` | Via DOM | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1974 | 2320 | 2084 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 119.7 | 339.5 | 134.6 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 71.06 | 188.4 | 103.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 71.07 | 188.5 | 103.4 |
    | [poet](benchmark/images/typed_write_poet.svg) | 508.2 | 794.0 | 548.4 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 6.879 | 15.99 | 10.66 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 351.4 | 590.0 | 548.2 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1355 | 0.4658 | 0.1998 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3906 | 1.135 | 0.5248 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1703 | 2064 | 2410 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2018 | 2593 | 2171 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 174.9 | 717.5 | — |

Glaze enables `escape_control_characters` to produce valid JSON for control characters. The benchmark checks that each writer's output reads back into the reference object. Equal values need not have identical JSON text.

## Alternative coordinate types { #other-number-types }

`canada` contains coordinate pairs. The usual model stores each coordinate as a `double`. The three additional measurements change that choice:

*   **Float** keeps the same input and stores coordinates as `float`.
*   **Variant** uses `std::variant<std::int64_t, double>`. The reader must select an alternative for each coordinate.
*   **Integer** changes the input too. Coordinates are rounded and written as reals such as `-65.0`. cpp-yyjson accepts these as integers; Glaze and reflect-cpp do not. The integer writer then emits `-65`. This is not a lossless shortcut for the original coordinates.

## Data binding findings

*   **Small messages:** `github_event` is a 1.1 KB event; `twitter_status` is a 2.5 KB status. Both have whitespace between tokens removed. The reader times 100 calls together and reports the time per call. Reusing a string for `github_event` reduced write time from 0.181 to 0.135 µs. The [2.5.0 result](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.5.0/test/cpp_yyjson_bench_typed.log) for a new string was 0.215 µs.
*   **String-heavy inputs:** Reusing the output string reduced write time by about 17% on `github_events` and 18% on `twitterescaped`, but by less than 3% on each of the other five documents. Input size alone is a poor guide to the benefit of reuse.
*   **Coordinates:** Reading `canada` directly took 1,944 µs, versus 2,352 µs for a DOM read and cast. On the rounded integer input, `write(t)` took 182 µs, down from 376 µs in 2.5.0.

Treat small differences cautiously. In a separate build, adding the `twitter_status` case changed the DOM read times for `twitter` and `twitterescaped` by 3.5% without changing the library. The [method and raw measurements](benchmark-method.md) describe the build, precision and checks.
