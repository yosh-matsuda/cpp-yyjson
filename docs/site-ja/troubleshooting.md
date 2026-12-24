# トラブルシューティング { #troubleshooting }

プログラムが例外を送出した場合は、まず**例外の型**を確認してください。更新後に問題が発生した場合は、[更新前のリリースからの変更点を確認してください](upgrading.md#upgrading-across-releases)。

| 症状 | 最初に確認する項目 |
| --- | --- |
| CMake、インクルード、リンクのエラー | [ビルドの失敗](#build-failures) |
| 削除されたオーバーロード、制約違反、`static_assert` の失敗 | [コンパイラのメッセージ](#compiler-messages) |
| 読み込み時の `read_error` または `bad_cast` | [JSON の読み込み](#reading-json) |
| 読み込みには成功するが、値が変わる、または消える | [読み込みポリシーと更新操作の確認](#a-read-succeeds-but-fields-disappear-or-change) |
| `write_error`、不正な出力、検証の失敗 | [JSON の書き出し](#writing-json) |
| `cpp-yyjson-codegen` が見つからない、実行に失敗する、古いヘッダが残る | [コード生成](#code-generation) |

その他の例外については、[例外を送出する関数を調べてください](rules-errors.md#error-reporting-and-diagnostics)。

## ビルドの失敗 { #build-failures }

| 症状 | 確認事項 |
| --- | --- |
| CMake が `cpp_yyjson` を見つけられない | [vcpkg](installation.md#vcpkg) を使う場合は、vcpkg のツールチェーンを指定して CMake を構成してください。インストール先を独自に指定した場合は、`-DCMAKE_PREFIX_PATH=/path/to/prefix` にインクルードディレクトリではなくインストール先のプレフィックスを指定してください。チェックアウトしたソースを使う場合は、[プロジェクトをビルドに追加してください](installation.md#add-the-library-to-cmake)。 |
| CMake が C コンパイラを見つけられない | デフォルトのビルドでは、同梱の yyjson バックエンドをコンパイルします。[C++20 ツールチェーン](installation.md#requirements)に加えて、C コンパイラもインストールしてください。 |
| `cpp_yyjson.hpp` が見つからない、またはリンカが `yyjson_…` シンボルの未定義を報告する | ターゲットを定義した後に、`my_app` をそのターゲット名に置き換えて `target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)` を追加してください。インクルードパスだけではバックエンドがリンクされません。[クイックスタートのビルド手順](quick-start.md#2-build-and-run)と比較してください。 |
| CMake が外部の yyjson を見つけられない | `CPPYYJSON_USE_BUNDLED_YYJSON=OFF` の場合は、cpp-yyjson を追加する前に[バックエンドを用意する](installation.md#use-an-existing-yyjson)か、CMake に yyjson パッケージのプレフィックスを指定するか、オプションを `ON` に戻してください。 |
| `FIELD_RFL_STD_REFLECTION is defined by field_reflection.hpp` または `field_reflection.hpp is already included` と表示される | 1 つの翻訳単位が、同梱版と外部版の両方の field-reflection をインクルードしています。cpp-yyjson でも[外部のパッケージを使って](api-build.md#external-field-reflection)ください。 |
| LTO を有効にすると `file format not recognized` と表示される | Clang 17 以前または MSVC では、cpp-yyjson をリンクするすべてのターゲットで [LTO を有効にしてください](api-build.md#link-time-optimization)。 |

## コンパイラのメッセージ { #compiler-messages }

### 削除された関数の診断に `cannot_be_read` または `cannot_be_written` が出る { #a-deleted-function-mentions-cannot_be_read-or-cannot_be_written }

テンプレート引数を外側から内側に向かって読んでください。例えば `cannot_be_written` の診断には、次のような情報が入れ子で含まれることがあります。

1.  `diagnostic::field` は `items` という名前を示します。JSON キーの名前を変更していても、探すのはこの名前の **C++ メンバ**です。
2.  `diagnostic::element` はコンテナの要素型を示します。
3.  さらに内側の `field` が `d` という名前を示し、その後に `not_writable<std::chrono::duration<…>>` が続きます。時間間隔はカウント値から読み込めますが、その値を書き出すには [caster](caster.md) が必要です。

[読み込みと書き出しを個別に確認してください](validation-and-errors.md#check-a-type-at-compile-time)。[時点](cpp-type-conversions.md#convert-a-time-point-to-seconds)や[非公開フィールドを持つクラス](cpp-type-conversions.md#convert-a-class-with-private-members)には、translator を定義してください。DOM の呼び出しで `requires` 節を満たさないことしか報告されない場合は、`read<T>` または `write` を試して[問題の箇所までのパス全体](rules-errors.md#compile-errors)を確認してください。

クラスがデフォルト構築可能で公開メンバを持つ場合は、集成体のリフレクションに頼らずに[フィールドを登録してください](cpp-type-conversions.md#register-a-class-with-a-constructor)。リフレクションの対象となるメンバについては、[読み込み時に代入できるかどうかを確認してください](api-concepts.md#yyjsonfield_assignable-yyjsonall_fields_castable)。

### `static_assert` がフィールド、文字列ビュー、パターンを示す { #a-static_assert-mentions-a-field-a-string-view-or-a-pattern }

| メッセージが示す対象 | 変更内容 |
| --- | --- |
| 不正なアノテーション | `yyjson::annotations<T>` で、1 つのフィールドの名前を 2 回変更するなど、設定の競合がないか確認してください。[メンバを 1 つの JSON キーに対応付けてください](field-names-and-defaults.md#rename-a-json-key)。 |
| `std::string_view` または `const char*` | テキストからの読み込みには `std::string` を使うか、[ドキュメントを保持してそこからキャストしてください](faq.md#can-i-read-a-struct-with-stdstring_view-fields)。 |
| `pattern_matcher` | `yyjson::pattern` または `yyjson::pattern_properties` を指定した型を初めて使う前に、[パターンマッチャを用意してください](rules-formats.md#pattern-matcher)。生成された型も対象です。 |

## JSON の読み込み { #reading-json }

### `read_error`：入力をパースできない { #read_error-the-input-could-not-be-parsed }

まず `e.code()` を確認してください。`yyjson::ReadErrorCode::MemoryAllocation` はメモリの割り当てに失敗したことを示します。構文エラーの場合は、`e.what()` の行、列、バイトオフセットを調べてください。`unexpected end of data` の場合は、ファイルを最後まで読み込み、すべての文字列、配列、オブジェクトを閉じたことを確認してください。

生成側が意図的に[コメント、末尾のカンマ、JSON5](files-and-formats.md#accept-comments-trailing-commas-or-json5) を使って送信している場合は、対応する読み込みフラグを有効にしてください。[JSON Lines](files-and-formats.md#read-json-lines) の場合は、読み込みごとに 1 行ずつ渡してください。

### `bad_cast`：JSON が C++ の型に一致しない { #bad_cast-the-json-does-not-match-the-c-type }

1.  **値の位置を特定する：** `e.path()` は渡した値を基準とする相対的な JSON Pointer です。例えば `/1/port` は配列の 2 番目の要素の `port` を指します。キーの中では `~1` を `/` に、`~0` を `~` にデコードします。
2.  **元のテキストを確認する：** 位置情報がある場合、`e.position()` は行と列（1 始まり）およびバイトオフセット `pos`（0 始まり）を返します。これで同じパスを持つ重複キーを区別できます。DOM からのキャストにはテキスト上の位置情報がなく、[テキストからの読み込みでも位置情報を省略する場合があります](rules-errors.md#conversion-errors)。
3.  **値と期待する型を比較する：** `e.message()` が `expected an integer, got a string` を示す場合は、そのパスの `"443"` を `443` に変更するか、生成側を変更できなければ[文字列を変換します](caster.md)。[具体例](validation-and-errors.md#locate-a-bad-value)を参照してください。

キーの欠落や重複、制約違反については、[診断の内容を調べてください](validation-and-errors.md#look-up-a-diagnostic)。コードでは `what()` を解析せず、`e.kind()` と `e.keyword()` を使ってください。空のパスは通常ルートを示します。[再帰の上限を超えた場合](rules-recursive.md#recursive-types)は、パスも位置情報もありません。

### 読み込み後のフィールドの欠落や値の変化 { #a-read-succeeds-but-fields-disappear-or-change }

*   **追加のキーが消える：** [`yyjson::extra_keys` で保持する](unknown-keys-and-values.md#keep-unknown-keys)か、[明示的に拒否してください](unknown-keys-and-values.md#reject-unknown-keys)。`yyjson::strict` だけでは未知のキーを許可します。
*   **省略したフィールドがリセットされる：** `read_into` は読み込み先を置き換えます。[パッチには `merge_into` を使ってください](direct-read-write.md#replace-or-patch)。どちらの呼び出しでも、例外が送出された場合、読み込み先は有効ですが内容は未規定です。失敗しても元の値を保持するには、置き換える場合は新しいオブジェクトに読み込み、パッチを適用する場合は元の値とは独立したコピーに適用してください。
*   **キーが重複すると想定と異なる値が使われる：** 型を指定した読み込みでは、[重複したキー](validation.md#repeated-keys)のうち、どの値が使われるかは保証されません。重複を検出するには、`yyjson::reject_duplicates` を使ってください。

## JSON の書き出し { #writing-json }

### 明示した `null` が書き出し時に消える { #missing-null-on-output }

通常の読み込みでキーの欠落と `null` を区別するには、[`nullable` を格納する optional を使ってください](field-names-and-defaults.md#preserve-an-explicit-null)。[マージパッチ](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry)では、`null` はフィールドをリセットするか、マップのエントリを削除します。

### `write_error`：JSON が生成されない { #write_error-no-json-was-produced }

`e.code()` と `e.what()` を調べてください。[メッセージだけから構築した `write_error`](api-exceptions.md#yyjsonwrite_error) では、書き出しが失敗していても `code()` は `yyjson::WriteErrorCode::Success` を返します。`nan or inf number is not allowed` の場合は、受信側の要件に合うなら、[非有限数を `null` として書き出してください](files-and-formats.md#read-and-write-nan-and-infinity)。[名前のない列挙値](cpp-type-conversions.md#map-enums-to-names-or-integers)、バッファの容量不足、[メモリ割り当ての失敗](rules-errors.md#error-reporting-and-diagnostics)がないかも確認してください。

NaN や無限大の位置を調べるには、`catch` ブロックの中で `InfAndNanAsNull` と `with_validation` を指定し、もう一度書き出します。

```cpp
catch (const yyjson::write_error&)
{
    // throws yyjson::bad_cast: expected a number, got null at /terms/1/c; reading double
    (void)yyjson::write(model, yyjson::WriteFlag::InfAndNanAsNull, yyjson::with_validation);
}
```

この `bad_cast` の `path()` が位置を示します。2 回目の書き出しは、原因の調査だけに使ってください。

*   例外が発生しない場合は、`null` を含む JSON を返します。
*   `std::vector<std::optional<double>>` の要素など、`null` を受け入れる位置の数値は検出しません。`null` を受け入れる `yyjson::value` の数値も検出しません。`yyjson::emit_object` や `yyjson::emit_array` に渡した値は検査しません。
*   先に別の制約違反が見つかると、その違反を報告します。
*   caster をもう一度呼び出します。

`doc.write(buffer, flags)` では、`doc.write_max_memory_usage(flags)` で[バッファのサイズを決めてください](dom-memory.md#write-into-an-existing-buffer)。最終的なテキストが収まるバッファでも、書き出し時の一時データを格納するには容量が足りないことがあります。

[位置でフィールドを対応付ける構造体](rules-fields.md#a-struct-as-a-json-array)では、値のある要素より前に空の `std::optional` がないか確認してください。その位置を省略すると、後続の要素の位置がずれます。欠けている値を指定するか、末尾に連続する要素だけを省略してください。

### 出力が制約に違反する { #the-output-violates-a-constraint }

通常の `write` は C++ オブジェクトを編集した後に制約を再確認しません。[`yyjson::write(value, yyjson::with_validation)`](validation-and-errors.md#validate-before-writing) を使うか、`yyjson::validate(value)` を別途呼び出してください。制約違反には `yyjson::bad_cast` を捕捉してください。[タグやキーの競合](api-functions.md#yyjsonvalidate-yyjsonwith_validation)では、代わりに `std::invalid_argument` が送出されることがあります。タグが現在選択されている候補型を示していることと、追加のキーがフィールドやタグと重複していないことを確認してください。

### 文字列が変わる、またはテキストが不正になる { #strings-change-or-the-text-is-no-longer-valid }

変更可能なドキュメントでは、`yyjson::copy_string` で[借用したキーと文字列をコピーしてください](faq.md#why-did-a-string-in-a-mutable-value-change)。シリアライズした出力については、`write` が返した `yyjson::json_string` を保持するか、`std::string` にコピーしてください。一時的な結果を指す `std::string_view` は、その結果の寿命を延ばしません。

## コード生成 { #code-generation }

### `cpp-yyjson-codegen` が見つからない { #cpp-yyjson-codegen-is-missing }

CLI はオプションです。[vcpkg](installation.md#vcpkg) を使う場合は、`codegen` 機能を選んでください。ホストトリプレットのディレクトリの下にある `tools/cpp-yyjson` に実行ファイルがあるか確認してください。ソースからビルドする場合は、[`CPPYYJSON_BUILD_CODEGEN=ON` を指定](installation.md#generate-c-from-a-schema)してから、CLI をビルドしてインストールしてください。

CLI に `PATH` が通っている場合は、`cpp-yyjson-codegen --help` を実行して、実行ファイルが対応するオプションを確認してください。クロスコンパイルする場合は、[CMake がホスト用 CLI を見つける方法](schema-cmake.md#generating-a-header-with-cmake)を確認してください。

### CLI がヘッダを生成せずに終了する { #the-cli-exits-without-generating-a-header }

コンパイル前に[終了ステータス](codegen-cli.md#exit-status)を確認してください。`-o` を省略した場合、実行に成功するとヘッダを標準出力に書き出します。`-o` を指定した場合、スキーマエラーやエラーに昇格した警告があると、既存のヘッダは変更されません。古い宣言が残っている場合は、標準エラー出力に `record.json#/properties/port` のようなパスがないか確認してください。そのパスは JSON データではなく、**スキーマ**内の位置を指します。

| 症状 | 次の手順 |
| --- | --- |
| 終了コード `2`：不正な引数またはファイルエラー | [CLI の構文](codegen-cli.md)、入力パス、出力先の権限を確認します。入力は 1 つにし、出力パスは入力ファイルと別にします。`--depfile` には `-o` が必要です。OpenAPI では `--input=openapi` を渡し、`--root-name` を省略します。 |
| 終了コード `1`：JSON のパースエラー | CLI が読み込めるのは JSON だけです。先に [YAML 1.2 パーサで YAML を変換します](schema-codegen.md#convert-yaml-to-json)。 |
| 終了コード `1`：ルートで `expected an object schema` | [使用する方言で指定できるルートの形式](codegen-cli.md#supported-input-and-limits)を確認します。一部の文字列の選択肢には対応していますが、`{"type":"string"}` 単独では失敗します。単一の JSON 文字列には、`yyjson::read<std::string>(text)` を直接使います。 |
| 終了コード `1`：未対応のスキーマまたは未解決の `$ref` | [対応するスキーマの形式](schema-codegen.md)と[参照規則](schema-cmake.md#references-to-other-files)を確認します。2020-12 と OpenAPI では、参照元ドキュメントのディレクトリを基準に相対パスを解決し、外部参照にはファイル入力を使います。draft-07 では `--resource URI FILE` で[外部リソースを登録します](schema-input.md#register-draft-07-resources)。 |
| 終了コード `1`：`schema nesting exceeds 100 levels` | [参照先のスキーマも含めて、ネストが最も深い箇所をたどります](upgrade-26.md#schema-nesting-exceeds-100-levels)。C++ の読み込み側の再帰上限を変更しても、ジェネレータの上限は変わりません。 |
| 終了コード `1`：`closed object excludes an allOf property` | 他のオペランドでそのプロパティの型を定義していても、[閉じたオペランドすべてにプロパティを列挙します](schema-diagnostics.md#fix-a-closed-object-in-allof)。 |
| 終了コード `1`：`warning [category]` ではなく `error [category]` | `--warnings-as-errors` または CMake の `WARNINGS_AS_ERRORS` が有効かどうかを調べます。選択したモデルの[警告を確認します](schema-diagnostics.md#read-a-warning)。`yyjson::strict` が影響するのは実行時の読み込みだけです。 |
