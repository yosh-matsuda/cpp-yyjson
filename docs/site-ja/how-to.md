# 目的別ガイド { #how-to-guides }

C++20 の各例は、[クイックスタート](quick-start.md#2-build-and-run)の `main.cpp` を置き換えて実行できます。

[シンボル索引](reference.md) · [トラブルシューティング](troubleshooting.md) · [スキーマとコード生成](#schemas-and-code-generation)

## JSON の直接読み書き（Direct Read/Write） { #direct-read-write }

*   [JSON を C++ の構造体に直接読み込み、書き戻す](direct-read-write.md)
*   [直接読み書きする場合と DOM を経由する場合の所要時間を比較する](direct-read-write.md#direct-vs-dom-timing)
*   [読み込み先と出力バッファのメモリを再利用する](#updates-and-memory-reuse)
*   [読み込みに一時ドキュメントが必要な条件を調べる](read-paths.md)
*   [直接書き出せる型を確認する](api-functions.md#direct-output-and-temporary-documents)

## ファイルと入出力形式 { #files-and-formats }

*   [JSON ファイルを構造体に読み込む](files-and-formats.md#read-a-json-file-into-a-struct)
*   [JSON をファイルに書き出す](files-and-formats.md#write-json-to-a-file)
*   [JSON を整形して出力する](files-and-formats.md#pretty-print-json)
*   [ASCII だけで JSON を出力し、エスケープシーケンスを指定する](files-and-formats.md#write-ascii-only-json)
*   [JSON Lines を 1 レコードずつ読み込む](files-and-formats.md#read-json-lines)
*   [コメント、末尾のカンマ、JSON5 を受け付ける](files-and-formats.md#accept-comments-trailing-commas-or-json5)
*   [64 ビットに収まらない整数のすべての桁を保持する](files-and-formats.md#preserve-integers-larger-than-64-bits)
*   [NaN と無限大を読み書きする](files-and-formats.md#read-and-write-nan-and-infinity)

## フィールド名、デフォルト値、null { #field-names-defaults-and-null }

*   [C++ のメンバ名とは異なる JSON キーを使う](field-names-and-defaults.md#rename-a-json-key)
*   フィールドごとに名前を変更して [`snake_case` と `camelCase` に対応する](field-names-and-defaults.md#map-snake_case-to-camelcase)
*   [読み書きの対象からメンバを除外する](field-names-and-defaults.md#skip-a-member)
*   [キーがないときにデフォルト値を使う](field-names-and-defaults.md#supply-a-default-for-a-missing-key)
*   [ファイルの読み込み時に C++ の初期値とは異なるデフォルト値を使う](field-names-and-defaults.md#use-a-different-default-for-json-input)
*   [空の `std::optional` フィールドを出力から省く](field-names-and-defaults.md#omit-an-empty-optional-field)
*   [キーの省略と明示的な `null` を区別する](field-names-and-defaults.md#preserve-an-explicit-null)・[フィールドの指定方法を 4 通りすべて比較する](field-names-and-defaults.md#compare-missing-keys-and-null)

## 未知のキーと値 { #unknown-keys-and-values }

*   [必要なフィールドだけを読み込み、ほかは無視する](unknown-keys-and-values.md#read-selected-fields)・[キーの無視、保持、拒否の違いを確認する](unknown-keys-and-values.md#ignore-keep-or-reject-extra-keys)
*   [`extra_keys` で構造体のメンバと一緒に未知のキーを保持する](unknown-keys-and-values.md#keep-unknown-keys)
*   [特定の接頭辞で始まる拡張用のキーを受け付ける](unknown-keys-and-values.md#accept-keys-with-a-prefix)
*   [ネストしたオブジェクト内でも未知のキーを拒否する](unknown-keys-and-values.md#reject-unknown-keys)
*   [任意のキーを持つオブジェクトをマップに読み込む](unknown-keys-and-values.md#read-arbitrary-keys-into-a-map)
*   [形式が変わるフィールドを JSON のまま保持する](unknown-keys-and-values.md#keep-a-field-as-json)
*   [元の配列を残したまま JSON のフィールドをベクタに変換する](unknown-keys-and-values.md#convert-an-array-to-a-vector)

## 検証とエラー処理 { #validation-and-errors }

*   [キーの欠落や重複を拒否する](validation-and-errors.md#reject-missing-or-duplicate-keys)
*   [特定のフィールドを必須にする](validation-and-errors.md#require-one-field)
*   [文字列の長さや数値の範囲を制限する](validation-and-errors.md#limit-string-lengths-and-numeric-ranges)
*   [C++ オブジェクトを書き出す前に検証する](validation-and-errors.md#validate-before-writing)
*   [JSON の構文エラーと型の不一致を区別する](validation-and-errors.md#distinguish-syntax-errors-from-type-errors)・[診断メッセージを調べる](validation-and-errors.md#look-up-a-diagnostic)
*   [不正な値のパス、行、列を特定する](validation-and-errors.md#locate-a-bad-value)
*   [型が読み込みや書き出しに対応するかをコンパイル時に調べる](validation-and-errors.md#check-a-type-at-compile-time)

## 条件付きの検証と独自の検証ルール { #conditional-and-custom-validation }

*   [フラグが true のときだけ別のフィールドを必須にする](validation-recipes.md#require-a-field-when-another-field-is-true)
*   [しきい値に達した要素が配列内に 2 つ以上あることを検証する](validation-recipes.md#count-matching-array-elements)
*   [入力と caster の戻り値の両方を検証する](validation-recipes.md#check-the-input-array-and-the-converted-value)
*   [日付の形式を示すだけでなく、暦に存在しない日付を拒否する](validation-recipes.md#reject-an-invalid-calendar-date)

## C++ の型変換 { #c-type-conversions }

同じ座標を例に、[デフォルトの変換、アノテーション、caster の違いを比較します](cpp-type-conversions.md#choose-a-conversion)。

*   [ネストした構造体やコンテナを読み書きする](cpp-type-conversions.md#read-and-write-nested-structs)
*   [列挙値を名前や整数に対応付ける](cpp-type-conversions.md#map-enums-to-names-or-integers)
*   [`"type"` キーで `std::variant` の候補を選ぶ](cpp-type-conversions.md#select-a-variant-by-a-tag)
*   [構造体を配列や文字列で表す](cpp-type-conversions.md#represent-a-struct-as-an-array-or-a-string)
*   [配列の先頭を固定長、残りを可変長として読み込む](cpp-type-conversions.md#collect-trailing-array-elements)
*   [コンストラクタと公開フィールドを持つクラスを登録する](cpp-type-conversions.md#register-a-class-with-a-constructor)
*   [非公開メンバを持つクラスを変換する](cpp-type-conversions.md#convert-a-class-with-private-members)
*   [`std::chrono` の時刻をエポックからの経過秒数に変換する](cpp-type-conversions.md#convert-a-time-point-to-seconds)
*   [型に対して caster を定義する](caster.md)・[1 つのフィールドだけ変換方法を変える](cpp-type-conversions.md#customize-just-one-field)

## 再帰型とバリアント { #recursive-and-variant-types }

*   [子ノードを共有せずに再帰的な設定をコピーする](recursive-and-variant-types.md#copy-a-chain-of-fallbacks)
*   [ペイロードと同じ階層のタグでバリアントの候補を選ぶ](recursive-and-variant-types.md#read-a-tag-beside-the-payload)
*   [最初に一致した型を選ぶか、複数の型に一致する入力を拒否する](recursive-and-variant-types.md#choose-between-untagged-alternatives)

## 読み書きのカスタマイズ { #custom-reads-and-writes }

*   [配列の要素をベクタに保存せずに合計する](custom-conversions.md#total-an-array-without-keeping-its-elements)
*   [1 つの caster で新旧両方の設定形式を読み込む](custom-conversions.md#read-a-host-list-in-two-formats)
*   [抽出結果をリストにせず、失敗したチェックだけを書き出す](custom-conversions.md#write-only-the-failed-checks)

## JSON の参照と編集 { #explore-and-edit-json }

*   [キーを検索して値の型を調べる](explore-and-edit-json.md#look-up-a-key)
*   [文字列の ID と数値の ID を区別して処理する](explore-and-edit-json.md#handle-several-kinds-of-json-value)
*   [解析済みのオブジェクトと編集可能なオブジェクトで検索用のヘルパーを共用する](api-concepts.md#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array)
*   [ドキュメント内のすべての値をたどる](explore-and-edit-json.md#walk-every-value)
*   [元のドキュメントを残してコピーを編集する](explore-and-edit-json.md#edit-an-independent-copy)
*   [オブジェクトのメンバを追加、変更、削除する](explore-and-edit-json.md#add-change-or-remove-a-member)
*   [構造体を定義せずに JSON を組み立てる](explore-and-edit-json.md#build-json-without-a-struct)
*   [オブジェクトのキーの順序を無視して 2 つの JSON の値を比較する](explore-and-edit-json.md#compare-two-json-values)
*   [`write()` または `std::format` で DOM の値を表示する](explore-and-edit-json.md#print-a-dom-value)

## DOM のバッファとアロケータ { #dom-buffers-and-allocators }

*   [ドキュメントを既存のバッファに書き出す](dom-memory.md#write-into-an-existing-buffer)
*   [入力を上書きしてよい場合にバッファ内で直接解析する](dom-memory.md#parse-in-situ)
*   [内蔵プール、ヒープ上のプール、必要に応じて拡張するアロケータを使い分ける](dom-memory.md#choose-a-dom-allocator)

## データの更新とメモリの再利用 { #updates-and-memory-reuse }

*   [値の置き換えとパッチによる部分更新を使い分ける](updates-and-memory-reuse.md#replace-or-patch)
*   [JSON Merge Patch でフィールドをリセットする、またはマップの要素を削除する](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry)
*   [多数のドキュメントを読み込むときに C++ オブジェクトを再利用する](updates-and-memory-reuse.md#reuse-a-c-object)
*   [書き出すたびに同じ出力用の文字列を再利用する](updates-and-memory-reuse.md#reuse-the-output-string)
*   [DOM のアロケータを再利用する](updates-and-memory-reuse.md#reuse-a-dom-allocator)

## スキーマとコード生成 { #schemas-and-code-generation }

[スキーマガイド](schema-overview.md)では、C++ の型からスキーマを出力する手順と、スキーマをコンパイルして C++ ヘッダを生成する手順を分けて説明します。

*   [C++ の型から JSON Schema を出力する](schema-export.md)
*   [C++ の型名を変更しても公開スキーマ名を維持する](schema-export.md#keep-a-public-schema-name-stable)
*   [別のバリデータでどの制約が適用されるかを確認する](schema-export.md#check-what-another-validator-will-enforce)
*   [C++ の型から OpenAPI 3.1 のコンポーネントを作成する](schema-export.md#build-openapi-31-components)
*   [JSON Schema 2020-12 または draft-07 から C++ の型を生成する](schema-codegen.md#json-schema-input)
*   [OpenAPI 3.0 または 3.1 のコンポーネントスキーマから C++ の型を生成する](schema-codegen.md#openapi-component-schemas)
*   [コード生成の前に YAML を JSON に変換する](schema-codegen.md#convert-yaml-to-json)
*   [参照先のスキーマが変わったらヘッダを再生成する](schema-codegen.md#generate-the-header-with-cmake)
*   [デフォルト値のある省略可能なフィールドに読み込み用と書き出し用のどちらのモデルを使うか決める](schema-codegen.md#choose-a-read-or-write-model)
*   [コード生成時に特定の警告が出たらビルドを失敗させる](schema-diagnostics.md#fail-the-build-on-selected-warnings)
*   [`allOf` で複数のオブジェクトスキーマを 1 つの構造体にまとめる](schema-input.md#object-products-in-json-schema)
*   [必須キーでスキーマの候補を選ぶ](schema-codegen.md#select-alternatives-by-required-keys)
*   [1 つの文字列を `oneOf` または `anyOf` の各候補と照合する](schema-codegen.md#check-alternatives-on-one-string)

---

動作については、[FAQ](faq.md)、[制限事項](faq.md#limitations)、[トラブルシューティング](troubleshooting.md)を参照してください。
