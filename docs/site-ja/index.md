---
title: Overview
hide:
  - navigation
  - toc
---

<div class="intro" markdown="1">
<div markdown="1">

**cpp-yyjson 2.6**
{ .version }

# JSON for C++20

中間の DOM を作らずに、[JSON と C++ の構造体を直接変換できます](direct-read-write.md)。メンバ名がそのまま JSON のキーになります。マクロも型の登録も不要です。

cpp-yyjson は、C 言語向けの高速な JSON ライブラリ [yyjson](https://github.com/ibireme/yyjson) をベースにしています。
{ .credit }

[クイックスタート :lucide-arrow-right:](quick-start.md){ .md-button .md-button--primary }
[目的別ガイド](how-to.md){ .md-button }
[ベンチマーク](benchmarks.md){ .md-button }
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

    `read_into` は文字列やベクタの確保済み領域を再利用できます。`write(t, out)` では出力バッファを再利用できます。

    [Direct Read/Write](direct-read-write.md) · [DOM 経由との比較](direct-read-write.md#direct-vs-dom-timing)

-   :lucide-braces: **任意の形式の JSON を編集する**

    プログラムが認識しない設定も残したまま、サーバのポートを変更します。

    [DOM の参照と編集](dom.md)

-   :lucide-list-checks: **入力を検証する**

    フィールドを必須にして値の範囲を制限し、どの値が条件を満たさなかったかを具体的に示します。

    [制約の追加](annotations.md) · [エラーの報告](validation-and-errors.md#locate-a-bad-value)

-   :lucide-file-code: **C++ の型やスキーマを生成する**

    JSON Schema や OpenAPI のコンポーネントスキーマから C++ の型を生成できます。C++ の型からは、読み込み用と書き出し用のスキーマを出力できます。

    [スキーマから C++ へ](schema-codegen.md) · [C++ からスキーマへ](schema-export.md)

</div>

## 必要なデータに応じた読み込み方 { #how-much-of-the-document-do-you-need }

*   **一部のフィールドだけを読み込む：** 構造体に[必要なフィールドだけを宣言します](unknown-keys-and-values.md#read-selected-fields)。デフォルトでは、読み込み時にほかのキーを無視します。
*   **ペイロードの形式だけが変わる：** 外側の構造は C++ の型で表し、形式が分かるまで[ペイロードだけを JSON のまま保持します](mixed.md)。
*   **今後追加されるキーも残す：** 構造体に定義していないキーも書き戻せるように、[追加のキーと値をマップに保存します](unknown-keys-and-values.md#keep-unknown-keys)。

## 索引・関連情報 { #find-a-specific-answer }

[シンボル索引](reference.md) · [スキーマと C++ のどちらから始めるか](schema-overview.md) · [トラブルシューティング](troubleshooting.md) · [2.6 へのアップグレード](upgrading.md) · [使用ライブラリとライセンス](acknowledgements.md)
