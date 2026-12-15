# スキーマ関連の関数 { #schema-functions }

`cpp_yyjson_schema.hpp` をインクルードしてください。ルートが 1 つなら `json_schema<T>`、複数のルートで定義を共有するなら `schema_collection` を使ってください。完全な例は、[C++ の型から JSON Schema をエクスポートする](schema-export.md)を参照してください。

## `yyjson::json_schema`, `yyjson::schema_options`

シリアライズしたテキストではなく、変更可能な [`yyjson::object`](api-mutable.md#yyjsonobject) を返します。JSON を取得するには、戻り値に対して `.write()` を呼び出してください。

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

`json_schema<T>().write()` がテキストで返すのは、`yyjson::read<T>` の**読み込み用スキーマ**です。`yyjson::write_direction` を指定した場合に限り、`yyjson::write` の**書き出し用スキーマ**を生成します。[スキーマが異なる理由](schema-overview.md#read-or-write)と[それぞれの保証範囲](schema-output.md#what-the-schema-guarantees)を参照してください。省略可能な引数で、次の項目を指定できます。

*   **方向：** `yyjson::write_direction` を指定すると、入力の代わりに `yyjson::write` の出力を記述します。
*   **変換設定：** `read<T>` の[読み込みポリシー](api-options.md#read-policies)または `write` の [`emit_defaults`](api-annotations.md#yyjsonemit_defaults) の設定に合わせてください。
*   **方言：** `yyjson::json_schema_2020_12`（デフォルト）または `yyjson::openapi_3_1` を指定します。
*   **参照：** `schema_options::id` で `$id` を設定します。`schema_options::ref_prefix` で各 `$ref` のプレフィックスを設定します。

認識できない引数を渡した場合、方向、方言、`emit_defaults`、`schema_options` のいずれかを重複して指定した場合、または方向に合わない変換設定を指定した場合は、コンパイラが拒否します。

次の場合、`json_schema` は `std::invalid_argument` を送出します。

*   読み込み処理が [`yyjson::examples`](api-constraints.md#schema-metadata) の例を拒否した場合。
*   [`yyjson::schema`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) が JSON オブジェクトでもブール値でもない場合。
*   2 つの型が同じ `yyjson::schema_name` を持つ場合。

名前、メタデータ、宣言したスキーマについては、[スキーマのカスタマイズ](schema-customization.md)を参照してください。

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

OpenAPI 3.1 ドキュメントの `components/schemas` セクションなど、共有する定義の集合を構築します。`json_schema<T>` とは異なり、コレクションのデフォルトは **OpenAPI 3.1** です。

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

*   コンストラクタには、入力スキーマ用の[読み込みポリシー](api-options.md#read-policies)、出力スキーマ用の `yyjson::emit_defaults`、方言、参照のプレフィックスを指定する `schema_collection::options` を渡せます。
*   `add<T>()` は `T` の読み込み用スキーマを、`add<T>(yyjson::write_direction)` は書き出し用スキーマを追加します。テンプレート内では `c.template add<T>()` と書いてください。
*   `build()` はスキーマを生成します。`json_schema` と同じ場合に `std::invalid_argument` を送出します。
*   `result::schemas()` は、名前のある型の定義を型名ごとに、`$schema` を含めずに返します。ある型の読み込み用と書き出し用のスキーマが異なる場合、その型には `Name-Input` と `Name-Output` という名前が付きます。
*   `result::schema<T>()` は入力スキーマを、`result::schema<T>(yyjson::write_direction)` は出力スキーマを返します。名前のある型の場合、戻り値のオブジェクトには `$ref` が含まれます。指定した方向で追加していない型を要求すると、`std::logic_error` が送出されます。

`schema<T>()` と `schemas()` はどちらも、生成結果の内部への参照を返します。参照を使っている間は、生成結果を破棄しないでください。命名と参照の規則については、[OpenAPI とスキーマコレクション](schema-options.md#openapi-and-schema-collections)を参照してください。

```cpp
const auto collected = yyjson::schema_collection().add<Account>().add<Account>(yyjson::write_direction).build();
collected.schema<Account>().write();  // -> {"$ref":"#/components/schemas/Account"}
```
