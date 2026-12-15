# JSON Schema とコード生成 { #json-schema-and-code-generation }

C++ の型は、メモリ上の値の構造を表します。JSON Schema は、プログラム間でやり取りする JSON の形式を定めます。同じ C++ の型を使っていても、読み込む JSON と書き出す JSON で規則が異なることがあります。

**入力の JSON** → `read<T>` → **C++ の値** → `write` → **出力の JSON**

## 入力と出力で規則が異なる理由 { #read-or-write }

例えば、サーバが設定を受け取るときはポート番号を省略できますが、レスポンスには必ずポート番号を含めるとします。[この例の `Server` 型](schema-export.md)では、`yyjson::default_` を使って `port` のデフォルト値を `80` と宣言します。

**入力：** 次のどちらの設定を読み込んでも、同じ C++ の値になります。いずれも `server.port` は `80` です。

*   `{"host":"localhost"}`
*   `{"host":"localhost","port":80}`

**出力：** サーバは、ポート番号が `80` でも書き出すように `yyjson::emit_defaults` を指定します。どちらの入力に対しても、次のレスポンスを返します。

```json
{"host":"localhost","port":80}
```

**読み込み用スキーマ**は、送信側に `port` を省略できることを伝えます。**書き出し用スキーマ**は、受信側に `port` が必ず含まれることを伝えます。共通の規則で `port` を必須にすると最初の入力を拒否してしまい、省略可能にすると受信側にはポート番号が必ず届くかどうかが分かりません。

読み込み用と書き出し用のスキーマが一致することもあります。`yyjson::emit_defaults` を指定しなければ、通常、値が `80` のときは `port` を書き出しません。この場合、どちらのスキーマでもキーを省略できます。

[未知のキーの扱い](schema-output.md#read-and-write-schemas)や、数値を読み込んで文字列を書き出す[独自の変換](schema-customization.md#casters)によっても、スキーマに違いが生じることがあります。

## 読み込み用と書き出し用の選び方 { #choose-a-direction }

読み込みと書き出しは、**自分のプログラムが実行時に JSON をどう扱うか**を指します。同じ HTTP リクエストでも、クライアントは JSON を書き出し、サーバは読み込みます。レスポンスでは逆になります。

| プログラムの動作 | C++ の型からスキーマを生成する場合 | スキーマから C++ の型を生成する場合 |
| --- | --- | --- |
| JSON を C++ の値に読み込む | [`yyjson::json_schema<T>()`](schema-export.md#generate-a-read-schema) | `--model=read`（デフォルト） |
| C++ の値を JSON として書き出す | [`yyjson::json_schema<T>(yyjson::write_direction)`](schema-export.md#describe-the-output) | `--model=write` |

**C++ の型がある場合**は、実際にデータを扱う関数の設定に合わせてスキーマを生成します。読み込み用には `read<T>` と同じ読み込みポリシーを渡してください。書き出し時に `emit_defaults` を指定する場合は、書き出し用スキーマの生成時にも指定してください。

**スキーマがある場合**は、生成する C++ の型でデータをどう表すかを[モデル](schema-codegen.md#choose-a-read-or-write-model)で選びます。どちらを選んでも生成されるのは C++ ヘッダです。

例えば、`port` を省略可能とし、デフォルト値に `80` を指定した**同じスキーマ**から、両方のモデルを生成します。読み込み用モデルでは、入力に `port` がなければ `80` を補います。書き出し用モデルでは、`port` を省略するか、明示的に `80` を送るかを選べます。スキーマの `required` に `port` が含まれていれば、どちらのモデルでも必須です。

## 手元の定義から生成する { #starting-point }

| 手元にある定義 | 生成できるもの |
| --- | --- |
| C++ の型とそのアノテーション | [JSON Schema 2020-12](schema-export.md) |
| 複数の C++ の型 | [OpenAPI 3.1 のスキーマコンポーネント](schema-export.md#build-openapi-31-components) |
| JSON Schema 2020-12 または draft-07 | [型とアノテーションを含む C++ ヘッダ](schema-codegen.md#json-schema-input) |
| OpenAPI 3.0 または 3.1 | [コンポーネントのスキーマに対応する C++ の型](schema-codegen.md#openapi-component-schemas) |

スキーマのエクスポートには C++ ライブラリだけを使います。C++ の型を生成するには、[オプションの CLI をビルド](schema-codegen.md#build-the-cli)し、JSON を渡します（[YAML は事前に変換](schema-codegen.md#convert-yaml-to-json)します）。生成したヘッダをプログラムに組み込んでコンパイルします。プログラムは実行時にスキーマを読み込みません。

## 検証の範囲 { #what-gets-checked }

読み込み時には、[読み込み用スキーマが許可する入力](schema-output.md#what-the-schema-guarantees)以外も受け付けることがあります。通常の書き出しでは制約を検証しません。書き出す前に値を検証するには `yyjson::write(value, yyjson::with_validation)` を使ってください。

CLI がサポートするのは[各方言の一部](codegen-cli.md#supported-input-and-limits)です。CLI の[警告](schema-diagnostics.md#read-a-warning)を確認してから、生成した型を信頼できるかどうかを判断します。スキーマのエクスポートと型の生成という 2 つの変換は、互いの逆変換ではありません。例えば、[内部タグを使うバリアント](schema-customization.md#variants)からエクスポートしたスキーマは、CLI では読み込めません。
