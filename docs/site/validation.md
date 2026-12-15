# Validation rules

## Read checks and key handling

Suppose a request has an `int retries` field. `{"retries":}` is invalid JSON, so the parser throws `yyjson::read_error`. `{"retries":"3"}` is valid JSON, but the string cannot initialize the integer field, so conversion throws `yyjson::bad_cast`. To reject `{"retries":-1}` as well, declare `yyjson::minimum(0)` on the field.

An omitted key is a separate question. By default, the reader uses the field's value in `T()` and ignores unrecognized keys. `yyjson::strict` requires fields without defaults, but **still accepts unknown keys**. Add `yyjson::reject_unknown_keys` to reject them.

## Validation topics

| Question | Where to look |
| --- | --- |
| Which value ends up in a field? | [Unknown and missing keys](#unknown-and-missing-keys), [repeated keys](#repeated-keys), [`null` in an optional](#null-in-a-stdoptional) |
| Which inputs should a call or a type reject? | [Read policies](rules-policies.md#read-policies) and [closed structs](#closed-structs) |
| How do I limit a value or relate two fields? | [Constraints](rules-constraints.md#constraints), [combinators](rules-conditions.md#combining-constraints), [conditions between fields](rules-conditions.md#conditions-between-fields) and [JSON Schema equivalents](rules-keywords.md#json-schema-keywords) |
| Will the output satisfy the constraints? | [Validation before writing](rules-checks.md#checking-a-value-before-writing) with `yyjson::validate(t)` or `yyjson::with_validation`. Tag and key conflicts can throw `std::invalid_argument`. |
| How do I locate an error? | [Runtime diagnostics](rules-errors.md#error-reporting-and-diagnostics) and [compile errors](rules-errors.md#compile-errors) |

### Checks during a read { #what-a-read-checks }

`yyjson::read<T>`, `read_into` and `merge_into` check both syntax and conversion. `cast<T>` starts from an existing document, so it checks only conversion.

*   **Syntax:** The input must follow [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259) unless a `ReadFlag` relaxes the grammar. Syntax errors throw `yyjson::read_error`.
*   **Conversion:** Values must satisfy the [conversion rules](conversions.md#type-conversion-table) for the destination, including any [variant tags](rules-tags.md#tagged-variants) and declared constraints. A `yyjson::bad_cast` identifies the offending value by [path and, when available, position](rules-errors.md#conversion-errors). Its `message()` omits C++ type names, so you can display it to a user.

Looking up a value in the DOM does not validate it against a C++ type. With [repeated keys](#repeated-keys), the value you find can even differ from the one a cast assigned to the field.

#### Unknown and missing keys

**Unknown** means the input has a key that the struct does not recognize. The reader normally ignores it. To reject unknown keys, pass [`yyjson::reject_unknown_keys`](rules-policies.md#read-policies) or [close the struct](#closed-structs). To keep them, use [`yyjson::pattern_properties`](#keys-that-a-pattern-matches) for keys matching a pattern and [`yyjson::extra_keys`](#keys-that-no-field-names) for the rest.

**Missing** means the struct has a field but the input omits its key. `read<T>`, `read_into` and `cast<T>` use the field's value in `T()`, including any member initializer, or `f()` for `yyjson::default_from<f>`. `merge_into` preserves the current value. Use [`yyjson::required`](rules-fields.md#default-values-and-required-keys) for a particular key or `yyjson::reject_missing_keys` for all fields without defaults.

#### Closed structs

If **every** caller must reject unknown keys, put `yyjson::additional_properties(false)` in the struct's [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate). This corresponds to `additionalProperties: false` in JSON Schema. In `Request`, even a caller that passes no read policies gets an error for `verbose`:

```cpp
struct Request
{
    std::string method;
    std::optional<int> id;
};

template <>
inline constexpr auto yyjson::annotations<Request> = yyjson::annotate(yyjson::additional_properties(false));

yyjson::read<Request>(R"({"method":"get","verbose":true})");
// throws: the object has a key that is not allowed at /verbose (line 1, column 27, pos 26); reading Request, which yyjson::additional_properties(false) closes
```

*   **Known keys:** The reader accepts field names, [tags](rules-tags.md#tagged-variants) and keys matching [`yyjson::pattern_properties`](#keys-that-a-pattern-matches). A [skipped field](rules-fields.md#skipped-fields) does not reserve its key.
*   **`null`:** A normal read rejects `{"method":"get","verbose":null}` because `verbose` is present. `merge_into` checks the [merged object](rules-checks.md#which-values-a-merge-checks), where a patch value of `null` removes the key.
*   **Scope:** `yyjson::read<T>`, `read_into`, `merge_into` and `cast<T>` all enforce the setting. If `yyjson::reject_unknown_keys` also rejects the key, the closed-struct diagnostic takes precedence. Closing a struct does not close nested types or change serialization. You can [close a nested struct at its field](rules-conditions.md#keywords-of-an-object-at-a-field).
*   **Other representations:** Neither [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) nor [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) accepts `yyjson::additional_properties(false)`. For an array, use `yyjson::items(false)`.

Passing constraints instead of `false` changes the meaning of `yyjson::additional_properties`. On a [map field](rules-constraints.md#constraints-of-elements), including an extra-key or pattern map, it constrains values. On the struct, it checks every member **not named by `yyjson::property`**. That includes ordinary fields without a `property` declaration, extra keys and tags.

#### Keys that no field names

Use `yyjson::extra_keys` when an object mixes fixed fields with an open set of names. In `Item`, `name` is a regular field. The color names go into `counts`, but the JSON has no `counts` wrapper. The map receives every key left over after fields, tags and [patterns](#keys-that-a-pattern-matches) have matched.

This corresponds to a schema-valued `additionalProperties` in JSON Schema. Use `yyjson::additional_properties(s...)` to constrain the values and `yyjson::property_names(s...)` to constrain the keys.

```cpp
struct Item
{
    std::string name;
    std::map<std::string, int> counts;
};

template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("counts", yyjson::extra_keys, yyjson::additional_properties(yyjson::minimum(0))));

auto item = yyjson::read<Item>(R"({"name":"pen","red":2,"blue":5})");
// -> Item{"pen", {{"blue", 5}, {"red", 2}}}
auto json = yyjson::write(item);
// -> {"name":"pen","blue":5,"red":2}
yyjson::read<Item>(R"({"name":"pen","red":-1})");
// throws: the number is less than the minimum 0 at /red (line 1, column 21, pos 20); reading a member value of Item
```

##### Read and merge extra keys { #reading-and-merging-extra-keys }

*   Use a string-keyed map such as `std::map<std::string, int>` or `std::unordered_map<std::string, yyjson::value>`. A mapped type of `yyjson::value` accepts any JSON kind. Other field shapes fail to compile.
*   The field has no key of its own. Thus the field `counts` above receives a member `"counts"` of the JSON object. The key of a [skipped field](rules-fields.md#skipped-fields) also goes into the map.
*   `yyjson::property_names` of the field checks each key before its value. The error has the path of the member of the key.
*   A `null` in the object is a value of the map. A map of `int` rejects it, as a map field does. A map of `std::optional<int>` or of `yyjson::value` keeps it.
*   `yyjson::read<T>` and `read_into` start from the map of `T()`, and they add the keys of the object to it. `merge_into` adds the members of the patch to the map. A member with `null` removes its key from the map. Another member merges into the value of its key, as for a map field.
*   `merge_into` checks the keys and the values of the patch, without the members whose value is `null`. A key that the map does not have reads its value from the patch, as for an [absent value](rules-checks.md#how-constraints-are-checked).
*   The read policy `yyjson::reject_unknown_keys` accepts the keys of the map. `yyjson::reject_duplicates` rejects a key that the object gives twice.
*   The settings of the struct apply to the keys of the map too. Thus `yyjson::min_properties`, `yyjson::max_properties` and `yyjson::property_names` count and check them. `yyjson::additional_properties(false)` in a [condition](rules-conditions.md#keywords-of-an-object-in-the-conditions) rejects them.

##### Write extra keys without collisions { #writing-extra-keys-and-avoiding-collisions }

*   The writer emits entries in map order after fields and tags. An empty map contributes no members. An ordinary write does not validate the map values.
*   When the map has the key of a field or of a tag of the struct, a write throws `std::invalid_argument`. This applies also to a field that the write leaves out, such as an empty `std::optional`. `yyjson::validate` throws the same exception. The message is `the field of yyjson::extra_keys of Item has the key "name", which Item writes for a field or a tag`.
*   At most one field can declare `yyjson::extra_keys`. Apart from the key and value constraints described above, the field takes no other settings. [Conditions](rules-conditions.md#conditions-between-fields) cannot name the field. Closed structs, [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field), [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) and `VISITABLE_STRUCT` cannot use `yyjson::extra_keys`. These restrictions are enforced at compile time.

#### Keys that a pattern matches

Use `yyjson::pattern_properties("regex")` to route groups of keys to different maps. In `Sensor`, `t_` keys carry numbers, `l_` keys carry strings and `x` matches neither pattern. The reader ignores `x` because there is no [`yyjson::extra_keys`](#keys-that-no-field-names) map or policy rejecting unknown keys.

This setting corresponds to JSON Schema's `patternProperties` and requires a [pattern matcher](rules-formats.md#pattern-matcher). The same map requirements apply as for `yyjson::extra_keys`, including `yyjson::additional_properties(s...)` for values and `yyjson::property_names(s...)` for keys.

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

auto sensor = yyjson::read<Sensor>(R"({"name":"s1","t_in":21.5,"l_room":"lab","x":1})");
// -> Sensor{"s1", {{"t_in", 21.5}}, {{"l_room", "lab"}}}
auto json = yyjson::write(sensor);
// -> {"name":"s1","t_in":21.5,"l_room":"lab"}
yyjson::read<Sensor>(R"({"name":"s1","t_out":-60})");
// throws: the number is less than the minimum -50 at /t_out (line 1, column 22, pos 21); reading a member value of Sensor
```

##### Overlapping patterns

**Only one field stores a value, but every matching pattern validates it.** The reader determines the destination in this order:

1.  An ordinary field or tag takes its own key. A matching pattern still checks the value unless the field treats `null` as a missing key. The library computes pattern matches for declared field keys once per type.
2.  Otherwise, the first matching map in member declaration order stores the entry under the call's read policies. Later matches validate both the value and any `yyjson::property_names` constraint without storing a copy.
3.  Unmatched keys go to `yyjson::extra_keys` if present. Otherwise the reader treats them as unknown.

When a matching pattern checks a value without storing it, the reader applies `yyjson::reject_missing_keys` and `yyjson::reject_null_as_missing`. These policies also apply when [counting matches for `yyjson::one_of_variant`](rules-variants.md#exactly-one-alternative). A nested struct therefore needs every key without a default.

##### Patch values and object policies

*   A `null` in the object is a value of the map, as for `yyjson::extra_keys`. A map of `int` rejects it.
*   `merge_into` checks only the members of the patch. A member with `null` removes its key from the map that has it. Another member merges into the map of the first pattern. A key that the map does not have reads its value from the patch, as for an [absent value](rules-checks.md#how-constraints-are-checked). Each other pattern that matches the key checks the merged value.
*   A [closed struct](#closed-structs) and the read policy `yyjson::reject_unknown_keys` accept the keys that a pattern matches. `yyjson::reject_duplicates` rejects a key that the object gives twice.
*   `yyjson::min_properties`, `yyjson::max_properties` and `yyjson::property_names` of the struct count and check the keys of the maps. `yyjson::additional_properties(false)` in a [condition](rules-conditions.md#keywords-of-an-object-in-the-conditions) rejects them, because the condition gives no pattern.

##### Output order and conflicting keys

*   The writer emits fields and tags first, then pattern maps in declaration order, then `yyjson::extra_keys`. Each map retains its own iteration order. An ordinary write does not check the patterns or value constraints.
*   When a map has the key of a field or of a tag, a write throws `std::invalid_argument`. `yyjson::validate` throws the same exception. The message is `a field of yyjson::pattern_properties of Sensor has the key "name", which Sensor writes for a field or a tag`.
*   A write also throws `std::invalid_argument` when two maps have the same member name. The message is `the fields of yyjson::pattern_properties of Sensor have the key "t_in" more than once`. When the map of `yyjson::extra_keys` is one of the two, the message starts with `the fields of yyjson::pattern_properties and yyjson::extra_keys of`.
*   The compiler allows one pattern per field and at most 64 pattern fields per struct. Apart from the key and value constraints described above, the field takes no other settings. A [condition](rules-conditions.md#conditions-between-fields) cannot name the map field. `yyjson::transparent`, `yyjson::as_array` and `VISITABLE_STRUCT` cannot use pattern fields. Reading requires a specialization of `yyjson::pattern_matcher<>`.

#### JSON object member counts { #the-number-of-members-of-a-struct }

If a patch may change either `name` or `email` but must not be empty, neither field alone is required. Use `yyjson::min_properties(1)` to reject `{}`. This counts JSON members, including unknown keys, so close the struct too if only declared keys should be allowed. The upper bound is `yyjson::max_properties(n)`. These settings correspond to `minProperties` and `maxProperties` in JSON Schema.

```cpp
struct Patch
{
    std::optional<std::string> name;
    std::optional<std::string> email;
};

template <>
inline constexpr auto yyjson::annotations<Patch> = yyjson::annotate(yyjson::min_properties(1));

yyjson::read<Patch>("{}");
// throws: the object has fewer properties than the minimum 1 (line 1, column 1, pos 0); reading Patch
```

*   The settings are a part of the type, as `yyjson::additional_properties(false)` is. `yyjson::read<T>`, `read_into`, `merge_into` and `cast<T>` apply them, with or without the read policies.
*   They count the members of the JSON object, as the [count keywords](rules-checks.md#how-constraints-are-checked) of a map do. An unknown key, the key of a [tag](rules-tags.md#tagged-variants), a member with `null` and each occurrence of a repeated key are members.
*   A struct with a [user-defined caster](rules-constraints.md#values-that-a-caster-reads) also takes the settings. They count the members of the JSON object that the caster reads.
*   `merge_into` counts the members of the [merged object](rules-checks.md#how-constraints-are-checked). Thus it counts the fields that the patch does not name and that the struct writes, and it does not count a member with `null`.
*   The error has the path of the object. When the struct also rejects a key, because it is closed or because of a read policy, the error of the key comes first.
*   A minimum greater than the maximum is a compile error. A struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) or [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) takes neither setting.
*   A write does not check the number. A struct with `yyjson::min_properties` writes each field that equals its [default value](rules-fields.md#default-values-and-required-keys), as `yyjson::emit_defaults` does, because the read counts the members. It does not write an empty `std::optional` or a field that is equal to a [sentinel](rules-fields.md#default-values-and-required-keys). `yyjson::min_properties` in a `yyjson::all_of` of the struct has the same effect. In the other [conditions](rules-conditions.md#keywords-of-an-object-in-the-conditions) and at a [field](rules-conditions.md#keywords-of-an-object-at-a-field), it does not change the write.

#### JSON key names { #the-names-of-the-members-of-a-struct }

`yyjson::property_names(s...)` applies [string constraints](rules-constraints.md#constraints) to every input key, just as it does for a [map](rules-constraints.md#constraints-of-elements). It corresponds to JSON Schema's `propertyNames`. In `Server`, the reader would normally ignore `timeout`, but the key itself exceeds the four-character limit:

```cpp
struct Server
{
    std::string host;
    int port = 0;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(yyjson::property_names(yyjson::max_length(4)));

yyjson::read<Server>(R"({"host":"a","port":80,"timeout":5})");
// throws: the key is longer than the maximum length 4 at /timeout (line 1, column 33, pos 32); reading a key of Server
```

*   The setting is a part of the type, as `yyjson::additional_properties(false)` is. `yyjson::read<T>`, `read_into`, `merge_into` and `cast<T>` apply it, with or without the read policies.
*   It checks each key of the JSON object. These are the keys of the fields, after [`yyjson::rename`](rules-fields.md#json-keys), the unknown keys, the keys of the [tags](rules-tags.md#tagged-variants) and each occurrence of a repeated key. A field whose key is missing is not checked.
*   `merge_into` checks each key of the [merged object](rules-checks.md#how-constraints-are-checked). A key with `null` in the patch is not in it.
*   The error has the path of the member of the key. When the object has more than one such key, the error is about the first one. When the struct also rejects a key, because it is closed or because of a read policy, that error comes first. The error of the [number of members](#the-number-of-members-of-a-struct) comes after it.
*   A struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) or [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) takes no `yyjson::property_names`. The setting given twice is a compile error.
*   A write does not check the keys.

#### Repeated keys

A DOM document preserves all occurrences in input order. `operator[]`, `find` and `contains` look up the first match. **Typed conversion does not guarantee first-match behavior.** The choice is unspecified for:

*   the member that gives a field of a struct or an element of a map its value;
*   the member that names the alternative of a [tagged variant](rules-tags.md#tagged-variants);
*   the members that `merge_into` applies, and their order.

A field gets the value of one of the members. With `merge_into`, it may get the values of several members, merged in turn.

To reject a repeated key, give the read the [read policy](rules-policies.md#read-policies) `yyjson::reject_duplicates`.

#### `null` in a `std::optional`

For an object field of type `std::optional<U>`, omission and `null` need not mean the same thing. If `U` can read `null`, the optional can be engaged even though its payload is empty. Otherwise `read<T>`, `read_into` and `cast<T>` normally treat `null` as omission. A [merge patch](#null-in-a-merge-patch) has different rules.

| `U` | `null` as the value of the field |
| --- | --- |
| `std::shared_ptr` or `std::unique_ptr` | the field gets a value that holds an empty pointer |
| another type that reads `null`, such as `yyjson::nullable<V>`, `std::variant<std::monostate, V>`, `std::nullptr_t` or `std::optional<V>` | the field gets a value that holds what `U` reads from `null`: an empty `yyjson::nullable`, `std::monostate`, `nullptr` or `std::nullopt` |
| a type with a [user-defined caster](rules-casters.md#user-defined-casters) that may take `null`: a translator whose parameter reads `null`, or a `from_json` that takes a `json_view` or a JSON value | the field gets a value that holds what the caster reads from `null` |
| any other type, such as `int` or a type whose translator takes `int` | the field is read as if its key were left out: it keeps its value in `T()`, or gets the value of its `yyjson::default_from<f>` |

The value in `T()` is `std::nullopt` unless a default member initializer gives the field another value. The [read policy](rules-policies.md#read-policies) `yyjson::reject_null_as_missing` rejects `null` when the reader would otherwise treat it as an omitted key.

An array cannot omit an element and keep the positions of later elements. With [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array), a field at a fixed position cannot use `null` to signal omission. The reader rejects such a `null` even without the policy. A field that can hold `null` still accepts it as a value.

If an object field reads `null` as missing and specifies `yyjson::default_from<f>`, each accepted `null` assigns the result of `f()` to the field. This also applies to a repeated member and to a transparent struct over the optional.

##### Distinguish missing keys, nulls and values { #preserving-absent-null-and-present-values }

Use `std::optional<yyjson::nullable<V>>` or `std::optional<std::shared_ptr<V>>` with an empty outer optional by default. The outer optional records whether the key was present. The inner value records whether it was `null`. The writer omits a disengaged optional but emits `null` for an empty `yyjson::nullable`, an empty pointer or `std::monostate`:

```cpp
struct Patch
{
    std::optional<yyjson::nullable<int>> limit;
};

auto a = yyjson::read<Patch>(R"({})");              // a.limit is std::nullopt
auto b = yyjson::read<Patch>(R"({"limit":null})");  // b.limit holds an empty yyjson::nullable
yyjson::write(a);  // {}
yyjson::write(b);  // {"limit":null}
```

Without `std::optional`, a field of type `yyjson::nullable<V>`, `std::shared_ptr<V>` or `std::variant<std::monostate, V>` cannot tell `null` from a missing key. Both leave it empty or give it `std::monostate`, unless a default member initializer gives it another value. A missing key of a `yyjson::nullable<V>` field keeps its value in `T()`, as for a field of `V`, and `yyjson::reject_missing_keys` rejects the missing key.

`yyjson::read<T>`, `read_into` and `cast<T>` throw `yyjson::bad_cast` for `null` in a field that is not a `std::optional` and does not read `null`. For example, `int retries = 3;` with `{"retries":null}` gives `expected an integer, got null at /retries (line 1, column 12, pos 11); reading int`.

##### Null in a merge patch

`merge_into` preserves the current value when the patch omits the key. A patch value of `null` resets any field to its default: `f()` for `yyjson::default_from<f>`, otherwise its value in `T()`. Removing a required key throws `yyjson::bad_cast` because the [merged object](rules-checks.md#which-values-a-merge-checks) lacks that key. A patch consisting only of `null` also throws `yyjson::bad_cast` when `T` is a struct.

##### Optionals outside object fields

At the root, in a sequence container or as a map value, `std::optional<U>` reads `null` as `std::nullopt`. When `U` is `std::shared_ptr` or `std::unique_ptr`, the optional holds an empty pointer instead.

A fixed position in an [`as_array` struct](rules-fields.md#a-struct-as-a-json-array) is a struct field, not a container element. For example, `std::optional<int>` at a fixed position rejects `null` even without a read policy.

A struct with [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) is read as its field. Let that field be a `std::optional<U>`, where `U` is not a pointer. When the struct is a field of another struct, the field follows the rules of a `std::optional` field.
