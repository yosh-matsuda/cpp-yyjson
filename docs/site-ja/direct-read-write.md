# C++ の型で JSON を読み書きする { #read-and-write-c-types }

**データバインディング API** では、JSON を C++ のフィールドに直接読み込み、フィールドの値を出力バッファに直接書き出せます。中間の DOM を作らずに読み書きするこの方式を **Direct Read/Write** と呼びます。[型や入力が対応していれば](#direct-reads-and-writes-or-a-dom)、ライブラリが自動でこの方式を選びます。

| 操作 | 関数 |
| --- | --- |
| 新しい値の読み込み | [`read<T>`](#read-a-nested-configuration) |
| 値の置き換え | [`read_into`](#replace-or-patch) |
| パッチの適用 | [`merge_into`](#replace-or-patch) |
| JSON の書き出し | [`write`](#write-formatted-json) |

## ネストした設定を読み込む { #read-a-nested-configuration }

[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)の `main.cpp` を次のコードに置き換えます。今回はサーバの設定にタグの一覧と、省略可能なデプロイモードを追加します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>
#include <vector>

struct Server
{
    std::string host;
    int port = 80;
};

enum class Mode { dev, prod };

struct Config
{
    Server server;
    std::vector<std::string> tags;
    std::optional<Mode> mode;
};

int main()
{
    const auto input = R"({
        "server": {"host": "localhost", "port": 8080},
        "tags": ["web"]
    })";
    auto config = yyjson::read<Config>(input);
    config.mode = Mode::prod;
    std::cout << yyjson::write(config) << '\n';
}
```

```json
{"server":{"host":"localhost","port":8080},"tags":["web"],"mode":"prod"}
```

ネストした JSON オブジェクトは `Server` に、配列は `std::vector` に変換されます。入力に `mode` がないので、対応する optional は空のままです（この型では `"mode":null` でも同じです）。`Mode::prod` を代入すると、`write` は列挙子の名前を文字列として出力します。[置き換えと部分更新の例](#replace-or-patch)では、更新方法によって `mode` が空になる場合と値が残る場合を比較します。

## Direct Read/Write と DOM 経由の所要時間の比較 { #direct-vs-dom-timing }

`read<T>` は、JSON をパースしながら C++ の型に値を格納できます。`read(json).cast<T>()` は、いったんドキュメントを構築してから `T` に変換します。書き出しでも、`write(t)` は `t` からドキュメントを構築する処理を省いて JSON を生成できます。

[cpp-yyjson 2.6.0 のベンチマーク](benchmark-typed.md)で、1.1 KB のメッセージ `github_event` を使った例です。同じ入力と C++ の型を使い、読み込み先のオブジェクトや出力文字列を毎回新しく作成した場合の[所要時間の中央値](benchmark-method.md)を示します。

| 操作 | 直接 | DOM 経由 |
| --- | ---: | ---: |
| [C++ オブジェクトへの読み込み](benchmark-typed.md#reading-into-c-types) | 0.7002 µs | 0.8897 µs |
| [JSON 文字列への書き出し](benchmark-typed.md#writing-from-c-types) | 0.1808 µs | 0.5263 µs |

[クイックスタート](quick-start.md)では、同じ関数で小さなサーバ設定を読み書きします。[連続して処理する例](quick-start.md#try-with-server)では、読み込み先のオブジェクトと出力文字列を再利用します。より大きなレコードを扱う場合も、`read_into` で[ベクタの確保済み領域](updates-and-memory-reuse.md#reuse-a-c-object)を、`write(t, out)` で[出力バッファ](updates-and-memory-reuse.md#reuse-the-output-string)を再利用できます。

## 置き換えと部分更新の違い { #replace-or-patch }

現在のポートは `8080` です。新しいメッセージにはホスト名しかありません。`main` の最初の `std::cout` の後に次のコードを追加します。`config` のコピーを 2 つ用意すると、同じ初期状態に同じ入力を与えて結果を比較できます。

```cpp
const auto update = R"({"server":{"host":"edge"}})";
auto replacement = config;
yyjson::read_into(update, replacement);
std::cout << yyjson::write(replacement) << '\n';

auto patched = config;
yyjson::merge_into(update, patched);
std::cout << yyjson::write(patched) << '\n';
```

出力の 1 行目は引き続き元の設定です。続く 2 行には、設定全体を置き換えた結果と、パッチを適用した結果がこの順で表示されます。

```text
{"server":{"host":"edge","port":80},"tags":[]}
{"server":{"host":"edge","port":8080},"tags":["web"],"mode":"prod"}
```

*   **`read_into` で設定全体を置き換える：** 結果は `read<Config>(update)` と同じですが、読み込み先のメモリを再利用できます。入力にないポートは初期値の `80` に戻ります。空のベクタは `[]` になります。optional が空なので、`write` は `mode` を出力しません。
*   **`merge_into` で JSON Merge Patch を適用する：** この例で変わるのはホスト名だけです。ポートを `80` に戻すには `{"server":{"port":null}}` を送ってください。パッチ内の配列は元の配列全体を置き換えるため、`{"tags":[]}` を送るとタグがすべて消えます。

ここでは比較のためにコピーを使いました。ループ内では毎回同じオブジェクトを読み込み先に指定すると、[メモリを再利用できます](updates-and-memory-reuse.md#reuse-a-c-object)。呼び出しで例外が発生した場合、読み込み先のオブジェクトは有効ですが、その内容は未規定です。直前の正常な設定を残す必要がある場合は、コピーを更新してください。

## JSON を整形して書き出す { #write-formatted-json }

`auto text = yyjson::write(config);` で、余分な空白のない JSON が得られます。テキストを使い終えるまで、戻り値の `yyjson::json_string` を保持してください。`std::string_view` だけを残しても、バッファの寿命は延びません。

サーバの設定だけをスペース 2 つでインデントして表示するには、`main` の末尾に次のコードを追加します。

```cpp
std::string output;
yyjson::write(config.server, output, yyjson::WriteFlag::PrettyTwoSpaces);
std::cout << output << '\n';
```

```json
{
  "host": "localhost",
  "port": 8080
}
```

呼び出すたびに `output` の内容を上書きし、確保済みの領域を再利用できます。出力先は、書き出すデータとは別に用意してください。デフォルトのフラグで無限大を書き出そうとした場合など、出力できない値があると `yyjson::write_error` が発生します。書き出す前にフィールドの制約を確認するには、[出力時の検証](validation-and-errors.md#validate-before-writing)を使ってください。

## 想定外の入力を拒否する { #reject-unexpected-input }

デフォルトでは、`read<Config>` は未知のキーを無視します。`Server` が認識しない設定を検出するには、`reject_unknown_keys` を使います。必須キーの欠落やキーの重複も拒否するには、`strict` を追加します。`main` の本体を次のコードに置き換えます。

```cpp
const auto input = R"({
    "server": {"host": "localhost", "port": 8080, "debug": true},
    "tags": ["web"]
})";
try
{
    auto config = yyjson::read<Config>(
        input, yyjson::strict, yyjson::reject_unknown_keys);
    std::cout << yyjson::write(config) << '\n';
}
catch (const yyjson::read_error& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
catch (const yyjson::bad_cast& e)
{
    if (!e.path().empty()) std::cerr << e.path() << ": ";
    std::cerr << e.message() << '\n';
    return 1;
}
```

```text
/server/debug: the object has a key that is not allowed
```

JSON の構文に誤りがあると `read_error` が発生します。この例では JSON の構文は正しいものの、余分なキーが読み込みポリシーに違反しています。`bad_cast` は JSON Pointer `/server/debug` でそのキーの位置を示します。`strict` だけを指定した場合は読み込みに成功し、出力から `debug` が消えます。

`debug` を削除し、両方のポリシーを指定したまま、次の変更を個別に試します。

| `server` 内の変更 | 診断メッセージ |
| --- | --- |
| `port` を省略 | `/server: the required key "port" is missing` |
| `port` を 2 回指定 | `/server/port: the object has a duplicate key` |
| `"port":"8080"` を指定 | `/server/port: expected an integer, got a string` |

`strict` を指定すると、C++ 側で `int port = 80` と初期値を設定していても、キーは省略できません。ポートの省略を許可するには、[デフォルト値を宣言してください](field-names-and-defaults.md#supply-a-default-for-a-missing-key)。`std::optional` 型のフィールド `mode` は引き続き省略できます。`port` には整数が必要なので、[読み込みポリシー](rules-policies.md#read-policies)を指定しなくても文字列の `"8080"` は拒否されます。

## 直接の読み書きと DOM の使い分け { #direct-reads-and-writes-or-a-dom }

直接読み書きするには、[同梱のバックエンドまたは yyjson 0.12.0 以降](installation.md#use-an-existing-yyjson)が必要です。読み込みでは、型や入力フラグによっては[一時ドキュメントが必要です](api-functions.md#direct-reads-and-the-fallback-to-a-document)。書き出しでは、DOM の参照に値を書き込む caster が[一時ドキュメントを使います](api-functions.md#direct-output-and-temporary-documents)。

名前が事前に分からないキーを残すには、[DOM を編集する](dom.md)か、[追加のキーをマップに保存](unknown-keys-and-values.md#keep-unknown-keys)してください。形式が変わるフィールドが 1 つだけなら、[C++ の値と JSON の値を組み合わせて使えます](mixed.md)。
