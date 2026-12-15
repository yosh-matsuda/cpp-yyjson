# Constraints

An `int` can hold `-1`, but `User::age` should not. Put the allowed range on the field so that every read enforces it. Here `name` must contain 1–32 Unicode code points, `age` must be between 0 and 150, and `tags` can contain at most eight entries. These constraints apply when a value is present; they do not [require the key](rules-fields.md#default-values-and-required-keys).

Use `yyjson::field` with the C++ member name or [`yyjson::property`](api-annotations.md#yyjsonproperty) with the JSON key. With C++26, you can also [annotate the member directly](rules-fields.md#c26-annotations). A violation throws `yyjson::bad_cast` with the [path and position](rules-errors.md#conversion-errors) of the offending value:

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct User
{
    std::string name;
    int age = 0;
    std::vector<std::string> tags;
};
template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::min_length(1), yyjson::max_length(32)),
                     yyjson::field("age", yyjson::minimum(0), yyjson::maximum(150)),
                     yyjson::field("tags", yyjson::max_items(8)));

int main()
{
    auto user = yyjson::read<User>(R"({"name":"Ann","age":30})");  // -> User{"Ann", 30, {}}
    try
    {
        user = yyjson::read<User>(R"({"name":"Ann","age":-1})");
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cerr << e.what() << '\n';  // the number is less than the minimum 0 at /age (line 1, column 21, pos 20); reading the key "age" of User
    }
}
```

## Constraints on a single value

Most settings correspond to [JSON Schema 2020-12](https://json-schema.org/draft/2020-12) keywords. See [JSON Schema keywords](rules-keywords.md#json-schema-keywords) for differences. The last column gives the diagnostic text. `what()` adds context such as `reading the key "k" of T`.

| Constraint | Applies to | Rejects values | Message |
| --- | --- | --- | --- |
| `yyjson::const_(v)` | a string, a number, a `bool` or an enumeration written by name; any type with `yyjson::json_text` | not equal to `v` | `the value is not equal to the constant v` |
| `yyjson::enum_(v...)` | as `yyjson::const_` | equal to none of `v...` | `the value is not one of v...` |
| `yyjson::minimum(m)` | a number | less than `m` | `the number is less than the minimum m` |
| `yyjson::maximum(m)` | a number | greater than `m` | `the number is greater than the maximum m` |
| `yyjson::exclusive_minimum(m)` | a number | `m` or less | `the number is not greater than the exclusive minimum m` |
| `yyjson::exclusive_maximum(m)` | a number | `m` or greater | `the number is not less than the exclusive maximum m` |
| `yyjson::multiple_of(m)` | a number | not an integer multiple of `m` | `the number is not a multiple of m` |
| `yyjson::min_length(n)` | a string | of fewer than `n` code points | `the string is shorter than the minimum length n` |
| `yyjson::max_length(n)` | a string | of more than `n` code points | `the string is longer than the maximum length n` |
| `yyjson::pattern("regex")` | a string; needs a [pattern matcher](rules-formats.md#pattern-matcher) | in which the regular expression matches nowhere | `the string does not match the pattern "regex"`. With more than one pattern: `the string does not match all of the patterns "a", "b"` |
| `yyjson::format_assertion("name")` | a string | that does not have the [format](rules-formats.md#formats) `name` | `the string does not have the format "name"` |
| `yyjson::format("name")` | a string | none: this is metadata | No error. Use `format_assertion` to enforce the format. |
| `yyjson::min_items(n)` | an array, including a range, tuple or [map written as pairs](conversions.md#conversions-that-may-surprise) | with fewer than `n` elements | `the array has fewer items than the minimum n` |
| `yyjson::max_items(n)` | as `yyjson::min_items` | with more than `n` elements | `the array has more items than the maximum n` |
| `yyjson::min_properties(n)` | a map or a range of pairs written as an object | with fewer than `n` members | `the object has fewer properties than the minimum n` |
| `yyjson::max_properties(n)` | a map or a range of pairs written as an object | with more than `n` members | `the object has more properties than the maximum n` |
| `yyjson::satisfies<f>` | any | for which `f(value)` returns `false` | `the value does not satisfy the predicate` |

### Constants, allowed values and formats

`Order` accepts only version `2` and one of three units. The two string annotations serve different purposes: `format_assertion("date-time")` rejects a date without a time, while `format("email")` describes the intended format without rejecting input.

```cpp
struct Order
{
    int version = 2;
    std::string unit;
    std::string created;
    std::string contact;
};
template <>
inline constexpr auto yyjson::annotations<Order> =
    yyjson::annotate(yyjson::field("version", yyjson::const_(2)),
                     yyjson::field("unit", yyjson::enum_("mm", "cm", "m")),
                     yyjson::field("created", yyjson::format_assertion("date-time")),
                     yyjson::field("contact", yyjson::format("email")));

yyjson::read<Order>(R"({"version":3})");
// throws: the value is not equal to the constant 2 at /version (line 1, column 12, pos 11); reading the key "version" of Order
yyjson::read<Order>(R"({"unit":"km"})");
// throws: the value is not one of "mm", "cm", "m" at /unit (line 1, column 9, pos 8); reading the key "unit" of Order
yyjson::read<Order>(R"({"created":"2024-05-01"})");
// throws: the string does not have the format "date-time" at /created (line 1, column 12, pos 11); reading the key "created" of Order
yyjson::read<Order>(R"({"contact":"not an address"})");
// -> Order{2, "", "", "not an address"}: yyjson::format does not check the value
```

### Reuse a constraint across fields { #reusing-a-constraint-across-fields }

If every `UserId` must be positive, put `yyjson::minimum(1)` on the single field of a [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) wrapper. The constraint follows `UserId` into fields, array elements, map values and the document root. The diagnostic describes the JSON value (`the number is less than the minimum 1`) and names the wrapper in the note (`reading UserId`).

## Constraints of elements

Distinguish a limit on the container from a limit on its contents. In `Survey`, `max_items(10)` limits the number of scores, while `items(...)` requires **each score** to be between 0 and 100. Use `additional_properties(...)` for each value of a JSON object. These settings correspond to `items` and `additionalProperties` in JSON Schema.

Nest settings to follow the JSON structure. In `groups`, the outer `items` requires each group to be nonempty; the inner `items` limits each string to 32 code points.

```cpp
struct Survey
{
    std::vector<int> scores;
    std::map<std::string, int> limits;
    std::vector<std::vector<std::string>> groups;
};
template <>
inline constexpr auto yyjson::annotations<Survey> = yyjson::annotate(
    yyjson::field("scores", yyjson::max_items(10), yyjson::items(yyjson::minimum(0), yyjson::maximum(100))),
    yyjson::field("limits", yyjson::additional_properties(yyjson::maximum(1000))),
    yyjson::field("groups", yyjson::items(yyjson::min_items(1), yyjson::items(yyjson::max_length(32)))));

yyjson::read<Survey>(R"({"scores":[90,101]})");
// throws: the number is greater than the maximum 100 at /scores/1 (line 1, column 15, pos 14); reading an element of the value at the key "scores" of Survey
yyjson::read<Survey>(R"({"groups":[["a"],["b",""],[]]})");
// throws: the array has fewer items than the minimum 1 at /groups/2 (line 1, column 27, pos 26); reading an element of the value at the key "groups" of Survey
```

The path identifies the failing element, such as `/groups/2` for the empty group or `/limits/b` for the value of key `b`. At any nesting depth, `what()` ends with a note such as `reading an element of the value at the key "k" of T`.

### Choose array or object constraints { #choosing-array-or-object-constraints }

Choose keywords by the JSON shape the writer produces. Using the wrong family is a compile error. A [user-defined caster](#values-that-a-caster-reads) can support additional kinds on input.

| C++ field | JSON representation | What the constraints see |
| --- | --- | --- |
| A vector of numbers, a set, a `std::array` of numbers or a tuple of numbers | Array | `yyjson::items` applies to each element. |
| A [map written as pairs](conversions.md#conversions-that-may-surprise), such as `std::map<int, int>` | Array of `[key, value]` pairs | `yyjson::min_items` counts pairs. `yyjson::items` treats each pair as a two-element array. `yyjson::prefix_items` is not allowed on the map. |
| A map written as an object, such as `std::map<std::string, int>` | Object only | Use object keywords. `yyjson::additional_properties(s...)` constrains values; `yyjson::additional_properties(false)` is invalid on a map. |
| A sequence such as `std::vector<std::pair<std::string, int>>` | Object on output; object or array of pairs on input | Use object keywords even for array input. `yyjson::min_properties` counts pairs. |

For a sequence of pairs, `yyjson::property_names` and `yyjson::additional_properties` errors point to the failing member when the input is an object. With array input they point to the field and report `the object has a key that does not satisfy propertyNames` or `the object has a value that does not satisfy additionalProperties`.

On objects, including structs and object-valued variant alternatives, `yyjson::additional_properties(s...)` checks members not explicitly named by `yyjson::property` at the same position. Declaring a C++ field does not exempt its key. Variant tags also count as members.

For an element of type `std::optional<U>`, a smart pointer or `std::variant<std::monostate, U>`, constraints apply to the contained value. An empty element represents `null`. A numeric maximum accepts it, but `yyjson::not_(yyjson::maximum(3))` rejects it. `yyjson::const_` and `yyjson::enum_` reject it unless they list `nullptr`.

### Range replacement and map merging

`merge_into` replaces a range and validates the new elements. For maps, the destination type determines whether the reader merges or replaces:

*   **Map field:** An object patch updates the existing map, including a map held by `std::optional`, `yyjson::nullable` or `yyjson::indirect`. Nested maps follow the same rule recursively. A new key starts with an [absent value](rules-checks.md#new-and-replaced-values-in-a-patch). A `null` removes the key, even if an earlier patch entry supplied a value for it.
*   **Pointer to a map:** The patch supplies a replacement map. Constraints apply to the entire replacement.

`yyjson::min_properties` and `yyjson::max_properties` count the resulting map, including retained entries. For a constraint on an individual value, such as `yyjson::min_items` on a set, count the patch's JSON for a new value and the stored C++ value for a retained entry. For a struct, count its [merged object](rules-checks.md#which-values-a-merge-checks); for a new key, only the patch contributes members.

Key and value constraints such as `yyjson::property_names` apply to the resulting map. Outside a combinator the reader need only check non-null patch entries, since retained entries already met the same constraints. A combinator such as `yyjson::not_` can depend on the map as a whole, so the reader checks the entire map in that case.

### Uniqueness, positions, match counts and key names

`Job` illustrates four checks that a single element cannot express on its own. Tags must be unique, the two endpoints have different bounds, one or two steps must reach 10, and environment variable names must match a pattern. The JSON Schema equivalents are `uniqueItems`, `prefixItems`, `contains` with `minContains` and `maxContains`, and `propertyNames`.

| Setting | The field | Rejects a value | Message | Path |
| --- | --- | --- | --- | --- |
| `yyjson::unique_items` | a range whose elements can be equal, such as `std::vector` | with an element that is equal to an earlier one as a JSON value | `the item is equal to an earlier item` | the later element |
| `yyjson::prefix_items(p...)` | a tuple, or a range that keeps the order of the JSON array | whose element `i` does not satisfy the settings `p` at the position `i` | the text of the constraint | the element |
| `yyjson::contains(s...)`, `yyjson::min_contains(n)`, `yyjson::max_contains(m)` | a range written as a JSON array | with fewer than `n`, or more than `m`, elements that satisfy `s` | `the array has no item that satisfies contains`, `the array has fewer than n items that satisfy contains` or `the array has more than m items that satisfy contains` | the field |
| `yyjson::property_names(s...)` | a map written as a JSON object. For a struct, see [JSON key names](validation.md#the-names-of-the-members-of-a-struct) | with a key that does not satisfy `s` | the text of the constraint, with the subject `the key` | the member of the key |

```cpp
struct Job
{
    std::vector<std::string> tags;
    std::tuple<int, int> range;
    std::vector<int> steps;
    std::map<std::string, std::string> env;
};
template <>
inline constexpr auto yyjson::annotations<Job> = yyjson::annotate(
    yyjson::field("tags", yyjson::unique_items),
    yyjson::field("range", yyjson::prefix_items(yyjson::minimum(0), {yyjson::minimum(0), yyjson::maximum(100)})),
    yyjson::field("steps", yyjson::contains(yyjson::minimum(10)), yyjson::max_contains(2)),
    yyjson::field("env", yyjson::property_names(yyjson::pattern("^[A-Z_]+$"))));

yyjson::read<Job>(R"({"tags":["a","b","a"]})");
// throws: the item is equal to an earlier item at /tags/2 (line 1, column 18, pos 17); reading an element of the value at the key "tags" of Job
yyjson::read<Job>(R"({"range":[0,101]})");
// throws: the number is greater than the maximum 100 at /range/1 (line 1, column 13, pos 12); reading an element of the value at the key "range" of Job
yyjson::read<Job>(R"({"steps":[10,20,30]})");
// throws: the array has more than 2 items that satisfy contains at /steps (line 1, column 10, pos 9); reading the key "steps" of Job
yyjson::read<Job>(R"({"env":{"PATH":"/bin","home":"/root"}})");
// throws: the key does not match the pattern "^[A-Z_]+$" at /env/home (line 1, column 30, pos 29); reading a key of the value at the key "env" of Job
```

### Duplicate detection { #what-counts-as-a-duplicate }

`yyjson::unique_items` compares JSON values. The source depends on the operation: input elements on read, output elements during [pre-write validation](rules-checks.md#checking-a-value-before-writing), and elements of the [merged object](rules-checks.md#which-values-a-merge-checks) for `merge_into`.

*   **Numbers:** `1` equals `1.0`, `0.0` equals `-0.0`, and NaN equals nothing. Comparison precedes conversion to `float` or `double`. A `std::vector<double>` therefore accepts `[9007199254740993,9007199254740992]` even though both integers round to the same `double`.
*   **Objects:** Member order does not matter. Even a member ignored during conversion to a struct can distinguish two objects.
*   **Arrays:** Order and duplicates matter. A set therefore compares by its original input array. A map read from pairs compares by its array of pairs, which is distinct from an object.
*   **Different C++ types:** Elements are equal if their JSON values are equal. Even a destination that discards duplicates can receive duplicate input. For example, a set normally accepts `[1,1]`, but `yyjson::unique_items` rejects it. The same rule applies to maps read from pairs.

On output, two numbers also count as equal if the writer emits the same number for both. For example, the shortest representation of the `double` `1000000000000000128.0` and the decimal representation of the `std::int64_t` `1000000000000000100` both give `1000000000000000100`. Validation rejects the pair in an array of `yyjson::value` or an `as_array` struct. Equal values remain equal even with different spellings. If a `WriteFlag` changes the precision, the [second pass](rules-checks.md#when-validation-reads-the-output-back) reads the actual output.

### Positional settings and match counts

*   `yyjson::prefix_items` takes one braced list of settings for each position. Give `{}` for a position without settings, or give a single setting without braces, as in `yyjson::prefix_items({yyjson::minimum(0)}, {}, yyjson::max_length(8))`. An array that a range reads can have fewer elements than positions, as in JSON Schema. A tuple reads only an array of as many elements as it has. With `yyjson::items` on the same field, `yyjson::items` constrains only the elements after the positions.
*   Without `yyjson::min_contains`, at least one element must satisfy the constraints in `yyjson::contains`. With `yyjson::min_contains(0)`, no element needs to match. The library checks an empty element, such as `null` in a `std::vector<std::optional<int>>`, as `null`. A keyword for another JSON kind accepts it, but `yyjson::const_`, `yyjson::enum_` and combinators can reject it.
*   `yyjson::property_names` takes the constraints of a string. It checks a key of an enumeration as the name of the enumerator. A key that the JSON does not give at a member fails at the map: a key of a range of pairs that is read from an array of pairs. The message is then `the object has a key that does not satisfy propertyNames`.
*   `yyjson::format` in `yyjson::items` and the other settings of elements is an annotation too. It checks nothing.

## Values of several JSON kinds

For `std::variant<std::monostate, int, std::string>`, an integer minimum and a string length limit can coexist. Each keyword tests only its own JSON kind. Neither restricts `null`. The same principle applies to `yyjson::value`, which can hold any JSON kind:

*   The bounds and `yyjson::multiple_of` check a number.
*   The lengths, `yyjson::pattern` and `yyjson::format_assertion` check a string.
*   The constraints of arrays check an array, and `yyjson::min_properties`, `yyjson::max_properties`, `yyjson::additional_properties` and `yyjson::property_names` check an object.
*   `yyjson::const_` and `yyjson::enum_` compare a value only with the listed values of its own kind. `nullptr` is `null`. Numbers compare exactly, by their mathematical values.

```cpp
struct Sized
{
    std::variant<std::monostate, int, std::string> size;
    yyjson::value tag;
};
template <>
inline constexpr auto yyjson::annotations<Sized> =
    yyjson::annotate(yyjson::field("size", yyjson::minimum(0), yyjson::max_length(2)),
                     yyjson::field("tag", yyjson::enum_(1, "x", nullptr)));

yyjson::read<Sized>(R"({"size":-1})");
// throws: the number is less than the minimum 0 at /size (line 1, column 9, pos 8); reading the key "size" of Sized
yyjson::read<Sized>(R"({"size":"abc"})");
// throws: the string is longer than the maximum length 2 at /size (line 1, column 9, pos 8); reading the key "size" of Sized
yyjson::read<Sized>(R"({"size":"ab","tag":1.0})");  // -> accepted: 1.0 is equal to 1
yyjson::read<Sized>(R"({"tag":[]})");
// throws: the value is not one of 1, "x", null at /tag (line 1, column 8, pos 7); reading the key "tag" of Sized
```

*   `yyjson::const_` and `yyjson::enum_` take an alternative that is an enumeration written by name as a string. They compare the name of its enumerator. The lengths, `yyjson::pattern` and `yyjson::format_assertion` check that name too. On an enumeration written as an integer, and on a variant without an alternative written as a string, they are a compile error. On a variant, they check only a value that is written as a string.
*   An alternative that is a struct with [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) is an array.
*   A constraint that no alternative of a variant takes, such as `yyjson::minimum` on a `std::variant<bool, std::string>`, is a compile error.

### Numbers stored as raw text

`ReadFlag::NumberAsRaw` and `ReadFlag::BignumAsRaw` preserve number text in the DOM. The DOM's `operator==` compares that text, but bounds, `yyjson::multiple_of`, `yyjson::const_`, `yyjson::enum_` and `yyjson::unique_items` interpret it as a number, as if the flag were absent. Integers that fit in 64 bits compare exactly. Other numbers compare as `double`, with overflow treated as infinity.

For example, `yyjson::const_(1)` accepts both raw `1` and raw `1.0`, even inside an object or array compared with a JSON literal. `yyjson::unique_items` rejects raw `[1,1.0]` for the same reason.

## Values that a caster reads

The `Tags` caster accepts either one string or an array of strings. Both `"cpp20"` and `["cpp20"]` produce a vector with one entry, but only the first input violates `max_length(4)`. The constraint sees the JSON supplied to the [caster](rules-casters.md#user-defined-casters), before the two forms become indistinguishable.

The parameter of `from_json` and the return type of `to_json` determine which JSON kinds you can constrain on a field, an element or a subschema. Overloaded or templated `from_json` functions and a `yyjson::json_view` parameter allow constraints for every kind, as on `yyjson::value`.

```cpp
struct Tags
{
    std::vector<std::string> names;
};
template <>
struct yyjson::caster<Tags>
{
    // a string is one tag
    static Tags from_json(yyjson::json_view json)
    {
        auto tags = Tags();
        if (const auto s = json.as_string()) tags.names.emplace_back(*s);
        else if (const auto a = json.as_array())
            for (const auto e : *a) tags.names.emplace_back(e.cast<std::string>());
        return tags;
    }
    static std::vector<std::string> to_json(const Tags& t) { return t.names; }
};

struct Post
{
    Tags tags;
};
template <>
inline constexpr auto yyjson::annotations<Post> =
    yyjson::annotate(yyjson::field("tags", yyjson::max_items(2), yyjson::max_length(4)));

yyjson::read<Post>(R"({"tags":["a","b","c"]})");
// throws: the array has more items than the maximum 2 at /tags (line 1, column 9, pos 8); reading the key "tags" of Post
yyjson::read<Post>(R"({"tags":"cpp20"})");
// throws: the string is longer than the maximum length 4 at /tags (line 1, column 9, pos 8); reading the key "tags" of Post
yyjson::read<Post>(R"({"tags":["cpp20"]})");  // -> accepted: the value is an array
```

### Input JSON and the converted value

*   Constraints inspect the entire input, including parts the caster ignores. Even a keyword applicable to the output kind tests the actual input on read.
*   `yyjson::unique_items`, `yyjson::const_` and `yyjson::enum_` compare JSON values, as on a `yyjson::value`. Give an object or an array to `yyjson::const_` and `yyjson::enum_` as a `yyjson::json_text`. The keywords compare the text with the JSON value that the caster reads. The type must still read the text, or the first check throws `std::invalid_argument`.
*   Use `yyjson::satisfies<f>` to check the value that the caster returns. It checks that value as on any other field.
*   A `std::optional` or a `yyjson::nullable` of such a type applies the constraints to the value that it holds. A `null` that the field reads as a missing key is not checked. A caster that reads `null` gets a `null` that the constraints check, as in [`null` in a `std::optional`](validation.md#null-in-a-stdoptional). Then `yyjson::const_` and `yyjson::enum_` take `null` as `nullptr` or as `yyjson::json_text("null")`.
*   `yyjson::min_properties` and `yyjson::max_properties` of a [struct](validation.md#the-number-of-members-of-a-struct) that a caster reads count the members of the JSON object.
*   At a field, an element and a subschema, the type also takes the constraints of the elements and the members. Examples are `yyjson::items`, `yyjson::property`, `yyjson::required("key", ...)` and `yyjson::dependent_required`. They check the elements and the members of the JSON value, and not those that the caster returns. A [combinator](rules-conditions.md#combining-constraints) checks the JSON value too.

### Type annotations and object keys

*   `yyjson::annotations<T>` accepts object and array keywords and [combinators](rules-conditions.md#combining-constraints), including for enumerations and non-aggregate classes with casters. `yyjson::items(false)` rejects elements beyond `yyjson::prefix_items`. Put bounds, lengths and `yyjson::pattern` inside a combinator, such as `yyjson::all_of(yyjson::minimum(0))`, rather than directly on the type.
*   A keyword of a JSON kind that the caster does not read or write is a [compile error](rules-checks.md#how-constraints-are-checked). A [read policy](rules-policies.md#read-policies) on the type is a compile error too.
*   A struct with `yyjson::as_array` or `yyjson::transparent`, and a struct of `VISITABLE_STRUCT`, keeps the rules of a struct for its own settings. Its caster does not change them.
*   If a caster defines only `to_json`, the reader uses the type's fields. Constraints, including the type's `yyjson::annotations`, apply to that input on read and to the result of `to_json` during [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing).
*   `yyjson::additional_properties(false)` and `yyjson::property_names` check the keys of the JSON object. `yyjson::additional_properties(false)` accepts the keys that `yyjson::property` on the type names. If the caster reads the type by `from_json` and writes it by `to_json`, the fields of the type give no keys. Then, without `yyjson::property`, `yyjson::additional_properties(false)` accepts only an empty object. Otherwise, the read or the write uses the fields of the type, and `yyjson::additional_properties(false)` also accepts their keys. `yyjson::validate` checks the keys that `to_json` writes in the same way. It also accepts the key of the tag of a variant that [`yyjson::internal_tag`](rules-tags.md#internal-tag) gives. `yyjson::property_names` checks that key too.

### Merges and validated writes

*   `merge_into` replaces a caster-backed field. Constraints apply to the patch member the caster receives. See [New and replaced values in a patch](rules-checks.md#new-and-replaced-values-in-a-patch).
*   [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) and a `write` with `yyjson::with_validation` check the same constraints on the JSON value that `to_json` writes. They call `to_json` for this check only when the field, the element or the type has such a constraint. Thus `to_json` must write the same JSON each time for the same value.
