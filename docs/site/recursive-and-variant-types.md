# Recursive and variant types

If a field contains another instance of the same struct, decide [where the nesting ends](#copy-a-chain-of-fallbacks). If the field can hold more than one type, look for a [tag in the JSON](#read-a-tag-beside-the-payload). Without a tag, decide [what to do when the same input matches multiple alternatives](#choose-between-untagged-alternatives).

Build each example as a separate C++20 program.

## Copy a recursive configuration without sharing nodes { #copy-a-chain-of-fallbacks }

A service can have a backup, which can have a backup of its own. To try a different backup without changing the original configuration, make the whole chain copyable.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>

struct Service
{
    std::string host;
    std::optional<yyjson::indirect<Service>> fallback;
};

int main()
{
    const auto original = yyjson::read<Service>(
        R"({"host":"east","fallback":{"host":"west"}})");
    auto trial = original;
    trial.fallback.value()->host = "north";
    std::cout << yyjson::write(original) << '\n';
    std::cout << yyjson::write(trial) << '\n';
}
```

```text
{"host":"east","fallback":{"host":"west"}}
{"host":"east","fallback":{"host":"north"}}
```

`Service` cannot contain another `Service` directly. [`yyjson::indirect<Service>`](api-utilities.md#yyjsonindirect) stores the next service on the heap and copies it when you copy the configuration. A `std::unique_ptr` would disable the implicit copy constructor. A `std::shared_ptr` would let both configurations edit the same backup.

The `std::optional` ends the chain. When `fallback` is absent, the reader leaves it empty and the writer omits the key. A bare `indirect<Service>` would default-construct another `Service` at every step, with no way to stop. If the last service must write `"fallback":null`, use `std::variant<std::monostate, yyjson::indirect<Service>>` instead.

By default, reading more than 256 nested services throws `yyjson::bad_cast`. For longer chains, check the [recursion limit](rules-recursive.md#recursive-types). It does not protect writes: keep cycles out of any structure you write.

## Read a tag beside the payload

In `{"type":"deleted","data":{"id":42}}`, `type` and `data` are siblings. Both creation and deletion carry only an `id`, so `data` alone cannot tell them apart. Read the entire object, including the tag. In C++, put `adjacent_tag` on the `data` field.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <variant>

struct Created { int id; };
struct Deleted { int id; };

struct Event
{
    std::variant<Created, Deleted, int> data;
};

template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::field("data",
        yyjson::adjacent_tag("type", {"created", "deleted", "count"})));

int main()
{
    auto event = yyjson::read<Event>(R"({"data":{"id":42},"type":"deleted"})");
    std::cout << std::get<Deleted>(event.data).id << '\n';
    event.data = 3;
    std::cout << yyjson::write(event) << '\n';
}
```

```text
42
{"type":"count","data":3}
```

The tag can come after the payload. List the names in variant order: assigning an `int` selects the third name, `"count"`. There is no separate `type` member to update. The [adjacent tag](rules-tags.md#adjacent-tag) applies only to this field, and the payload can even be a number.

For `{"type":"deleted","id":42}`, the tag is inside the object it identifies. [Put `internal_tag` on the variant type](cpp-type-conversions.md#select-a-variant-by-a-tag) instead. Each named alternative must then [write an object](rules-tags.md#internal-tag), so a bare count would need a field of its own, as in `{"type":"count","value":3}`.

## Choose between untagged alternatives

An account lookup accepts an `id` or a `name`. Older clients sometimes send both, with `0` for an unknown ID. Choose a variant based on how the server should handle an unknown ID and a request with two valid identifiers.

*   Use `std::variant` when conversion to a C++ type is enough. `0` is a valid `int`.
*   Use `yyjson::any_of_variant` to put a constraint on one alternative and take the first successful match. If the ID must be positive, `0` lets the reader try the name.
*   To reject requests where both the ID and the name are valid, use `yyjson::one_of_variant`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <variant>

struct ById { int id; };
struct ByName { std::string name; };

using PositiveId = yyjson::alt<ById, yyjson::property("id", yyjson::minimum(1))>;
using Plain = std::variant<ById, ByName>;
using PreferId = yyjson::any_of_variant<PositiveId, ByName>;
using Unambiguous = yyjson::one_of_variant<PositiveId, ByName>;

int main()
{
    const auto legacy = R"({"id":0,"name":"sam"})";
    const auto both = R"({"id":7,"name":"sam"})";
    const auto require_keys = yyjson::reject_missing_keys;

    std::cout << yyjson::write(yyjson::read<Plain>(legacy, require_keys)) << '\n';
    std::cout << yyjson::write(yyjson::read<PreferId>(legacy, require_keys)) << '\n';
    std::cout << yyjson::write(yyjson::read<PreferId>(both, require_keys)) << '\n';
    try
    {
        (void)yyjson::read<Unambiguous>(both);
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.message() << '\n';
    }
}
```

```text
{"id":0}
{"name":"sam"}
{"id":7}
the value matches more than one alternative
```

The first three lines show why the choice matters: the writer keeps only the selected field. Each struct recognizes one key and ignores the other, so they tie in the [object ranking](rules-variants.md#how-object-keys-affect-selection). The reader tries `ById` first. `Plain` accepts `0`, but the [constraint on `PositiveId`](rules-variants.md#alternatives-with-constraints) makes `PreferId` skip it. `reject_missing_keys` prevents a fallback to an empty `ByName` if a client sends just `{"id":0}`.

`Unambiguous` already requires each struct's key when it [counts matches](rules-variants.md#exactly-one-alternative). It accepts the legacy request by name but rejects two valid lookup values. To reject **any** request containing both keys, even with `"id":0`, pass `yyjson::reject_unknown_keys`: each struct will reject the other key.

Two limits matter when adapting this example:

*   If two alternatives accept exactly the same inputs, as `Created` and `Deleted` do, [tag a `std::variant`](#read-a-tag-beside-the-payload). A `one_of_variant` conversion [fails to compile](rules-variants.md#when-the-compiler-can-rule-out-a-unique-match) when the library can prove that an alternative can never match alone.
*   If your code changes the ID after reading, [validate before writing](validation-and-errors.md#validate-before-writing). An ordinary `yyjson::write` will emit `0` even for `PositiveId`.
