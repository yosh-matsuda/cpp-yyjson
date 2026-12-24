# コード生成時のエラーと警告 { #diagnose-a-generation-failure }

入力ファイルを指定して [CLI](schema-codegen.md#build-the-cli) を実行し、標準エラー出力の最初の診断メッセージを確認します。`record.json#/allOf/1/additionalProperties` のようなパスは、ファイル名と、**スキーマ内**の位置を示す JSON Pointer からなります。プログラムが読み込もうとしたレコードを指しているわけではありません。

## `allOf` 内で追加のキーを拒否するオブジェクトを修正する { #fix-a-closed-object-in-allof }

次の内容を `record.json` として保存します。ここでの目的は、`id` を必須とし、`name` を許可して、それ以外のキーをすべて拒否することです。

```json
{
  "allOf": [
    {
      "type": "object",
      "properties": {"id": {"type": "string"}},
      "required": ["id"]
    },
    {
      "type": "object",
      "properties": {"name": {"type": "string"}},
      "additionalProperties": false
    }
  ]
}
```

```sh
cpp-yyjson-codegen record.json --root-name Record -o record.hpp
```

コマンドの終了ステータスは 1 です。

```text
record.json#/allOf/1/additionalProperties: closed object excludes an allOf property
```

配列の添字は 0 から始まるので、`/allOf/1` は **2 つ目**のオブジェクトです。このオブジェクトでは `additionalProperties: false` により、自身が宣言したキーしか許可しません。最初のオブジェクトは `id` を必須としていますが、2 つ目はこれを禁止しています。両方の条件を満たすレコードはありません。

2 つ目のオブジェクトを次の内容に置き換えます。

```json
{
  "type": "object",
  "properties": {"id": {}, "name": {"type": "string"}},
  "additionalProperties": false
}
```

コマンドをもう一度実行します。空のスキーマ `{}` を使うと、制約を追加せずに `id` をキーの一覧に含められます。最初のオブジェクトの規則により、このキーは引き続き必須で、値は文字列に限られます。生成された `Record` は `{"id":"42"}` を受け付け、`{"id":"42","other":1}` を拒否します。[CLI が対応するスキーマの完全な例と `allOf` の制限](schema-input.md#object-products-in-json-schema)を参照してください。

## 警告の読み方 { #read-a-warning }

生成に成功しても、すべての規則が保持されるとは限りません。例として、次の内容を `typo.json` として保存します。

```json
{
  "type": "object",
  "properties": {"host": {"type": "string", "minLenght": 1}}
}
```

```sh
cpp-yyjson-codegen typo.json -o host.hpp
```

```text
typo.json#/properties/host/minLenght: warning [unknown-keyword] [schema]: no dialect defines this keyword, so the generator ignores it
```

最初の角括弧内には**警告の種類**が、2 つ目の角括弧内には影響を受ける**操作**が表示されます。この例では、ジェネレータが入力スキーマのキーワードを無視したため、生成した型にデータを読み込むときに空のホスト名を受け付けます。`minLenght` を `minLength` に変更し、ヘッダを再生成します。

| 警告の種類 | 確認すること |
| --- | --- |
| `unknown-keyword` | キーワードのスペルミスですか。それとも無視してもよい拡張ですか。 |
| `schema-quality` | `default` がプロパティの制約に違反していませんか。 |
| `metadata-loss` | 生成した型をスキーマとしてエクスポートする場合に、省略されたメタデータが必要ですか。[書き出し用モデルの例](schema-codegen.md#choose-a-read-or-write-model)を参照してください。 |
| `rejects-valid` | `INT64_MAX` を超える整数など、スキーマでは有効でも C++ の型の範囲に収まらない値が入力に含まれる可能性はありますか。 |
| `accepts-invalid` | パターンが省略された場合などに、スキーマが拒否するデータを読み込み時に受け付ける可能性はありますか。 |
| `output-unchecked` | 生成した書き出し用モデルから、出力に必要な検証が抜けていませんか。省略された規則は `with_validation` でも検証できません。 |

`read` と `write` はデータ変換に関する操作を、`schema-read` と `schema-write` は生成した型からエクスポートできるスキーマに関する操作を示します。入力の 1 か所から複数の警告が出ることがあります。

## 指定した警告でビルドを停止する { #fail-the-build-on-selected-warnings }

スペルミスをコンパイル前に検出して処理を止めるには、**修正前の**ファイルに対して次のコマンドを実行します。

```sh
cpp-yyjson-codegen typo.json --warnings-as-errors=unknown-keyword -o host.hpp
```

今度は診断メッセージに `error [unknown-keyword]` と表示されます。コマンドの終了ステータスは 1 で、既存の `host.hpp` は変更されません。コンパイル前に終了ステータスを確認します。`--warnings-as-errors` にリストを指定しない場合、すべての警告をエラーとして扱います。このオプションは `yyjson::read<T>` のデータ処理には影響しません。

## 症状別の確認項目 { #find-the-next-check }

| 症状 | 次の手順 |
| --- | --- |
| モデルが `patternProperties` に違反する値を受け付ける | 生成されたヘッダに `pattern_properties` アノテーションがあるか確認します。[2 つのパターンを指定した例](schema-input.md#routing-keys-to-pattern-fields)では、2.6.0 の Release 版 CLI はどちらのアノテーションも出力しませんでした。[2.7.0 でヘッダを再生成し、再ビルドします](upgrade-27.md#regenerate-headers)。 |
| `OpenAPI documents require --input=openapi` | [OpenAPI モードを使い](schema-codegen.md#openapi-component-schemas)、`--root-name` を省略します。YAML で JSON の解析エラーが出る場合は、[先に変換します](schema-codegen.md#convert-yaml-to-json)。 |
| `$ref` を解決できない | [参照元のディレクトリまたは draft-07 の URI 登録を確認します](schema-codegen.md#resolve-references-across-files)。 |
| `schema nesting exceeds 100 levels` | [生成する型の深さを確認します](codegen-cli.md#supported-input-and-limits)。ネストしたスキーマを参照先の定義に移しても、2020-12 の深さのカウントはリセットされません。 |
| パターンが原因でコンパイルに失敗する | 型を使う前に[パターンマッチャを用意します](rules-formats.md#pattern-matcher)。`--no-pattern` を指定すると、モデルが受け付ける値が変わります。 |
| コンパイルしたプログラムが JSON を拒否する | [入力内の不正な値の位置を特定します](validation-and-errors.md#locate-a-bad-value)。スキーマのエクスポート中に例外が発生した場合は、[スキーマのエクスポート時のエラー](schema-options.md#errors)を確認します。 |
