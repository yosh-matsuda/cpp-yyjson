# C++ の型から JSON Schema を出力する { #export-json-schema-from-a-c-type }

1 つの C++ の型から、呼び出し元が送信できる JSON と受け取る JSON の形式を示せます。この例では、呼び出し元はサーバ設定の `port` を省略できます。サーバは[レスポンスに必ずポート番号を含めます](#describe-the-output)。

[読み込みと書き出し](schema-overview.md#read-or-write)の対象は、スキーマ文書ではなくサーバ設定です。ヘッダ `cpp_yyjson_schema.hpp` には、通常のデータバインディング API が含まれます。コードジェネレータは不要です。

## 読み込み用スキーマを生成する { #generate-a-read-schema }

次のコードを[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)の `main.cpp` として使います。同じコマンドでビルドして実行します。プログラムは JSON Schema 2020-12 ドキュメントを出力します。

```cpp
#include "cpp_yyjson_schema.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::schema_name("Server"),
    yyjson::field("host", yyjson::required, yyjson::min_length(1)),
    yyjson::field("port", yyjson::default_,
                  yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    auto schema = yyjson::json_schema<Server>(yyjson::reject_unknown_keys);
    std::cout << schema.write(yyjson::WriteFlag::PrettyTwoSpaces) << '\n';
}
```

`json_schema<Server>` は `read<Server>` に渡す入力の形式を記述します。`schema.write` はそのスキーマをテキストで返します。ルートの `$ref` は `#/$defs/Server` を指します。参照先の定義で、次の規則を確認します（ここでは簡潔に表示しています）。

```json
{
  "type": "object",
  "properties": {
    "host": {"type": "string", "minLength": 1},
    "port": {"type": "integer", "minimum": 1, "maximum": 65535, "default": 80}
  },
  "required": ["host"],
  "additionalProperties": false
}
```

*   `yyjson::required` を指定すると、`host` がない入力は読み込み時に拒否されます。`min_length(1)` により `""` も拒否されます。
*   `yyjson::default_` を指定すると、スキーマは `port` を省略した入力も受け付けます。このアノテーションを削除すると、`int port = 80` によって `default` の値は引き続き設定されますが、`port` は `required` に加わります。[必須キーとデフォルト値](schema-output.md#required-keys-and-defaults)を参照してください。
*   `yyjson::reject_unknown_keys` を指定すると、オブジェクトは未知のキーを許可しません。`prot` のようなキーのスペルミスを拒否するには、`yyjson::read<Server>(text, yyjson::reject_unknown_keys)` のように読み込み時にも同じポリシーを渡してください。

`json_schema` は `yyjson::object` を返します。参照と定義を一緒に保存するため、オブジェクト**全体**をファイルに書き出します。[スキーマ名](schema-customization.md#names-of-types)、[メタデータ](schema-customization.md#metadata)、[制約とキーワードの対応](rules-keywords.md#json-schema-keywords)を参照してください。

## 書き出し用スキーマを生成する { #describe-the-output }

サーバのレスポンスの形式を記述するには、`Server` の定義はそのままにして、`schema` を生成する呼び出しを次のように置き換えます。

```cpp
auto schema = yyjson::json_schema<Server>(
    yyjson::write_direction, yyjson::emit_defaults);
```

| スキーマ | `required` | JSON で `port` を省略できるか |
| --- | --- | --- |
| 読み込み用 | `["host"]` | 省略できます。読み込み時に `80` を補います。 |
| 書き出し用（`emit_defaults` あり） | `["host","port"]` | 省略できません。値が `80` でも書き出します。 |
| 書き出し用（`emit_defaults` なし） | `["host"]` | 省略できます。値が `80` なら `port` を書き出しません。 |

`yyjson::write(server, yyjson::emit_defaults, yyjson::with_validation)` は値を検証し、`port` の値が `80` でも書き出します。`write` で `emit_defaults` を省く場合は、書き出し用スキーマの生成時にも省いてください。

`write_direction` と一緒に `reject_unknown_keys` などの読み込みポリシーを渡さないでください。[読み込み用と書き出し用のスキーマ](schema-output.md#read-and-write-schemas)と [`json_schema` のオプション](api-schema.md#yyjsonjson_schema-yyjsonschema_options)を参照してください。

## 外部のバリデータが検証する範囲 { #check-what-another-validator-will-enforce }

そのままスキーマに反映される規則もあります。例えば、[リモートバックアップの規則](validation-recipes.md#require-a-field-when-another-field-is-true)は `if` と `then` としてエクスポートされるため、JSON Schema 2020-12 のバリデータでも `remote` が `true` の場合に `bucket` を必須にできます。

`read<T>` と外部のバリデータに同じ入力を与えてテストします。バリデータではエクスポートしたスキーマを使います。特に、次の点で結果が異なることがあります。

*   [caster](schema-customization.md#casters) は、入力型に合う値でも拒否することがあります。エクスポート時には型と[入力配列の制約](validation-recipes.md#check-the-input-array-and-the-converted-value)を記述できますが、`satisfies` の述語を JSON Schema に変換することはできません。
*   `format` と `format_assertion` は同じキーワードを生成します。[無効な日付を試して](validation-recipes.md#reject-an-invalid-calendar-date)、バリデータがこのキーワードに従って検証するかどうかを確認してください。
*   同じ `pattern` でも、2 つの正規表現エンジンで一致する文字列が異なることがあります。例えば `^.$` は、[C++ の `std::regex` を使うパターンマッチャ](rules-formats.md#pattern-matcher)では 1 バイトに一致しますが、Unicode 対応の ECMAScript エンジンでは Unicode の 1 コードポイントに一致します。テストケースには `é` のようなマルチバイト文字も含めます。

他のサービスでも適用しなければならない規則には、[スキーマのキーワードに対応する制約](rules-keywords.md)を優先してください。読み込みと書き出しそれぞれの制限は、[スキーマの保証範囲](schema-output.md#what-the-schema-guarantees)を参照してください。

## OpenAPI 3.1 コンポーネントを生成する { #build-openapi-31-components }

リクエストに `Server` が含まれ、レスポンスには同じ `Server` とステータスが含まれるとします。先ほどのインクルード、`Server`、そのアノテーションはそのまま使います。`main` を次の構造体と関数に置き換えます。

```cpp
struct Status
{
    Server server;
    bool online = false;
};

int main()
{
    auto result = yyjson::schema_collection(yyjson::emit_defaults)
                      .add<Server>()
                      .add<Server>(yyjson::write_direction)
                      .add<Status>(yyjson::write_direction)
                      .build();

    std::cout << result.schemas().write() << '\n';
    std::cout << result.schema<Server>().write() << '\n';
    std::cout << result.schema<Status>(yyjson::write_direction).write() << '\n';
}
```

プログラムは 3 つの JSON オブジェクトを、行ごとに 1 つずつ出力します。

1.  最初のオブジェクトを OpenAPI 3.1 ドキュメントの `components.schemas` の下に配置します。このオブジェクトには `Server-Input`、`Server-Output`、`Status` が含まれます。コレクションは書き出し時に `emit_defaults` を適用するため、`port` が必須になるのは出力だけです。
2.  リクエストボディのスキーマには `{"$ref":"#/components/schemas/Server-Input"}` を使います。
3.  レスポンスボディのスキーマには `{"$ref":"#/components/schemas/Status"}` を使います。このスキーマの `server` は `Server-Output` を参照します。

コレクションのデフォルトは OpenAPI 3.1 です。読み込みと書き出しで定義が一致する場合は、同じ定義を共有します。パスや操作、OpenAPI 3.0 ドキュメントは生成しません。Schema Object を 1 つだけエクスポートするには、`json_schema<T>` に `yyjson::openapi_3_1` を渡してください。

API については [`schema_collection`](api-schema.md#yyjsonschema_collection) を、命名規則と検索規則については[コレクション](schema-options.md#openapi-and-schema-collections)を参照してください。すでに OpenAPI ドキュメントがある場合は、[コンポーネントから C++ の型を生成](schema-codegen.md#openapi-component-schemas)してください。

## 公開スキーマの名前を固定する { #keep-a-public-schema-name-stable }

クライアントが `#/$defs/Timeout` を参照している状態で、C++ の構造体の名前を変更するとします。公開名が C++ の識別子に依存しないように、`schema_name` を明示的に設定します。データ形式を変更せずに単位を記載することもできます。

```cpp
#include "cpp_yyjson_schema.hpp"
#include <iostream>

struct WaitPolicy
{
    int seconds;
};

template <>
inline constexpr auto yyjson::annotations<WaitPolicy> = yyjson::annotate(
    yyjson::schema_name("Timeout"),
    yyjson::field("seconds", yyjson::required,
                  yyjson::minimum(1), yyjson::maximum(60),
                  yyjson::description("Wait time in seconds"),
                  yyjson::examples("15"),
                  yyjson::schema_extend(R"({"x-unit":"s"})")));

int main()
{
    auto schema = yyjson::json_schema<WaitPolicy>();
    std::cout << schema["$ref"].write() << '\n';
    std::cout << yyjson::write(WaitPolicy{15}) << '\n';
}
```

```text
"#/$defs/Timeout"
{"seconds":15}
```

説明、例、拡張キーワード `x-unit` はスキーマに含まれ、ペイロードには含まれません。[例は JSON テキストとして](schema-customization.md#metadata)渡してください。C++ のソースコード中の `"15"` は JSON の数値 `15` を表します。エクスポート時に、例がフィールドの制約を満たすかどうかを検証します。

キーワードの追加には `schema_extend` を、[生成したスキーマの置き換えには `schema`](schema-customization.md#declared-schemas) を使います。どちらも実行時の検証を追加しません。この例のスキーマでは、`required` が `{}` を拒否し、`seconds` がある場合は `minimum` と `maximum` が値の範囲を制限します。
