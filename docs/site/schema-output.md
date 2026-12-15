# Schema output and guarantees

Use this page to interpret an exported document. If you have a schema and need a C++ header, start with [the CLI](schema-codegen.md#build-the-cli) instead.

## Schema generation { #generating-a-schema }

Include `cpp_yyjson_schema.hpp` and call `yyjson::json_schema<T>()`:

```cpp
#include <cpp_yyjson_schema.hpp>
#include <iostream>

namespace shop
{
    enum class Status
    {
        active,
        retired
    };

    struct Item
    {
        std::string name;
        double price = 0;
        std::vector<std::string> tags;
        std::optional<std::string> note;
        Status status = Status::active;
    };
}

template <>
inline constexpr auto yyjson::annotations<shop::Item> =
    yyjson::annotate(yyjson::schema_name("Item"), yyjson::description("An item in the catalog"),
                     yyjson::field("name", yyjson::required, yyjson::min_length(1)),
                     yyjson::field("price", yyjson::minimum(0)),
                     yyjson::field("tags", yyjson::items(yyjson::max_length(16)), yyjson::unique_items));
template <>
inline constexpr auto yyjson::annotations<shop::Status> = yyjson::annotate(yyjson::schema_name("Status"));

int main()
{
    std::cout << yyjson::json_schema<shop::Item>().write(yyjson::WriteFlag::PrettyTwoSpaces) << std::endl;
}
```

The output:

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$defs": {
    "Item": {
      "description": "An item in the catalog",
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "minLength": 1
        },
        "price": {
          "type": "number",
          "minimum": 0,
          "maximum": 1.7976931348623157e308,
          "default": 0.0
        },
        "tags": {
          "type": "array",
          "items": {
            "type": "string",
            "maxLength": 16
          },
          "uniqueItems": true,
          "default": []
        },
        "note": {
          "type": "string"
        },
        "status": {
          "$ref": "#/$defs/Status",
          "default": "active"
        }
      },
      "required": [
        "name",
        "price",
        "tags",
        "status"
      ]
    },
    "Status": {
      "type": "string",
      "enum": [
        "active",
        "retired"
      ]
    }
  },
  "$ref": "#/$defs/Item"
}
```

Follow the root `$ref` to `Item` in `$defs`. The `status` field points to a second definition, `Status`. Compare three fields in `Item`:

*   `price` has a `minimum` from its annotation and a `maximum` from `double`. The initializer supplies `"default":0.0` but does **not** make `price` optional. See [required keys and defaults](#required-keys-and-defaults).
*   `tags` shows how [constraints](rules-constraints.md#constraints) map to [schema keywords](rules-keywords.md#json-schema-keywords). `maxLength` applies to each item, while `uniqueItems` applies to the array.
*   `note` is a `std::optional<std::string>`. The schema allows the key to be absent, but a present value must be a string.

`json_schema<T>(yyjson::write_direction)` exports the write schema. For `shop::Item` it matches the read schema.

To get the text of one definition, read it from `$defs`:

```cpp
auto schema = yyjson::json_schema<shop::Item>();
auto item = (*schema["$defs"].as_object())["Item"].write();
```

## Read and write schemas

The read schema describes JSON before conversion to `T`. The write schema describes JSON after conversion from `T`. [One type can have two schemas](schema-overview.md#read-or-write) even when both conversions use the same fields.

`json_schema<T>` takes tags for the direction, read policies and dialect:

| Tag | Effect |
| --- | --- |
| none | The read schema of `read<T>(json)`. |
| [`yyjson::reject_unknown_keys`](rules-policies.md#read-policies) | Adds `"additionalProperties": false` to each struct. |
| `yyjson::strict`, `yyjson::reject_missing_keys`, `yyjson::reject_null_as_missing`, `yyjson::reject_duplicates` | No change. The read schema already requires these keys and rejects `null` in these fields. JSON Schema has no keyword for a repeated key. |
| `yyjson::write_direction` | The write schema of `write(t)`. |
| [`yyjson::emit_defaults`](rules-fields.md#default-values-and-required-keys) | With `yyjson::write_direction` only. Requires keys that the writer now emits even when equal to their default. Empty optionals and sentinels can still be omitted. |
| `yyjson::json_schema_2020_12`, `yyjson::openapi_3_1` | The dialect. See [Formats](schema-options.md#formats). |
| [`yyjson::schema_options`](schema-options.md#options) | The `$id` and the prefix of each `$ref`. |

Give `yyjson::write_direction`, `yyjson::emit_defaults`, `yyjson::schema_options` and the dialect one time at most. A read policy with `yyjson::write_direction` is a compile error, and so is `yyjson::emit_defaults` without it.

```cpp
struct Account
{
    std::string id;
    int level = 1;
    std::optional<std::string> email;
};

template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("level", yyjson::default_));

yyjson::json_schema<Account>();
// "Account": {"type":"object","properties":{"id":{"type":"string","default":""},
//   "level":{"type":"integer","minimum":-2147483648,"maximum":2147483647,"default":1},
//   "email":{"type":"string"}},"required":["id"]}
yyjson::json_schema<Account>(yyjson::reject_unknown_keys);
// the same, with "additionalProperties":false
yyjson::json_schema<Account>(yyjson::write_direction);
// the same as the read schema
yyjson::json_schema<Account>(yyjson::write_direction, yyjson::emit_defaults);
// the same as the read schema, with "required":["id","level"]
```

The two directions also differ where the conversion is not symmetric. A [translator](rules-casters.md#translator) reads one type and writes another. Its read schema gives the type that `from_json` takes. Its write schema gives the type that `to_json` returns.

A [read-only array sink](conversions.md#read-only-array-sinks) has an array read schema. Its items have the schema of `array_sink<T>::value_type`. The sink has no write schema.

## Schema guarantees { #what-the-schema-guarantees }

Subject to the [exceptions below](#exceptions), the schema gives two guarantees:

*   **Input:** If JSON satisfies the read schema, `yyjson::read<T>` accepts it. Pass the same read policies to `json_schema<T>` and `read<T>`.
*   **Output:** If [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) accepts `t`, the JSON from `yyjson::write(t)` satisfies the write schema. Use the same `emit_defaults` setting for schema generation, validation and writing.

A plain `write` does not check the constraints. Thus it can write a value outside the write schema. Use `yyjson::write(t, yyjson::with_validation)` to check the value and write it in one call.

The converse need not hold. For example, the default reader can accept input that the read schema rejects:

*   An absent object member or trailing position for a field with no declared default. If no annotation or active policy requires the field, the read keeps its value in `T()`. For an `as_array` struct, the schema can still require that [position](rules-fields.md#a-struct-as-a-json-array) through `minItems`.
*   `null` in an ordinary `std::optional` field. Unless a policy such as `yyjson::reject_null_as_missing` prevents it, the reader treats this as a [missing key](validation.md#null-in-a-stdoptional).
*   An element repeated in a `std::set`. The read schema has `uniqueItems`.
*   An object read into a tuple or a `std::array` of key-value pairs whose value types differ. The read schema requires each value to satisfy every value type. For example, `std::tuple<std::pair<std::string, int>, std::pair<std::string, std::string>>` reads `{"a":1,"b":"x"}`, and its read schema rejects it.

### Exceptions

A schema validator and the library can disagree in either direction in the following cases.

#### Checks outside the schema

*   A [declared schema](schema-customization.md#declared-schemas). The library does not compare the declared text with the type. For example, `yyjson::schema_extend(R"({"type":"string"})")` on an `int` field accepts `"x"`, and the read rejects it.
*   [`yyjson::satisfies<f>`](rules-constraints.md#constraints). The schema has no keyword for it. Inside `yyjson::not_`, the subschema becomes `{}`, so `"not": {}` rejects every value. The read applies `f` and can accept the value.
*   A [format](schema-options.md#formats). The library checks only `yyjson::format_assertion`, and many validators check no format. Other validators check the formats of `yyjson::format` too. Then `yyjson::not_(yyjson::format("email"))` accepts `"abc"` in the validator, and the read rejects every string.
*   A [caster](schema-customization.md#casters) that rejects some values of the type that its `from_json` takes. The schema describes that type. For example, a `from_json(const std::string&)` that throws for `"abc"` gives `{"type":"string"}`, and the read rejects `"abc"`. Give the rest of the schema with [`yyjson::schema_extend`](schema-customization.md#declared-schemas).
*   A [read-only array sink](conversions.md#read-only-array-sinks) whose `append` rejects an element. The read can fail even when the input satisfies the array schema.
*   A `pattern`. The program gives the [pattern matcher](rules-formats.md#pattern-matcher) of the library. The validator matches the pattern with its own engine, and the two can disagree.

#### Precision and rounding

A successful read does not guarantee that the resulting C++ value will pass validation for output. The reader checks the JSON number, then converts it to the target type. Rounding can change the shortest decimal text that `write` emits.

| Field and constraint | Accepted input | Plain write after conversion |
| --- | --- | --- |
| `float`, `yyjson::maximum(0.099999999)` | `0.099999999` | `0.1` (above the maximum) |
| `double`, `yyjson::multiple_of(3)` | `9007199254740993` | `9007199254740992.0` (not a multiple of 3) |

[`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) rejects both converted values. These other differences can arise even when the library and validator use the same keywords:

*   A JSON number that is not a 64-bit integer, and that is more precise than a `double`. The read compares the `double` of the number, and the validator can compare the number itself. For example, `yyjson::maximum(9007199254740992)` on a `double` accepts `9007199254740993.0`. Also, `yyjson::maximum(1e20)` on a `double` accepts `100000000000000000001`.
*   A real bound that a `double` does not keep exactly. The schema gives the shortest text of the bound, and the read compares an integer token with the exact `double`. For example, `yyjson::minimum(1000000000000000100.0)` writes `1000000000000000100.0`, and its `double` is `1000000000000000128`. Thus the read rejects `1000000000000000100`. `yyjson::minimum(1000000000000000100)` compares the integer exactly.
*   A written `double` of 2^53 or more in magnitude, with a bound, `yyjson::const_` or `yyjson::enum_`. [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) compares the `double`, and `write` writes its shortest text. That text can give another integer. For example, `yyjson::maximum(72057594037927937)` on a `double` accepts `72057594037927936`, and `write` writes `72057594037927940.0`. A validator that compares the number of the text rejects that JSON.
*   `yyjson::multiple_of`. The read decides exactly on a JSON integer, and on the shortest decimal of a real. A validator can divide in binary reals. Then, for `yyjson::multiple_of(0.1)`, it can reject `0.3` or accept `0.30000000000000004`. A validator can also round a large integer to a binary real. Then, for `yyjson::multiple_of(3)`, it can reject `9007199254740993`.

#### Object members, durations and recursion

*   A repeated key. A validator that keeps only one member accepts `{"a":1,"a":2}` with `maxProperties: 1`. The reader counts two members and rejects it under `yyjson::max_properties(1)`. With `yyjson::reject_duplicates` or `yyjson::strict`, the reader rejects repeated keys even without a size constraint.
*   A `std::chrono::duration` with an integer count. JSON Schema takes `5.0` as an integer, and the read rejects it. `read<int>` reads `5.0`.
*   The depth of a [recursive type](rules-recursive.md#recursive-types). The read rejects JSON deeper than `CPPYYJSON_RECURSION_DEPTH_LIMIT`. The schema has no limit.

`test/test_schema.cpp` checks the guarantees with the validator of [jsoncons](https://github.com/danielaparker/jsoncons).

## Required keys and defaults

Treat `required` and `default` as separate questions. **May the key be absent?** That depends on the field's declared default and the direction. **What value appears in `default`?** That usually comes from constructing `T()`, even for a required key.

A field has a [declared default](rules-fields.md#default-values-and-required-keys) if it has `yyjson::default_` or `yyjson::default_from<f>`, or if it is a `std::optional`. A member initializer such as `double price = 0` alone does not count.

*   The read schema requires the key of each field without a declared default.
*   The write schema requires keys that the writer always emits. `yyjson::emit_defaults` makes ordinary defaulted fields required, but the writer still omits an empty `std::optional` or a field equal to a sentinel.
*   A field of `std::unique_ptr`, `std::shared_ptr`, `yyjson::nullable<U>`, or `std::variant` with `std::monostate` is required. Its type includes `"null"`, and its default is `null`.
*   A `std::optional<U>` field uses the schema of `U`; optionality alone does not add `null`. To distinguish a missing key from explicit `null`, use `std::optional<yyjson::nullable<U>>`. A root `std::optional<U>` includes `null` in its type.

Each schema gives `default` for each field, also for a required key. The value is the value of the field in `T()`, or `f()` for `yyjson::default_from<f>`. The schema gives no `default` in these cases:

*   The field is a `std::optional` that is empty in `T()`.
*   The field has `yyjson::required`.
*   The value violates a constraint of the field, such as an empty string with `yyjson::min_length(1)`.
*   The declared default is a [sentinel](rules-fields.md#default-values-and-required-keys). The key is then not required either.
*   The value cannot be written, such as infinity, or a read under `yyjson::strict` and `yyjson::reject_unknown_keys` rejects its written text. The type of the field cannot be written, such as a `std::chrono` duration.
*   `T` has no default constructor, and the field has no declared default.
*   The field has a text of `yyjson::schema(...)` for the direction of the schema. The text replaces the whole schema of the field, and it can give its own `default`.

The value of a `std::variant` field must be valid against the read schema of its alternative in `T()`. The check includes the settings of its `yyjson::alt`. If those settings have `yyjson::matches`, or if only another alternative takes the value, the field has no `default`.

For an [`as_array` struct](rules-fields.md#a-struct-as-a-json-array), the write schema counts positions through the last field that the writer cannot omit. It excludes trailing empty optionals and positions that can equal a sentinel. A floating-point field outside `std::optional` still counts even with a NaN default, because NaN does not equal itself. An ordinary default also occupies its position. An explicit `yyjson::min_items(n)` can raise the minimum.
