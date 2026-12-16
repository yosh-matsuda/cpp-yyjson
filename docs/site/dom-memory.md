# DOM buffers and allocators

By default, `yyjson::read(input)` lets you reuse the input immediately, and `doc.write()` gives you text you can keep after the document is gone. You can change where the writer puts the output, where the parser decodes strings, or where it stores the tree. Each choice has a different lifetime rule.

## Write into an existing buffer

Suppose your logger already has a scratch buffer for one line of JSON. Pass it to the document's [`write` member](api-dom.md#writing-into-a-buffer) as a `std::span<char>`. If the buffer cannot cover the writer's upper bound, this example uses an owning string for that line instead.

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>
#include <span>
#include <string_view>

void log_record(const yyjson::reader::value& doc, std::span<char> buffer)
{
    const auto flags = yyjson::WriteFlag::NewlineAtEnd;
    if (doc.write_max_memory_usage(flags) <= buffer.size())
    {
        std::string_view line = doc.write(buffer, flags);
        std::cout << line;
    }
    else
    {
        std::cout << doc.write(flags);
    }
}

int main()
{
    std::array<char, 512> buffer;
    log_record(yyjson::read(R"({"port":443})"), buffer);
    log_record(yyjson::read(R"({"port":8080})"), buffer);
}
```

```text
{"port":443}
{"port":8080}
```

Use the **same flags and unchanged document** for sizing and writing. The writer uses part of the buffer as temporary storage, so even the final text length plus one byte can be too small. The bound is conservative: a smaller buffer might work. Computing it walks the tree and can allocate temporary storage of its own.

*   Keep the output buffer separate from any input the document still uses. Send only the returned view's `size()` bytes. The view borrows the buffer, not the document. Finish using it before the next write or before the buffer moves or goes out of scope.
*   If a queue needs the text later, keep `auto line = doc.write(flags);` instead. The resulting [`yyjson::json_string`](api-lifetimes.md#written-strings-and-allocators) owns the text. Assigning it to a `std::string_view` does not extend its lifetime.
*   If you skip the size check and run out of space, `write` throws [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error). Discard the buffer contents. With the bundled backend, `code()` is `yyjson::WriteErrorCode::MemoryAllocation` for insufficient space and `yyjson::WriteErrorCode::InvalidParameter` for an empty span. Do not retry unrelated errors as capacity failures.

The span overload and size estimate require the [bundled backend or external yyjson 0.13.0 or later](api-build.md#backend-versions). For a C++ struct rather than a DOM, [reuse a `std::string`](updates-and-memory-reuse.md#reuse-the-output-string).

## Parse in situ

Use `ReadInsitu` when you own a writable receive buffer and can finish processing the document before the next message arrives. The parser decodes strings directly in that buffer, saving an input copy. It still needs space for the tree. If you need the original bytes for logging or retries, or would have to copy the input just to make it writable, prefer an ordinary `read`.

Here the message also contains a trailing comma. Save the byte count **before** adding padding, then combine the two flags with `|`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

int main()
{
    std::string input = R"({"path":"logs\/today",})";
    const auto length = input.size();
    input.append(yyjson::padding_size, '\0');
    const auto flags = yyjson::ReadFlag::ReadInsitu | yyjson::ReadFlag::AllowTrailingCommas;
    {
        auto doc = yyjson::read(input, length, flags);
        std::cout << doc.write() << '\n';
    }
    input.clear();
}
```

```json
{"path":"logs/today"}
```

*   Provide at least `yyjson::padding_size` writable bytes immediately after the JSON text. Include them in `input.size()`, but not in the length you pass to the parser. `reserve()` alone is insufficient. With a `char*`, the caller must check the available space.
*   Keep the buffer alive, unchanged and at the same address until you are done with the document **and** any borrowed keys or string views. Even on a parse error, do not assume the original text is intact.
*   [DOM `read`](api-dom-functions.md#in-place-parsing) throws `std::invalid_argument` for a `const` string or `std::string_view`, or for a `std::string&` without an explicit length or sufficient padding. [`read<T>`, `read_into` and `merge_into`](api-options.md#flags-of-yyjsonreadt) reject `ReadInsitu` even if the original buffer is writable.

## Choose a DOM allocator

If you usually process small documents within one function, declare a `stack_pool_allocator` in that function. The first message below fits in the 512-byte pool. For the second, `check_capacity` reports that the parser might need more than 512 bytes. In that case `host_name` uses the default allocator. Both calls return a copy of the host name.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <string_view>

std::string host_name(std::string_view input)
{
    yyjson::stack_pool_allocator<512> pool;
    auto doc = pool.check_capacity(input) ? yyjson::read(input, pool) : yyjson::read(input);
    auto object = doc.as_object().value();
    auto host = object["host"];
    return std::string(host.as_string().value());
}

int main()
{
    std::cout << host_name(R"({"host":"api"})") << '\n';
    std::cout << host_name(R"({"host":"web","ports":[80,443]})") << '\n';
}
```

```text
api
web
```

The example assumes a known message shape. For arbitrary input, [check the key and type](explore-and-edit-json.md#look-up-a-key). `object` and `host` are references into `doc`, and `host.as_string()` returns a borrowed view. Returning any of them would leave the caller referring to expired storage. When building a mutable document from a local string, [use `copy_string` on insertion](explore-and-edit-json.md#build-json-without-a-struct) for the same reason.

| When to use it | Where the memory lives |
| --- | --- |
| [`stack_pool_allocator<N>`](api-allocators.md#yyjsonstack_pool_allocatorstdsize_t-byte) for a small, bounded read | `N` bytes inside the allocator. Destroy documents and any `doc.write(pool)` results before resetting, reassigning or destroying the pool. To return the serialized text, use `doc.write()` instead. |
| [`pool_allocator`](updates-and-memory-reuse.md#reuse-a-dom-allocator) for repeated reads of known or measurable size | A fixed heap buffer. Call `reserve(input)` to grow it between reads. Documents and written strings keep their buffer alive. |
| [`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) for unpredictable sizes | Grows on demand. Documents and written strings keep the allocator alive. |

`check_capacity(input, flags)` tests an **empty** pool for one read with those flags. It does not account for live documents or reserve room for a write. If the pool is too small, `read` throws `yyjson::read_error` with `yyjson::ReadErrorCode::MemoryAllocation`; it does not switch allocators on its own. No allocator extends the lifetime of [borrowed input strings](api-lifetimes.md#strings-that-a-document-returns).
