# 条件付きの検証と独自の検証ルール { #conditional-and-custom-validation }

フィールド単独では有効でも、状況によっては無効になることがあります。フィールドを含むオブジェクトで[関連するキーをチェックする](#require-a-field-when-another-field-is-true)、配列で[条件を満たす要素を数える](#count-matching-array-elements)、変換後の C++ の値に[述語を適用する](#check-the-input-array-and-the-converted-value)といった方法があります。

## フラグが true の場合だけフィールドを必須にする { #require-a-field-when-another-field-is-true }

ローカルバックアップにはストレージのバケットは不要です。リモートバックアップにはバケットが必要です。どちらの場合も、設定でバケットを指定するなら、名前を空にしてはいけません。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>

struct Backup
{
    bool remote = false;
    std::optional<std::string> bucket;
};

template <>
inline constexpr auto yyjson::annotations<Backup> = yyjson::annotate(
    yyjson::field("remote", yyjson::default_),
    yyjson::field("bucket", yyjson::min_length(1)),
    yyjson::if_then_else(
        yyjson::if_(yyjson::required("remote"),
                    yyjson::property("remote", yyjson::const_(true))),
        yyjson::then(yyjson::required("bucket"))));

int main()
{
    const char* inputs[] = {
        "{}",
        R"({"remote":true})",
        R"({"remote":false,"bucket":""})",
        R"({"remote":true,"bucket":"archive"})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto backup = yyjson::read<Backup>(input);
            std::cout << yyjson::write(backup) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            if (!e.path().empty()) std::cout << e.path() << ": ";
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
{}
the required key "bucket" is missing
/bucket: the string is shorter than the minimum length 1
{"remote":true,"bucket":"archive"}
```

`required("remote")` を `if_` の**中に**置くのはなぜでしょうか。`property` はキーが存在する場合にだけチェックします。キーの有無を確認しないと、`{}` も条件に一致し、バケットが必須になります。デフォルト値 `false` は C++ のメンバを初期化しますが、入力にキーを追加するわけではありません。

`then` はキーを必須にし、`min_length(1)` はローカルバックアップの場合でもその値をチェックします。ここでは `bucket` が `std::optional` なので、デフォルトでは読み込み時に[明示的な `null` をキーの省略とみなします](validation.md#null-in-a-stdoptional)。

条件の中では、[名前の変更を反映した JSON のキー](rules-conditions.md#conditions-between-fields)を使ってください。値に関係なく、キーが存在することだけが条件なら、[`dependent_required`](rules-conditions.md#keys-that-need-other-keys) を使います。

## 条件を満たす配列要素を数える { #count-matching-array-elements }

すべてのスコアが 0 以上 100 以下でなければなりませんが、80 以上のスコアは 2 つあれば十分です。**すべての**要素に適用するルールには `items` を使います。条件を満たすスコアだけを数えるには、`contains` と `min_contains` を併用します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Batch
{
    std::vector<int> scores;
};

template <>
inline constexpr auto yyjson::annotations<Batch> = yyjson::annotate(
    yyjson::field("scores", yyjson::required,
                  yyjson::items(yyjson::minimum(0), yyjson::maximum(100)),
                  yyjson::contains(yyjson::minimum(80)), yyjson::min_contains(2)));

int main()
{
    const char* inputs[] = {
        R"({"scores":[64,80,90]})",
        R"({"scores":[64,79,90]})",
        R"({"scores":[80,90,101]})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto batch = yyjson::read<Batch>(input);
            std::cout << yyjson::write(batch) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
{"scores":[64,80,90]}
/scores: the array has fewer than 2 items that satisfy contains
/scores/2: the number is greater than the maximum 100
```

2 番目の入力では、個々の値はどれも範囲内なので、エラーの位置は `/scores` になります。最後のエラーは、問題のある要素を指しています。条件を満たすスコアを **ちょうど** 2 つに限定するには、`yyjson::max_contains(2)` を追加します。`min_items(2)` だけではスコアではなく配列の長さしかチェックしないので、`[10,20]` も受け付けます。

## 入力配列と変換後の値をチェックする { #check-the-input-array-and-the-converted-value }

レビューには少なくとも 2 人の異なるレビュアーが必要です。名前は重複してもかまいませんが、空にはできません。[caster](caster.md) が名前を集合にまとめるため、JSON 配列に要素が 2 つあってもレビュアーが 2 人いるとは限りません。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <set>
#include <string>
#include <vector>

struct Reviewers
{
    std::set<std::string> names;
};

template <>
struct yyjson::caster<Reviewers>
{
    static Reviewers from_json(const std::vector<std::string>& names)
    {
        return {{names.begin(), names.end()}};
    }
};

bool enough(const Reviewers& reviewers)
{
    return reviewers.names.size() >= 2;
}

struct Review
{
    Reviewers reviewers;
};

template <>
inline constexpr auto yyjson::annotations<Review> = yyjson::annotate(
    yyjson::field("reviewers", yyjson::required,
                  yyjson::items(yyjson::min_length(1)),
                  yyjson::satisfies<enough>));

int main()
{
    const char* inputs[] = {
        R"({"reviewers":["Ana",""]})",
        R"({"reviewers":["Ana","Ana"]})",
        R"({"reviewers":["Ana","Bo","Ana"]})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto review = yyjson::read<Review>(input);
            std::cout << review.reviewers.names.size() << " reviewers\n";
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
/reviewers/1: the string is shorter than the minimum length 1
/reviewers: the value does not satisfy the predicate
2 reviewers
```

`items` は[元の JSON 配列](rules-constraints.md#input-json-and-the-converted-value)をチェックするので、エラーはインデックス 1 の空文字列を指します。`satisfies<enough>` は caster が返した `Reviewers` をチェックします。読み込み時に複数回呼び出されることがあるため、[述語には副作用を持たせないでください](rules-checks.md#strings-constants-and-predicates)。

[読み込み用のスキーマ](schema-export.md#check-what-another-validator-will-enforce)は、各要素に `minLength: 1` を指定した文字列の配列を表します。C++ の述語に対応するキーワードがないため、`{"reviewers":["Ana","Ana"]}` はスキーマの検証には合格しますが、読み込みには失敗します。

述語を `min_items(2)` に置き換えると、`"Ana"` を 2 回数えてしまいます。`unique_items` を追加すると、`["Ana","Bo","Ana"]` も拒否されます。重複を禁止したい場合は、述語の代わりに[この 2 つの制約](rules-constraints.md#constraints-of-elements)を使ってください。

## 暦にない日付を拒否する { #reject-an-invalid-calendar-date }

うるう年でない年の 2 月 29 日を拒否するには、`format_assertion("date")` を使います。組み込みの日付チェックに正規表現エンジンは不要です。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Booking
{
    std::string day;
};

template <>
inline constexpr auto yyjson::annotations<Booking> = yyjson::annotate(
    yyjson::field("day", yyjson::required, yyjson::format_assertion("date")));

int main()
{
    for (auto input : {R"({"day":"2024-02-29"})", R"({"day":"2025-02-29"})"})
    {
        try
        {
            auto booking = yyjson::read<Booking>(input);
            std::cout << booking.day << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
2024-02-29
/day: the string does not have the format "date"
```

`format_assertion("date")` を `format("date")` に変更すると、両方の日付が出力されます。どちらのアノテーションでも[同じ `"format": "date"` がエクスポートされます](schema-options.md#formats)。JSON Schema 2020-12 では、デフォルトで `format` をアノテーションとして扱います。別のサービスでも無効な日付を拒否する必要がある場合は、そのサービスのバリデータで形式のチェックを有効にし、同じ 2 つの入力でテストしてください。

`date` や `uuid` などの[組み込み形式](rules-formats.md#formats)なら、アサーションをそのまま使えます。`BK-1234` などの独自の表記では、[パターンマッチャを設定し](rules-formats.md#pattern-matcher)、文字列全体に一致するように `^` と `$` でパターンの先頭と末尾を固定します。値の代わりに**キー名**を照合するには、[`pattern_properties`](validation.md#keys-that-a-pattern-matches) を使います。
