# 制約とスキーマのアノテーション { #constraints-and-schema-annotations }

入力を制限するには[フィールドのアノテーション](api-annotations.md#yyjsonfield)を使い、出力をチェックするには [`validate` または `with_validation`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) を使ってください。[スキーマのメタデータ](#schema-metadata)と[宣言したスキーマ](#yyjsonschema-yyjsonschema_extend-yyjsonschema_name)が影響するのは、スキーマのエクスポートだけです。対応する JSON Schema のキーワード名は、[キーワードの一覧表](rules-keywords.md)を参照してください。

## 制約 { #constraints }

具体例は、[文字列の長さと数値の範囲を制限する](validation-and-errors.md#limit-string-lengths-and-numeric-ranges)を参照してください。

```cpp
template <std::size_t L = 0>
struct const_ { consteval explicit const_(const auto& v); };
template <std::size_t N, std::size_t L = 0>
struct enum_ { consteval explicit enum_(const auto&... v); };
template <std::size_t N = 0>
struct json_text { consteval explicit json_text(std::string_view text); };
struct minimum { consteval explicit minimum(auto m); };
struct maximum { consteval explicit maximum(auto m); };
struct exclusive_minimum { consteval explicit exclusive_minimum(auto m); };
struct exclusive_maximum { consteval explicit exclusive_maximum(auto m); };
struct multiple_of { consteval explicit multiple_of(auto m); };
struct min_length { consteval explicit min_length(std::size_t n); };
struct max_length { consteval explicit max_length(std::size_t n); };
template <std::size_t N = 0>
struct pattern { consteval explicit pattern(std::string_view regex); };
template <std::size_t N = 0>
struct format { consteval explicit format(std::string_view name); };
template <std::size_t N = 0>
struct format_assertion { consteval explicit format_assertion(std::string_view name); };
struct min_items { consteval explicit min_items(std::size_t n); };
struct max_items { consteval explicit max_items(std::size_t n); };
struct min_properties { consteval explicit min_properties(std::size_t n); };
struct max_properties { consteval explicit max_properties(std::size_t n); };
template <auto F>
inline constexpr satisfies_t satisfies;
```

これらの設定は [`yyjson::field`](api-annotations.md#yyjsonfield)、[要素の制約](#constraints-of-elements)、または[コンビネータ](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)に渡してください。C++26 のリフレクションを使う場合は、`[[=yyjson::minimum(0)]] int age;` のようにメンバに直接書いてください。

*   `yyjson::const_` と `yyjson::enum_` には、文字列、数値、`bool`、および `null` を表す `nullptr` を渡せます。名前で書き出す列挙型には、列挙子の JSON 上の名前を渡します。オブジェクトや配列など、ほかの値は `yyjson::json_text` で指定します。コンパイラがそのテキストをチェックします。`yyjson::enum_` には JSON テキストだけ、または C++ の値だけを渡します。これらのキーワードは、C++ 型のフィールドでも DOM の [`operator==`](api-references.md#comparison) と同様に JSON の値を比較します。テキストのまま保持した数値は例外です。
*   上限と下限、および `yyjson::multiple_of` には、`bool` 以外の任意の算術型の値を渡せます。
*   `yyjson::format` は形式を宣言するだけで、検証はしません。`yyjson::format_assertion` は[形式](rules-formats.md#formats)への適合を必須にします。`yyjson::pattern` には [`yyjson::pattern_matcher<>`](#yyjsonpattern_matcher-yyjsonformat_checker) が必要です。
*   [`yyjson::satisfies<f>`](#yyjsonsatisfiesf) は述語を使って C++ の値をチェックします。
*   `yyjson::value` と `std::variant` では、各制約が対象とする種類の JSON 値だけをチェックします。
*   ある位置の型がユーザ定義の caster を持つ場合、その位置の JSON の制約は caster への入力をチェックします。その型に指定できる制約は、`from_json` が読み込む値の種類と `to_json` が書き出す値の種類で決まります。[caster が読み込む値](rules-constraints.md#values-that-a-caster-reads)を参照してください。
*   入力が制約に違反すると [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast) が送出されます。通常の `write` は制約のチェックを省略します。

ある位置の型が書き出さない種類の JSON 値に対する制約をその位置に指定すると、コンパイルエラーになります。`yyjson::pattern` 以外の制約を 2 回指定した場合や、制約によってその位置で読み込める値がなくなる場合も同様です。`yyjson::any_of`、`yyjson::one_of`、`yyjson::not_`、`yyjson::if_then_else` のサブスキーマでは、読み込める値がなくても構いません。[制約](rules-constraints.md#constraints)を参照してください。

```cpp
struct User
{
    std::string name;
    int age = 0;
};

template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::min_length(1)), yyjson::field("age", yyjson::minimum(0)));

yyjson::read<User>(R"({"name":"Ann","age":-1})");
// throws yyjson::bad_cast: the number is less than the minimum 0 at /age (line 1, column 21, pos 20); reading the key "age" of User
```

### `yyjson::satisfies<f>`

変換後の値に依存する規則をチェックするには、関数またはキャプチャのないラムダ式を使ってください。例えば、[caster が重複を取り除いた後で、レビュー担当者の実人数を数えます](validation-recipes.md#check-the-input-array-and-the-converted-value)。入力配列の長さをチェックすると、重複分も数えることになります。

`f` はフィールドの型、またはフィールドが格納する値の型を引数に取ります。`false` を返すと、その値は拒否されます。`f` が送出した例外は呼び出し元に伝播します。読み込み処理が[エラーの位置を特定するために述語を再度呼び出す](rules-checks.md#strings-constants-and-predicates)ことがあるので、述語には副作用を持たせないでください。エクスポートしたスキーマでは[この述語を表現できません](schema-export.md#check-what-another-validator-will-enforce)。

## 要素の制約 { #constraints-of-elements }

すべてのスコアの範囲をチェックしながら、少なくとも 2 つのスコアがしきい値に達することを必須にするには、[`contains` と `items` を組み合わせてください](validation-recipes.md#count-matching-array-elements)。

個々の要素をチェックするには `items`、一致する要素の数を数えるには `contains`、重複を拒否するには `unique_items` を使ってください。オブジェクトでは `property_names` がキーを、`additional_properties` が値をチェックします。

```cpp
template <typename... As>
struct items { consteval explicit items(As... settings); };
template <typename... As>
struct additional_properties { consteval explicit additional_properties(As... settings); };
consteval explicit additional_properties(bool allowed);  // additional_properties<bool>, as yyjson::additional_properties(false)
inline constexpr /* unspecified */ prefix_items;  // prefix_items(p0, p1, ...), up to 16 positions
template <typename... As>
struct contains { consteval explicit contains(As... settings); };
struct min_contains { consteval explicit min_contains(std::size_t n); };
struct max_contains { consteval explicit max_contains(std::size_t n); };
template <typename... As>
struct property_names { consteval explicit property_names(As... settings); };
inline constexpr unique_items_t unique_items{};
```

| 設定 | 対象のフィールド | 制約の内容 |
| --- | --- | --- |
| `yyjson::items(s...)` | JSON 配列として書き出す範囲 | `yyjson::prefix_items` に対応する要素より後の各要素 |
| `yyjson::additional_properties(s...)` | JSON オブジェクトとして書き出すマップ、[`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys) または [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties) を指定したフィールド | 各値 |
| `yyjson::additional_properties(s...)` | 構造体（その [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate) で指定） | 構造体の [`yyjson::property`](api-annotations.md#yyjsonproperty) でキーを指定していない各メンバ |
| `yyjson::prefix_items(p...)` | タプル、または配列の順序を保つ範囲 | 各位置の要素。各 `p` は、波かっこで囲んだ設定のリスト、`{}`、または 1 つの設定 |
| `yyjson::contains(s...)`、`yyjson::min_contains(n)`、`yyjson::max_contains(n)` | JSON 配列として書き出す範囲 | `s` を満たす要素の数。デフォルトでは 1 つ以上 |
| `yyjson::property_names(s...)` | JSON オブジェクトとして書き出すマップ、[`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys) または [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties) を指定したフィールド、あるいは構造体 | 文字列の制約とコンビネータによる各キーの制限 |
| `yyjson::unique_items` | 要素同士が等しくなり得る範囲 | JSON の値として等しい要素が 2 つ存在しないこと |

`s...` と `p` には、[値の制約](#constraints)、この表の設定、[コンビネータ](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)を含めることができます。

### 配列のサイズと要素の一意性 { #array-size-and-uniqueness }

`min_items` と `max_items` は要素数の下限と上限を指定します。`min_contains` と `max_contains` には `contains` が必要です。配列で表す集合やマップでは、`unique_items` は変換前の入力配列をチェックします（変換時に重複が取り除かれることがあります）。[`as_array`](api-annotations.md#yyjsonas_array-yyjsonextra_items) を指定した構造体では、サイズ、一意性、`contains` の設定を構造体自体に指定できます。[要素の制約](rules-constraints.md#constraints-of-elements)を参照してください。

### オブジェクトのキーとメンバ数 { #object-keys-and-member-counts }

`additional_properties(false)` は、許可するキーを制限します。指定する位置によって動作が異なります。

*   [未知のキーを許可しない構造体](validation.md#closed-structs)では、キーはフィールド名かタグ名であるか、[`pattern_properties`](api-annotations.md#yyjsonpattern_properties) に一致する必要があります。このような構造体には [`extra_keys`](api-annotations.md#yyjsonextra_keys) を指定したフィールドを含められません。
*   条件付きサブスキーマや構造体を格納するフィールドでは、タグのキーと、そのサブスキーマの [`property`](api-annotations.md#yyjsonproperty) で指定したキーだけを許可します。`required` にキーを列挙しただけでは不十分で、構造体のパターンに一致しただけでも不十分です。
*   `additional_properties(true)` は無効です。リフレクションを使う構造体では、`additional_properties(false)` を `transparent` や `as_array` と併用できません。独自の表現形式については、[caster が読み込む値](rules-constraints.md#values-that-a-caster-reads)を参照してください。

`min_properties(n)`、`max_properties(n)`、`property_names(s...)` はマップとオブジェクト形式の構造体に適用されます。`annotate` の中、条件付きサブスキーマの中、または構造体を格納するフィールドで使ってください。`transparent` または `as_array` を指定した構造体にこれらの設定を指定すると、コンパイラが拒否します。

*   `merge_into` では、マージ後のオブジェクトに[メンバ数の制約](validation.md#the-number-of-members-of-a-struct)が適用されます。構造体に `min_properties` を指定すると、番兵値を除き、デフォルト値と等しいフィールドも書き出されます。サブスキーマに指定した場合、出力に影響するのは構造体の `all_of` の中にあるときだけです。
*   [キーの制約](validation.md#the-names-of-the-members-of-a-struct)は、フィールド名やタグを含むすべてのキーに適用されます。`merge_into` は、パッチのうち値が `null` でないキーをチェックします。ここで使う `satisfies<f>` の述語は、`std::string_view` または `std::string` を引数に取ります。

```cpp
struct Survey
{
    std::vector<int> scores;
    std::map<std::string, std::string> env;
};

template <>
inline constexpr auto yyjson::annotations<Survey> = yyjson::annotate(
    yyjson::field("scores", yyjson::unique_items, yyjson::items(yyjson::minimum(0), yyjson::maximum(100))),
    yyjson::field("env", yyjson::property_names(yyjson::min_length(1))));

yyjson::read<Survey>(R"({"scores":[90,101]})");
// throws yyjson::bad_cast: the number is greater than the maximum 100 at /scores/1 (line 1, column 15, pos 14); reading an element of the value at the key "scores" of Survey
```

<a id="yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of"></a>

## コンビネータと条件 { #combinators-and-conditions }

ブール値に依存する条件については、[別のフィールドが true のときにフィールドを必須にする](validation-recipes.md#require-a-field-when-another-field-is-true)を参照してください。

1 つの値に対する制約を組み合わせたり、[フィールド間の条件](rules-conditions.md#conditions-between-fields)を表したりできます。各サブスキーマには、1 つの設定または波かっこで囲んだ設定のリストを指定します。

```cpp
template <typename... As>
struct not_ { consteval explicit not_(As... settings); };
template <typename... As>
struct if_ { consteval explicit if_(As... settings); };
template <typename... As>
struct then { consteval explicit then(As... settings); };
template <typename... As>
struct else_ { consteval explicit else_(As... settings); };
consteval auto if_then_else(if_<...> condition, then<...> then_part, else_<...> else_part);
consteval auto if_then_else(if_<...> condition, then<...> then_part);
consteval auto if_then_else(if_<...> condition, else_<...> else_part);
inline constexpr /* unspecified */ all_of;  // all_of(s0, s1, ...), up to 16 subschemas
inline constexpr /* unspecified */ any_of;
inline constexpr /* unspecified */ one_of;
```

*   `yyjson::not_(s...)` は、`s` をすべて満たす値を拒否します。
*   `yyjson::if_then_else` は `yyjson::if_` に一致すれば `yyjson::then` を、それ以外の場合は `yyjson::else_` を適用します。省略した分岐ではすべての値を受け付けます。
*   `yyjson::all_of` ではすべてのサブスキーマに、`yyjson::any_of` では少なくとも 1 つに、`yyjson::one_of` ではちょうど 1 つに一致する必要があります。
*   これらのコンビネータはフィールドまたはサブスキーマの中で使ってください。1 つのフィールドに同じコンビネータを繰り返し指定できます。
*   構造体自体の設定としても指定できます。その場合、各サブスキーマにはフィールドの JSON キーを使って [`yyjson::property("key", s...)`](api-annotations.md#yyjsonproperty) や [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired) を指定できます。`yyjson::additional_properties(false)` や `yyjson::min_properties` などのオブジェクトのキーワードも指定できます。`yyjson::value` や `yyjson::object` のフィールドにも、このようなサブスキーマを指定できます。`yyjson::transparent` や `yyjson::as_array` を指定した構造体には指定できません。
*   サブスキーマに `yyjson::field` を指定した場合や、`yyjson::required` を呼び出しの形にせずに指定した場合は、コンパイルエラーになります。

[制約の組み合わせ](rules-conditions.md#combining-constraints)と[フィールド間の条件](rules-conditions.md#conditions-between-fields)を参照してください。

`yyjson::any_of` は値に制約を設けます。制約によって値の型を選ぶには、[`yyjson::any_of_variant`](api-utilities.md#yyjsonany_of_variant-yyjsonalt) または [`yyjson::one_of_variant`](api-utilities.md#yyjsonone_of_variant) を使ってください。オブジェクトで省略したフィールドや、別のサブスキーマに含まれるサブスキーマに対しては、`yyjson::one_of` の設定と `yyjson::one_of_variant` で動作が異なります。[ちょうど 1 つの選択肢に一致する場合](rules-variants.md#exactly-one-alternative)を参照してください。

```cpp
struct Contact
{
    std::optional<std::string> email;
    std::optional<std::string> phone;
};

template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::one_of(yyjson::required("email"), yyjson::required("phone")));

yyjson::read<Contact>(R"({})");
// throws yyjson::bad_cast: the object has all the keys of none of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["email"], ["phone"]
```

## `yyjson::dependent_required`

```cpp
template <std::size_t N>
consteval auto dependent_required(std::string_view key, const std::string_view (&keys)[N]);
```

*   `yyjson::dependent_required("k", {"m", ...})` は、キー `k` があり、かつ `m` で指定したキーのいずれかが欠けているオブジェクトを拒否します。
*   `yyjson::annotate` に渡す構造体の設定で、C++26 では型のアノテーションとしても指定できます。各文字列はフィールドの JSON キーです。1 つの構造体に複数指定できます。
*   構造体の条件に含まれるサブスキーマにも指定できます。構造体を格納するフィールドでも、その構造体のキーに対して指定できます。[条件の中で使うオブジェクトのキーワード](rules-conditions.md#keywords-of-an-object-in-the-conditions)を参照してください。
*   構造体が持ち得ないキーを指定するとコンパイルエラーになります。[`yyjson::extra_keys`](api-annotations.md#yyjsonextra_keys) や [`yyjson::pattern_properties`](api-annotations.md#yyjsonpattern_properties) を指定したフィールドがない構造体で指定できるのは、フィールドのキーと `yyjson::adjacent_tag` のキーだけです。リストが空の場合、リストに同じキーを 2 回指定した場合、キー `k` 自身をそのリストに含めた場合もコンパイルエラーになります。`yyjson::transparent` または `yyjson::as_array` を指定した構造体には指定できません。
*   一連のキーのうちいずれかをオブジェクトに必須とするには、`yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit"))` のように、[`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired) を [`yyjson::one_of` または `yyjson::any_of`](#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) で組み合わせてください。

[ほかのキーを必要とするキー](rules-conditions.md#keys-that-need-other-keys)を参照してください。

## `yyjson::matches<T>`

DOM の値を `T` に変換できるかどうかをチェックします。

```cpp
template <typename T>
inline constexpr matches_t<T> matches;

template <typename T>
struct matches_t
{
    template <typename Json>
    bool operator()(const Json& json) const;
};
```

`yyjson::matches<T>` は、`yyjson::value`、`yyjson::array`、`yyjson::object` のいずれかの型のフィールドと、そのフィールドのサブスキーマに指定する設定です。ほかの型のフィールドに指定するとコンパイルエラーになります。[`yyjson::strict`](api-options.md#read-policies) を指定して `T` として読み込める値は、この制約を満たします。読み込み時に指定するポリシーのうち、この判定に影響するのは `yyjson::reject_unknown_keys` だけです。これを指定すると、`T` の読み込みで扱うすべての構造体が、自身のどのフィールドにも対応しないキーを拒否します。`yyjson::matches<T>(json)` は JSON の値がこの制約を満たすかどうかを返します。読み込み処理が呼び出した[ユーザ定義の caster](rules-casters.md#user-defined-casters) の中では、その処理の `yyjson::reject_unknown_keys` も適用します。[指定した型として読み込める DOM の値](rules-conditions.md#values-of-the-dom-that-read-as-a-type)を参照してください。

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};

auto doc = yyjson::read(R"({"x":1,"y":2})");
bool b = yyjson::matches<Point>(doc);  // -> true
```

## スキーマのメタデータ { #schema-metadata }

これらの[メタデータのアノテーション](schema-customization.md#metadata)は、生成するスキーマに型やフィールドの説明を加えます。特に、`read_only` と `write_only` は実行時にアクセスを制限したり、フィールドを省略したりしません。

```cpp
consteval explicit title(std::string_view text);
consteval explicit description(std::string_view text);
inline constexpr deprecated_t deprecated{};
inline constexpr read_only_t read_only{};
inline constexpr write_only_t write_only{};
template <typename... Ss>
consteval examples_t<...> examples(const Ss&... texts);
```

*   `yyjson::title`、`yyjson::description`、`yyjson::deprecated`、`yyjson::read_only`、`yyjson::write_only` は、それぞれ `title`、`description`、`"deprecated": true`、`"readOnly": true`、`"writeOnly": true` を生成します。
*   `yyjson::examples` は各例の JSON テキストを受け取り、`examples` を生成します。読み込み処理が例を拒否すると、`yyjson::json_schema` は `std::invalid_argument` を送出します。
*   `yyjson::annotate` の中では、構造体、列挙型、バリアント、caster を持つ型の設定として使えます。[`yyjson::field`](api-annotations.md#yyjsonfield) や [`yyjson::alt`](api-utilities.md#yyjsonany_of_variant-yyjsonalt) の選択肢の設定としても使えます。`yyjson::extra_keys` や `yyjson::pattern_properties` を指定したフィールド、またはサブスキーマの中に指定するとコンパイルエラーになります。
*   C++26 のリフレクションを使う場合は、`[[=yyjson::title("Name")]] std::string name;` のようにメンバに直接書くこともできます。各設定は、メンバのアノテーションと `yyjson::field` を合わせて 1 回だけ指定できます。重複するとコンパイルエラーになります。1 つのメンバに `yyjson::schema` と `yyjson::schema_extend` の両方を指定してもコンパイルエラーになります。
*   C++26 のリフレクションを使う場合は、`struct [[=yyjson::title("Box")]] Box` のようにクラスや列挙型の宣言に直接書くこともできます。各設定は、型のアノテーションと `yyjson::annotate` を合わせて 1 回だけ指定できます。重複するとコンパイルエラーになります。1 つの型に `yyjson::schema` と `yyjson::schema_extend` の両方を指定してもコンパイルエラーになります。

```cpp
template <>
inline constexpr auto yyjson::annotations<Price> = yyjson::annotate(
    yyjson::title("Price"), yyjson::field("legacy_code", yyjson::deprecated, yyjson::read_only),
    yyjson::field("currency", yyjson::examples(R"("USD")", R"("EUR")")));
```

## `yyjson::schema`, `yyjson::schema_extend`, `yyjson::schema_name`

[公開スキーマ名を変えずに C++ の型名を変更する方法](schema-export.md#keep-a-public-schema-name-stable)を参照してください。

これらの設定を使うと、[生成したスキーマの置き換え、拡張、名前の指定](schema-customization.md#declared-schemas)ができます。データバインディングには影響しません。

```cpp
struct schema
{
    struct directions
    {
        std::string_view read = {};
        std::string_view write = {};
    };
    consteval explicit schema(std::string_view text);
    consteval explicit schema(directions d);
};
consteval explicit schema_extend(std::string_view text);
consteval explicit schema_name(std::string_view text);
```

*   `yyjson::schema(text)` は、読み込みと書き出しの両方向で生成したスキーマを置き換えます。`yyjson::schema({.read = ..., .write = ...})` は、テキストを指定した方向ごとにスキーマを置き換えます。テキストは JSON オブジェクトまたはブール値です。
*   `yyjson::schema_extend(text)` は、生成したスキーマに JSON オブジェクトのメンバを追加します。キーが同じキーワードは、そのメンバで置き換えます。
*   フィールドに `yyjson::schema` を指定すると、生成した `default` も置き換えます。`yyjson::schema_extend` は、テキストに `default` が含まれていない限り、生成した値を保持します。
*   型、フィールド、選択肢には `yyjson::schema` または `yyjson::schema_extend` を指定できますが、両方は指定できません。これらは `yyjson::annotate` で型に指定するほか、[`yyjson::field`](api-annotations.md#yyjsonfield) や `yyjson::alt` の選択肢にも指定できます。
*   `yyjson::schema_name(text)` は、構造体、列挙型、バリアント、または caster を持つ型の `$defs` での名前を指定します。これは `yyjson::annotate` の設定です。C++26 のリフレクションを使う場合は、`struct [[=yyjson::schema_name("Box")]] Box` のように型の宣言に直接書くこともできます。名前が空の場合や `[A-Za-z0-9._-]` 以外の文字を含む場合はコンパイルエラーになります。
*   ライブラリはテキストが型に合っているかどうかをチェックしません。読み込み処理よりも広い範囲の値を受け付けるスキーマは、[保証の対象外](schema-output.md#exceptions)です。

```cpp
template <>
inline constexpr auto yyjson::annotations<Rgb> = yyjson::annotate(
    yyjson::schema_name("Rgb"), yyjson::schema(R"({"type":"string","pattern":"^#[0-9a-f]{6}$"})"));
template <>
inline constexpr auto yyjson::annotations<Theme> =
    yyjson::annotate(yyjson::field("width", yyjson::schema_extend(R"({"maximum":200})")));
```

## `yyjson::pattern_matcher<>`, `yyjson::format_checker<>`

cpp-yyjson 自体がチェックしない正規表現や形式に対応するには、これらのテンプレートを特殊化してください。

```cpp
template <typename = void>
struct pattern_matcher;  // the program specializes pattern_matcher<>
template <typename = void>
struct format_checker;   // the program specializes format_checker<>
```

*   `pattern_matcher<>` は、パターンを表す `std::string_view` から構築できます。`const` の関数呼び出し演算子は `std::string_view` を受け取り、文字列のどこかにパターンと一致する部分があるかどうかを返します。`regex` 形式では、コンストラクタが例外を送出せずに処理を終えられる文字列を受け付けます。
*   `format_checker<>` は、形式名を表す `std::string_view` から構築できます。`const` の関数呼び出し演算子は `std::string_view` を受け取り、文字列がその形式に合っているかどうかを返します。ライブラリがチェックしない形式をチェックします。
*   パターンと形式ごとに、初回のチェック時に 1 回だけエンジンを構築します。それ以降は、どのスレッドのどの読み込み処理もそのエンジンを呼び出します。
*   必要な特殊化がないまま `yyjson::pattern` または `yyjson::format_assertion` を使うとコンパイルエラーになります。

[パターンの照合](rules-formats.md#pattern-matcher)と[形式](rules-formats.md#formats)を参照してください。

## `VISITABLE_STRUCT`

構造体またはクラスのフィールドを名前で登録するマクロです。

```cpp
VISITABLE_STRUCT(Class, entry...);  // each entry: member or (member, "key")
```

登録した型では、マクロに列挙したフィールドだけが変換され、登録内容がリフレクションより優先されます。`(member, "key")` と書くと、フィールドの JSON キーが `key` になります。デフォルト初期化可能な型を対象に、グローバル名前空間のスコープでマクロを記述してください。[`VISITABLE_STRUCT`](rules-structs.md#visitable_struct) を参照してください。
