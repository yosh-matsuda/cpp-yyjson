# Validation order and cost

The same constraint can see different values on the way in and on the way out. For example, `[1,1]` passes `min_items(2)` when read into a `std::set<int>`. The set keeps only one `1`, so [validating it before writing](#checking-a-value-before-writing) fails. A merge has a third source of values: the parts of the destination that the patch leaves intact.

## Constraint checks { #how-constraints-are-checked }

`yyjson::read<T>`, `read_into`, `merge_into` and `cast<T>` enforce field constraints even without a [read policy](rules-policies.md#read-policies). One policy can change the outcome of a constraint: passing `yyjson::reject_unknown_keys` also affects the type tested by `yyjson::matches<T>` and the alternatives counted by `yyjson::one_of_variant`.

### Missing keys and defaults

Field constraints apply to values supplied by the JSON. They do not validate a default merely because the reader assigns it. For example, a `std::optional<int>` initialized to `5` can keep `5` even with `yyjson::maximum(3)`:

*   If the object omits the key, there is no input value to check. Use `yyjson::required` to require a specific key or `yyjson::reject_missing_keys` to require all fields without defaults.
*   If the optional treats [`null` as a missing key](validation.md#null-in-a-stdoptional), [conditions between fields](rules-conditions.md#conditions-between-fields), including `yyjson::required`, also treat the key as absent. Use `yyjson::reject_null_as_missing` to reject that `null`. An [`as_array`](rules-fields.md#a-struct-as-a-json-array) struct always rejects it.
*   In a merge patch, `null` removes the key and resets the field to its default.

### Values checked during a merge { #which-values-a-merge-checks }

For a struct, `merge_into` validates the *merged object*: the JSON that `yyjson::write` would produce **before** the merge, with the patch applied according to RFC 7396. Omitted keys survive; `null` removes a key. [Conditions between fields](rules-conditions.md#conditions-between-fields), [member counts](validation.md#the-number-of-members-of-a-struct) and [object constraints on a field](rules-conditions.md#keywords-of-an-object-at-a-field) all use this object. The [policies](rules-policies.md#what-the-policies-check) `reject_unknown_keys` and `reject_duplicates` inspect the patch itself.

The rule applies recursively to fields, elements and map members, including constraints on their types:

*   For a replacement, the reader validates the JSON supplied in the patch.
*   For a retained value, it validates the destination's original JSON. Here, changing only `n` fails because the destination already has an invalid `x`:

    ```cpp
    struct Limits { int x = 0; int n = 0; };
    template <>
    inline constexpr auto yyjson::annotations<Limits> = yyjson::annotate(yyjson::field("x", yyjson::maximum(0)));

    auto limits = Limits{1, 0};
    yyjson::merge_into(R"({"n":1})", limits);  // throws yyjson::bad_cast at /x
    yyjson::read<Limits>(R"({"x":1,"n":1})");  // throws yyjson::bad_cast at /x
    ```

`merge_into` writes `t` once to construct the merged object, and only if `T` or a nested type has constraints, conditions or a caster with keywords. It applies the same constraints as `read<T>` without constructing a second `T`. If a nested type lacks `to_json` and has no JSON representation, or if `yyjson::write` cannot serialize `t`, only patch values are checked. In that case, a C++ predicate cannot validate a value updated in place.

### When a failed merge can change the destination

If validation of the merged JSON fails **before** the merge, `t` is unchanged, provided that casters and `yyjson::satisfies` predicates do not mutate their arguments. A predicate that needs a C++ value can use a retained value directly from `t` or a replacement converted from the patch. But if the patch updates a struct in place, the predicate must wait until the new C++ struct exists.

A combinator can still return early. For example, `yyjson::any_of` succeeds as soon as another operand succeeds. Otherwise the reader evaluates the combinator after the update, using the merged C++ value and the existing merged JSON without serializing it again.

The following checks can fail **during or after** the update. On failure, `t` remains valid but its contents are unspecified:

*   A C++ predicate on a value updated in place, or a combinator whose result depends on that predicate.
*   A predicate in a branch that the reader cannot select until after the update, even if the branch tests a retained value.

    *   Here `pos` needs the updated `f` to select `then`. Only then can the reader call `no` on the unchanged `y`. Reading the merged JSON with `read<H>` would also fail.

        ```cpp
        struct F { int x = 0, y = 0; };
        struct H { F f; };
        bool pos(const F& f) { return f.x > 0; }
        bool no(int) { return false; }
        template <>
        inline constexpr auto yyjson::annotations<H> = yyjson::annotate(yyjson::field(
            "f", yyjson::if_then_else(yyjson::if_(yyjson::satisfies<pos>),
                                      yyjson::then(yyjson::property("y", yyjson::satisfies<no>)),
                                      yyjson::else_(yyjson::max_properties(0)))));

        auto h = H{};
        yyjson::merge_into(R"({"f":{"x":1}})", h);  // throws yyjson::bad_cast at /f, and h.f.x is 1
        ```

*   A condition that calls the same deferred predicate more than once on the same value and fails for either result, such as `yyjson::all_of(yyjson::satisfies<p>, yyjson::not_(yyjson::satisfies<p>))`. The accepted values are the same as for `read<T>`; the difference is the state of `t` after the exception.
*   A [read policy](rules-policies.md#read-policies) on a member with `null` in an object replaced by the patch.
*   Validation of each occurrence of a [repeated key](validation.md#repeated-keys).

### New and replaced values in a patch

An *absent value* has no previous JSON object to merge with. Examples include an empty `std::optional`, a `yyjson::indirect` without a value, a new map entry (including `yyjson::extra_keys` and `yyjson::pattern_properties`), and a field omitted by `yyjson::write` because it equals its declared default.

For an absent value, `merge_into` removes members with `null` from the patch object and its nested objects, leaving array elements intact. It reads the result with all the checks of `read<T>`. Only the remaining patch members can satisfy `yyjson::required` and `yyjson::min_properties`.

Two other cases replace a value instead of combining its members:

*   **A change of [tagged variant](rules-tags.md#tagged-variants) alternative:** The new alternative follows the rules for an absent value. Even members with the same name do not carry over. If the alternative stays the same, an internally tagged variant includes the tag in the merged object.
*   **A field with a [user-defined caster](rules-constraints.md#values-that-a-caster-reads):** Constraints apply to the patch member passed to the caster. Suppose a struct `T` has a field of type `U` with `yyjson::default_from<f>`. For a non-null patch value, `from_json(U&, yyjson::json_view)` starts with the field's value in `T()`. Only `null` resets that field to `f()`.

### JSON values versus converted values

Most constraints test the converted C++ value. For example, `yyjson::contains` tests each input element as the destination element type. The following distinctions matter when conversion loses information:

*   **Counts:** `yyjson::min_items` and `yyjson::max_items` count input elements; `yyjson::min_contains` and `yyjson::max_contains` count matching input elements. On maps and [structs](validation.md#the-number-of-members-of-a-struct), `yyjson::min_properties` and `yyjson::max_properties` count every JSON member, including each occurrence of a repeated key.
*   **Counts after a merge:** Count the members of the resulting map or merged struct. For a constraint on a map value, count the JSON in the patch for a replacement, the stored value for a retained entry, and the merged object for a nested struct.
*   **Equality:** `yyjson::const_`, `yyjson::enum_` and `yyjson::unique_items` compare JSON values, using the merged object for `merge_into`. For instance, `yyjson::unique_items` rejects `[1,1]` even for a `std::set<int>`.
*   **JSON kind:** Constraints on `std::optional`, `yyjson::nullable`, smart pointers and `std::variant` follow the JSON kind. A numeric maximum ignores `null`, so `null` satisfies `yyjson::maximum(3)` on a `yyjson::nullable<int>`. `yyjson::const_` and `yyjson::enum_` reject `null` unless explicitly listed. An absent optional field has no value to check.

### Numeric bounds and rounding

For floating-point fields, a bound can distinguish two JSON integers even when conversion would round them to the same `double`. The spelling of the number matters:

| JSON input | Value compared with `yyjson::maximum(9007199254740992)` | Result |
| --- | --- | --- |
| `9007199254740993` | The exact integer, before conversion to the field type | Rejected |
| `9007199254740993.0` | The nearest `double`, `9007199254740992` | Accepted |

Bounds can be integers or floating-point values of any type. Comparison is exact against the stored bound. Floating-point bounds are stored as `double`, so a `long double` bound that would lose precision fails to compile.

For `float`, `double` and `long double` fields, bounds, `yyjson::multiple_of`, `yyjson::const_` and `yyjson::enum_` compare the JSON number before conversion to the field type. The rule also applies to elements, variant alternatives and combinators.

**On output**, the number used for comparison depends on the field:

*   For `float`, [pre-write validation](#checking-a-value-before-writing) uses the number the writer emits. By default this is the shortest decimal that round-trips. For example, `yyjson::maximum(0.099999999)` accepts `0.099999999` on input, but conversion to `float` produces a value serialized as `0.1`. Validation then rejects it.
*   For `double`, validation uses the stored value. For `long double`, it uses the conversion to `double`. Either `yyjson::write_fp_to_fixed(n)` or `yyjson::WriteFlag::FpToFloat` can trigger a [second pass](#when-validation-reads-the-output-back) over the output.
*   At and above 2<sup>53</sup>, the shortest decimal that round-trips to a `double` may denote a different integer. For example, `yyjson::maximum(72057594037927937)` accepts the `double` `72057594037927936`, which serializes as `72057594037927940.0`. A read recovers the original `double`. `yyjson::const_` and `yyjson::enum_` on a `yyjson::value` use the same comparison, but a [schema validator comparing exact decimals](schema-output.md#exceptions) can reject the output.

**Decimal multiples:** `yyjson::multiple_of(m)` requires a positive divisor. It uses exact integers up to 64 bits and the shortest round-tripping decimal for floating-point divisors and `double` values, with any exponent. Thus `19.99` is a multiple of `0.01`, and `3e-18` is a multiple of `1e-18`. `0.3` is a multiple of `0.1`, but `0.30000000000000004` and `0.35` are not. `yyjson::multiple_of(9007199254740992)` rejects the integer `9007199254740993`.

### Strings, constants and predicates

*   **Strings:** Length counts Unicode code points: `"日本語"` has length 3. A field can have several `yyjson::pattern` constraints; the string must match all of them. Combinators can also repeat. Other constraints can appear only once per subschema.
*   **Named enumerators:** `yyjson::const_` and `yyjson::enum_` use the JSON names after `yyjson::rename`. An unknown name is a compile error.
*   **JSON literals:** Pass an object, an array or any other JSON value with [`yyjson::json_text`](api-constraints.md#constraints). The compiler checks the text. On first use the reader also converts it to the field type under `yyjson::strict`, throwing `std::invalid_argument` if conversion fails. Subsequent comparisons use the JSON value.
*   **Predicates:** `yyjson::satisfies<f>` accepts a function or captureless lambda taking the field type or its contained type. The reader may call `f` more than once for a value, for example when locating a nested error in a document. Exceptions from `f` propagate to the caller.
*   **Variant alternatives:** An untagged `std::variant` can try a later alternative after a constraint fails. Without `yyjson::reject_missing_keys`, a struct that ignores unknown keys may accept almost any object. Use [`yyjson::internal_tag` or `yyjson::adjacent_tag`](rules-tags.md#tagged-variants) to restrict the reader to the named alternative.

### Invalid constraint declarations

The compiler rejects misplaced or contradictory constraints, usually with a `static_assert`. It checks each position separately: the type, a field, or a subschema inside a combinator or element constraint.

*   **Wrong setting for the position:**
    *   A keyword for a specific JSON kind on a struct with `yyjson::transparent`. Put the keyword on the field inside the struct.
    *   A constraint that the type of a field cannot take for another reason than its JSON kind, such as `yyjson::prefix_items` on a set.
    *   A keyword for a JSON kind the type cannot represent. Bounds and `yyjson::multiple_of` require numbers; lengths and `yyjson::pattern` require strings. For array and object keywords, use the type's JSON representation. For example, a struct normally represents an object, but an [`as_array`](rules-fields.md#a-struct-as-a-json-array) struct represents an array. A `yyjson::value` can represent any kind. For [casters](rules-constraints.md#values-that-a-caster-reads), both `from_json` and `to_json` contribute kinds. For variants, one suitable alternative is enough: `yyjson::min_items` is invalid on `std::variant<int, std::string>` but valid on `std::variant<int, std::vector<int>>`.
    *   `nullptr` in `yyjson::const_` or `yyjson::enum_` on a field that cannot be `null`, such as a `std::optional<int>`. Only `yyjson::nullable`, an owning pointer, a value of the DOM and a type whose user-defined caster reads `null` take it. A caster that takes a `yyjson::json_view` reads `null`.
    *   A constraint on a [skipped field](rules-fields.md#skipped-fields), or on a field that [`yyjson::adjacent_tag`](rules-tags.md#tagged-variants) tags. A struct that is not an [`as_array`](rules-fields.md#a-struct-as-a-json-array) struct takes the [keywords of an object](rules-conditions.md#keywords-of-an-object-at-a-field) and the combinators of them only.
*   **Invalid arguments or combinations:**
    *   A constraint other than `yyjson::pattern` and the combinators, given twice in one subschema.
    *   `yyjson::multiple_of` of 0 or less.
    *   `yyjson::min_contains` or `yyjson::max_contains` without `yyjson::contains` in the same subschema.
    *   `yyjson::prefix_items` with more positions than a tuple has elements, or on a set or a map.
    *   A subschema exceeding the [size limits](#limits).

**Contradictions:** The compiler rejects a position when no value of any supported kind can satisfy the constraints. Examples include `yyjson::minimum(1)` with `yyjson::maximum(0)`, `yyjson::exclusive_minimum(1)` with `yyjson::maximum(1)`, and `yyjson::minimum(256)` on an `unsigned char`. The same rule covers inverted length, item, match and property counts, or a `yyjson::const_` or `yyjson::enum_` with no value within the bounds and lengths.

*   `yyjson::all_of` contributes its constraints to the enclosing position. For example, `yyjson::minimum(1), yyjson::all_of(yyjson::maximum(0))` rules out all numbers. On an `int` this is an error. On a `yyjson::value` or `std::variant<int, std::string>`, strings remain possible.
*   `yyjson::min_contains` and `yyjson::max_contains` apply only in their own subschema. The implicit minimum is 1, so `yyjson::contains(s), yyjson::max_contains(0)` is contradictory.
*   An impossible branch of `yyjson::any_of`, `yyjson::one_of`, `yyjson::not_`, `yyjson::if_`, `yyjson::then` or `yyjson::else_` evaluates to false. For example, `yyjson::not_(yyjson::minimum(256))` accepts every `unsigned char`.

## Validation before writing { #checking-a-value-before-writing }

An ordinary `yyjson::write(t)` can produce JSON that violates your constraints. Use `yyjson::validate(t)` to check the object on its own, or `yyjson::write(t, yyjson::with_validation)` to validate and write in one call. In this example the second quantity is zero. The error path identifies both the map entry and the array index. See [`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) for overloads and exceptions.

```cpp
struct Order
{
    std::string id;
    std::vector<int> quantities;
};
template <>
inline constexpr auto yyjson::annotations<Order> =
    yyjson::annotate(yyjson::field("quantities", yyjson::items(yyjson::minimum(1))));

auto orders = std::map<std::string, Order>{{"a/b", {"x", {1, 0}}}};
try
{
    auto json = yyjson::write(orders, yyjson::with_validation);
}
catch (const yyjson::bad_cast& e)
{
    std::cout << e.path() << std::endl;  // /a~1b/quantities/1
}
```

`path()` is a JSON Pointer into the output. RFC 6901 escapes `/` as `~1` and `~` as `~0`, hence `/a~1b/quantities/1` for the key `a/b`. For a map represented as an array of pairs, `/by_id/0/1` identifies the value in the first pair.

Validation applies the same constraints and reports the same messages as a read of the output. It follows fields and elements through ranges, maps, tuples, `std::optional`, pointers and `yyjson::indirect` at any depth. It does not generally [read the output back](#when-validation-reads-the-output-back).

### Object members and omitted defaults

The object under validation includes the fields the writer emits, the entries of `yyjson::extra_keys` and `yyjson::pattern_properties` maps, and any internal tag. This distinction matters for defaults: a `yyjson::default_` field can have a value in C++ but no key in JSON.

*   **Presence:** Validation can verify `yyjson::required` on a field and `yyjson::reject_missing_keys` without allocating memory. If `yyjson::dependent_required` requires an omitted key, validation fails just as a read of the output would.
*   **Defaults:** An omitted field has no value to validate. Use `yyjson::emit_defaults` on the field or in the call to include ordinary defaults and validate them. A [sentinel](rules-fields.md#default-values-and-required-keys) always stays out of an object.
*   **Empty optionals:** If omitting an empty `std::optional` would restore a nonempty default on read, validation fails. This includes transparent wrappers at any depth. The default comes from `yyjson::default_from<f>` or `T()`. Validation constructs and caches `T()` once per type, so its constructor must have no side effects.
*   **Explicit `null`:** A field written as `null` is validated as `null`. For example, `yyjson::not_(yyjson::minimum(0))` rejects an empty `std::shared_ptr<int>` because the inner numeric constraint accepts `null`.

Object constraints include `yyjson::additional_properties(false)`, `yyjson::property_names`, `yyjson::min_properties`, `yyjson::max_properties`, `yyjson::required("key", ...)`, `yyjson::dependent_required`, `yyjson::property` and combinators. They also apply on struct-valued fields and in subschemas. For object checks that need the serialized keys, conditions or maps, validation writes the outermost such struct once and parses it into a document. Nested structs share that allocation.

### Keys collected in maps

Each `yyjson::extra_keys` value must satisfy the field's `yyjson::additional_properties` constraints. A `yyjson::pattern_properties` value must satisfy **every** pattern matching its key.

Validation also checks where the reader would store each entry. The first matching pattern takes the key; unmatched keys go to `yyjson::extra_keys` if present. If the key would go to another field, `message()` returns `the value is not valid`. For example, `what()` might report `the value is not valid at /abc; validating S: a read gives this key of the field "a" to the field "ab"`. If no field accepts the key, the message ends in `to no field`.

### Structs written as arrays

For `yyjson::as_array`, validation counts the emitted positions followed by the elements of `yyjson::extra_items`. It applies `yyjson::min_items`, `yyjson::max_items`, `yyjson::unique_items`, `yyjson::contains` and its bounds, and combinators containing these settings. Errors have the same message and path as on read. For `yyjson::unique_items`, the path identifies the later duplicate.

*   **Omitted positions and gaps:**
    *   A trailing sentinel that the writer omits contributes no element. The check applies field constraints to each sentinel that the writer keeps before a later element.
    *   If a read would replace an omitted empty optional with a nonempty default, validation rejects the original value at that index.
    *   If the struct requires an omitted position, validation reports the same missing-element error as a read.
    *   An empty `std::optional` before a later value prevents serialization. Validation skips the whole-array constraints and `write` throws `yyjson::write_error`, even with `yyjson::with_validation`.
*   **Allocation:** A `yyjson::contains` subschema with an object keyword such as `yyjson::max_properties` needs the serialized array. Unless an enclosing struct already provides it, validation serializes the struct once and allocates memory for it.

### Duplicate output keys

Validation rejects duplicate keys even when a default read would accept them. This matters for `std::multimap`, `std::unordered_multimap`, ranges such as `std::vector<std::pair<std::string, int>>` and tuples of pairs. The path points to the second occurrence, as in `the object has a duplicate key at /a; reading std::multimap<std::string, int>`.

RFC 8259 recommends unique names. On input, `yyjson::strict` and `yyjson::reject_duplicates` enforce uniqueness. On output, validation compares the **serialized key text**:

*   `std::map` and `std::unordered_map` with `std::string`, `std::string_view` or enumeration keys need no duplicate check. Other key types can produce identical text for unequal keys. For example, `std::map<const char*, int>` compares pointers, not the strings they point to.
*   `std::multimap` and `std::unordered_multimap` with those string or enumeration keys and the default comparison group equal keys together, so validation needs no allocation.
*   For other maps and ranges of pairs, validation allocates memory only above 16 keys.

### NaN and infinity

The writer converts `long double` to `double`, so an out-of-range `long double` counts as infinity. For nonfinite numbers, the write flags determine what validation sees:

| Write flags | Validation and output |
| --- | --- |
| `WriteFlag::AllowInfAndNan` | Apply the constraints as on a read with `ReadFlag::AllowInfAndNan`. For example, NaN fails `yyjson::minimum(0)`. |
| No flag, including `validate(t)` | Apply the same numeric constraints. Even if they pass, writing a nonfinite number throws `yyjson::write_error`. |
| `WriteFlag::InfAndNanAsNull` | Validate `null` at that position as on a read with [`yyjson::reject_null_as_missing`](validation.md#null-in-a-stdoptional). A `double` or a `std::optional<double>` field fails with `yyjson::bad_cast`. A `std::optional<double>` array element or a `yyjson::nullable<double>` accepts `null`. |

### When validation reads the output back

Rounding can change which numbers pass a constraint. With `yyjson::write_fp_to_fixed(1)`, a `double` holding `0.12` becomes `0.1`. In that case, validation first tests `t`, then calls `yyjson::read<T>` on the serialized JSON. **Both must pass.** A `yyjson::satisfies<f>` predicate sees `0.1` on the second pass. Similarly, `yyjson::exclusive_minimum(0.1)` on a `yyjson::value` field rejects `yyjson::value(0.1F)` when serialized as `0.1`.

The second pass requires a type that can write a real number or a `yyjson::value` and that `read<T>` can own. It excludes `std::string_view`, `yyjson::json_view` and root C arrays. A caster that writes into a value or an emitter counts as capable of producing a `yyjson::value`.

For eligible types, any of these conditions triggers the second pass:

*   The write uses `yyjson::write_fp_to_fixed(n)` or `yyjson::WriteFlag::FpToFloat`.
*   `T` can hold a `yyjson::value` and the backend is yyjson 0.11 or later. These versions preserve `float` in a `yyjson::value` and emit its shortest decimal representation. This applies even without a `WriteFlag`, including `validate(t)`.
*   `T` can hold a `yyjson::value` and `WriteFlag::InfAndNanAsNull` can replace nonfinite numbers with `null`.

The second pass reports positions in the output and propagates exceptions from user-defined `from_json` functions. It does not inherit `yyjson::emit_defaults`. It selects variant alternatives from the JSON, so the result may differ from the alternative in `t`. With `WriteFlag::InfAndNanAsNull`, the reader uses `yyjson::reject_null_as_missing`, which can also change the choice compared with an ordinary `yyjson::read<T>`.

**Compilation vs. execution:** On yyjson 0.11 or later, passing any `WriteFlag` to `write` with `yyjson::with_validation` instantiates `yyjson::read<T>` for eligible types that can write a real, even with `WriteFlag::NoFlag`. Each `from_json` must compile. Omitting the flag avoids this requirement only if `T` cannot hold a `yyjson::value`.

### Limits of validation guarantees { #what-validation-cannot-guarantee }

Except in the [second-pass cases](#when-validation-reads-the-output-back), successful validation does not guarantee that `yyjson::read<T>` will accept the output. Numeric constraints use the output number, but a predicate or a check in `from_json` sees a C++ value. Precision loss in a `long double` or a caster returning `float` can make the difference. Validation also assumes that `to_json` produces the same JSON for a const value and a moved value: the writer moves the result of one `to_json` into the next.

Validation treats invalid UTF-8 as a read with `ReadFlag::AllowInvalidUnicode` would. Writing it still throws `yyjson::write_error` unless you pass `WriteFlag::AllowInvalidUnicode`.

### Serialization errors

Both `validate` and `write` with `yyjson::with_validation` report the following errors with the writer's exception type:

| Invalid state | Exception |
| --- | --- |
| An internal tag has no object to go in, a tag disagrees with the active alternative, or an unnamed `std::monostate` has an adjacent tag field present. | `std::invalid_argument` |
| An `yyjson::extra_keys` or `yyjson::pattern_properties` map contains a field or tag key. | `std::invalid_argument`, before the struct's constraints run |
| An enumeration written by name has an unnamed value, including as a map key. | `yyjson::write_error` |
| A moved-from `yyjson::indirect` or `std::indirect` no longer holds a value. | `std::invalid_argument` |

### Variant alternatives

Validation starts with the active alternative. For `yyjson::any_of_variant` and `yyjson::one_of_variant`, it also applies that alternative's `yyjson::alt` settings.

*   **Internal or adjacent tag:** Only the named alternative can match. Errors come from that alternative.
*   **Untagged variant:** Another alternative can accept the serialized JSON even if the active one fails validation. For example, `std::variant<std::multimap<std::string, int>, yyjson::value>` can pass with duplicate keys because `yyjson::value` accepts them. Reading the output back can select a different alternative and lose keys it ignores. If none matches, validation reports the read error.
*   **Requirement for a unique match:** `yyjson::one_of_variant` also rejects ambiguous output. For example, `what()` can report `the value matches more than one alternative; reading V: the alternatives 0 and 1 match`.

When trying the serialized JSON, validation rejects missing keys just as `yyjson::reject_missing_keys` does. The write-direction schema marks those keys as [required](rules-fields.md#default-values-and-required-keys).

Validation avoids allocating a temporary document only when all three conditions hold:

1.  The active alternative passes without allocating memory. An internal tag may require a temporary object.
2.  Its settings do not count serialized members or elements, as `yyjson::max_properties` does.
3.  For `yyjson::one_of_variant`, the compiler can establish that no other alternative accepts the same JSON.

Otherwise validation serializes the variant and parses it into a temporary document.

### User-defined casters

For a [user-defined caster](rules-constraints.md#values-that-a-caster-reads), validation applies field, element, subschema and type constraints to the **output of `to_json`**. An internally tagged variant includes its tag in that object, just as on read.

*   **When `to_json` runs:**
    *   A `bool`, integer, `double` or string result can be validated without a document.
    *   In other cases, the check writes the value and reads the JSON into a temporary document. Thus the check allocates memory for this value. It also does this when it finds a violation, and when the write flags change the form of a `double`. Then it calls `to_json` again.
    *   When a struct around the value already needs the written object, the check uses that document.
    *   A `write` with `yyjson::with_validation` calls `to_json` again for the write.
    *   If `to_json` returns another type, such as a struct, validation also applies the constraints of that type and its nested types. An internal tag is part of the resulting object.
*   **When nonfinite numbers become `null`:**
    *   With `WriteFlag::InfAndNanAsNull`, the check reads the written JSON as the type that a read gives to `from_json` of the caster at that position. It reads that JSON only when the value holds a NaN or an infinity that the write gives as `null`. This is also true for a `yyjson::with_caster<T, X>`.
    *   A read of a field uses the `from_json` that assigns to the field, if the caster has one. A read at another position uses the `from_json` that returns the value, if the caster has one.
    *   The check does not call `from_json` of that caster. The read of that type calls `from_json` of the other casters in it. The read uses `yyjson::reject_null_as_missing`, as for a `double` field.
    *   When that type is the type of the written value, the check reads each `null` alone.
    *   If `from_json` accepts a JSON value directly, only the caster can decide whether to accept `null`. This check skips that case.
*   **Default conversion and unconstrained values:**
    *   If `X` has no `to_json`, `yyjson::with_caster<T, X>` uses the ordinary writer and constraints for `T`.
    *   If neither the caster-backed value nor the result of `to_json` needs validation, the validator skips `to_json`.

### When the compiler can omit validation

Validation counts recursive depth just as a read does and throws `yyjson::bad_cast` beyond `CPPYYJSON_RECURSION_DEPTH_LIMIT`. For nonrecursive types, the compiler can often remove validation entirely.

The compiler retains validation if the type or any nested type has one of these features:

*   A constraint, a recursive type, `yyjson::reject_missing_keys` on a struct or `yyjson::required` on a field.
*   An internal tag that can conflict with the alternative, or a field holding an adjacent tag.
*   An `yyjson::extra_keys` or `yyjson::pattern_properties` map, or a type that can emit duplicate keys, such as a string-keyed `std::multimap`.
*   `yyjson::alt` settings in `yyjson::any_of_variant` or `yyjson::one_of_variant`, or overlapping alternatives in `yyjson::one_of_variant`.
*   A user-defined caster with field, element or type constraints on its JSON, or a `to_json` result that itself needs validation.
*   A `std::optional` field in a default-constructible struct, or one with `yyjson::default_from<f>`, because an [omitted optional](#object-members-and-omitted-defaults) can regain a value on read.

Otherwise `validate` has no work except the search for nonfinite numbers with `WriteFlag::InfAndNanAsNull` and any [second pass over the output](#when-validation-reads-the-output-back).

## Limits

The library builds the constraints of each field at compile time, in arrays of fixed size. A position of `yyjson::prefix_items` and a subschema of `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of` have these limits:

| Item | Limit |
| --- | --- |
| positions of `yyjson::prefix_items`, subschemas of `yyjson::all_of`, `yyjson::any_of` and `yyjson::one_of` | 16 |
| subschemas and combinators in one position or subschema | 8 |
| values of `yyjson::const_` and `yyjson::enum_` in one position or subschema | 16 |
| patterns in one position or subschema | 8 |
| characters of the strings in one position or subschema, with 1 more for each key of `yyjson::required("key", ...)`, or 2 for a key of 128 or more characters | 256, and no limit with C++26 |

A subschema over the limits is a compile error. The constraints of a field outside these positions and subschemas have no such limits.

## The cost of constraints

Constraints add work only to the fields that declare them. `yyjson::format` is metadata and adds no check. The largest differences in cost come from comparing many elements, building a temporary document and repeating conversions after an error.

### Equality and temporary documents

*   `yyjson::unique_items` compares each pair of elements, so its time grows with the square of the number of elements. A range of more than 16 numbers, enumerations or strings, or pairs of them, is sorted first. When other ranges come from JSON that you do not trust, bound their size with `yyjson::max_items`.
*   `yyjson::const_`, `yyjson::enum_` and `yyjson::unique_items` compare JSON values. A typed comparison gives the same result only for some types. These types read directly with the keywords:
    *   `bool`, the integers other than `char`, `wchar_t`, `char8_t`, `char16_t` and `char32_t`, `std::string`, `std::string_view` and the enumerations.
    *   A `std::optional` of such a type.
    *   A `std::vector`, a `std::deque` or a `std::array` of such types, and a `std::tuple` or a `std::pair` of one such type.
    *   These types in each other, such as `std::vector<std::optional<int>>`. A `std::optional` that holds a `std::optional` is not one of them.
*   For another type, `yyjson::read<T>` reads the JSON into a document first, and checks the keywords on the document. This applies to these positions:
    *   `yyjson::unique_items` on elements of another type, such as a struct, a set, a map, a `double` or a pair of two types.
    *   `yyjson::const_` or `yyjson::enum_` on a `float`, a `double` or a variant.
    *   A `yyjson::json_text` in `yyjson::const_` or `yyjson::enum_` on another type.
    *   `yyjson::unique_items` or a `yyjson::json_text` under a type with a [user-defined caster](rules-constraints.md#values-that-a-caster-reads).
    *   A field with `yyjson::extra_items` whose constraint checks the original JSON of a user-defined caster for the range.
*   A direct read of a set or map can count its input before reading the elements or members. This extra pass checks size bounds such as `yyjson::min_items` or `yyjson::max_properties`. It needs no document.
*   The document keeps a number as yyjson reads it. A real number above 2<sup>53</sup>, such as `9007199254740993.0`, reads as the nearest `double`. An integer that does not fit in 64 bits reads as a `double` too. Thus two such numbers can compare equal, although their texts are different.
*   With `WriteFlag::AllowInvalidUnicode` and `WriteFlag::EscapeUnicode`, `write` writes each invalid byte of a string as `\uFFFD`. The [check before a write](#checking-a-value-before-writing) compares the bytes of the strings. Thus it accepts two strings that write as the same text.
*   `yyjson::matches<T>` of a type other than a kind of JSON value reads the value into a `T`.
*   A constraint on a field whose type has a [user-defined caster](rules-constraints.md#values-that-a-caster-reads) checks the JSON value after the caster reads it. The lengths and `yyjson::pattern` can read the string again. `yyjson::unique_items` compares the elements as JSON values. In `yyjson::read<T>`, `yyjson::min_items` and `yyjson::max_items` walk an array that the caster did not walk. The constraints of the elements and the members, and the combinators, read the JSON value again into a temporary document. `yyjson::validate` writes the value with `to_json` and reads the JSON into a temporary document. It does not do this for a `bool`, a number or a string. A check in the caster itself does not have this cost.

### Direct reads and retries

*   For supported strict JSON, a direct read can report a numeric `items` violation on an ordered range without building a document. This includes the numbers that follow the fixed positions of an `as_array` struct with `extra_items`. The reader can still scan the text to check syntax.
*   If a struct has a required field or a user-defined caster on a field, a constraint failure on another field can trigger a full retry. For example, a failed `minimum` can make `read<T>` parse the whole input into a document and repeat earlier conversions. A missing required field can also trigger a full retry.
*   The reader checks nested types even for fields absent from the input. Suppose a struct has fields `a` and `b`, and `b` has type `std::optional<std::vector<T>>`. If `T` has a required field or a custom caster, a numeric `items` violation in `a` can trigger a full retry even without `b`. This includes a caster whose `from_json` argument has a required field.
*   A type error can require a document for the offending value alone. For example, in `{"e":1,"s":1}` with required `e` and string field `s`, the reader can parse only the second `1` to identify its type. A call to `yyjson_simd_read_opts` alone does not imply a parse of the whole input.
*   A translator can take a C++ argument with its own numeric `items` constraint. For example, `from_json(std::vector<Term>)` can receive terms with a bound on each index. The direct reader can report an index violation before it calls `from_json`, without a document. A read policy, a required field, a variant or another caster can still make the reader retry the whole input through a document. This optimization does not remove the checks that `merge_into` makes before it reads a patch.
*   For two nested ordered ranges of integers, the direct reader can locate a failed numeric `items(items(...))` constraint in the text. For example, `items(items(maximum(5)))` on `std::vector<std::vector<int>>` can report the offending integer without a document. Other constraints on a row or a custom conversion can require a temporary document for the field. Nested ranges of floating-point numbers can require that document even on a successful read.

### Insertion and side effects

*   A registered `array_sink` receives elements from a document for the whole input. It can receive elements before a later failure. The reader does not repeat its `append` calls through a DOM fallback. For ordinary ranges, a fallback can repeat insertion even when the read succeeds. Separate variant trials or explicit casts can deliver the same input again.
*   For eligible custom ranges at the root, the direct reader checks syntax before the first `push_back`. If an element needs a document, the reader can cast that element alone. Other types and read flags can require a document for the whole input.
*   For a [read-only array sink](conversions.md#read-only-array-sinks), the reader checks array constraints in `yyjson::annotations<T>` before the first `append`. A constraint on an enclosing field can fail after delivery.
*   After a failed `read_into` or `merge_into`, the destination remains valid. Its contents are unspecified, except when the [check before the merge](#how-constraints-are-checked) leaves it unchanged.

### Cost of parsing serialized output { #reading-serialized-output }

The [second pass](#when-validation-reads-the-output-back) parses the entire output as `T` and allocates memory for the document. On yyjson 0.11 and later, eligible types that can hold a `yyjson::value` incur this cost on every `write` with `yyjson::with_validation`, even without constraints. `validate(t)` also serializes the value for this pass. A type that cannot hold a real or a `yyjson::value` never needs it.
