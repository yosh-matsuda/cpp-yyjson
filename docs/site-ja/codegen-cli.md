# `cpp-yyjson-codegen` コマンドリファレンス { #cpp-yyjson-codegen-command-line-reference }

1 つの JSON ドキュメントから C++ ヘッダを生成します。インストール手順と、生成したヘッダを使うプログラムの全体は「[CLI をビルドする](schema-codegen.md#build-the-cli)」で確認できます。

```text
cpp-yyjson-codegen <schema.json|-> [options]
```

標準入力から JSON を読み込むには `-` を指定します。`-o` を指定しない限り、ヘッダは標準出力に書き出されます。診断メッセージの出力先は標準エラー出力です。

## オプション { #options }

値の指定方法はオプションによって異なります。表に従い、`--model=write` のように等号で値を指定するか、`--namespace api` のように別の引数で値を渡します。

| オプション | 動作 |
| --- | --- |
| `-h`、`--help` | 使い方を表示して終了します。 |
| `--input=json-schema`、`--input=openapi` | JSON Schema（デフォルト）か OpenAPI ドキュメントを選びます。どちらも JSON 形式で指定する必要があります。 |
| `--model=read`、`--model=write` | プログラムが受け取る JSON には `read`（デフォルト）、送信する JSON には `write` を使います。[モデル](schema-codegen.md#choose-a-read-or-write-model)によって、キーの欠落を生成したフィールドでどう表すかが変わります。[HTTP での役割](schema-input.md#generating-types-from-openapi)を指定するオプションではありません。 |
| `--namespace NS` | `app::api` などの名前空間に宣言を配置します。デフォルトはグローバル名前空間です。 |
| `--root-name NAME` | JSON Schema のルートに対応する型の名前を指定します。省略すると、CLI が `title` から C++ の名前を決め、タイトルがなければ `Root` を使います。`--input=openapi` とは併用できません。 |
| `--map=std::map`、`--map=std::unordered_map`、`--map=std::flat_map` | `extra_keys` を含め、辞書に使うコンテナを選びます。デフォルトは `std::map` です。`std::flat_map` には C++23 と対応する標準ライブラリが必要です。 |
| `--cpp26` | 宣言に直接アノテーションを付けます。生成したヘッダを使う側で C++26 のアノテーションに対応している必要があります。デフォルトでは C++20 のコードを生成します。 |
| `--formats=assertion` | 読み込み時と検証時に文字列の書式をチェックします。デフォルトでは `format` はアノテーションです。書式を検証するモードでは、[入力の方言ごとに CLI が対応する書式](schema-input.md#string-formats)の一覧にない名前があると生成を中止します。 |
| `--no-pattern` | 可能な範囲でパターンの検証を省略します。[パターンマッチャ](rules-formats.md#pattern-matcher)は不要になりますが、検証が緩くなる場合があり、警告が出ます。[分岐の条件](schema-input.md#dropping-pattern-checks)によっては、このオプションを指定すると生成できません。 |
| `--resource URI FILE` | [draft-07 の入力](schema-codegen.md#resolve-references-across-files)に限り、取得先の絶対 URI にローカルファイルを登録します。リソースごとに繰り返し指定します。 |
| `--warnings-as-errors` | 警告が 1 件でもあれば生成に失敗します。 |
| `--warnings-as-errors=CLASS,...` | 指定した[種類の警告](schema-diagnostics.md#read-a-warning)だけをエラーとして扱います（例：`--warnings-as-errors=accepts-invalid,output-unchecked`）。ほかの警告も引き続き表示します。 |
| `-o HEADER`、`--output HEADER` | ヘッダをファイルに書き出します。スキーマのエラーや、エラーとして扱う警告が発生しても、既存のヘッダは変更しません。 |
| `--depfile PATH` | 生成するヘッダの依存関係を Make 形式の規則として書き出します。`-o` または `--output` が必要です。 |
| `--cmake-stamp PATH` | 依存関係の規則のターゲットに CMake のスタンプファイルを使います。`--depfile` が必要です。[CMake のヘルパー](schema-cmake.md#generating-a-header-with-cmake)がこのオプションを指定します。 |

ヘッダ、依存関係ファイル、スタンプファイルには、それぞれ異なるパスを指定します。いずれにも入力ファイルと同じパスを指定しないでください。CMake のビルド中にヘッダを生成するには、[`cpp_yyjson_generate`](schema-codegen.md#generate-the-header-with-cmake) を使います。

## 終了ステータス { #exit-status }

| ステータス | 意味 |
| --- | --- |
| `0` | 成功。ヘルプの表示や、エラー扱いしない警告を伴う生成も含みます。 |
| `1` | 不正な JSON、スキーマやコード生成のエラー、またはエラー扱いの警告です。[失敗の原因を調べる方法](schema-diagnostics.md)を参照してください。 |
| `2` | 未知のオプションを指定した、処理の起点となる入力ファイルを開けない、ヘッダを書き出せないなど、コマンドラインまたはツールのエラーです。 |

## 対応する入力形式と制限 { #supported-input-and-limits }

CLI による型の生成は、各方言の仕様の一部にだけ対応しています。生成に成功しても、仕様全体を検証したことにはなりません。一方、C++ から[出力できる](schema-export.md)のは JSON Schema 2020-12 または OpenAPI 3.1 の Schema Object だけです。

2.6.0 の CLI では、警告なしで[パターン用のフィールドが欠落する](schema-input.md#routing-keys-to-pattern-fields)ことがありました。[2.7.0 の CLI でヘッダを再生成してください](upgrade-27.md#regenerate-headers)。

| 入力 | 指定方法 | 生成の起点 |
| --- | --- | --- |
| JSON Schema 2020-12 | デフォルトです。`$schema` を明示する場合は `https://json-schema.org/draft/2020-12/schema` を指定します。 | [ルートオブジェクト](schema-codegen.md#json-schema-input)（マップも可）を指定できます。[1 つの文字列に対する複数の分岐](schema-input.md#alternatives-on-one-string)にも一部対応しています。 |
| JSON Schema draft-07 | `$schema` に `http://json-schema.org/draft-07/schema#` を指定します（末尾の `#` は省略可能）。 | [オブジェクト、1 つの文字列に対する複数の分岐、またはそのいずれかの定義への参照](schema-input.md#draft-07-input)を指定できます。 |
| OpenAPI 3.0 または 3.1 | `--input=openapi` とドキュメントの `openapi` バージョンで指定します。 | [`components/schemas` の項目ごとに名前付きの型を 1 つ生成します](schema-codegen.md#openapi-component-schemas)。ドキュメントのルート、パス、操作は対象外です。[`readOnly` と `writeOnly` の規則](schema-input.md#generating-types-from-openapi)を確認してください。 |

*   **オブジェクト：** 宣言したプロパティはフィールドになります。追加のキーを許可するオブジェクトでは、[`extra_keys` のマップ](schema-input.md#maps-and-object-properties)に追加のキーを保持できます。許可しないオブジェクトでは追加のキーを拒否します。C++26 のリフレクションを使わない場合、構造体のフィールド数は追加キー用とパターン用のフィールドを含めて最大 100 です。
*   **値：** `integer` は `std::int64_t`、`number` は `double` に対応します。[範囲と精度](schema-input.md#numeric-types)、[デフォルト値](schema-input.md#scalar-types-and-defaults)を確認してください。`items` に単一のスキーマを指定した[配列](schema-input.md#arrays)は `std::vector` になります。タプル形式の `items`、`prefixItems`、`contains` には対応していません。
*   **スキーマの合成：** JSON Schema では、[`allOf`、`anyOf`、`oneOf`](schema-codegen.md#combine-schemas-and-select-alternatives) の一部の形式に対応しています。任意のスキーマを自由に組み合わせられるわけではありません。
*   **深さ：** 2020-12 と OpenAPI では、ルートまたは各コンポーネントの下に最大 100 階層までネストできます。プロパティ、配列の要素、値がスキーマの `additionalProperties`、パターンに対応する値、候補、参照は、それぞれ 1 階層分深くなる場合があります。`yyjson::indirect` になる参照では深さは増えません。[ネストの規則](schema-input.md#nesting-depth)と [draft-07 の制限](schema-input.md#draft-07-input)を参照してください。
*   **コンパイル：** 長いリテラルや候補の多いバリアントについては、[コンパイラの制限](schema-input.md#compiler-limits)を確認してください。設定によっては、より新しい C++ 規格やパターンマッチャも必要です。
*   **ファイル：** CLI はリモートのドキュメントを取得せず、YAML も解析しません。[YAML を JSON に変換し](schema-codegen.md#convert-yaml-to-json)、[参照はローカルで解決](schema-codegen.md#resolve-references-across-files)してください。
