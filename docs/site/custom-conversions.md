# Custom reads and writes

A basic [caster](caster.md) converts one C++ value to another. Use a sink to [accumulate a result from array elements](#total-an-array-without-keeping-its-elements) or a view to [inspect the input before choosing a type](#read-a-host-list-in-two-formats). Use an emitter to [choose which members to write](#write-only-the-failed-checks) during serialization.

## Total an array without keeping its elements

A transfer log lists the byte counts of completed downloads. If you need the individual counts later, read a `std::vector<std::uint64_t>`. For a usage report that only needs the total, specialize `yyjson::array_sink<Usage>` to add each count to `Usage::bytes`.

```cpp
#include "cpp_yyjson.hpp"
#include <cstdint>
#include <iostream>
#include <limits>

struct Usage
{
    std::uint64_t bytes = 0;
};

template <>
struct yyjson::array_sink<Usage>
{
    using value_type = std::uint64_t;

    static void append(Usage& usage, value_type bytes)
    {
        if (bytes > std::numeric_limits<value_type>::max() - usage.bytes)
            throw yyjson::bad_cast("Byte total out of range");
        usage.bytes += bytes;
    }
};

int main()
{
    const auto usage = yyjson::read<Usage>("[1024,512,256]");
    std::cout << usage.bytes << " bytes\n";
}
```

```text
1792 bytes
```

The sink avoids allocating a C++ vector, but it does not stream the JSON. `read<Usage>` parses the **whole input** into a document before it calls `append`. Each element must fit in `value_type`; the check in `append` makes sure the sum fits too. An empty array leaves `bytes` at zero. A sink is read-only: to serialize the total, pass `usage.bytes` to `yyjson::write`.

Update only `usage` in `append`. If the last element fails to convert, the reader cannot undo an earlier update to a shared counter. A DOM fallback does not replay accepted elements, but [separate variant trials or repeated casts](conversions.md#delivery-and-retries) can deliver the same input again. Update the shared counter after the entire read succeeds.

## Read a host list in two formats

Older configuration files list database hosts in an array. Newer files put the array under `"hosts"` alongside other settings. The client only needs the first host. A `json_view` lets it recognize either format without converting the remaining hosts to C++ strings.

This example requires the [bundled backend or external yyjson 0.12.0 or later](api-build.md#backend-versions). With an older backend, [take a DOM value in the caster](rules-casters.md#reading-a-json-value-in-a-caster) instead.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Primary
{
    std::string host;
};

template <>
struct yyjson::caster<Primary>
{
    static Primary from_json(yyjson::json_view input)
    {
        auto hosts = input.as_array();
        if (!hosts)
        {
            const auto config = input.cast<yyjson::json_object_view>();
            if (!config.contains("hosts"))
                throw yyjson::bad_cast("Missing hosts");
            hosts = config["hosts"].cast<yyjson::json_array_view>();
        }
        if (hosts->empty()) throw yyjson::bad_cast("Empty host list");
        return {(*hosts)[0].cast<std::string>()};
    }
};

int main()
{
    const auto old = R"(["db1","db2"])";
    const auto current = R"({"hosts":["db3","db4"],"port":5432})";
    std::cout << yyjson::read<Primary>(old).host << '\n';
    std::cout << yyjson::read<Primary>(current).host << '\n';
}
```

```text
db1
db3
```

Use `as_array()` or `as_object()` when another format is possible. A different JSON kind gives `std::nullopt`. Once the format is known, require the right kind with `cast`: for `{"hosts":false}`, the array cast throws `yyjson::bad_cast` at `/hosts`. The `contains` and `empty` checks avoid `std::out_of_range` from `operator[]`.

The [views and their borrowed strings](api-casters.md#yyjsonjson_view) expire when `from_json` returns. `cast<std::string>()` gives `Primary` its own copy. If every host must be a string, [read the whole list](cpp-type-conversions.md#read-and-write-nested-structs) instead: this caster checks only the first host.

## Write only the failed checks

A health endpoint returns `{"ok":true}` when all checks pass. On failure, it also lists the names of the failed checks. An emitter lets you filter the names as you write, without building a second vector. With the [direct writer](api-build.md#backend-versions), the names go straight into the output string.

```cpp
#include "cpp_yyjson.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

struct Check
{
    std::string name;
    bool passed;
};

struct Report
{
    std::vector<Check> checks;
};

template <>
struct yyjson::caster<Report>
{
    static void to_json(yyjson::object_emitter& out, const Report& report)
    {
        const bool ok = std::ranges::all_of(report.checks, &Check::passed);
        out.emplace("ok", ok);
        if (ok) return;

        out.emplace_array("failed", [&](yyjson::array_emitter& failed) {
            for (const auto& check : report.checks)
                if (!check.passed) failed.emplace_back(check.name);
        });
    }
};

int main()
{
    Report report{{{"disk", true}, {"dns", false}}};
    std::cout << yyjson::write(report) << '\n';
    report.checks[1].passed = true;
    std::cout << yyjson::write(report) << '\n';
}
```

```text
{"ok":false,"failed":["dns"]}
{"ok":true}
```

Decide whether to include `"failed"` **before** calling `emplace_array`. Once you call it, the writer emits `"failed":[]` even if the callback adds no elements. An emitter cannot remove a member or replace it by writing the same key again. Inside the callback, use only `failed`. If you [use the outer emitter `out`](rules-casters.md#writing-members-with-an-emitter), the direct writer throws `std::logic_error`. With external yyjson before 0.12.0, `write` builds a DOM and does not detect that mistake.

If the list is already a field and you only need to omit it when absent, use `std::optional` on a plain struct. For a type with its own notion of absence, [define `should_omit`](rules-casters.md#omitting-a-field-with-no-value) on the field's caster.
