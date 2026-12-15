# ファイルと入出力形式 { #files-and-formats }

設定ファイルが 1 つなら、文字列として読み込みます。1 行に 1 レコードずつ記録したログは、ファイル全体を読み込まずに [JSON Lines として処理します](#read-json-lines)。[クイックスタートのビルド手順](quick-start.md#2-build-and-run)では同梱のバックエンドを使いますが、外部の yyjson を使う場合は、バージョンによって[利用できるフラグが異なります](api-options.md#flags-and-read-policies)。

## JSON ファイルを構造体に読み込む { #read-a-json-file-into-a-struct }

`yyjson::read<T>` に渡すのは、ファイル名ではなく JSON テキストです。この例では、**読み込み中に内容が変わらない通常ファイル**を読み込みます。プログラムを実行するディレクトリに `server.json` を保存します。

```json
{"host":"localhost","port":8080}
```

```cpp
#include "cpp_yyjson.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

struct Server
{
    std::string host;
    int port;
};

int main()
{
    const auto path = "server.json";
    std::ifstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path, std::ios::binary);
    const auto size = std::filesystem::file_size(path);
    if (!std::in_range<std::streamsize>(size) || size > std::string{}.max_size())
        throw std::length_error("server.json is too large to read at once");
    std::string text(static_cast<std::size_t>(size), '\0');
    file.read(text.data(), static_cast<std::streamsize>(text.size()));

    auto server = yyjson::read<Server>(text);
    std::cout << server.host << ':' << server.port << '\n';
}
```

```text
localhost:8080
```

サイズのチェックで、ファイル長の型変換による桁あふれを防ぎます。`failbit` に対する例外を有効にしておくと、指定したバイト数を読み込めなかった場合は、読みかけのバッファをパーサに渡さずに `std::ios_base::failure` を送出します。JSON の構文に誤りがある場合や値の型が異なる場合は、[入力エラーの処理](validation-and-errors.md#distinguish-syntax-errors-from-type-errors)を参照してください。

## JSON をファイルに書き出す { #write-json-to-a-file }

変換エラーで既存のファイルが空にならないよう、ファイルを開く**前に**値をシリアライズします。この例では、作業ディレクトリに `server-out.json` を作成するか、すでにあれば上書きします。

```cpp
#include "cpp_yyjson.hpp"
#include <fstream>
#include <string>

struct Server
{
    std::string host;
    int port;
};

int main()
{
    const Server server{"localhost", 443};
    auto text = yyjson::write(
        server, yyjson::WriteFlag::NewlineAtEnd);
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open("server-out.json", std::ios::binary);
    file << text;
    file.close();
}
```

`server-out.json` の内容は、末尾の改行を含めて次の 1 行です。

```json
{"host":"localhost","port":443}
```

出力バッファは `text` が所有します。ストリームを明示的に閉じると、最後の数バイトをフラッシュする際のエラーをプログラムで検出できます。それでも、書き出しに失敗すると、途中までしか書き込まれていないファイルが残ることがあります。

## JSON を整形する { #pretty-print-json }

構造体を定義せずに既存の JSON 文字列にインデントを付けるには、文字列を [DOM](dom.md) に読み込み、`PrettyTwoSpaces` を指定してドキュメントを書き出します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({"host":"localhost","port":8080})";
    auto doc = yyjson::read(input);
    auto flag = yyjson::WriteFlag::PrettyTwoSpaces;
    std::cout << doc.write(flag) << '\n';
}
```

```json
{
  "host": "localhost",
  "port": 8080
}
```

スペース 4 つでインデントするには `WriteFlag::Pretty` を使います。すでに C++ オブジェクトがある場合は、事前にパースせずに[直接整形して書き出せます](direct-read-write.md#write-formatted-json)。

## ASCII だけで JSON を書き出す { #write-ascii-only-json }

受信側が ASCII のバイトしか受け付けないとします。`EscapeUnicode` を使えば、受信側でデコードした値を変えずに `café` などの名前を保持できます。この例では、C++ のソースコード自体も ASCII だけで書けるように、入力の段階で文字をエスケープしています。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    using yyjson::WriteFlag;
    auto doc = yyjson::read(R"({"path":"/caf\u00e9"})");
    std::cout << doc.write() << '\n';
    std::cout << doc.write(WriteFlag::EscapeUnicode) << '\n';
    auto flags = WriteFlag::EscapeUnicode | WriteFlag::LowercaseHex
               | WriteFlag::EscapeSlashes;
    std::cout << doc.write(flags) << '\n';
}
```

```text
{"path":"/café"}
{"path":"/caf\u00E9"}
{"path":"\/caf\u00e9"}
```

3 つの出力は、[JSON として比較すると等しく](explore-and-edit-json.md#compare-two-json-values)、バイト列として比較すると異なります。最後の 2 つのフラグは、受信側がエスケープの表記を区別する場合にだけ使ってください。`LowercaseHex` には、同梱のバックエンドか外部の yyjson 0.13.0 以降が必要です。

## JSON Lines を読み込む { #read-json-lines }

JSON Lines では、1 行に 1 つの完全な JSON 値を記述します。標準入力からレコードを読み込む次のプログラムをビルドして実行します。

```cpp
#include "cpp_yyjson.hpp"
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>

struct Event
{
    int id;
    std::string type;
};

int main()
{
    Event event{};
    std::string line;
    std::size_t number = 0;
    while (std::getline(std::cin, line))
    {
        ++number;
        if (line.find_first_not_of(" \t\r") == std::string::npos)
            continue;
        try
        {
            yyjson::read_into(line, event);
        }
        catch (const std::runtime_error& e)
        {
            std::cerr << "Line " << number
                      << ": " << e.what() << '\n';
            return 1;
        }
        std::cout << event.id << ' ' << event.type << '\n';
    }
    if (std::cin.bad() || !std::cin.eof())
        throw std::runtime_error("Cannot read standard input");
}
```

次の 2 件のレコードを貼り付けます。

```text
{"id":1,"type":"start"}
{"id":2,"type":"stop"}
```

2 行目の末尾で Enter を押します。Linux と macOS では、次の行の先頭で Ctrl+D を押して入力を終了します。Windows のコンソールでは Ctrl+Z、Enter の順に押します。ファイルを標準入力にリダイレクトした場合は、ファイルの末尾でループが終了します。

出力は次のとおりです。

```text
1 start
2 stop
```

このループは、行末が CRLF の場合も含めて空行を読み飛ばしますが、エラーを報告する際の行数には空行も含めます。レコードの間に空行を挿入し、`2` を `"two"` に変更します。プログラムは `1 start` を出力し、続いて `Line 3:` と報告して停止します。診断メッセージ中の `line 1` は、読み込み処理に渡した 1 レコード内の行番号です。

[`read_into`](direct-read-write.md#replace-or-patch) はオブジェクトの記憶領域を再利用できますが、内容は読み込むたびに置き換えます。1 つのドキュメントが複数行にわたる場合は、[ファイル全体を読み込んでください](#read-a-json-file-into-a-struct)。

## コメント、末尾のカンマ、JSON5 を許可する { #accept-comments-trailing-commas-or-json5 }

入力に必要な拡張機能だけを有効にしてください。コメントと末尾のカンマを含む設定を読み込むには、2 つのフラグを組み合わせます。引用符のないキーやシングルクォートで囲んだ文字列など、JSON5 の構文を使う場合は `Json5` を指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    using yyjson::ReadFlag;
    auto a = yyjson::read(R"({
        // Local development
        "port": 8080,
    })", ReadFlag::AllowComments | ReadFlag::AllowTrailingCommas);
    auto b = yyjson::read("{host: 'localhost'}", ReadFlag::Json5);
    std::cout << a.write() << '\n' << b.write() << '\n';
}
```

```text
{"port":8080}
{"host":"localhost"}
```

フラグは `read` と `read<T>` のどちらにも指定でき、読み込み時にだけ適用されます。どちらの入力も、書き出すとコメントを含まない標準の JSON になります。

`b` の読み込みで、引用符のないキーとシングルクォートで囲んだ文字列だけを追加で許可するには、`ReadFlag::Json5` を `ReadFlag::AllowUnquotedKey | ReadFlag::AllowSingleQuotedStr` に置き換えます。この例は引き続き動作しますが、`{port:0x50}` の読み込みには失敗します。[入力構文の一覧表](api-options.md#choose-the-input-syntax)から、データの生成側が使う拡張機能だけを選んでください。

## 64 ビットに収まらない整数を保持する { #preserve-integers-larger-than-64-bits }

符号付きでも符号なしでも 64 ビットに収まらない整数は、`double` に変換すると一部の桁が失われることがあります。ID の各桁をそのまま保持するには `BignumAsRaw` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

int main()
{
    const auto input = R"({"id":123456789012345678901234567890})";
    auto doc = yyjson::read(input, yyjson::ReadFlag::BignumAsRaw);
    auto id = (*doc.as_object())["id"];
    if (auto digits = id.as_raw()) std::cout << *digits << '\n';
    std::cout << doc.write() << '\n';
}
```

```text
123456789012345678901234567890
{"id":123456789012345678901234567890}
```

ID は引用符で囲んだ文字列にはならず、JSON の数値のままです。`as_raw()` はドキュメント内のデータを参照するビューを返します。`BignumAsRaw` を指定しても、通常の 64 ビット整数は生のテキストとしては保持されません。すべての数値をテキストとして保持するには `ReadFlag::NumberAsRaw` を使います。構造体では、C++ の整数型や文字列型ではなく、[`yyjson::value` 型のフィールドに数値をそのまま格納してください](mixed.md)。

## NaN と無限大を読み書きする { #read-and-write-nan-and-infinity }

標準の JSON には `NaN` も無限大もありません。データの生成側がこれらの値を送る場合は、読み込み時に `AllowInfAndNan` を有効にします。別のアプリケーションに正しい JSON を送るには、これらの値を `null` として書き出します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

int main()
{
    auto values = yyjson::read<std::vector<double>>(
        "[1.5,NaN,Infinity,-Infinity]", yyjson::ReadFlag::AllowInfAndNan);
    auto text = yyjson::write(
        values, yyjson::WriteFlag::InfAndNanAsNull);
    std::cout << text << '\n';
}
```

```json
[1.5,null,null,null]
```

3 つの値が `null` になると、NaN と正負の無限大を区別できなくなります。`WriteFlag::AllowInfAndNan` は、受信側が標準外の JSON を受け付ける場合にだけ使ってください。どちらの書き出しフラグも指定せずにこれらの値を書き出すと、`yyjson::write_error` が送出されます。

この変換が必要な場合は、`AllowInfAndNan` と `NumberAsRaw` を併用しないでください。両方のフラグを指定して DOM に読み込むと、`NaN` は生のテキストとして保持されます。書き出し時に `InfAndNanAsNull` を指定しても、そのテキストがそのままコピーされるため、出力は `null` ではなく `NaN` になります。
