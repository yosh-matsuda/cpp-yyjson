# Constraint combinations and field dependencies { #combining-constraints-and-fields }

## Combine constraints { #combining-constraints }

Use `any_of` when several rules may match, and `one_of` when exactly one must match. In `Server`, a worker count of `6` fails `one_of`: it is divisible by **both** 2 and 3. The `ratio` field accepts any number in `[0,1]` or the special value `-1`.

Each operand is a *subschema*: a braced list of settings or a single setting without braces. A subschema can constrain a value, constrain its elements or nest another combinator. These five settings correspond to JSON Schema's `not`, `if`/`then`/`else`, `allOf`, `anyOf` and `oneOf`.

| Setting | Rejects a value | Message |
| --- | --- | --- |
| `yyjson::not_(s...)` | that satisfies all of `s` | `the value satisfies the subschema of not` |
| `yyjson::if_then_else(yyjson::if_(a...), yyjson::then(b...), yyjson::else_(c...))` | that satisfies `a` and not `b`, or that satisfies neither `a` nor `c` | `the value satisfies if and not then`, or `the value satisfies neither if nor else` |
| `yyjson::all_of(s...)` | that does not satisfy each subschema | `the value does not satisfy all the subschemas of allOf` |
| `yyjson::any_of(s...)` | that satisfies no subschema | `the value satisfies none of the subschemas of anyOf` |
| `yyjson::one_of(s...)` | that satisfies no subschema, or more than one | `the value satisfies none of the subschemas of oneOf`, or `the value satisfies more than one subschema of oneOf` |

```cpp
struct Server
{
    int port = 80;
    int workers = 1;
    double ratio = 0;
};
template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::field("port", yyjson::if_then_else(yyjson::if_(yyjson::minimum(1024)), yyjson::then(yyjson::maximum(49151)),
                                               yyjson::else_(yyjson::enum_(80, 443)))),
    yyjson::field("workers", yyjson::not_(yyjson::const_(0)),
                  yyjson::one_of(yyjson::multiple_of(2), yyjson::multiple_of(3))),
    yyjson::field("ratio", yyjson::any_of({yyjson::minimum(0), yyjson::maximum(1)}, yyjson::const_(-1))));

yyjson::read<Server>(R"({"port":81})");
// throws: the value satisfies neither if nor else at /port (line 1, column 9, pos 8); reading the key "port" of Server
yyjson::read<Server>(R"({"workers":6})");
// throws: the value satisfies more than one subschema of oneOf at /workers (line 1, column 12, pos 11); reading the key "workers" of Server
yyjson::read<Server>(R"({"ratio":2})");
// throws: the value satisfies none of the subschemas of anyOf at /ratio (line 1, column 10, pos 9); reading the key "ratio" of Server
```

*   `yyjson::if_then_else` can leave out `yyjson::then` or `yyjson::else_`. A part that it leaves out accepts every value.
*   A field can have each combinator more than once, and each one applies. The error is at the value that has the combinator.
*   `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of` take up to 16 subschemas.

## Test whether a DOM value converts to a type { #values-of-the-dom-that-read-as-a-type }

`Scene` keeps each shape as a DOM value but requires at least one shape that can be read as a `Point`. Use `yyjson::matches<T>` inside `yyjson::contains` or a combinator to test a `yyjson::value`, `yyjson::array` or `yyjson::object` against an existing type, much like a JSON Schema `$ref`.

The test uses [`yyjson::strict`](rules-policies.md#read-policies). Of the enclosing call's policies, only `yyjson::reject_unknown_keys` affects the test: it also applies to each struct read as part of `T`. A failed `matches` constraint reports `the value does not satisfy matches`; the enclosing `contains` can report that no element matched.

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};
template <>
inline constexpr auto yyjson::annotations<Point> =
    yyjson::annotate(yyjson::field("x", yyjson::required), yyjson::field("y", yyjson::required));

struct Scene
{
    std::vector<yyjson::value> shapes;
};
template <>
inline constexpr auto yyjson::annotations<Scene> =
    yyjson::annotate(yyjson::field("shapes", yyjson::contains(yyjson::matches<Point>)));

yyjson::read<Scene>(R"({"shapes":[1,{"x":1,"y":2}]})");  // -> accepted
yyjson::read<Scene>(R"({"shapes":[1,{"x":1}]})");
// throws: the array has no item that satisfies contains at /shapes (line 1, column 11, pos 10); reading the key "shapes" of Scene

auto doc = yyjson::read(R"({"x":1,"y":2})");
bool b = yyjson::matches<Point>(doc);  // -> true
```

*   `yyjson::matches<T>(json)` tells whether a JSON value reads as `T`.
*   For `bool`, `std::nullptr_t`, a number, a string and the types of the DOM, the kind of the value decides. For another type, the library reads the value into a `T` under `yyjson::strict`, and then discards it.
*   `yyjson::strict` does not reject unknown keys. Thus `yyjson::matches<Point>` accepts `{"x":1,"y":2,"z":3}`. Give `Point` the policy `yyjson::reject_unknown_keys`, make `Point` [closed](validation.md#closed-structs), or give the read around it `yyjson::reject_unknown_keys` to reject it.
*   `yyjson::matches<T>` on a field of another type is a compile error.

## Conditions between fields

`Contact` needs a name or an ID (possibly both), but exactly one of email and phone. `Shipment` needs a nonempty address for postal delivery. Put these conditions on the struct so the reader can consider several keys together.

Structs accept `yyjson::not_`, `yyjson::if_then_else`, `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of`. Within a subschema, distinguish **value** from **presence**:

*   `yyjson::property("key", s...)` constrains the value **if present**, like JSON Schema's `properties`.
*   `yyjson::required("key", ...)` requires the listed keys, like JSON Schema's `required`.

```cpp
struct Contact
{
    std::optional<std::string> name;
    std::optional<int> id;
    std::optional<std::string> email;
    std::optional<std::string> phone;
};
template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::any_of(yyjson::required("name"), yyjson::required("id")),
                     yyjson::one_of(yyjson::required("email"), yyjson::required("phone")));

struct Shipment
{
    std::string method;
    std::optional<std::string> address;
};
template <>
inline constexpr auto yyjson::annotations<Shipment> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("method", yyjson::const_("post"))),
    yyjson::then(yyjson::required("address"), yyjson::property("address", yyjson::min_length(1)))));

yyjson::read<Contact>(R"({"email":"a@example.com"})");
// throws: the object has all the keys of none of ["name"], ["id"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["name"], ["id"]
yyjson::read<Contact>(R"({"id":1,"email":"a","phone":"1"})");
// throws: the object has all the keys of more than one of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact with all the keys of more than one of ["email"], ["phone"]
yyjson::read<Shipment>(R"({"method":"post"})");
// throws: the required key "address" is missing (line 1, column 1, pos 0); reading the key "address" of Shipment, which yyjson::if_then_else requires
yyjson::read<Shipment>(R"({"method":"post","address":""})");
// throws: the value satisfies if and not then at /address (line 1, column 28, pos 27); reading the key "address" of Shipment
```

*   The key is the JSON key of the member, after a [`yyjson::rename`](rules-fields.md#json-keys).
*   A default in `T()` does not make a key present. An explicit `null` counts if the field can represent it, as with `yyjson::nullable`, a pointer or a `std::variant` containing `std::monostate`. Keywords for other JSON kinds accept that `null`, but `yyjson::const_`, `yyjson::enum_` and combinators can reject it. An optional that treats [`null` as omission](validation.md#null-in-a-stdoptional) also counts as missing here.
*   `yyjson::property` without `yyjson::required` accepts an object without the key. Thus `yyjson::not_(yyjson::property("a", yyjson::minimum(5)))` rejects `{}`. Add `yyjson::required("a")` to the subschema to reject only an object that has the key with such a value.
*   Each subschema of a `yyjson::one_of` or a `yyjson::any_of` can be one `yyjson::required("key", ...)`. Then the note gives the keys of the subschemas in their order, as in the example above.
*   `read_into` checks the keys of the text that it reads.
*   `merge_into` checks the conditions on the [merged object](rules-checks.md#how-constraints-are-checked). Thus the merged object keeps each field that the patch leaves out and that `yyjson::write` gives. It does not have a member with `null` in the patch. A keyword in a condition checks such a kept field on its value, as `yyjson::write` writes it. Thus `yyjson::min_items` counts the elements of a kept `std::set`.
*   The error of a condition is at the struct, with an empty path. The error of the value of a member is at the member.
*   A field of `yyjson::value` or `yyjson::object` takes such conditions too, for the members of its object. A value that is not an object satisfies them, as in JSON Schema.
*   `yyjson::field` and `yyjson::required` without a call are compile errors in a subschema. `yyjson::property` takes no `yyjson::rename`, `yyjson::skip`, `yyjson::adjacent_tag`, default or `yyjson::emit_defaults`. These are settings of a member, for `yyjson::field` outside the subschemas.

### Keys that need other keys

Use `required` for an unconditional requirement, `dependent_required` when one key triggers another, and `one_of` or `any_of` to choose among groups of keys:

*   `yyjson::required("id", "name")` on the struct: an object must have the keys `id` and `name`. It is the keyword `required` of JSON Schema, and the same as `yyjson::field("id", yyjson::required)` and `yyjson::field("name", yyjson::required)`.
*   `yyjson::dependent_required("card", {"address", "postal"})`: an object with the key `card` must also have the keys `address` and `postal`. It is the keyword `dependentRequired` of JSON Schema, and the same as `yyjson::if_then_else(yyjson::if_(yyjson::required("card")), yyjson::then(yyjson::required("address", "postal")))`.
*   `yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit"))`: an object must have all the keys of exactly one group. `yyjson::any_of` of `yyjson::required` needs all the keys of one group or more.

```cpp
struct Measure
{
    std::optional<std::string> env;
    std::optional<double> value;
    std::optional<std::string> unit;
};
template <>
inline constexpr auto yyjson::annotations<Measure> =
    yyjson::annotate(yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit")));

struct Billing
{
    std::optional<std::string> card;
    std::optional<std::string> address;
    std::optional<std::string> postal;
};
template <>
inline constexpr auto yyjson::annotations<Billing> =
    yyjson::annotate(yyjson::dependent_required("card", {"address", "postal"}));

yyjson::read<Measure>(R"({"value":1})");
// throws: the object has all the keys of none of ["env"], ["value", "unit"] (line 1, column 1, pos 0); reading Measure without all the keys of one of ["env"], ["value", "unit"]
yyjson::read<Measure>(R"({"env":"a","value":1,"unit":"m"})");
// throws: the object has all the keys of more than one of ["env"], ["value", "unit"] (line 1, column 1, pos 0); reading Measure with all the keys of more than one of ["env"], ["value", "unit"]
yyjson::read<Billing>(R"({"card":"c","postal":"1"})");
// throws: the object has "card" but does not have all required keys ["address", "postal"] (line 1, column 1, pos 0); reading the key "address" of Billing, which yyjson::dependent_required requires
```

*   The strings are the keys that the struct can write, as for [`yyjson::property`](#keywords-of-an-object-at-a-field). These are the JSON keys of the fields, after [`yyjson::rename`](rules-fields.md#json-keys), and the keys of the tags. A struct with a field of `yyjson::extra_keys` or `yyjson::pattern_properties` can write any key. Another string is a compile error. A [skipped field](rules-fields.md#skipped-fields) has no key.
*   The same [presence rules](#conditions-between-fields) apply to `read_into` and `merge_into`. For example, `null` counts as missing for a `std::optional<int>` field on a fresh read, but as present for `yyjson::nullable<int>`.
*   For `yyjson::any_of` of `yyjson::required` without the keys of a group, the note is the same as for `yyjson::one_of`. The note gives the groups in their order.
*   A struct can have more than one of these settings and the other conditions. The object must satisfy all of them. The read checks them in the order of `yyjson::annotate`, after the keys, the number of members and the values of the fields.
*   An empty list of keys is a compile error. So is a key given twice in one list or in one `yyjson::required`, and `yyjson::dependent_required` that lists its own key. Two groups can share a key.
*   `yyjson::required("key", ...)` on the struct, or in its `yyjson::all_of`, on the key of a field with a default is a compile error, as `yyjson::field("member", yyjson::required, yyjson::default_)` is.
*   A struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) or [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) takes none of these settings. The subschemas of the conditions take them, as in [Object constraints in conditions](#keywords-of-an-object-in-the-conditions).
*   An ordinary write does not enforce key dependencies. It can omit a [default value](rules-fields.md#default-values-and-required-keys) even when a condition requires the key, producing JSON that fails on read. Use a `std::optional` without an explicit default to emit exactly the engaged values. For ordinary declared defaults, use `yyjson::emit_defaults` to retain the key. A [sentinel](rules-fields.md#sentinel-defaults) is always omitted from an object.

### Object constraints in conditions { #keywords-of-an-object-in-the-conditions }

In `Shape`, a circle must have `r` and cannot have `w`. Other shapes may have at most two members. Use `yyjson::additional_properties(false)`, `yyjson::min_properties(n)`, `yyjson::max_properties(n)` or `yyjson::property_names(s...)` in a branch to restrict the keys or their count only when that branch applies:

```cpp
struct Shape
{
    std::optional<std::string> kind;
    std::optional<double> r;
    std::optional<double> w;
};
template <>
inline constexpr auto yyjson::annotations<Shape> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("circle"))),
    yyjson::then(yyjson::property("kind"), yyjson::property("r"), yyjson::required("r"), yyjson::additional_properties(false)),
    yyjson::else_(yyjson::max_properties(2))));

yyjson::read<Shape>(R"({"kind":"circle","r":1,"w":2})");
// throws: the value satisfies if and not then at /w (line 1, column 28, pos 27); reading Shape in yyjson::if_then_else
yyjson::read<Shape>(R"({"kind":"square","r":1,"w":2})");
// throws: the value satisfies neither if nor else (line 1, column 1, pos 0); reading Shape in yyjson::if_then_else
```

*   `yyjson::additional_properties(false)` in a subschema accepts only the keys that `yyjson::property` names in the same subschema, and the keys of the [tags](rules-tags.md#tagged-variants). `yyjson::property("key")` without settings names a key and puts no other condition on it. `yyjson::required("key")` does not name a key for `yyjson::additional_properties(false)`, as in JSON Schema. Thus the example gives `yyjson::property("r")` together with `yyjson::required("r")`.
*   A subschema of `yyjson::all_of` of the struct with `yyjson::additional_properties(false)` must name with `yyjson::property` each key that the struct requires. These keys come from `yyjson::required("key", ...)` on the struct or in its `yyjson::all_of`, and from `yyjson::field("member", yyjson::required)`. Another subschema is a compile error, because no object satisfies it.
*   The count keywords count the members of the JSON object, as on the [struct](validation.md#the-number-of-members-of-a-struct). `yyjson::property_names` checks each key of the object, as on the [struct](validation.md#the-names-of-the-members-of-a-struct).
*   `merge_into` takes the members of the [merged object](rules-checks.md#how-constraints-are-checked), as for the other conditions.
*   A subschema checks the keys first: `yyjson::additional_properties(false)`, then `yyjson::property_names`, then the number of the members. It then checks the fields and its other conditions.
*   The message names the keyword of the combinator, and the note names the combinator of the struct. The error of a key has the path of the member of the key. The other errors have the path of the object.

### Object constraints on a field { #keywords-of-an-object-at-a-field }

Apply a rule at the point of use when the same type has different requirements in different fields. In `Path`, `start` accepts only `x` and requires it when `start` is present. Each member of `points` needs at least one property. Neither restriction changes the `Point` type elsewhere.

Fields, elements, map values and `std::variant` alternatives holding structs can use `yyjson::additional_properties(false)`, `yyjson::min_properties(n)`, `yyjson::max_properties(n)`, `yyjson::property_names(s...)`, `yyjson::property("key", s...)`, `yyjson::required("key", ...)`, `yyjson::dependent_required` and their combinators.

```cpp
struct Point
{
    std::optional<int> x;
    std::optional<int> y;
};
struct Path
{
    std::optional<Point> start;
    std::vector<Point> points;
};
template <>
inline constexpr auto yyjson::annotations<Path> = yyjson::annotate(
    yyjson::field("start", yyjson::property("x"), yyjson::required("x"), yyjson::additional_properties(false)),
    yyjson::field("points", yyjson::items(yyjson::min_properties(1))));

yyjson::read<Path>(R"({"start":{"x":1,"y":2}})");
// throws: the object has a key that additionalProperties does not allow at /start (line 1, column 10, pos 9); reading the key "start" of Path
yyjson::read<Path>(R"({"points":[{"x":1},{}]})");
// throws: the object has fewer properties than the minimum 1 at /points/1 (line 1, column 20, pos 19); reading an element of the value at the key "points" of Path
```

### Keys a rule can name { #which-keys-can-a-rule-name }

`yyjson::property`, `yyjson::required("key", ...)` and `yyjson::dependent_required` refer to **JSON keys**. The reader checks the input object; `yyjson::validate` checks the object the writer would produce. Naming a key the type cannot write is a compile error.

*   For a struct, use a field's JSON key after any rename, or the key of an [adjacent tag](rules-tags.md#adjacent-tag). A struct with [`extra_keys`](validation.md#keys-that-no-field-names) or [`pattern_properties`](validation.md#keys-that-a-pattern-matches) can write arbitrary keys.
*   For a `std::variant`, every struct alternative must be able to write the key. A rule on the variant can also name its [internal tag](rules-tags.md#internal-tag). A rule in the struct's own `yyjson::annotate` cannot rely on a tag supplied by an enclosing variant.

### Where to apply the rule

*   `yyjson::property` accepts only keywords that constrain a property's value. Passing `yyjson::field` or field settings such as `yyjson::rename`, `yyjson::skip`, `yyjson::adjacent_tag`, `yyjson::default_`, `yyjson::default_from` or `yyjson::emit_defaults` to it causes a compile error. Specify the field settings in the struct's `yyjson::annotate` instead.
*   In `yyjson::field("start", yyjson::required, yyjson::required("x"))`, the two settings apply to different objects. `yyjson::required` makes `Path` need the key `"start"`. `yyjson::required("x")` makes the object of `"start"` need the key `"x"`.
*   `yyjson::additional_properties(false)` with a key that only `yyjson::required` names, and not `yyjson::property`, is a compile error. No object satisfies both.
*   The object has a key as in the [conditions between fields](#conditions-between-fields). `read_into` checks the keys that it reads. `merge_into` checks the [merged object](rules-checks.md#how-constraints-are-checked) of the struct, with the values after the merge.
*   The error has the path of the struct. The message gives the keyword that fails, and not the key.
*   A struct without such settings at its position is read as before. With them, a read keeps the JSON object of the struct until it checks the settings.
*   `yyjson::additional_properties(false)` on a field that holds no struct is a compile error. A type that a [caster reads](rules-constraints.md#values-that-a-caster-reads) is an exception. A map takes `yyjson::additional_properties(s...)` with the settings of its values.
