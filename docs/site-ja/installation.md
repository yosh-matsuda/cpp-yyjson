# インストール { #installation }

新しいプロジェクトを始める場合は、[クイックスタート](quick-start.md)にプログラムと CMake のビルド設定が一式そろっています。既存のプロジェクトでは、次の 3 通りの方法から **1 つ**を選んで `cpp_yyjson::cpp_yyjson` ターゲットを用意してください。

## ビルド要件 { #requirements }

CMake 3.16 以降と、Ranges に対応した C++20 コンパイラを使ってください。デフォルトのビルドでは、[yyjson](acknowledgements.md#yyjson) 用に C コンパイラも必要です。ヘッダだけでは利用できません。

[動作確認済みのツールチェーン](api-build.md#compiler-support)には、GCC 13～16、Clang 17～22、AppleClang、MSVC があります。掲載例は C++20 で動作し、C++26 のリフレクションは不要です。

## CMake プロジェクトへの追加 { #add-the-library-to-cmake }

次のいずれかのコードを `CMakeLists.txt` の `project(...)` の後に追加します。

=== "リリース版を取得"

    CMake が Git でリリース版を取得します。サブモジュールの一覧を空にしているため、ベンチマーク用のデータは取得しません。

    ```cmake
    include(FetchContent)
    FetchContent_Declare(cpp_yyjson
        GIT_REPOSITORY https://github.com/yosh-matsuda/cpp-yyjson.git
        GIT_TAG v2.6.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES "")
    FetchContent_MakeAvailable(cpp_yyjson)
    ```

=== "手元のソースを使用"

    `vendor/cpp-yyjson` にすでにソースツリーがある場合は、プロジェクトの一部としてビルドします。

    ```cmake
    add_subdirectory(vendor/cpp-yyjson)
    ```

=== "インストール済みのパッケージを使用"

    CMake で cpp-yyjson をインストール済みの場合は、パッケージがエクスポートしたターゲットを読み込みます。

    ```cmake
    find_package(cpp_yyjson CONFIG REQUIRED)
    ```

    CMake がパッケージを見つけられない場合は、プロジェクトの構成時に `-DCMAKE_PREFIX_PATH=/path/to/prefix` を渡してください。指定するのはインクルードディレクトリではなく、インストール先のプレフィックスです。

`add_executable` または `add_library` の呼び出しの後でターゲットをリンクします。`my_app` はプロジェクトのターゲット名に置き換えます。

```cmake
target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)
```

これでインクルードパスが設定され、C++20 が有効になり、バックエンドもリンクされます。データバインディングと DOM を使うには `cpp_yyjson.hpp` を、これらの API に加えて JSON Schema も出力するには `cpp_yyjson_schema.hpp` をインクルードしてください。

## 既存の yyjson を使う { #use-an-existing-yyjson }

2.7 以降は[同梱のバックエンド](acknowledgements.md)と開発元の yyjson を併用できます。ほかの依存ライブラリが yyjson を使っていても、デフォルトの設定のままでかまいません。cpp-yyjson でも同じ yyjson を使うには、**ソースからビルドする際に** `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF` を指定してください。インストール済みの cpp-yyjson パッケージでは、使用するバックエンドがすでに決まっています。

cpp-yyjson をインクルードするすべての翻訳単位で、同じバックエンドを使ってください。C API の名前を直接使っている場合は、[2.6 からの移行](api-build.md#backend-migration)を参照してください。

外部の yyjson は 0.6.0 以降に対応しています。直接読み書きするには 0.12.0 以降を使ってください。それより古いバージョンでは、変換の途中でライブラリがドキュメントを作成します。詳しくは[バックエンドのバージョン](api-build.md#backend-versions)を参照してください。

## スキーマからの C++ コード生成 { #generate-c-from-a-schema }

オプションの CLI `cpp-yyjson-codegen` を使うには、ソースからビルドする際に `-DCPPYYJSON_BUILD_CODEGEN=ON` を指定してください。この CLI は [JSON Schema](schema-codegen.md#json-schema-input) または [OpenAPI](schema-codegen.md#openapi-component-schemas) から型を生成します。C++ の型からスキーマを出力する場合は CLI は不要です。
