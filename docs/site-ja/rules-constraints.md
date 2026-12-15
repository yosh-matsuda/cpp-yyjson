# 制約 { #constraints }

`int` には `-1` を格納できますが、`User::age` にこの値を許可すべきではありません。読み込みのたびに値の範囲をチェックするには、フィールドに許容範囲を指定します。この例では、`name` の Unicode コードポイント数は 1～32、`age` は 0 以上 150 以下でなければなりません。`tags` には最大 8 件まで格納できます。これらの制約は値があるときに適用され、[キーを必須にする](rules-fields.md#default-values-and-required-keys)ものではありません。

`yyjson::field` に C++ のメンバ名を指定するか、[`yyjson::property`](api-annotations.md#yyjsonproperty) に JSON のキーを指定します。C++26 では[メンバに直接アノテーションを付ける](rules-fields.md#c26-annotations)こともできます。制約に違反すると、問題の値の[パスと位置](rules-errors.md#conversion-errors)を含む `yyjson::bad_cast` がスローされます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct User
{
    std::string name;
    int age = 0;
    std::vector<std::string> tags;
};
template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::min_length(1), yyjson::max_length(32)),
                     yyjson::field("age", yyjson::minimum(0), yyjson::maximum(150)),
                     yyjson::field("tags", yyjson::max_items(8)));

int main()
{
    auto user = yyjson::read<User>(R"({"name":"Ann","age":30})");  // -> User{"Ann", 30, {}}
    try
    {
        user = yyjson::read<User>(R"({"name":"Ann","age":-1})");
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cerr << e.what() << '\n';  // the number is less than the minimum 0 at /age (line 1, column 21, pos 20); reading the key "age" of User
    }
}
```

## 単一の値に対する制約 { #constraints-on-a-single-value }

ほとんどの設定は [JSON Schema 2020-12](https://json-schema.org/draft/2020-12) のキーワードに対応します。違いについては、[JSON Schema のキーワード](rules-keywords.md#json-schema-keywords)を参照してください。最後の列は診断メッセージです。`what()` は `reading the key "k" of T` など、エラーが発生した状況を示す情報を追加します。

| 制約 | 適用対象 | 拒否する値 | メッセージ |
| --- | --- | --- | --- |
| `yyjson::const_(v)` | 文字列、数値、`bool`、名前で書き出す列挙型。`yyjson::json_text` を使う場合は任意の型 | `v` と等しくない値 | `the value is not equal to the constant v` |
| `yyjson::enum_(v...)` | `yyjson::const_` と同じ | `v...` のどれとも等しくない値 | `the value is not one of v...` |
| `yyjson::minimum(m)` | 数値 | `m` 未満 | `the number is less than the minimum m` |
| `yyjson::maximum(m)` | 数値 | `m` より大きい値 | `the number is greater than the maximum m` |
| `yyjson::exclusive_minimum(m)` | 数値 | `m` 以下 | `the number is not greater than the exclusive minimum m` |
| `yyjson::exclusive_maximum(m)` | 数値 | `m` 以上 | `the number is not less than the exclusive maximum m` |
| `yyjson::multiple_of(m)` | 数値 | `m` の整数倍でない値 | `the number is not a multiple of m` |
| `yyjson::min_length(n)` | 文字列 | コードポイント数が `n` 未満の文字列 | `the string is shorter than the minimum length n` |
| `yyjson::max_length(n)` | 文字列 | コードポイント数が `n` を超える文字列 | `the string is longer than the maximum length n` |
| `yyjson::pattern("regex")` | 文字列。[パターンマッチャ](rules-formats.md#pattern-matcher)が必要 | どの部分も正規表現に一致しない文字列 | `the string does not match the pattern "regex"`。パターンが複数ある場合は `the string does not match all of the patterns "a", "b"` |
| `yyjson::format_assertion("name")` | 文字列 | [書式](rules-formats.md#formats) `name` に従わない文字列 | `the string does not have the format "name"` |
| `yyjson::format("name")` | 文字列 | なし。メタデータとして扱います。 | エラーはありません。書式を必須にするには `format_assertion` を使います。 |
| `yyjson::min_items(n)` | 配列。範囲、タプル、[ペアとして書き出すマップ](conversions.md#conversions-that-may-surprise)も含む | 要素数が `n` 未満の配列 | `the array has fewer items than the minimum n` |
| `yyjson::max_items(n)` | `yyjson::min_items` と同じ | 要素数が `n` を超える配列 | `the array has more items than the maximum n` |
| `yyjson::min_properties(n)` | オブジェクトとして書き出すマップまたはペアの範囲 | メンバ数が `n` 未満のオブジェクト | `the object has fewer properties than the minimum n` |
| `yyjson::max_properties(n)` | オブジェクトとして書き出すマップまたはペアの範囲 | メンバ数が `n` を超えるオブジェクト | `the object has more properties than the maximum n` |
| `yyjson::satisfies<f>` | 任意の型 | `f(value)` が `false` を返す値 | `the value does not satisfy the predicate` |

### 定数、許可する値、書式の指定 { #constants-allowed-values-and-formats }

`Order` で許可するバージョンは `2` だけで、単位は指定した 3 つのいずれかに限ります。文字列に対する 2 つのアノテーションは目的が異なります。`format_assertion("date-time")` は時刻のない日付を拒否しますが、`format("email")` は想定する書式を示すだけで、入力を拒否しません。

```cpp
struct Order
{
    int version = 2;
    std::string unit;
    std::string created;
    std::string contact;
};
template <>
inline constexpr auto yyjson::annotations<Order> =
    yyjson::annotate(yyjson::field("version", yyjson::const_(2)),
                     yyjson::field("unit", yyjson::enum_("mm", "cm", "m")),
                     yyjson::field("created", yyjson::format_assertion("date-time")),
                     yyjson::field("contact", yyjson::format("email")));

yyjson::read<Order>(R"({"version":3})");
// throws: the value is not equal to the constant 2 at /version (line 1, column 12, pos 11); reading the key "version" of Order
yyjson::read<Order>(R"({"unit":"km"})");
// throws: the value is not one of "mm", "cm", "m" at /unit (line 1, column 9, pos 8); reading the key "unit" of Order
yyjson::read<Order>(R"({"created":"2024-05-01"})");
// throws: the string does not have the format "date-time" at /created (line 1, column 12, pos 11); reading the key "created" of Order
yyjson::read<Order>(R"({"contact":"not an address"})");
// -> Order{2, "", "", "not an address"}: yyjson::format does not check the value
```

### 複数のフィールドで制約を再利用する { #reusing-a-constraint-across-fields }

すべての `UserId` を正の値に制限するには、[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) を指定したラッパーの唯一のフィールドに `yyjson::minimum(1)` を指定します。フィールド、配列の要素、マップの値、ドキュメントのルートのどこで `UserId` を使っても、この制約が適用されます。診断メッセージは JSON 値の問題を説明し（`the number is less than the minimum 1`）、補足にラッパーの名前を示します（`reading UserId`）。

## 要素に対する制約 { #constraints-of-elements }

コンテナ自体の制約と各要素の制約は別々に指定します。`Survey` では、`max_items(10)` がスコアの個数を制限し、`items(...)` が**各スコア**を 0 以上 100 以下に制限します。JSON オブジェクトの各値には `additional_properties(...)` を使います。これらの設定は JSON Schema の `items` と `additionalProperties` に対応します。

JSON の構造に合わせて設定をネストします。`groups` では、外側の `items` が空のグループを禁止し、内側の `items` が各文字列の長さを 32 コードポイント以下に制限します。

```cpp
struct Survey
{
    std::vector<int> scores;
    std::map<std::string, int> limits;
    std::vector<std::vector<std::string>> groups;
};
template <>
inline constexpr auto yyjson::annotations<Survey> = yyjson::annotate(
    yyjson::field("scores", yyjson::max_items(10), yyjson::items(yyjson::minimum(0), yyjson::maximum(100))),
    yyjson::field("limits", yyjson::additional_properties(yyjson::maximum(1000))),
    yyjson::field("groups", yyjson::items(yyjson::min_items(1), yyjson::items(yyjson::max_length(32)))));

yyjson::read<Survey>(R"({"scores":[90,101]})");
// throws: the number is greater than the maximum 100 at /scores/1 (line 1, column 15, pos 14); reading an element of the value at the key "scores" of Survey
yyjson::read<Survey>(R"({"groups":[["a"],["b",""],[]]})");
// throws: the array has fewer items than the minimum 1 at /groups/2 (line 1, column 27, pos 26); reading an element of the value at the key "groups" of Survey
```

パスは制約に違反した要素を示し、例えば空のグループでは `/groups/2`、キー `b` の値では `/limits/b` になります。ネストの深さにかかわらず、`what()` の末尾には `reading an element of the value at the key "k" of T` などの補足が付きます。

### 配列とオブジェクトの制約を使い分ける { #choosing-array-or-object-constraints }

書き出す JSON の形に合わせてキーワードを選びます。種類を間違えるとコンパイルエラーになります。[ユーザ定義の caster](#values-that-a-caster-reads) では、入力時にさらに別の種類の JSON に対応することもできます。

| C++ のフィールド | JSON での表現 | 制約の適用対象 |
| --- | --- | --- |
| 数値のベクタ、集合、数値の `std::array`、数値のタプル | 配列 | `yyjson::items` は各要素に適用されます。 |
| `std::map<int, int>` など、[ペアとして書き出すマップ](conversions.md#conversions-that-may-surprise) | `[key, value]` ペアの配列 | `yyjson::min_items` はペアを数えます。`yyjson::items` は各ペアを 2 要素の配列として扱います。このマップには `yyjson::prefix_items` を指定できません。 |
| `std::map<std::string, int>` など、オブジェクトとして書き出すマップ | オブジェクトのみ | オブジェクト用のキーワードを使います。`yyjson::additional_properties(s...)` は値に制約を課しますが、マップに `yyjson::additional_properties(false)` は指定できません。 |
| `std::vector<std::pair<std::string, int>>` などのシーケンス | 出力はオブジェクト。入力はオブジェクトまたはペアの配列 | 入力が配列でも、オブジェクト用のキーワードを使います。`yyjson::min_properties` はペアを数えます。 |

ペアのシーケンスでは、入力がオブジェクトの場合、`yyjson::property_names` と `yyjson::additional_properties` のエラーは制約に違反したメンバを指します。入力が配列の場合、エラーはフィールドを指し、`the object has a key that does not satisfy propertyNames` または `the object has a value that does not satisfy additionalProperties` と報告します。

JSON オブジェクトに `yyjson::additional_properties(s...)` を指定すると、同じ位置の `yyjson::property` で名前を明示していないメンバをチェックします。構造体や、オブジェクトを値とするバリアントの選択肢も対象です。C++ のフィールドを宣言しただけでは、そのキーはチェックの対象から外れません。バリアントのタグもメンバに含まれます。

要素の型が `std::optional<U>`、スマートポインタ、`std::variant<std::monostate, U>` のいずれかであれば、保持している値に制約が適用されます。空の要素は `null` を表します。数値の上限を指定する制約は空の要素を受け入れますが、`yyjson::not_(yyjson::maximum(3))` は拒否します。`yyjson::const_` と `yyjson::enum_` は、`nullptr` を列挙していない限り、空の要素を拒否します。

### 範囲の置き換えとマップのマージ { #range-replacement-and-map-merging }

`merge_into` は範囲を置き換え、新しい要素を検証します。マップの場合、読み込み時にマージするか置き換えるかは、変換先の型で決まります。

*   **マップフィールド：** オブジェクトのパッチは既存のマップを更新し、`std::optional`、`yyjson::nullable`、`yyjson::indirect` が保持するマップも更新します。ネストしたマップにも同じルールを再帰的に適用します。新しいキーは[値が存在しない状態](rules-checks.md#new-and-replaced-values-in-a-patch)から始まります。パッチ内の先行するエントリがそのキーに値を指定していても、`null` はキーを削除します。
*   **マップへのポインタ：** パッチが置き換え用のマップを指定します。制約は置き換え後のマップ全体に適用されます。

`yyjson::min_properties` と `yyjson::max_properties` は、保持したエントリも含めて、処理後のマップのメンバを数えます。集合に対する `yyjson::min_items` など、個々の値に対する制約では、新しい値ならパッチの JSON を、保持したエントリなら格納済みの C++ の値を使って数えます。構造体では[マージ後のオブジェクト](rules-checks.md#which-values-a-merge-checks)のメンバを数えますが、新しいキーの場合はパッチのメンバだけが対象になります。

`yyjson::property_names` などのキーや値に対する制約は、処理後のマップに適用されます。保持したエントリはすでに同じ制約を満たしているため、コンビネータの外では、読み込み時にパッチのエントリのうち値が null でないものだけをチェックすれば十分です。`yyjson::not_` などのコンビネータでは、判定がマップ全体に依存することがあるため、読み込み時にマップ全体をチェックします。

### 一意性、位置、一致する要素数、キー名 { #uniqueness-positions-match-counts-and-key-names }

`Job` は、個々の要素への制約だけでは表現できない 4 つのチェックの例です。タグの重複を禁止し、2 つの端点にはそれぞれ異なる境界値を指定します。値が 10 以上のステップは 1 つか 2 つでなければなりません。環境変数名はパターンに一致する必要があります。JSON Schema ではそれぞれ `uniqueItems`、`prefixItems`、`minContains` および `maxContains` を伴う `contains`、`propertyNames` に対応します。

| 設定 | フィールド | 拒否する値 | メッセージ | パス |
| --- | --- | --- | --- | --- |
| `yyjson::unique_items` | `std::vector` など、等しい要素を含み得る範囲 | JSON 値として先行する要素と等しい要素を含む値 | `the item is equal to an earlier item` | 後に現れた要素 |
| `yyjson::prefix_items(p...)` | タプル、または JSON 配列の順序を保つ範囲 | 要素 `i` が位置 `i` の設定 `p` を満たさない値 | 制約のメッセージ | 該当する要素 |
| `yyjson::contains(s...)`、`yyjson::min_contains(n)`、`yyjson::max_contains(m)` | JSON 配列として書き出す範囲 | `s` を満たす要素の数が `n` 未満または `m` を超える値 | `the array has no item that satisfies contains`、`the array has fewer than n items that satisfy contains`、または `the array has more than m items that satisfy contains` | フィールド |
| `yyjson::property_names(s...)` | JSON オブジェクトとして書き出すマップ。構造体については[JSON のキー名](validation.md#the-names-of-the-members-of-a-struct)を参照してください。 | `s` を満たさないキーを含む値 | 主語を `the key` とした制約のメッセージ | 該当するキーを持つメンバ |

```cpp
struct Job
{
    std::vector<std::string> tags;
    std::tuple<int, int> range;
    std::vector<int> steps;
    std::map<std::string, std::string> env;
};
template <>
inline constexpr auto yyjson::annotations<Job> = yyjson::annotate(
    yyjson::field("tags", yyjson::unique_items),
    yyjson::field("range", yyjson::prefix_items(yyjson::minimum(0), {yyjson::minimum(0), yyjson::maximum(100)})),
    yyjson::field("steps", yyjson::contains(yyjson::minimum(10)), yyjson::max_contains(2)),
    yyjson::field("env", yyjson::property_names(yyjson::pattern("^[A-Z_]+$"))));

yyjson::read<Job>(R"({"tags":["a","b","a"]})");
// throws: the item is equal to an earlier item at /tags/2 (line 1, column 18, pos 17); reading an element of the value at the key "tags" of Job
yyjson::read<Job>(R"({"range":[0,101]})");
// throws: the number is greater than the maximum 100 at /range/1 (line 1, column 13, pos 12); reading an element of the value at the key "range" of Job
yyjson::read<Job>(R"({"steps":[10,20,30]})");
// throws: the array has more than 2 items that satisfy contains at /steps (line 1, column 10, pos 9); reading the key "steps" of Job
yyjson::read<Job>(R"({"env":{"PATH":"/bin","home":"/root"}})");
// throws: the key does not match the pattern "^[A-Z_]+$" at /env/home (line 1, column 30, pos 29); reading a key of the value at the key "env" of Job
```

### 重複と判定する条件 { #what-counts-as-a-duplicate }

`yyjson::unique_items` は JSON 値を比較します。比較対象は処理によって異なり、読み込み時は入力の要素、[書き出し前の検証](rules-checks.md#checking-a-value-before-writing)では出力の要素、`merge_into` では[マージ後のオブジェクト](rules-checks.md#which-values-a-merge-checks)の要素です。

*   **数値：** `1` と `1.0` は等しく、`0.0` と `-0.0` は等しく、NaN はどの値とも等しくありません。比較は `float` や `double` への変換前に行います。そのため、`[9007199254740993,9007199254740992]` の 2 つの整数は同じ `double` の値に丸められますが、`std::vector<double>` はこの配列を受け入れます。
*   **オブジェクト：** メンバの順序は問いません。構造体への変換時に無視されるメンバでも、2 つのオブジェクトを区別する決め手になることがあります。
*   **配列：** 順序も重複も比較に影響します。そのため、集合は元の入力配列で比較します。ペアから読み込んだマップはペアの配列で比較し、この配列はオブジェクトとは区別します。
*   **C++ の型が異なる場合：** JSON 値が等しければ、要素は等しいと判定します。変換先が重複を取り除く型でも、入力には重複が含まれることがあります。例えば、集合は通常 `[1,1]` を受け入れますが、`yyjson::unique_items` は拒否します。ペアから読み込んだマップにも同じルールが適用されます。

出力時には、2 つの数値が同じ数値として書き出される場合も等しいと判定します。例えば、`double` の `1000000000000000128.0` の最短表現と `std::int64_t` の `1000000000000000100` の 10 進表現は、どちらも `1000000000000000100` になります。`yyjson::value` の配列や `as_array` を指定した構造体にこの組が含まれると、検証時に拒否されます。表記が異なっていても、等しい値は等しいままです。`WriteFlag` で精度が変わる場合は、[2 回目の処理](rules-checks.md#when-validation-reads-the-output-back)で実際の出力を読み込みます。

### 位置ごとの設定と一致する要素数 { #positional-settings-and-match-counts }

*   `yyjson::prefix_items` は、位置ごとに波かっこで囲んだ設定のリストを 1 つ受け取ります。`yyjson::prefix_items({yyjson::minimum(0)}, {}, yyjson::max_length(8))` のように、設定のない位置には `{}` を指定し、設定が 1 つだけなら波かっこを省略できます。JSON Schema と同様に、範囲に読み込む配列の要素数は、指定した位置の数より少なくても構いません。タプルに読み込めるのは、タプルと要素数が同じ配列だけです。同じフィールドに `yyjson::items` も指定した場合、`yyjson::items` が制約を課すのは、指定した位置より後の要素だけです。
*   `yyjson::min_contains` がなければ、`yyjson::contains` の設定を満たす要素が少なくとも 1 つ必要です。`yyjson::min_contains(0)` は、設定を満たす要素が 1 つもない配列も受け入れます。`std::vector<std::optional<int>>` の `null` など、空の要素は `null` としてチェックします。別の種類の JSON 値に対するキーワードは空の要素を受け入れますが、`yyjson::const_`、`yyjson::enum_`、コンビネータは拒否することがあります。
*   `yyjson::property_names` は文字列の制約を受け取ります。列挙型のキーは列挙子の名前としてチェックします。ペアの配列から読み込むペアの範囲のキーのように、JSON でメンバのキーとして指定されていない場合、エラーの箇所はマップになります。その場合のメッセージは `the object has a key that does not satisfy propertyNames` です。
*   `yyjson::items` などの要素に対する設定の中でも、`yyjson::format` はアノテーションです。何もチェックしません。

## 複数の種類の JSON 値を扱う型 { #values-of-several-json-kinds }

`std::variant<std::monostate, int, std::string>` には、整数の下限と文字列の長さの制限を同時に指定できます。各キーワードは、対応する種類の JSON 値だけをチェックします。どちらも `null` には制限を課しません。どの種類の JSON 値も保持できる `yyjson::value` にも、同じ原則が当てはまります。

*   上限と下限、および `yyjson::multiple_of` は数値をチェックします。
*   長さの制約、`yyjson::pattern`、`yyjson::format_assertion` は文字列をチェックします。
*   配列の制約は配列をチェックし、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::additional_properties`、`yyjson::property_names` はオブジェクトをチェックします。
*   `yyjson::const_` と `yyjson::enum_` は、列挙した値のうち、対象の値と同じ種類のものだけを比較に使います。`nullptr` は `null` を表します。数値は数学的な値に基づいて厳密に比較します。

```cpp
struct Sized
{
    std::variant<std::monostate, int, std::string> size;
    yyjson::value tag;
};
template <>
inline constexpr auto yyjson::annotations<Sized> =
    yyjson::annotate(yyjson::field("size", yyjson::minimum(0), yyjson::max_length(2)),
                     yyjson::field("tag", yyjson::enum_(1, "x", nullptr)));

yyjson::read<Sized>(R"({"size":-1})");
// throws: the number is less than the minimum 0 at /size (line 1, column 9, pos 8); reading the key "size" of Sized
yyjson::read<Sized>(R"({"size":"abc"})");
// throws: the string is longer than the maximum length 2 at /size (line 1, column 9, pos 8); reading the key "size" of Sized
yyjson::read<Sized>(R"({"size":"ab","tag":1.0})");  // -> accepted: 1.0 is equal to 1
yyjson::read<Sized>(R"({"tag":[]})");
// throws: the value is not one of 1, "x", null at /tag (line 1, column 8, pos 7); reading the key "tag" of Sized
```

*   `yyjson::const_` と `yyjson::enum_` は、名前で書き出す列挙型の選択肢を文字列として扱います。比較するのは列挙子の名前です。長さの制約、`yyjson::pattern`、`yyjson::format_assertion` も、その名前をチェックします。整数として書き出す列挙型や、文字列として書き出す選択肢がないバリアントにこれらの文字列の制約を指定すると、コンパイルエラーになります。バリアントでは、文字列として書き出す値だけをチェックします。
*   [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体の選択肢は配列です。
*   `std::variant<bool, std::string>` に対する `yyjson::minimum` のように、バリアントのどの選択肢にも適用できない制約を指定すると、コンパイルエラーになります。

### 元のテキストのまま格納した数値 { #numbers-stored-as-raw-text }

`ReadFlag::NumberAsRaw` と `ReadFlag::BignumAsRaw` は、数値のテキストをそのまま DOM に保持します。DOM の `operator==` はそのテキストを比較しますが、上限と下限、`yyjson::multiple_of`、`yyjson::const_`、`yyjson::enum_`、`yyjson::unique_items` はフラグがない場合と同様に、テキストを数値として解釈します。64 ビットに収まる整数は厳密に比較します。その他の数値は `double` として比較し、オーバーフローは無限大として扱います。

例えば、`yyjson::const_(1)` は、元のテキストのままの `1` と `1.0` の両方を受け入れ、JSON リテラルと比較するオブジェクトや配列の中でも同様に扱います。同じ理由で、`yyjson::unique_items` は元のテキストのままの `[1,1.0]` を拒否します。

## caster が読み込む値 { #values-that-a-caster-reads }

`Tags` の caster は、1 つの文字列と文字列の配列のどちらも受け入れます。`"cpp20"` と `["cpp20"]` はどちらも要素が 1 つのベクタになりますが、`max_length(4)` に違反するのは前者の入力だけです。2 つの形式が区別できなくなる前に、[caster](rules-casters.md#user-defined-casters) に渡す JSON に対して制約をチェックします。

フィールド、要素、サブスキーマでどの種類の JSON 値に制約を課せるかは、`from_json` のパラメータと `to_json` の戻り値の型で決まります。`from_json` がオーバーロードされている場合、関数テンプレートの場合、またはパラメータが `yyjson::json_view` の場合は、`yyjson::value` と同様に、すべての種類の JSON 値に制約を課せます。

```cpp
struct Tags
{
    std::vector<std::string> names;
};
template <>
struct yyjson::caster<Tags>
{
    // a string is one tag
    static Tags from_json(yyjson::json_view json)
    {
        auto tags = Tags();
        if (const auto s = json.as_string()) tags.names.emplace_back(*s);
        else if (const auto a = json.as_array())
            for (const auto e : *a) tags.names.emplace_back(e.cast<std::string>());
        return tags;
    }
    static std::vector<std::string> to_json(const Tags& t) { return t.names; }
};

struct Post
{
    Tags tags;
};
template <>
inline constexpr auto yyjson::annotations<Post> =
    yyjson::annotate(yyjson::field("tags", yyjson::max_items(2), yyjson::max_length(4)));

yyjson::read<Post>(R"({"tags":["a","b","c"]})");
// throws: the array has more items than the maximum 2 at /tags (line 1, column 9, pos 8); reading the key "tags" of Post
yyjson::read<Post>(R"({"tags":"cpp20"})");
// throws: the string is longer than the maximum length 4 at /tags (line 1, column 9, pos 8); reading the key "tags" of Post
yyjson::read<Post>(R"({"tags":["cpp20"]})");  // -> accepted: the value is an array
```

### 入力の JSON と変換後の値 { #input-json-and-the-converted-value }

*   制約のチェックは、caster が無視する部分も含めて入力全体が対象です。出力の種類に適用できるキーワードでも、読み込み時には実際の入力をチェックします。
*   `yyjson::unique_items`、`yyjson::const_`、`yyjson::enum_` は、`yyjson::value` の場合と同様に JSON 値を比較します。`yyjson::const_` と `yyjson::enum_` にオブジェクトや配列を渡すには、`yyjson::json_text` を使います。この 2 つのキーワードは、指定したテキストと caster が読み込む JSON 値を比較します。この場合も、対象の型でテキストを読み込めなければ、最初のチェックで `std::invalid_argument` がスローされます。
*   caster が返す値をチェックするには、他のフィールドと同じように `yyjson::satisfies<f>` を使います。
*   このような型を格納する `std::optional` や `yyjson::nullable` は、保持している値に制約を適用します。フィールドがキーの欠落として扱う `null` はチェックしません。`null` を読み込む caster は、[`std::optional` での `null` の扱い](validation.md#null-in-a-stdoptional)と同様に、制約のチェック対象となる `null` を受け取ります。この場合、`yyjson::const_` と `yyjson::enum_` には、`null` を `nullptr` または `yyjson::json_text("null")` として指定します。
*   caster が読み込む[構造体](validation.md#the-number-of-members-of-a-struct)の `yyjson::min_properties` と `yyjson::max_properties` は、JSON オブジェクトのメンバを数えます。
*   この型をフィールド、要素、サブスキーマで使う場合は、要素やメンバの制約も指定できます。例えば、`yyjson::items`、`yyjson::property`、`yyjson::required("key", ...)`、`yyjson::dependent_required` です。チェックするのは JSON 値の要素やメンバで、caster が返す値の要素やメンバはチェックしません。[コンビネータ](rules-conditions.md#combining-constraints)も JSON 値をチェックします。

### 型のアノテーションとオブジェクトのキー { #type-annotations-and-object-keys }

*   `yyjson::annotations<T>` には、オブジェクトと配列のキーワードや[コンビネータ](rules-conditions.md#combining-constraints)を指定できます。caster を持つ列挙型や非集成体クラスでも同様です。`yyjson::items(false)` は、`yyjson::prefix_items` で指定した位置より後の要素を拒否します。上限と下限、長さの制約、`yyjson::pattern` は型に直接指定せず、`yyjson::all_of(yyjson::minimum(0))` のようにコンビネータの中に指定します。
*   caster が読み込みも書き出しもしない種類の JSON 値に対するキーワードを指定すると、[コンパイルエラー](rules-checks.md#how-constraints-are-checked)になります。型に[読み込みポリシー](rules-policies.md#read-policies)を指定してもコンパイルエラーになります。
*   `yyjson::as_array` または `yyjson::transparent` を指定した構造体と、`VISITABLE_STRUCT` の構造体では、構造体自体の設定に引き続き構造体のルールが適用されます。caster があってもこのルールは変わりません。
*   caster が `to_json` だけを定義している場合、読み込み時にはその型のフィールドを使います。型の `yyjson::annotations` を含む制約は、読み込み時にはその入力に、[`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) の実行時には `to_json` の結果に適用されます。
*   `yyjson::additional_properties(false)` と `yyjson::property_names` は JSON オブジェクトのキーをチェックします。`yyjson::additional_properties(false)` は、型の `yyjson::property` で名前を指定したキーを受け入れます。caster が `from_json` でその型を読み込み、`to_json` で書き出す場合、型のフィールドに由来するキーはありません。この場合、`yyjson::property` がなければ、`yyjson::additional_properties(false)` は空のオブジェクトだけを受け入れます。それ以外の場合は読み込みか書き出しで型のフィールドを使い、`yyjson::additional_properties(false)` はそれらのキーも受け入れます。`yyjson::validate` は `to_json` が書き出すキーを同じ方法でチェックします。[`yyjson::internal_tag`](rules-tags.md#internal-tag) で指定したバリアントのタグのキーも受け入れます。`yyjson::property_names` はそのキーもチェックします。

### マージと検証付きの書き出し { #merges-and-validated-writes }

*   `merge_into` は caster を使うフィールドを置き換えます。制約は caster が受け取るパッチのメンバに適用されます。[パッチで新しく追加する値と置き換える値](rules-checks.md#new-and-replaced-values-in-a-patch)を参照してください。
*   [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) と、`yyjson::with_validation` を指定した `write` は、どちらも `to_json` が書き出す JSON 値に対して同じ制約をチェックします。このチェックのために `to_json` を呼び出すのは、フィールド、要素、型のいずれかにそのような制約がある場合だけです。そのため、`to_json` は同じ値に対して毎回同じ JSON を書き出す必要があります。
