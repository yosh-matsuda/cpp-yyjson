# JSON の参照と編集 { #explore-and-edit-json }

キーを調べるだけのつもりでも、検索方法によってはドキュメントが変わります。`yyjson::read` が返すツリーは読み取り専用です。一方、[編集可能なコピー](#edit-an-independent-copy)を作り、非 const オブジェクトの `operator[]` に存在しないキーを渡すと、そのキーが挿入されます。

## 検索方法の選び方 { #choose-a-lookup }

| オブジェクトに対する操作 | キーがない場合の動作 |
| --- | --- |
| `contains(key)` | `false` を返す |
| [`find(key)`](#look-up-a-key) | `end()` を返す |
| 読み取り専用オブジェクトの `obj[key]` | `std::out_of_range` を送出する |
| [変更可能な非 const オブジェクトの `obj[key]`](#add-change-or-remove-a-member) | 値を `null` としてキーを挿入する |

## キーを検索する { #look-up-a-key }

何も挿入せずに、キーがない場合と値の型が異なる場合を区別するには、`find` を使います。この例の `as_uint()` はゼロを含む非負の整数を受け入れます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const char* inputs[] = {"{}", R"({"port":"80"})", R"({"port":80})"};
    for (auto input : inputs)
    {
        auto doc = yyjson::read(input);
        auto obj = doc.as_object();
        if (!obj)
        {
            std::cout << "not an object\n";
            continue;
        }
        auto it = obj->find("port");
        if (it == obj->end())
            std::cout << "missing\n";
        else if (auto port = (*it).second.as_uint())
            std::cout << *port << '\n';
        else
            std::cout << "not an unsigned integer\n";
    }
}
```

```text
missing
not an unsigned integer
80
```

`as_uint()` が確認するのは整数の範囲であり、ポート番号が有効かどうかではありません。ポート番号を一定の範囲に制限するには、[制約を追加します](validation-and-errors.md#limit-string-lengths-and-numeric-ranges)。キーを検索するたびにオブジェクトを走査するため、値も必要な場合は、`contains` に続けて `operator[]` を使う代わりに `find` を 1 回だけ呼び出してください。

## 複数の種類の JSON 値を扱う { #handle-several-kinds-of-json-value }

検索には、数値の ID とユーザ名のどちらでも指定できるとします。`inspect` を使うと、入力を共通の型に変換せず、種類ごとに直接処理できます。文字列 `"42"` は名前のままで、数値の `42` とは区別されます。

```cpp
#include "cpp_yyjson.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>

int main()
{
    auto doc = yyjson::read(R"([42,"42",false])");
    auto items = doc.as_array().value();
    for (const auto& item : items)
    {
        item.inspect(yyjson::overloaded{
            [](std::uint64_t id) { std::cout << "id: " << id << '\n'; },
            [](std::string_view name) { std::cout << "name: " << name << '\n'; },
            [](const auto&) { std::cout << "unsupported\n"; }
        });
    }
}
```

```text
id: 42
name: 42
unsupported
```

このビジターは、非負の整数だけを ID として受け入れます。負の整数も受け入れるには、`std::int64_t` のオーバーロードを追加します。名前はドキュメントの記憶領域を借用します。[数値を生のテキストとして読み込む](files-and-formats.md#preserve-integers-larger-than-64-bits)場合は、[ビジターに生の数値を扱う候補がない](api-dom.md#type-inspection)ので、`inspect` を呼び出す **前に** `is_raw()` で確認してください。

想定する値の種類が 1 つなら、`as_*` を 1 回呼び出すほうが簡単です。ドキュメントを破棄した後も型付きの結果を保持するには、[バリアントとして読み込む方法](recursive-and-variant-types.md#choose-between-untagged-alternatives)を検討してください。

## すべての値を走査する { #walk-every-value }

オブジェクトと配列はレンジとして反復処理できます。次の再帰関数 `walk` は、オブジェクトと配列をたどり、スカラー値をドキュメントに現れる順に出力します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

void walk(yyjson::reader::const_value_ref value)
{
    if (auto object = value.as_object())
    {
        for (const auto& member : *object)
            walk(member.second);
    }
    else if (auto array = value.as_array())
    {
        for (const auto& item : *array)
            walk(item);
    }
    else
    {
        std::cout << value.write() << '\n';
    }
}

int main()
{
    auto doc = yyjson::read(R"({"ports":[80,443],"tls":{"cert":null}})");
    walk(doc);
}
```

```text
80
443
null
```

値を所有するドキュメントは、使い終わるまで破棄しないでください。C++20 では、`as_array()` または `as_object()` が返す optional を変数に格納してから、その内容を反復処理します。この再帰の例ではネストの深さに上限があることを想定しているため、ネストの深いドキュメントには明示的なスタックを使ってください。

## 独立したコピーを編集する { #edit-an-independent-copy }

読み込み専用のドキュメントから変更可能なオブジェクトを構築して、ネストした配列を含むツリーをコピーします。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    auto original = yyjson::read(R"({"ports":[80]})");
    auto edited = yyjson::object(original);
    edited["ports"].as_array().value().emplace_back(443);
    std::cout << original.write() << '\n';
    std::cout << edited.write() << '\n';
}
```

```text
{"ports":[80]}
{"ports":[80,443]}
```

この例では、入力に配列が含まれることが分かっています。任意の入力を扱う場合は、[最初にキーと型を確認してください](#look-up-a-key)。変更可能なオブジェクトを `auto other = edited;` でコピーすると、コピー元とコピー先がドキュメントを共有します。そのオブジェクトの独立したコピーを作るには、`yyjson::object other{yyjson::writer::const_object_ref(edited)};` を使います。

## メンバを追加、変更、削除する { #add-change-or-remove-a-member }

キーがないときだけ値を設定するには、`try_emplace` を使います。無条件に値を設定するには、`operator[]` を使って代入します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    yyjson::object server{{"port", 80}, {"debug", true}};
    server.try_emplace("port", 8080);
    server.try_emplace("host", "localhost");
    std::cout << server.write() << '\n';
    server["port"] = 443;
    server.erase("debug");
    std::cout << server.write() << '\n';
}
```

```text
{"port":80,"debug":true,"host":"localhost"}
{"port":443,"host":"localhost"}
```

`emplace` では重複するキーを追加できます。`erase` はその名前を持つメンバをすべて削除します。DOM オブジェクトではなく C++ の構造体を更新する場合は、[置き換えと部分更新の違い](direct-read-write.md#replace-or-patch)を参照してください。

## 構造体を使わずに JSON を組み立てる { #build-json-without-a-struct }

`empty_array` で子配列を作成し、その場で要素を追加します。元の文字列がドキュメントより先にスコープを外れる可能性がある場合や、ドキュメントの使用中に変わる可能性がある場合は、`copy_string` を使ってください。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

int main()
{
    yyjson::object server;
    std::string host = "localhost";
    server.emplace("host", host, yyjson::copy_string);
    host.clear();

    auto ports = server.emplace("ports", yyjson::empty_array);
    ports.emplace_back(80);
    ports.emplace_back(443);
    std::cout << server.write() << '\n';
}
```

```json
{"host":"localhost","ports":[80,443]}
```

`copy_string` を指定しないと、ドキュメントは左辺値 `host` の文字データを参照します。文字列リテラルの寿命はプログラムの実行中ずっと続きます。[文字列の寿命](api-lifetimes.md#strings-that-a-mutable-document-is-built-from)を参照してください。

## 2 つの JSON 値を比較する { #compare-two-json-values }

`write()` が返すテキストではなく、値そのものを `==` で比較します。オブジェクトのキーの順序は比較結果に影響しません。配列の要素の順序は比較結果に影響します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    auto a = yyjson::read(R"({"id":1,"ports":[80,443]})");
    auto b = yyjson::read(R"({"ports":[80,443],"id":1.0})");
    auto c = yyjson::read(R"({"id":1,"ports":[443,80]})");
    std::cout << std::boolalpha << (a == b) << '\n' << (a == c) << '\n';
}
```

```text
true
false
```

`1` と `1.0` は同じ数値を正確に表します。[読み取り専用の値と編集可能な値を比較する](api-references.md#comparison)こともできます。構造体に `yyjson::object` 型のメンバがある場合、`operator==` を `= default` で定義すると、そのメンバも内容に基づいて比較されます。

## DOM の値を出力する { #print-a-dom-value }

JSON だけを出力するには、`value.write()` の結果をストリームに送ります。メッセージに値を埋め込むには、`std::format` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <format>
#include <iostream>

int main()
{
    auto doc = yyjson::read(R"({"host":"localhost"})");
    std::cout << doc.write() << '\n';
    std::cout << std::format("Server: {}", doc) << '\n';
}
```

```text
{"host":"localhost"}
Server: {"host":"localhost"}
```

どちらもコンパクトな形式の JSON を使います。インデントを付けるには、[ドキュメントを整形して出力します](files-and-formats.md#pretty-print-json)。
