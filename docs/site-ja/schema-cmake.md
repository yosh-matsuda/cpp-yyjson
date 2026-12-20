# CMake によるヘッダの生成 { #generating-a-header-with-cmake }

`cpp_yyjson_generate()` は、ライブラリを使うプロジェクトのビルド中に CLI を実行し、スキーマの依存関係を追跡します。デフォルトでインストールされるのはライブラリだけです。[vcpkg](installation.md#vcpkg) を使う場合は、`codegen` 機能を選び、次のソースからのビルド手順を省略します。

ソースから CLI をインストールするには、cpp-yyjson のソースツリーのルートで、インストール先のプレフィックスを指定して次のコマンドを実行します。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCPPYYJSON_BUILD_CODEGEN=ON -DCPPYYJSON_BUILD_TEST=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix /path/to/prefix
```

vcpkg のツールチェーンを使ってプロジェクトを構成するか、`CMAKE_PREFIX_PATH` にインストール先のプレフィックスを設定します。ライブラリを使うプロジェクト全体の例は、「[CMake でヘッダを生成する](schema-codegen.md#generate-the-header-with-cmake)」を参照してください。ターゲットを定義するディレクトリで `cpp_yyjson_generate()` を呼び出します。

```cmake
cmake_minimum_required(VERSION 3.21)
project(example LANGUAGES CXX)
find_package(cpp_yyjson CONFIG REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE cpp_yyjson::cpp_yyjson)
cpp_yyjson_generate(example schema.json OUTPUT generated/model.hpp
                    NAMESPACE api ROOT_NAME Message MODEL write)
```

`MODEL write` は、`example` が送信する JSON に使う型を選びます。受け取る JSON には `MODEL read`（デフォルト）を使ってください。[モデルによって、キーを省略したときの扱いが変わります](schema-codegen.md#choose-a-read-or-write-model)。どちらの場合も、`OUTPUT` はヘッダのファイル名を指定します。

この関数はターゲット `example` にヘッダとそのインクルードディレクトリを追加します。`main.cpp` では `#include "model.hpp"` を使います。相対パスの起点は、入力では現在のソースディレクトリ、出力では現在のバイナリディレクトリです。`OUTPUT` を省略すると、入力ファイル名の最初のドットより前の部分に `.hpp` を付けてヘッダ名にします。

| CMake の引数 | 対応する CLI オプションまたは効果 |
| --- | --- |
| `MODEL read` または `MODEL write` | `--model=read`（デフォルト）または `--model=write` |
| `INPUT json-schema` または `INPUT openapi` | `--input=json-schema`（デフォルト）または `--input=openapi` |
| `NAMESPACE ns`、`ROOT_NAME name` | `--namespace ns`、`--root-name name` |
| `RESOURCES uri file [uri file ...]` | draft-07 のリソースごとに `--resource URI FILE` を 1 つ指定します。ファイルの相対パスは現在のソースディレクトリを起点とします。 |
| `CPP26`、`FORMATS assertion` | `--cpp26`、`--formats=assertion` |
| `NO_PATTERN` | `--no-pattern` |
| `MAP std::unordered_map` | `--map=std::unordered_map`。`std::flat_map` には C++23 が必要です。 |
| `WARNINGS_AS_ERRORS` | `--warnings-as-errors` |
| `WARNINGS_AS_ERRORS metadata-loss rejects-valid` | `--warnings-as-errors=metadata-loss,rejects-valid` |
| `PRIVATE`（デフォルト）、`PUBLIC`、`INTERFACE` | 生成したヘッダを含むインクルードディレクトリの公開範囲 |
| `DEPENDS file...` | ビルド時の追加の依存関係 |

警告をエラーとして扱う設定は、コード生成時にだけ適用されます。対象の警告が出ると、ビルドが停止し、既存のヘッダは変更されません。実行時の読み込みは `yyjson::strict` で制御します。

空白を含むリソースファイルのパスは、それぞれ引用符で囲んでください。`RESOURCES` に指定する URI やファイルパスには、セミコロンやジェネレータ式は使えません。

この関数は CLI と同じ実行ファイルを呼び出します。CMake 3.21 以降と、Ninja、Makefiles、Visual Studio、Xcode のいずれかが必要です。ライブラリだけを使う場合、CMake の要件は従来どおりです。

クロスコンパイル時に vcpkg の `codegen` 機能を使うと、ホスト用の CLI がインストールされ、`CPPYYJSON_CODEGEN_EXECUTABLE` を明示的に指定しない限り、その値も自動で設定されます。ほかの方法でクロスコンパイルする場合は、`CPPYYJSON_CODEGEN_EXECUTABLE` に、対応するバージョンのホスト用 CLI を指定してください。

## 他のファイルへの参照 { #references-to-other-files }

2020-12 と OpenAPI の入力では、相対パスの `$ref` は参照元ドキュメントのディレクトリを起点とします。例えば、`../common/types.json#/$defs/Item` は JSON Schema ファイル内の定義を指定します。`models.json#/components/schemas/Item` は同じ方言の OpenAPI コンポーネントを指定します。フラグメントのない相対ファイル名は、そのファイルのルートにあるスキーマを指定します。CLI は参照先のファイルを JSON として読み込み、URL からは取得しません。これらの方言では、アンカーの解決、`$id` によるベース URI の変更、標準入力からの外部参照の解決は行いません。

**`$id` を含む 2020-12 の入力ドキュメント**では、フラグメントだけからなる参照を使います。ルートの `$id` には、フラグメントがないか、フラグメントが空の絶対 URI を指定する必要があります。`$ref` の `#` より前に URI があると、ルートの `$id` と同じ URI でも CLI は参照を拒否します。再生成した 2 つのスキーマ（読み込み用と書き出し用）にはどちらもこの識別子が含まれず、CLI は `metadata-loss` を報告します。

CLI は、2020-12 の入力元でネストしたスキーマに含まれる `$id`、`$anchor`、`$dynamicAnchor` も拒否します。未使用の定義も対象です。**draft-07** では、代わりに [URI の登録規則](schema-input.md#register-draft-07-resources)に従って `RESOURCES` を使ってください。

この CMake 関数は間接的な参照も追跡します。参照先のファイルを編集すると、次のビルド時にヘッダを再生成します。CMake が依存関係ファイル内のエスケープを削除することがあるため、この関数で扱うファイル名には `#` と `$` を使わないでください。`#/$defs/Item` のような JSON Pointer のフラグメントはファイル名に含まれません。他のビルドシステムを使う場合は、`--depfile model.d -o model.hpp` で Make 形式の依存関係規則を書き出せます。
