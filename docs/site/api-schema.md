# Schema functions

Include `cpp_yyjson_schema.hpp`. Use `json_schema<T>` for a single root or `schema_collection` for several roots that share definitions. See [Export JSON Schema from a C++ type](schema-export.md) for complete examples.

## `yyjson::json_schema`, `yyjson::schema_options`

Returns a mutable [`yyjson::object`](api-mutable.md#yyjsonobject), not serialized text. Call `.write()` on the result to get JSON.

```cpp
template <typename T, typename... Args>
object json_schema(const Args&... args);

inline constexpr write_direction_t write_direction{};
inline constexpr json_schema_2020_12_t json_schema_2020_12{};
inline constexpr openapi_3_1_t openapi_3_1{};

struct schema_options
{
    std::string_view id = {};
    std::string_view ref_prefix = "#/$defs/";
};
```

`json_schema<T>().write()` returns the **read schema** for `yyjson::read<T>` as text. Only `yyjson::write_direction` selects the **write schema** for `yyjson::write`. See [why the schemas can differ](schema-overview.md#read-or-write) and [what each guarantees](schema-output.md#what-the-schema-guarantees). The optional arguments select:

*   **Direction:** `yyjson::write_direction` describes output from `yyjson::write` instead of input.
*   **Conversion settings:** match the [read policies](api-options.md#read-policies) of `read<T>` or the [`emit_defaults`](api-annotations.md#yyjsonemit_defaults) setting of `write`.
*   **Dialect:** `yyjson::json_schema_2020_12` (default) or `yyjson::openapi_3_1`.
*   **References:** `schema_options::id` sets `$id`. `schema_options::ref_prefix` sets the prefix of each `$ref`.

The compiler rejects unrecognized arguments, a second direction, dialect, `emit_defaults` or `schema_options`, and conversion settings for the wrong direction.

`json_schema` throws `std::invalid_argument` in these cases:

*   The read rejects an example of [`yyjson::examples`](api-constraints.md#schema-metadata).
*   A [`yyjson::schema`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) is not a JSON object or a boolean.
*   Two types have the same `yyjson::schema_name`.

See [Schema customization](schema-customization.md) for names, metadata and declared schemas.

```cpp
struct Account
{
    std::string id;
    int level = 1;
};
template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("level", yyjson::default_));

yyjson::json_schema<Account>().write();
// -> {"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"Account":{"type":"object","properties":
//     {"id":{"type":"string","default":""},"level":{"type":"integer","minimum":-2147483648,"maximum":2147483647,
//     "default":1}},"required":["id"]}},"$ref":"#/$defs/Account"}
```

## `yyjson::schema_collection`

Builds a shared set of definitions, for example the `components/schemas` section of an OpenAPI 3.1 document. Unlike `json_schema<T>`, a collection defaults to **OpenAPI 3.1**.

```cpp
class schema_collection
{
public:
    struct options
    {
        std::string_view ref_prefix = "#/components/schemas/";
    };

    template <typename... Args>
    explicit schema_collection(const Args&... args);

    template <typename T>
    schema_collection& add() &;
    template <typename T>
    schema_collection& add(write_direction_t) &;
    template <typename T>
    schema_collection&& add() &&;
    template <typename T>
    schema_collection&& add(write_direction_t) &&;

    result build() const&;
    result build() &&;

    class result
    {
    public:
        template <typename T>
        const object& schema() const;
        template <typename T>
        const object& schema(write_direction_t) const;
        const object& schemas() const noexcept;
    };
};
```

*   The constructor accepts [read policies](api-options.md#read-policies) for input schemas, `yyjson::emit_defaults` for output schemas, a dialect and `schema_collection::options` for the reference prefix.
*   `add<T>()` adds the read schema of `T`, and `add<T>(yyjson::write_direction)` adds the write schema. In a template, write `c.template add<T>()`.
*   `build()` generates the schemas. It throws `std::invalid_argument` as `json_schema` does.
*   `result::schemas()` gives the definitions of the named types, by their names, without `$schema`. When the read and write schemas of a type differ, the type has the names `Name-Input` and `Name-Output`.
*   `result::schema<T>()` returns the input schema; `result::schema<T>(yyjson::write_direction)` returns the output schema. For a named type, the returned object contains a `$ref`. Requesting a type that was not added in that direction throws `std::logic_error`.

Both `schema<T>()` and `schemas()` return references into the result. Keep the result alive while using them. See [OpenAPI and schema collections](schema-options.md#openapi-and-schema-collections) for naming and reference rules.

```cpp
const auto collected = yyjson::schema_collection().add<Account>().add<Account>(yyjson::write_direction).build();
collected.schema<Account>().write();  // -> {"$ref":"#/components/schemas/Account"}
```
