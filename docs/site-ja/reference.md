# シンボル索引 { #symbol-index }

各シンボルのリンク先でシグネチャと動作を確認できます。具体的な使用例は[目的別ガイド](how-to.md)を参照してください。C++ の型や JSON Schema のキーワードから探すには、[型の変換表](conversions.md#type-conversion-table)や[キーワードの対応表](rules-keywords.md)を使ってください。

## 名前空間 { #namespaces }

以下では、特に断りがない限り名前空間 `yyjson::` を省略します。データバインディングと DOM には `cpp_yyjson.hpp` を、スキーマの出力には `cpp_yyjson_schema.hpp` をインクルードしてください。読み取り専用の DOM クラスは `reader::` にあります。`writer::` の編集可能なクラスには、`yyjson::value`、`yyjson::array`、`yyjson::object` という別名もあります。

## 関数 { #functions }

| 操作 | シンボル | 使用例 |
| --- | --- | --- |
| 新しい C++ の値に読み込む | [`read<T>`](api-functions.md#yyjsonreadt) | [ネストした設定](direct-read-write.md) |
| 既存の値を置き換える、または部分更新する | [`read_into`, `merge_into`](api-functions.md#yyjsonread_into-yyjsonmerge_into) | [更新とメモリの再利用](updates-and-memory-reuse.md) |
| C++ の値を書き出す | [`write`](api-functions.md#yyjsonwrite) | [出力用の文字列の再利用](updates-and-memory-reuse.md#reuse-the-output-string) |
| コールバックでオブジェクトや配列を組み立てる | [`emit_object`, `emit_array`](api-functions.md#emit) | [スコアの絞り込み](api-functions.md#emit) |
| JSON を分割してコールバックに渡す | [`write_to`](api-functions.md#yyjsonwrite_to) | [ファイルに書き出す](api-functions.md#write-to-a-file) |
| 出力の制約を確認する | [`validate`, `with_validation`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) | [書き出す前の検証](validation-and-errors.md#validate-before-writing) |
| 読み取り専用のドキュメントに読み込む | [`read`](api-dom-functions.md#yyjsonread) | [キーの検索](explore-and-edit-json.md#look-up-a-key) |
| JSON の値を変換する | [`cast<T>`](api-dom-functions.md#yyjsoncast) | [一部の値だけを変換](mixed.md) |
| スキーマを生成する | [`json_schema<T>`](api-schema.md#yyjsonjson_schema-yyjsonschema_options) | [読み込み用と書き出し用のスキーマ](schema-export.md) |
| 名前付きスキーマをまとめる | [`schema_collection`, `add<T>`, `build`, `schema<T>`, `schemas`](api-schema.md#yyjsonschema_collection) | [OpenAPI コンポーネント](schema-export.md#build-openapi-31-components) |

## DOM のクラス { #dom-classes }

| 種類 | 読み取り専用 | 編集可能 |
| --- | --- | --- |
| 値 | [`reader::value`, `reader::value_variant`, `inspect`, `as_*`, `is_*`](api-dom.md#yyjsonreadervalue) | [`value`](api-mutable.md#yyjsonvalue) |
| 配列 | [`reader::array`, `reader::const_array_ref`](api-dom.md#yyjsonreaderarray-yyjsonreaderconst_array_ref) | [`array`, `emplace_back`, `emplace_front`](api-mutable.md#yyjsonarray) |
| オブジェクト | [`reader::object`, `reader::const_object_ref`, `find`, `contains`](api-dom.md#yyjsonreaderobject-yyjsonreaderconst_object_ref) | [`object`, `emplace`, `try_emplace`, `erase`](api-mutable.md#yyjsonobject) |
| 借用したノード | [`reader::const_value_ref`](api-references.md#reference-classes) | [`writer::value_ref`, `writer::array_ref`, `writer::object_ref`](api-references.md#reference-classes) |
| 編集可能なノードの読み取り専用ビュー | 該当なし | [`writer::const_value_ref`, `writer::const_array_ref`, `writer::const_object_ref`](api-references.md#reference-classes) |

*   出力：[`write`, `write_max_memory_usage`](api-dom.md#writing-into-a-buffer)、[`json_string`, `key_string`](api-references.md#yyjsonjson_string-yyjsonkey_string)、[`std::format`](api-references.md#stdformat-support)
*   構築：[`key_value_pair`](api-mutable.md#yyjsonobject)、[`copy_string`, `empty_array`, `empty_object`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object)、[解析済みの値のコピー](api-references.md#conversion-from-immutable-to-mutable)、[同じノードを 2 回挿入する場合](api-references.md#inserting-the-same-value-more-than-once)
*   比較：[`operator==`, `operator!=`](api-references.md#comparison)

## オプション { #options }

| 適用範囲 | 名前 |
| --- | --- |
| [`ReadFlag`](api-options.md#yyjsonreadflag) | `NoFlag`, `ReadInsitu`, `NumberAsRaw`, `BignumAsRaw`, `AllowInvalidUnicode`, `AllowInfAndNan`, `AllowBom` |
| [入力の拡張構文](api-options.md#flags-of-yyjsonreadt) | `ReadFlag::Json5`, `AllowComments`, `AllowTrailingCommas`, `AllowExtNumber`, `AllowExtEscape`, `AllowExtWhitespace`, `AllowSingleQuotedStr`, `AllowUnquotedKey` |
| [`WriteFlag`](api-options.md#yyjsonwriteflag) | `NoFlag`, `Pretty`, `PrettyTwoSpaces`, `NewlineAtEnd`, `EscapeUnicode`, `EscapeSlashes`, `LowercaseHex`, `AllowInvalidUnicode`, `AllowInfAndNan`, `InfAndNanAsNull` |
| [浮動小数点数の書き出し](api-options.md#choose-the-output-format) | `write_fp_to_fixed(n)`, `WriteFlag::FpToFloat` |
| [読み込みポリシー](api-options.md#read-policies) | `strict`, `reject_unknown_keys`, `reject_missing_keys`, `reject_null_as_missing`, `reject_duplicates` |
| [書き出し時のタグ](api-functions.md#yyjsonvalidate-yyjsonwith_validation) | [`emit_defaults`](api-annotations.md#yyjsonemit_defaults), `with_validation` |
| [スキーマの生成](api-schema.md#yyjsonjson_schema-yyjsonschema_options) | `write_direction`, `json_schema_2020_12`, `openapi_3_1`, `schema_options::id`, `schema_options::ref_prefix`, [`schema_collection::options::ref_prefix`](api-schema.md#yyjsonschema_collection) |

## アノテーション { #annotations }

*   登録：[`annotations<T>`, `annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate)、[`VISITABLE_STRUCT`](api-constraints.md#visitable_struct)
*   メンバとキー：[`field`](api-annotations.md#yyjsonfield)、[`property`](api-annotations.md#yyjsonproperty)、[`rename`](api-annotations.md#yyjsonrename)、[`skip`](api-annotations.md#yyjsonskip)、[`extra_keys`](api-annotations.md#yyjsonextra_keys)、[`pattern_properties`](api-annotations.md#yyjsonpattern_properties)
*   マップのキー：[`decimal_keys`, `key_caster<C>`, `from_key`, `to_key`](api-annotations.md#map-keys)
*   データの表現：[`transparent`](api-annotations.md#yyjsontransparent)、[`as_array`, `extra_items`, `items(false)`](api-annotations.md#yyjsonas_array-yyjsonextra_items)
*   キーの有無とデフォルト値：[`required`](api-annotations.md#yyjsonrequired)、[`default_`, `default_from`](api-annotations.md#yyjsondefault_-yyjsondefault_from)、[`emit_defaults`](api-annotations.md#yyjsonemit_defaults)
*   バリアントと列挙型：[`internal_tag`, `adjacent_tag`](api-annotations.md#yyjsoninternal_tag-yyjsonadjacent_tag)、[`enumerator`, `enum_format::name`, `integer`, `name_or_integer`](api-annotations.md#yyjsonenum_format-yyjsonenumerator)

## 制約 { #constraints }

| 検証対象 | 設定 |
| --- | --- |
| 許容値 | [`const_`, `enum_`, `json_text`](api-constraints.md#constraints)、[`satisfies`](api-constraints.md#yyjsonsatisfiesf)、[`matches<T>`](api-constraints.md#yyjsonmatchest) |
| 数値 | [`minimum`, `maximum`, `exclusive_minimum`, `exclusive_maximum`, `multiple_of`](api-constraints.md#constraints) |
| 文字列 | [`min_length`, `max_length`, `pattern`, `format`, `format_assertion`](api-constraints.md#constraints)、[`pattern_matcher<>`, `format_checker<>`](api-constraints.md#yyjsonpattern_matcher-yyjsonformat_checker) |
| 配列 | [`min_items`, `max_items`, `items`, `prefix_items`, `unique_items`, `contains`, `min_contains`, `max_contains`](api-constraints.md#constraints-of-elements) |
| オブジェクト | [`min_properties`, `max_properties`, `property_names`, `additional_properties`](api-constraints.md#constraints-of-elements)、[`dependent_required`](api-constraints.md#yyjsondependent_required) |
| 条件 | [`not_`, `if_then_else`, `if_`, `then`, `else_`, `all_of`, `any_of`, `one_of`](api-constraints.md#combinators-and-conditions) |

スキーマ出力専用：[`title`, `description`, `deprecated`, `read_only`, `write_only`, `examples`](api-constraints.md#schema-metadata)、[`schema`, `schema_extend`, `schema_name`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name)

## caster { #casters }

使用例：[合計の計算](custom-conversions.md#total-an-array-without-keeping-its-elements)、[2 通りの形式の読み込み](custom-conversions.md#read-a-host-list-in-two-formats)、[出力の絞り込み](custom-conversions.md#write-only-the-failed-checks)

*   変換用フック：[`caster<T>`, `from_json`, `to_json`, `should_omit`](api-casters.md#yyjsoncastert)、[`with_caster`](api-utilities.md#yyjsonwith_caster)
*   入力：[`json_view`](api-casters.md#yyjsonjson_view)、[`json_array_view`, `json_object_view`](api-casters.md#json_array_view-and-json_object_view)、[`array_sink<T>`, `append`](api-casters.md#yyjsonarray_sinkt)
*   出力：[`object_emitter`, `array_emitter`, `emplace_members`](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter)

## コンセプト { #concepts }

*   型変換：[`readable<T>`, `writable<T>`](api-concepts.md#yyjsonreadablet-yyjsonwritablet)、[`castable<Json, T>`](api-concepts.md#yyjsoncastablejson-t)、[所有権チェックの限界](api-concepts.md#limits-of-the-ownership-check)
*   DOM のパラメータ：[`json_value`, `json_object`, `json_array`](api-concepts.md#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array)、[`allocator_like`](api-concepts.md#yyjsonallocator_like)
*   リフレクションで取得したメンバ：[`field_assignable`, `all_fields_castable`](api-concepts.md#yyjsonfield_assignable-yyjsonall_fields_castable)

## 例外 { #exceptions }

*   解析とシリアライズ：[`read_error`, `code()`, `ReadErrorCode`](api-exceptions.md#yyjsonread_error)、[`write_error`, `code()`, `WriteErrorCode`](api-exceptions.md#yyjsonwrite_error)
*   型変換と検証：[`bad_cast`, `error_kind`, `text_position`, `kind()`, `path()`, `position()`, `keyword()`, `message()`, `what()`](api-exceptions.md#yyjsonbad_cast)。[不正な値の位置を特定する方法](validation-and-errors.md#locate-a-bad-value)も参照してください。

## アロケータ { #allocators }

[`allocator`](api-allocators.md#yyjsonallocator) はバックエンドのコールバックを保持します。インプレース解析に必要なパディングのバイト数は [`padding_size`](api-dom-functions.md#in-place-parsing) で確認できます。

[`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) は必要に応じて領域を拡張します。[`pool_allocator`](api-allocators.md#yyjsonpool_allocator) はヒープ上のバッファを使います。[`stack_pool_allocator<Byte>`](api-allocators.md#yyjsonstack_pool_allocatorstdsize_t-byte) はアロケータ自体にバッファを持ちます。[DOM のアロケータを再利用する方法](updates-and-memory-reuse.md#reuse-a-dom-allocator)も参照してください。

## 寿命 { #lifetimes }

[ノード](api-lifetimes.md#owning-and-reference-classes)、[文字列ビュー](api-lifetimes.md#strings-that-a-document-returns)、[借用した入力文字列](api-lifetimes.md#strings-that-a-mutable-document-is-built-from)、[出力バッファ](api-lifetimes.md#written-strings-and-allocators)の寿命がそれぞれ何に依存するかを確認してください。[スレッドセーフティ](faq.md#can-several-threads-use-cpp-yyjson-at-once)も参照してください。

## ユーティリティ { #utilities }

*   フィールド：[`nullable<T>`](api-utilities.md#yyjsonnullable)（明示的な `null`）、[`indirect<T>`](api-utilities.md#yyjsonindirect)（再帰的な値）
*   候補とビジター：[`any_of_variant`, `alt`](api-utilities.md#yyjsonany_of_variant-yyjsonalt)、[`one_of_variant`](api-utilities.md#yyjsonone_of_variant)、[`overloaded`](api-utilities.md#yyjsonoverloaded)

## ビルド設定 { #build-configuration }

*   [対応コンパイラ](api-build.md#compiler-support)、[バックエンドのバージョン：`CPPYYJSON_BACKEND_VERSION_HEX`, `yyjson_required_version`](api-build.md#backend-versions)、[外部の yyjson](api-build.md#options-with-an-external-yyjson)、[`cpp_yyjson_enable_lto`](api-build.md#link-time-optimization)
*   [バックエンドの設定](api-build.md#cmake-options)：`CPPYYJSON_USE_BUNDLED_YYJSON`, `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION`, `CPPYYJSON_ENABLE_AVX2`, `CPPYYJSON_READER_DEPTH_LIMIT`, `CPPYYJSON_WRITER_DEPTH_LIMIT`, `CPPYYJSON_RECURSION_DEPTH_LIMIT`, `CPPYYJSON_DISABLE_FILE`, `CPPYYJSON_DISABLE_HUGE_PAGES`
*   [ビルドターゲット](api-build.md#cmake-options)：`CPPYYJSON_BUILD_TEST`, `CPPYYJSON_BUILD_BENCH`, `CPPYYJSON_CHECK_CONSUMER_WARNINGS`, `CPPYYJSON_BUILD_CODEGEN`。[このリポジトリのビルド手順](api-build.md#building-this-repository)も参照してください。
*   コード生成：[CLI オプション](codegen-cli.md#options)、[入力の制限](codegen-cli.md#supported-input-and-limits)、[`cpp_yyjson_generate`](schema-cmake.md)
