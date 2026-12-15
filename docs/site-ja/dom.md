# DOM の参照と編集 { #explore-and-edit-the-dom }

サーバの設定に、プログラムが認識しない `tags` という配列が含まれているとします。目的は、ほかの設定をすべて残したままポートだけを変更することです。JSON を**ドキュメント**（DOM）、つまり JSON の値からなるツリーとして読み込めば、キーごとにフィールドを宣言する必要はありません。

## 元の設定を確認してコピーを編集する { #inspect-the-original-and-edit-a-copy }

[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)の `main.cpp` を次のプログラムに置き換えます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({
        "host": "localhost",
        "port": 8080,
        "tags": ["web", "prod"]
    })";
    auto doc = yyjson::read(input);
    auto object = doc.as_object();
    if (!object)
    {
        std::cerr << "Expected a configuration object\n";
        return 1;
    }

    for (const auto& [key, value] : *object)
        std::cout << key << " = " << value.write() << '\n';

    auto edited = yyjson::object(doc);
    edited["port"] = 443;
    std::cout << edited.write() << '\n';
}
```

ビルドして実行します。最初の 3 行には元のオブジェクトのメンバが表示されます。最後の行にもタグが 2 つとも残っています。

```text
host = "localhost"
port = 8080
tags = ["web","prod"]
{"host":"localhost","port":443,"tags":["web","prod"]}
```

`host` には引用符がなく、`"localhost"` には引用符が残っています。ループ内でキーはテキストとして、値は JSON として出力しているためです。キーを右揃えにするには、`#include <format>` を追加します。ループ内の出力文を次の[書式付き出力](api-references.md#stdformat-support)に置き換えます。

```cpp
std::cout << std::format("{:>8} = {}", key, value) << '\n';
```

## 読み取り専用のドキュメントと編集用のコピー { #why-make-a-copy }

テンプレート引数を指定せずに `yyjson::read(input)` を呼び出すと、読み取り専用のドキュメントが返ります。ルートがオブジェクトでない場合、`as_object()` は空の optional を返します。オブジェクトだと分かれば、各メンバを C++ の型に変換せずに順に処理できます。

`yyjson::object(doc)` は、元のオブジェクトの編集可能なコピーを作成します。`edited["port"]` に代入すると、キーがあれば値を置き換え、なければキーを追加します。元のドキュメントは変わりません。

形式が変わるフィールドが 1 つだけなら、[構造体の中でそのフィールドだけを JSON のまま保持できます](mixed.md)。任意の追加キーをマップに保存するには、[`extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) を使ってください。

[キーの検索、ツリーの走査、編集の具体例](explore-and-edit-json.md)では、まずキー検索の表を参照してください。特に、`find()` はキーがなくても挿入しない点に注目してください。

手元にバッファがあれば、[編集したドキュメントの出力先に使う](dom-memory.md#write-into-an-existing-buffer)ことも、元の入力を残す必要がなければ[バッファ内で直接解析する](dom-memory.md#parse-in-situ)こともできます。ツリー自体のメモリ管理には、[DOM 用のアロケータを選んでください](dom-memory.md#choose-a-dom-allocator)。
