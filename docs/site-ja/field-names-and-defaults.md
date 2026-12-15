# フィールド名、デフォルト値、null { #field-names-defaults-and-null }

JSON のキーを変更したりメンバを省略したりするには、フィールドにアノテーションを付けます。キーがない場合と値が `null` の場合を区別する必要があれば、[まずフィールドの型を選んでください](#compare-missing-keys-and-null)。

## JSON のキー名を変更する { #rename-a-json-key }

JSON のキー `@id` は、C++ の識別子には使えません。読み込みと書き出しの両方でこのキーを `id` に対応付けるには、構造体の定義後、最初の変換の前に `yyjson::annotations<Profile>` を定義します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Profile
{
    int id;
};

template <>
inline constexpr auto yyjson::annotations<Profile> =
    yyjson::annotate(yyjson::field("id", yyjson::rename("@id")));

int main()
{
    auto profile = yyjson::read<Profile>(R"({"@id":42})");
    std::cout << profile.id << '\n';
    std::cout << yyjson::write(profile) << '\n';
}
```

```text
42
{"@id":42}
```

`field` には C++ のメンバ名を渡します。`rename` は JSON のキーを置き換えるもので、読み込み時に受け付ける別名を追加するものではありません。

## snake_case と camelCase を対応付ける { #map-snake_case-to-camelcase }

全体に適用できる命名ポリシーはありません。名前が異なるフィールドだけを変更します。この例では `id` にアノテーションは不要です。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Profile
{
    int id;
    std::string first_name;
    std::string last_name;
};

template <>
inline constexpr auto yyjson::annotations<Profile> = yyjson::annotate(
    yyjson::field("first_name", yyjson::rename("firstName")),
    yyjson::field("last_name", yyjson::rename("lastName")));

int main()
{
    Profile profile{42, "Ada", "Lovelace"};
    std::cout << yyjson::write(profile) << '\n';
}
```

```json
{"id":42,"firstName":"Ada","lastName":"Lovelace"}
```

JSON のキーはそれぞれ一意でなければなりません。2 つのフィールドに同じキーが割り当てられると、変換処理のコンパイルに失敗します。

## メンバを変換対象から外す { #skip-a-member }

ローカルな状態を入力から読み込まず、出力にも含めないようにするには、`yyjson::skip` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Profile
{
    int id;
    bool cached = false;
};

template <>
inline constexpr auto yyjson::annotations<Profile> =
    yyjson::annotate(yyjson::field("cached", yyjson::skip));

int main()
{
    auto profile = yyjson::read<Profile>(R"({"id":42,"cached":true})");
    std::cout << std::boolalpha << profile.cached << '\n';
    std::cout << yyjson::write(profile) << '\n';
}
```

```text
false
{"id":42}
```

読み込み時には `cached` を未知のキーとして扱います。デフォルトではこのキーは無視され、フィールドには初期化子で指定した値が残ります。[`reject_unknown_keys`](direct-read-write.md#reject-unexpected-input) を指定してこの入力を読み込むと、`yyjson::bad_cast` が送出されます。

## キーがない場合と null の違い { #compare-missing-keys-and-null }

`limit` というフィールドを 1 つだけ持つ構造体 `Settings` に、`{}` または `{"limit":null}` を読み込みます。表の各セルは、読み込みポリシーを指定しない場合の **C++ での状態 → 出力値** を示します。「省略」は、`write` が `{}` を出力することを意味します。`bad_cast` は読み込みの失敗を示します。

| フィールド | キーなし | 明示的な `null` |
| --- | --- | --- |
| 初期化子のみ | `3` → `3` | `bad_cast` |
| [`default_` あり](#supply-a-default-for-a-missing-key) | `3` → 省略 | `bad_cast` |
| [`optional`](#omit-an-empty-optional-field) | 空 → 省略 | 空 → 省略 |
| [`nullable` を格納する `optional`](#preserve-an-explicit-null) | 空 → 省略 | 内側が空 → `null` |

表の上 2 行は、どちらも初期値が `3` の整数型です。`strict` を指定すると、初期化子だけではキーを省略できませんが、`default_` を付ければ省略できます。下 2 行は初期化子のない optional 型です。どちらも `strict` を指定してもキーを省略できます。ゼロは値として扱うので、4 通りとも `{"limit":0}` はそのまま残ります。

## キーがないときのデフォルト値を指定する { #supply-a-default-for-a-missing-key }

通常の読み込みでキーが見つからない場合は、`int limit = 3` などの初期化子で指定した値を使います。[厳密な読み込み](direct-read-write.md#reject-unexpected-input)でもキーの省略を許可するには、`yyjson::default_` を追加します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Settings
{
    int limit = 3;
};

template <>
inline constexpr auto yyjson::annotations<Settings> =
    yyjson::annotate(yyjson::field("limit", yyjson::default_));

int main()
{
    auto settings = yyjson::read<Settings>("{}", yyjson::strict);
    std::cout << settings.limit << '\n';
    std::cout << yyjson::write(settings) << '\n';
    std::cout << yyjson::write(settings, yyjson::emit_defaults) << '\n';
}
```

```text
3
{}
{"limit":3}
```

`write` は、入力で `3` を明示的に指定した場合でも、値が宣言したデフォルト値と等しいフィールドを省略します。出力に含めるには `emit_defaults` を使います。デフォルト値を指定しても、`null` は有効な整数にはなりません。`strict` を指定しない場合でもキーの省略を拒否するには、[フィールドを必須にします](validation-and-errors.md#require-one-field)。

## JSON 入力に別のデフォルト値を使う { #use-a-different-default-for-json-input }

ローカルのジョブはリトライなしで開始しますが、旧形式の設定ファイルでは、キーがない場合のリトライ回数は 3 回です。`default_from` を使うと、C++ での `Job{}` の意味を変えずに、従来のファイル形式を維持できます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Job
{
    int retries = 0;
};

int file_default() { return 3; }

template <>
inline constexpr auto yyjson::annotations<Job> =
    yyjson::annotate(yyjson::field("retries", yyjson::default_from<file_default>));

int main()
{
    auto loaded = yyjson::read<Job>("{}", yyjson::strict);
    std::cout << loaded.retries << '\n';
    std::cout << yyjson::write(loaded) << '\n';
    std::cout << yyjson::write(Job{}) << '\n';
}
```

```text
3
{}
{"retries":0}
```

書き出し時には `3` を省略しますが、ファイルのデフォルト値を上書きするには `0` を出力する必要があります。ライブラリが比較用に戻り値をキャッシュすることがあるため、常に同じ値を返す関数を使ってください。2 つのデフォルト値を一致させたい場合は、[`default_`](#supply-a-default-for-a-missing-key) を優先してください。

## 空の optional フィールドを省略する { #omit-an-empty-optional-field }

キーの省略と `null` の両方を「上限なし」として扱うには、初期化子を付けずに `std::optional<int>` を使います。`yyjson::strict` を指定してもキーは省略できますが、`null` は拒否されます。`null` をキーの省略と区別して保持するには、[`nullable` を格納する optional を使います](#preserve-an-explicit-null)。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>

struct Settings
{
    std::optional<int> limit;
};

int main()
{
    auto settings = yyjson::read<Settings>(R"({"limit":null})");
    std::cout << yyjson::write(settings) << '\n';
    settings.limit = 0;
    std::cout << yyjson::write(settings) << '\n';
}
```

```text
{}
{"limit":0}
```

空の optional がオブジェクトのフィールドなら、そのフィールドは省略されます。配列の要素なら、その位置に `null` が残ります。

## 明示的な null を保持する { #preserve-an-explicit-null }

呼び出し側で上限の指定を省略したり、上限を明示的に解除したり、数値を設定したりできるようにするには、`std::optional<yyjson::nullable<int>>` を使います。外側の optional はキーがあったかどうかを記録します。内側の `nullable` は値が数値だったかどうかを記録します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>

struct Settings
{
    std::optional<yyjson::nullable<int>> limit;
};

int main()
{
    const char* inputs[] = {"{}", R"({"limit":null})", R"({"limit":0})"};
    for (auto input : inputs)
    {
        auto settings = yyjson::read<Settings>(input);
        if (!settings.limit)
            std::cout << "missing";
        else if (!settings.limit->has_value())
            std::cout << "null";
        else
            std::cout << settings.limit->value();
        std::cout << " -> " << yyjson::write(settings) << '\n';
    }
}
```

```text
missing -> {}
null -> {"limit":null}
0 -> {"limit":0}
```

この [3 つの状態](#compare-missing-keys-and-null)は `read<Settings>` で読み込んだ場合のものです。[`merge_into`](direct-read-write.md#replace-or-patch) では、キーがなければ現在の値を保持し、`null` ならこのフィールドを空の optional に戻します。
