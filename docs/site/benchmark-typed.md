# Data binding benchmarks

The read benchmark measures the time to parse JSON and convert it to a **C++ object**. The write benchmark measures the time to produce a **JSON string** from a C++ object. The [DOM benchmarks](benchmark-dom.md) include a separate measurement for parsing JSON and visiting every element without a C++ model.

The [models](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/bench_typed.hpp) account for every key, including names such as `@context` and `public`. The seven documents and two short messages use the same fields across libraries. The last three rows repeat `canada` with [different coordinate types](#other-number-types).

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
    | [canada](benchmark/images/typed_read_canada.svg) | 1873 | 2340 | 2130 | 3309 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 518.5 | 690.8 | 827.2 | 1673 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 321.4 | 403.3 | 457.7 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 432.5 | 473.6 | 635.8 | 1602 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1328 | 1706 | 1943 | 2821 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 36.62 | 46.80 | 59.88 | 126.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1413 | 1763 | 2002 | 3410 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.6871 | 0.9005 | 0.9669 | 2.044 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.246 | 1.857 | 1.829 | 7.794 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1691 | 2363 | 2032 | 3279 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2301 | 3082 | 2606 | 8191 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 970.9 | 1379 | — | — |

=== "Reused object"

    `read_into` resets omitted fields. `merge_into` and Glaze keep them, so those two columns are comparable for partial updates. Each iteration reads the same input. There is no equivalent reused-object row for reflect-cpp.

    | Input | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1782 | 1776 | 2008 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 477.0 | 478.1 | 636.2 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 224.5 | 224.9 | 310.6 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 319.1 | 318.6 | 484.3 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1005 | 1002 | 1263 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 26.00 | 25.98 | 33.08 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 813.1 | 794.3 | 1306 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5345 | 0.4697 | 0.5669 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.078 | 1.138 | 1.415 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1634 | 1642 | 1912 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2148 | 2146 | 2433 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 883.9 | 883.0 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2193 | 2340 | 2340 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 490.2 | 690.8 | 686.7 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 193.9 | 403.3 | 404.1 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 264.2 | 473.6 | 475.6 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1100 | 1706 | 1717 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.72 | 46.80 | 46.68 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 880.3 | 1763 | 1745 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3632 | 0.9005 | 0.8649 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8850 | 1.857 | 1.802 |
    | [canada (float)](benchmark/images/typed_stages_canada_float.svg) | 2190 | 2363 | 2362 |
    | [canada (variant)](benchmark/images/typed_stages_canada_variant.svg) | 2192 | 3082 | 3105 |
    | [canada (integer)](benchmark/images/typed_stages_canada_integral_reals.svg) | 1042 | 1379 | 1377 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1987 | 2314 | 2299 | 3394 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 121.8 | 339.3 | 167.9 | 619.1 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 73.54 | 190.2 | 143.2 | 416.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.81 | 189.3 | 144.0 | 416.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 354.9 | 874.5 | 898.0 | 2229 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.471 | 15.92 | 13.43 | 38.63 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 357.7 | 668.4 | 914.6 | 1918 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1810 | 0.5384 | 0.3300 | 1.045 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5392 | 1.169 | 0.6568 | 2.319 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1749 | 2067 | 2598 | 3768 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2028 | 2564 | 2375 | 3426 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 181.5 | 717.6 | — | — |

=== "Reused storage"

    The direct writer and Glaze overwrite an existing string. The DOM writer builds a new document but reuses an allocator for its output. The benchmark has no reused-string result for reflect-cpp.

    | Input | `write(t, out)` | Via DOM | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1976 | 2320 | 2092 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 118.3 | 338.8 | 134.2 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.83 | 189.1 | 102.8 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 72.53 | 188.6 | 103.5 |
    | [poet](benchmark/images/typed_write_poet.svg) | 345.5 | 787.5 | 546.0 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.047 | 15.89 | 10.58 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 355.4 | 593.2 | 550.1 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1299 | 0.4733 | 0.1999 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3845 | 1.143 | 0.5161 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1685 | 2063 | 2407 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2009 | 2578 | 2174 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 175.4 | 719.1 | — |

Glaze enables `escape_control_characters` to produce valid JSON for control characters. The benchmark checks that each writer's output reads back into the reference object. Equal values need not have identical JSON text.

## Alternative coordinate types { #other-number-types }

`canada` contains coordinate pairs. The usual model stores each coordinate as a `double`. The three additional measurements change that choice:

*   **Float** keeps the same input and stores coordinates as `float`.
*   **Variant** uses `std::variant<std::int64_t, double>`. The reader must select an alternative for each coordinate.
*   **Integer** changes the input too. Coordinates are rounded and written as reals such as `-65.0`. cpp-yyjson accepts these as integers; Glaze and reflect-cpp do not. The integer writer then emits `-65`. This is not a lossless shortcut for the original coordinates.

## Data binding findings

*   **Small messages:** `github_event` is a 1.1 KB event; `twitter_status` is a 2.5 KB status. Both have whitespace between tokens removed. The reader times 100 calls together and reports the time per call. Writing `github_event` took 0.1810 µs with a new string and 0.1299 µs with a reused one.
*   **String-heavy inputs:** Reusing the output string reduced write time by 17% on `github_events` and 17% on `twitterescaped`. The difference was less than 3% on each of the other five documents.
*   **Three-byte UTF-8:** The AVX2 writer can check and copy ten three-byte characters at a time. On `poet`, a direct write to a new string took 354.9 µs.
*   **Coordinates:** Reading `canada` directly took 1,873 µs, versus 2,340 µs for a DOM read and cast. On the rounded integer input, `write(t)` took 181 µs.

Treat small differences cautiously. In a separate build, adding the `twitter_status` case changed the DOM read times for `twitter` and `twitterescaped` by 3.5% without changing the library. The [method and raw measurements](benchmark-method.md) describe the build, precision and checks.
