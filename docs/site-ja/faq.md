# よくある質問 { #faq }

[エラーメッセージ別の対処法](troubleshooting.md) · [バージョンごとの動作の変更点](upgrading.md#upgrading-across-releases) · [目的別の実行例](how-to.md)

## 読み込み { #reading }

### 未知のキー、欠落したキー、重複したキーはどう扱う？ { #what-happens-to-unknown-missing-or-repeated-keys }

通常の構造体では、`read<T>` はそれぞれのケースを次のように扱います。

| 入力 | デフォルトの動作 | 動作の変更方法 |
| --- | --- | --- |
| 未知のキー | 読み込み時に無視します。 | [`yyjson::extra_keys` で保持する](unknown-keys-and-values.md#keep-unknown-keys)か、[拒否します](unknown-keys-and-values.md#reject-unknown-keys)。 |
| 欠落したキー | フィールドには `T()` で初期化したときの値が残ります。メンバ初期化子があれば、その指定も反映されます。 | `yyjson::required` で[キーを必須にする](validation-and-errors.md#require-one-field)か、[デフォルト値を宣言します](field-names-and-defaults.md#supply-a-default-for-a-missing-key)。 |
| [重複したキー](validation.md#repeated-keys) | フィールドにはいずれかの値が入ります。最初の値になる保証も、最後の値になる保証もありません。 | 読み込み時に `yyjson::reject_duplicates` を渡します。 |

[読み込みポリシー](rules-policies.md#read-policies)は読み込み全体に適用できます。あるキーが出現するたびにその値を調べる必要がある場合は、変換前に [DOM オブジェクト](dom.md)を走査してください。

### `yyjson::strict` でも未知のキーを受け付けるのはなぜ？ { #why-does-yyjsonstrict-still-accept-unknown-keys }

`strict` は未知のキーを拒否しません。そのため、読み込み側のバージョンが古くても、新しいバージョンの書き出し側が追加したフィールドを受け付けられます。`strict` は次の 3 つのチェックを組み合わせています。

*   `reject_missing_keys` は、デフォルト値のないフィールドのキーが欠けていると入力を拒否します。`std::optional` 型のフィールドにはデフォルト値があります。`int port = 80` のような初期化子だけでは、[デフォルト値の宣言](field-names-and-defaults.md#supply-a-default-for-a-missing-key)とは見なしません。
*   `reject_null_as_missing` は、`std::optional` 型のフィールドで、通常ならキーの省略と同じ扱いになる `null` を拒否します。
*   `reject_duplicates` は重複を拒否します。

未知のキーも拒否するには、[`yyjson::read<T>(text, yyjson::strict, yyjson::reject_unknown_keys)`](direct-read-write.md#reject-unexpected-input) を呼び出すか、`yyjson::additional_properties(false)` で[特定の構造体に対して追加のキーを禁止](validation.md#closed-structs)してください。

### キーの欠落と `null` を区別するには？ { #how-can-i-tell-a-missing-key-from-null }

初期化子を指定せずに [`std::optional<yyjson::nullable<int>>`](field-names-and-defaults.md#preserve-an-explicit-null) を使ってください。外側の optional はキーがあったかどうかを記録します。内側の `nullable` は値が数値だったかどうかを記録します。

| `read<T>` への入力 | `limit` の状態 | `write` の出力 |
| --- | --- | --- |
| `{}` | 空の optional | `{}` |
| `{"limit":null}` | 空の `nullable` を保持する optional | `{"limit":null}` |
| `{"limit":0}` | 数値 `0` を保持する optional | `{"limit":0}` |

`std::optional<std::variant<std::monostate, int>>` も同様に動作し、`std::monostate` が `null` を表します。一方、単純な `std::optional<int>` フィールドでは通常、[`null` をキーの欠落として扱います](validation.md#null-in-a-stdoptional)。`std::shared_ptr<int>` または `std::variant<std::monostate, int>` を単独で使った場合も、別の値で初期化しない限り、キーが欠落していても値が null でも結果は同じです。

[マージパッチ](direct-read-write.md#replace-or-patch)では、この optional フィールドを省略すると現在の値を保持し、`null` を指定するとリセットします。

### `std::variant<int, double>` が `2.0` を `int` として読み込むのはなぜ？ { #why-does-stdvariantint-double-read-20-as-int }

`2.0` は小数部分がゼロなので、どちらの候補型にも一致します。そのうち[最初に一致した数値型](rules-variants.md#untagged-variants)が選ばれます。常に `double` にしたい場合は、`double` を先頭に置いてください。送信側で型を選べるようにするには、フィールドの型をバリアントにし、`{"type":"real","value":2.0}` のように[ペイロードの隣にタグを置いてください](recursive-and-variant-types.md#read-a-tag-beside-the-payload)。内部タグにはオブジェクトが必要で、数値の中には置けません。

### 2 つの候補型に一致する入力を拒否できる？ { #can-i-reject-input-that-matches-two-alternatives }

候補型が受け付ける入力の範囲に重なりがあっても、各候補型に単独で一致する入力がある場合は、[`one_of_variant`](recursive-and-variant-types.md#choose-between-untagged-alternatives) を使ってください。ライブラリは[一部の組み合わせをコンパイル時に拒否します](rules-variants.md#when-the-compiler-can-rule-out-a-unique-match)。例えば、`one_of_variant<int, double>` では、`double` がすべての `int` を受け付けるので、`int` だけを選ぶことはできません。2 つのイベントが同じフィールドを持ち、意味が異なる場合は、[オブジェクトの中](cpp-type-conversions.md#select-a-variant-by-a-tag)か[ペイロードの隣](recursive-and-variant-types.md#read-a-tag-beside-the-payload)にタグを付けてください。

### 日付がスキーマ検証に通っても読み込みに失敗するのはなぜ？ { #why-does-a-date-pass-schema-validation-but-fail-a-read }

エクスポートしたスキーマの `format` キーワードは日付の形式を示しますが、多くのバリデータはデフォルトではその形式を強制しません。[`format_assertion("date")`](validation-recipes.md#reject-an-invalid-calendar-date) は、C++ での読み込み時に、暦上の日付として正しいかどうかを確認します。[他のバリデータで適用できる規則](schema-export.md#check-what-another-validator-will-enforce)を参照してください。

### `0` や `1` を `bool` として読み込めないのはなぜ？ { #why-cant-i-read-0-or-1-as-bool }

`bool` は JSON の `true` と `false` を受け付けます。同様に、`std::string` は文字列を受け付け、数値は受け付けません。[変換規則](conversions.md#type-conversion-table)を確認するか、別の表現を受け付ける[translator を作成](caster.md)してください。

## 書き出し { #writing }

### `write` がキーを書き出す順序は？ { #in-what-order-does-write-emit-object-keys }

構造体のフィールドは宣言順に並びます。`std::map` ではキーの順序に従い、`std::unordered_map` では反復順序に従います。この反復順序は実装によって異なることがあります。通常の構造体なら、同じ値を渡すと `yyjson::write(t)` と `yyjson::value(t).write()` は同じテキストを生成します。テストでテキストを比較するなど、キーの順序を予測する必要がある場合は、`std::map` を使ってください。

### 浮動小数点数の出力形式は？ { #how-are-floating-point-numbers-written }

書き出し時には、読み戻すと元の `double` または `float` と同じ値になる最短の数字列を使います。例えば、`1.0` は `.0` を残し、`0.1f` は `0.1` になります。NaN と無限大は JSON の数値ではありません。[書き出しフラグを選択](files-and-formats.md#read-and-write-nan-and-infinity)しない限り、これらを書き出すと `yyjson::write_error` が送出されます。

## 寿命とスレッド { #lifetimes-and-threads }

### どの値がドキュメントを所有する？ { #which-values-keep-the-document-alive }

`yyjson::reader::value`、`yyjson::reader::array`、`yyjson::reader::object` はドキュメントを所有します。コピーは同じドキュメントを共有します。変更可能な `yyjson::value`、`yyjson::array`、`yyjson::object` もコピー時にドキュメントを共有するため、コピーを通じて編集すると元の値にも反映されます。

左辺値に対する `doc.as_object()` で得られる `const_object_ref` などの参照を使う間は、所有者を破棄しないでください。ドキュメント内を指す `std::string_view` も、参照先の文字列を所有しません。例とアロケータの要件については、[寿命](api-lifetimes.md#lifetimes)を参照してください。

### `std::string_view` フィールドを持つ構造体を読み込める？ { #can-i-read-a-struct-with-stdstring_view-fields }

`read<T>`、`read_into`、`merge_into` では `std::string` を使ってください。これらの関数は、戻る前に一時ドキュメントやエスケープを解除したテキストを解放することがあるため、`std::string_view` 型や `const char*` 型の通常のフィールドをコンパイル時に拒否します。入力文字列を保持するだけでは不十分です。独自の範囲型やアノテーション付きのマップでは、読み込みのコードがコンパイルできても、[所有権チェックの限界](api-concepts.md#limits-of-the-ownership-check)を確認してください。

借用したデータを参照するフィールドがある構造体でも、書き出しはできます。読み込み時に文字列を借用するには、[パースして DOM ドキュメントを作成](dom.md)し、`doc.cast<T>()` を呼び出してください。これらのフィールドを使う間は、`doc` を破棄しないでください。

### 編集可能な値の文字列が変わったのはなぜ？ { #why-did-a-string-in-a-mutable-value-change }

[変更可能な DOM](api-lifetimes.md#strings-that-a-mutable-document-is-built-from) は文字列やキーを借用できます。元の文字を書き換えると出力も変わり、元の文字列の領域を再割り当てしたり破棄したりするとダングリングポインタが残ることがあります。文字列をコピーするには、値の構築時に `yyjson::copy_string` を渡してください。右辺値の `std::string` は、この指定がなくてもコピーされます。テキストだけが必要な場合、`yyjson::write(t)` ならすぐにテキストを書き出し、そのテキストを所有する `yyjson::json_string` を返します。

### 複数のスレッドから同時に cpp-yyjson を使える？ { #can-several-threads-use-cpp-yyjson-at-once }

はい。`read`、`read<T>`、`write`、`cast` の互いに独立した呼び出しは並行して実行できます。1 つの変更不可のドキュメントを読み取るには、その `yyjson::reader::value` の軽量なコピーを各スレッドに渡してください。

他のスレッドがドキュメントを編集中は、そのドキュメントにアクセスしないでください。コピーも同じドキュメントを共有します。yyjson のアロケータはスレッドセーフではないため、スレッドごとに専用のアロケータを用意してください。

## エラーとビルド { #errors-and-builds }

### ユーザ定義型でコンパイルに失敗するのはなぜ？ { #why-wont-my-type-compile }

削除されたオーバーロードに関する診断メッセージから `cannot_be_read` または `cannot_be_written` を探してください。`diagnostic::field` に C++ のメンバ名が示されます。`yyjson::readable<T>` と `yyjson::writable<T>` で[読み込みと書き出しを個別に確認](validation-and-errors.md#check-a-type-at-compile-time)し、[コンパイラのメッセージに応じた対処法を探してください](troubleshooting.md#compiler-messages)。

### 例外を無効にして cpp-yyjson を使える？ { #can-i-use-cpp-yyjson-without-exceptions }

いいえ。例外を有効にし、`-fno-exceptions` を削除してください。`yyjson::read_error`、`yyjson::bad_cast`、`yyjson::write_error` は `std::runtime_error` から派生しています。他にも、`std::invalid_argument`、`std::logic_error`、`std::out_of_range`、`std::bad_alloc`、`std::format_error` などの[例外が送出されることがあります](rules-errors.md#error-reporting-and-diagnostics)。エラーコードを返すには、ラッパーで[個々の例外を捕捉](validation-and-errors.md#distinguish-syntax-errors-from-type-errors)し、どれにも該当しなければ `std::exception` として処理してください。

### cpp-yyjson はヘッダだけで使える？ { #is-cpp-yyjson-header-only }

いいえ。C++ インターフェースは、`cpp_yyjson.hpp` と同梱の `cpp_yyjson/field_reflection.hpp` に加え、JSON Schema 出力用の `cpp_yyjson_schema.hpp` で構成されます。デフォルトでは、CMake が `src/yyjson_simd.c` をコンパイルして静的ライブラリを作成します。ヘッダとバックエンドの両方を使うには、[`cpp_yyjson::cpp_yyjson` をリンク](installation.md#add-the-library-to-cmake)してください。

### プロジェクトで使用中の yyjson をそのまま使える？ { #can-i-use-my-projects-yyjson }

はい。`-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF` を指定して[ソースからのビルドを設定](installation.md#use-an-existing-yyjson)してください。サブプロジェクトとして組み込んだ cpp-yyjson は、既存の `yyjson` ターゲットを使うか、パッケージを検索します。インストール済みの cpp-yyjson パッケージでは、バックエンドはすでに選択されています。

外部の yyjson は 0.6.0 以降を使えます。同梱のバックエンドのほうが高速です。0.12.0 より前の外部版では、`read<T>` と `write` も中間ドキュメントを構築します。[同梱のバックエンドが必要なビルドオプション](api-build.md#options-with-an-external-yyjson)を確認してください。

## 制限事項 { #limitations }

| cpp-yyjson が対応していない操作 | 代替手段 |
| --- | --- |
| ライブラリによるファイルの読み書き | [ファイルを文字列に読み込む](files-and-formats.md#read-a-json-file-into-a-struct)か、[結果をストリームに書き出します](files-and-formats.md#write-json-to-a-file)。 |
| 1 回の呼び出しで JSON Lines や値のストリームを読み込む | [1 レコードずつ読み込みます](files-and-formats.md#read-json-lines)。 |
| JSON 値用の `operator<<` の提供 | `write()` または `std::format` で [DOM 値を表示します](explore-and-edit-json.md#print-a-dom-value)。 |
| JSON Pointer による値の検索 | [指定したフィールドを読み込む](unknown-keys-and-values.md#read-selected-fields)か、[`find` と `operator[]` を使って](explore-and-edit-json.md#choose-a-lookup) 1 階層ずつたどります。 |
| 1 つの規則による全キーの名前の変更 | [フィールドごとに名前を変更します](field-names-and-defaults.md#map-snake_case-to-camelcase)。 |
| 例外を送出せずにエラーコードを返す | [例外を捕捉](#can-i-use-cpp-yyjson-without-exceptions)し、独自のコードを返します。 |
| 1 回の呼び出しですべての不正な値を報告する | 読み込みや `yyjson::validate` では、エラーを 1 件報告します。[報告されたエラーのパスを確認してください](validation-and-errors.md#locate-a-bad-value)。入力内でその位置より前にも別のエラーがある場合があります。 |
| 実行時に JSON Schema を読み込んで入力を検証する | コンパイル前に対応するスキーマから [C++ の型を生成する](schema-codegen.md)か、`yyjson::annotations<T>` で[制約を宣言します](validation-and-errors.md#limit-string-lengths-and-numeric-ranges)。 |
| `yyjson::pattern` 用の正規表現エンジンの提供 | `std::regex` などのエンジンを使って [`yyjson::pattern_matcher<>`](rules-formats.md#pattern-matcher) を特殊化します。 |
| `std::chrono` の時点の自動変換や時間間隔の自動書き出し | [translator](rules-casters.md#translator)で、[エポックからの経過秒数](cpp-type-conversions.md#convert-a-time-point-to-seconds)などの表現と単位を選びます。 |
| 生ポインタや非公開フィールドの自動マッピング | [スマートポインタや optional](conversions.md#types-that-do-not-convert) の利用、または[非公開メンバを持つクラスの変換](cpp-type-conversions.md#convert-a-class-with-private-members)を検討してください。 |
