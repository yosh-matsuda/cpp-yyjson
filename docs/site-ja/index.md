---
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.6**
{ .version }

# JSON for C++20

C++ の構造体やベクタ、列挙型で JSON を読み書きできます。`Server` のような[集成体](rules-structs.md#reflection)なら、マクロも型の登録も不要です。[Direct Read/Write](direct-read-write.md) では、読み書きのどちらでも中間の DOM を省けます。

cpp-yyjson は、C 言語向けの高速な JSON ライブラリ [yyjson](https://github.com/ibireme/yyjson) をベースにしています。
{ .credit }

[この例を試す :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[CMake に追加](installation.md#add-the-library-to-cmake){ .md-button }
[性能を比較](benchmarks.md){ .md-button }
{ .actions }

</div>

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

</div>

## 目的別ガイド { #what-do-you-want-to-do }

<div class="grid cards" markdown>

-   :lucide-zap: **JSON を高速に読み書きする**

    中間の DOM を作らずに JSON と C++ の値を直接変換できます。処理を繰り返す場合は、読み込み先と出力バッファを再利用できます。

    [Direct Read/Write](direct-read-write.md) · [実測値](direct-read-write.md#direct-vs-dom-timing) · [再利用の例](quick-start.md#try-with-server)

-   :lucide-list-checks: **入力を検証する**

    必須フィールドや値の範囲を指定し、条件を満たさなかったフィールドを特定できます。

    [制約の追加](annotations.md) · [エラーの報告](validation-and-errors.md#locate-a-bad-value)

-   :lucide-braces: **構造が決まっていない JSON を扱う**

    構造体を定義せずに JSON を参照・編集できます。1 つのフィールドだけ形式が変わる場合は、その値を JSON のまま保持できます。

    [DOM の編集](dom.md) · [C++ と JSON の併用](mixed.md)

-   :lucide-file-code: **C++ の型やスキーマを生成する**

    1 つの C++ の型から、[プログラムが受け付ける JSON と送信する JSON](schema-overview.md#read-or-write) の形式を示せます。JSON Schema や OpenAPI のコンポーネントスキーマから C++ の型も生成できます。

    [C++ からスキーマへ](schema-export.md) · [スキーマから C++ へ](schema-codegen.md)

</div>

[目的別ガイドをすべて見る :lucide-arrow-right:](how-to.md)

## 必要なデータに応じた読み込み方 { #how-much-of-the-document-do-you-need }

*   **一部のフィールドだけを読み込む：** 構造体に[必要なフィールドだけを宣言します](unknown-keys-and-values.md#read-selected-fields)。デフォルトでは、読み込み時にほかのキーを無視します。
*   **ペイロードの形式だけが変わる：** 外側の構造は C++ の型で表し、形式が分かるまで[ペイロードだけを JSON のまま保持します](mixed.md)。
*   **今後追加されるキーも残す：** 構造体に定義していないキーも書き戻せるように、[追加のキーと値をマップに保存します](unknown-keys-and-values.md#keep-unknown-keys)。

## 索引・関連情報 { #find-a-specific-answer }

[シンボル索引](reference.md) · [スキーマと C++ のどちらから始めるか](schema-overview.md) · [トラブルシューティング](troubleshooting.md) · [2.6 へのアップグレード](upgrading.md) · [使用ライブラリとライセンス](acknowledgements.md)
