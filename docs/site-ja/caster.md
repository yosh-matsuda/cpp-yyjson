# 初めての caster { #write-your-first-caster }

サーバではログ出力の有無を真偽値で制御しますが、設定ファイルでは文字列の `"on"` と `"off"` を使います。この 2 つの表現を相互に変換する方法を cpp-yyjson に伝えるのが **caster** です。

キーの名前だけが違う場合は、[アノテーションでフィールド名を変更してください](annotations.md)。ここでは値自体が変わるので、この設定専用の型 `Logging` を定義します。ほかの真偽値のフィールドには、引き続き JSON の `true` と `false` を使います。

## JSON 文字列と C++ の値の相互変換 { #translate-a-json-string-to-a-c-value-and-back }

[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)で、次のコードを `main.cpp` として使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <string_view>

struct Logging
{
    bool enabled;
};

template <>
struct yyjson::caster<Logging>
{
    static Logging from_json(std::string_view text)
    {
        if (text == "on") return {true};
        if (text == "off") return {false};
        throw yyjson::bad_cast("Expected 'on' or 'off'");
    }

    static std::string to_json(const Logging& logging)
    {
        return logging.enabled ? "on" : "off";
    }
};

struct Server
{
    Logging logging;
};

int main()
{
    auto server = yyjson::read<Server>(R"({"logging":"off"})");
    std::cout << std::boolalpha << server.logging.enabled << '\n';
    server.logging.enabled = true;
    std::cout << yyjson::write(server) << '\n';
}
```

```text
false
{"logging":"on"}
```

## JSON の構文処理と caster の役割 { #who-handles-the-json-syntax }

cpp-yyjson は文字列を解析してから `from_json` を呼び出します。関数が受け取るのは、引用符を除いた `off` です。`std::string_view` が有効なのは、この呼び出しの間だけです。認識できない文字列を渡すと `yyjson::bad_cast` が発生します。

`to_json` が返すのは通常の C++ の文字列です。引用符の追加と文字列のエスケープはライブラリが行います。`read<Server>` でも [DOM](dom.md) の値に対する `cast<Server>()` でも、同じ caster を使えます。

この形式の caster を [translator](rules-casters.md#translator) と呼びます。1 つのフィールドだけ別の表現にしたい場合は、[そのフィールドにだけ caster を指定する](cpp-type-conversions.md#customize-just-one-field)こともできます。コピーもムーブもできないフィールドには、[その場で直接読み込んでください](rules-casters.md#reading-into-an-existing-field)。

配列とオブジェクトの両方を受け付けるには、[`json_view` で入力の種類を調べます](custom-conversions.md#read-a-host-list-in-two-formats)。配列の要素の合計だけが必要なら、[`array_sink` を使います](custom-conversions.md#total-an-array-without-keeping-its-elements)。値に応じて出力するキーを変えるには、[emitter でメンバを書き出します](custom-conversions.md#write-only-the-failed-checks)。
