# 未知のキーと値 { #unknown-keys-and-values }

新しいキーは、追加されても問題のない項目かもしれませんし、保持すべき設定や入力ミスかもしれません。構造体に読み込む際に捨てたキーは、その構造体を書き出しても復元できないため、ドキュメントを読み込む前に扱いを決めてください。

## 余分なキーの扱い：無視、保持、拒否 { #ignore-keep-or-reject-extra-keys }

必要なのは `owner.login` ですが、サーバが `owner.id` も送ってくるとします。`id` はどう扱えばよいでしょうか。

```json
{"owner":{"login":"ada","id":42}}
```

| 目的 | `id` の扱い |
| --- | --- |
| [`login` だけを読み込む](#read-selected-fields) | 無視し、出力にも含めません |
| [余分なキーを保持する](#keep-unknown-keys) | マップに格納し、書き出すときに `owner` の下に戻します |
| [余分なキーを拒否する](#reject-unknown-keys) | `/owner/id` で `bad_cast` が送出されます |

**すべてのキーが可変**なら、[マップに読み込みます](#read-arbitrary-keys-into-a-map)。**同じキーに異なる種類の値が入る**なら、[そのフィールドを JSON のまま保持します](#keep-a-field-as-json)。構造体を定義せずにドキュメントを編集するには、[DOM を使います](dom.md)。

## 必要なフィールドだけを読み込む { #read-selected-fields }

必要な値にたどり着くまでのパスに含まれるフィールドだけを宣言します。デフォルトでは、`read` はこれらの構造体のどの階層でも未知のキーを無視します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Owner
{
    std::string login;
};

struct Repo
{
    Owner owner;
};

int main()
{
    auto repo = yyjson::read<Repo>(
        R"({"owner":{"login":"ada","id":42}})");
    std::cout << repo.owner.login << '\n';
    std::cout << yyjson::write(repo) << '\n';
}
```

```text
ada
{"owner":{"login":"ada"}}
```

`write` が参照するのは C++ オブジェクトだけです。`id` をサーバに送り返す必要がある場合は、[読み込み時に保持してください](#keep-unknown-keys)。このキーがあること自体がエラーなら、[拒否してください](#reject-unknown-keys)。

## 未知のキーを保持する { #keep-unknown-keys }

**余分なキーが現れる階層の**構造体にマップを追加します。この例では `id` は `owner` の中にあるので、マップが必要なのは `Repo` ではなく `Owner` です。任意の JSON 値を受け付けるには、マップの値の型に `yyjson::value` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

struct Owner
{
    std::string login;
    std::map<std::string, yyjson::value> extra;
};

template <>
inline constexpr auto yyjson::annotations<Owner> =
    yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));

struct Repo
{
    Owner owner;
};

int main()
{
    auto repo = yyjson::read<Repo>(
        R"({"owner":{"login":"ada","id":42}})");
    std::cout << repo.owner.extra.at("id").write() << '\n';
    repo.owner.login = "ada-l";
    std::cout << yyjson::write(repo) << '\n';
}
```

```text
42
{"owner":{"login":"ada-l","id":42}}
```

マップの各要素は、新しいキー `"extra"` の下ではなく、`login` と同じ階層に出力されます。書き出し時には、宣言したフィールドの後に、マップ内の順序で余分なキーが並びます。名前が重複すると `write` が `std::invalid_argument` を送出するため、`"login"` を自分でマップに挿入しないでください。

余分なキーを書き戻す必要がなければ、[無視するか、入力を拒否する](#ignore-keep-or-reject-extra-keys)こともできます。固定のフィールドがない場合は、[オブジェクト全体をマップに読み込みます](#read-arbitrary-keys-into-a-map)。

## 指定した接頭辞で始まるキーを許可する { #accept-keys-with-a-prefix }

API で `x-region` などの拡張用キーを許可し、誤って `region` と書いたキーは拒否したいとします。余分なキーをすべて受け取る `extra_keys` のマップでは、どちらも許可してしまいます。そこで、`pattern_properties` でパターンに一致するキーだけをマップに振り分け、それ以外の余分なキーはすべて `reject_unknown_keys` で拒否します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <regex>
#include <string>
#include <string_view>

template <>
struct yyjson::pattern_matcher<>
{
    std::regex expression;

    explicit pattern_matcher(std::string_view pattern)
        : expression(pattern.begin(), pattern.end()) {}

    bool operator()(std::string_view key) const
    {
        return std::regex_search(key.begin(), key.end(), expression);
    }
};

struct Service
{
    std::string name;
    std::map<std::string, std::string> extensions;
};

template <>
inline constexpr auto yyjson::annotations<Service> = yyjson::annotate(
    yyjson::field("extensions", yyjson::pattern_properties("^x-")));

int main()
{
    const char* inputs[] = {
        R"({"name":"api","x-region":"east"})",
        R"({"name":"api","region":"east"})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto service = yyjson::read<Service>(
                input, yyjson::reject_unknown_keys);
            std::cout << service.extensions.at("x-region") << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
east
/region: the object has a key that is not allowed
```

`regex_search` は文字列内のどこでも一致するため、`^` で接頭辞の位置を先頭に限定します。アノテーションを使う前に、共通のヘッダに[マッチャ](rules-formats.md#pattern-matcher)を定義してください。キーを別々のフィールドに振り分けず、**マップ内のすべてのキー**に制約を設けるには、[`property_names`](rules-constraints.md#uniqueness-positions-match-counts-and-key-names) を使います。複数のパターンに一致する場合、値を格納するフィールドは 1 つだけですが、[一致するすべてのパターンで値を検証します](validation.md#overlapping-patterns)。

## 未知のキーを拒否する { #reject-unknown-keys }

`Repo` だけでなく、その中の `Owner` もチェックするには、`read<Repo>` に `yyjson::reject_unknown_keys` を渡します。`yyjson::strict` だけでは未知のキーも受け付けます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Owner
{
    std::string login;
};

struct Repo
{
    Owner owner;
};

int main()
{
    const auto input = R"({"owner":{"login":"ada","id":42}})";
    try
    {
        auto repo = yyjson::read<Repo>(input, yyjson::reject_unknown_keys);
        std::cout << repo.owner.login << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
    }
}
```

```text
/owner/id: the object has a key that is not allowed
```

このポリシーを指定しても、[`extra_keys` のマップ](#keep-unknown-keys)で扱うキーは受け付けます。キーの欠落や重複も拒否するには、[このポリシーと `strict` を併用します](direct-read-write.md#reject-unexpected-input)。

## 任意のキーをマップに読み込む { #read-arbitrary-keys-into-a-map }

キーがすべてユーザ名で、値がすべてスコアなら、オブジェクト全体がマップです。`extra_keys` アノテーションは不要です。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <map>
#include <string>

int main()
{
    using Scores = std::map<std::string, int>;
    auto scores = yyjson::read<Scores>(R"({"ada":42,"lin":31})");
    for (const auto& [name, score] : scores)
        std::cout << name << ": " << score << '\n';
}
```

```text
ada: 42
lin: 31
```

ユーザ名は任意ですが、各スコアは `int` に変換できなければなりません。値の構造も変わる場合は `std::map<std::string, yyjson::value>` を使います。一部のキーに専用の C++ フィールドがある場合は、[残りのキーだけをマップに格納します](#keep-unknown-keys)。

## フィールドを JSON のまま保持する { #keep-a-field-as-json }

キーは `params` と分かっていますが、受け取る値はメソッドによって配列だったりオブジェクトだったりします。メソッド名を文字列として読み込みつつ、どちらの構造もそのまま保持するには、`yyjson::value` 型のフィールドを使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Request
{
    std::string method;
    yyjson::value params;
};

int main()
{
    const char* inputs[] = {
        R"({"method":"add","params":[1,2]})",
        R"({"method":"lookup","params":{"id":42}})"
    };
    for (auto input : inputs)
    {
        auto request = yyjson::read<Request>(input);
        std::cout << request.method << ": "
                  << request.params.write() << '\n';
    }
}
```

```text
add: [1,2]
lookup: {"id":42}
```

`params` は[自身の JSON 値を所有します](mixed.md#what-does-the-field-keep)。`method` や `params` と同じ階層にある[余分なキーを取り込む](#keep-unknown-keys)ことはありません。メソッドを特定できたら、[その引数だけを変換できます](#convert-an-array-to-a-vector)。

## 配列をベクタに変換する { #convert-an-array-to-a-vector }

想定する構造が分かったら、フィールドの `cast<T>()` を呼び出します。次の例のベクタは、元の配列とは独立した C++ の値です。ベクタに要素を追加しても JSON 配列は変わりません。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Request
{
    std::string method;
    yyjson::value params;
};

int main()
{
    auto request = yyjson::read<Request>(
        R"({"method":"add","params":[1,2]})");
    auto numbers = request.params.cast<std::vector<int>>();
    numbers.push_back(3);
    std::cout << yyjson::write(numbers) << '\n';
    std::cout << yyjson::write(request) << '\n';
}
```

```text
[1,2,3]
{"method":"add","params":[1,2]}
```

`params` が配列でない場合や、`int` に変換できない要素がある場合は、キャスト時に `yyjson::bad_cast` が送出されます。[JSON フィールド](#keep-a-field-as-json)自体を編集したい場合は、`request.params.as_array()` で、変更可能な配列への参照を格納する optional を取得できます。配列の `emplace_back` を呼び出す前に、optional に値があることを確認してください。
