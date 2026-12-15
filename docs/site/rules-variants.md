# Variant selection

## Untagged variants

A `std::variant` is read by trying its alternatives, unless a member of the JSON object names the alternative, as in a [tagged variant](rules-tags.md#tagged-variants).

For a number, string, boolean, array or `null`, the first alternative that accepts the value wins, in template argument order. Objects can give matching structs priority, as [described below](#how-object-keys-affect-selection).

`read<T>` and a DOM `cast<T>` skip impossible conversions, such as a number to `std::vector<double>`. A user-defined `from_json` always gets a chance. When there are more alternatives to try, the reader can also rule out a candidate before converting its contents:

*   A struct member has a JSON kind the field cannot read, such as a string for `int`.
*   A tuple or `std::array` has the wrong number of elements.
*   The input array exceeds a range's [fixed capacity](conversions.md#values-that-do-not-convert).

If a candidate throws `yyjson::bad_cast`, the reader tries the next one. Other exceptions, including `std::bad_alloc` and exceptions of your own, propagate to the caller.

### When no alternative matches

The reader throws `yyjson::bad_cast` with the message `no alternative accepts the value`. `what()` gives the location of the variant, then lists the reasons in template argument order. For example, suppose `Point` has an `int x` member. Reading `{"x":"a"}` as `std::variant<int, Point>` gives two reasons:

*   `alternative 0 (int): expected an integer, got an object`
*   `alternative 1 (Point) at /x: expected an integer, got a string (reading int)`

`/x` is a JSON Pointer relative to the alternative, not the entire input. For a nested variant `V`, the outer diagnostic includes only its message and `(reading V)`, not another list of alternatives.

### How object keys affect selection

A JSON object is read in three steps when the variant has a struct read by the [compile-time reflection](rules-structs.md#reflection) or `VISITABLE_STRUCT` and another alternative that reads objects:

1.  The candidates are the structs that pass these checks:
    *   The object has all the keys that the struct requires. A struct requires the keys of its fields that have no default, as [Default values and required keys](rules-fields.md#default-values-and-required-keys) defines. Thus a `std::optional` field and a field with `yyjson::default_` are not required.
    *   A struct that requires no keys needs at least one of its keys in the object.
    *   A closed struct takes all the keys of the object. A struct is closed when it has [`yyjson::additional_properties(false)`](validation.md#closed-structs) or `yyjson::reject_unknown_keys`, or when the read gives `yyjson::reject_unknown_keys`. Besides the keys of its fields, it takes the keys of its adjacent tags and the tag of an enclosing [internal tag](rules-tags.md#internal-tag). A struct with `yyjson::extra_keys` or `yyjson::pattern_properties` is never closed here.

    A renamed field counts by its JSON key, and a [skipped field](rules-fields.md#skipped-fields) has no key. A struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) has the keys of the struct in its field.
2.  The candidates are tried first: the one that has the most of its keys in the object first, and in the order of the template arguments among those with as many.
3.  Then the other alternatives are tried in the order of the template arguments.

A repeated key counts once when the read ranks the candidates. A candidate that does not read the object passes it to the next, as any alternative does. A struct with a user-defined caster or translator is not a candidate and is tried in step 3 with the others.

```cpp
struct Ok { int code; };
struct Err { int code; std::string msg; };
using Result = std::variant<Ok, Err>;

auto err = yyjson::read<Result>(R"({"code":1,"msg":"x"})");
auto ok = yyjson::read<Result>(R"({"code":1})");
auto other = yyjson::read<Result>(R"({"msg":"x"})");
```

| JSON | Result | Reason |
| --- | --- | --- |
| `{"code":1,"msg":"x"}` | `Err{1, "x"}` | Both are candidates, and `Err` has more of its keys in the object. |
| `{"code":1}` | `Ok{1}` | `Err` lacks `msg`, so only `Ok` is a candidate. |
| `{"msg":"x"}` | `Ok{0}` | `Ok` has none of its keys in the object and `Err` lacks `code`, so there is no candidate. Step 3 reads the object as `Ok`, whose missing field keeps its value in `Ok()`. |

The required keys in step 1 determine which structs the reader tries first. In step 3, the reader can still try a struct even if a required key is missing. The corresponding field keeps its value from `T()`. An explicit [`yyjson::required`](rules-fields.md#default-values-and-required-keys) on that field makes the read fail.

Steps 1 and 2 can change which alternative the reader selects, but not which inputs the variant accepts. Step 3 still tries the remaining alternatives.

With [`yyjson::reject_missing_keys`](rules-policies.md#read-policies), or `yyjson::strict`, a struct rejects an object that lacks one of the keys that the struct requires. Step 3 still tries every alternative, so a map or a `yyjson::value` alternative still reads such an object. The read of `{"msg":"x"}` above throws `yyjson::bad_cast`, because `Result` has no such alternative.

Two cases need care:

*   A struct none of whose keys the object has, such as an empty struct, is not a candidate and keeps its place in the order, so an empty object is read as the first alternative that reads it.
*   A catch-all alternative, such as a map or a `yyjson::value`, placed before a struct of `std::optional` fields, holds every object that has none of the keys of the struct. Put catch-all alternatives last, or use a [tagged variant](rules-tags.md#tagged-variants) when objects must be told apart reliably.

Some orders of the alternatives hide a later alternative, because the earlier one reads every value that the later one reads:

| Variant | JSON | Index |
| --- | --- | --- |
| `std::variant<double, std::int64_t>` | `1` | 0 |
| `std::variant<std::int64_t, int>` | `1` | 0 |
| `std::variant<std::string, Color>`, with `Color` written by name | `"red"` | 0 |
| `std::variant<yyjson::value, int>` | `1` | 0 |

The read never gives the later alternative. Thus a write and a read change the `index()` of a variant that holds it. The library gives no warning and no error for such an order. Put the narrower alternative first, or use [`yyjson::any_of_variant`](#alternatives-with-constraints) with `yyjson::alt` and settings that tell the alternatives apart.

## Alternatives with constraints

`yyjson::any_of_variant<As...>` is a variant whose alternatives can have [constraints](rules-constraints.md#constraints), as `anyOf` of JSON Schema. Each template argument is a type `T` or `yyjson::alt<T, s...>`. The settings `s` are those that a field of `T` takes for its value. `yyjson::alt<T>` with no settings is `T`.

```cpp
using Id = yyjson::any_of_variant<
    yyjson::alt<int, yyjson::minimum(1)>,
    yyjson::alt<std::string, yyjson::min_length(1), yyjson::max_length(8)>>;

auto num = yyjson::read<Id>("7");          // -> holds the int 7, index() is 0
auto text = yyjson::read<Id>(R"("ab")");   // -> holds the std::string "ab", index() is 1
yyjson::read<Id>("0");
// throws yyjson::bad_cast: no alternative accepts the value (line 1, column 1, pos 0); reading
// yyjson::any_of_variant<int, std::__cxx11::basic_string<char>>: alternative 0 (int): the number is less than the
// minimum 1; alternative 1 (std::__cxx11::basic_string<char>): expected a string, got a number
```

`yyjson::any_of_variant<As...>` derives from the `std::variant` of the types of `As`, and has its constructors and assignments. `index()`, `std::get`, `std::holds_alternative` and `std::visit` work on it. Two alternatives can have the same type. Their indexes tell them apart, and `std::in_place_index` constructs a value of one of them.

A read uses the steps of an [untagged variant](#untagged-variants), with the same candidates in the same order. An alternative reads a JSON value only if the value converts to `T` and satisfies the settings of the alternative. If not, the next alternative tries the value. If no alternative reads the value, the read throws `yyjson::bad_cast` with the reason of each alternative, as for an [untagged variant](#untagged-variants). The reason of a setting that the value does not satisfy is the message of the setting, such as `the number is less than the minimum 1`. It has no path, also when the setting is about an element or a member. The note names the variant by the types of its alternatives, without their settings.

*   The settings of a struct alternative that apply to an object, such as `yyjson::min_properties`, check the keys of the JSON object. They check them after the struct reads the object.
*   `yyjson::property(k, s...)` in an alternative constrains the member `k` of the object, as for [a field that holds a struct](rules-conditions.md#keywords-of-an-object-at-a-field). Its settings `s` are the settings of the value of that member. `yyjson::required(k, ...)` in an alternative needs the keys. `T` takes them where a field of `T` takes them: `T` is a struct, `yyjson::value`, `yyjson::object` or a `std::variant` whose struct alternatives have the key `k`. Thus a member with a constant can choose the alternative:

    ```cpp
    struct Shape
    {
        std::string kind;
        double size = 0;
    };
    using Shapes = yyjson::any_of_variant<yyjson::alt<Shape, yyjson::property("kind", yyjson::const_("circle"))>,
                                          yyjson::alt<Shape, yyjson::property("kind", yyjson::const_("square"))>>;

    yyjson::read<Shapes>(R"({"kind":"square","size":2})").index();  // -> 1
    ```

*   `yyjson::additional_properties(false)` in an alternative accepts only the keys that `yyjson::property` names in the same alternative, and the keys of the tags. With a key that only `yyjson::required` names, it is a compile error. It also makes the struct closed in step 1, with the same keys.
*   Two alternatives of the same type can read the same value. Then the read gives the first of them. A value written from one alternative can thus read back as an earlier one:

    ```cpp
    using Count = yyjson::any_of_variant<int, yyjson::alt<int, yyjson::minimum(0)>>;
    auto json = yyjson::write(Count(std::in_place_index<1>, 5));  // -> 5
    yyjson::read<Count>(json).index();                            // -> 0
    ```

*   `yyjson::read_into` and `yyjson::merge_into` replace the whole value, as for an untagged `std::variant`.
*   `yyjson::write` and the DOM write the alternative that the value holds. They do not check its settings.

The settings are template arguments. Before C++26, some settings cannot be template arguments:

*   A setting made from a `std::string_view` variable, such as `yyjson::pattern(regex)`.
*   `yyjson::dependent_required`. It keeps pointers to its strings.

Give a pointer to a `constexpr` variable that holds such a setting instead: `yyjson::alt<std::string, &id_pattern>`. Other settings made from string literals are template arguments, such as `yyjson::pattern("^a")`, `yyjson::const_("a")`, `yyjson::property("key", ...)` and `yyjson::required("key")`.

These are compile errors:

*   `yyjson::alt` at any position other than a template argument of `yyjson::any_of_variant` or `yyjson::one_of_variant`, and `yyjson::alt` in `yyjson::alt`.
*   `yyjson::field`, and a setting of the key of a field, such as `yyjson::required` without a call, in `yyjson::alt`.
*   A setting that declares a member, such as `yyjson::rename`, in `yyjson::property`.
*   `yyjson::property` or `yyjson::required(k, ...)` in an alternative where a field of `T` does not take it. An example is a key that a struct `T` cannot write.
*   A setting that is a compile error at a field of `T`. Examples are a constraint of a JSON kind that `T` does not write, and settings that leave no value to read.
*   [`yyjson::internal_tag` and `yyjson::adjacent_tag`](rules-tags.md#tagged-variants) on a `yyjson::any_of_variant`.

The setting [`yyjson::any_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) is a different feature. It constrains the value of one field with subschemas, and does not choose a type.

## Exactly one alternative

`yyjson::one_of_variant<As...>` is a variant of the same template arguments as `yyjson::any_of_variant`, as `oneOf` of JSON Schema. A JSON value must match exactly one alternative. The type, its storage, `yyjson::alt`, the write, `yyjson::read_into` and `yyjson::merge_into` are the same as for `yyjson::any_of_variant`.

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};
struct Box
{
    int x = 0;
    int z = 0;
};
using Shape = yyjson::one_of_variant<Point, Box>;

yyjson::read<Shape>(R"({"x":1,"y":2})").index();  // -> 0: Box has no "z"
yyjson::read<Shape>(R"({"x":1,"y":2,"z":3})");
// throws yyjson::bad_cast: the value matches more than one alternative ... the alternatives 0 and 1 match
```

A read counts the alternatives that match the JSON value. The schema of the type decides the count. Of the policies of the call, only `yyjson::reject_unknown_keys` changes it:

*   An alternative matches if it reads the value under `yyjson::reject_missing_keys`, `yyjson::reject_null_as_missing` and its own policies, and the value satisfies its settings. Thus a field without a default must be in the object. A struct that takes other keys matches an object with more keys.
*   A set that the schema gives `uniqueItems`, such as `std::set<int>`, does not match an array with a repeated element. A repeated key does not change the count, because no keyword of a schema rejects it.
*   When the call gives `yyjson::reject_unknown_keys`, the alternatives are also read under it. Every struct that they read is then closed, also the structs in their fields. A struct with `yyjson::extra_keys` or `yyjson::pattern_properties` still takes other keys. Thus a struct does not match an object with a key that names none of its fields.
*   If exactly one alternative matches, the read gives that alternative. The read then applies the policies of the call to it, and throws `yyjson::bad_cast` if they reject the value.
*   If no alternative matches, the read throws `yyjson::bad_cast` with `no alternative accepts the value` and the reason of each alternative. Each reason comes from a read under the policies that count the matches. If two alternatives match, the read throws `yyjson::bad_cast` with `the value matches more than one alternative`, and the note gives the indexes of the two.

A struct can match an object that has none of its keys, if all its fields have defaults:

```cpp
struct Named
{
    std::optional<std::string> name;
};
struct Sized
{
    int size = 0;
};
yyjson::read<yyjson::one_of_variant<Named, Sized>>(R"({"size":1})");  // throws: Named matches too
```

### When the compiler can rule out a unique match

If every input accepted by one alternative also matches another, the first can never match alone. The library reports a compile error when it can prove this while instantiating a read or write. Examples include `yyjson::one_of_variant<int, double>` and two alternatives with identical types and settings.

For structs, the overlap must hold both with and without `reject_unknown_keys`. In the `Point` and `Box` example, replace `Box::z` with `std::optional<int> y`. Every valid `Point` now matches `Box`, so the conversion fails to compile. In contrast, if `Point` has only `x` and `Box` keeps `x` and `z`, `{"x":1,"z":2}` matches only `Box` under `reject_unknown_keys`.

The comparison uses JSON kinds, numeric bounds, enumerated values, string lengths, array sizes and the keys and fields of structs. It cannot generally prove overlap for `pattern` or `multiple_of`, for elements of arrays and maps, or when the broader struct has additional settings.

The reader also skips an alternative known to be disjoint from the first match. For example, a closed struct cannot match an object that requires a key the struct rejects. An enclosing variant's internal tag is accepted and does not count as such a key.

```cpp
using Range = yyjson::one_of_variant<yyjson::alt<int, yyjson::minimum(0)>, yyjson::alt<int, yyjson::maximum(10)>>;
yyjson::read<Range>("-1").index();  // -> 1
yyjson::read<Range>("11").index();  // -> 0
yyjson::read<Range>("5");           // throws yyjson::bad_cast: 5 matches both alternatives
```

The setting [`yyjson::one_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) and `yyjson::one_of_variant` both give `oneOf` of JSON Schema. The [policies](rules-policies.md#read-policies) of the call, such as `yyjson::strict`, do not change which subschemas or alternatives match. The exception is `yyjson::reject_unknown_keys`, which closes every struct that an alternative or a `yyjson::matches<T>` reads. The two have two differences:

*   In a subschema of the setting, `yyjson::property("k", s...)` without `yyjson::required("k")` accepts an object without the key `"k"`, as `properties` of JSON Schema does. A struct alternative of `yyjson::one_of_variant` matches only an object with the key of each field without a [default](rules-fields.md#default-values-and-required-keys). Thus a plain read of an alternative alone can accept a value that the variant rejects:

    ```cpp
    yyjson::read<Point>(R"({"x":1})");  // -> Point{1, 0}
    yyjson::read<Shape>(R"({"x":1})");  // throws yyjson::bad_cast: Point has no "y", Box has no "z"
    ```

*   The setting takes a subschema that accepts only values that another subschema accepts. Such a subschema is never the only match. Thus `yyjson::one_of(yyjson::minimum(0), yyjson::minimum(5))` accepts 3 and rejects 7. In `yyjson::one_of_variant`, such an alternative is a compile error when the comparison proves it.
