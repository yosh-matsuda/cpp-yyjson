# クイックスタート { #quick-start }

サーバの設定を C++ の構造体に読み込み、ポートを `8080` から `443` に変更して JSON に書き戻します。この例では [Direct Read/Write](direct-read-write.md) を使います。専用のモードを有効にする必要はありません。

Git、CMake 3.16 以降、C コンパイラ、[C++20 コンパイラ](installation.md#requirements)を用意し、空のディレクトリで始めます。すでに vcpkg を使っている場合は、[手順 2](#2-build-and-run) で **vcpkg** を選びます。使っていない場合は、**FetchContent** が cpp-yyjson をダウンロードします。既存のプロジェクトでは、以下の手順の代わりに [CMake のターゲットに cpp-yyjson を追加します](installation.md#add-the-library-to-cmake)。

## 1. 構造体を読み書きする { #1-read-and-write-a-struct }

次のコードを `main.cpp` として保存します。`read<Server>` は、JSON のキー `host` と `port` を `Server` の各メンバに対応付けます。これで、JSON のツリーをたどらずに `server.port` を変更できます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

int main()
{
    const auto input =
        R"({"host":"localhost","port":8080})";
    try
    {
        auto server = yyjson::read<Server>(input);
        server.port = 443;
        std::cout << yyjson::write(server) << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
```

## 2. ビルドして実行する { #2-build-and-run }

どちらかの方法を選びます。どちらも同梱の SIMD バックエンドを使い、`cpp_yyjson::cpp_yyjson` をリンクすると C++20 が有効になります。

=== "vcpkg"

    `VCPKG_ROOT` に vcpkg のディレクトリを設定し、同じディレクトリを `PATH` に追加します。`main.cpp` と同じディレクトリで、初回だけマニフェストを作成してポートを追加します。

    ```sh
    vcpkg new --application
    vcpkg add port cpp-yyjson
    ```

    vcpkg がポートを見つけられない場合は、[レジストリのベースラインを確認してください](installation.md#vcpkg)。

    `main.cpp` と同じディレクトリに、次の内容を `CMakeLists.txt` として保存します。

    ```cmake
    cmake_minimum_required(VERSION 3.16)
    project(server_config LANGUAGES CXX)

    find_package(cpp_yyjson CONFIG REQUIRED)
    add_executable(server_config main.cpp)
    target_link_libraries(server_config
        PRIVATE cpp_yyjson::cpp_yyjson)
    ```

    vcpkg のツールチェーンを指定して CMake を構成します。ツールチェーンがマニフェストに従って依存パッケージをインストールします。

    === "Linux / macOS"

        ```sh
        cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
        cmake --build build
        ./build/server_config
        ```

    === "Windows (Visual Studio)"

        ```powershell
        cmake -S . -B build "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
        cmake --build build --config Release
        .\build\Release\server_config.exe
        ```

=== "FetchContent"

    `main.cpp` と同じディレクトリに、次の内容を `CMakeLists.txt` として保存します。CMake が GitHub から cpp-yyjson 2.7.0 を取得し、プロジェクトの一部としてビルドします。

    ```cmake
    cmake_minimum_required(VERSION 3.16)
    project(server_config LANGUAGES C CXX)

    include(FetchContent)
    FetchContent_Declare(cpp_yyjson
        GIT_REPOSITORY
            https://github.com/yosh-matsuda/cpp-yyjson.git
        GIT_TAG v2.7.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES "")
    FetchContent_MakeAvailable(cpp_yyjson)

    add_executable(server_config main.cpp)
    target_link_libraries(server_config
        PRIVATE cpp_yyjson::cpp_yyjson)
    ```

    同じディレクトリで次のコマンドを実行します。

    === "Linux / macOS"

        ```sh
        cmake -S . -B build
        cmake --build build
        ./build/server_config
        ```

    === "Windows (Visual Studio)"

        ```powershell
        cmake -S . -B build
        cmake --build build --config Release
        .\build\Release\server_config.exe
        ```

ホストはそのままで、ポートが `8080` から `443` に変わります。

```json
{"host":"localhost","port":443}
```

## 3. 同じ構造体で試す { #try-with-server }

どちらの例も、[最初のプログラム](#1-read-and-write-a-struct)を元にします。`Server` の定義と `CMakeLists.txt` はそのまま使います。コードを変更するたびに、もう一度[ビルドして実行します](#2-build-and-run)。

=== "メモリの再利用"

    設定を連続して処理するときは、読み込み先と出力文字列をループの外で用意します。`try` ブロックの中身を次のコードに置き換えます。

    ```cpp
    Server server;
    std::string out;
    for (const auto json : {input, R"({"host":"edge"})"})
    {
        yyjson::read_into(json, server);
        yyjson::write(server, out);
        std::cout << out << '\n';
    }
    ```

    ```text
    {"host":"localhost","port":8080}
    {"host":"edge","port":80}
    ```

    `read_into` は前の値を引き継がずに[メモリを再利用](performance.md#reuse-the-result-object-and-the-output-string)できます。2 件目の入力には `port` がないので、ポートは初期値の `80` に戻ります。`8080` を維持する[部分更新](direct-read-write.md#replace-or-patch)には、代わりに `merge_into` を使います。

=== "検証とスキーマ出力"

    `Server` の定義と `main` の間に、次のルールを追加します。`port` を必須にし、値の範囲を制限します。

    ```cpp
    template <>
    inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
        yyjson::field("port", yyjson::required,
                      yyjson::minimum(1), yyjson::maximum(65535)));
    ```

    入力の `8080` を `0` に変更します。`443` を代入する前に読み込みが失敗し、エラーの位置に `/port` と表示されます。

    同じルールを JSON Schema として出力するには、`#include "cpp_yyjson.hpp"` を `#include "cpp_yyjson_schema.hpp"` に変更します。追加したアノテーションは残し、`main` の中身をすべて次のコードに置き換えます。

    ```cpp
    std::cout << yyjson::json_schema<Server>().write(
        yyjson::WriteFlag::PrettyTwoSpaces) << '\n';
    ```

    `json_schema<Server>()` は `read<Server>` に渡せる JSON の形式を記述します。`.write()` はスキーマをテキストで返します。スキーマの `required` に `port` が含まれ、`minimum` は `1`、`maximum` は `65535` になります。

    入力では `port` を省略できても、プログラムが必ずポート番号を書き出す場合はどうでしょうか。[同じ型でもスキーマが 2 つに分かれる理由](schema-overview.md#read-or-write)を参照してください。

## 型エラーの位置を調べる { #3-try-a-type-error }

[最初のプログラム](#1-read-and-write-a-struct)に戻し、`main.cpp` の `input` の宣言を次のように置き換えます。JSON の変更点は、`8080` を二重引用符で囲んだことだけです。

```cpp
const auto input =
    R"({"host":"localhost","port":"8080"})";
```

もう一度ビルドして実行します。プログラムは診断メッセージを出力し、終了ステータス 1 で終了します。

```text
expected an integer, got a string at /port (line 1, column 28, pos 27); reading int
```

`/port` は、変換に失敗した値の位置を示します。この JSON の構文は正しいのですが、文字列 `"8080"` では `int` を初期化できません。二重引用符を外してビルドし直すと、元の例のとおりに動作します。JSON の構文エラーも処理するには、[`yyjson::read_error` を別に捕捉してください](validation-and-errors.md#distinguish-syntax-errors-from-type-errors)。

!!! note "キーのつづりを間違えた場合"

    `"port"` を `"prot"` に変更し、`server.port = 443;` をコメントアウトします。プログラムは `{"host":"localhost","port":80}` を出力します。未知のキー `prot` を無視するため、`port` は初期値のままです。元の代入文を残していたら、出力を見てもつづりの間違いには気付けません。

    [未知のキーを拒否する](direct-read-write.md#reject-unexpected-input)には、`read<Server>` に `yyjson::reject_unknown_keys` を渡してください。`yyjson::strict` だけでは未知のキーを拒否しません。未知のキーを残すには、[`extra_keys` を指定したフィールド](unknown-keys-and-values.md#keep-unknown-keys)を使うか、[DOM を編集](dom.md)してください。

## 次のステップ { #next-steps }

*   **既存のプロジェクトで使う場合：** [CMake のターゲットにライブラリをリンク](installation.md#add-the-library-to-cmake)し、まずは[デフォルト初期化できる集成体](rules-structs.md#reflection)で試します。独自のコンストラクタがあるクラスでも、デフォルト構築できれば[公開フィールドを登録できます](cpp-type-conversions.md#register-a-class-with-a-constructor)。JSON のキーとメンバ名が異なる場合は、[アノテーションで対応付けます](field-names-and-defaults.md#rename-a-json-key)。
*   **入力の形式が分かっている場合：** [ネストした構造体やコンテナを読み込んで](direct-read-write.md)から、[必須フィールドや値の範囲を指定します](annotations.md)。
*   **入力の形式が変わる場合：** 未知のキーを残すには、[ドキュメントのコピーを編集します](dom.md)。1 つのフィールドだけ形式が変わる場合は、[その値を JSON のまま保持します](mixed.md)。
*   **性能を調べる場合：** [直接読み書きする場合と DOM を経由する場合の所要時間](benchmarks.md#read-and-write-c-structs)を比較できます。
*   **すでにスキーマがある場合：** C++ の型を手で宣言する代わりに、[スキーマから生成します](schema-codegen.md)。

[ディスクから設定を読み込む](files-and-formats.md#read-a-json-file-into-a-struct)など、具体的な作業の手順は[目的別ガイドの索引](how-to.md)から探してください。
