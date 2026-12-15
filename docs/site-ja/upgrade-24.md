# 2.3 から 2.4 への移行 { #upgrading-from-23-to-24 }

[診断メッセージの文面](#conversion-error-messages)を比較するテストや、[特定のエラーが別のエラーより先に報告される](#inputs-with-multiple-conversion-errors)ことを前提とするテストを確認してください。コードが `noexcept` に依存している場合は、[読み込み側の文字列](#copying-a-string-from-a-temporary-reader-value)と[書き出し側の DOM 値](#linking-writer-dom-values)の変更点を確認してください。独自の範囲型を使う場合は、[2.4.1 での追加の変更点](upgrade-241.md)も読んでください。

## 変換エラーのメッセージ { #conversion-error-messages }

`bad_cast::message()` は、欠落したキーの名前、必須キーのグループの一覧、整数の境界値を示せるようになりました。構造体自体に指定した `dependent_required` に違反した場合は、規則の適用条件となったキーの名前と、その規則で必須となるキーの一覧を示せます。どのエラーでも `what()` は新しいメッセージで始まります。

| エラー | 2.3 の例 | 2.4 の例 |
| --- | --- | --- |
| オブジェクトのキーが欠落 | `a required key is missing` | `the required key "expression" is missing` |
| どのグループにも一致しない | `the value satisfies none of the subschemas of oneOf` | `the object has all the keys of none of ["sparse"], ["dense"]` |
| 複数のグループに一致 | `the value satisfies more than one subschema of oneOf` | `the object has all the keys of more than one of ["sparse"], ["dense"]` |
| 依存関係を満たさない | `the object does not have all the keys that dependentRequired requires` | `the object has "card" but does not have all required keys ["address", "postal"]` |
| 整数が下限未満 | `the number is out of range` | `the number is less than the minimum 0` |
| 整数が上限を超過 | `the number is out of range` | `the number is greater than the maximum 4294967295` |

プログラムのロジックやローカライズには `kind()` と `keyword()` を使ってください。位置をテストするには、メッセージ全文の代わりに `path()` と `position()` を比較してください。メッセージの仕様については、[変換エラー](rules-errors.md#conversion-errors)を参照してください。

テキストからの直接読み込みで `json_view` のキャストが失敗すると、選択したメンバや要素の中で失敗の原因になった値のパスが報告されるようになりました。読み込み時にテキスト内のその値の位置を特定できる場合は、`position()` がその位置を示します。例えば、デフォルトのフラグで `{"id":"x"}` の `id` を `int` にキャストすると、パスは `/id`、バイト位置は 6 になります。DOM からのキャストではパスは得られますが、テキスト上の位置は得られません。

## 複数の変換エラーを含む入力 { #inputs-with-multiple-conversion-errors }

2.4.0 では、ユーザ定義の範囲型または読み込み専用の配列シンクを含む構造体に対して、`read<T>` と `read_into` はドキュメントを使います。ドキュメントからのキャストでは、フィールドを変換する前にオブジェクトのキーとプロパティ数をチェックします。入力の前のほうにあるフィールドの変換エラーよりも先に、キーの重複、未知のキー、キーの欠落、またはプロパティ数の制約違反を報告することがあります。

例えば、`r` は `int` を要素とするユーザ定義の範囲型で、`n` は `int` とします。`reject_duplicates` を指定すると、3 つのバージョンはいずれも `{"r":[true],"n":1,"n":1}` を拒否します。2.3 と 2.4.1 は `/r/0`（バイト位置 6）で `type` を報告します。2.4.0 は `/n`（バイト位置 22）で `duplicate` を報告します。

両方の診断を確実にテストするには、型エラー用に `{"r":[true],"n":1}`、重複用に `{"r":[1],"n":1,"n":1}` の 2 つの入力を使ってください。

## 読み込み側の一時オブジェクトからの文字列コピー { #copying-a-string-from-a-temporary-reader-value }

JSON 文字列の場合、`yyjson::reader::value::as_string() &&` はテキストをコピーし、そのコピーを所有する文字列を返します。コピー中にメモリが不足すると、呼び出し側に `std::bad_alloc` が送出されるようになりました。左辺値用のオーバーロードは引き続きビューを返し、`noexcept` のままです。

右辺値用のオーバーロードでは、`noexcept(std::move(v).as_string())` が `false` になりました。このオーバーロードへのポインタを格納している場合は、メンバポインタ型から `noexcept` を削除してください。

## 例外が発生し得る書き出し側の DOM 操作 { #linking-writer-dom-values }

次の操作を行うラッパー関数に `noexcept` を指定していないか確認してください。書き出し側の配列やオブジェクトが別のドキュメントの値を保持する際、メモリ割り当てで `std::bad_alloc` が送出されることがあります。

*   **挿入：** `emplace_back`、`emplace_back_no_iter`、`emplace_front`、インデックスを指定する `emplace`、オブジェクトの `emplace` と `emplace_no_iter`、キーが見つからなかった場合の `try_emplace` が対象です。`copy_string` の有無にかかわらず、初期化子リストも対象です。
*   **ムーブ代入：** `yyjson::value`、`yyjson::array`、`yyjson::object` と、それらの変更可能な参照が対象です。同じ型からのムーブコンストラクタは引き続き `noexcept` です。
*   **所有権を持つ書き出し側の値への変換：** 例えば、読み込み側の値や書き出し側の参照から、ドキュメントを所有する値を作る場合です。書き出し側の配列やオブジェクトを `yyjson::value` に変換する場合も該当します。所有権を持つ書き出し側の値では、`as_array() &&` と `as_object() &&` が例外を送出することがあります。値を借用するアクセサは引き続き `noexcept` です。

## 配列要素の受け渡しと読み込み専用シンク { #array-delivery-and-read-only-sinks }

2.4.0 では、ユーザ定義の範囲型を読み込む際に最初からドキュメントを使います。これにより、直接読み込みから DOM キャストに切り替わる際に `push_back` が繰り返し呼び出されるのを防ぎます。バリアントの候補型を別々に試す場合や、明示的にキャストする場合は、同じ入力が再び渡されることがあります。[2.4.1 では通常の範囲を再び直接読み込むようになりました](upgrade-241.md)。

既存の範囲型にアダプタは不要です。範囲型以外の型に JSON 配列を読み込むには、`yyjson::array_sink<T>` を特殊化し、`value_type` と静的関数 `append` を定義してください。[読み込み専用の配列シンク](conversions.md#read-only-array-sinks)を参照してください。

## コンパイラと標準ライブラリに関する変更 { #compiler-and-standard-library-changes }

C++26 の標準ライブラリが `std::optional` にイテレータを提供する場合も、cpp-yyjson は引き続き optional 用の変換を使います。書き出し側の配列とオブジェクトは、構築時や代入時に optional を範囲として受け付けなくなりました。

削除された関数に付けたメッセージを表示できるコンパイラでは、C++26 モードのときだけ、ライブラリがその関数を削除した理由が表示されます。GCC と UBSan を併用する場合、必須キーのアノテーションで、名前付きの静的配列に格納した長いキーを定数式で使えるようになりました。

**次へ：** [2.4.0 から 2.4.1 への移行](upgrade-241.md)
