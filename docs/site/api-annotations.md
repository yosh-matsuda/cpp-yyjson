# Field and type annotations

Annotations control how cpp-yyjson maps C++ types to JSON. Specialize `yyjson::annotations<T>` to configure a type, or use [C++26 annotations](rules-fields.md#c26-annotations) directly on declarations, as in `[[=yyjson::rename("key")]]`.

For examples, see [Field names, defaults and null](field-names-and-defaults.md), [Unknown keys and values](unknown-keys-and-values.md) and [Tagged variants](rules-tags.md). For restrictions on values, see [Constraints](api-constraints.md).

## `yyjson::annotations<T>`, `yyjson::annotate`

`annotate` collects compile-time settings for `T`. Specialize `annotations<T>` before the first use of `T` with the library.

```cpp
template <typename T>
inline constexpr auto annotations = annotate();

template <typename... As>
consteval auto annotate(As... values);  // returns a type that the library does not name
```

The compiler checks the settings against the type:

| `T` | Settings |
| --- | --- |
| Struct: field mapping | [`field`](#yyjsonfield), [`property`](#yyjsonproperty), [`required("key", ...)`](#yyjsonrequired), [`default_`](#yyjsondefault_-yyjsondefault_from), [read policies](api-options.md#read-policies) |
| Struct: representation | [`transparent`](#yyjsontransparent), [`as_array` and `items(false)`](#yyjsonas_array-yyjsonextra_items), [array constraints](api-constraints.md#constraints-of-elements) with `as_array` |
| Struct: object constraints | [`additional_properties(false)`, `additional_properties(s...)`, `min_properties`, `max_properties`, `property_names`](api-constraints.md#constraints-of-elements), [combinators](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of), [`dependent_required`](api-constraints.md#yyjsondependent_required) |
| a `std::variant` | [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) |
| an enumeration | [`yyjson::enumerator` and `yyjson::enum_format`](#yyjsonenum_format-yyjsonenumerator) |
| a type with a [caster](rules-casters.md#user-defined-casters) | the keywords of an object: [`yyjson::property`](#yyjsonproperty), [`yyjson::required("key", ...)`](#yyjsonrequired), [`yyjson::dependent_required`](api-constraints.md#yyjsondependent_required), `yyjson::additional_properties`, `yyjson::min_properties`, `yyjson::max_properties` and `yyjson::property_names`; the keywords of an array: `yyjson::min_items`, `yyjson::max_items`, `yyjson::items`, `yyjson::items(false)`, `yyjson::prefix_items`, `yyjson::contains`, `yyjson::min_contains`, `yyjson::max_contains` and `yyjson::unique_items`; and the [combinators](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of). Each keyword must constrain a JSON kind that the caster reads or writes. This is also true for an enumeration with a caster. See [Values that a caster reads](rules-constraints.md#values-that-a-caster-reads) |
| All types above | [Schema metadata](api-constraints.md#schema-metadata), [`schema`, `schema_extend`, `schema_name`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) |

See [Annotations](rules-fields.md#annotations).

```cpp
struct User
{
    std::string name;
    int age;
    std::string password;
};

template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::rename("user_name")), yyjson::field("password", yyjson::skip));

std::cout << yyjson::write(User{"Ann", 30, "secret"}) << std::endl;
// {"user_name":"Ann","age":30}
```

## `yyjson::field`

`field` selects a **C++ member name**, even after a rename. To constrain a **JSON key** instead, use [`property`](#yyjsonproperty).

```cpp
template <typename... As>
consteval field_annotation<As...> field(std::string_view member, As... values);
```

Pass one or more settings in `values`. The following names are relative to `yyjson::`.

| Purpose | Settings |
| --- | --- |
| Map a member to JSON | [`rename`](#yyjsonrename), [`skip`](#yyjsonskip), [`adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) |
| Convert map keys | [`decimal_keys`, `key_caster<C>`](#map-keys) |
| Control presence and defaults | [`required`](#yyjsonrequired), [`default_`, `default_from<f>`](#yyjsondefault_-yyjsondefault_from), [`emit_defaults`](#yyjsonemit_defaults) |
| Collect unmatched input | [`extra_items`](#yyjsonas_array-yyjsonextra_items), [`extra_keys`](#yyjsonextra_keys), [`pattern_properties`](#yyjsonpattern_properties) |
| Check the value | [Constraints](api-constraints.md#constraints), [element constraints](api-constraints.md#constraints-of-elements), [combinators](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) |
| Describe the schema | [Metadata](api-constraints.md#schema-metadata), [`schema`, `schema_extend`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) |

Place `yyjson::field` directly inside `yyjson::annotate`. Nesting it in another field, a combinator, `alt`, `items` or `property` is a compile error.

Member settings apply to the C++ member. Value settings have the same effect as [`yyjson::property("key", s...)`](#yyjsonproperty) on its JSON key after any rename. The bare `yyjson::required` tag also implies [`yyjson::required("key")`](#yyjsonrequired).

A field that holds a struct also takes the keywords of an object for that struct: [`yyjson::property("key", s...)`](#yyjsonproperty), [`yyjson::required("key", ...)`](#yyjsonrequired), `yyjson::additional_properties(false)`, `yyjson::min_properties(n)`, `yyjson::max_properties(n)`, `yyjson::property_names(s...)` and [`yyjson::dependent_required`](api-constraints.md#yyjsondependent_required). So do `yyjson::items` of a range of structs, `yyjson::additional_properties(s...)` of a map of structs, and the combinators at these positions. Each key is a JSON key of a field of that struct. See [Object constraints on a field](rules-conditions.md#keywords-of-an-object-at-a-field).

## `yyjson::decimal_keys`, `yyjson::key_caster<C>` { #map-keys }

Use `decimal_keys` to read and write a map with integer keys as a JSON object. Only the annotated field changes. Other fields of the same type keep their [array of pairs](conversions.md#maps-represented-as-arrays-of-pairs).

```cpp
struct Request
{
    std::map<int, int> initial_state;
    std::map<int, int> other;
};

template <>
inline constexpr auto yyjson::annotations<Request> =
    yyjson::annotate(yyjson::field("initial_state", yyjson::decimal_keys));

Request request{{{0, 1}, {5, -1}}, {{5, -1}}};
auto text = yyjson::write(request);
auto copy = yyjson::read<Request>(text);
```

```json
{"initial_state":{"0":1,"5":-1},"other":[[5,-1]]}
```

`decimal_keys` accepts integers up to 64 bits, except `bool`. Use decimal strings in the range of the C++ type. The reader rejects leading zeros, `+`, `-0`, whitespace and fractions.

For other conversions, use `yyjson::field("users", yyjson::key_caster<UserIds>)`. For example, this converter maps `"u:42"` to a `UserId` that owns the string `"42"`:

```cpp
struct UserId
{
    std::string id;
    auto operator<=>(const UserId&) const = default;
};

struct UserIds
{
    static UserId from_key(std::string_view text)
    {
        if (!text.starts_with("u:")) throw std::invalid_argument("expected u: prefix");
        return {std::string(text.substr(2))};
    }

    static std::string to_key(const UserId& user) { return "u:" + user.id; }
};
```

Define only the directions you use. With `from_key` alone, the enclosing struct supports reading but not writing. With `to_key` alone, it supports writing but not reading. The missing direction makes the corresponding [concept](api-concepts.md#yyjsonreadablet-yyjsonwritablet) `false`. The library never falls back to an array of pairs for that field.

For example, a client that only sends user IDs needs no parser for them:

```cpp
struct WriteIds
{
    static std::string to_key(const UserId& user) { return "u:" + user.id; }
};

struct Update
{
    std::map<UserId, int> users;
};

template <>
inline constexpr auto yyjson::annotations<Update> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<WriteIds>));

static_assert(yyjson::writable<Update> && !yyjson::readable<Update>);
auto body = yyjson::write(Update{{{UserId{"42"}, 7}}});
```

```json
{"users":{"u:42":7}}
```

`from_key` must return the map's `key_type`. Do not retain the input view. Throw `std::invalid_argument` to reject a name. The reader reports `yyjson::bad_cast` with `error_kind::unknown_key` at that member. `decimal_keys` reports the same kind for a malformed or out-of-range key. `to_key` must return a string or a view that stays valid until the library copies it. Each function you define must tolerate repeated calls.

Use a map with unique keys, such as `std::map` or `std::unordered_map`, in a named object field. The field must take a JSON object, not an array of pairs. Do not combine either setting with constraints on the field itself. This also applies to `yyjson::property` that names the field in a combinator or from an enclosing struct. With `read<T>`, the key type cannot hold a `std::string_view` or a `const char*`. The usual conversions and constraints still apply to the mapped values.

The reader rejects duplicate keys after conversion, even without `reject_duplicates`. If two keys produce the same name, the writer throws `std::invalid_argument`. `validate` and `with_validation` throw `yyjson::bad_cast` with `error_kind::duplicate` at that member instead. `merge_into` uses `from_key` to merge members by their converted keys and removes entries for `null`.

The generated schema describes an object with `additionalProperties` for the mapped values. For `decimal_keys`, `propertyNames` also checks the decimal form and range. The schema cannot infer the names that a custom converter accepts.

For a one-way converter, generate only the matching [read or write schema](api-schema.md#yyjsonjson_schema-yyjsonschema_options). The field has no `default` in the schema because the library cannot verify a round trip. Schema generation checks `yyjson::examples` by reading each example, so examples require `from_key` even in a write schema.

## `yyjson::property`

`property` constrains the value at a JSON key, like JSON Schema's `properties`. It does not require the key to be present. For that, use [`required("key")`](#yyjsonrequired).

```cpp
template <typename... As>
consteval member_schema<As...> property(std::string_view key, As... values);
```

`key` is the JSON key of a field: the key after [`yyjson::rename`](#yyjsonrename). `values` are the [constraints](api-constraints.md#constraints), the [constraints of elements](api-constraints.md#constraints-of-elements), the [combinators](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of), and the keywords of an object when the value is a struct. `yyjson::property("key")` without settings only names the key. [`yyjson::additional_properties(false)`](api-constraints.md#constraints-of-elements) at the same position allows the key.

*   On the struct, in `yyjson::annotate` or as `struct [[=yyjson::property("key", s...)]] S` with the reflection of C++26, `yyjson::property` gives settings to the field of the key. They join the settings that `yyjson::field` gives to that field. The same keyword from the two is a compile error.
*   `yyjson::property` can also be in a combinator, in `yyjson::alt` and at a field that holds a struct. There it gives the subschema of the value of the key at that position. With the reflection of C++26, `[[=yyjson::property("zip", s...)]] Address address;` on a member is the same as `yyjson::field("address", yyjson::property("zip", s...))`.

These are compile errors:

*   A key that the struct does not write: a key that no field of the struct has, and the key of a skipped field. The key of an adjacent tag is not an error. A struct with a field of [`yyjson::extra_keys`](#yyjsonextra_keys) or [`yyjson::pattern_properties`](#yyjsonpattern_properties) can write any other key.
*   On the struct, the key of the [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) of a variant that holds the struct, because the struct does not know that variant. At a field that holds the variant, the key is not an error.
*   The key of the field of [`yyjson::extra_keys`](#yyjsonextra_keys) or of [`yyjson::pattern_properties`](#yyjsonpattern_properties).
*   A setting of a member in `values`, such as `yyjson::rename`, `yyjson::skip`, `yyjson::required` or `yyjson::default_`.
*   `yyjson::property` on a map, and on a struct with [`yyjson::as_array`](#yyjsonas_array-yyjsonextra_items) or [`yyjson::transparent`](#yyjsontransparent).

```cpp
struct Address
{
    std::string city;
    std::string zip;
};

struct Customer
{
    std::string name;
    Address address;
};

template <>
inline constexpr auto yyjson::annotations<Customer> =
    yyjson::annotate(yyjson::property("name", yyjson::min_length(1)),
                     yyjson::field("address", yyjson::property("zip", yyjson::min_length(5), yyjson::max_length(5))));

yyjson::read<Customer>(R"({"name":"Ann","address":{"city":"Oslo","zip":"123"}})");
// throws yyjson::bad_cast: the object does not satisfy properties at /address (line 1, column 25, pos 24); reading the key "address" of Customer
```

## `yyjson::rename`

The JSON key of a field, or the JSON name of an enumerator.

```cpp
struct rename
{
    consteval explicit rename(std::string_view key);
    constexpr std::string_view key() const noexcept;
};
```

It is a setting of [`yyjson::field`](#yyjsonfield) or of [`yyjson::enumerator`](#yyjsonenum_format-yyjsonenumerator). See [JSON keys](rules-fields.md#json-keys) and [Formats and renamed enumerators](rules-enums.md#formats-and-renamed-enumerators).

## `yyjson::skip`

Excludes a field from both reading and writing.

```cpp
inline constexpr skip_t skip{};
```

`yyjson::read<T>` and `yyjson::read_into` give the field its value in `T()`. `yyjson::merge_into` keeps the current value of the field. See [Skipped fields](rules-fields.md#skipped-fields).

## `yyjson::transparent`

Represents a struct as its single non-skipped field, without an enclosing JSON object.

```cpp
inline constexpr transparent_t transparent{};
```

It is a setting of the struct for [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate). With the reflection of C++26, it can also be written on the struct, as `struct [[=yyjson::transparent]] UserId`.

*   The struct has exactly one field that is not skipped. When the struct is read, a skipped field keeps its value in `T()`.
*   The struct is the value of its field at every position: a field, an element, a value of a map, an alternative and the root. As the key of a map, it gives an array of `[key, value]` pairs.
*   An error path has no segment for the field.
*   Let the field be a `std::optional<U>`, where `U` is not a pointer. When the struct is a field of another struct, the field follows the rules of a `std::optional` field. Elsewhere, `null` empties it, and an empty value is written as `null`.
*   `yyjson::object(t)` takes the struct only when its field is written as an object.

The setting given twice is a compile error. So are no field or more than one field that is not skipped, and a setting on the field other than the [constraints](api-constraints.md#constraints). The combinators on the struct are compile errors too: give them to the field. See [Represent a struct as a single value with `transparent`](rules-fields.md#a-struct-as-the-value-of-its-field).

```cpp
struct UserId
{
    std::int64_t value = 0;
};

template <>
inline constexpr auto yyjson::annotations<UserId> = yyjson::annotate(yyjson::transparent);

auto ids = yyjson::read<std::vector<UserId>>("[7,42]");  // -> {UserId{7}, UserId{42}}
auto json = yyjson::write(ids);                          // -> [7,42]
```

## `yyjson::as_array`, `yyjson::extra_items`

`as_array` maps fields to array positions in declaration order. Mark a final range with `extra_items` to capture additional elements, or use `items(false)` to reject them.

```cpp
inline constexpr as_array_t as_array{};
inline constexpr extra_items_t extra_items{};
consteval explicit items(bool allowed);  // items<bool>, as yyjson::items(false)
```

`yyjson::as_array` and `yyjson::items(false)` are settings of the struct, given to [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate). `yyjson::extra_items` is a setting of a field. With the reflection of C++26, they can also be written on the declarations, as `struct [[=yyjson::as_array]] Rule`.

*   Each field that is not skipped is an element of the array, in the order of the declarations.
*   A missing element follows the rules of a missing key. Every read rejects `null` at the element of a field that cannot hold `null`, such as a `std::optional<int>`.
*   The read ignores the elements after the fields. `yyjson::reject_unknown_keys` and `yyjson::items(false)` reject them, and `yyjson::strict` does not. `items(true)` is a compile error. On a type with a caster, `yyjson::items(false)` needs no `yyjson::as_array`. It rejects each element of the JSON array after those of `yyjson::prefix_items`.
*   The field of `yyjson::extra_items` receives the elements after the fields. It is the last field that is not skipped, a range with `push_back` and `clear`. It takes [`yyjson::items(settings...)`](api-constraints.md#constraints-of-elements) for its elements, and no other setting.
*   `write` omits consecutive trailing fields that hold an empty `std::optional` or equal a declared [sentinel](#yyjsondefault_-yyjsondefault_from). Before a later element, `write` keeps a sentinel at its index. An empty `std::optional` before a written element throws [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error). The elements of `yyjson::extra_items` count too. Use `yyjson::nullable<U>` to write `null`.
*   `read_into` and `merge_into` replace the whole value, as for an array.
*   The struct takes [`yyjson::min_items`, `yyjson::max_items`, `yyjson::unique_items`, `yyjson::contains`, `yyjson::min_contains` and `yyjson::max_contains`](api-constraints.md#constraints-of-elements). The read checks them on the elements of the JSON array: a `null` is an element, a missing element is not, and an element that the read ignores counts for `yyjson::min_items` and `yyjson::max_items`. The same rules apply when a field of the type of the struct takes these settings. The struct and the field also take the combinators of these settings. [`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) checks them on the array that the write gives.

These are compile errors:

*   `yyjson::as_array` given twice, or with `yyjson::transparent`.
*   A key setting or `yyjson::adjacent_tag` on a field.
*   `yyjson::items(settings...)`, `yyjson::prefix_items` or a keyword of a number, a string or an object on the struct or on a field of its type. A combinator cannot have them either.
*   `yyjson::items(false)` or the settings of the whole array without `yyjson::as_array`.
*   `yyjson::extra_items` without `yyjson::as_array`, twice, or on any field other than the last non-skipped field.
*   `yyjson::extra_items` with another setting than `yyjson::items(settings...)`, or with `yyjson::items(false)`.
*   A field that can be empty, such as a `std::optional`, before a non-omittable field without a declared default.
*   `yyjson::unique_items` or the settings of `contains` on a struct without a field of `yyjson::extra_items` and without `yyjson::items(false)`, or on a field of its type.

See [A struct as a JSON array](rules-fields.md#a-struct-as-a-json-array).

```cpp
struct Rule
{
    int level = 0;
    std::optional<std::string> mode;
    std::optional<int> limit;
};

template <>
inline constexpr auto yyjson::annotations<Rule> =
    yyjson::annotate(yyjson::as_array, yyjson::items(false), yyjson::field("level", yyjson::minimum(0)));

auto rule = yyjson::read<Rule>(R"([2,"always"])");  // -> Rule{2, "always", std::nullopt}
auto json = yyjson::write(rule);                     // -> [2,"always"]
yyjson::write(Rule{1, std::nullopt, 80});
// throws yyjson::write_error: Rule cannot be written as an array: the field "mode" at the element 1 has no value and a later element has one
yyjson::read<Rule>(R"([1,"always",80,4])");
// throws yyjson::bad_cast: the array has an element that is not allowed at /3 (line 1, column 16, pos 15); reading Rule
```

## `yyjson::extra_keys`

Captures otherwise unrecognized members in a map after matching declared fields, tags and [patterns](#yyjsonpattern_properties). See [Keep unknown keys](unknown-keys-and-values.md#keep-unknown-keys).

```cpp
inline constexpr extra_keys_t extra_keys{};
```

`yyjson::extra_keys` is a setting of a field, given to [`yyjson::field`](#yyjsonfield). With the reflection of C++26, it can also be written on the member, as `[[=yyjson::extra_keys]]`.

*   The field is a map with string keys that is written as a JSON object, such as `std::map<std::string, yyjson::value>` or `std::unordered_map<std::string, int>`.
*   The field has no key of its own. Every read puts each key that no field and no tag names, and that no [pattern](#yyjsonpattern_properties) matches, into the map, with its value. `read<T>` and `read_into` start from the map of `T()`. `merge_into` adds the members of the patch to the map, and a member with `null` removes its key.
*   The field takes [`yyjson::additional_properties(s...)`](api-constraints.md#constraints-of-elements) for the values and `yyjson::property_names(s...)` for the keys. The read checks a key before its value. `merge_into` checks the map after the merge. When no combinator holds these settings, it checks only the members of the patch that are not `null`, with the same result.
*   The settings of the struct, such as `yyjson::min_properties` and `yyjson::property_names`, count and check the keys of the map too. `yyjson::reject_unknown_keys` accepts them.
*   Every write puts the members of the map after the fields and the tags. It throws `std::invalid_argument` when the map has the key of a field or a tag of the struct.

These are compile errors:

*   `yyjson::extra_keys` on two fields, or on a field that is not a map with string keys.
*   Another setting on the field, such as `yyjson::rename`, `yyjson::required` or `yyjson::skip`.
*   `yyjson::extra_keys` in a struct with `yyjson::additional_properties(false)`, `yyjson::transparent` or `yyjson::as_array`, or in a struct that `VISITABLE_STRUCT` registers.
*   `yyjson::property`, `yyjson::required("key", ...)`, a condition or `yyjson::dependent_required` that names the field.

See [Keys that no field names](validation.md#keys-that-no-field-names).

```cpp
struct Item
{
    std::string name;
    std::map<std::string, int> counts;
};

template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("counts", yyjson::extra_keys, yyjson::additional_properties(yyjson::minimum(0))));

auto item = yyjson::read<Item>(R"({"name":"pen","red":2,"blue":5})");  // -> Item{"pen", {{"blue", 5}, {"red", 2}}}
auto json = yyjson::write(item);                                       // -> {"name":"pen","blue":5,"red":2}
yyjson::merge_into(R"({"red":null,"green":1})", item);                 // -> Item{"pen", {{"blue", 5}, {"green", 1}}}
yyjson::write(Item{"pen", {{"name", 1}}});
// throws std::invalid_argument: the field of yyjson::extra_keys of Item has the key "name", which Item writes for a field or a tag
```

## `yyjson::pattern_properties`

Routes members to a map by matching their keys against a regular expression. Supply a [`pattern_matcher<>`](api-constraints.md#yyjsonpattern_matcher-yyjsonformat_checker) to evaluate the expression.

```cpp
struct pattern_properties
{
    consteval explicit pattern_properties(std::string_view regex);
    constexpr std::string_view regex() const noexcept;
};
```

`yyjson::pattern_properties` is a setting of a field, given to [`yyjson::field`](#yyjsonfield). With the reflection of C++26, it can also be written on the member, as `[[=yyjson::pattern_properties("regex")]]`. The program gives the engine of the patterns. Specialize [`yyjson::pattern_matcher<>`](rules-formats.md#pattern-matcher) for it.

*   The field is a map with string keys, as for [`yyjson::extra_keys`](#yyjsonextra_keys).
*   The field has no key of its own. Every read puts a key that no field and no tag names into the map of the first field whose pattern matches the key. The fields are in the order of the members.
*   The field takes [`yyjson::additional_properties(s...)`](api-constraints.md#constraints-of-elements) for the values and `yyjson::property_names(s...)` for the keys. Each pattern that matches a key checks it, also the key of a field or of a tag. A later pattern checks the value without a change to its own map. Such a check reads the value under `yyjson::reject_missing_keys` and `yyjson::reject_null_as_missing`, because no field keeps it.
*   `read<T>` and `read_into` start from the map of `T()`. `merge_into` adds the members of the patch to the map of the first pattern. A member with `null` removes its key. Each other pattern that matches the key checks the merged value.
*   A closed struct, `yyjson::reject_unknown_keys` and the settings of the struct accept, count and check the keys of the maps.
*   Every write puts the members of the maps after the fields and the tags, in the order of the members. The map of `yyjson::extra_keys` comes after them. A write throws `std::invalid_argument` when a map has the key of a field or a tag, or when two maps have the same key.

These are compile errors:

*   `yyjson::pattern_properties` twice on a field, or on a field that is not a map with string keys.
*   Another setting on the field, such as `yyjson::rename`, `yyjson::required`, `yyjson::skip` or `yyjson::extra_keys`.
*   `yyjson::pattern_properties` on more than 64 fields of a struct, in a struct with `yyjson::transparent` or `yyjson::as_array`, or in a struct that `VISITABLE_STRUCT` registers.
*   `yyjson::property`, `yyjson::required("key", ...)`, a condition or `yyjson::dependent_required` that names the field.
*   A read of the struct without a specialization of `yyjson::pattern_matcher<>`.

See [Keys that a pattern matches](validation.md#keys-that-a-pattern-matches).

```cpp
struct Sensor
{
    std::string name;
    std::map<std::string, double> temperatures;
    std::map<std::string, std::string> labels;
};

template <>
inline constexpr auto yyjson::annotations<Sensor> = yyjson::annotate(
    yyjson::field("temperatures", yyjson::pattern_properties("^t_"), yyjson::additional_properties(yyjson::minimum(-50))),
    yyjson::field("labels", yyjson::pattern_properties("^l_")));

auto sensor = yyjson::read<Sensor>(R"({"name":"s1","t_in":21.5,"l_room":"lab"})");
// -> Sensor{"s1", {{"t_in", 21.5}}, {{"l_room", "lab"}}}
auto json = yyjson::write(sensor);  // -> {"name":"s1","t_in":21.5,"l_room":"lab"}
yyjson::write(Sensor{"s1", {{"t_in", 21.5}}, {{"t_in", "x"}}});
// throws std::invalid_argument: the fields of yyjson::pattern_properties of Sensor have the key "t_in" more than once
```

## `yyjson::required`

Use `required` on a field to require its key even without [read policies](api-options.md#read-policies). Use `required("key", ...)` to require one or more JSON keys on an object, as in JSON Schema. See [Require one field](validation-and-errors.md#require-one-field).

```cpp
inline constexpr required_t required{};

struct required_t
{
    template <typename... Ss>  // each convertible to std::string_view
    consteval auto operator()(const Ss&... keys) const;  // returns a type that the library does not name
};
```

`yyjson::required` without a call is a setting of [`yyjson::field`](#yyjsonfield). With the reflection of C++26, it can also be written on the member, as `[[=yyjson::required]] int id;`. In another place, it is a compile error.

*   `yyjson::read<T>`, `yyjson::read_into` and `cast<T>` throw `yyjson::bad_cast` when an object does not have the key of the field. Without `required`, they keep the value of the field in `T()`.
*   `yyjson::merge_into` accepts an object without the key, because a merge patch leaves out the keys that it does not change.
*   Under [`yyjson::reject_missing_keys`](api-options.md#read-policies), each field without a default needs its key. `required` only makes one field need its key in every read.

`required` on a `std::optional` field, and `required` together with [`yyjson::default_` or `yyjson::default_from`](#yyjsondefault_-yyjsondefault_from), are compile errors. See [Default values and required keys](rules-fields.md#default-values-and-required-keys).

`yyjson::required("key", ...)` takes the JSON keys of fields: the keys after [`yyjson::rename`](#yyjsonrename).

*   It can be on the struct: in `yyjson::annotate`, in a `yyjson::all_of` of the struct, or as `struct [[=yyjson::required("key")]] S` with the reflection of C++26. There it is the same as `yyjson::field("member", yyjson::required)` on the field of each key.
*   In the other combinators of the struct, it is a condition on the keys of the object. See [Conditions between fields](rules-conditions.md#conditions-between-fields).
*   At a field that holds a struct, in `yyjson::alt` and in `yyjson::items`, it gives the keys that the object at that position must have. On a member with the reflection of C++26, `[[=yyjson::required("zip")]] Address address;` gives the keys of the object of the member.
*   Two calls, and a call together with `yyjson::field("member", yyjson::required)`, require all their keys.

The two forms apply to different objects. In `yyjson::field("address", yyjson::required, yyjson::required("zip"))`, the setting `yyjson::required` makes the struct need the key `"address"`. The call `yyjson::required("zip")` makes the object of `"address"` need the key `"zip"`.

These are compile errors:

*   A call without a key, and a call with the same key twice.
*   A key that the struct does not write: a key that no field of the struct has, and the key of a skipped field. The key of an adjacent tag is not an error. A struct with a field of [`yyjson::extra_keys`](#yyjsonextra_keys) or [`yyjson::pattern_properties`](#yyjsonpattern_properties) can write any other key.
*   On the struct, the key of the [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) of a variant that holds the struct, because the struct does not know that variant. At a field that holds the variant, the key is not an error.
*   The key of the field of [`yyjson::extra_keys`](#yyjsonextra_keys) or of [`yyjson::pattern_properties`](#yyjsonpattern_properties).
*   On the struct or in its `yyjson::all_of`, the key of a field that has a default: `yyjson::default_`, `yyjson::default_from<f>` or a `std::optional` field.
*   A call on a map, and on a struct with [`yyjson::as_array`](#yyjsonas_array-yyjsonextra_items) or [`yyjson::transparent`](#yyjsontransparent).
*   A call with [`yyjson::additional_properties(false)`](api-constraints.md#constraints-of-elements) at a field, when [`yyjson::property`](#yyjsonproperty) at that position does not name the key. No object satisfies both.
*   On the struct or in its `yyjson::all_of`, a key that a subschema of that `yyjson::all_of` with `yyjson::additional_properties(false)` does not name by `yyjson::property`.

```cpp
struct Account
{
    int id = 0;
    std::string name;
};

template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("id", yyjson::required));

yyjson::read<Account>(R"({"name":"Ann"})");
// throws yyjson::bad_cast: the required key "id" is missing (line 1, column 1, pos 0); reading the key "id" of Account

struct Contact
{
    std::optional<std::string> email;
    std::optional<std::string> phone;
};

template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::any_of(yyjson::required("email"), yyjson::required("phone")));

yyjson::read<Contact>(R"({})");
// throws yyjson::bad_cast: the object has all the keys of none of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["email"], ["phone"]
```

## `yyjson::default_`, `yyjson::default_from`

Declare what a field receives when its key is absent. `write` normally omits fields equal to a declared default. Use [`default_` for the C++ initializer](field-names-and-defaults.md#supply-a-default-for-a-missing-key) or [`default_from` for a separate file default](field-names-and-defaults.md#use-a-different-default-for-json-input).

```cpp
inline constexpr default_t default_{};

template <auto F>
inline constexpr default_from_t default_from = /* the value that F() returns */;
```

*   `yyjson::default_` uses the field's value in `T()`. Apply it to a [field](#yyjsonfield) or the whole struct. A struct-wide default skips `std::optional` fields, fields with their own defaults and fields required by either `required` or `required("key", ...)`. `T` must be default constructible.
*   `yyjson::default_from<f>` makes `f()` the default of the field. It is a setting of `yyjson::field`. `f` returns the value that the field holds: for a field of `std::optional<U>`, `yyjson::nullable<U>`, a smart pointer or `yyjson::indirect<U>`, it returns a `U`. `T()` does not call `f`. When an object read by `yyjson::read<T>`, `yyjson::read_into` or `cast<T>` does not have the key, the field gets `f()`.
*   With the reflection of C++26, both can also be written on the member, as `[[=yyjson::default_]]`, and `yyjson::default_` on the struct, as `struct [[=yyjson::default_]] S`.

A field with a default:

*   may leave out its key under [`yyjson::reject_missing_keys`](api-options.md#read-policies) and `yyjson::strict`.
*   gets its default when `yyjson::merge_into` reads `null` for it. Under `yyjson::reject_missing_keys`, `merge_into` accepts `null` only for a field with a default.
*   is left out by `yyjson::write` when it is equal to its default as a JSON value, unless [`yyjson::emit_defaults`](#yyjsonemit_defaults) applies. A field that holds the tag of a [`yyjson::adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) is always written. Numbers compare as in JSON Schema and in the [comparison of JSON values](api-references.md#comparison), so `-0.0` is equal to `0.0`. The library makes the default once, the first time that it writes the field, and compares each value with it. Thus `f` must return the same value each time.
*   is never written in an object when it is equal to a sentinel. A default is a sentinel when it violates a constraint of the field. It is also a sentinel when a write of it with `yyjson::emit_defaults` and no other flag fails. So is a default whose written text a read under `yyjson::strict` and `yyjson::reject_unknown_keys` rejects. `yyjson::emit_defaults` and `yyjson::min_properties` do not change this, `yyjson::validate` does not check the field, and the JSON Schema gives no `default` for it. See [Default values and required keys](rules-fields.md#default-values-and-required-keys).

A `std::optional` field also has a default: its value in `T()`. It is written when it has a value, and it is left out when it is empty. With `yyjson::default_` or `yyjson::default_from<f>`, it is left out when it is equal to that default.

A field with two defaults, a default on a skipped field, and a default on the field of a [transparent](#yyjsontransparent) struct or on a field that [`yyjson::adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) tags are compile errors. See [Default values and required keys](rules-fields.md#default-values-and-required-keys).

```cpp
struct Page
{
    int size = 20;
    int offset = 0;
    std::optional<std::string> cursor;
};

template <>
inline constexpr auto yyjson::annotations<Page> = yyjson::annotate(yyjson::field("size", yyjson::default_));

yyjson::write(Page());                                     // -> {"offset":0}
yyjson::write(Page{50, 0, "c1"});                          // -> {"size":50,"offset":0,"cursor":"c1"}
yyjson::read<Page>(R"({"offset":40})", yyjson::strict);    // -> {20, 40, std::nullopt}
```

## `yyjson::emit_defaults`

Includes fields that would normally be omitted because they equal a declared default.

```cpp
inline constexpr emit_defaults_t emit_defaults{};
```

*   As a setting of [`yyjson::field`](#yyjsonfield), it applies to that field. The field needs a default: `yyjson::default_` or `yyjson::default_from<f>` on the field, or `yyjson::default_` on the struct. Otherwise it is a compile error. With the reflection of C++26, it can also be written on the member, as `[[=yyjson::emit_defaults]]`.
*   As an argument of [`yyjson::write`](api-functions.md#yyjsonwrite), it applies to every field that the call writes.

An input object can omit a field with `emit_defaults` because the field still has its default. On output, the writer omits empty `std::optional` fields and fields equal to a [sentinel](#yyjsondefault_-yyjsondefault_from) even with `emit_defaults`. The library gives no warning for `emit_defaults` on a field whose default is a sentinel.

```cpp
yyjson::write(Page(), yyjson::emit_defaults);  // -> {"size":20,"offset":0}
```

## `yyjson::internal_tag`, `yyjson::adjacent_tag`

Select a `std::variant` alternative by a key [inside the object](cpp-type-conversions.md#select-a-variant-by-a-tag) or [beside the payload](recursive-and-variant-types.md#read-a-tag-beside-the-payload).

```cpp
template <std::size_t N>
consteval auto internal_tag(std::string_view key, const std::string_view (&ids)[N]);
template <std::size_t N>
consteval auto adjacent_tag(std::string_view key, const std::string_view (&ids)[N]);
```

`ids` lists the names in template argument order. Omit `std::monostate` for `internal_tag`. With `adjacent_tag`, either omit `std::monostate` or name every alternative. A named `std::monostate` writes its tag beside `null`. Reading the value requires that tag, even for `null`.

*   `internal_tag` puts the tag in the object of the alternative, as in `{"type":"circle","radius":1}`. It is a setting of the variant type, given to [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate).
*   `adjacent_tag` puts the tag in the object of the struct that holds the variant, next to its field, as in `{"type":"circle","shape":{"radius":1}}`. It is a setting of that field, given to [`yyjson::field`](#yyjsonfield).

See [Tagged variants](rules-tags.md#tagged-variants).

## `yyjson::enum_format`, `yyjson::enumerator`

How an enumeration is written and read, and the JSON name of one of its enumerators.

```cpp
enum class enum_format : std::uint8_t
{
    name,
    integer,
    name_or_integer
};

template <typename... As>
consteval enumerator_annotation<As...> enumerator(std::string_view name, As... values);
```

*   `enum_format::name`, the default, converts an enumeration by the names of its enumerators. `integer` converts it as the integer of its underlying type. `name_or_integer` writes the name, or the integer for a value without a name, and reads both.
*   `enumerator(name, yyjson::rename("json-name"))` gives the enumerator `name` another JSON name. It takes only [`yyjson::rename`](#yyjsonrename).

Both are settings of the enumeration, given to [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate). See [Formats and renamed enumerators](rules-enums.md#formats-and-renamed-enumerators).
