# Read policies

A read policy makes a read reject JSON that the [default rules](validation.md#what-a-read-checks) accept. See [examples of missing and duplicate keys](validation-and-errors.md#reject-missing-or-duplicate-keys) and [unknown keys](unknown-keys-and-values.md#reject-unknown-keys). Each policy is a tag:

| Policy | The read throws `yyjson::bad_cast` when |
| --- | --- |
| `yyjson::reject_unknown_keys` | an object read into a struct has a key that names no field of the struct |
| `yyjson::reject_missing_keys` | an object read into a struct does not have the key of a field without a default. A `std::optional` field and a field with `yyjson::default_` or `yyjson::default_from<f>` have a default |
| `yyjson::reject_null_as_missing` | a `std::optional` field gets a [`null` that the reader would treat as a missing key](validation.md#null-in-a-stdoptional) |
| `yyjson::reject_duplicates` | an object read into a struct, a map or a tuple of key-value pairs has a key twice, or an array read into a set has an element twice |
| `yyjson::strict` | `reject_missing_keys`, `reject_null_as_missing` or `reject_duplicates` would reject the input |

`yyjson::strict` does not reject unknown keys. A program that reads JSON from a newer writer can then use `strict` and still accept the keys that the newer writer adds. Give `yyjson::reject_unknown_keys` together with `strict`, or make the struct [closed](validation.md#closed-structs), to reject them too.

## Specify read policies { #giving-the-policies }

Give the policies after the `ReadFlag`, in any number and order:

```cpp
struct Point
{
    int x;
    int y;
};

auto p = yyjson::read<Point>(R"({"x":1,"y":2})", yyjson::strict);
auto q = yyjson::read<Point>(R"({"x":1,"y":2})", yyjson::ReadFlag::AllowComments, yyjson::strict, yyjson::reject_unknown_keys);
yyjson::read<Point>(R"({"x":1})", yyjson::strict);
// throws: the required key "y" is missing (line 1, column 1, pos 0); reading the key "y" of Point
```

`read<T>`, `read_into`, `merge_into`, `cast<T>` and the member function `cast<T>` of a JSON value take the policies.

A struct can also declare the policies that every read of it uses, as a setting of [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate):

```cpp
struct Request
{
    std::string method;
    std::optional<int> id;
};

template <>
inline constexpr auto yyjson::annotations<Request> = yyjson::annotate(yyjson::reject_unknown_keys);

yyjson::read<Request>(R"({"method":"get","verbose":true})");
// throws: the object has a key that is not allowed at /verbose (line 1, column 27, pos 26); reading Request
```

The policies of a struct apply only to the objects read into that struct. They do not apply to the types of its fields. A read uses the policies of the call together with the policies of the struct. A policy can only add a check, so neither one can turn off a check of the other.

A [user-defined caster](rules-casters.md#user-defined-casters) that casts a value in its `from_json` reads it with the policies of the call around it.

## Checks for each policy { #what-the-policies-check }

*   `reject_unknown_keys`: the keys of the fields and the key of a [tag](rules-tags.md#tagged-variants) are known. The key of a [skipped field](rules-fields.md#skipped-fields) is unknown. A map accepts every key. The policy of the call applies to every struct of the read. It also applies to the alternatives that a [`yyjson::one_of_variant`](rules-variants.md#exactly-one-alternative) counts. It applies to the type of a [`yyjson::matches<T>`](rules-conditions.md#values-of-the-dom-that-read-as-a-type) too. Thus the policy can make a `yyjson::not_`, a `yyjson::if_then_else`, the setting `yyjson::one_of` or a `yyjson::one_of_variant` accept a value that it rejects without the policy. `additionalProperties: false` does the same in JSON Schema.
*   `reject_missing_keys`: only a field with a default may be left out. These fields have a default: a `std::optional` field, a field with [`yyjson::default_` or `yyjson::default_from<f>`](rules-fields.md#default-values-and-required-keys), and a field of a struct with `yyjson::default_`. A [transparent](rules-fields.md#a-struct-as-the-value-of-its-field) struct over a `std::optional` has one too, and so does a type whose caster declares such a [`presence_type`](rules-casters.md#presence-type). A pointer, a `std::variant` with `std::monostate`, a `yyjson::nullable` and a [`yyjson::indirect`](api-utilities.md#yyjsonindirect) need their keys. An [untagged `std::variant`](rules-variants.md#untagged-variants) does not read an object into a struct alternative that lacks one of these keys. It tries the other alternatives, so a map or a `yyjson::value` alternative still reads the object.
*   `reject_null_as_missing`: For a `std::optional<U>` field, this policy rejects `null` only if the reader would treat it as a missing key. If `U` can read `null`, the policy does not change how the field reads it. The same rule applies to an object member whose type is a transparent struct around the optional, and to one whose caster declares the optional as its [`presence_type`](rules-casters.md#presence-type).
    The policy does not affect array elements, map values or the root. With `yyjson::as_array`, a field at a fixed position cannot use `null` to signal omission, even without this policy.
    A `yyjson::indirect<std::optional<int>>` field accepts `null` and keeps the optional's value. If that member first occurs with `null`, `read_into` keeps the field's value from `T()`.
*   `reject_duplicates`: a struct, a map, a multimap, a tuple of key-value pairs and the object of a tagged variant reject a repeated key. A `std::set` and a `std::unordered_set` reject a repeated element. A `std::multiset` accepts it.

`merge_into` applies the policies to the JSON patch:

*   `reject_unknown_keys` and `reject_duplicates` check the keys of the patch.
*   `reject_missing_keys` does not check the keys that the patch leaves out, because the merged object keeps those fields. It rejects `null` for a field without a default, since `null` gives the field its value in `T()`.
*   `reject_null_as_missing` does not apply to the fields of a merged object.
*   A value that the patch replaces as a whole is read with every policy.

## The cost of the policies

A read without a policy checks no key. With a policy, `read<T>`, `read_into` and `merge_into` check a struct for unexpected or missing members only when its keys differ from its fields in order. The `cast<T>` of a JSON value checks the keys of each object that it reads into a struct. This holds also for a value that `read<T>` reads into a temporary document.

With `yyjson::strict` or `yyjson::reject_duplicates`, a successful direct read of a `std::map`, `std::unordered_map` or `std::flat_map` detects repeats while filling the map. This takes one pass in `read<T>`, `read_into` and a `merge_into` that reads a replacement value. A merge into an existing map checks for repeats before applying the patch. A multimap, a range of pairs and a tuple that reads an object also check before the read. A DOM cast compares keys in pairs for objects of at most 16 members. For larger objects it sorts the keys.
