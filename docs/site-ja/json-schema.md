# スキーマの規則と保証範囲 { #schema-rules-and-guarantees }

C++ ライブラリは、型とその[アノテーション](rules-fields.md#annotations)からスキーマを生成します。[読み込み用と書き出し用のスキーマ](schema-overview.md#read-or-write)が示すのは、それぞれ送信側がどんな JSON を送れるか、受信側がどんな JSON を受け取れるかです。

## JSON Schema

| 呼び出し | 保証内容（[例外](schema-output.md#exceptions)あり） |
| --- | --- |
| `yyjson::json_schema<T>()` | このスキーマを満たす JSON は、同じポリシーを指定した `yyjson::read<T>` で読み込めます。それ以外の JSON も読み込めることがあります。 |
| `yyjson::json_schema<T>(yyjson::write_direction)` | `yyjson::validate` で検証に合格した値を、同じ書き出しオプションで `yyjson::write` に渡すと、このスキーマを満たす JSON が得られます。通常の書き出しでは検証しません。 |

`cpp_yyjson_schema.hpp` をインクルードします（このヘッダは `cpp_yyjson.hpp` をインクルードします）。表のどちらの呼び出しも [`yyjson::object`](api-mutable.md#yyjsonobject) を返します。このオブジェクトのメンバ関数 `write()` を呼び出すと、スキーマのテキストを取得できます。[実行可能なエクスポート例](schema-export.md)を参照してください。

`json_schema<T>` はデフォルトで [JSON Schema 2020-12](https://json-schema.org/draft/2020-12) をエクスポートします。OpenAPI 3.1 の Schema Object を生成するには `yyjson::openapi_3_1` を渡し、`components/schemas` を生成するには [`yyjson::schema_collection`](schema-options.md#openapi-and-schema-collections) を使います。draft-07 と OpenAPI 3.0 を使えるのは [CLI への入力](codegen-cli.md#supported-input-and-limits)だけです。

## 規則の詳細 { #detailed-rules }

*   **エクスポートしたスキーマの読み方：** [定義](schema-output.md#generating-a-schema)、[変換の方向とポリシー](schema-output.md#read-and-write-schemas)、[必須キーとデフォルト値](schema-output.md#required-keys-and-defaults)、[保証範囲と例外](schema-output.md#what-the-schema-guarantees)。
*   **出力のカスタマイズ：** [型名](schema-customization.md#names-of-types)、[メタデータ](schema-customization.md#metadata)、[明示的に宣言するスキーマ](schema-customization.md#declared-schemas)、[オプション](schema-options.md#options)、[書式](schema-options.md#formats)。
*   **型の対応関係：** [バリアント](schema-customization.md#variants)、[caster](schema-customization.md#casters)、[`yyjson::matches<T>`](schema-customization.md#yyjsonmatchest)。
*   **エクスポートに失敗したとき：** [制限](schema-options.md#limits)、[エラー](schema-options.md#errors)。

スキーマから型を生成するには、[CLI をビルド](schema-codegen.md#build-the-cli)するか、[CMake でヘッダを生成](schema-cmake.md#generating-a-header-with-cmake)します。入力規則については、[JSON Schema 2020-12](schema-input.md#generating-types-from-json-schema)、[draft-07](schema-input.md#draft-07-input)、[OpenAPI](schema-input.md#generating-types-from-openapi) の各節を参照してください。
