# アノテーションによるフィールドの対応付けと検証 { #map-and-validate-fields-with-annotations }

設定ファイルのキーは `hostName`、対応する C++ のメンバ名は `host` です。ポートは必須で、1～65535 の範囲外の値は受け付けません。キーの対応とポートの制約を `yyjson::annotations<Server>` にまとめて指定します。

## 正しい設定と誤った設定を読み込む { #read-a-valid-configuration-and-an-invalid-one }

[クイックスタートのプロジェクト](quick-start.md#2-build-and-run)で、次のコードを `main.cpp` として使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::field("host", yyjson::rename("hostName")),
    yyjson::field("port", yyjson::required,
                  yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    auto server = yyjson::read<Server>(
        R"({"hostName":"localhost","port":443})");
    std::cout << server.host << '\n';
    std::cout << yyjson::write(server) << '\n';

    try
    {
        auto other = yyjson::read<Server>(
            R"({"hostName":"localhost","port":0})");
        std::cout << other.port << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        if (!e.path().empty()) std::cout << e.path() << ": ";
        std::cout << e.message() << '\n';
    }
}
```

```text
localhost
{"hostName":"localhost","port":443}
/port: the number is less than the minimum 1
```

`field` には C++ のメンバ名を渡します。`rename` は、読み書きの両方で使う JSON のキーを指定します。2 回目の読み込みは、`0` が許容される最小値より小さいため失敗します。どの値が原因かは JSON Pointer `/port` で分かります。

最初の入力で `"hostName"` を `"host"` に変えて実行します。未知のキーは無視されるため、`server.host` は空のままです。

次に、`try` ブロック内の `other` の宣言を次のコードに置き換えます。[`yyjson::reject_unknown_keys`](unknown-keys-and-values.md#reject-unknown-keys) を指定して同じ入力を読み込むと、既存の `catch` ブロックが `/host` のエラーを表示します。

```cpp
auto other = yyjson::read<Server>(
    R"({"host":"localhost","port":443})", yyjson::reject_unknown_keys);
```

もう一度ビルドして実行します。出力の最後の行は次のとおりです。

```text
/host: the object has a key that is not allowed
```

## ポートを省略してみる { #try-leaving-out-the-port }

いったん元のプログラムに戻します。2 番目の入力だけを `{"hostName":"localhost"}` に置き換えます。出力の最後の行が次のように変わります。

```text
the required key "port" is missing
```

キーがない場合、エラーの位置はそのキーを持つはずのオブジェクトです。この例ではルートオブジェクトなので、JSON Pointer は空です。ポートの省略を拒否するのは `required` です。範囲の制約だけではキーは必須になりません。[別のフィールドの値に応じて必須にする](validation-recipes.md#require-a-field-when-another-field-is-true)こともできます。

制約は読み込み時に適用されます。プログラム内で `server.port` を変更した場合は、`yyjson::write(server, yyjson::with_validation)` で[書き出す前に値を検証してください](validation-and-errors.md#validate-before-writing)。

このルールは [JSON Schema として出力](schema-export.md)することもできます。JSON と C++ で値の表現が異なる場合は、[caster](caster.md) で相互に変換できます。例えば、ログ出力を有効にする設定を JSON では `"on"`、C++ では `true` で表す場合です。[入力値と変換後の値のどちらを検証するか](validation-recipes.md#check-the-input-array-and-the-converted-value)を選べます。
