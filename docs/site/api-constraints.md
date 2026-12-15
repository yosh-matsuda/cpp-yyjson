# Constraints and schema annotations

Use [field annotations](api-annotations.md#yyjsonfield) to restrict input and [`validate` or `with_validation`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) to check output. [Schema metadata](#schema-metadata) and [declared schemas](#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) affect only schema export. See the [keyword tables](rules-keywords.md) for the corresponding JSON Schema names.

## Constraints

For a worked example, see [Limit string lengths and numeric ranges](validation-and-errors.md#limit-string-lengths-and-numeric-ranges).

```cpp
template <std::size_t L = 0>
struct const_ { consteval explicit const_(const auto& v); };
template <std::size_t N, std::size_t L = 0>
struct enum_ { consteval explicit enum_(const auto&... v); };
template <std::size_t N = 0>
struct json_text { consteval explicit json_text(std::string_view text); };
struct minimum { consteval explicit minimum(auto m); };
struct maximum { consteval explicit maximum(auto m); };
struct exclusive_minimum { consteval explicit exclusive_minimum(auto m); };
struct exclusive_maximum { consteval explicit exclusive_maximum(auto m); };
struct multiple_of { consteval explicit multiple_of(auto m); };
struct min_length { consteval explicit min_length(std::size_t n); };
struct max_length { consteval explicit max_length(std::size_t n); };
template <std::size_t N = 0>
struct pattern { consteval explicit pattern(std::string_view regex); };
template <std::size_t N = 0>
struct format { consteval explicit format(std::string_view name); };
template <std::size_t N = 0>
struct format_assertion { consteval explicit format_assertion(std::string_view name); };
struct min_items { consteval explicit min_items(std::size_t n); };
struct max_items { consteval explicit max_items(std::size_t n); };
struct min_properties { consteval explicit min_properties(std::size_t n); };
struct max_properties { consteval explicit max_properties(std::size_t n); };
template <auto F>
inline constexpr satisfies_t satisfies;
```

Pass these settings to [`yyjson::field`](api-annotations.md#yyjsonfield), [element constraints](#constraints-of-elements) or [combinators](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of). With C++26 reflection, write them directly on the member: `[[=yyjson::minimum(0)]] int age;`.

*   `yyjson::const_` and `yyjson::enum_` take strings, numbers, `bool`, and `nullptr` for `null`. An enumeration written by name takes the JSON names of its enumerators. Another value, such as an object or an array, is a `yyjson::json_text`. The compiler checks the text. `yyjson::enum_` takes JSON texts only or C++ values only. The keywords compare JSON values, as the [`operator==`](api-references.md#comparison) of the DOM does, also on a field of a C++ type. A raw number is the exception.
*   The bounds and `yyjson::multiple_of` take any arithmetic value other than `bool`.
*   `yyjson::format` declares a format without validating it. `yyjson::format_assertion` enforces the [format](rules-formats.md#formats). `yyjson::pattern` needs a [`yyjson::pattern_matcher<>`](#yyjsonpattern_matcher-yyjsonformat_checker).
*   [`yyjson::satisfies<f>`](#yyjsonsatisfiesf) checks a C++ value with a predicate.
*   On a `yyjson::value` and a `std::variant`, each constraint checks only the values of its JSON kind.
*   At a position whose type has a user-defined caster, JSON constraints check the input to the caster. The kinds that `from_json` reads and `to_json` writes decide which constraints the type takes. See [Values that a caster reads](rules-constraints.md#values-that-a-caster-reads).
*   A constraint violation on input raises [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast). Plain `write` skips constraint checks.

A constraint of a JSON kind that the type at its position does not write is a compile error. So are a constraint given twice, except `yyjson::pattern`, and constraints that leave no value to read at a position. A subschema of `yyjson::any_of`, `yyjson::one_of`, `yyjson::not_` and `yyjson::if_then_else` can leave no value to read. See [Constraints](rules-constraints.md#constraints).

```cpp
struct User
{
    std::string name;
    int age = 0;
};

template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::min_length(1)), yyjson::field("age", yyjson::minimum(0)));

yyjson::read<User>(R"({"name":"Ann","age":-1})");
// throws yyjson::bad_cast: the number is less than the minimum 0 at /age (line 1, column 21, pos 20); reading the key "age" of User
```

### `yyjson::satisfies<f>`

Use a function or captureless lambda to check a rule that depends on the converted value. For example, [count distinct reviewers after a caster removes duplicates](validation-recipes.md#check-the-input-array-and-the-converted-value). A length check on the input array would count duplicates too.

`f` takes the field type or its contained type. Returning `false` rejects the value. An exception from `f` propagates to the caller. Keep the predicate free of side effects: the reader can [call it again to locate an error](rules-checks.md#strings-constants-and-predicates). The exported schema [cannot express the predicate](schema-export.md#check-what-another-validator-will-enforce).

## Constraints of elements

To require at least two scores to reach a threshold while checking the range of every score, [combine `contains` with `items`](validation-recipes.md#count-matching-array-elements).

Use `items` for individual elements, `contains` to count matches, and `unique_items` to reject duplicates. For objects, `property_names` checks keys and `additional_properties` checks values.

```cpp
template <typename... As>
struct items { consteval explicit items(As... settings); };
template <typename... As>
struct additional_properties { consteval explicit additional_properties(As... settings); };
consteval explicit additional_properties(bool allowed);  // additional_properties<bool>, as yyjson::additional_properties(false)
inline constexpr /* unspecified */ prefix_items;  // prefix_items(p0, p1, ...), up to 16 positions
template <typename... As>
struct contains { consteval explicit contains(As... settings); };
struct min_contains { consteval explicit min_contains(std::size_t n); };
struct max_contains { consteval explicit max_contains(std::size_t n); };
template <typename... As>
struct property_names { consteval explicit property_names(As... settings); };
inline constexpr unique_items_t unique_items{};
```

| Setting | The field | Constrains |
| --- | --- | --- |
| `yyjson::items(s...)` | a range written as a JSON array | each element, after those of `yyjson::prefix_items` |
| `yyjson::additional_properties(s...)` | a map written as a JSON object, the field of [`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys), or a field of [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties) | each value |
| `yyjson::additional_properties(s...)` | a struct, in its [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate) | each member whose key [`yyjson::property`](api-annotations.md#yyjsonproperty) of the struct does not name |
| `yyjson::prefix_items(p...)` | a tuple, or a range that keeps the order of the array | the element at each position. Each `p` is a braced list of settings, `{}` or one setting |
| `yyjson::contains(s...)`, `yyjson::min_contains(n)`, `yyjson::max_contains(n)` | a range written as a JSON array | the number of elements that satisfy `s`: 1 or more by default |
| `yyjson::property_names(s...)` | a map written as a JSON object, the field of [`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys), a field of [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties), or a struct | each key, by the constraints of a string and the combinators |
| `yyjson::unique_items` | a range whose elements can be equal | no two elements are equal as JSON values |

`s...` and `p` can contain [value constraints](#constraints), the settings in this table and [combinators](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of).

### Array size and uniqueness

`min_items` and `max_items` bound the number of elements. `min_contains` and `max_contains` require `contains`. For a set or map represented as an array, `unique_items` checks the input array before conversion can discard duplicates. An [`as_array`](api-annotations.md#yyjsonas_array-yyjsonextra_items) struct accepts size, uniqueness and `contains` settings on the struct itself. See [element constraints](rules-constraints.md#constraints-of-elements).

### Object keys and member counts

`additional_properties(false)` restricts the set of allowed keys. Where you put it matters:

*   On a [closed struct](validation.md#closed-structs), a key must name a field or tag, or match [`pattern_properties`](api-annotations.md#yyjsonpattern_properties). A closed struct cannot have an [`extra_keys`](api-annotations.md#yyjsonextra_keys) field.
*   In a conditional subschema or on a field containing a struct, only tag keys and keys named by [`property`](api-annotations.md#yyjsonproperty) in that subschema are allowed. Listing a key in `required` or matching a pattern on the struct is not enough.
*   `additional_properties(true)` is invalid. On a reflected struct, `additional_properties(false)` is incompatible with `transparent` and `as_array`. For custom representations, see [Values that a caster reads](rules-constraints.md#values-that-a-caster-reads).

`min_properties(n)`, `max_properties(n)` and `property_names(s...)` apply to maps and object-shaped structs. Use them in `annotate`, in a conditional subschema or on a field containing a struct. The compiler rejects them on `transparent` and `as_array` structs.

*   [Member counts](validation.md#the-number-of-members-of-a-struct) apply to the merged object for `merge_into`. A struct-level `min_properties` causes the writer to include fields equal to their defaults, except sentinels. In a subschema, it affects output only within a struct-level `all_of`.
*   [Key constraints](validation.md#the-names-of-the-members-of-a-struct) apply to every key, including field names and tags. `merge_into` checks patch keys whose values are not `null`. A `satisfies<f>` predicate here takes `std::string_view` or `std::string`.

```cpp
struct Survey
{
    std::vector<int> scores;
    std::map<std::string, std::string> env;
};

template <>
inline constexpr auto yyjson::annotations<Survey> = yyjson::annotate(
    yyjson::field("scores", yyjson::unique_items, yyjson::items(yyjson::minimum(0), yyjson::maximum(100))),
    yyjson::field("env", yyjson::property_names(yyjson::min_length(1))));

yyjson::read<Survey>(R"({"scores":[90,101]})");
// throws yyjson::bad_cast: the number is greater than the maximum 100 at /scores/1 (line 1, column 15, pos 14); reading an element of the value at the key "scores" of Survey
```

<a id="yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of"></a>

## Combinators and conditions

For a condition that depends on a boolean value, see [Require a field when a flag is true](validation-recipes.md#require-a-field-when-another-field-is-true).

Combine constraints on a single value or express [conditions between fields](rules-conditions.md#conditions-between-fields). Each subschema is a single setting or a braced list of settings.

```cpp
template <typename... As>
struct not_ { consteval explicit not_(As... settings); };
template <typename... As>
struct if_ { consteval explicit if_(As... settings); };
template <typename... As>
struct then { consteval explicit then(As... settings); };
template <typename... As>
struct else_ { consteval explicit else_(As... settings); };
consteval auto if_then_else(if_<...> condition, then<...> then_part, else_<...> else_part);
consteval auto if_then_else(if_<...> condition, then<...> then_part);
consteval auto if_then_else(if_<...> condition, else_<...> else_part);
inline constexpr /* unspecified */ all_of;  // all_of(s0, s1, ...), up to 16 subschemas
inline constexpr /* unspecified */ any_of;
inline constexpr /* unspecified */ one_of;
```

*   `yyjson::not_(s...)` rejects a value that satisfies all of `s`.
*   `yyjson::if_then_else` applies `yyjson::then` when `yyjson::if_` matches and `yyjson::else_` otherwise. An omitted branch accepts every value.
*   `yyjson::all_of` requires every subschema to match, `yyjson::any_of` at least one, and `yyjson::one_of` exactly one.
*   Use these combinators on a field or in a subschema. A field can repeat a combinator.
*   A struct takes them as settings of its own. Their subschemas then take [`yyjson::property("key", s...)`](api-annotations.md#yyjsonproperty) and [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired), with the JSON keys of the fields. They also take the keywords of an object, such as `yyjson::additional_properties(false)` and `yyjson::min_properties`. A field of `yyjson::value` or `yyjson::object` takes such subschemas too. A struct with `yyjson::transparent` or `yyjson::as_array` does not take them.
*   `yyjson::field` and `yyjson::required` without a call are compile errors in a subschema.

See [Combine constraints](rules-conditions.md#combining-constraints) and [Conditions between fields](rules-conditions.md#conditions-between-fields).

`yyjson::any_of` constrains a value. To choose the type of a value by constraints, use [`yyjson::any_of_variant`](api-utilities.md#yyjsonany_of_variant-yyjsonalt) or [`yyjson::one_of_variant`](api-utilities.md#yyjsonone_of_variant). The setting `yyjson::one_of` and `yyjson::one_of_variant` differ for a field that the object leaves out and for a subschema that another subschema contains. See [Exactly one alternative](rules-variants.md#exactly-one-alternative).

```cpp
struct Contact
{
    std::optional<std::string> email;
    std::optional<std::string> phone;
};

template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::one_of(yyjson::required("email"), yyjson::required("phone")));

yyjson::read<Contact>(R"({})");
// throws yyjson::bad_cast: the object has all the keys of none of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["email"], ["phone"]
```

## `yyjson::dependent_required`

```cpp
template <std::size_t N>
consteval auto dependent_required(std::string_view key, const std::string_view (&keys)[N]);
```

*   `yyjson::dependent_required("k", {"m", ...})` rejects an object that has the key `k` and not all the keys `m`.
*   It is a setting of a struct for `yyjson::annotate`, or an annotation of the type under C++26. The strings are the JSON keys of the fields. A struct can have more than one of them.
*   The subschemas of the conditions of a struct take it too. So does a field that holds a struct, for the keys of that struct. See [Object constraints in conditions](rules-conditions.md#keywords-of-an-object-in-the-conditions).
*   A key that the struct cannot have is a compile error: a key that is not the key of a field or of `yyjson::adjacent_tag`, when the struct has no field of [`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys) or [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties). So are an empty list, a key given twice in the list, and the key `k` in its own list. A struct with `yyjson::transparent` or `yyjson::as_array` does not take it.
*   For a group of keys of which an object must have one, use [`yyjson::one_of` or `yyjson::any_of`](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) of [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired), such as `yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit"))`.

See [Keys that need other keys](rules-conditions.md#keys-that-need-other-keys).

## `yyjson::matches<T>`

Tests whether a DOM value can be converted to `T`.

```cpp
template <typename T>
inline constexpr matches_t<T> matches;

template <typename T>
struct matches_t
{
    template <typename Json>
    bool operator()(const Json& json) const;
};
```

`yyjson::matches<T>` is a setting of a `yyjson::value`, a `yyjson::array` or a `yyjson::object`, and of the subschemas of such a field. On a field of another type, it is a compile error. A value satisfies it when it reads as `T` under [`yyjson::strict`](api-options.md#read-policies). Of the policies of the read around it, only `yyjson::reject_unknown_keys` changes it: every struct that `T` reads then rejects a key that names none of its fields. `yyjson::matches<T>(json)` tells this for a JSON value. In a [user-defined caster](rules-casters.md#user-defined-casters) that a read calls, it uses `yyjson::reject_unknown_keys` of that read too. See [Test whether a DOM value converts to a type](rules-conditions.md#values-of-the-dom-that-read-as-a-type).

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};

auto doc = yyjson::read(R"({"x":1,"y":2})");
bool b = yyjson::matches<Point>(doc);  // -> true
```

## Schema metadata

These [metadata annotations](schema-customization.md#metadata) describe the type or field in the generated schema. In particular, `read_only` and `write_only` do not restrict access or omit fields at run time.

```cpp
consteval explicit title(std::string_view text);
consteval explicit description(std::string_view text);
inline constexpr deprecated_t deprecated{};
inline constexpr read_only_t read_only{};
inline constexpr write_only_t write_only{};
template <typename... Ss>
consteval examples_t<...> examples(const Ss&... texts);
```

*   `yyjson::title`, `yyjson::description`, `yyjson::deprecated`, `yyjson::read_only` and `yyjson::write_only` give `title`, `description`, `"deprecated": true`, `"readOnly": true` and `"writeOnly": true`.
*   `yyjson::examples` takes the JSON text of each example and gives `examples`. `yyjson::json_schema` throws `std::invalid_argument` when the read rejects an example.
*   In `yyjson::annotate`, they are settings of a struct, an enumeration, a variant and a type with a caster. They are also settings of [`yyjson::field`](api-annotations.md#yyjsonfield) and of an alternative of [`yyjson::alt`](api-utilities.md#yyjsonany_of_variant-yyjsonalt). On a field of `yyjson::extra_keys` or `yyjson::pattern_properties`, and in a subschema, they are a compile error.
*   With the reflection of C++26, they can also be written on a member, as `[[=yyjson::title("Name")]] std::string name;`. A member takes each of them once, in its annotations and in its `yyjson::field` together. Otherwise it is a compile error. So are `yyjson::schema` and `yyjson::schema_extend` on one member.
*   With the reflection of C++26, they can also be written on the declaration of a class or an enumeration, as `struct [[=yyjson::title("Box")]] Box`. A type takes each of them once, in its annotations and in `yyjson::annotate` together. Otherwise it is a compile error. So are `yyjson::schema` and `yyjson::schema_extend` on one type.

```cpp
template <>
inline constexpr auto yyjson::annotations<Price> = yyjson::annotate(
    yyjson::title("Price"), yyjson::field("legacy_code", yyjson::deprecated, yyjson::read_only),
    yyjson::field("currency", yyjson::examples(R"("USD")", R"("EUR")")));
```

## `yyjson::schema`, `yyjson::schema_extend`, `yyjson::schema_name`

See how to [rename a C++ type without changing its public schema name](schema-export.md#keep-a-public-schema-name-stable).

Use these settings to [replace, extend or name a generated schema](schema-customization.md#declared-schemas). They do not affect data binding.

```cpp
struct schema
{
    struct directions
    {
        std::string_view read = {};
        std::string_view write = {};
    };
    consteval explicit schema(std::string_view text);
    consteval explicit schema(directions d);
};
consteval explicit schema_extend(std::string_view text);
consteval explicit schema_name(std::string_view text);
```

*   `yyjson::schema(text)` replaces the generated schema in both directions. `yyjson::schema({.read = ..., .write = ...})` replaces it in each direction that has a text. The text is a JSON object or a boolean.
*   `yyjson::schema_extend(text)` adds the members of a JSON object to the generated schema. A member replaces the keyword of the same key.
*   On a field, `yyjson::schema` also replaces the generated `default`. `yyjson::schema_extend` keeps it, unless the text has a `default`.
*   A type, a field or an alternative takes `yyjson::schema` or `yyjson::schema_extend`, but not both. They are settings of a type in `yyjson::annotate`, of [`yyjson::field`](api-annotations.md#yyjsonfield) and of an alternative of `yyjson::alt`.
*   `yyjson::schema_name(text)` gives the name of a struct, an enumeration, a variant or a type with a caster in `$defs`. It is a setting of `yyjson::annotate`. With the reflection of C++26, it can also be written on the declaration of the type, as `struct [[=yyjson::schema_name("Box")]] Box`. A name that is empty or has a character other than `[A-Za-z0-9._-]` is a compile error.
*   The library does not check the text against the type. A schema that accepts more than the read is an [exception to the guarantees](schema-output.md#exceptions).

```cpp
template <>
inline constexpr auto yyjson::annotations<Rgb> = yyjson::annotate(
    yyjson::schema_name("Rgb"), yyjson::schema(R"({"type":"string","pattern":"^#[0-9a-f]{6}$"})"));
template <>
inline constexpr auto yyjson::annotations<Theme> =
    yyjson::annotate(yyjson::field("width", yyjson::schema_extend(R"({"maximum":200})")));
```

## `yyjson::pattern_matcher<>`, `yyjson::format_checker<>`

Specialize these templates to support regular expressions and formats that cpp-yyjson does not check itself.

```cpp
template <typename = void>
struct pattern_matcher;  // the program specializes pattern_matcher<>
template <typename = void>
struct format_checker;   // the program specializes format_checker<>
```

*   `pattern_matcher<>` is constructible from the `std::string_view` of a pattern. Its `const` call operator takes a `std::string_view` and returns whether the pattern matches somewhere in it. The format `regex` takes a string from which the constructor returns without an exception.
*   `format_checker<>` is constructible from the `std::string_view` of the name of a format. Its `const` call operator takes a `std::string_view` and returns whether the string has the format. It checks the formats that the library does not check.
*   Each pattern and each format constructs its engine once, on its first check. Every read on every thread then calls that engine.
*   A `yyjson::pattern` or a `yyjson::format_assertion` without the specialization that it needs is a compile error.

See [Pattern matcher](rules-formats.md#pattern-matcher) and [Formats](rules-formats.md#formats).

## `VISITABLE_STRUCT`

A macro that registers the fields of a struct or a class by name.

```cpp
VISITABLE_STRUCT(Class, entry...);  // each entry: member or (member, "key")
```

A registered type converts only the fields that the macro lists, and the registration takes precedence over the reflection. An entry `(member, "key")` gives the field the JSON key `key`. Write the macro at global namespace scope, for a default-initializable type. See [`VISITABLE_STRUCT`](rules-structs.md#visitable_struct).
