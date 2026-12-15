# OpenAPI、オプション、制限 { #openapi-options-and-limits }

## OpenAPI とスキーマコレクション { #openapi-and-schema-collections }

[OpenAPI 3.1 ドキュメント](schema-export.md#build-openapi-31-components)の `components/schemas` オブジェクトを作成するには、`yyjson::schema_collection` を使います。コレクションはスキーマのエクスポートに使います。既存の 3.0 または 3.1 ドキュメントを読み込むには[コードジェネレータ](schema-codegen.md#openapi-component-schemas)を使ってください。

*   コンストラクタは、読み込みポリシー、`yyjson::emit_defaults`、方言、`yyjson::schema_collection::options` を受け取ります。読み込みポリシーは読み込み用スキーマに、`yyjson::emit_defaults` は書き出し用スキーマに適用されます。デフォルトの方言は OpenAPI 3.1 で、`$ref` のデフォルトのプレフィックスは `#/components/schemas/` です。
*   `add<T>()` は `T` の読み込み用スキーマを追加します。`add<T>(yyjson::write_direction)` は書き出し用スキーマを追加します。テンプレート内では `c.template add<T>()` と書きます。
*   `build()` は `result` を返します。`result::schemas()` は依存先を含むすべての定義を返します。戻り値に `$schema` は含まれません。`result::schema<T>()` は明示的に追加した型と変換方向に対応するスキーマを返します。通常、戻り値は `$ref` です。
*   追加していない型や方向を検索すると、`std::logic_error` が送出されます。次の例では、`Marker` は読み込みと書き出しの両方で `Point` を参照しますが、コレクションに `Point` を明示的に登録するのは出力用だけです。
*   ある型の読み込み用スキーマと書き出し用スキーマが異なる場合、定義名は `Name-Input` と `Name-Output` になります。同じ場合、その型の定義は 1 つだけです。

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};

struct Marker
{
    std::string label;
    Point at;
    int size = 1;
};

template <>
inline constexpr auto yyjson::annotations<Point> = yyjson::annotate(yyjson::schema_name("Point"));
template <>
inline constexpr auto yyjson::annotations<Marker> =
    yyjson::annotate(yyjson::schema_name("Marker"), yyjson::field("size", yyjson::default_));

const auto collected = yyjson::schema_collection(yyjson::emit_defaults)
                           .add<Marker>()
                           .add<Marker>(yyjson::write_direction)
                           .add<Point>(yyjson::write_direction)
                           .build();
collected.schema<Marker>().write();
// -> {"$ref":"#/components/schemas/Marker-Input"}
collected.schema<Marker>(yyjson::write_direction).write();
// -> {"$ref":"#/components/schemas/Marker-Output"}
collected.schemas().write();
// -> {"Marker-Input":{"type":"object","properties":{"label":{"type":"string","default":""},
//       "at":{"$ref":"#/components/schemas/Point","default":{"x":0,"y":0}},
//       "size":{"type":"integer","format":"int32","minimum":-2147483648,"maximum":2147483647,"default":1}},
//       "required":["label","at"]},
//     "Marker-Output":{..., "required":["label","at","size"]},
//     "Point":{"type":"object","properties":{"x":{"type":"integer","format":"int32",...,"default":0},
//       "y":{"type":"integer","format":"int32",...,"default":0}},"required":["x","y"]}}
collected.schema<Point>();
// throws std::logic_error: yyjson::schema_collection::result::schema: Point was not added for read
```

`yyjson::emit_defaults` が変更するのは書き出し用スキーマだけです。そのため、`Marker` の定義は 2 つ、`Point` の定義は 1 つになります。

## オプション { #options }

`yyjson::schema_options` で `json_schema` のオプションを設定します。

| メンバ | デフォルト値 | 効果 |
| --- | --- | --- |
| `id` | 空 | スキーマの `$id` です。`id` が空の場合、`$id` は出力されません。 |
| `ref_prefix` | `"#/$defs/"` | 定義を指す各 `$ref` のプレフィックスです。定義の格納先は `$defs` のままです。 |

```cpp
yyjson::json_schema<shop::Item>(yyjson::schema_options{.id = "https://example.com/item.json"});
```

`yyjson::schema_collection::options` には `ref_prefix` メンバがあり、デフォルト値は `"#/components/schemas/"` です。

## 書式 { #formats }

`$schema` と数値型の `format` は方言によって決まります。

| 方言 | `$schema` | 数値型の `format` |
| --- | --- | --- |
| `yyjson::json_schema_2020_12`（`json_schema` のデフォルト） | `https://json-schema.org/draft/2020-12/schema` | なし |
| `yyjson::openapi_3_1`（`schema_collection` のデフォルト） | なし | 整数型は、値を表すビット数が 31 以下なら `int32`、それを超えて 63 以下なら `int64` です。`std::uint64_t` には指定しません。`float` には `float`、`double` には `double` を指定します。 |

`yyjson::format("name")` と `yyjson::format_assertion("name")` は、どちらも `"format": "name"` をエクスポートします。C++ で文字列を検証するのは `format_assertion` だけです。外部のバリデータには区別がつかず、両方を検証することも、どちらも検証しないこともあります。[例外](schema-output.md#exceptions)を参照してください。

スキーマから C++ の型を生成するときに `--formats=assertion` を指定すると、CLI は[各方言で対応している文字列の書式](schema-input.md#string-formats)を受け付けます。`int64` などの数値の書式は有効になりません。

## 制限 { #limits }

*   ライブラリが書き出すのは JSON Schema 2020-12 と OpenAPI 3.1 のスキーマオブジェクトだけです。
*   要素、キー、サブスキーマにはメタデータを指定できません。
*   ライブラリは[明示的に宣言したスキーマ](schema-customization.md#declared-schemas)内の `$ref` を変更しません。
*   C++ ライブラリは実行時にスキーマを読み込みません。[CLI をビルド](schema-codegen.md#build-the-cli)して、コンパイル前に C++ の型を生成してください。

## エラー { #errors }

次の場合、`json_schema` と `build()` は `std::invalid_argument` を送出します。

*   読み込み時に例が拒否された場合です。メッセージの例：`json_schema: the example "x" of Bad::a is not read: expected an integer, got a string; reading int`。
*   宣言したスキーマが JSON オブジェクトでもブール値でもない場合です。メッセージの例：`json_schema: the yyjson::schema of Bad2::a is not an object or a boolean`。
*   `yyjson::schema_extend` のテキストが JSON オブジェクトではない場合です。メッセージの例：`json_schema: the yyjson::schema_extend of X1::a is not an object`。
*   宣言したスキーマのテキストが JSON ではない場合です。メッセージの例：`json_schema: the yyjson::schema of X3::a is not JSON: Read JSON error: unexpected end of data at line 1, column 2, pos 1`。
*   `yyjson::adjacent_tag` を指定したフィールドに `yyjson::examples` がある場合です。メッセージの例：`json_schema: the example 1 of AT::v is not read: a field with yyjson::adjacent_tag reads its tag beside the value`。
*   [caster](schema-customization.md#casters) が変換する値の中に、変換対象の型が再び現れる場合です。メッセージの例：`json_schema: the caster of T converts a value that holds the type again, which has no name in $defs`。
*   2 つの型が同じ名前を持つ場合です。メッセージの例：`json_schema: t1::Same and t2::Same have the same yyjson::schema_name "Same"`。

次の場合はコンパイルエラーになります。

*   `yyjson::write_direction` と一緒に読み込みポリシーを指定した場合、またはこのタグなしで `yyjson::emit_defaults` を指定した場合
*   `yyjson::write_direction`、`yyjson::emit_defaults`、`yyjson::schema_options` のいずれかを 2 回指定した場合、または方言を 2 つ指定した場合
*   `yyjson::schema_name` に `[A-Za-z0-9._-]` 以外の文字を含めた場合、またはフィールドに `yyjson::schema_name` を指定した場合
*   同じフィールド、型、または `yyjson::alt` の選択肢に `yyjson::schema` と `yyjson::schema_extend` を指定した場合
*   [メタデータを指定できない位置](schema-customization.md#metadata)にメタデータを指定した場合
