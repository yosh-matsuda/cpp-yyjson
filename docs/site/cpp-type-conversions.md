# Type conversions between C++ and JSON { #c-type-conversions }

The same point can be a JSON object, `{"x":2,"y":3}`, or an array, `[2,3]`. First check which JSON format you need. Then choose a conversion based on whether that format applies to every `Point` or only to one field. Build each example separately because the definitions of `Point` differ.

## Choose a conversion

If an annotation describes the format, you do not need to write conversion functions.

| I need… | Use |
| --- | --- |
| `{"x":2,"y":3}` for a plain `Point` | [The default conversion](#read-and-write-nested-structs) |
| `[2,3]` in field declaration order | [The `as_array` annotation](#represent-a-struct-as-an-array-or-a-string) |
| `[2,3]` for a class with private coordinates | [A caster for the type](#convert-a-class-with-private-members) |
| `[2,3]` for one field and objects elsewhere | [The `with_caster` wrapper](#customize-just-one-field) |

If only the JSON key differs, [rename the field](field-names-and-defaults.md#rename-a-json-key). For a first look at `from_json` and `to_json`, see [Write your first caster](caster.md).

## Read and write nested structs

An array of objects maps to a `std::vector` of structs. The same rules apply inside a struct as at the root.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Point
{
    int x;
    int y;
};

struct Route
{
    std::vector<Point> stops;
};

int main()
{
    auto route = yyjson::read<Route>(R"({"stops":[{"x":2,"y":3}]})");
    route.stops.push_back({4, 5});
    std::cout << yyjson::write(route) << '\n';
}
```

```json
{"stops":[{"x":2,"y":3},{"x":4,"y":5}]}
```

For a top-level array, use `yyjson::read<std::vector<Point>>` without `Route`. To use `[2,3]` instead of `{"x":2,"y":3}` for each stop, [change the representation of `Point`](#represent-a-struct-as-an-array-or-a-string).

A tree can use `std::vector<Node>` for the children of a `Node`. If each node has at most one child, see how to [copy a chain of fallbacks](recursive-and-variant-types.md#copy-a-chain-of-fallbacks) with `yyjson::indirect`.

## Map enums to names or integers

An enum uses its C++ names by default. Rename an individual enumerator to match a string such as `"in-progress"`. Use `enum_format::integer` when the entire enum uses numeric codes.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

enum class State { queued, in_progress };
enum class Priority { low = 1, high = 2 };

template <>
inline constexpr auto yyjson::annotations<State> =
    yyjson::annotate(yyjson::enumerator(
        "in_progress", yyjson::rename("in-progress")));

template <>
inline constexpr auto yyjson::annotations<Priority> =
    yyjson::annotate(yyjson::enum_format::integer);

struct Job
{
    State state;
    Priority priority;
};

int main()
{
    auto job = yyjson::read<Job>(
        R"({"state":"in-progress","priority":2})");
    std::cout << yyjson::write(job) << '\n';
    job.state = State::queued;
    job.priority = Priority::low;
    std::cout << yyjson::write(job) << '\n';
}
```

```text
{"state":"in-progress","priority":2}
{"state":"queued","priority":1}
```

The new spelling replaces `"in_progress"` on both read and write. Integer format checks the range of the underlying integer type, not whether a named enumerator exists for the number.

## Select a variant by a tag

Both events below have just an `id`. Use `internal_tag` to choose the alternative from the `"type"` key instead of trying to distinguish the events by their fields.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <variant>

struct Created { int id; };
struct Deleted { int id; };
using Event = std::variant<Created, Deleted>;

template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::internal_tag("type", {"created", "deleted"}));

int main()
{
    auto event = yyjson::read<Event>(R"({"type":"deleted","id":42})");
    std::cout << std::get<Deleted>(event).id << '\n';
    std::cout << yyjson::write(event) << '\n';
}
```

```text
42
{"type":"deleted","id":42}
```

List the tag names in the same order as the alternatives in `std::variant`. The library writes the tag for you. For `{"type":"deleted","data":{"id":42}}`, [put `adjacent_tag` on the `data` field](recursive-and-variant-types.md#read-a-tag-beside-the-payload) instead. See the [tag rules](rules-tags.md#tagged-variants) for missing tags and `null`.

Without a tag, the `id` alone cannot tell these events apart. If the alternatives have different fields or constraints, [choose how to handle an ambiguous match](recursive-and-variant-types.md#choose-between-untagged-alternatives).

## Represent a struct as an array or a string

Use `as_array` when the array elements follow the declaration order of the fields. Use `transparent` when a wrapper with one field should have the same JSON representation as that field. Here `Label` becomes a JSON string because its field is a `std::string`.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Point
{
    int x;
    int y;
};

struct Label
{
    std::string text;
};

template <>
inline constexpr auto yyjson::annotations<Point> =
    yyjson::annotate(yyjson::as_array);

template <>
inline constexpr auto yyjson::annotations<Label> =
    yyjson::annotate(yyjson::transparent);

struct Marker
{
    Label label;
    Point at;
};

int main()
{
    auto marker = yyjson::read<Marker>(R"({"label":"A","at":[2,3]})");
    std::cout << marker.label.text << ": " << marker.at.x << '\n';
    std::cout << yyjson::write(marker) << '\n';
}
```

```text
A: 2
{"label":"A","at":[2,3]}
```

The declaration order determines the coordinates: `x` comes first. Reordering the fields changes the format. If only one `Point` field needs this representation, [customize that field](#customize-just-one-field) instead.

## Collect trailing array elements

A sensor sends its name followed by any number of readings: `["cpu",12,17]`. With `as_array` alone, a vector member would occupy one position and expect a nested array. Mark the final field with `extra_items` to read and write the flat form.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Series
{
    std::string sensor;
    std::vector<int> readings;
};

template <>
inline constexpr auto yyjson::annotations<Series> = yyjson::annotate(
    yyjson::as_array, yyjson::field("sensor", yyjson::required),
    yyjson::field("readings", yyjson::extra_items));

int main()
{
    auto series = yyjson::read<Series>(R"(["cpu",12,17])");
    series.readings.push_back(21);
    std::cout << yyjson::write(series) << '\n';
}
```

```json
["cpu",12,17,21]
```

`required` rejects `[]`, but `["cpu"]` is valid and gives you an empty vector. A fixed record with `as_array` alone ignores surplus elements, even with `strict`. If unexpected elements indicate a version mismatch, use [`items(false)` instead of `extra_items`](rules-fields.md#ignoring-rejecting-or-collecting-extra-elements).

## Register a class with a constructor

A user-declared constructor prevents aggregate reflection. If the class is default-constructible and its fields are public, `VISITABLE_STRUCT` can register just the fields you need. You do not have to write a caster.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Job
{
    int id = 0;
    bool queued = false;

    Job() = default;
    explicit Job(int number) : id(number) {}
};

VISITABLE_STRUCT(Job, (id, "jobId"));

int main()
{
    auto job = yyjson::read<Job>(R"({"jobId":42})");
    job.queued = true;
    std::cout << yyjson::write(job) << '\n';
}
```

```json
{"jobId":42}
```

The reader starts with `Job()` and fills `id`; it does not call `Job(int)`. `queued` is local state. Put the [registration](rules-structs.md#visitable_struct) at global scope before using the conversion. If construction must enforce an invariant, call the constructor from a caster instead.

## Convert a class with private members

If `Point` exposes a constructor and accessors instead of public fields, translate through a type the library already handles. `std::array<int, 2>` gives you exactly two coordinates without writing an array parser.

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>

class Point
{
public:
    Point(int x, int y) : x_(x), y_(y) {}
    int x() const { return x_; }
    int y() const { return y_; }

private:
    int x_;
    int y_;
};

template <>
struct yyjson::caster<Point>
{
    static Point from_json(const std::array<int, 2>& pair)
    {
        return Point(pair[0], pair[1]);
    }

    static std::array<int, 2> to_json(const Point& point)
    {
        return {point.x(), point.y()};
    }
};

int main()
{
    auto point = yyjson::read<Point>("[2,3]");
    std::cout << point.x() << ',' << point.y() << '\n';
    std::cout << yyjson::write(point) << '\n';
}
```

```text
2,3
[2,3]
```

The library converts the input to the parameter type before calling `from_json`. For example, `[2]` throws `yyjson::bad_cast` before the constructor runs. To represent a private class as an object, use a plain struct with the desired JSON fields in place of the array.

## Convert a time point to seconds

Choose the unit explicitly. This caster represents `std::chrono::sys_seconds` as an integer number of seconds since the Unix epoch, not milliseconds or a date string.

```cpp
#include "cpp_yyjson.hpp"
#include <chrono>
#include <cstdint>
#include <iostream>

template <>
struct yyjson::caster<std::chrono::sys_seconds>
{
    static std::chrono::sys_seconds from_json(std::int64_t seconds)
    {
        return std::chrono::sys_seconds{std::chrono::seconds{seconds}};
    }

    static std::int64_t to_json(std::chrono::sys_seconds time)
    {
        return time.time_since_epoch().count();
    }
};

int main()
{
    auto time = yyjson::read<std::chrono::sys_seconds>("1700000000");
    time += std::chrono::seconds{30};
    std::cout << yyjson::write(time) << '\n';
}
```

```json
1700000030
```

The specialization applies to `sys_seconds` wherever it appears, including fields and container elements. If two fields use different units, [give one of them its own caster](#customize-just-one-field).

## Customize just one field

Suppose a segment uses an object for `start` but an array for `end`. Keep `start` as a `Point` and change the C++ type of `end` to `yyjson::with_caster<Point, Coordinates>`. Only the wrapped field uses `Coordinates`.

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>

struct Point
{
    int x;
    int y;
};

struct Coordinates
{
    static Point from_json(const std::array<int, 2>& pair)
    {
        return {pair[0], pair[1]};
    }

    static std::array<int, 2> to_json(const Point& point)
    {
        return {point.x, point.y};
    }
};

struct Segment
{
    Point start;
    yyjson::with_caster<Point, Coordinates> end;
};

int main()
{
    const auto input = R"({"start":{"x":0,"y":1},"end":[2,3]})";
    auto segment = yyjson::read<Segment>(input);
    segment.end->y = 4;
    std::cout << yyjson::write(segment) << '\n';
}
```

```json
{"start":{"x":0,"y":1},"end":[2,4]}
```

Use `segment.end->y` to access a member or `Point& endpoint = *segment.end;` to work with the whole point by reference. `Coordinates` is an ordinary class, not a specialization of `yyjson::caster<Point>`. To give every `Point` the same representation, [define the conversion on the type](#choose-a-conversion) rather than on a single field.
