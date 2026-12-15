# 制約の組み合わせとフィールド間の依存関係 { #combining-constraints-and-fields }

## 制約を組み合わせる { #combining-constraints }

1 つ以上の規則を満たせばよい場合は `any_of` を、ちょうど 1 つの規則を満たす必要がある場合は `one_of` を使います。`Server` では、ワーカー数が `6` だと 2 と 3 の**両方**で割り切れるため、`one_of` を満たしません。`ratio` フィールドは、`[0,1]` の範囲内の任意の数値か、特別な値 `-1` を受け入れます。

各オペランドは*サブスキーマ*で、設定のリストを波かっこで囲むか、単一の設定を波かっこなしで指定します。サブスキーマでは、値やその要素に制約を指定したり、別のコンビネータをネストしたりできます。次の 5 つの設定は、JSON Schema の `not`、`if`/`then`/`else`、`allOf`、`anyOf`、`oneOf` に対応します。

| 設定 | 拒否する値 | メッセージ |
| --- | --- | --- |
| `yyjson::not_(s...)` | `s` のすべての設定を満たす値 | `the value satisfies the subschema of not` |
| `yyjson::if_then_else(yyjson::if_(a...), yyjson::then(b...), yyjson::else_(c...))` | `a` を満たして `b` を満たさない値、または `a` と `c` のどちらも満たさない値 | `the value satisfies if and not then` または `the value satisfies neither if nor else` |
| `yyjson::all_of(s...)` | 満たさないサブスキーマがある値 | `the value does not satisfy all the subschemas of allOf` |
| `yyjson::any_of(s...)` | どのサブスキーマも満たさない値 | `the value satisfies none of the subschemas of anyOf` |
| `yyjson::one_of(s...)` | どのサブスキーマも満たさない値、または複数のサブスキーマを満たす値 | `the value satisfies none of the subschemas of oneOf` または `the value satisfies more than one subschema of oneOf` |

```cpp
struct Server
{
    int port = 80;
    int workers = 1;
    double ratio = 0;
};
template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::field("port", yyjson::if_then_else(yyjson::if_(yyjson::minimum(1024)), yyjson::then(yyjson::maximum(49151)),
                                               yyjson::else_(yyjson::enum_(80, 443)))),
    yyjson::field("workers", yyjson::not_(yyjson::const_(0)),
                  yyjson::one_of(yyjson::multiple_of(2), yyjson::multiple_of(3))),
    yyjson::field("ratio", yyjson::any_of({yyjson::minimum(0), yyjson::maximum(1)}, yyjson::const_(-1))));

yyjson::read<Server>(R"({"port":81})");
// throws: the value satisfies neither if nor else at /port (line 1, column 9, pos 8); reading the key "port" of Server
yyjson::read<Server>(R"({"workers":6})");
// throws: the value satisfies more than one subschema of oneOf at /workers (line 1, column 12, pos 11); reading the key "workers" of Server
yyjson::read<Server>(R"({"ratio":2})");
// throws: the value satisfies none of the subschemas of anyOf at /ratio (line 1, column 10, pos 9); reading the key "ratio" of Server
```

*   `yyjson::if_then_else` では `yyjson::then` または `yyjson::else_` を省略できます。省略した部分はすべての値を受け入れます。
*   フィールドには各コンビネータを複数回指定でき、指定したものがすべて適用されます。エラーはコンビネータを適用した値の位置で報告されます。
*   `yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` には、最大 16 個のサブスキーマを指定できます。

## DOM 値の変換可否を判定する { #values-of-the-dom-that-read-as-a-type }

`Scene` は各図形を DOM の値として保持しますが、`Point` として読み込める図形が少なくとも 1 つ必要です。JSON Schema の `$ref` と同じように `yyjson::value`、`yyjson::array`、`yyjson::object` を既存の型に照らして検証するには、`yyjson::contains` またはコンビネータの中で `yyjson::matches<T>` を使います。

この検証には [`yyjson::strict`](rules-policies.md#read-policies) を使います。外側の呼び出しのポリシーのうち、検証に影響するのは `yyjson::reject_unknown_keys` だけで、`T` の一部として読み込む各構造体にも適用されます。`matches` 制約を満たさない場合、`the value does not satisfy matches` と報告され、外側の `contains` は一致する要素がないと報告することがあります。

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};
template <>
inline constexpr auto yyjson::annotations<Point> =
    yyjson::annotate(yyjson::field("x", yyjson::required), yyjson::field("y", yyjson::required));

struct Scene
{
    std::vector<yyjson::value> shapes;
};
template <>
inline constexpr auto yyjson::annotations<Scene> =
    yyjson::annotate(yyjson::field("shapes", yyjson::contains(yyjson::matches<Point>)));

yyjson::read<Scene>(R"({"shapes":[1,{"x":1,"y":2}]})");  // -> accepted
yyjson::read<Scene>(R"({"shapes":[1,{"x":1}]})");
// throws: the array has no item that satisfies contains at /shapes (line 1, column 11, pos 10); reading the key "shapes" of Scene

auto doc = yyjson::read(R"({"x":1,"y":2})");
bool b = yyjson::matches<Point>(doc);  // -> true
```

*   `yyjson::matches<T>(json)` は、JSON の値を `T` として読み込めるかどうかを返します。
*   `bool`、`std::nullptr_t`、数値、文字列、DOM の型では、値の種類で判定します。ほかの型の場合、ライブラリは `yyjson::strict` を適用して値を `T` に読み込み、その後破棄します。
*   `yyjson::strict` は未知のキーを拒否しません。そのため、`yyjson::matches<Point>` は `{"x":1,"y":2,"z":3}` を受け入れます。この値を拒否するには、`Point` にポリシー `yyjson::reject_unknown_keys` を指定するか、`Point` を[閉じた構造体](validation.md#closed-structs)にするか、外側の読み込みに `yyjson::reject_unknown_keys` を指定します。
*   この節の冒頭に挙げた DOM 型以外のフィールドに `yyjson::matches<T>` を指定するとコンパイルエラーになります。

## フィールド間の条件 { #conditions-between-fields }

`Contact` には名前と ID の少なくとも一方が必要です。メールアドレスと電話番号はどちらか一方だけを指定する必要があります。`Shipment` では、郵送の場合に空でない住所が必要です。読み込み時に複数のキーをまとめて判定できるように、こうした条件は構造体に指定します。

構造体には `yyjson::not_`、`yyjson::if_then_else`、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` を指定できます。サブスキーマ内では、**値**と**キーの有無**を区別します。

*   `yyjson::property("key", s...)` は、JSON Schema の `properties` と同様に、**キーが存在する場合**に値を制約します。
*   `yyjson::required("key", ...)` は、JSON Schema の `required` と同様に、列挙したキーを必須にします。

```cpp
struct Contact
{
    std::optional<std::string> name;
    std::optional<int> id;
    std::optional<std::string> email;
    std::optional<std::string> phone;
};
template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::any_of(yyjson::required("name"), yyjson::required("id")),
                     yyjson::one_of(yyjson::required("email"), yyjson::required("phone")));

struct Shipment
{
    std::string method;
    std::optional<std::string> address;
};
template <>
inline constexpr auto yyjson::annotations<Shipment> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("method", yyjson::const_("post"))),
    yyjson::then(yyjson::required("address"), yyjson::property("address", yyjson::min_length(1)))));

yyjson::read<Contact>(R"({"email":"a@example.com"})");
// throws: the object has all the keys of none of ["name"], ["id"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["name"], ["id"]
yyjson::read<Contact>(R"({"id":1,"email":"a","phone":"1"})");
// throws: the object has all the keys of more than one of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact with all the keys of more than one of ["email"], ["phone"]
yyjson::read<Shipment>(R"({"method":"post"})");
// throws: the required key "address" is missing (line 1, column 1, pos 0); reading the key "address" of Shipment, which yyjson::if_then_else requires
yyjson::read<Shipment>(R"({"method":"post","address":""})");
// throws: the value satisfies if and not then at /address (line 1, column 28, pos 27); reading the key "address" of Shipment
```

*   キーは、[`yyjson::rename`](rules-fields.md#json-keys) 適用後のメンバの JSON キーです。
*   `T()` にデフォルト値があっても、キーが存在することにはなりません。`yyjson::nullable`、ポインタ、`std::monostate` を含む `std::variant` などのフィールドでは、`null` を表現できるため、入力でこの値を明示するとキーが存在するとみなします。ほかの種類の JSON 値に対するキーワードはこの `null` を受け入れますが、`yyjson::const_`、`yyjson::enum_`、コンビネータは拒否することがあります。[`null` を省略として扱う](validation.md#null-in-a-stdoptional) optional では、ここでもキーが欠落しているものとして扱います。
*   `yyjson::required` を伴わない `yyjson::property` は、指定したキーがないオブジェクトも受け入れます。そのため、`yyjson::not_(yyjson::property("a", yyjson::minimum(5)))` は `{}` を拒否します。指定したキーがあり、その値が下限の制約を満たすオブジェクトだけを拒否するには、サブスキーマに `yyjson::required("a")` を追加します。
*   `yyjson::one_of` または `yyjson::any_of` の各サブスキーマを、それぞれ 1 つの `yyjson::required("key", ...)` だけで構成できます。この場合、上の例のように、補足情報には各サブスキーマのキーが指定順に示されます。
*   `read_into` は読み込むテキストのキーを検証します。
*   `merge_into` は[マージ後のオブジェクト](rules-checks.md#how-constraints-are-checked)で条件を検証します。つまり、パッチで省略したフィールドのうち `yyjson::write` が出力するものはすべてマージ後のオブジェクトに残ります。パッチで `null` を指定したメンバは残りません。条件内のキーワードは、こうして保持したフィールドを `yyjson::write` が書き出すときの値で検証します。したがって、`yyjson::min_items` は保持した `std::set` の要素を数えます。
*   条件のエラーは構造体の位置で報告され、パスは空です。メンバの値のエラーはそのメンバの位置で報告されます。
*   `yyjson::value` または `yyjson::object` のフィールドでも、そのオブジェクトのメンバに同様の条件を指定できます。JSON Schema と同様に、オブジェクト以外の値はこれらの条件を満たします。
*   サブスキーマ内で `yyjson::field` を指定したり、`yyjson::required` を呼び出しの形にせずに指定したりするとコンパイルエラーになります。`yyjson::property` には `yyjson::rename`、`yyjson::skip`、`yyjson::adjacent_tag`、デフォルト値、`yyjson::emit_defaults` を指定できません。これらはメンバの設定であり、サブスキーマの外で `yyjson::field` に指定します。

### キー間の依存関係 { #keys-that-need-other-keys }

無条件にキーを必須にするには `required` を使います。あるキーが存在する場合に限って別のキーを必須にするには `dependent_required` を使います。キーのグループを複数用意して、その中から選択するには `one_of` または `any_of` を使います。

*   構造体に `yyjson::required("id", "name")` を指定すると、オブジェクトに `id` と `name` の両方のキーが必要になります。これは JSON Schema のキーワード `required` に対応し、`yyjson::field("id", yyjson::required)` と `yyjson::field("name", yyjson::required)` を指定するのと同じです。
*   `yyjson::dependent_required("card", {"address", "postal"})` を指定すると、キー `card` があるオブジェクトには、キー `address` と `postal` も必要になります。これは JSON Schema のキーワード `dependentRequired` に対応し、`yyjson::if_then_else(yyjson::if_(yyjson::required("card")), yyjson::then(yyjson::required("address", "postal")))` を指定するのと同じです。
*   `yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit"))` を指定すると、オブジェクトにすべてのキーがそろっているグループが、ちょうど 1 つ必要になります。`yyjson::any_of` に `yyjson::required` を指定した場合は、すべてのキーがそろっているグループが 1 つ以上必要です。

```cpp
struct Measure
{
    std::optional<std::string> env;
    std::optional<double> value;
    std::optional<std::string> unit;
};
template <>
inline constexpr auto yyjson::annotations<Measure> =
    yyjson::annotate(yyjson::one_of(yyjson::required("env"), yyjson::required("value", "unit")));

struct Billing
{
    std::optional<std::string> card;
    std::optional<std::string> address;
    std::optional<std::string> postal;
};
template <>
inline constexpr auto yyjson::annotations<Billing> =
    yyjson::annotate(yyjson::dependent_required("card", {"address", "postal"}));

yyjson::read<Measure>(R"({"value":1})");
// throws: the object has all the keys of none of ["env"], ["value", "unit"] (line 1, column 1, pos 0); reading Measure without all the keys of one of ["env"], ["value", "unit"]
yyjson::read<Measure>(R"({"env":"a","value":1,"unit":"m"})");
// throws: the object has all the keys of more than one of ["env"], ["value", "unit"] (line 1, column 1, pos 0); reading Measure with all the keys of more than one of ["env"], ["value", "unit"]
yyjson::read<Billing>(R"({"card":"c","postal":"1"})");
// throws: the object has "card" but does not have all required keys ["address", "postal"] (line 1, column 1, pos 0); reading the key "address" of Billing, which yyjson::dependent_required requires
```

*   文字列には、[`yyjson::property`](#keywords-of-an-object-at-a-field) と同様に、構造体が書き出せるキーを指定します。該当するのは、[`yyjson::rename`](rules-fields.md#json-keys) 適用後のフィールドの JSON キーと、タグのキーです。`yyjson::extra_keys` または `yyjson::pattern_properties` のフィールドがある構造体は、任意のキーを書き出せます。書き出せないキーを表す文字列を指定するとコンパイルエラーになります。[スキップするフィールド](rules-fields.md#skipped-fields)にはキーがありません。
*   `read_into` と `merge_into` にも同じ[キーの有無の判定規則](#conditions-between-fields)が適用されます。例えば、新規に読み込むとき、`null` は `std::optional<int>` フィールドではキーの欠落とみなしますが、`yyjson::nullable<int>` ではキーが存在するとみなします。
*   `yyjson::any_of` に `yyjson::required` を指定してどのグループのキーもそろわない場合、補足情報は `yyjson::one_of` の場合と同じです。補足情報にはグループが指定順に示されます。
*   構造体には、これらの設定やほかの条件を複数指定できます。オブジェクトはそのすべてを満たす必要があります。読み込み時には、キー、メンバ数、フィールドの値を検証した後、`yyjson::annotate` で指定した順にこれらを検証します。
*   キーのリストが空だとコンパイルエラーになります。1 つのリストまたは 1 つの `yyjson::required` に同じキーを 2 回指定した場合や、`yyjson::dependent_required` で条件となるキーを必須キーのリストに含めた場合も同様です。2 つのグループでキーを共有することはできます。
*   構造体またはその `yyjson::all_of` 内で、デフォルト値のあるフィールドのキーに `yyjson::required("key", ...)` を指定すると、`yyjson::field("member", yyjson::required, yyjson::default_)` と同様にコンパイルエラーになります。
*   [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) または [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体には、これらの設定をどれも指定できません。[条件ごとにオブジェクトを制約する](#keywords-of-an-object-in-the-conditions)に示すとおり、条件のサブスキーマには指定できます。
*   通常の書き出しでは、キー間の依存関係を強制しません。条件でキーが必須になっていても[デフォルト値](rules-fields.md#default-values-and-required-keys)を省略し、読み込みに失敗する JSON を生成することがあります。値がある場合に限りその値を出力するには、明示的なデフォルト値のない `std::optional` を使います。通常のデフォルト値を宣言している場合にキーを残すには、`yyjson::emit_defaults` を使います。[番兵値](rules-fields.md#sentinel-defaults)はオブジェクトから常に省略されます。

### 条件ごとにオブジェクトを制約する { #keywords-of-an-object-in-the-conditions }

`Shape` で円を表す場合、`r` は必須で、`w` は指定できません。ほかの図形のメンバ数は最大 2 です。特定の分岐が適用されるときだけキーやその数を制限するには、その分岐内で `yyjson::additional_properties(false)`、`yyjson::min_properties(n)`、`yyjson::max_properties(n)` または `yyjson::property_names(s...)` を使います。

```cpp
struct Shape
{
    std::optional<std::string> kind;
    std::optional<double> r;
    std::optional<double> w;
};
template <>
inline constexpr auto yyjson::annotations<Shape> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::required("kind"), yyjson::property("kind", yyjson::const_("circle"))),
    yyjson::then(yyjson::property("kind"), yyjson::property("r"), yyjson::required("r"), yyjson::additional_properties(false)),
    yyjson::else_(yyjson::max_properties(2))));

yyjson::read<Shape>(R"({"kind":"circle","r":1,"w":2})");
// throws: the value satisfies if and not then at /w (line 1, column 28, pos 27); reading Shape in yyjson::if_then_else
yyjson::read<Shape>(R"({"kind":"square","r":1,"w":2})");
// throws: the value satisfies neither if nor else (line 1, column 1, pos 0); reading Shape in yyjson::if_then_else
```

*   サブスキーマ内の `yyjson::additional_properties(false)` が受け入れるのは、同じサブスキーマ内で `yyjson::property` に指定したキーと[タグ](rules-tags.md#tagged-variants)のキーだけです。設定を伴わない `yyjson::property("key")` はキーを指定するだけで、そのキーにほかの条件を課しません。JSON Schema と同様に、`yyjson::required("key")` でキーを必須にしても、`yyjson::additional_properties(false)` が受け入れるキーには追加されません。このため、例では `yyjson::property("r")` と `yyjson::required("r")` を一緒に指定しています。
*   構造体の `yyjson::all_of` 内で `yyjson::additional_properties(false)` を使うサブスキーマでは、構造体で必須の各キーを `yyjson::property` で指定する必要があります。必須のキーは、構造体またはその `yyjson::all_of` 内の `yyjson::required("key", ...)` と、`yyjson::field("member", yyjson::required)` で決まります。この要件を満たさないサブスキーマは、どのオブジェクトも条件を満たせないためコンパイルエラーになります。
*   個数のキーワードは、[構造体](validation.md#the-number-of-members-of-a-struct)に指定した場合と同様に JSON オブジェクトのメンバを数えます。`yyjson::property_names` は、[構造体](validation.md#the-names-of-the-members-of-a-struct)に指定した場合と同様にオブジェクトの各キーを検証します。
*   `merge_into` は、ほかの条件と同様に[マージ後のオブジェクト](rules-checks.md#how-constraints-are-checked)のメンバを使います。
*   サブスキーマでは最初にキーを検証し、`yyjson::additional_properties(false)`、`yyjson::property_names`、メンバ数の順に確認します。その後、フィールドとサブスキーマ内のほかの条件を検証します。
*   メッセージにはコンビネータのキーワードが、補足情報には構造体のコンビネータが示されます。キーのエラーには、そのキーを持つメンバのパスが付きます。ほかのエラーにはオブジェクトのパスが付きます。

### フィールドごとにオブジェクトを制約する { #keywords-of-an-object-at-a-field }

同じ型でもフィールドによって要件が異なる場合は、その型を使う箇所に規則を指定します。`Path` では、`start` が受け入れるキーは `x` だけで、`start` が存在する場合はこのキーが必須です。`points` の各要素にはメンバが少なくとも 1 つ必要です。どちらの制限も、ほかの箇所で使う `Point` 型には影響しません。

構造体を保持するフィールド、要素、マップの値、`std::variant` の候補には、`yyjson::additional_properties(false)`、`yyjson::min_properties(n)`、`yyjson::max_properties(n)`、`yyjson::property_names(s...)`、`yyjson::property("key", s...)`、`yyjson::required("key", ...)`、`yyjson::dependent_required`、およびこれらを組み合わせたコンビネータを指定できます。

```cpp
struct Point
{
    std::optional<int> x;
    std::optional<int> y;
};
struct Path
{
    std::optional<Point> start;
    std::vector<Point> points;
};
template <>
inline constexpr auto yyjson::annotations<Path> = yyjson::annotate(
    yyjson::field("start", yyjson::property("x"), yyjson::required("x"), yyjson::additional_properties(false)),
    yyjson::field("points", yyjson::items(yyjson::min_properties(1))));

yyjson::read<Path>(R"({"start":{"x":1,"y":2}})");
// throws: the object has a key that additionalProperties does not allow at /start (line 1, column 10, pos 9); reading the key "start" of Path
yyjson::read<Path>(R"({"points":[{"x":1},{}]})");
// throws: the object has fewer properties than the minimum 1 at /points/1 (line 1, column 20, pos 19); reading an element of the value at the key "points" of Path
```

### 規則で指定できるキー { #which-keys-can-a-rule-name }

`yyjson::property`、`yyjson::required("key", ...)`、`yyjson::dependent_required` が参照するのは **JSON キー**です。読み込み時は入力オブジェクトを検証し、`yyjson::validate` は書き出し時に生成されるオブジェクトを検証します。型が書き出せないキーを指定するとコンパイルエラーになります。

*   構造体には、フィールドの JSON キー（名前を変更した場合は変更後のキー）または[隣接タグ](rules-tags.md#adjacent-tag)のキーを指定します。[`extra_keys`](validation.md#keys-that-no-field-names) または [`pattern_properties`](validation.md#keys-that-a-pattern-matches) のある構造体は、任意のキーを書き出せます。
*   `std::variant` では、構造体の候補がすべてそのキーを書き出せる必要があります。バリアントの規則では、その[内部タグ](rules-tags.md#internal-tag)も指定できます。構造体自体の `yyjson::annotate` 内の規則は、外側のバリアントが付けるタグに依存できません。

### 規則の適用箇所 { #where-to-apply-the-rule }

*   `yyjson::property` に指定できるのは、キーに対応する値を制約するキーワードだけです。その引数に `yyjson::field` や、`yyjson::rename`、`yyjson::skip`、`yyjson::adjacent_tag`、`yyjson::default_`、`yyjson::default_from`、`yyjson::emit_defaults` などのフィールド設定を渡すとコンパイルエラーになります。フィールドの設定は構造体の `yyjson::annotate` 内で指定します。
*   `yyjson::field("start", yyjson::required, yyjson::required("x"))` の 2 つの設定は、それぞれ別のオブジェクトに適用されます。`yyjson::required` は `Path` のキー `"start"` を必須にします。`yyjson::required("x")` は `"start"` のオブジェクトのキー `"x"` を必須にします。
*   `yyjson::additional_properties(false)` を使うとき、`yyjson::required` だけで指定し、`yyjson::property` で指定していないキーがあるとコンパイルエラーになります。両方の条件を満たすオブジェクトがないためです。
*   オブジェクトにキーがあるかどうかは、[フィールド間の条件](#conditions-between-fields)と同じ規則で判定します。`read_into` は読み込むキーを検証します。`merge_into` は構造体の[マージ後のオブジェクト](rules-checks.md#how-constraints-are-checked)を、マージ後の値で検証します。
*   エラーには構造体のパスが付きます。メッセージにはキーではなく、検証に失敗したキーワードが示されます。
*   構造体を使う位置にこうした設定がなければ、従来どおりに読み込みます。設定がある場合は、読み込み時に設定の検証が済むまで構造体の JSON オブジェクトを保持します。
*   構造体を保持しないフィールドに `yyjson::additional_properties(false)` を指定するとコンパイルエラーになります。[caster が読み込む型](rules-constraints.md#values-that-a-caster-reads)は例外です。マップには、値の設定を伴う `yyjson::additional_properties(s...)` を指定できます。
