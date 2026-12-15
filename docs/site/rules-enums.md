# Enumerations

An enumeration converts to the JSON string of the name of its enumerator by default. Its [format](#formats-and-renamed-enumerators) can choose integers instead, and rename enumerators.

## Enumerator names

An enumeration converts to the JSON string of the name of its enumerator, and from it. The names are found by [field-reflection](https://github.com/yosh-matsuda/field-reflection), with no macro or registration:

```cpp
using namespace yyjson;

enum class Level { debug, info, warning };

struct Logger
{
    std::string name;
    Level level = Level::info;
};

auto logger = read<Logger>(R"({"name":"app","level":"warning"})");
// -> Logger{"app", Level::warning}
auto json = write(logger);
// -> {"name":"app","level":"warning"}
```

*   A JSON string that is not the name of an enumerator throws `yyjson::bad_cast`, and so does a JSON number. The names are case-sensitive. When two enumerators have the same value, the one declared first gives the name, and the name of the other is not read.
*   A value that is not the value of an enumerator, such as a combination of flags, has no name, and writing it throws `yyjson::write_error` with a message that tells the type and the value. `yyjson::validate` throws the same exception. Give such an enumeration [another format](#formats-and-renamed-enumerators).
*   With C++20, field-reflection finds the enumerators only in the range [-128, 128], and the others have no name either. C++26 static reflection finds all of them. To widen the range for an enumeration, at the cost of compile time, specialize `field_reflection::enum_range`:

    ```cpp
    template <>
    struct field_reflection::enum_range<Level>
    {
        static constexpr int min = 0;
        static constexpr int max = 1000;
    };
    ```

*   A map or a range of pairs whose keys are enumerations, such as `std::map<Level, int>`, is a JSON object whose keys are the names: `{"debug":1,"info":2}`.
*   A `std::variant` with an enumeration takes a JSON string as the enumeration, so `std::variant<Level, int>` reads `5` as `int`.
*   An enumeration with a user-defined caster is converted by the caster, which takes precedence over the format and the names. A map with such keys is an array of `[key, value]` pairs, as a map with integer keys is.
*   `std::byte` has no enumerators and converts to and from the integers 0 to 255, as an enumeration of [`yyjson::enum_format::integer`](#formats-and-renamed-enumerators).

## Formats and renamed enumerators

The [annotations](rules-fields.md#annotations) of an enumeration take two settings:

*   A `yyjson::enum_format`, which chooses between the names and the integers of the underlying type.
*   `yyjson::enumerator("name", yyjson::rename("json-name"))`, which gives an enumerator another JSON name.


```cpp
enum class Permission : unsigned { read = 1, write = 2, execute = 4 };
template <>
inline constexpr auto yyjson::annotations<Permission> = yyjson::annotate(yyjson::enum_format::integer);

enum class Status { todo, in_progress, done };
template <>
inline constexpr auto yyjson::annotations<Status> =
    yyjson::annotate(yyjson::enumerator("in_progress", yyjson::rename("in-progress")));

auto json = yyjson::write(std::tuple{Permission{5}, Status::in_progress});
// -> [5,"in-progress"]
```

| `yyjson::enum_format` | Written as | Read from | Key of a map |
| --- | --- | --- | --- |
| `name` (default) | the name; a value without one throws | the names | the name |
| `integer` | the integer of the underlying type | a JSON number | the integer in a string, such as `"-1"` |
| `name_or_integer` | the name, or the integer for a value without one | the names and JSON numbers | the name, or the integer in a string |

*   A JSON number is read under the rules of the underlying integer type: `2.0` is read as `2`, while `2.5` and a number out of its range throw `yyjson::bad_cast`. An integer key is read back only in the form it is written, without a sign `+` or leading zeros.
*   `name_or_integer` is the format for flags and for enumerations with values that the C++20 backend does not find. A `std::variant` takes a JSON number as an enumeration of `integer` or `name_or_integer`, and a JSON string as one of `name` or `name_or_integer`.
*   A renamed enumerator is read and written by its new name only. The name declared in C++ is not read.
*   With C++26 annotations, `[[=yyjson::enum_format::integer]]` on the enumeration and `[[=yyjson::rename("json-name")]]` on an enumerator give the same settings; see [C++26 annotations](rules-fields.md#c26-annotations).
*   The following fail to compile with a `static_assert`:
    *   a `yyjson::enumerator` that names no enumerator, such as an alias or, with C++20, an enumerator outside `field_reflection::enum_range`;
    *   a setting of `yyjson::enumerator` other than `yyjson::rename`;
    *   an enumerator renamed twice, or two enumerators that end up with the same name;
    *   an empty name;
    *   two formats;
    *   a renamed enumerator in an enumeration of `integer`;
    *   with `name_or_integer`, a name made of digits with an optional leading minus sign, such as `"5"` or `"-1"`. A map key could not distinguish such a name from an integer.
