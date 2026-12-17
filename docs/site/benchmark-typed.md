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
    | [canada](benchmark/images/typed_read_canada.svg) | 1874 | 2357 | 2130 | 3309 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.4 | 691.4 | 827.2 | 1673 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 321.4 | 404.2 | 457.7 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 430.4 | 476.1 | 635.8 | 1602 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1318 | 1729 | 1943 | 2821 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.10 | 47.46 | 59.88 | 126.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1757 | 2002 | 3410 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.6894 | 0.8960 | 0.9669 | 2.044 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.238 | 1.860 | 1.829 | 7.794 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1692 | 2376 | 2032 | 3279 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2295 | 3103 | 2606 | 8191 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 967.6 | 1378 | — | — |

=== "Reused object"

    `read_into` resets omitted fields. `merge_into` and Glaze keep them, so those two columns are comparable for partial updates. Each iteration reads the same input. There is no equivalent reused-object row for reflect-cpp.

    | Input | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1786 | 1783 | 2008 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 477.8 | 480.2 | 636.2 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 227.1 | 227.5 | 310.6 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 323.4 | 323.2 | 484.3 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1005 | 1004 | 1263 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 26.04 | 26.11 | 33.08 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 820.6 | 794.3 | 1306 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5302 | 0.4723 | 0.5669 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.093 | 1.143 | 1.415 |
    | [canada (float)](benchmark/images/typed_read_canada_float.svg) | 1635 | 1643 | 1912 |
    | [canada (variant)](benchmark/images/typed_read_canada_variant.svg) | 2144 | 2145 | 2433 |
    | [canada (integer)](benchmark/images/typed_read_canada_integral_reals.svg) | 881.5 | 881.6 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2210 | 2357 | 2357 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 489.8 | 691.4 | 685.0 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 194.3 | 404.2 | 402.3 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 265.1 | 476.1 | 472.9 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1104 | 1729 | 1718 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 15.03 | 47.46 | 47.58 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 874.6 | 1757 | 1739 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3627 | 0.8960 | 0.8721 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8755 | 1.860 | 1.809 |
    | [canada (float)](benchmark/images/typed_stages_canada_float.svg) | 2212 | 2376 | 2378 |
    | [canada (variant)](benchmark/images/typed_stages_canada_variant.svg) | 2211 | 3103 | 3111 |
    | [canada (integer)](benchmark/images/typed_stages_canada_integral_reals.svg) | 1046 | 1378 | 1378 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1979 | 2320 | 2299 | 3394 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 119.5 | 337.5 | 167.9 | 619.1 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 73.47 | 189.6 | 143.2 | 416.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.19 | 189.3 | 144.0 | 416.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 356.2 | 875.4 | 898.0 | 2229 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.481 | 15.94 | 13.43 | 38.63 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 358.8 | 663.1 | 914.6 | 1918 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1833 | 0.5223 | 0.3300 | 1.045 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5329 | 1.168 | 0.6568 | 2.319 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1746 | 2066 | 2598 | 3768 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2030 | 2571 | 2375 | 3426 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 181.6 | 721.6 | — | — |

=== "Reused storage"

    The direct writer and Glaze overwrite an existing string. The DOM writer builds a new document but reuses an allocator for its output. The benchmark has no reused-string result for reflect-cpp.

    | Input | `write(t, out)` | Via DOM | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1978 | 2324 | 2092 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 117.3 | 338.7 | 134.2 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.76 | 191.6 | 102.8 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 72.50 | 191.4 | 103.5 |
    | [poet](benchmark/images/typed_write_poet.svg) | 346.1 | 789.8 | 546.0 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.099 | 15.94 | 10.58 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 359.0 | 589.9 | 550.1 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1275 | 0.4589 | 0.1999 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3838 | 1.144 | 0.5161 |
    | [canada (float)](benchmark/images/typed_write_canada_float.svg) | 1694 | 2066 | 2407 |
    | [canada (variant)](benchmark/images/typed_write_canada_variant.svg) | 2010 | 2591 | 2174 |
    | [canada (integer)](benchmark/images/typed_write_canada_integral_reals.svg) | 175.7 | 718.1 | — |

Glaze enables `escape_control_characters` to produce valid JSON for control characters. The benchmark checks that each writer's output reads back into the reference object. Equal values need not have identical JSON text.

## Alternative coordinate types { #other-number-types }

`canada` contains coordinate pairs. The usual model stores each coordinate as a `double`. The three additional measurements change that choice:

*   **Float** keeps the same input and stores coordinates as `float`.
*   **Variant** uses `std::variant<std::int64_t, double>`. The reader must select an alternative for each coordinate.
*   **Integer** changes the input too. Coordinates are rounded and written as reals such as `-65.0`. cpp-yyjson accepts these as integers; Glaze and reflect-cpp do not. The integer writer then emits `-65`. This is not a lossless shortcut for the original coordinates.

## Data binding findings

*   **Small messages:** `github_event` is a 1.1 KB event; `twitter_status` is a 2.5 KB status. Both have whitespace between tokens removed. The reader times 100 calls together and reports the time per call. Compared with [2.6.0](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/cpp_yyjson_bench_typed.log), writing `github_event` to a new string took 1.4% longer (0.1808 to 0.1833 µs). With a reused string, it took 7.5% less time (0.1379 to 0.1275 µs).
*   **String-heavy inputs:** In 2.7.0, reusing the output string reduced write time by 16% on `github_events` and 17% on `twitterescaped`. The difference was less than 3% on each of the other five documents.
*   **Three-byte UTF-8:** The AVX2 writer can check and copy ten three-byte characters at a time. On `poet`, direct writes to a new string took 356.2 µs, down from 499.4 µs in 2.6.0.
*   **Coordinates:** Reading `canada` directly took 1,874 µs, versus 2,357 µs for a DOM read and cast. On the rounded integer input, `write(t)` took 182 µs, down from 376 µs in 2.5.0.

Treat small differences cautiously. In a separate build, adding the `twitter_status` case changed the DOM read times for `twitter` and `twitterescaped` by 3.5% without changing the library. The [method and raw measurements](benchmark-method.md) describe the build, precision and checks.
