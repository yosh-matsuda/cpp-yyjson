# Schema customization

## Names of types

By default the library names structs and enumerations in `$defs` after their C++ types. Each `::` becomes `.`, and each other character outside `[A-Za-z0-9._-]` becomes `_`. For example, `ns::Box<int>` becomes `ns.Box_int_`.

Use `yyjson::schema_name("Name")` in the [type annotations](rules-fields.md#annotations) to keep a public name stable across C++ renames. You can name a struct, an enumeration, a variant or a type with a caster. Variants and types with casters appear in `$defs` only if named.

An empty name or a character outside `[A-Za-z0-9._-]` causes a compile error. If two types share a name, `json_schema` throws `std::invalid_argument`.

The schema can give one type more than one definition:

*   A struct whose keywords see the key of an [internal tag](rules-tags.md#internal-tag) takes the definition `Name-key`, where `key` is the key of the tag. For example, an alternative with `yyjson::additional_properties(false)` must accept the key of the tag.
*   A [caster](#casters) with two `from_json` forms can read a field in another way than an element. The field takes the definition `Name-field`.
*   A [collection](schema-options.md#openapi-and-schema-collections) gives `Name-Input` and `Name-Output` when the read and write schemas of a type differ.

An explicit `yyjson::schema_name` takes precedence over an automatically derived name like `Name-field`. On conflict the library appends a suffix such as `_2` to the derived name.

## Metadata

These settings add annotation keywords to the exported schema without changing how the program reads or writes data.

| Setting | Keyword |
| --- | --- |
| `yyjson::title("text")` | `title` |
| `yyjson::description("text")` | `description` |
| `yyjson::deprecated` | `"deprecated": true` |
| `yyjson::read_only` | `"readOnly": true` |
| `yyjson::write_only` | `"writeOnly": true` |
| `yyjson::examples("json", ...)` | `examples` |

Place metadata on a struct, enumeration, variant or type with a caster, on a field in `yyjson::field`, or on a `yyjson::alt` alternative. Metadata precedes the generated keywords. Field metadata stays on the field, beside `$ref` if the type has a definition in `$defs`.

A [`yyjson::transparent`](api-annotations.md#yyjsontransparent) struct exports the schema of its single field. When both supply the same annotation, the struct's value wins.

Pass each example as JSON text to `yyjson::examples`. On export, the library reads each example with the field's constraints. If the read fails, `json_schema` throws `std::invalid_argument`. The read schema keeps the input example; the write schema serializes the converted C++ value.

```cpp
struct Price
{
    double amount = 0;
    std::string currency = "USD";
    int legacy_code = 0;
};

template <>
inline constexpr auto yyjson::annotations<Price> = yyjson::annotate(
    yyjson::schema_name("Price"), yyjson::title("Price"), yyjson::examples(R"({"amount":2,"currency":"EUR","legacy_code":0})"),
    yyjson::field("amount", yyjson::minimum(0), yyjson::description("The amount in the currency")),
    yyjson::field("currency", yyjson::min_length(3), yyjson::max_length(3), yyjson::examples(R"("USD")", R"("EUR")")),
    yyjson::field("legacy_code", yyjson::deprecated, yyjson::read_only));

auto out = yyjson::json_schema<Price>(yyjson::write_direction);
(*out["$defs"].as_object())["Price"].write();
// -> {"title":"Price","examples":[{"amount":2.0,"currency":"EUR","legacy_code":0}],"type":"object",
//     "properties":{"amount":{"description":"The amount in the currency","type":"number","minimum":0,
//     "maximum":1.7976931348623157e308,"default":0.0},"currency":{"examples":["USD","EUR"],"type":"string",
//     "minLength":3,"maxLength":3,"default":"USD"},"legacy_code":{"deprecated":true,"readOnly":true,
//     "type":"integer","minimum":-2147483648,"maximum":2147483647,"default":0}},
//     "required":["amount","currency","legacy_code"]}
```

The read schema gives the example as `{"amount":2,...}`. The write schema gives `2.0`, because `write` writes a `double` in that form.

Metadata on these positions is a compile error:

*   A field of `yyjson::extra_keys`, `yyjson::pattern_properties` or `yyjson::extra_items`
*   A subschema, such as in `yyjson::items` or `yyjson::not_`.

## Declared schemas

The library cannot derive the schema of some types, such as a caster that reads a JSON value. Give the schema by hand with these settings:

*   `yyjson::schema(R"({...})")` replaces the generated schema. `yyjson::schema({.read = "...", .write = "..."})` gives one text for each direction. A direction without a text keeps the generated schema.
*   `yyjson::schema_extend(R"({...})")` adds keywords to the generated schema. A keyword of the same name replaces the generated keyword. The added keywords come at the end. On a field, the generated `default` stays, and a `default` in the text replaces it.

Give either setting to a type or field. For a `yyjson::alt` alternative, pass a pointer to a `constexpr` setting. A type, field or alternative takes only one of the two. The text of `yyjson::schema` must be a JSON object or a boolean. `true` gives no keyword, and `false` gives `"not": {}`. The text of `yyjson::schema_extend` must be a JSON object.

```cpp
struct Rgb
{
    unsigned char r = 0, g = 0, b = 0;
};

template <>
struct yyjson::caster<Rgb>
{
    static std::string to_json(const Rgb& c)
    {
        char text[8];
        std::snprintf(text, sizeof(text), "#%02x%02x%02x", c.r, c.g, c.b);
        return text;
    }
    static Rgb from_json(const std::string& s)
    {
        unsigned r = 0, g = 0, b = 0;
        if (s.size() != 7 || std::sscanf(s.c_str(), "#%2x%2x%2x", &r, &g, &b) != 3) throw std::invalid_argument("not #rrggbb");
        return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b)};
    }
};

template <>
inline constexpr auto yyjson::annotations<Rgb> = yyjson::annotate(
    yyjson::schema_name("Rgb"), yyjson::schema(R"({"type":"string","pattern":"^#[0-9a-f]{6}$"})"));

struct Theme
{
    Rgb background;
    int width = 80;
};

template <>
inline constexpr auto yyjson::annotations<Theme> = yyjson::annotate(
    yyjson::field("background", yyjson::description("The color behind the text")),
    yyjson::field("width", yyjson::schema_extend(R"({"$comment":"columns","maximum":200})")));

yyjson::json_schema<Theme>().write();
// -> {"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"Theme":{"type":"object",
//     "properties":{"background":{"description":"The color behind the text","$ref":"#/$defs/Rgb","default":"#000000"},
//     "width":{"type":"integer","minimum":-2147483648,"default":80,"$comment":"columns","maximum":200}},
//     "required":["background","width"]},"Rgb":{"type":"string","pattern":"^#[0-9a-f]{6}$"}},"$ref":"#/$defs/Theme"}
```

*   The library does not check the keywords of a declared text against the type. A declared schema that accepts more than the read is an [exception](schema-output.md#exceptions) to the guarantees.
*   The library copies the text as it is. It does not change a `$ref` in the text. Write each `$ref` for the place where the schema is.
*   `json_schema` throws `std::invalid_argument` when a text is not JSON. It also throws it when the text of `yyjson::schema` is not a JSON object or a boolean. A text of `yyjson::schema_extend` that is not a JSON object makes it throw too.

## Variants

| C++ type | Keyword |
| --- | --- |
| `std::variant`, `yyjson::any_of_variant` | `anyOf`. When each alternative gives only a JSON type, the schema merges them into one `type`, such as `["integer","string"]`. |
| `yyjson::one_of_variant` | `oneOf` in the read schema and in the write schema. The schema keeps `oneOf` also when each alternative gives only a JSON type. A variant of one alternative gives the schema of that alternative alone, because `oneOf` of one schema accepts the same values. |
| [internal tag](rules-tags.md#internal-tag) | `oneOf`. Each alternative is a `$ref` with `properties` that give the `const` of the tag and `required` that gives its key. |
| [adjacent tag](rules-tags.md#adjacent-tag) | The value can match any alternative. The key of the tag takes `enum` of the names. `if` and `then` connect each name to its alternative. If the tag names a `std::monostate`, both the read and write schemas require the value to be `null`. With an unnamed `std::monostate`, a non-null value requires the tag. A separate tag field can have its own `required` rule. |

The generator cannot round-trip the schema of a field with `internal_tag`. The tag constraint is beside each `$ref`, outside the referenced struct. For the second alternative, generation stops with `expected alternatives of distinct JSON types`. Use a required string tag in each struct for a schema that the generator can read.

## Casters

The schema of a type with a [user-defined caster](rules-casters.md#user-defined-casters) comes from the C++ type that the caster converts:

*   A caster whose `from_json` takes a C++ type gives the schema of that type. For example, `from_json(const std::string&)` gives `{"type":"string"}`.
*   A [translator](rules-casters.md#translator) gives the type of `from_json` in the read schema and the type of `to_json` in the write schema.
*   A caster whose `from_json` takes a JSON value, such as `yyjson::json_view`, gives `{}` in the read schema. Declare its schema with [`yyjson::schema`](#declared-schemas).
*   A caster with two `from_json` forms reads a field through the form that reads into an existing value. Other positions read through the form that returns a value. The field can thus take the definition `Name-field`.
*   The [constraints on a field of a caster type](rules-constraints.md#values-that-a-caster-reads) check the JSON that the caster reads. The schema gives them as keywords.

## `yyjson::matches<T>`

[`yyjson::matches<T>`](rules-conditions.md#values-of-the-dom-that-read-as-a-type) in a combinator gives the schema of `T`. A named type gives a `$ref` to its definition. For example, `yyjson::not_(yyjson::matches<Circle>)` on a `yyjson::value` field gives `{"not":{"$ref":"#/$defs/Circle"},"default":null}`.

In a subschema of `yyjson::all_of`, `yyjson::any_of`, `yyjson::one_of` or `yyjson::prefix_items`, the schema can find `T` only in two cases. `T` is a kind of JSON, such as `bool`, `double`, `std::string` or a DOM type. Or another setting of the same type has `yyjson::matches<T>` outside such a subschema. In other cases, `json_schema` is a compile error.
