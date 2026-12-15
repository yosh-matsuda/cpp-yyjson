# JSON Schema とコード生成 { #json-schema-and-code-generation }

手元にある定義に応じて、生成方法を選びます。

| 手元にある定義 | 生成できるもの |
| --- | --- |
| C++ の型とそのアノテーション | [JSON Schema 2020-12](schema-export.md) |
| 複数の C++ の型 | [OpenAPI 3.1 のスキーマコンポーネント](schema-export.md#build-openapi-31-components) |
| JSON Schema 2020-12 または draft-07 | [型とアノテーションを含む C++ ヘッダ](schema-codegen.md#json-schema-input) |
| OpenAPI 3.0 または 3.1 | [コンポーネントのスキーマに対応する C++ の型](schema-codegen.md#openapi-component-schemas) |

スキーマのエクスポートには C++ ライブラリだけを使います。C++ の型を生成するには、[オプションの CLI をビルド](schema-codegen.md#build-the-cli)し、JSON を渡します（[YAML は事前に変換](schema-codegen.md#convert-yaml-to-json)します）。生成したヘッダをプログラムに組み込んでコンパイルします。プログラムは実行時にスキーマを読み込みません。

## 読み込み用と書き出し用の選択 { #read-or-write }

**自分のプログラム**が JSON を読み込むか、書き出すかに応じて選びます。例えば、リクエストはクライアントが書き出し、サーバが読み込みます。`--model` は [HTTP での役割](schema-input.md#generating-types-from-openapi)を選ぶオプションではありません。

*   **読み込み：** `yyjson::json_schema<T>()` は入力を記述します。`read<T>` と同じポリシーを渡してください。
*   **書き出し：** `yyjson::json_schema<T>(yyjson::write_direction)` は出力を記述します。

CLI で生成する C++ の型は、読み込み用と書き出し用でデフォルト値の扱いが異なることがあります。例えば、サーバ設定のスキーマで `port` を省略可能とし、デフォルト値に `80` を指定したとします。CLI が標準で生成する読み込み用の型（`--model=read`）は、入力に `port` がなければ `80` を補います。書き出し用の型（`--model=write`）では、[`port` を省略することも、明示的に `80` を送ることもできます](schema-codegen.md#choose-a-read-or-write-model)。

## 検証の範囲 { #what-gets-checked }

読み込み時には、[エクスポートしたスキーマが許可する入力](schema-output.md#what-the-schema-guarantees)以外も受け付けることがあります。通常の書き出しでは制約を検証しません。出力を検証するには `yyjson::write(value, yyjson::with_validation)` を使ってください。

CLI がサポートするのは[各方言の一部](codegen-cli.md#supported-input-and-limits)です。CLI の[警告](schema-diagnostics.md#read-a-warning)を確認してから、生成した型を信頼できるかどうかを判断します。スキーマのエクスポートと型の生成という 2 つの変換は、互いの逆変換ではありません。例えば、[内部タグを使うバリアント](schema-customization.md#variants)からエクスポートしたスキーマは、CLI では読み込めません。
