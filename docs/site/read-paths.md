# Direct reads and temporary documents { #when-does-a-read-need-a-document }

`yyjson::read<T>` can fill a C++ object directly from text. For example, if your struct has just an `id`, the reader can skip a large `values` array while still checking its syntax. A **direct read** can still allocate strings and vectors for your result. What it avoids is building a tree of JSON values first.

`read_into` and `merge_into` can also read directly. All three need the bundled backend or [yyjson 0.12.0 or later](api-build.md#backend-versions) for this. Use [the DOM](dom.md) explicitly if you want to keep a document or borrow its strings.

## Check the flags and the input

For a type that supports direct reading, the [read flags](api-options.md#flags-of-yyjsonreadt) determine where the reader starts:

| `yyjson::ReadFlag` | What happens |
| --- | --- |
| `NoFlag` or `AllowInvalidUnicode` | The reader starts directly from the text. |
| `AllowComments`, `AllowTrailingCommas`, `Json5` and other syntax extensions | Strict JSON still reads directly. At extended syntax such as a comment, the reader starts again from the beginning with a document. `AllowBom` can skip a leading byte order mark directly. |
| `NumberAsRaw` or `BignumAsRaw` | The reader starts with a document. A raw number can be kept in a JSON value, but cannot be cast to a C++ number or string. |
| `ReadInsitu`, even with other flags | The call throws `std::invalid_argument`. Only the [DOM read](api-dom-functions.md#yyjsonread) accepts writable input for in-situ parsing. |

If nearly every input uses extended syntax, try `yyjson::read(json, flag).cast<T>()` to parse once. Even strict JSON can trigger a retry, for example a number with six or more exponent digits.

## Check the type

Ordinary structs, containers, maps, [tagged variants](rules-tags.md#tagged-variants) and [translators](caster.md) can read directly. A temporary document can cover **one value**, **one field** or **the entire input**. These are common cases:

*   **A caster with a DOM parameter:** The reader needs a document for that value. For a vector of such values, it can parse the array once rather than parse every element separately. In an unconstrained root struct with multiple fields, `read<T>` and `read_into` can limit the document to the vector field. If the field is absent, it needs no document. A [caster taking `json_view`](rules-casters.md#reading-a-json-value-in-a-caster) can inspect the text directly instead.
*   **Untagged variants that can call user code:** The reader uses a document so it can rule out alternatives before invoking a caster or predicate. In a plain root struct with multiple fields, `read<T>` and `read_into` can limit the document to a `std::variant` or `yyjson::any_of_variant` that comes last **in the input object**.
*   **Constraints that compare JSON values:** For example, `unique_items` on an array of structs needs a document. The direct reader can check a numeric bound in `items` against each vector element. Even a direct read may scan a map twice to check its size. See [the cost of constraints](rules-checks.md#the-cost-of-constraints).
*   **Registered array sinks:** The reader parses the whole input first, even for a nested sink. A sink can [sum the elements without a C++ vector](custom-conversions.md#total-an-array-without-keeping-its-elements). An ordinary custom range can read directly, but a retry may repeat `push_back`. A sink avoids that retry, though [separate variant trials](conversions.md#delivery-and-retries) can still call `append` again.

Read policies, required fields, constraints and `merge_into` can require a whole document where a field alone would otherwise suffice. See the [full rules for containers and variants](api-functions.md#direct-reads-and-the-fallback-to-a-document).

## Read failures and retries { #what-if-a-read-fails }

Malformed input can cause a second parse to report `yyjson::read_error`. For valid JSON that does not fit `T`, the reader may report `yyjson::bad_cast` directly, parse just the offending value to identify its type or retry the whole input. With several errors, a document cast may report a different one first. Use the [path and position](validation-and-errors.md#locate-a-bad-value) to locate the failure.

Keep `from_json` free of external effects. Even a successful read can call it more than once for the same value if a later field causes a retry.

## Check the path with diagnostics

On x86-64 or Arm64 Linux, use a full test build of this repository with the bundled backend and no LTO. These commands assume Ninja Multi-Config and a configured `build` directory:

```sh
cmake --build build --config Release --target count_read_paths
build/test/Release/count_read_paths partial 1000
build/test/Release/count_read_paths local 1000
build/test/Release/count_read_paths caster 1000
```

Each case reads the same 2519-byte input: an array of 1000 alternating `1` and `-1` values followed by `"id":7`.

| Case | What the result needs | `documents` | `largest_dom_bytes` |
| --- | --- | ---: | ---: |
| `partial` | Just the integer `id` | 0 | 0 |
| `local` | Just `id`, through a DOM caster | 1 | 1 |
| `caster` | The array through DOM element casters, plus `id` | 1 | 2501 |

`initial_dom=0` in all three cases means the reader started directly. `attempts` counts calls to the document parser, including failures. `documents` counts successful parses. `largest_dom_bytes` is the largest number of input bytes consumed by a single successful parse. Compare it with the total input size, `input_bytes`. A full-input parse after a direct start can indicate a retry.

The [diagnostic guide](benchmark-method.md#read-path-diagnostics) covers single-configuration builds, more cases, intentional constraint failures and the separate `bench_read_paths` timing tool. These probes are not part of the [benchmark comparisons](benchmarks.md).
