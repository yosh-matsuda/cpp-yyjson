# ビルド設定 { #build-configuration }

cpp-yyjson を使うプロジェクトの最小構成は「[インストール](installation.md)」を参照してください。スキーマから C++ コードを生成するには、[CLI をインストールします](installation.md#generate-c-from-a-schema)。[CLI](codegen-cli.md) または [CMake](schema-cmake.md) の手順に従ってください。

## 対応コンパイラ { #compiler-support }

Ranges に対応した C++20 コンパイラと標準ライブラリを使ってください。同梱のバックエンドには C コンパイラも必要です。2.7.0 のリリースで対象としたツールチェーンは次のとおりです。

*   GCC 13～16、Clang 17～22
*   AppleClang 16（Xcode 16.2）、17（Xcode 26.3）、21（Xcode 26.6）
*   `windows-2022` および `windows-2025` 上の MSVC `cl` と `clang-cl`

GCC 16 では `-std=c++26 -freflection` を指定すると [C++26 のリフレクション](rules-structs.md#reflection)も使えます。`windows-2022` 上で MSVC 19.44 と STL 14.44.35207 を使い、イテレータのデバッグを有効にして Debug ビルドすると、スキーマ検証の定数評価で C2131 が発生することがあります。`extra_keys` のマップを含む生成モデルで、検証を伴う読み書きに影響がありました。Windows のテストには Release ビルドを使っています。

## CMake オプション { #cmake-options }

| オプション | デフォルト値 | 動作 |
| --- | --- | --- |
| `CPPYYJSON_ENABLE_AVX2` | `OFF`。ただし x86-64 で `CPPYYJSON_BUILD_BENCH=ON` の場合は `ON` | `ON` にすると、SSE2 に加えて AVX2 も有効にしてバックエンドをコンパイルするため、生成したバイナリの実行には AVX2 対応の CPU が必要です。 |
| `CPPYYJSON_USE_BUNDLED_YYJSON` | `ON` | `OFF` にすると、同梱のバックエンドの代わりに外部の yyjson パッケージを使います。 |
| `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION` | `ON` | `OFF` にすると、同梱のヘッダの代わりに[外部の field-reflection パッケージ](#external-field-reflection)を使います。 |
| `CPPYYJSON_BUILD_CODEGEN` | `OFF` | JSON Schema と OpenAPI を入力として受け付けるオプションの [CLI `cpp-yyjson-codegen`](codegen-cli.md) をビルドします。 |
| `CPPYYJSON_READER_DEPTH_LIMIT`、`CPPYYJSON_WRITER_DEPTH_LIMIT` | 空（制限なし） | 同梱のバックエンドに `YYJSON_SIMD_READER_DEPTH_LIMIT` と `YYJSON_SIMD_WRITER_DEPTH_LIMIT` を設定します。 |
| `CPPYYJSON_DISABLE_FILE` | `OFF` | 同梱のバックエンドで `YYJSON_SIMD_DISABLE_FILE` を定義します。 |
| `CPPYYJSON_DISABLE_HUGE_PAGES` | `OFF` | 同梱のバックエンドでヒュージページを無効にします。 |
| `CPPYYJSON_RECURSION_DEPTH_LIMIT` | 空（256） | [再帰型](rules-recursive.md#recursive-types)の値を読み込む際の深さを制限します。`0` を指定すると制限がなくなります。 |
| `CPPYYJSON_BUILD_TEST` | トップレベルでビルドする場合は `ON`、それ以外は `OFF` | テストスイートをビルドします。 |
| `CPPYYJSON_BUILD_BENCH` | `OFF` | テストとベンチマークをビルドします。 |
| `CPPYYJSON_CHECK_CONSUMER_WARNINGS` | `OFF` | ヘッダを直接インクルードしたときの[警告を確認するターゲット](#building-this-repository)をビルドします。 |

## リンク時最適化 { #link-time-optimization }

`cpp_yyjson_enable_lto(<target>)` は、`<target>` とバックエンドの両方でリンク時最適化を有効にします。このときバックエンドは `-ffat-lto-objects` でビットコードと一緒に機械語も保持するため、リンク時最適化を使わないターゲットからもリンクできます。このオプションには GCC と Clang 18 以降が対応しています。Clang 17 以前と MSVC では、ビルド対象のうち cpp-yyjson をリンクするすべてのターゲットに対して `cpp_yyjson_enable_lto()` を呼び出さないと、`file format not recognized` というエラーでリンクに失敗します。

`cpp_yyjson_enable_lto` は、`add_subdirectory` または `FetchContent` で cpp-yyjson を追加した場合に使えますが、`find_package` では使えません。リンク時最適化が有効になるのは `Release` と `RelWithDebInfo` の構成だけです。コンパイラがリンク時最適化に対応していない場合は、CMake が警告を出し、設定は変わりません。外部の yyjson を使う場合、リンク時最適化が有効になるのは `<target>` だけです。

## 外部の yyjson を使う場合の設定 { #options-with-an-external-yyjson }

`CPPYYJSON_USE_BUNDLED_YYJSON=OFF` の場合、読み込みまたは書き出しの深さの上限に正の値を指定したり、`CPPYYJSON_DISABLE_*` のいずれかを有効にしたりすると、構成時にエラーが発生します。

同梱のバックエンドでは、`CPPYYJSON_READER_DEPTH_LIMIT`、`CPPYYJSON_WRITER_DEPTH_LIMIT`、`CPPYYJSON_DISABLE_FILE` を設定すると、接頭辞を `YYJSON_SIMD_` に替えた yyjson の[コンパイル時オプション](https://ibireme.github.io/yyjson/doc/doxygen/html/building-and-testing.html#compile-time-options)が、バックエンドと利用側のコードの両方で定義されます。

`CPPYYJSON_DISABLE_HUGE_PAGES` も同梱のバックエンド専用です。`YYJSON_SIMD_DISABLE_HUGE_PAGES` は同梱の yyjson にしかないオプションなので、バックエンドでのみ定義されます。

外部の yyjson を使う場合は、次のように設定してください。

*   cpp-yyjson 側で設定する代わりに、yyjson 自体をビルドするときに `YYJSON_*` オプションを定義します。
*   `read<T>`、`read_into`、`merge_into` はヘッダから参照できる上限を適用するため、利用側のコードでも `YYJSON_READER_DEPTH_LIMIT` を定義します。

`CPPYYJSON_RECURSION_DEPTH_LIMIT` はどちらのバックエンドでも使えます。

## バックエンドのバージョン { #backend-versions }

同梱のバックエンドは開発元の yyjson 0.13.0 をベースにしており、このリファレンスに記載したすべての関数とフラグに対応しています。`for yyjson >= v0.13.0` などの注記は、外部の yyjson を使って cpp-yyjson をビルドする場合にのみ適用されます。

cpp-yyjson が使うバックエンドのバージョンを調べるには `CPPYYJSON_BACKEND_VERSION_HEX` を使います。例えば、`#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000D00` で [DOM の出力先にバッファを指定できるオーバーロード](dom-memory.md#write-into-an-existing-buffer)を選べます。`yyjson::yyjson_required_version` が示すのは使用中のバージョンではなく、必要な最低バージョン（`0x000600`、つまり 0.6.0）です。

データバインディング API で直接読み書きできるのは、同梱のバックエンドまたは外部の yyjson 0.12.0 以降を使う場合だけです。それより古い外部の yyjson では、各関数は次のように動作します。

*   `read<T>` はドキュメントを読み込んでからキャストします。
*   `read_into` は `read<T>` の結果を代入し、メモリは再利用しません。
*   `merge_into` はドキュメントをマージします。
*   `write` はドキュメントを作成してから書き出します。

ドキュメントを別途作成する分、実行時間やメモリ使用量が増えることがあります。[`json_view`](api-casters.md#yyjsonjson_view) を受け取る caster には、DOM からキャストする場合でも 0.12.0 以降が必要です。古いバックエンドでは、[DOM の値を引数に取る形式](rules-casters.md#reading-a-json-value-in-a-caster)を使ってください。

## 外部の field-reflection { #external-field-reflection }

cpp-yyjson は、フィールド名と列挙子名の検出に [field-reflection](https://github.com/yosh-matsuda/field-reflection) を使います。2.8 以降、同梱版のパスは `cpp_yyjson/field_reflection.hpp` です。そのため、cpp-yyjson をインストールしても、独立した field-reflection パッケージの `field_reflection.hpp` は置き換わりません。同梱版のパスは実装の詳細です。直接インクルードしないでください。

プログラムで `<field_reflection.hpp>` もインクルードする場合は、cpp-yyjson の構成時に `-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF` を指定してください。1 つの翻訳単位で同梱版と外部版を併用することはできません。このオプションは `CPPYYJSON_USE_BUNDLED_YYJSON` とは独立しています。

`OFF` の場合、cpp-yyjson には field-reflection 1.2.0 以降が必要です。

*   サブプロジェクトとして組み込んだ cpp-yyjson は、既存の `field_reflection::field_reflection` ターゲットを使います。ターゲットがなければ、CMake パッケージを検索します。
*   インストール済みの cpp-yyjson パッケージは、`find_package(cpp_yyjson)` の呼び出し時に field-reflection を検索します。プログラムには `cpp_yyjson::cpp_yyjson` だけをリンクしてください。
*   CMake を使わない場合は、cpp-yyjson をインクルードするすべての翻訳単位で `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=0` を定義してください。外部のヘッダがあるディレクトリをインクルードパスに追加してください。

2.8 より前のバージョンは、`field_reflection.hpp` を `cpp_yyjson.hpp` と同じ場所にインストールしていました。同じプレフィックスで更新する場合は、field-reflection をインストールする前にそのファイルを削除してください。ヘッダを手動でコピーする場合は、`cpp_yyjson` ディレクトリもコピーしてください。

## 2.6 からのバックエンドの移行 { #backend-migration }

2.7 では同梱の C API が `yyjson_simd.h` と接頭辞 `yyjson_simd_` を使います。同じ翻訳単位で上流の `yyjson.h` もインクルードできます。その場合、`YYJSON_VERSION_HEX` が示すのは上流版のバージョンだけです。利用側のコードはすべて一緒に再ビルドしてください。

| 2.6 | 2.7（両バックエンド共通） |
| --- | --- |
| `yyjson_alc` | [`yyjson::allocator`](api-concepts.md#yyjsonallocator_like) |
| `yyjson::yyjson_allocator<T>` | `yyjson::allocator_like<T>`（旧名も使用可） |
| `YYJSON_PADDING_SIZE` | `yyjson::padding_size` |
| `YYJSON_READ_ERROR_MEMORY_ALLOCATION` | `yyjson::ReadErrorCode::MemoryAllocation` |
| `YYJSON_WRITE_ERROR_INVALID_PARAMETER` | `yyjson::WriteErrorCode::InvalidParameter` |

`yyjson::allocator` は、同梱版では `yyjson_simd_alc`、外部版では `yyjson_alc` の別名です。これらは異なる型です。ポインタを相互にキャストしないでください。既存の `yyjson_alc` 型の変数 `pool` が持つコールバックを再利用するには、コンテキストと一緒にコピーします。

```cpp
yyjson::allocator callbacks{pool.malloc, pool.realloc, pool.free, pool.ctx};
auto doc = yyjson::read(input, callbacks);
```

コピー先はプールを所有しません。[結果を破棄するまで](api-lifetimes.md#written-strings-and-allocators)、`callbacks` とプールの記憶領域を保持してください。

CMake を使わずに同梱版をビルドするには、`src/yyjson_simd.c` を C としてコンパイルし、C++ ヘッダと一緒に `yyjson_simd.h` を配置します。`cpp_yyjson` ディレクトリは `cpp_yyjson.hpp` と同じ場所に置いてください。外部版を使う場合は、cpp-yyjson をインクルードする前に `CPPYYJSON_USE_BUNDLED_YYJSON=0` を定義し、上流の yyjson をリンクしてください。

## このリポジトリのビルド { #building-this-repository }

以下の機能はソースツリーからビルドする場合にのみ使えます（[vcpkg のポート](installation.md#vcpkg)では利用できません）。

このリポジトリのマニフェスト `vcpkg.json` は、デフォルトでは GoogleTest だけをインストールします。vcpkg のツールチェーンを使ってほかの依存ライブラリも含めてビルドするには、次のいずれかのオプションを追加してください。

*   外部の yyjson を使う場合は `-DVCPKG_MANIFEST_FEATURES=system-yyjson -DCPPYYJSON_USE_BUNDLED_YYJSON=OFF` を指定します。最初のオプションで指定する機能は yyjson をインストールするだけで、2 番目のオプションでビルド時にその yyjson を使うようにします。
*   ベンチマーク用のライブラリが必要な場合は `-DVCPKG_MANIFEST_FEATURES=bench` を指定します。

同梱のバックエンドと、GCC または Clang を組み合わせる場合は、`-DCPPYYJSON_CHECK_CONSUMER_WARNINGS=ON` を指定すると `consumer_warnings` ターゲットをビルドできます。このターゲットは、同梱のヘッダを直接インクルードするサンプルプログラムを 1 つ、`-isystem` の代わりに `-I` を使ってコンパイルします。サンプルの警告を確認するために `-Wall -Wextra -Wpedantic -Werror` を指定します。
