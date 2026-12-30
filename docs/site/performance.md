# Tune performance

Timing the parser alone leaves out the cost of converting JSON to a C++ struct. If your program uses a struct, include that conversion in the measurement. If you need only a few keys, compare reading them into a [small struct](unknown-keys-and-values.md#read-selected-fields) with looking them up in the [DOM](dom.md).

## Read and write C++ types with the data binding API

Use `yyjson::read<T>(json)` and `yyjson::write(t)` when you know the shape of the data. Both can skip the intermediate document. On the [seven documents and two messages](benchmark-typed.md#data-binding-benchmarks) in the benchmark, `read<T>` took 67–90% of the time of `read(json).cast<T>()`. `write(t)` took 35–85% of the time of `object(t).write()` or `array(t).write()`, depending on the root type.

If you allow comments but rarely receive them, pass `yyjson::ReadFlag::AllowComments` to `read<T>`. Strict JSON still takes the direct path for supported types. If most inputs contain comments, try `yyjson::read(json, flag).cast<T>()` to avoid starting over at the first comment. See [when the reader needs a document](read-paths.md).

### Choose between strings and views

*   **Keep the result after the read:** Use `std::string` for fields, map keys and values. `read<T>`, `read_into` and `merge_into` release temporary documents before returning. The compile-time [ownership check](api-concepts.md#limits-of-the-ownership-check) cannot detect every borrowed string.
*   **Keep the document instead:** Parse once with `auto doc = yyjson::read(json);` and use `doc.cast<T>()` to borrow text or values through `std::string_view` or `yyjson::json_view`. Keep `doc` alive for every use of the views.

## Reuse the result object and the output string

For a sequence of similar messages, keep the destination and output buffer outside the loop. Replace the body of `main` in the [Quick start](quick-start.md#1-read-and-write-a-struct) with:

```cpp
Server server;
std::string out;
for (const auto input : {R"({"host":"localhost","port":8080})",
                         R"({"host":"edge"})"})
{
    yyjson::read_into(input, server);
    yyjson::write(server, out);
    std::cout << out << '\n';
}
```

The second line is `{"host":"edge","port":80}`. `read_into` resets omitted fields but can reuse string and vector capacity and, for [supported maps](api-functions.md#yyjsonread_into-yyjsonmerge_into), map nodes. Use `merge_into` for a [patch](direct-read-write.md#replace-or-patch) that keeps port `8080`. On the six benchmark documents with strings, `read_into` saved 8–42% of the time of a fresh read and `merge_into` saved 8–44%.

`write(t, out)` overwrites `out`. Keep it separate from the data in `t`. If you know the output size, [reserve more than that size](api-functions.md#output-capacity) first. Each time the direct writer outgrows the string, it must copy the bytes already written. For one large output, try `write(t)` instead: after the first growth it uses `realloc`, which can extend the buffer in place.

## Write casters that convert C++ values

First check whether a [key rename](annotations.md), a [tagged variant](rules-tags.md#tagged-variants) or a [`yyjson::value` field](mixed.md) already describes the conversion.

*   **Reading:** A [translator](caster.md) takes a C++ value. Its [in-place form](rules-casters.md#reading-into-an-existing-field) can fill an existing field. To inspect JSON inside a caster, take a [`yyjson::json_view`](rules-casters.md#reading-a-json-value-in-a-caster) and use it only during the call. These forms can read directly. A caster that takes a DOM value needs a document, as does a [registered array sink](conversions.md#read-only-array-sinks). The [enclosing type](read-paths.md) can determine how much of the input becomes a document.
*   **Writing:** Return a C++ value from `to_json` or use an [emitter](rules-casters.md#writing-members-with-an-emitter). For a large member, [return a view or `std::cref`](rules-casters.md#what-to_json-returns) to avoid a copy. Use [`should_omit`](rules-casters.md#omitting-a-field-with-no-value) to skip a field. A caster that [fills a mutable DOM reference](rules-casters.md#writing-into-a-json-value-in-a-caster) needs a temporary document for the values it converts. The writer can still write the surrounding object directly.

## Reuse an allocator with the DOM API

Keep a [`pool_allocator`](api-allocators.md#yyjsonpool_allocator) across reads and call `pool.reserve(json)` before `yyjson::read(json, pool)`. Let the previous document go out of scope before reusing its space. For inputs of unknown size, a [`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) grows as needed. Reuse saved [about 18%](benchmark-dom.md#read-findings) on the 48.8 MB and 66.4 MB inputs, but little on smaller ones.

Try [in-situ parsing](dom-memory.md#parse-in-situ) if you already own a writable, padded buffer. The parser modifies it. Keep the buffer alive and unchanged afterwards while the document uses it. Copying read-only input just to parse it in place can cost more than it saves.

If the destination already provides a buffer, [write the DOM into a span](dom-memory.md#write-into-an-existing-buffer). Include the cost of `write_max_memory_usage` in your measurements if you call it for each document: it walks the tree before the writer does.

## Build documents with fewer insertions

*   Convert a whole range with `yyjson::array(values)` to allocate its elements in one block instead of appending them one at a time.
*   Refer to strings only when their storage will stay valid for the [lifetime of the document](api-lifetimes.md#lifetimes). Otherwise pass `yyjson::copy_string`. In the [array benchmark](benchmark-dom.md#document-building), building and writing `array_string_copy` took 2.5 times as long as `array_string`.
*   An initializer list of `yyjson::value` creates a document for each element. A tuple of pairs writes members into one document. For nested objects or arrays, insert `empty_object` or `empty_array` and fill the returned reference in place.

For example, with `<tuple>` and `<utility>` included:

```cpp
yyjson::object item = std::tuple{std::pair{"id", 1}, std::pair{"name", "book"}};
auto prices = item.emplace("prices", yyjson::empty_object);
prices.emplace("USD", 12);
prices.emplace("EUR", 10);
```

## Key lookup

When a `json_view` reads from text, iterate once in order. Array indexing scans from the start each time. Object `find`, `contains` and `operator[]` scan up to the requested key, and `size()` scans the whole object. The reader remembers members for the last few objects it searched.

Put a variant tag first so the reader knows which alternative to read. With an [adjacent tag](rules-tags.md#adjacent-tag), a payload before its tag needs a temporary document. `write` puts the tag first unless a [struct field holds it](rules-tags.md#a-field-that-holds-the-tag), in which case declaration order applies.

## Enable optimizations in the bundled backend { #build-with-the-fast-paths-of-the-bundled-backend }

Direct reads and writes need the bundled backend or [external yyjson 0.12.0 or later](api-build.md#backend-versions). To match the [benchmark build](benchmarks.md) more closely:

*   On x86-64, use `-DCPPYYJSON_ENABLE_AVX2=ON` only if all target CPUs support AVX2. The bundled backend can then process strings 32 bytes at a time instead of 16. Compile your own code separately for the target CPU to enable AVX2 in `cpp_yyjson.hpp`. The benchmark used `-march=x86-64-v3`.
*   With `FetchContent` or `add_subdirectory`, use [`cpp_yyjson_enable_lto(my_app)`](api-build.md#link-time-optimization) to optimize your target and the bundled backend together in `Release` or `RelWithDebInfo`.
*   On Linux with glibc, the bundled backend requests transparent huge pages for blocks of at least 32 MiB. This can reduce page faults. To measure the difference on your system, configure a second build with `-DCPPYYJSON_DISABLE_HUGE_PAGES=ON`.
