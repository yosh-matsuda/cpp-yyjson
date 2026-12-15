# Field mapping and defaults

By default, a reflected struct becomes a JSON object with one key per field. Annotations let you keep the C++ layout while changing the JSON: use `rename` for a key such as `@context`, `transparent` for an ID written as a number, or `as_array` for a positional record such as `[2,"always"]`.

## Annotations

Specialize the variable template `yyjson::annotations<T>` before the first conversion of `T`. Pass type-wide settings directly to `yyjson::annotate(...)`. To configure one member, put its settings inside `yyjson::field("member", ...)`, using its **C++ name** even when the JSON key differs.

| Setting | Applies to | Effect | Described in |
| --- | --- | --- | --- |
| `yyjson::field("member", s...)` | a struct | gives the field `member` the settings `s...` below | [JSON keys](#json-keys) |
| `yyjson::rename("key")` | a field | reads and writes the field by the JSON key `key` | [JSON keys](#json-keys) |
| `yyjson::skip` | a field | leaves the field out of reading and writing | [Skipped fields](#skipped-fields) |
| `yyjson::required` | a field | requires the key even without `yyjson::strict` | [Default values and required keys](#default-values-and-required-keys) |
| `yyjson::default_`, `yyjson::default_from<f>` | a field, or a struct for `default_` | gives the field a default: its key may be left out, and a value equal to the default is not written | [Default values and required keys](#default-values-and-required-keys) |
| `yyjson::emit_defaults` | a field with a default | emits an ordinary default but still omits a sentinel in an object | [Default values and required keys](#default-values-and-required-keys) |
| the [constraints](rules-constraints.md#constraints), such as `yyjson::minimum(m)` and `yyjson::items(s...)` | a field | rejects a value that does not satisfy them | [Constraints](rules-constraints.md#constraints) |
| `yyjson::not_`, `yyjson::if_then_else`, `yyjson::all_of`, `yyjson::any_of`, `yyjson::one_of` | a field, or a struct | rejects a value, or an object of the struct, that does not satisfy the combined subschemas | [Combine constraints](rules-conditions.md#combining-constraints), [Conditions between fields](rules-conditions.md#conditions-between-fields) |
| `yyjson::property("key", s...)` | a struct, or a field that holds a struct | gives the settings `s` to the value of the key | [Constraints](rules-constraints.md#constraints), [Object constraints on a field](rules-conditions.md#keywords-of-an-object-at-a-field) |
| `yyjson::required("key", ...)`, `yyjson::dependent_required` | a struct, or a field that holds a struct | rejects an object of the struct without the keys that the setting needs | [Keys that need other keys](rules-conditions.md#keys-that-need-other-keys), [Object constraints on a field](rules-conditions.md#keywords-of-an-object-at-a-field) |
| `yyjson::extra_keys`, `yyjson::pattern_properties("regex")` | a map field of a struct | receives the keys that no field names, or the keys that the pattern matches | [Keys that no field names](validation.md#keys-that-no-field-names), [Keys that a pattern matches](validation.md#keys-that-a-pattern-matches) |
| `yyjson::additional_properties(false)`, `yyjson::min_properties(n)`, `yyjson::max_properties(n)`, `yyjson::property_names(s...)` | a struct | rejects an object of the struct with an unknown key, with too few or too many members, or with a key that does not satisfy `s` | [Closed structs](validation.md#closed-structs), [JSON object member counts](validation.md#the-number-of-members-of-a-struct), [JSON key names](validation.md#the-names-of-the-members-of-a-struct) |
| the [read policies](rules-policies.md#read-policies), such as `yyjson::reject_unknown_keys` | a struct | applies the policies to every read of the struct | [Specify read policies](rules-policies.md#giving-the-policies) |
| `yyjson::transparent` | a struct | reads and writes the struct as the value of its one field | [Represent a struct as a single value with `transparent`](#a-struct-as-the-value-of-its-field) |
| `yyjson::as_array` | a struct | reads and writes the struct as a JSON array of its fields | [A struct as a JSON array](#a-struct-as-a-json-array) |
| `yyjson::extra_items` | the last non-skipped field of a struct with `yyjson::as_array` | receives the elements after the fixed positions | [A struct as a JSON array](#a-struct-as-a-json-array) |
| `yyjson::items(false)`, `yyjson::min_items(n)` and the other settings of the whole array | a struct with `yyjson::as_array` | rejects an array with elements after the fields, or an array that does not satisfy the settings | [A struct as a JSON array](#a-struct-as-a-json-array) |
| `yyjson::adjacent_tag(key, ids)` | a `std::variant` field | selects the alternative using a sibling key | [Tagged variants](rules-tags.md#tagged-variants) |
| `yyjson::internal_tag(key, ids)` | a `std::variant` | selects the alternative using a key inside the variant's object | [Tagged variants](rules-tags.md#tagged-variants) |
| `yyjson::enum_format::...`, `yyjson::enumerator("name", s...)` | an enumeration | chooses names or integers, and renames enumerators | [Enumerations](rules-enums.md#formats-and-renamed-enumerators) |
| `yyjson::schema_name`, `yyjson::title` and the other metadata, `yyjson::schema`, `yyjson::schema_extend` | a type, a field | change only the [JSON Schema](json-schema.md) of the type, and no read or write | [Names of types](schema-customization.md#names-of-types), [Metadata](schema-customization.md#metadata), [Declared schemas](schema-customization.md#declared-schemas) |

With C++26 static reflection, the settings of a field can also be written on the member itself; see [C++26 annotations](#c26-annotations).

### JSON keys

`yyjson::rename` changes the key in both directions. For example, `@context` is not a valid C++ identifier, so `Project` stores it in `context`. The unannotated `name` field keeps its spelling:

```cpp
struct Project
{
    std::string context;
    std::string type;
    std::string name;
};

template <>
inline constexpr auto yyjson::annotations<Project> =
    yyjson::annotate(yyjson::field("context", yyjson::rename("@context")),
                     yyjson::field("type", yyjson::rename("@type")));

auto project = yyjson::read<Project>(R"({"@context":"https://schema.org","@type":"Project","name":"x"})");
// -> Project{.context = "https://schema.org", .type = "Project", .name = "x"}
auto json = yyjson::write(project);
// -> {"@context":"https://schema.org","@type":"Project","name":"x"}
```

The `VISITABLE_STRUCT` macro also takes the pairs in parentheses instead of a member name, as a shorthand for `yyjson::rename`:

```cpp
VISITABLE_STRUCT(Project, (context, "@context"), (type, "@type"), name);
```

*   A field that is not listed keeps its member name as the key.
*   Write the specialization `inline`, as above. It is a definition, so without `inline` a header that has it fails to link into more than one translation unit. Define it before the first use of the type.
*   The keys are used everywhere the field names are: by `cast`, `object(t)` and `value(t)`, and by `yyjson::read<T>` and `yyjson::write`. A JSON key is compared after unescaping, so `"\u0040context"` is read into `context` as well, and a key is escaped as the write flags require.
*   `yyjson::annotations` works both for a struct that the compile-time reflection converts and for one that the `VISITABLE_STRUCT` macro registers. For the latter, define the specialization before the macro, and give a field its key either by a pair in the macro or by `yyjson::field`, not by both.
*   The following fail to compile with a `static_assert`:
    *   a `yyjson::field` that names a member which does not exist or is not registered;
    *   a field renamed twice, or the same setting given twice to a field;
    *   two fields that end up with the same key.

### Skipped fields

Use `yyjson::skip` for state that belongs to the program, such as a callback. The reader and writer need no conversion for `on_change`:

```cpp
struct Task
{
    std::string name;
    std::function<void()> on_change;
};

template <>
inline constexpr auto yyjson::annotations<Task> = yyjson::annotate(yyjson::field("on_change", yyjson::skip));

auto json = yyjson::write(Task{"x", [] {}});
// -> {"name":"x"}
```

*   A skipped field is not written, and its key is ignored when reading, as an unknown key is. Another field may take its key.
*   A skipped field may have a type that cannot be converted, such as `std::function` or a pointer. A skipped `const` member does not make the struct unreadable.
*   A skipped field takes no other setting.
*   `yyjson::read<T>`, `cast<T>` and `read_into` leave a skipped field at its value in `T()`. `merge_into` keeps the value that the field has.
*   Reading still needs what the struct itself needs. `yyjson::read<T>` and `cast<T>` need a default constructible and movable `T`, and `read_into` and `merge_into` need a move-assignable one. A struct with a skipped `std::mutex` can therefore only be written, and one with a skipped `const` or reference member cannot be read by `read_into` or `merge_into`.
*   `VISITABLE_STRUCT` converts only the members that it lists: leave a member out of the macro instead. `yyjson::skip` on a struct that the macro registers fails to compile.

### Default values and required keys

An initializer such as `int limit = 20;` sets the C++ value in `T()`. By itself it does **not** make `limit` optional under `yyjson::strict`. Add `yyjson::default_` to let strict reads omit the key and to omit `20` from ordinary writes.

| Field declaration or setting | Value when the key is absent on a fresh read | Ordinary object output |
| --- | --- | --- |
| `std::optional<U>` without an explicit default annotation | Its value in `T()`, usually `std::nullopt` | Emit only when engaged |
| `yyjson::default_` | Its value in `T()` | Omit when equal to that value |
| `yyjson::default_from<f>` | `f()` | Omit when equal to `f()` |
| `yyjson::required` | Missing key is an error, even without a policy | Emit the field |

On a struct, `yyjson::default_` skips required fields, optional fields and fields with their own defaults. Renaming a field or adding a constraint does not exclude it. For a write-only struct without a default constructor, put `yyjson::default_from<f>` on the field instead. For `std::optional<U>`, `yyjson::nullable<U>`, smart pointers and `yyjson::indirect<U>`, `f` returns a `U`. Constructing `T()` does not call `f`.

#### Choose which defaults to write { #choosing-which-defaults-to-write }

In `Query`, `text` must be present. The reader supplies `limit` and `user` when missing, but the writer normally omits their default values. `version` also has a default, and its field-level `yyjson::emit_defaults` keeps it in the output:

```cpp
std::string guest() { return "guest"; }

struct Query
{
    std::string text;
    int limit = 20;
    std::string user;
    int version = 1;
    std::optional<std::string> cursor;
};

template <>
inline constexpr auto yyjson::annotations<Query> = yyjson::annotate(
    yyjson::field("text", yyjson::required), yyjson::field("limit", yyjson::default_),
    yyjson::field("user", yyjson::default_from<guest>), yyjson::field("version", yyjson::default_, yyjson::emit_defaults));

auto q = yyjson::read<Query>(R"({"text":"cpp"})", yyjson::strict);
// -> Query{.text = "cpp", .limit = 20, .user = "guest", .version = 1, .cursor = std::nullopt}
yyjson::write(q);
// -> {"text":"cpp","version":1}
yyjson::write(q, yyjson::emit_defaults);
// -> {"text":"cpp","limit":20,"user":"guest","version":1}
yyjson::read<Query>(R"({"limit":5})");
// throws yyjson::bad_cast: the required key "text" is missing ... reading the key "text" of Query
```

Passing `yyjson::emit_defaults` to `yyjson::write` includes ordinary defaults throughout the object tree. Neither form emits an empty `std::optional` or a [sentinel](#sentinel-defaults) in an object. The writer always emits a field holding an [`adjacent_tag`](rules-tags.md#tagged-variants) unless it equals a sentinel: the reader needs the tag alongside the value.

#### Missing keys and merge patches

*   `yyjson::read<T>`, `read_into` and `cast<T>` use the declared default for a missing key. `merge_into` preserves the current value for a missing key and resets the field to its default for `null`.
*   [`yyjson::strict`](rules-policies.md#read-policies) and `yyjson::reject_missing_keys` allow only fields with defaults to be absent. Without either policy, a field with no declared default keeps its value in `T()` unless marked `yyjson::required`.
*   A required field cannot have a default or be a `std::optional`. [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired) on the struct requires each named key.

#### Compare a field with its default { #comparing-a-field-with-its-default }

*   The library compares a field with its default as JSON Schema compares JSON values. Thus `-0.0` is equal to a default of `0.0`, and `write` leaves it out. To write the exact value, use `yyjson::emit_defaults`.
*   The library compares a type that a user-defined caster writes with `operator==` of the type. If the caster is `final`, the library compares the fields of the type instead, as version 2.2 did.
*   `f` of `default_from<f>` must give the same value each time that it is called. The library calls it once and keeps the value for the comparison.

#### Sentinel defaults

`Range::low` uses `-1` to mean “not supplied” even though an explicit lower bound must be nonnegative. With `yyjson::default_`, the reader accepts `{}` but rejects `{"low":-1}`. The writer omits the sentinel even when asked to emit defaults.

The library tests an explicit `yyjson::default_` or `yyjson::default_from<f>` once, on first comparison. A default is a sentinel if **any** of these tests fails:

1.  It satisfies the field's [constraints](rules-constraints.md#constraints).
2.  It can be written with `yyjson::emit_defaults` and no other flag.
3.  The result can be read with `yyjson::strict` and `yyjson::reject_unknown_keys`.

For example, infinity fails the second test even if a later call uses `yyjson::WriteFlag::AllowInfAndNan`.

```cpp
struct Range
{
    int low = -1;
    int high = 10;
};

template <>
inline constexpr auto yyjson::annotations<Range> = yyjson::annotate(
    yyjson::field("low", yyjson::default_, yyjson::minimum(0)), yyjson::field("high", yyjson::default_));

yyjson::write(Range(), yyjson::emit_defaults);
// -> {"high":10}
yyjson::read<Range>("{}", yyjson::strict);
// -> Range{.low = -1, .high = 10}
yyjson::validate(Range());
// does not throw
```

*   Neither `yyjson::min_properties` nor `yyjson::emit_defaults` forces the writer to emit a sentinel in an object. `yyjson::emit_defaults` produces no warning. In an [`as_array`](#a-struct-as-a-json-array) struct, an interior sentinel keeps its position.
*   A missing key restores the sentinel without checking it. `yyjson::validate` also skips the omitted object field.
*   The generated schema neither requires the key nor supplies a `default`.
*   An initializer alone never creates a sentinel. For example, an engaged `std::optional` without an explicit default annotation is written and validated normally.

#### Distinguish a missing key from null { #distinguishing-a-missing-key-from-null }

`yyjson::nullable<U>` accepts and emits `null` at any position. Its key has the same presence requirements as a field of type `U`. Wrap it in `std::optional` to preserve three states: absent, explicitly `null`, and present with a value. In `Profile`, `email` always has a key on output, but `age` can be absent:

```cpp
struct Profile
{
    std::string name;
    yyjson::nullable<std::string> email;
    std::optional<yyjson::nullable<int>> age;
};

yyjson::write(Profile{"Bob", std::nullopt, std::nullopt});
// -> {"name":"Bob","email":null}
yyjson::write(Profile{"Ann", "a@example.com", yyjson::nullable<int>()});
// -> {"name":"Ann","email":"a@example.com","age":null}
```

#### Invalid default and nullability settings

The compiler reports these combinations with a `static_assert`:

*   `yyjson::required` together with a default, two defaults on one field, and `yyjson::emit_defaults` on a field without a default.
*   a default or `yyjson::required` on a skipped field, on a field that `yyjson::adjacent_tag` tags, or on a transparent struct and its field.
*   `yyjson::nullable<std::optional<U>>` and `yyjson::nullable<yyjson::nullable<U>>`.

### Represent a struct as a single value with `transparent` { #a-struct-as-the-value-of-its-field }

`yyjson::transparent` lets C++ distinguish a `UserId` from other integers while keeping the JSON representation as `42`, not `{"value":42}`. The wrapper disappears wherever the type occurs:

```cpp
struct UserId
{
    std::int64_t value = 0;
};

template <>
inline constexpr auto yyjson::annotations<UserId> = yyjson::annotate(yyjson::transparent);

struct Order
{
    UserId buyer;
    std::vector<UserId> watchers;
    std::map<std::string, UserId> roles;
};

auto order = yyjson::read<Order>(R"({"buyer":42,"watchers":[7],"roles":{"admin":1}})");
// -> order.buyer.value == 42
auto json = yyjson::write(order);
// -> {"buyer":42,"watchers":[7],"roles":{"admin":1}}
```

A [translator](rules-casters.md#translator) to `std::int64_t` gives the same JSON, but it needs a caster specialization with two functions. `yyjson::transparent` needs only the annotation.

*   The struct has exactly one field that is not [skipped](#skipped-fields). When the struct is read, a skipped field keeps its value in `T()`.
*   The struct is the value of its field everywhere: as a field, an element, a value of a map, an alternative of a `std::variant` and the root. An untagged variant chooses the struct by the value of its field. An [internal tag](rules-tags.md#internal-tag) goes into the object of the field.
*   As the key of a map, the struct does not give a key of a JSON object. The map is written as an array of `[key, value]` pairs, as other maps whose keys are structs are. See [Conversions that may surprise](conversions.md#conversions-that-may-surprise).
*   Error paths omit the wrapper field. For example, a string in the **second** position of `watchers` would give `/watchers/1`, without a `/value` suffix.
*   `read_into` and `merge_into` read into the field. If the field is a struct or a map, `merge_into` keeps the members that the object leaves out.
*   When the struct is a field of another struct, a field of `std::optional<U>` in it follows the rules of a `std::optional` field. `U` must not be a pointer. An empty value leaves the key out, and `null` is read as a missing key. Elsewhere, `null` empties the field, and an empty value is written as `null`.
*   `yyjson::object(t)` takes the struct only when its field is written as an object. For other fields, such as an integer, it fails to compile.
*   `VISITABLE_STRUCT` registers such a struct too. Define the specialization before the macro.
*   The following fail to compile with a `static_assert`:
    *   `yyjson::transparent` given twice
    *   no field, or more than one field that is not skipped
    *   a setting on the field, such as `yyjson::rename` or `yyjson::adjacent_tag`. The field takes the [constraints](rules-constraints.md#constraints), which then apply to the struct at each position
    *   `yyjson::not_`, `yyjson::if_then_else`, `yyjson::all_of`, `yyjson::any_of` or `yyjson::one_of` on the struct, which has no keys of its own. Give them to the field
    *   `yyjson::additional_properties(false)`, `yyjson::min_properties`, `yyjson::max_properties` or `yyjson::property_names` on the struct. The struct or the map of the field can take them
    *   `yyjson::extra_keys` or `yyjson::pattern_properties` on the field. The struct of the field can take them
    *   `yyjson::property`, `yyjson::required("key", ...)` or `yyjson::dependent_required` on the struct. The struct of the field can take them

The field may hold the struct itself through a range, a map, a `yyjson::indirect`, a `std::unique_ptr`, a `std::shared_ptr` or a `std::variant`. Each level counts toward the limit of [Recursive types](rules-recursive.md#recursive-types):

```cpp
struct Expr
{
    std::variant<std::string, std::vector<Expr>> value;
};

template <>
inline constexpr auto yyjson::annotations<Expr> = yyjson::annotate(yyjson::transparent);

auto expr = yyjson::read<Expr>(R"(["add",["mul","x","y"],"z"])");
// -> an Expr of three Exprs: "add", ["mul","x","y"] and "z"
```

### A struct as a JSON array

Use `yyjson::as_array` for positional formats such as an ESLint rule. In `[2,"always"]`, index 0 is `level`, index 1 is `mode` and the trailing `limit` is absent. C++ code still uses named fields. Their declaration order determines the JSON positions, so reordering the fields changes the wire format.

```cpp
struct Rule
{
    int level = 0;
    std::optional<std::string> mode;
    std::optional<int> limit;
};

template <>
inline constexpr auto yyjson::annotations<Rule> =
    yyjson::annotate(yyjson::as_array, yyjson::field("level", yyjson::minimum(0)));

auto rule = yyjson::read<Rule>(R"([2,"always"])");
// -> Rule{2, "always", std::nullopt}
auto json = yyjson::write(rule);
// -> [2,"always"]
yyjson::read<Rule>("[-1]");
// throws: the number is less than the minimum 0 at /0 (line 1, column 2, pos 1); reading an element of Rule
```

A [`std::tuple`](rules-standard.md#standard-library-types) can also model a heterogeneous array, but it requires exactly one input element per tuple element.

#### Positions, missing elements and null

*   **Positions:** Number the fields from zero in declaration order. A [skipped field](#skipped-fields) consumes no position and retains its value in `T()`.
*   **Missing elements:** An array can end before the last fields. A field whose element is missing follows the rules of a missing key. It keeps its value in `T()`, or gets its [default](#default-values-and-required-keys). `yyjson::reject_missing_keys` and `yyjson::strict` reject a missing element of a field without a default, and `yyjson::required` rejects a missing element always. The message is `a required element is missing`, and the note names the element and its field, as in `reading the field "level" of Rule from the element 0`.
*   **`null`:** An object can leave out a key, but an array cannot leave out an element before a later one. Thus `null` at the element of a field that cannot hold `null` is an error in every read, also without `yyjson::reject_null_as_missing`. `yyjson::read<Rule>(R"([2,"always",null])")` throws `the value must not be null at /2 (line 1, column 13, pos 12); reading std::optional<int>`. A field of a type that holds `null` reads it as its value. These types are `yyjson::nullable<U>`, a smart pointer, a `std::variant` with `std::monostate` and a `std::optional` of one of them. An element of the field of `yyjson::extra_items` reads `null` as an element of a range does. Thus a `std::optional<U>` element reads it as `std::nullopt`.

#### Ignore, reject or collect extra elements { #ignoring-rejecting-or-collecting-extra-elements }

*   **Ignore:** Extra elements are ignored by default, even under `yyjson::strict`.
*   **Reject:** Pass `yyjson::reject_unknown_keys` for one call or declare `yyjson::items(false)` on the struct for every read. The latter corresponds to `items: false` in JSON Schema. The error `the array has an element that is not allowed` points to the first extra index, `/3` for `Rule`.
*   **Collect:** Put `yyjson::extra_items` on the last non-skipped field. It must be a range with `push_back` and `clear`, such as `std::vector<double>` or `std::vector<yyjson::value>`. The writer appends its elements after the fixed positions. Use `yyjson::items(settings...)` on the range to constrain each element. In `Series` the tail contains measurements; in `Node` it contains child nodes:

    ```cpp
    struct Series
    {
        std::string label;
        std::vector<double> values;
    };

    template <>
    inline constexpr auto yyjson::annotations<Series> = yyjson::annotate(
        yyjson::as_array, yyjson::field("values", yyjson::extra_items, yyjson::items(yyjson::minimum(0))));

    auto series = yyjson::read<Series>(R"(["cpu",0.5,0.75])");
    // -> Series{"cpu", {0.5, 0.75}}
    yyjson::read<Series>(R"(["cpu",0.5,-1])");
    // throws: the number is less than the minimum 0 at /2 (line 1, column 12, pos 11); reading an element of Series

    struct Node
    {
        std::string name;
        std::vector<Node> children;
    };

    template <>
    inline constexpr auto yyjson::annotations<Node> =
        yyjson::annotate(yyjson::as_array, yyjson::field("children", yyjson::extra_items));

    auto tree = yyjson::read<Node>(R"(["a",["b"],["c",["d"]]])");
    // -> tree.children.size() == 2
    ```

A [fixed-capacity](conversions.md#values-that-do-not-convert) range limits the array to the number of fixed positions plus the range capacity. The schema reports this as `maxItems`. With one fixed position and capacity 2, a longer input fails with `expected an array of at most 3 elements` and the note `reading T`.

#### Trailing and interior array elements on output { #writing-trailing-and-interior-positions }

*   **Trailing omissions:** The writer omits consecutive trailing fields that hold an empty `std::optional` or equal their declared [sentinel](#sentinel-defaults). `yyjson::emit_defaults` does not change this rule. The writer keeps every other default. For example, with a sentinel of `-1`, it writes `{1, -1, std::nullopt}` as `[1]`.
*   **Interior positions:** When a later field has a value, the writer keeps an earlier sentinel at its index. For example, it writes `{1, -1, 7}` as `[1,-1,7]`. If the field requires a nonnegative value, validation rejects `-1` at `/1`. An empty optional before a written element throws `yyjson::write_error`. Elements of `yyjson::extra_items` count as later elements.
*   **Explicit null:** To write `null`, use `yyjson::nullable<U>`. A smart pointer and a `std::variant` with `std::monostate` can also write `null`. A trailing `std::optional<yyjson::nullable<int>>` writes no element when empty. When it holds an empty `yyjson::nullable<int>`, it writes `null`.

#### Constraints on the whole array

After reading the fields, the reader applies `yyjson::min_items(n)`, `yyjson::max_items(n)`, `yyjson::unique_items`, `yyjson::contains(settings...)`, `yyjson::min_contains(n)` and `yyjson::max_contains(n)`. The corresponding JSON Schema keywords are `minItems`, `maxItems`, `uniqueItems`, `contains`, `minContains` and `maxContains` alongside `prefixItems`.

*   **Errors:** The [constraint message](rules-constraints.md#constraints) generally points to the struct with the note `reading T`. For `yyjson::unique_items`, `the item is equal to an earlier item` points to the later duplicate.
*   **Counts:** Only actual JSON elements count. An omitted position contributes nothing even if the field gets a default. A `null` counts and supplies the value its field reads, such as an empty `yyjson::nullable<U>`. Even ignored trailing elements count toward `yyjson::min_items` and `yyjson::max_items`:

    ```cpp
    struct Banner
    {
        std::string name;
        std::optional<std::string> tag;
        std::vector<std::string> rest;
    };

    template <>
    inline constexpr auto yyjson::annotations<Banner> =
        yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::min_items(2));

    yyjson::read<Banner>(R"(["kk","a"])");  // -> accepted
    yyjson::read<Banner>(R"(["kk"])");
    // throws: the array has fewer items than the minimum 2 (line 1, column 1, pos 0); reading Banner

    struct Ranks
    {
        int a = 0;
        int b = 0;
        std::vector<int> rest;
    };

    template <>
    inline constexpr auto yyjson::annotations<Ranks> =
        yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::unique_items);

    yyjson::read<Ranks>("[0]");  // -> accepted
    yyjson::read<Ranks>("[1,2,1]");
    // throws: the item is equal to an earlier item at /2 (line 1, column 6, pos 5); reading an element of Ranks
    ```

    `["kk","a"]` meets the two-element minimum. `[0]` gives `Ranks{0, 0, {}}`, but only the first zero came from the input. There is no duplicate.

*   **Combinations:** Use these settings in `yyjson::not_`, `yyjson::if_then_else`, `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of`. For example, `yyjson::annotate(yyjson::as_array, yyjson::not_(yyjson::min_items(3)))` rejects arrays with three or more elements on every read.

*   **Nested arrays:** An enclosing struct can constrain the field directly, as in `yyjson::field("p", yyjson::min_items(2))`, or use `yyjson::items` and related settings to constrain elements, map values and alternatives. Errors then identify the field and its path.
*   **Checks that need every element:** `yyjson::unique_items`, `yyjson::contains`, `yyjson::min_contains` and `yyjson::max_contains` require either `yyjson::extra_items` or `yyjson::items(false)`, even when declared on an enclosing field. `unique_items` compares JSON values across C++ types. In `contains`, a kind-specific keyword accepts other JSON kinds, but a keyword applicable to no position fails to compile.

#### Error paths and replacement semantics

*   **Errors:** The note of a constraint error about the value of a field names it as an element of the struct, as `reading an element of Rule` above. The JSON array has no key for a field, so the note does not name the field. This applies also to an element of the field of `yyjson::extra_items`, as `reading an element of Series` above. The note of a type error names the type of the field, as in `reading int`. The path is the index of the element, such as `/0` above and `/rules/1/0` for the struct in the element 1 of a field `rules`. A JSON value that is not an array, such as an object, throws `expected an array, got an object`.
*   **Where it applies:** The struct is an array everywhere: as a field of another struct, an element, a value of a map, an alternative of a `std::variant` and the root. An untagged `std::variant` chooses it for a JSON array, as it chooses a `std::vector`. `read_into` and `merge_into` read the whole array into the struct. `merge_into` does not merge an array into the fields that the struct has: `yyjson::merge_into("[7]", point)` gives `Point{7, 0}` when `point` was `Point{5, 6}`.

#### Valid and invalid array annotations

*   **Allowed settings:** Fields accept [constraints](rules-constraints.md#constraints), `yyjson::required`, `yyjson::default_`, `yyjson::default_from<f>` and `yyjson::skip`. The struct accepts [read policies](rules-policies.md#read-policies), `yyjson::items(false)`, whole-array constraints and their combinators. `VISITABLE_STRUCT` can also register an array-shaped struct.
*   The following fail to compile with a `static_assert`:
    *   `yyjson::as_array` given twice, or together with `yyjson::transparent`.
    *   `yyjson::rename`, a `(member, "key")` pair or `yyjson::adjacent_tag` on a field, because the elements have no keys.
    *   `yyjson::items(settings...)` and `yyjson::prefix_items` on the struct or on a field of its type, also in the subschemas of `yyjson::not_`, `yyjson::if_then_else`, `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of`. The fields and `yyjson::extra_items` give the settings of the elements.
    *   The bounds, the lengths and the other keywords of a number or a string on the struct, also in the subschemas of the combinators. The struct is a JSON array.
    *   `yyjson::additional_properties(false)`, `yyjson::min_properties`, `yyjson::max_properties`, `yyjson::property_names`, `yyjson::property`, `yyjson::required("key", ...)` or `yyjson::dependent_required` on the struct, or `yyjson::extra_keys` or `yyjson::pattern_properties` on a field, because the elements have no keys. The subschemas of the combinators on the struct cannot have them either. Use `yyjson::items(false)` to reject the elements after the fields, and `yyjson::extra_items` to receive them.
    *   A field that can be empty, such as a `std::optional`, before a non-omittable field without a declared default. Skipped fields and `yyjson::extra_items` do not count.
    *   `yyjson::unique_items`, `yyjson::contains`, `yyjson::min_contains` or `yyjson::max_contains` on a struct without a field of `yyjson::extra_items` and without `yyjson::items(false)`. A field of the type of such a struct cannot take them either.
    *   A constraint of the whole array that no array of the struct can satisfy. With `yyjson::items(false)`, `yyjson::min_items` cannot be greater than the number of fields. With a fixed-capacity `extra_items` field, `min_items` cannot exceed the number of positions plus that capacity. `yyjson::max_items` cannot be less than the number of fields up to the last one that every array must have.
    *   `yyjson::items(false)` or the settings of the whole array on a struct without `yyjson::as_array`, and `yyjson::items(false)` given twice.
    *   `yyjson::extra_items` on a field of a struct without `yyjson::as_array`, on two fields, or on a field other than the last one that is not skipped.
    *   `yyjson::extra_items` together with `yyjson::items(false)` on the struct, or together with another setting than `yyjson::items(settings...)`.

### C++26 annotations

With C++26 static reflection (for example, GCC 16 with `-std=c++26 -freflection`), you can put an [annotation](https://wg21.link/p3394) directly on the member it describes. In `Project`, the JSON names sit beside the C++ names, and `skip` excludes the callback:

```cpp
struct Project
{
    [[=yyjson::rename("@context")]] std::string context;
    [[=yyjson::rename("@type")]] std::string type;
    std::string name;
    [[=yyjson::skip]] std::function<void()> on_change;
};

auto project = yyjson::read<Project>(R"({"@context":"https://schema.org","@type":"Project","name":"x"})");
auto json = yyjson::write(project);
// -> {"@context":"https://schema.org","@type":"Project","name":"x"}
```

#### Where to put each setting

Any setting accepted by `yyjson::field("member", ...)` has the same meaning on the member itself. This includes `[[=yyjson::adjacent_tag(key, ids)]]`, `[[=yyjson::extra_items]]`, `[[=yyjson::extra_keys]]`, `[[=yyjson::pattern_properties("regex")]]`, [constraints](rules-constraints.md#constraints) such as `[[=yyjson::minimum(0)]]` and `[[=yyjson::items(yyjson::maximum(9))]]`, and [schema metadata](api-constraints.md#schema-metadata) such as `[[=yyjson::title("Name")]]`.

*   You can combine member annotations with a `yyjson::annotations` specialization. Assigning the same setting twice to a field fails to compile.
*   On the struct itself, `yyjson::transparent`, `yyjson::default_`, `yyjson::additional_properties(false)`, `yyjson::min_properties`, `yyjson::max_properties`, `yyjson::property_names` and the [read policies](rules-policies.md#read-policies) are read, as in `struct [[=yyjson::transparent]] UserId { ... };`. So are `yyjson::as_array`, `yyjson::items(false)`, the settings of the whole array and the [conditions between fields](rules-conditions.md#conditions-between-fields), with `yyjson::property`, `yyjson::required("key", ...)` and `yyjson::dependent_required`. On a member, the keywords of an object apply to the struct that the member holds, as at [a field that holds a struct](rules-conditions.md#keywords-of-an-object-at-a-field).
*   A setting of a type on a member fails to compile, as in `[[=yyjson::strict]] Address address;`. This includes `yyjson::transparent`, `yyjson::as_array`, `yyjson::items(false)`, the read policies, `yyjson::schema_name`, `yyjson::enum_format`, `yyjson::internal_tag` and `yyjson::field`. Annotate the type of the member instead. A setting of a member on the struct fails to compile too: `yyjson::rename`, `yyjson::skip`, `yyjson::required` without a call, `yyjson::default_from`, `yyjson::emit_defaults`, `yyjson::extra_items`, `yyjson::extra_keys`, `yyjson::pattern_properties` and `yyjson::adjacent_tag`. `yyjson::default_` is valid on both.
*   On the declaration of a class or an enumeration, the [schema metadata](api-constraints.md#schema-metadata) and `yyjson::schema_name` have the same meaning as in `yyjson::annotate`, as in `struct [[=yyjson::title("Address")]] Address { ... };`. A type takes each of them once, in its annotations and in `yyjson::annotate` together. On a struct, `yyjson::enum_format`, `yyjson::enumerator` and `yyjson::internal_tag` fail to compile.

#### Require a member and a nested key { #requiring-a-member-and-a-nested-key }

On `Customer::address`, `yyjson::required` requires the `address` key in the customer. `yyjson::required("zip")` requires `zip` inside that address. `yyjson::property("zip", yyjson::min_length(5))` then requires at least five code points in the ZIP code:

```cpp
struct Address
{
    std::string city;
    std::optional<std::string> zip;
};

struct Customer
{
    // "address" must be in the customer, and "zip" in its address, with 5 characters
    [[=yyjson::required, =yyjson::required("zip"), =yyjson::property("zip", yyjson::min_length(5))]]
    Address address;
};
```

#### Enumerations, aliases and reflection support

*   Set the [format](rules-enums.md#formats-and-renamed-enumerators) on an enumeration, as in `enum class [[=yyjson::enum_format::integer]] Permission : unsigned { ... };`. Rename individual enumerators with `in_progress [[=yyjson::rename("in-progress")]],`. These settings combine with `yyjson::annotations<E>` just like field settings. The library ignores annotations on an enumerator that repeats an earlier enumerator's value.
*   An annotation on an alias of a type, such as `using Id [[=yyjson::transparent]] = UserId;`, and an annotation on a base class specifier are not read.
*   The annotations apply to the structs that the compile-time reflection converts. An annotation of this library on a member of a struct that `VISITABLE_STRUCT` registers fails to compile; use the pairs of the macro or `yyjson::annotations` there.
*   The annotations are read when the macro `FIELD_RFL_ANNOTATIONS` is `1`. Every setting is always available for `yyjson::annotations`.
