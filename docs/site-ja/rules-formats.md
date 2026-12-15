# パターンと書式 { #patterns-and-formats }

## パターンマッチャ { #pattern-matcher }

`yyjson::pattern` は、プログラム側で用意した正規表現エンジンで文字列を照合します。[`yyjson::pattern_properties`](validation.md#keys-that-a-pattern-matches) は、同じエンジンでメンバ名を照合します。ライブラリには正規表現エンジンが含まれていません。パターンを指定した構造体を初めて読み込む前に、`yyjson::pattern_matcher<>` を特殊化します。特殊化には次のメンバが必要です。

*   パターンを `std::string_view` で受け取るコンストラクタ。パターンの文字列は静的記憶域にあるため、パターンマッチャでビューを保持できます。
*   `const` の関数呼び出し演算子。照合する文字列を `std::string_view` で受け取り、JSON Schema の `pattern` と同様に、パターンに一致する部分が文字列にあるかどうかを返します。

```cpp
#include <regex>

template <>
struct yyjson::pattern_matcher<>
{
    std::regex regex;
    explicit pattern_matcher(std::string_view pattern) : regex(pattern.begin(), pattern.end()) {}
    bool operator()(std::string_view s) const { return std::regex_search(s.begin(), s.end(), regex); }
};

struct Product
{
    std::string code;
};
template <>
inline constexpr auto yyjson::annotations<Product> =
    yyjson::annotate(yyjson::field("code", yyjson::pattern("^[A-Z]{3}-[0-9]{4}$")));

yyjson::read<Product>(R"({"code":"abc"})");
// throws: the string does not match the pattern "^[A-Z]{3}-[0-9]{4}$" at /code (line 1, column 9, pos 8); reading the key "code" of Product
```

*   パターンマッチャは、パターンごとに最初のチェック時に 1 回だけ構築します。以降は、どのスレッドから読み込むときも同じパターンマッチャを使います。そのため、`const std::regex` に対する `std::regex_search` と同様に、関数呼び出し演算子は複数のスレッドから同時に安全に呼び出せる必要があります。
*   `std::regex_error` など、コンストラクタからの例外は読み込みの呼び出し元に伝わります。
*   特殊化はプログラム全体で 1 つです。パターンを読み込むすべての翻訳単位から、同じ特殊化が見える必要があります。
*   使用できる正規表現の構文はエンジンによって決まります。JSON Schema は ECMA-262 を指定しています。
*   例の `std::regex` は UTF-8 のバイト単位で照合します。そのため、ASCII 以外の文字に対して `.` はその文字の 1 バイトに一致します。`u` フラグを指定した ECMA-262 では、文字全体に一致します。また、`std::regex` は、名前付きグループや後読みなど、ECMA-262 の後の版で登場した構文の一部を拒否します。この場合、コンストラクタが `std::regex_error` をスローします。

## 書式 { #formats }

`yyjson::format("name")` は、JSON Schema 2020-12 のデフォルトの `format` と同様にアノテーションです。何もチェックしません。`yyjson::format_assertion("name")` は、語彙「format-assertion」と同様に、書式 `name` の文法に従って文字列フィールドをチェックします。ライブラリは次の書式をチェックします。

| 書式 | 文法 | 受け入れる値 |
| --- | --- | --- |
| `date-time` | RFC 3339 の `date-time` | `2024-05-01T12:00:00Z`、`2024-05-01t12:00:00.5+09:00` |
| `date` | RFC 3339 の `full-date` | `2024-02-29` など、その月に存在する日付 |
| `time` | RFC 3339 の `full-time` | `12:00:00Z`、`23:59:60Z`。オフセットまたは `Z` が必要です。 |
| `duration` | RFC 3339 付録 A | `P1Y2M`、`PT1H30M`、`P2W` |
| `email` | RFC 5321 の `Mailbox` | `ann@example.com`、`"a b"@example.com`、`ann@[192.0.2.1]` |
| `hostname` | RFC 1123 および RFC 5891 の A ラベル | `example.com`、`xn--bcher-kva.example` |
| `ipv4` | RFC 791 のドット区切り 10 進表記 | `192.0.2.1` など、先頭にゼロを付けないもの |
| `ipv6` | RFC 4291 | `2001:db8::1`、`::ffff:192.0.2.1` など、ゾーンのないもの |
| `uri` | RFC 3986 の `URI` | `https://example.com/a?b#c` など、スキームのあるもの |
| `uri-reference` | RFC 3986 の `URI-reference` | `../a`、`#frag`、URI |
| `uri-template` | RFC 6570 | `https://example.com/{id}{?q*}` |
| `uuid` | RFC 9562 | `123e4567-e89b-12d3-a456-426614174000` など、任意のバージョンのもの |
| `json-pointer` | RFC 6901 | `/a/b~1c`、空文字列 |
| `relative-json-pointer` | draft-handrews-relative-json-pointer-01 | `0`、`1/a`、`2#` |

`regex` のチェックには[パターンマッチャ](#pattern-matcher)を使います。入力の文字列を渡したコンストラクタが例外をスローせずに戻れば、その文字列はこの書式に適合します。そのため、正規表現ではない文字列を受け取った場合、コンストラクタは `std::regex` のコンストラクタと同様に例外をスローする必要があります。また、受け取るのは読み込み中の文字列なので、コンストラクタで文字列をコピーする必要があります。コンストラクタからの `std::bad_alloc` は読み込みの呼び出し元に伝わります。

`idn-email`、`iri`、独自の書式など、その他の書式はプログラム側でチェックします。これらの書式を指定した構造体を初めて読み込む前に、`yyjson::format_checker<>` を特殊化します。特殊化には、書式名を `std::string_view` で受け取るコンストラクタが必要です。また、文字列を `std::string_view` で受け取り、その文字列が書式に適合するかどうかを返す `const` の関数呼び出し演算子も必要です。チェッカーは書式ごとに 1 回だけ構築し、どのスレッドから読み込むときも同じチェッカーを使います。プログラム側で `yyjson::format_checker<>` を用意しても、上の表の書式と `regex` は引き続きライブラリ自体がチェックします。

```cpp
template <>
struct yyjson::format_checker<>
{
    std::string_view name;
    explicit format_checker(std::string_view name) : name(name) {}
    bool operator()(std::string_view s) const
    {
        if (name == "sku") return s.size() == 8 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; });
        return false;
    }
};

struct Item
{
    std::string sku;
};
template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("sku", yyjson::format_assertion("sku")));

yyjson::read<Item>(R"({"sku":"abc"})");
// throws: the string does not have the format "sku" at /sku (line 1, column 8, pos 7); reading the key "sku" of Item
```

`yyjson::format_assertion` に必要な特殊化がないと、コンパイルエラーになります。`pattern` または書式 `regex` には `yyjson::pattern_matcher<>` の特殊化が必要です。プログラム側でチェックするその他の書式には `yyjson::format_checker<>` の特殊化が必要です。
