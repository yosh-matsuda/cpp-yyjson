# 検証とエラー処理 { #validation-and-errors }

入力のパースに失敗したら、JSON の構文を確認してください。構文が正しくても C++ の型に変換できない場合は、[JSON Pointer と入力内の位置](#locate-a-bad-value)から問題のある値を特定できます。C++ 側で値を変更した後も制約を満たしているかどうかは、[書き出す前に検証します](#validate-before-writing)。

## 診断メッセージ別の確認事項 { #look-up-a-diagnostic }

| 診断メッセージの抜粋 | 確認事項 |
| --- | --- |
| `unexpected end of data` | `read_error`：[閉じ波かっこ `}` の欠落や入力の途切れがないか確認します](#distinguish-syntax-errors-from-type-errors)。 |
| `expected an integer, got a string` | `bad_cast`：[該当するフィールドを特定し](#locate-a-bad-value)、`"443"` の代わりに `443` を使います。 |
| `the required key "host" is missing` | `bad_cast`：[キーを指定する](#require-one-field)か、省略可能なキーなら[デフォルト値を宣言します](field-names-and-defaults.md#supply-a-default-for-a-missing-key)。 |
| `the object has a duplicate key` | `bad_cast`：[同じキーは 1 回だけ送ります](#reject-missing-or-duplicate-keys)。 |
| `a key that is not allowed` | `bad_cast`：[キーのつづりを確認するか、余分なキーを取り込みます](unknown-keys-and-values.md#ignore-keep-or-reject-extra-keys)。 |
| `shorter than the minimum length` | `bad_cast`：[文字列の長さを確認します](#limit-string-lengths-and-numeric-ranges)。 |
| `greater than the maximum` | `bad_cast`：[数値の範囲を確認する](#limit-string-lengths-and-numeric-ranges)か、[書き出し前に検証します](#validate-before-writing)。 |
| `nan or inf number is not allowed` | `write_error`：[有限でない数値の書き出し方を選びます](files-and-formats.md#read-and-write-nan-and-infinity)。 |

この表は 2.6 の診断メッセージからの抜粋です。文言はリリースごとに変わることがあるので、プログラムで判定する際はメッセージを解析せず、`read_error::code()`、`bad_cast::kind()`、`write_error::code()` のいずれかを使ってください。

コンパイラが `cannot_be_read` または `cannot_be_written` を報告した場合は、JSON を変更する前に [C++ の型を確認してください](#check-a-type-at-compile-time)。

## キーの欠落や重複を拒否する { #reject-missing-or-duplicate-keys }

デフォルトでは、キーの欠落や重複があっても構造体に読み込める場合があります。`reject_missing_keys` と `reject_duplicates` を一緒に渡すか、必要なチェックだけを指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port = 80;
};

int main()
{
    const char* inputs[] = {
        "{}",
        R"({"port":80,"port":443})",
        R"({"port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(
                input, yyjson::reject_missing_keys, yyjson::reject_duplicates);
            std::cout << server.port << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
the required key "port" is missing
the object has a duplicate key
443
```

初期化子 `= 80` は[デフォルト値の宣言](field-names-and-defaults.md#supply-a-default-for-a-missing-key)にはなりません。`yyjson::strict` はこの両方のチェックを行い、さらに、通常なら optional フィールドの省略とみなす `null` も拒否します。[未知のキーを拒否する](unknown-keys-and-values.md#reject-unknown-keys)には、別途 `yyjson::reject_unknown_keys` を追加します。

## 1 つのフィールドを必須にする { #require-one-field }

`host` に `yyjson::required` を付けると、呼び出し側がポリシーを渡さなくても、`read<Server>` では常にこのフィールドが必須になります。ポートは引き続き省略できます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port = 80;
};

template <>
inline constexpr auto yyjson::annotations<Server> =
    yyjson::annotate(yyjson::field("host", yyjson::required));

int main()
{
    const char* inputs[] = {"{}", R"({"host":"localhost"})"};
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << yyjson::write(server) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
the required key "host" is missing
{"host":"localhost","port":80}
```

`required` がチェックするのはキーの有無です。値が空文字列でも、キーは存在します。`""` も拒否するには、同じフィールドに `yyjson::min_length(1)` を追加します。

## 文字列の長さと数値の範囲を制限する { #limit-string-lengths-and-numeric-ranges }

文字列の長さには `min_length` と `max_length` を使い、境界値を含む数値の範囲には `minimum` と `maximum` を使います。`keyword()` で、どのルールが値を拒否したかを特定できます。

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
    yyjson::field("host", yyjson::min_length(1), yyjson::max_length(32)),
    yyjson::field("port", yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    const char* inputs[] = {
        R"({"host":"","port":443})",
        R"({"host":"localhost","port":65536})",
        R"({"host":"localhost","port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << server.host << ':' << server.port << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << " (" << e.keyword()
                      << "): " << e.message() << '\n';
        }
    }
}
```

```text
/host (minLength): the string is shorter than the minimum length 1
/port (maximum): the number is greater than the maximum 65535
localhost:443
```

読み込みに失敗するたびに報告されるのは、エラーの一覧ではなく 1 件のエラーです。制約のチェック対象は、入力にある値です。フィールドの欠落も拒否するには、[キーを必須にします](#require-one-field)。

## 書き出し前に検証する { #validate-before-writing }

読み込みに成功した後でも、プログラムでフィールドを変更できます。通常の `write` はフィールドの制約を再チェックしません。出力せずに C++ オブジェクトを検証するには `validate` を使い、検証とシリアライズを 1 回の呼び出しで行うには `write` に `with_validation` を指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port;
};

template <>
inline constexpr auto yyjson::annotations<Server> =
    yyjson::annotate(yyjson::field("port", yyjson::maximum(65535)));

int main()
{
    Server server{65536};
    try
    {
        yyjson::validate(server);
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
    }

    server.port = 443;
    std::cout << yyjson::write(server, yyjson::with_validation) << '\n';
}
```

```text
/port: the number is greater than the maximum 65535
{"port":443}
```

`validate` はオブジェクトの JSON 表現を検証します。パスは報告できますが、入力テキスト内の位置情報はありません。[デフォルトのフラグで無限大を書き出す場合](files-and-formats.md#read-and-write-nan-and-infinity)など、JSON で表現できない値を書き出すと、検証しても `yyjson::write_error` が送出されることがあります。

## 構文エラーと型エラーを区別する { #distinguish-syntax-errors-from-type-errors }

入力の構文が正しくない場合は `yyjson::read_error` を、指定した型に JSON を変換できない場合は `yyjson::bad_cast` を捕捉します。最初の入力には閉じ波かっこがありません。2 番目の入力では数値が引用符で囲まれています。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Server
{
    int port;
};

int main()
{
    const char* inputs[] = {
        R"({"port":443)",
        R"({"port":"443"})",
        R"({"port":443})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto server = yyjson::read<Server>(input);
            std::cout << server.port << '\n';
        }
        catch (const yyjson::read_error& e)
        {
            std::cout << "read_error: " << e.what() << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << "bad_cast: " << e.message() << '\n';
        }
    }
}
```

```text
read_error: Read JSON error: unexpected end of data at line 1, column 12, pos 11
bad_cast: expected an integer, got a string
443
```

最初の入力に不足している `}` を追加し、2 番目の入力から `443` を囲む引用符を取り除きます。これでどちらも 3 番目の入力 `{"port":443}` と同じになり、`443` が出力されます。

`read_error` はメモリ割り当ての失敗を報告することもあります。入力に原因があると判断する前に、`e.code() == yyjson::ReadErrorCode::MemoryAllocation` を確認してください。`bad_cast` の場合は、`e.kind() == yyjson::error_kind::type` なら型の不一致です。

## 問題のある値の位置を特定する { #locate-a-bad-value }

入れ子になった構造の中で値の位置を特定するには、`path()` を使います。テキストから読み込んだ場合は、`position()` で元の入力内の位置も分かることがあります。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Server
{
    int port;
};

int main()
{
    const auto input = R"([
  {"port":80},
  {"port":"443"}
])";
    try
    {
        auto servers = yyjson::read<std::vector<Server>>(input);
        std::cout << servers.size() << " servers\n";
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.path() << ": " << e.message() << '\n';
        if (auto p = e.position())
            std::cout << "line " << p->line << ", column " << p->column
                      << ", byte " << p->pos << '\n';
    }
}
```

```text
/1/port: expected an integer, got a string
line 3, column 11, byte 27
```

JSON Pointer `/1/port` は、配列の 2 番目の要素にある `port` を指します。この位置にある `443` の引用符を取り除くと、プログラムは `2 servers` を出力します。行番号と列番号は 1 から、バイトオフセットは 0 から始まります。ルートのパスは空です。[DOM からのキャスト](mixed.md)には入力テキスト内の位置情報がありません。

## コンパイル時に型をチェックする { #check-a-type-at-compile-time }

コンパイラの診断メッセージに `cannot_be_read` または `cannot_be_written` が含まれている場合は、`yyjson::diagnostic::field` の中からフィールド名を探してください。`readable<T>` と `writable<T>` を使って、読み込みと書き出しを別々にチェックします。

```cpp
#include "cpp_yyjson.hpp"
#include <chrono>
#include <iostream>

struct Event
{
    std::chrono::seconds duration;
};

static_assert(yyjson::readable<Event>);
static_assert(!yyjson::writable<Event>);

int main()
{
    auto event = yyjson::read<Event>(R"({"duration":30})");
    std::cout << event.duration.count() << " seconds\n";
}
```

```text
30 seconds
```

2.7 では、`std::chrono::seconds` に整数を読み込めますが、この型の書き出し機能は組み込まれていません。`main` に `std::cout << yyjson::write(event);` を追加すると、GCC は `cannot_be_written` を報告し、`diagnostic::field` に `duration` を表示します。具体的なメッセージはコンパイラによって異なります。

読み込みと書き出しの両方に対応する型を試すには、フィールドを `int duration;` に変更し、2 番目の `static_assert` から `!` を削除し、`event.duration.count()` の代わりに `event.duration` を出力します。時間の長さを表す型をそのまま使うには、[caster を作成します](caster.md)。コンセプトがチェックするのは、個々の入力ではなく C++ の型です。
