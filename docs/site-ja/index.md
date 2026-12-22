---
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.7**
{ .version }

# JSON for C++20

[Direct Read/Write](direct-read-write.md) では、中間のツリーを作らずに JSON と C++ の値を直接変換できます。[DOM](dom.md) を使えば、構造体を定義せずに JSON を参照・編集できます。

[2 つの方法を組み合わせる](mixed.md)こともできます。形式が決まっているフィールドには C++ の型を使い、形式が変わるフィールドは JSON のまま保持できます。

cpp-yyjson は、C 言語向けの高速な JSON ライブラリ [yyjson](https://github.com/ibireme/yyjson) をベースにしています。
{ .credit }

[はじめる :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[CMake に追加](installation.md#add-the-library-to-cmake){ .md-button }
[性能を比較](benchmarks.md){ .md-button }
{ .actions }

</div>

=== "Direct Read/Write"

    ```cpp
    struct Server
    {
        std::string host;
        int port = 80;
    };

    const auto input =
        R"({"host":"localhost","port":8080})";
    auto server = yyjson::read<Server>(input);
    server.port = 443;
    std::cout << yyjson::write(server);
    // {"host":"localhost","port":443}
    ```

=== "DOM"

    ```cpp
    const auto input =
        R"({"host":"localhost","port":8080})";
    auto doc = yyjson::read(input);
    auto edited = yyjson::object(doc);
    edited["port"] = 443;
    std::cout << edited.write();
    // {"host":"localhost","port":443}
    ```

    `read(input)` は読み取り専用のドキュメントを返します。元のドキュメントを残したまま[コピーを編集します](dom.md#inspect-the-original-and-edit-a-copy)。

</div>

## cpp-yyjson の特徴 { #what-do-you-want-to-do }

<div class="grid cards features" markdown>

-   :lucide-box: **マクロ不要のデータバインディング**

    `Server` のような[集成体](rules-structs.md#reflection)では、型を登録しなくてもフィールド名が JSON のキーになります。[必要なフィールドだけを宣言](unknown-keys-and-values.md#read-selected-fields)し、ほかのキーを無視できます。

    [ネストした構造体](cpp-type-conversions.md#read-and-write-nested-structs) · [フィールド名の変更](field-names-and-defaults.md#rename-a-json-key)

-   :lucide-braces: **C++ の型と DOM の併用**
    { #how-much-of-the-document-do-you-need }

    形式が変わるフィールドは、構造体の中で `yyjson::value` として保持できます。後から `cast<T>()` で変換することも、JSON のまま書き戻すこともできます。

    [C++ と JSON の併用](mixed.md) · [未知のキーの保持](unknown-keys-and-values.md#keep-unknown-keys)

-   :lucide-arrow-left-right: **C++ と JSON の間の型変換**

    構造体を JSON のオブジェクトや配列で表せます。型ごとに独自の変換を定義したり、特定のフィールドだけ変換方法を変えたりできます。

    [変換方法の選び方](cpp-type-conversions.md#choose-a-conversion) · [caster の作成](caster.md)

-   :lucide-recycle: **メモリの再利用**

    読み込み先のオブジェクトや出力文字列を繰り返し使えます。DOM API では、複数のドキュメントでアロケータを再利用できます。

    [バッファの再利用](quick-start.md#try-with-server) · [DOM のアロケータの再利用](performance.md#reuse-an-allocator-with-the-dom-api)

-   :lucide-list-checks: **データの検証**

    型と一緒に必須フィールドや値の範囲を宣言できます。検証エラーに含まれる JSON Pointer から、条件を満たさなかった値を特定できます。

    [制約の追加](annotations.md) · [エラーの位置の特定](validation-and-errors.md#locate-a-bad-value)

-   :lucide-file-code: **JSON Schema とコード生成**

    1 つの C++ の型から[入力と出力の形式](schema-overview.md#read-or-write)を示せます。JSON Schema や OpenAPI のコンポーネントスキーマから C++ の型も生成できます。

    [C++ からスキーマへ](schema-export.md) · [スキーマから C++ へ](schema-codegen.md)

</div>

## 性能 { #performance }

=== "読み込み"

    グラフでは、cpp-yyjson で JSON を構造体に直接読み込む場合と、DOM を経由する場合を比較しています。Glaze と reflect-cpp でも同じフィールドを読み込みます。読み込み先のオブジェクトは毎回新しく作成します。棒が高いほどスループット（GB/s）が高くなります。

    [![7 つのドキュメントと 2 つの短いメッセージの読み込みスループット](benchmark/images/typed_read_throughput.svg){ loading=lazy width=980 height=432 }](benchmark/images/typed_read_throughput.svg)

=== "書き出し"

    グラフでは、cpp-yyjson で構造体から JSON を直接書き出す場合と、DOM を経由する場合を比較しています。Glaze と reflect-cpp でも同じフィールドを書き出します。出力文字列は毎回新しく作成します。棒が高いほどスループット（GB/s）が高くなります。

    [![7 つのドキュメントと 2 つの短いメッセージの書き出しスループット](benchmark/images/typed_write_throughput.svg){ loading=lazy width=980 height=432 }](benchmark/images/typed_write_throughput.svg)

cpp-yyjson 2.7.0 · Intel Core i9-12900K · GCC 15.2 · [測定方法](benchmark-method.md)

[読み書きの性能を比較する](benchmarks.md) · [性能のチューニング](performance.md) · [読み込みにドキュメントが必要な条件](read-paths.md)

## ドキュメント { #find-a-specific-answer }

[クイックスタート](quick-start.md) · [目的別ガイド](how-to.md) · [JSON Schema とコード生成](schema-overview.md) · [API リファレンス](reference.md)

[FAQ](faq.md) · [トラブルシューティング](troubleshooting.md) · [2.7 へのアップグレード](upgrading.md) · [使用ライブラリとライセンス](acknowledgements.md)
