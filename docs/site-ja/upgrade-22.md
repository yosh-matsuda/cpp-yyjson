# 2.1 から 2.2 への移行 { #upgrading-from-21-to-22 }

2.2 では、制約、読み込みポリシー、JSON Schema が加わりました。既存のコードについては、[エラー処理](#error-handling)、[バリアントの caster](#untagged-variants)、[書き出し](#writing-json)、[マージパッチ](#merge-patches)を確認してください。C++26 のリフレクションを使う場合は、[アノテーションの位置](#c26-annotations-on-a-struct)も確認してください。

## エラー処理 { #error-handling }

### `bad_cast::what()` の文面 { #the-text-of-bad_castwhat }

例外の文面を比較している場合は、`kind()`、`path()`、`position()` を使って[変換エラー](rules-errors.md#conversion-errors)を特定する方法に切り替えてください。説明だけが必要な場合は、`message()` を使ってください。2.2 では `yyjson::bad_cast::what()` はその説明で始まり、パス、位置、開発者向けの注記が続きます。

```text
2.1: int is not constructible from JSON string at /x/a/k (line 1, column 37, pos 36)
2.2: expected an integer, got a string at /x/a/k (line 1, column 37, pos 36); reading int
```

独自の caster が `bad_cast` を送出する場合、`what()` は引き続き指定したテキストで始まります。その場合、`message()` は `the value is not valid` です。

### オブジェクトを 1 つのペアとして読み込む場合 { #reading-an-object-as-a-single-pair }

どちらのバージョンも `read<std::pair<std::string, int>>(R"({"a":1})")` を拒否します。2.1 では `what()` はペアについて `is not constructible from JSON` と報告していました。2.2 では `message()` は `expected an array, got an object` です。`kind() == yyjson::error_kind::type` をテストしてください。1 つのペアを読み込むには、`["a",1]` のような配列を指定してください。

## タグなしのバリアント { #untagged-variants }

### 次の候補型を試すための例外 { #exceptions-in-an-untagged-variant }

[タグなしの `std::variant`](rules-variants.md#untagged-variants) で、現在の候補型が値を受け付けず、次の候補型を試す場合は、caster から `yyjson::bad_cast` を送出してください。`std::logic_error` などの他の例外は、呼び出し側に伝播するようになりました。2.1 では、これらの例外でもバリアントは次の候補型を試していました。

どの候補型も値を受け付けない場合、読み込み側は記録していないエラーを診断するために caster を再び呼び出すことがあります。

### 構造体を候補から除外するときの caster の呼び出し { #a-field-caster-in-a-skipped-struct-alternative }

副作用を伴う処理はフィールドの caster から切り離し、キャストが終わってから、選択された候補型に対して実行してください。`int` フィールドに文字列が指定されているなど、フィールドが読み込めない種類の JSON メンバがある場合、DOM キャストでは構造体全体をスキップできるようになりました。

2.1 では、`int` フィールドをキャストする前に、先行するメンバの caster が `std::logic_error` を送出することがありました。バリアントはその例外を捕捉して次の候補型を試していました。2.2 では、その caster を一度も呼び出さずに、以前と同じ候補型を選択できる場合があります。

## JSON の書き出し { #writing-json }

### 名前のない `std::monostate` と隣接タグの書き出し { #writing-a-tag-beside-an-unnamed-stdmonostate }

構造体が隣接タグをフィールドに格納する場合、`{"d":null}` を読み込むと、そのフィールドが空のままになることがあります。`d` が名前のない `std::monostate` を保持し、タグが出力される場合は、そのタグが `""` でも、`write` は `std::invalid_argument` を送出するようになりました。2.1 では、文字列の候補型 `s` を示すタグによって `{"kind":"s","d":null}` が生成されることがありました。文字列は `null` を受け付けないため、これを読み戻すと失敗していました。

`yyjson::field("kind", yyjson::default_, yyjson::min_length(1))` で空のタグを省略するか、`ids` で `std::monostate` に名前を付けてタグのフィールドにその名前を設定してください。[タグを保持するフィールド](rules-tags.md#a-field-that-holds-the-tag)を参照してください。

### 名前のない列挙値 { #an-enumerator-value-without-a-name }

`static_cast<Color>(7)` のような名前のない列挙値を書き出す場合は、`yyjson::bad_cast` の代わりに `yyjson::write_error` を捕捉してください。この変更は、`write`、`yyjson::value(t)`、その他の DOM コンストラクタに適用されます。このような値を許可するには、[`yyjson::enum_format::integer` または `yyjson::enum_format::name_or_integer`](rules-enums.md#formats-and-renamed-enumerators) を選択してください。

## マージパッチ { #merge-patches }

### `merge_into` で値を新規作成するときの `null` { #null-in-a-new-value-of-merge_into }

パッチがオブジェクトを作成する場合、元のオブジェクトが存在しなくても `merge_into` は[値が `null` のメンバを削除する](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry)ようになりました。マップにエントリを追加するパッチ、空の `std::optional` に値を設定するパッチ、タグ付きのバリアントを新しい候補型に切り替えるパッチを確認してください。

*   `std::map<std::string, yyjson::value>` では、`{"k":{"z":null,"a":1}}` は `{"a":1}` を値とする `k` を作成します。2.1 では `"z":null` を保持していました。新しい値が `std::vector<std::pair<std::string, std::optional<int>>>` のようにペアを要素とする範囲の場合にも、同じ変更が適用されます。
*   `{"type":"circle","r":null}` でバリアントを円に切り替えると、円の `r` にはデフォルト値が入ります。2.1 では `bad_cast` が送出されていました。

### 隣接タグを持つバリアントへの `null` の指定 { #null-for-a-variant-with-an-adjacent-tag }

`yyjson::adjacent_tag("t", ...)` を使っている場合、`body` をクリアするには `{"body":null,"t":null}` を送信してください。2.1 では `{"body":null}` だけでフィールドをクリアしていました。2.2 では、そのパッチを適用すると `t` が値のない候補型を指したままになるため、`merge_into` は `bad_cast` を送出します。[`read_into` と `merge_into` でのタグ付きバリアントの扱い](rules-tags.md#tagged-variants-with-read_into-and-merge_into)を参照してください。

## 構造体に付ける C++26 のアノテーション { #c26-annotations-on-a-struct }

C++26 の静的リフレクションを使う場合、ライブラリは構造体自体に付けたアノテーションも読み取るようになりました。2.1 では、`struct [[=yyjson::skip]] S` のように構造体に付けたメンバ用の設定を無視していました。2.2 ではコンパイルに失敗します。その設定を削除するか、[対象のメンバに移してください](rules-fields.md#c26-annotations)。

**次へ：** [2.2 から 2.3 への移行](upgrade-23.md)
