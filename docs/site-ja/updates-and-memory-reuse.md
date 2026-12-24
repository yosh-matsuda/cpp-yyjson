# データの更新とメモリの再利用 { #updates-and-memory-reuse }

格納先を再利用すると、メモリの確保回数を減らせる場合があります。以前の値も保持すべきかどうかは、受信するメッセージによります。

| 入力の内容 | 使う関数 | 省略されたフィールドの扱い |
| --- | --- | --- |
| [置き換え後のデータ全体](#replace-or-patch) | `read_into` | デフォルト値に戻す |
| [変更箇所のみ](#reset-a-field-or-delete-a-map-entry) | `merge_into` | 現在の値を保持する |

処理を繰り返す場合は、読み込みには [C++ オブジェクト](#reuse-a-c-object)、書き出しには[文字列](#reuse-the-output-string)、DOM ドキュメントには[アロケータ](#reuse-a-dom-allocator)を再利用してください。

## 置き換えと部分更新の違い { #replace-or-patch }

現在の購読設定では、ニュースと天気を 15 分ごとに配信しています。次のメッセージにはスポーツだけが記載されています。配信間隔はデフォルトの 60 分に戻すべきでしょうか、それとも 15 分のままにすべきでしょうか。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Subscription
{
    int minutes = 60;
    std::vector<std::string> topics;
};

int main()
{
    const Subscription current{15, {"news", "weather"}};
    const auto input = R"({"topics":["sports"]})";

    auto replacement = current;
    yyjson::read_into(input, replacement);
    std::cout << yyjson::write(replacement) << '\n';

    auto patched = current;
    yyjson::merge_into(input, patched);
    std::cout << yyjson::write(patched) << '\n';
}
```

```text
{"minutes":60,"topics":["sports"]}
{"minutes":15,"topics":["sports"]}
```

`read_into` の結果は `read<Subscription>(input)` と同じです。`merge_into` では、入力に `minutes` がないので、現在の配信間隔を保持します。どちらも **配列全体** を置き換えるため、部分更新でもトピックを末尾に追加したり、インデックスを指定して更新したりはしません。

読み込みに失敗した場合、格納先は有効なままですが、内容は未規定です。運用中の購読設定を更新する場合は、コピーに変更を適用し、読み込みが成功した後にだけ使用中の設定を置き換えてください。

## フィールドのリセットとマップの要素の削除 { #reset-a-field-or-delete-a-map-entry }

JSON Merge Patch では、構造体のフィールドをリセットしたりマップからキーを削除したりするのに `null` を使います。この例のパッチは、再試行回数をリセットし、ニュースの上限を削除して、スポーツの上限を変更します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

struct Settings
{
    int retries = 3;
    std::map<std::string, int> limits;
};

int main()
{
    Settings settings{5, {{"news", 10}, {"sports", 8}, {"weather", 2}}};
    const auto patch = R"({
        "retries": null,
        "limits": {"news": null, "sports": 4}
    })";
    yyjson::merge_into(patch, settings);
    std::cout << yyjson::write(settings) << '\n';
}
```

```json
{"retries":3,"limits":{"sports":4,"weather":2}}
```

`retries` のデフォルト値はゼロではなく、`Settings{}` での値です。このパッチは既存のマップにマージされるため、`weather` は変わりません。この例で **すべての** 上限をリセットするには、`{"limits":null}` を送信します。空のオブジェクト `{"limits":{}}` を送信しても、どの上限も変わりません。

この[マージ規則](api-functions.md#yyjsonread_into-yyjsonmerge_into)は、パッチのメンバに適用されます。最上位の `null` で `Settings` オブジェクトを置き換えることはできず、`yyjson::bad_cast` が送出されます。

## C++ オブジェクトを再利用する { #reuse-a-c-object }

格納先をループの外で宣言します。各レコードが独立している場合は `read_into` を使い、省略されたフィールドに前のレコードの値が残らないようにします。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Batch
{
    std::string sensor;
    std::vector<int> readings;
};

int main()
{
    const char* inputs[] = {
        R"({"sensor":"roof","readings":[12,13,14]})",
        R"({"sensor":"hall","readings":[21]})",
        R"({"sensor":"gate"})"
    };
    Batch batch;
    for (auto input : inputs)
    {
        yyjson::read_into(input, batch);
        std::cout << batch.sensor << ": " << batch.readings.size() << '\n';
    }
}
```

```text
roof: 3
hall: 1
gate: 0
```

次のレコードのほうが短くても、読み込み時に[文字列とベクタの確保済み領域を再利用](performance.md#reuse-the-result-object-and-the-output-string)できます。各バッチは次の読み込みの前に処理するか、保持する必要があればコピーしてください。各行に 1 レコードずつ記録されている場合は、[JSON Lines の読み込み](files-and-formats.md#read-json-lines)を参照してください。

## 出力文字列を再利用する { #reuse-the-output-string }

`write` の第 2 引数に同じ `std::string` を渡します。呼び出すたびに前のテキストが上書きされ、文字列の容量は維持されます。想定するバイト数が分かっていれば、ループの前に 1 回だけ、[その値より大きい容量を確保](api-functions.md#output-capacity)します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Reading
{
    std::string sensor;
    int value;
};

int main()
{
    const Reading readings[] = {{"greenhouse", 21}, {"roof", 9}};
    std::string output;
    output.reserve(4096);
    for (const auto& reading : readings)
    {
        yyjson::write(reading, output);
        std::cout << output << '\n';
    }
}
```

```text
{"sensor":"greenhouse","value":21}
{"sensor":"roof","value":9}
```

次の書き出しの前に、テキストを出力するか送信してください。書き出す値は、`std::string_view` や `output` 内を指すポインタを介する場合でも、出力先を参照してはいけません。[`write` のこのオーバーロード](api-functions.md#yyjsonwrite)が `yyjson::write_error` を送出すると、`output` は空になります。

## DOM アロケータを再利用する { #reuse-a-dom-allocator }

[DOM ドキュメント](dom.md)を 1 つずつ読み込む場合は、ループの外で `pool_allocator` を保持します。読み込みのたびに、事前に入力テキストを渡して `reserve` を呼び出します。現在のバッファが小さすぎる場合にだけ、プールが拡張されます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string_view>

int main()
{
    const std::string_view inputs[] = {
        R"({ "sensor": "roof", "value": 9 })",
        R"([ 21, 22 ])"
    };
    yyjson::pool_allocator pool;
    for (auto input : inputs)
    {
        pool.reserve(input);
        auto doc = yyjson::read(input, pool);
        std::cout << doc.write() << '\n';
    }
}
```

```text
{"sensor":"roof","value":9}
[21,22]
```

`doc` は次の読み込みの前にスコープを外れます。ドキュメントを破棄せずに保持すると、プールの領域を占有して、次の読み込みで `yyjson::read_error` が送出されることがあります。`reserve(input)` は、プールが **空** であることを前提に、その読み込みに必要なサイズを確保します。`doc.write(pool)` のための領域まで保証するわけではありません。この例では、出力に別の記憶領域を使うために `doc.write()` を呼び出しています。

必要に応じて拡張するバッファを使うには、[`yyjson::dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) を指定し、`reserve` を省略します。[DOM アロケータ](api-allocators.md#allocators)は `read_into` や `merge_into` の引数には指定できません。
