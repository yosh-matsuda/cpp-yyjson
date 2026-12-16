# スキーマから C++ の型を生成する { #generate-c-from-a-schema }

`cpp-yyjson-codegen` はスキーマから C++ ヘッダを生成します。ここでは、生成した C++ の型とそのアノテーションを合わせて**モデル**と呼びます。[プログラムでの JSON の扱い方](schema-overview.md#choose-a-direction)に応じてモデルを選びます。

この例では、まず**読み込み用モデル**を使います。プログラムが `{"host":"localhost"}` を読み込むと、生成した型がデフォルトのポート番号を補うため、`localhost:80` と表示されます。[書き出し用モデル](#choose-a-read-or-write-model)では、ポート番号を送るかどうかをプログラムで選べます。

API 仕様書がある場合は、[OpenAPI コンポーネントのスキーマ](#openapi-component-schemas)にも同じツールとビルド手順を使います。YAML の場合は、先に[ドキュメントを JSON に変換](#convert-yaml-to-json)します。

## CLI をビルドする { #build-the-cli }

Git、CMake、C コンパイラ、[C++20 コンパイラ](installation.md#requirements)を用意し、空のディレクトリで作業を始めます。次のコマンドでは、POSIX シェルと、Ninja や Unix Makefiles などの単一構成ジェネレータを使います。ライブラリと CLI の両方を、カレントディレクトリ直下の `local` にインストールします。以降のコマンドも、同じシェルで作業を始めたディレクトリから実行します。

```sh
git clone --depth 1 --branch v2.7.0 https://github.com/yosh-matsuda/cpp-yyjson.git
cmake -S cpp-yyjson -B tools-build -DCMAKE_BUILD_TYPE=Release -DCPPYYJSON_BUILD_CODEGEN=ON -DCPPYYJSON_BUILD_TEST=OFF
cmake --build tools-build --config Release
cmake --install tools-build --config Release --prefix "$PWD/local"
export PATH="$PWD/local/bin:$PATH"
cpp-yyjson-codegen --help
```

デフォルトでは CLI はインストールされません。ヘッダを生成した後、プログラムに必要なのはライブラリだけです。

## JSON Schema の入力 { #json-schema-input }

次の内容を `server.json` として保存します。このオブジェクトでは空でない `host` が必須です。ポート番号は 1 から 65535 までの範囲で指定できます。これら以外のキーは拒否されます。

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "type": "object",
  "properties": {
    "host": {"type": "string", "minLength": 1},
    "port": {"type": "integer", "minimum": 1, "maximum": 65535, "default": 80}
  },
  "required": ["host"],
  "additionalProperties": false
}
```

`--model=read`（デフォルト）を指定して `incoming.hpp` を生成します。JSON Schema の `default` はデフォルト値を示します。キーを省略したときにその値を補うのは、生成された C++ コードです。

```sh
cpp-yyjson-codegen server.json --namespace incoming --root-name Server --model=read -o incoming.hpp
```

ヘッダを開きます。`incoming::Server` には、`std::string host` と、`80` で初期化した `std::int64_t port` があります。生成された `yyjson::annotations` は、読み込み時に受け付けるキーと値を指定します。

デフォルトの方言は 2020-12 です。この例で **draft-07** を試すには、`$schema` の値を `http://json-schema.org/draft-07/schema#` に変更して、同じコマンドを実行します。参照の扱いと対応するキーワードの違いは、[draft-07 の入力](schema-input.md#draft-07-input)を参照してください。

## ヘッダを使うプログラムをコンパイルする { #compile-a-consumer }

`incoming.hpp` と同じディレクトリに `main.cpp` を保存します。

```cpp
#include "incoming.hpp"
#include <iostream>

int main()
{
    const auto server = yyjson::read<incoming::Server>(
        R"({"host":"localhost"})");
    std::cout << server.host << ':' << server.port << '\n';
}
```

次の内容を `CMakeLists.txt` として保存します。生成されたヘッダは `cpp_yyjson.hpp` をインクルードします。ライブラリのターゲットをリンクすると、インクルードディレクトリとバックエンドが設定されます。

```cmake
cmake_minimum_required(VERSION 3.16)
project(consumer LANGUAGES CXX)

find_package(cpp_yyjson CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE cpp_yyjson::cpp_yyjson)
```

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$PWD/local"
cmake --build build
./build/consumer
```

```text
localhost:80
```

実行ファイルは `server.json` を開きません。スキーマを変更したら、ヘッダを再生成して再コンパイルするか、[両方を CMake で自動化](#generate-the-header-with-cmake)してください。

## 読み込み用か書き出し用かを選ぶ { #choose-a-read-or-write-model }

送信側が `port` を省略しても、明示的に `80` を送っても、読み込み用モデルには `80` が入ります。このモデルでも書き出せますが、格納した値からはどちらの入力だったかを判別できません。

出力に `port` を含めるかどうかを選ぶには、書き出し用モデルを使います。別の名前空間を指定し、**同じスキーマ**から 2 つ目のヘッダを生成します。

```sh
cpp-yyjson-codegen server.json --namespace outgoing --root-name Server --model=write -o outgoing.hpp
```

`/properties/port/default` について `metadata-loss` の警告が 2 件出ます。書き出し用モデルでは `std::optional<std::int64_t>` を使い、値を設定するまでキーを省略したままにします。この型から[スキーマをエクスポート](schema-export.md)しても、読み込み用と書き出し用のどちらのスキーマにも、このデフォルト値は含まれません。

`main.cpp` を次のプログラムに置き換え、`cmake --build build` と `./build/consumer` をもう一度実行します。

```cpp
#include "incoming.hpp"
#include "outgoing.hpp"
#include <iostream>

int main()
{
    const auto input = yyjson::read<incoming::Server>(
        R"({"host":"localhost"})");
    outgoing::Server output{};
    output.host = input.host;
    std::cout << yyjson::write(output, yyjson::with_validation) << '\n';
    output.port = input.port;
    std::cout << yyjson::write(output, yyjson::with_validation) << '\n';
}
```

```text
{"host":"localhost"}
{"host":"localhost","port":80}
```

`with_validation` はプログラムが渡した値を検証します。通常の書き出しでは検証しません。省略できるキーでも JSON の `null` を受け付けるとは限りません。この例で `port` を指定する場合、値は整数でなければなりません。

## CMake でヘッダを生成する { #generate-the-header-with-cmake }

**最初の**プログラムのビルドを自動化するには、[ヘッダを 1 つだけ使う `main.cpp`](#compile-a-consumer) に戻します。手動で生成した `incoming.hpp` をコンパイラが使わないように、インクルードを `#include "model.hpp"` に変更します。`CMakeLists.txt` で CMake の最低バージョンを `3.21` に引き上げ、次の内容を追記します。

```cmake
cpp_yyjson_generate(consumer server.json
    OUTPUT generated/model.hpp
    NAMESPACE incoming ROOT_NAME Server MODEL read)
```

`cmake --build build` をもう一度実行します。CMake は `build/generated/model.hpp` を生成し、そのディレクトリをインクルードパスに追加して、スキーマと参照先ファイルの変更を追跡します。`server.json` の `default` を `443` に変更して、再ビルドします。今度はプログラムが `localhost:443` を出力します。

Ninja、Makefiles、Visual Studio、Xcode のいずれかを使ってください。[CMake の引数とクロスコンパイルの手順](schema-cmake.md#generating-a-header-with-cmake)を参照してください。

## OpenAPI コンポーネントのスキーマ { #openapi-component-schemas }

CLI は OpenAPI **3.0 または 3.1** の JSON を読み込みます。逆に、C++ ライブラリが[エクスポートできるのは OpenAPI 3.1 のコンポーネント](schema-export.md#build-openapi-31-components)だけです。

**`--model` は HTTP での役割を選ぶオプションではありません。** レスポンスを読み込むクライアントも、リクエストを読み込むサーバも `--model=read` を使います。

OpenAPI 3.0 では、必須プロパティに `readOnly` が付いていれば、必須になるのはレスポンスだけです。`writeOnly` が付いていれば、リクエストだけで必須です。共通のモデルではどちらも省略できるため、CLI の警告には、そのプロパティが必須となる側が示されます。3.1 では、ジェネレータはアノテーションと `required` のリストを保持します。[OpenAPI の入力規則](schema-input.md#generating-types-from-openapi)を参照してください。

[CLI をビルド](#build-the-cli)した後、次の内容を `api.json` として保存します。

```json
{
  "openapi": "3.1.0",
  "info": {"title": "Servers", "version": "1"},
  "paths": {},
  "components": {
    "schemas": {
      "Server": {
        "type": "object",
        "properties": {"host": {"type": "string"}},
        "required": ["host"]
      },
      "Status": {
        "type": "object",
        "properties": {"server": {"$ref": "#/components/schemas/Server"}},
        "required": ["server"]
      }
    }
  }
}
```

```sh
cpp-yyjson-codegen api.json --input=openapi --namespace api -o api.hpp
```

この例は `"openapi": "3.0.3"` でも動作します。`components.schemas` の各エントリから型名が決まるので、`--root-name` は省略します。CLI が生成するのは `api::Server` と `api::Status` で、ドキュメントのルートや HTTP クライアントは生成しません。パスや操作も検証しません。

次の `main.cpp` を[先ほどの手順でビルド](#compile-a-consumer)します。プログラムを実行すると `localhost` が出力されます。

```cpp
#include "api.hpp"
#include <iostream>

int main()
{
    const auto status = yyjson::read<api::Status>(
        R"({"server":{"host":"localhost"}})");
    std::cout << status.server.host << '\n';
}
```

## YAML を JSON に変換する { #convert-yaml-to-json }

CLI が受け付けるのは JSON だけです。この例では YAML 1.2 パーサと、[CLI のビルド用に取得したソース](#build-the-cli)に含まれる Python の変換ツールを使います。`cpp-yyjson-codegen` に `PATH` が通っていて、Python 3 で `venv` と `pip` が使えることを確認します。以下のコマンドは、**`cpp-yyjson` があるディレクトリから** POSIX シェルで実行します。まず、次の内容を `switch.yaml` として保存します。

```yaml
openapi: 3.0.3
info: {title: Switch, version: '1'}
paths: {}
components:
  schemas:
    Mode: {type: string, enum: [on, off, 2026-01-01]}
```

```sh
python3 -m venv .venv
.venv/bin/python -m pip install ruamel.yaml
.venv/bin/python cpp-yyjson/tools/codegen/yaml_to_json.py < switch.yaml > switch.json
cpp-yyjson-codegen switch.json --input=openapi --namespace api -o switch.hpp
```

`switch.json` を確認すると、`on`、`off`、`2026-01-01` はすべて文字列です。変換ツールは小数に Python の `float` を使うため、精度が重要な上限値、下限値、デフォルト値を確認してください。参照先の YAML ファイルも変換し、`$ref` のパスを JSON ファイルのパスに変更してください。生成したプログラムに Python は不要です。

## ファイル間の参照を解決する { #resolve-references-across-files }

**2020-12** と **OpenAPI** では、相対ファイルパスの起点は `$ref` を含むドキュメントがあるディレクトリです。例として、`server.json` と同じディレクトリに次の内容を `common.json` として保存します。

```json
{
  "$defs": {
    "Port": {"type": "integer", "minimum": 1, "maximum": 65535}
  }
}
```

[2020-12 のスキーマ](#json-schema-input)を `multi.json` にコピーします。`port` のスキーマを `{"$ref":"common.json#/$defs/Port"}` に置き換えます。次に、以下を実行します。

```sh
cpp-yyjson-codegen multi.json --root-name Server -o multi.hpp --depfile multi.d
```

`multi.d` には両方の入力ファイルが列挙されます。参照先の制約は `common.json` に移りました。この例ではデフォルト値はありません。同じ方言を使う別の OpenAPI ドキュメントのコンポーネントには、`models.json#/components/schemas/Server` のような参照を使ってください。

CLI は URL からドキュメントを取得しません。この 2 つの形式で他のファイルを参照するには、入力元にファイルを指定します。2020-12 では入力ドキュメントのルートの `$id` を省略します。参照にはアンカーの代わりに JSON Pointer を使います。詳しくは[他のファイルへの参照](schema-cmake.md#references-to-other-files)を参照してください。

**draft-07** では、外部 URI ごとに対応するローカルファイルを登録します。例えば、`"$ref":"https://schemas.example/common#/definitions/Port"` を持つプロパティには、`legacy-common.json` のようなファイルが必要で、その最上位の `definitions` に `Port` がなければなりません。draft-07 の入力元が `legacy.json` なら、次のコマンドを実行します。

```sh
cpp-yyjson-codegen legacy.json --resource https://schemas.example/common legacy-common.json -o legacy.hpp
```

必要に応じて `--resource URI FILE` を繰り返し指定します。CLI は登録済みのファイルをすべて読み込み、未登録のファイルは検索しません。[draft-07 の URI 解決](schema-input.md#register-draft-07-resources)を参照してください。

## スキーマを組み合わせて分岐を選ぶ { #combine-schemas-and-select-alternatives }

JSON Schema を入力する場合、`allOf` で[複数のオブジェクトスキーマを 1 つの構造体にまとめる](schema-input.md#object-products-in-json-schema)ことができます。追加のプロパティを許可しないオペランドには、すべてのプロパティを列挙する必要があります。こうしたオブジェクトが同じ階層の別のオペランドで定義したキーを拒否する場合は、[オブジェクトの修正方法](schema-diagnostics.md#fix-a-closed-object-in-allof)を参照してください。

ちょうど 1 つの分岐に一致する必要がある場合は `oneOf` を、少なくとも 1 つに一致すればよい場合は `anyOf` を使います。次の 2 つの例では、C++ のバリアントを使わずにこの違いを表す方法を示します。

### 必須キーで分岐を選ぶ { #select-alternatives-by-required-keys }

次の内容を `contact.json` として保存します。

```json
{
  "type": "object",
  "properties": {"email": {"type": "string"}, "phone": {"type": "string"}},
  "oneOf": [{"required": ["email"]}, {"required": ["phone"]}]
}
```

```sh
cpp-yyjson-codegen contact.json --root-name Contact -o contact.hpp
```

`Contact` には省略可能な文字列フィールドが 2 つあります。`yyjson::read<Contact>` は `{"phone":"123"}` を受け付け、`{}` と `{"email":"a@example.org","phone":"123"}` はどちらも拒否します。`oneOf` を `anyOf` に変更すると、両方のキーを同時に指定できます。[必須キーによる分岐の制限](schema-input.md#alternatives-of-required-keys)を参照してください。

### 1 つの文字列を複数の分岐で検証する { #check-alternatives-on-one-string }

次の内容を `code.json` として保存します。

```json
{
  "type": "string",
  "oneOf": [{"enum": ["red", "rose"]}, {"minLength": 4}]
}
```

```sh
cpp-yyjson-codegen code.json --root-name Code -o code.hpp
```

`yyjson::read<Code>(R"("red")")` は、`value` メンバが `"red"` の `Code` を返します。JSON 文字列 `"rose"` は両方の分岐に一致するため、`oneOf` は拒否します。`"rose"` も受け付けるには、演算子を `anyOf` に変更してヘッダを再生成します。[文字列による分岐の制約と制限](schema-input.md#alternatives-on-one-string)を参照してください。

その他の入力については、[CLI のオプションと制限](codegen-cli.md)または[生成に失敗したときの診断方法](schema-diagnostics.md)を参照してください。
