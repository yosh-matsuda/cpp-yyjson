# C++ の値と JSON の値を組み合わせる { #mix-c-and-json-values }

サーバの各プラグインには名前と設定があります。名前は必ず文字列ですが、設定は各プラグインが独自に定義します。どのプラグインが設定を使うか分かるまで、名前は `std::string`、設定は `yyjson::value` として保持します。

## 形式が分かる部分だけを変換する { #convert-just-the-part-you-recognize }

[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)で、次のコードを `main.cpp` として使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Plugin
{
    std::string name;
    yyjson::value settings;
};

struct Cache
{
    int capacity;
};

int main()
{
    auto plugin = yyjson::read<Plugin>(
        R"({"name":"cache","settings":{"capacity":64,"unit":"MB"}})");

    if (plugin.name == "cache")
    {
        auto cache = plugin.settings.cast<Cache>();
        std::cout << cache.capacity << '\n';
    }
    std::cout << yyjson::write(plugin) << '\n';
}
```

```text
64
{"name":"cache","settings":{"capacity":64,"unit":"MB"}}
```

`cast<Cache>()` は `capacity` だけを別の C++ オブジェクトに読み込みます。`plugin.settings` 自体は置き換えないため、出力には `unit` も残ります。プラグイン名が異なる場合は変換を行わず、設定が配列や文字列であってもそのまま保持します。

## フィールドが保持するデータとその寿命 { #what-does-the-field-keep }

`yyjson::value` は JSON の値のコピーを所有します。入力テキストを破棄した後でも使えます。フィールドの値をオブジェクトまたは配列に限定するには、代わりに `yyjson::object` または `yyjson::array` として宣言してください。指定した種類と異なる JSON の値を読み込むと、`read<Plugin>` は `yyjson::bad_cast` を送出します。

このフィールドが保持するのは `settings` の中身だけです。`name` や `settings` と同じ階層にある未知のキーも残すには、[`extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) を使うか、[ドキュメント全体を編集](dom.md)してください。
