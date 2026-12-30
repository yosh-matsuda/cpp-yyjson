# 性能のチューニング { #tune-performance }

JSON のパース時間には、C++ の構造体に変換する時間が含まれません。プログラムで構造体を使う場合は、変換まで含めて測定します。必要なキーが少なければ、[小さな構造体](unknown-keys-and-values.md#read-selected-fields)に読み込む場合と、[DOM でキーを検索する](dom.md)場合の所要時間を比較します。

## データバインディング API で C++ の型を読み書きする { #read-and-write-c-types-with-the-data-binding-api }

データの構造が分かっているときは、`yyjson::read<T>(json)` と `yyjson::write(t)` を使ってください。どちらも中間ドキュメントの構築を省けます。ベンチマークに使った [7 つのドキュメントと 2 つのメッセージ](benchmark-typed.md#data-binding-benchmarks)では、`read<T>` の所要時間は `read(json).cast<T>()` の 67–90% でした。`write(t)` の所要時間は、ルートの型に応じて `object(t).write()` または `array(t).write()` で書き出す場合の 35–85% でした。

コメントを許可していても、実際にコメントを含む入力が少ない場合は、`read<T>` に `yyjson::ReadFlag::AllowComments` を渡してください。直接読み込みに対応する型なら、厳密な JSON は引き続き直接読み込みます。大半の入力にコメントがある場合は、最初のコメントで読み込みをやり直さずに済むように、`yyjson::read(json, flag).cast<T>()` を試してください。[読み込みにドキュメントが必要な条件](read-paths.md)を参照してください。

### 文字列とビューの使い分け { #choose-between-strings-and-views }

*   **読み込み結果を保持する場合：** フィールドやマップのキーと値には `std::string` を使ってください。`read<T>`、`read_into`、`merge_into` は、呼び出し元に戻る前に一時ドキュメントを解放します。コンパイル時の[所有権のチェック](api-concepts.md#limits-of-the-ownership-check)では、借用した文字列をすべて検出できるわけではありません。
*   **ドキュメントを保持する場合：** `auto doc = yyjson::read(json);` で 1 回だけパースし、`doc.cast<T>()` で `std::string_view` や `yyjson::json_view` を介してテキストや値を借用してください。ビューを使う間は `doc` を破棄しないでください。

## 読み込み先と出力文字列を再利用する { #reuse-the-result-object-and-the-output-string }

似たメッセージを連続して処理する場合は、読み込み先と出力バッファをループの外で保持してください。[クイックスタート](quick-start.md#1-read-and-write-a-struct)の `main` の本体を次のコードに置き換えます。

```cpp
Server server;
std::string out;
for (const auto input : {R"({"host":"localhost","port":8080})",
                         R"({"host":"edge"})"})
{
    yyjson::read_into(input, server);
    yyjson::write(server, out);
    std::cout << out << '\n';
}
```

出力の 2 行目は `{"host":"edge","port":80}` です。`read_into` は省略されたフィールドをリセットしますが、文字列やベクタの確保済み領域と、[対応するマップ](api-functions.md#yyjsonread_into-yyjsonmerge_into)のノードを再利用できます。ポート番号 `8080` を維持する[部分更新](direct-read-write.md#replace-or-patch)には `merge_into` を使ってください。文字列を含む 6 つのドキュメントを使ったベンチマークでは、毎回新しいオブジェクトに読み込む場合と比べて、読み込み時間が `read_into` で 8–42%、`merge_into` で 8–44% 短縮されました。

`write(t, out)` は `out` を上書きします。出力先には `t` 内のデータとは別の領域を使ってください。出力サイズが分かっていれば、[そのサイズより大きい容量を確保](api-functions.md#output-capacity)しておいてください。直接書き出しでは、文字列の容量が足りなくなるたびに、書き出し済みのバイト列をコピーする必要があります。大きなデータを 1 回だけ出力する場合は、代わりに `write(t)` を試してください。最初の拡張後は `realloc` を使うため、バッファを移動せずに拡張できる場合があります。

## C++ の値を変換する caster を作る { #write-casters-that-convert-c-values }

まず、[キー名の変更](annotations.md)、[タグ付きバリアント](rules-tags.md#tagged-variants)、[`yyjson::value` 型のフィールド](mixed.md)のいずれかで、必要な変換をすでに表現できないか確認してください。

*   **読み込み：** [translator](caster.md)は C++ の値を受け取ります。[インプレース形式](rules-casters.md#reading-into-an-existing-field)なら、既存のフィールドに値を格納できます。caster 内で JSON を調べるには、[`yyjson::json_view`](rules-casters.md#reading-a-json-value-in-a-caster) を受け取り、その呼び出し中だけ使ってください。これらの形式では直接読み込めます。DOM の値を受け取る caster や[登録済みの配列シンク](conversions.md#read-only-array-sinks)にはドキュメントが必要です。入力のどの範囲をドキュメントにするかは、[その値を含む型](read-paths.md)によって決まることがあります。
*   **書き出し：** `to_json` から C++ の値を返すか、[emitter](rules-casters.md#writing-members-with-an-emitter)を使ってください。大きなメンバでは、[ビューまたは `std::cref` を返す](rules-casters.md#what-to_json-returns)とコピーを避けられます。フィールドを省略するには [`should_omit`](rules-casters.md#omitting-a-field-with-no-value) を使ってください。[変更可能な DOM 参照に値を書き込む](rules-casters.md#writing-into-a-json-value-in-a-caster) caster には、変換対象の値を格納する一時ドキュメントが必要です。その場合も、その値を含むオブジェクトは直接書き出せます。

## DOM API でアロケータを再利用する { #reuse-an-allocator-with-the-dom-api }

複数回の読み込みで同じ [`pool_allocator`](api-allocators.md#yyjsonpool_allocator) を使い、`yyjson::read(json, pool)` の前に `pool.reserve(json)` を呼び出してください。前のドキュメントがスコープを抜けてから、その領域を再利用してください。入力サイズが分からない場合は、[`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) が必要に応じて領域を拡張します。アロケータの再利用により、48.8 MB と 66.4 MB の入力では所要時間が[約 18%](benchmark-dom.md#read-findings) 短縮されましたが、それより小さい入力ではほとんど差がありませんでした。

パディング付きの書き込み可能なバッファをすでに所有している場合は、[in-situ パース](dom-memory.md#parse-in-situ)を試してください。パーサがバッファの内容を変更します。パース後は、ドキュメントがバッファを使っている間、バッファを破棄せず、内容も変更しないでください。in-situ パースのためだけに読み取り専用の入力をコピーすると、短縮できる時間よりコピーにかかる時間のほうが長くなることがあります。

出力先にすでにバッファがあるなら、[DOM を span に書き出してください](dom-memory.md#write-into-an-existing-buffer)。ドキュメントごとに `write_max_memory_usage` を呼び出す場合は、この関数の実行時間も測定に含めてください。書き出し時の走査に先立って、この関数もツリーを走査するためです。

## 挿入回数を減らしてドキュメントを構築する { #build-documents-with-fewer-insertions }

*   要素を 1 つずつ追加する代わりに、`yyjson::array(values)` で範囲全体を変換し、全要素の領域を 1 ブロックにまとめて確保してください。
*   文字列を参照するのは、その記憶領域が[ドキュメントの生存期間](api-lifetimes.md#lifetimes)を通じて有効な場合だけにしてください。それ以外の場合は `yyjson::copy_string` を渡してください。[配列のベンチマーク](benchmark-dom.md#document-building)では、`array_string_copy` の構築と書き出しに `array_string` の 2.5 倍の時間がかかりました。
*   `yyjson::value` の初期化リストでは、要素ごとにドキュメントを作成します。ペアをまとめたタプルなら、1 つのドキュメントにメンバを書き込みます。オブジェクトや配列をネストする場合は、`empty_object` または `empty_array` を挿入し、返された参照を通じてその場で値を格納してください。

例えば、`<tuple>` と `<utility>` をインクルードすると、次のように書けます。

```cpp
yyjson::object item = std::tuple{std::pair{"id", 1}, std::pair{"name", "book"}};
auto prices = item.emplace("prices", yyjson::empty_object);
prices.emplace("USD", 12);
prices.emplace("EUR", 10);
```

## キーの検索 { #key-lookup }

`json_view` でテキストから読み込むときは、先頭から順に 1 回だけ走査してください。配列の添字アクセスでは、毎回先頭から走査します。オブジェクトの `find`、`contains`、`operator[]` は指定のキーまで走査し、`size()` はオブジェクト全体を走査します。読み込み側では、直近に検索した数個のオブジェクトのメンバを記憶しています。

読み込む候補型を判別できるように、バリアントのタグを先頭に置いてください。[隣接タグ](rules-tags.md#adjacent-tag)を使う場合、タグより先にペイロードが現れると一時ドキュメントが必要です。`write` はタグを先頭に置きますが、[構造体のフィールドがタグを保持する](rules-tags.md#a-field-that-holds-the-tag)場合は宣言順に従います。

## 同梱バックエンドの高速化設定を有効にする { #build-with-the-fast-paths-of-the-bundled-backend }

直接読み込みと直接書き出しには、同梱のバックエンドか[外部の yyjson 0.12.0 以降](api-build.md#backend-versions)が必要です。[ベンチマーク用のビルド](benchmarks.md)に条件を近づけるには、次のようにします。

*   x86-64 では、対象の CPU がすべて AVX2 に対応している場合だけ `-DCPPYYJSON_ENABLE_AVX2=ON` を使ってください。これにより、同梱のバックエンドは文字列を 16 バイト単位から 32 バイト単位に切り替えて処理できます。`cpp_yyjson.hpp` でも AVX2 を有効にするには、対象の CPU 向けに自分のコードを別途コンパイルしてください。ベンチマークでは `-march=x86-64-v3` を使いました。
*   `FetchContent` または `add_subdirectory` を使う場合は、[`cpp_yyjson_enable_lto(my_app)`](api-build.md#link-time-optimization) で自分のターゲットと同梱のバックエンドを `Release` または `RelWithDebInfo` でまとめて最適化してください。
*   glibc を使う Linux 環境では、同梱のバックエンドは 32 MiB 以上のブロックに対して透過的ヒュージページを要求します。これにより、ページフォールトが減る場合があります。お使いの環境で効果を測るには、`-DCPPYYJSON_DISABLE_HUGE_PAGES=ON` を指定した 2 つ目のビルドを用意し、指定しない場合と比較してください。
