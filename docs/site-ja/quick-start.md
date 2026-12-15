# クイックスタート { #quick-start }

このプログラムはサーバの設定を読み込み、ポートを `8080` から `443` に変更して、更新後の JSON を出力します。2 回目の実行では、入力内で型エラーが起きた箇所を特定する方法を確認します。

Git、CMake 3.16 以降、C コンパイラ、[C++20 コンパイラ](installation.md#requirements)が必要です。次の 2 つのファイルを置くために、空のディレクトリを作成します。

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

`main.cpp` と同じディレクトリに、次の内容を `CMakeLists.txt` として保存します。CMake は cpp-yyjson 2.6.0 を取得し、同梱の C 製バックエンドをビルドします。ターゲットをリンクすると、C++20 も有効になります。

```cmake
cmake_minimum_required(VERSION 3.16)
project(server_config LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(cpp_yyjson
    GIT_REPOSITORY
        https://github.com/yosh-matsuda/cpp-yyjson.git
    GIT_TAG v2.6.0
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

## 3. 型エラーを起こしてみる { #3-try-a-type-error }

`main.cpp` の `input` の宣言を次のように置き換えます。JSON の変更点は、`8080` を二重引用符で囲んだことだけです。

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

*   **入力の形式が分かっている場合：** [ネストした構造体やコンテナを読み込んで](direct-read-write.md)から、[ポートを必須にして値の範囲を制限します](annotations.md)。
*   **ほかの設定も残したい場合：** 未知のキーも含めてすべての設定を残すには、[ドキュメントのコピーを編集します](dom.md)。特定のフィールドの中身だけを残せばよい場合は、[そのフィールドを JSON のまま保持します](mixed.md)。
*   **すでにスキーマがある場合：** C++ の型を手で宣言する代わりに、[スキーマから生成します](schema-codegen.md)。

[ディスクから設定を読み込む](files-and-formats.md#read-a-json-file-into-a-struct)など、具体的な作業の手順は[目的別ガイドの索引](how-to.md)から探してください。
