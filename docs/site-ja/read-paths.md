# 読み込みにドキュメントが必要な条件 { #when-does-a-read-need-a-document }

`yyjson::read<T>` は、テキストから C++ オブジェクトに直接値を格納できます。例えば、構造体のフィールドが `id` だけなら、大きな `values` 配列の構文をチェックしながら、その配列を読み飛ばせます。**直接読み込み**でも、結果を格納する文字列やベクタの領域を確保することがあります。省けるのは、先に JSON の値からなるツリーを構築する処理です。

`read_into` と `merge_into` も直接読み込めます。3 つの関数のいずれでも、直接読み込むには同梱のバックエンドか [yyjson 0.12.0 以降](api-build.md#backend-versions)が必要です。ドキュメントを保持したい場合や、その文字列を借用したい場合は、[DOM](dom.md) を明示的に使ってください。

## フラグと入力を確認する { #check-the-flags-and-the-input }

直接読み込みに対応する型では、どの方法で読み込みを開始するかが[読み込みフラグ](api-options.md#flags-of-yyjsonreadt)で決まります。

| `yyjson::ReadFlag` | 動作 |
| --- | --- |
| `NoFlag` または `AllowInvalidUnicode` | テキストから直接読み込みを開始します。 |
| `AllowComments`、`AllowTrailingCommas`、`Json5` などの構文拡張 | 厳密な JSON は引き続き直接読み込みます。コメントなどの拡張構文が現れると、ドキュメントを使って先頭から読み直します。`AllowBom` を指定すると、直接読み込みでも先頭のバイト順マークを読み飛ばせます。 |
| `NumberAsRaw` または `BignumAsRaw` | 最初からドキュメントを使います。数値の原文は JSON の値として保持できますが、C++ の数値や文字列にはキャストできません。 |
| `ReadInsitu`（他のフラグと併用する場合も同様） | 呼び出すと `std::invalid_argument` が送出されます。in-situ パース用に書き込み可能な入力を受け付けるのは [DOM の読み込み](api-dom-functions.md#yyjsonread)だけです。 |

ほぼすべての入力に拡張構文が含まれる場合は、パースが 1 回で済むように `yyjson::read(json, flag).cast<T>()` を試してください。厳密な JSON でも、例えば指数部が 6 桁以上の数値があると、読み込みをやり直すことがあります。

## 型を確認する { #check-the-type }

通常の構造体、コンテナ、マップ、[タグ付きバリアント](rules-tags.md#tagged-variants)、[translator](caster.md)では、直接読み込めます。一時ドキュメントが必要な場合、ドキュメントにする範囲は**1 つの値**、**1 つのフィールド**、**入力全体**のいずれかです。主な例を次に示します。

*   **DOM 値を受け取る caster：** その値の読み込みにはドキュメントが必要です。そのような値のベクタなら、要素を個別にパースする代わりに、配列全体を 1 回でパースできます。ルートが複数のフィールドを持つ制約のない構造体なら、`read<T>` と `read_into` はベクタのフィールドだけをドキュメントにできます。そのフィールドがなければ、ドキュメントは不要です。代わりに [`json_view` を受け取る caster](rules-casters.md#reading-a-json-value-in-a-caster) を使えば、テキストを直接調べられます。
*   **ユーザコードを呼び出す可能性があるタグなしバリアント：** 読み込み側では、caster や述語を呼び出す前に候補を絞り込めるよう、ドキュメントを使います。ルートが複数のフィールドを持つ通常の構造体なら、`read<T>` と `read_into` は、**入力オブジェクト内で**最後に現れる `std::variant` または `yyjson::any_of_variant` だけをドキュメントにできます。
*   **JSON 値を比較する制約：** 例えば、構造体の配列に `unique_items` を指定すると、ドキュメントが必要です。一方、`items` でベクタの各要素に指定した数値の上限や下限は、直接読み込みながらチェックできます。直接読み込みでも、マップのサイズを確認するために 2 回走査することがあります。[制約のコスト](rules-checks.md#the-cost-of-constraints)を参照してください。
*   **登録済みの配列シンク：** シンクがネストしていても、まず入力全体をパースします。シンクを使うと、[C++ のベクタを作らずに要素を合計](custom-conversions.md#total-an-array-without-keeping-its-elements)できます。通常のユーザ定義の範囲には直接読み込めますが、読み込みをやり直すと `push_back` を再度呼び出すことがあります。シンクではこのやり直しを避けられますが、[バリアントの候補を個別に試す](conversions.md#delivery-and-retries)ときには `append` を再度呼び出すことがあります。

通常はフィールドだけをドキュメントにすれば済む場合でも、読み込みポリシー、必須フィールド、制約の指定や `merge_into` の使用によっては、入力全体をドキュメントにする必要があります。[コンテナとバリアントの規則の詳細](api-functions.md#direct-reads-and-the-fallback-to-a-document)を参照してください。

## 読み込み失敗時の再試行と診断 { #what-if-a-read-fails }

入力の構文に誤りがあると、2 回目のパースで `yyjson::read_error` を報告することがあります。正しい JSON でも `T` に変換できない場合は、`yyjson::bad_cast` を直接報告するか、問題の値だけをパースして型を特定するか、入力全体を読み直すことがあります。エラーが複数あると、ドキュメントからのキャストでは別のエラーを先に報告することがあります。[パスと位置](validation-and-errors.md#locate-a-bad-value)からエラー箇所を特定してください。

`from_json` では外部に副作用を及ぼす処理を避けてください。後続のフィールドで読み直しが必要になると、最終的に読み込みが成功しても、同じ値に対して複数回呼び出されることがあります。

## 診断ツールで読み込み経路を確認する { #check-the-path-with-diagnostics }

x86-64 または Arm64 の Linux では、同梱のバックエンドを使い、LTO を無効にして、このリポジトリのテスト一式をビルドしてください。次のコマンドは、Ninja Multi-Config で `build` ディレクトリを構成済みであることを前提とします。

```sh
cmake --build build --config Release --target count_read_paths
build/test/Release/count_read_paths partial 1000
build/test/Release/count_read_paths local 1000
build/test/Release/count_read_paths caster 1000
```

どのケースでも、同じ 2519 バイトの入力を読み込みます。`1` と `-1` が交互に並ぶ 1000 要素の配列の後に `"id":7` が続きます。

| ケース | 結果に必要なデータと読み込み方法 | `documents` | `largest_dom_bytes` |
| --- | --- | ---: | ---: |
| `partial` | 整数の `id` のみ | 0 | 0 |
| `local` | `id` だけを DOM の caster で読み込み | 1 | 1 |
| `caster` | 配列と `id` を読み込み、配列の要素には DOM の caster を使用 | 1 | 2501 |

3 つのケースはいずれも `initial_dom=0` で、直接読み込みから始めたことが分かります。`attempts` は、失敗も含めたドキュメントパーサの呼び出し回数です。`documents` はパースに成功した回数です。`largest_dom_bytes` は、パースに成功した各回で消費した入力バイト数の最大値です。入力全体のバイト数 `input_bytes` と比較してください。直接読み込みから始めて入力全体をパースしていれば、読み直しが発生した可能性があります。

[診断ガイド](benchmark-method.md#read-path-diagnostics)では、単一構成のビルド、その他のケース、意図的に制約違反を起こす方法、時間測定用の別ツール `bench_read_paths` を取り上げます。これらの診断は[ベンチマークの比較](benchmarks.md)には含まれません。
