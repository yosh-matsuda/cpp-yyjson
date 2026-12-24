# Updates and memory reuse

Reusing a destination can save allocations. Whether it should also keep old values depends on the messages you receive.

| What does the input contain? | Use | What happens to an omitted field? |
| --- | --- | --- |
| [A complete replacement](#replace-or-patch) | `read_into` | Gets its default |
| [Only the changes](#reset-a-field-or-delete-a-map-entry) | `merge_into` | Keeps its current value |

For repeated work, reuse [a C++ object](#reuse-a-c-object) for reads, [a string](#reuse-the-output-string) for writes or [an allocator](#reuse-a-dom-allocator) for DOM documents.

## Replacement and partial updates { #replace-or-patch }

A subscription currently sends news and weather every 15 minutes. The next message lists only sports. Should the interval go back to the default of 60 minutes or stay at 15?

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Subscription
{
    int minutes = 60;
    std::vector<std::string> topics;
};

int main()
{
    const Subscription current{15, {"news", "weather"}};
    const auto input = R"({"topics":["sports"]})";

    auto replacement = current;
    yyjson::read_into(input, replacement);
    std::cout << yyjson::write(replacement) << '\n';

    auto patched = current;
    yyjson::merge_into(input, patched);
    std::cout << yyjson::write(patched) << '\n';
}
```

```text
{"minutes":60,"topics":["sports"]}
{"minutes":15,"topics":["sports"]}
```

`read_into` gives the same result as `read<Subscription>(input)`. `merge_into` keeps the current interval because the input omits `minutes`. Both replace the **whole array**: a patch does not append topics or update them by index.

If a read fails, the destination remains valid but its contents are unspecified. For a live subscription, apply the change to a copy and replace the active subscription only after the read succeeds.

## Reset a field or delete a map entry

In a JSON Merge Patch, use `null` to reset a struct field or remove a key from a map. Here the patch resets the retry count, removes the limit on news and changes the limit on sports.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

struct Settings
{
    int retries = 3;
    std::map<std::string, int> limits;
};

int main()
{
    Settings settings{5, {{"news", 10}, {"sports", 8}, {"weather", 2}}};
    const auto patch = R"({
        "retries": null,
        "limits": {"news": null, "sports": 4}
    })";
    yyjson::merge_into(patch, settings);
    std::cout << yyjson::write(settings) << '\n';
}
```

```json
{"retries":3,"limits":{"sports":4,"weather":2}}
```

The default for `retries` is its value in `Settings{}`, not zero. The patch leaves `weather` alone because it merges into the existing map. To reset **all** the limits here, send `{"limits":null}`. An empty object `{"limits":{}}` changes none of them.

These [merge rules](api-functions.md#yyjsonread_into-yyjsonmerge_into) apply to members of a patch. A top-level `null` cannot replace a `Settings` object and throws `yyjson::bad_cast`.

## Reuse a C++ object

Declare the destination outside the loop. Use `read_into` for independent records so that an omitted field cannot carry over from the previous record.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Batch
{
    std::string sensor;
    std::vector<int> readings;
};

int main()
{
    const char* inputs[] = {
        R"({"sensor":"roof","readings":[12,13,14]})",
        R"({"sensor":"hall","readings":[21]})",
        R"({"sensor":"gate"})"
    };
    Batch batch;
    for (auto input : inputs)
    {
        yyjson::read_into(input, batch);
        std::cout << batch.sensor << ": " << batch.readings.size() << '\n';
    }
}
```

```text
roof: 3
hall: 1
gate: 0
```

The reader can [reuse string and vector capacity](performance.md#reuse-the-result-object-and-the-output-string) even when the next record is shorter. Process each batch before the next read, or copy it if you need to keep it. For one record per line, see [Read JSON Lines](files-and-formats.md#read-json-lines).

## Reuse the output string

Pass the same `std::string` as the second argument to `write`. Each call overwrites the previous text and keeps the string's capacity. If you know the expected size in bytes, [reserve more than that size](api-functions.md#output-capacity) once before the loop.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Reading
{
    std::string sensor;
    int value;
};

int main()
{
    const Reading readings[] = {{"greenhouse", 21}, {"roof", 9}};
    std::string output;
    output.reserve(4096);
    for (const auto& reading : readings)
    {
        yyjson::write(reading, output);
        std::cout << output << '\n';
    }
}
```

```text
{"sensor":"greenhouse","value":21}
{"sensor":"roof","value":9}
```

Print or send the text before the next write. The value you write must not refer to `output`, even through a `std::string_view` or a pointer into it. If [this overload of `write`](api-functions.md#yyjsonwrite) throws `yyjson::write_error`, it leaves `output` empty.

## Reuse a DOM allocator

When reading [DOM documents](dom.md) one at a time, keep a `pool_allocator` outside the loop. Call `reserve` with the input text before each read. It grows the pool only when the current buffer is too small.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string_view>

int main()
{
    const std::string_view inputs[] = {
        R"({ "sensor": "roof", "value": 9 })",
        R"([ 21, 22 ])"
    };
    yyjson::pool_allocator pool;
    for (auto input : inputs)
    {
        pool.reserve(input);
        auto doc = yyjson::read(input, pool);
        std::cout << doc.write() << '\n';
    }
}
```

```text
{"sensor":"roof","value":9}
[21,22]
```

`doc` goes out of scope before the next read. If you keep documents alive, they can occupy space in the pool and the next read can throw `yyjson::read_error`. `reserve(input)` sizes an **empty** pool for that read. It does not guarantee room for `doc.write(pool)` too. The example uses `doc.write()` so the output has separate storage.

For a buffer that grows on demand, use [`yyjson::dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) and omit `reserve`. [DOM allocators](api-allocators.md#allocators) are not arguments to `read_into` or `merge_into`.
