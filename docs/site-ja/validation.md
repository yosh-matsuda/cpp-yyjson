# 検証ルール { #validation-rules }

## 読み込み時のチェックとキーの扱い { #read-checks-and-key-handling }

リクエストに `int retries` フィールドがあるとします。`{"retries":}` は不正な JSON なので、パーサが `yyjson::read_error` をスローします。`{"retries":"3"}` は正しい JSON ですが、文字列で整数フィールドを初期化できないため、変換時に `yyjson::bad_cast` がスローされます。`{"retries":-1}` も拒否するには、フィールドに `yyjson::minimum(0)` を指定します。

キーの省略や未知のキーには別の規則が適用されます。デフォルトでは、キーを省略したフィールドには `T()` での値を使い、未知のキーは無視します。`yyjson::strict` はデフォルト値のないフィールドを必須にしますが、**未知のキーは引き続き受け入れます**。未知のキーを拒否するには、`yyjson::reject_unknown_keys` を追加します。

## 目的別の参照先 { #validation-topics }

| 確認したいこと | 参照先 |
| --- | --- |
| フィールドに最終的に入る値 | [未知のキーと欠落したキー](#unknown-and-missing-keys)、[重複するキー](#repeated-keys)、[optional での `null` の扱い](#null-in-a-stdoptional) |
| 呼び出しごと、または型ごとに拒否すべき入力 | [読み込みポリシー](rules-policies.md#read-policies)と[閉じた構造体](#closed-structs) |
| 値を制限する方法や 2 つのフィールドを関連付ける方法 | [制約](rules-constraints.md#constraints)、[コンビネータ](rules-conditions.md#combining-constraints)、[フィールド間の条件](rules-conditions.md#conditions-between-fields)、[JSON Schema との対応](rules-keywords.md#json-schema-keywords) |
| 出力が制約を満たすかどうか | `yyjson::validate(t)` または `yyjson::with_validation` による[書き出し前の値のチェック](rules-checks.md#checking-a-value-before-writing)。タグやキーが競合すると `std::invalid_argument` がスローされることがあります。 |
| エラー箇所を特定する方法 | [実行時の診断](rules-errors.md#error-reporting-and-diagnostics)と[コンパイルエラー](rules-errors.md#compile-errors) |

### 読み込み時のチェック項目 { #what-a-read-checks }

`yyjson::read<T>`、`read_into`、`merge_into` は構文と変換の両方をチェックします。`cast<T>` は既存のドキュメントを使うため、変換だけをチェックします。

*   **構文：** `ReadFlag` で文法の制限を緩めない限り、入力は [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259) に従う必要があります。構文エラーがあると `yyjson::read_error` がスローされます。
*   **変換：** 値は、[バリアントのタグ](rules-tags.md#tagged-variants)や宣言した制約も含め、変換先の型の[変換ルール](conversions.md#type-conversion-table)を満たす必要があります。`yyjson::bad_cast` は、問題の値の[パスと位置](rules-errors.md#conversion-errors)を示します。位置は取得できる場合に限ります。`message()` には C++ の型名が含まれないため、ユーザに表示できます。

DOM で値を検索しても、その値が C++ の型に適合するかどうかは検証されません。[キーが重複する](#repeated-keys)場合は、検索で見つかった値とキャストでフィールドに代入された値が異なることさえあります。

#### 未知のキーと欠落したキー { #unknown-and-missing-keys }

**未知のキー**とは、入力に含まれるキーのうち、構造体が認識しないものです。通常、読み込み時には無視します。未知のキーを拒否するには、[`yyjson::reject_unknown_keys`](rules-policies.md#read-policies) を渡すか、[構造体を閉じます](#closed-structs)。保持するには、パターンに一致するキーに [`yyjson::pattern_properties`](#keys-that-a-pattern-matches) を、残りのキーに [`yyjson::extra_keys`](#keys-that-no-field-names) を使います。

**キーの欠落**とは、構造体にフィールドがあるのに、入力でそのキーが省略されていることを指します。`read<T>`、`read_into`、`cast<T>` は、メンバ初期化子を反映した `T()` でのフィールドの値を使います。ただし、`yyjson::default_from<f>` があれば `f()` の戻り値を使います。`merge_into` は現在の値を保持します。特定のキーを必須にするには [`yyjson::required`](rules-fields.md#default-values-and-required-keys) を、デフォルト値のないすべてのフィールドを必須にするには `yyjson::reject_missing_keys` を使います。

#### 閉じた構造体 { #closed-structs }

**すべての**呼び出し元で未知のキーを拒否するには、構造体の [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate) に `yyjson::additional_properties(false)` を指定します。これは JSON Schema の `additionalProperties: false` に対応します。`Request` では、呼び出し元が読み込みポリシーを何も渡さなくても、`verbose` でエラーになります。

```cpp
struct Request
{
    std::string method;
    std::optional<int> id;
};

template <>
inline constexpr auto yyjson::annotations<Request> = yyjson::annotate(yyjson::additional_properties(false));

yyjson::read<Request>(R"({"method":"get","verbose":true})");
// throws: the object has a key that is not allowed at /verbose (line 1, column 27, pos 26); reading Request, which yyjson::additional_properties(false) closes
```

*   **既知のキー：** 読み込み時にはフィールド名、[タグ](rules-tags.md#tagged-variants)、[`yyjson::pattern_properties`](#keys-that-a-pattern-matches) に一致するキーを受け入れます。[スキップするフィールド](rules-fields.md#skipped-fields)のキーは予約されません。
*   **`null`：** 通常の読み込みでは、`verbose` が存在するため `{"method":"get","verbose":null}` を拒否します。`merge_into` がチェックするのは[マージ後のオブジェクト](rules-checks.md#which-values-a-merge-checks)です。パッチで値に `null` を指定したキーは、すでに削除されています。
*   **適用範囲：** `yyjson::read<T>`、`read_into`、`merge_into`、`cast<T>` はすべてこの設定を適用します。`yyjson::reject_unknown_keys` でも同じキーを拒否する場合は、閉じた構造体の診断が優先されます。構造体を閉じても、ネストした型は閉じず、シリアライズも変わりません。[ネストした構造体はフィールドで閉じる](rules-conditions.md#keywords-of-an-object-at-a-field)ことができます。
*   **その他の表現：** [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) と [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) のどちらにも `yyjson::additional_properties(false)` は指定できません。配列には `yyjson::items(false)` を使います。

`false` の代わりに制約を渡すと、`yyjson::additional_properties` の意味が変わります。追加のキーやパターン用のマップを含む[マップフィールド](rules-constraints.md#constraints-of-elements)では、値に制約を課します。構造体では、**`yyjson::property` で名前を指定していない**すべてのメンバをチェックします。これには、`property` を宣言していない通常のフィールド、追加のキー、タグが含まれます。

#### どのフィールドにも対応しないキー { #keys-that-no-field-names }

オブジェクトに固定のフィールドと、名前をあらかじめ限定しないメンバが混在する場合は、`yyjson::extra_keys` を使います。`Item` では、`name` は通常のフィールドです。色の名前は `counts` のキーになりますが、JSON には色ごとのメンバをまとめる `counts` キーはありません。フィールド、タグ、[パターン](#keys-that-a-pattern-matches)のいずれにも一致しなかったキーはすべてマップに入ります。

これは JSON Schema で `additionalProperties` の値にスキーマを指定する場合に対応します。値に制約を課すには `yyjson::additional_properties(s...)` を、キーに制約を課すには `yyjson::property_names(s...)` を使います。

```cpp
struct Item
{
    std::string name;
    std::map<std::string, int> counts;
};

template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("counts", yyjson::extra_keys, yyjson::additional_properties(yyjson::minimum(0))));

auto item = yyjson::read<Item>(R"({"name":"pen","red":2,"blue":5})");
// -> Item{"pen", {{"blue", 5}, {"red", 2}}}
auto json = yyjson::write(item);
// -> {"name":"pen","blue":5,"red":2}
yyjson::read<Item>(R"({"name":"pen","red":-1})");
// throws: the number is less than the minimum 0 at /red (line 1, column 21, pos 20); reading a member value of Item
```

##### 追加のキーの読み込みとマージ { #reading-and-merging-extra-keys }

*   `std::map<std::string, int>` や `std::unordered_map<std::string, yyjson::value>` など、文字列をキーとするマップを使います。マップの値の型が `yyjson::value` なら、どの種類の JSON 値も受け入れます。フィールドが文字列をキーとするマップでなければ、コンパイルエラーになります。
*   このフィールドには固有のキーがありません。そのため、上のフィールド `counts` には、JSON オブジェクトのメンバ `"counts"` も入ります。[スキップするフィールド](rules-fields.md#skipped-fields)のキーもマップに入ります。
*   フィールドの `yyjson::property_names` は、値より先に各キーをチェックします。エラーには、そのキーを持つメンバのパスが含まれます。
*   オブジェクト内の `null` はマップの値になります。値が `int` のマップは、マップフィールドと同様にこの値を拒否します。値が `std::optional<int>` または `yyjson::value` のマップはこの値を保持します。
*   `yyjson::read<T>` と `read_into` は、`T()` のマップにオブジェクトのキーを追加します。`merge_into` は、パッチのメンバをマップに追加します。値が `null` のメンバについては、そのキーをマップから削除します。それ以外のメンバは、マップフィールドと同様に、そのキーの値にマージします。
*   `merge_into` は、値が `null` のメンバを除き、パッチのキーと値をチェックします。マップにないキーについては、[値が存在しない場合](rules-checks.md#how-constraints-are-checked)と同様に、パッチから値を読み込みます。
*   読み込みポリシー `yyjson::reject_unknown_keys` はマップのキーを受け入れます。`yyjson::reject_duplicates` はオブジェクトに 2 回現れるキーを拒否します。
*   構造体の設定はマップのキーにも適用されます。そのため、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names` はこれらのキーもカウントやチェックの対象にします。[条件](rules-conditions.md#keywords-of-an-object-in-the-conditions)の中の `yyjson::additional_properties(false)` はこれらのキーを拒否します。

##### 追加のキーの書き出しと競合の回避 { #writing-extra-keys-and-avoiding-collisions }

*   書き出し時には、フィールドとタグの後にマップの順序でエントリを出力します。空のマップからはメンバを出力しません。通常の書き出しではマップの値を検証しません。
*   構造体のフィールドまたはタグのキーがマップにあると、書き出し時に `std::invalid_argument` がスローされます。これは、空の `std::optional` など、書き出し時に省略するフィールドにも当てはまります。`yyjson::validate` も同じ例外をスローします。メッセージは `the field of yyjson::extra_keys of Item has the key "name", which Item writes for a field or a tag` です。
*   `yyjson::extra_keys` を宣言できるフィールドは最大 1 つです。このフィールドには、上記のキーと値の制約以外の設定は指定できません。[条件](rules-conditions.md#conditions-between-fields)でこのフィールドを名前で指定することはできません。閉じた構造体、[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field)、[`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array)、`VISITABLE_STRUCT` では `yyjson::extra_keys` を使えません。これらの制限はコンパイル時に適用されます。

#### パターンに一致するキー { #keys-that-a-pattern-matches }

キーをパターンごとに別のマップに振り分けるには、`yyjson::pattern_properties("regex")` を使います。`Sensor` では、`t_` で始まるキーの値は数値、`l_` で始まるキーの値は文字列です。`x` はどちらのパターンにも一致しません。[`yyjson::extra_keys`](#keys-that-no-field-names) のマップも未知のキーを拒否するポリシーもないため、読み込み時に `x` を無視します。

この設定は JSON Schema の `patternProperties` に対応し、[パターンマッチャ](rules-formats.md#pattern-matcher)が必要です。マップの要件は `yyjson::extra_keys` と同じで、値には `yyjson::additional_properties(s...)` を、キーには `yyjson::property_names(s...)` を使います。

```cpp
struct Sensor
{
    std::string name;
    std::map<std::string, double> temperatures;
    std::map<std::string, std::string> labels;
};

template <>
inline constexpr auto yyjson::annotations<Sensor> = yyjson::annotate(
    yyjson::field("temperatures", yyjson::pattern_properties("^t_"), yyjson::additional_properties(yyjson::minimum(-50))),
    yyjson::field("labels", yyjson::pattern_properties("^l_")));

auto sensor = yyjson::read<Sensor>(R"({"name":"s1","t_in":21.5,"l_room":"lab","x":1})");
// -> Sensor{"s1", {{"t_in", 21.5}}, {{"l_room", "lab"}}}
auto json = yyjson::write(sensor);
// -> {"name":"s1","t_in":21.5,"l_room":"lab"}
yyjson::read<Sensor>(R"({"name":"s1","t_out":-60})");
// throws: the number is less than the minimum -50 at /t_out (line 1, column 22, pos 21); reading a member value of Sensor
```

##### 複数のパターンが一致する場合 { #overlapping-patterns }

**値を格納するのは 1 つのフィールドだけですが、一致するすべてのパターンで値を検証します。** 読み込み時には次の順で格納先を決めます。

1.  通常のフィールドやタグに対応するキーは、そのフィールドやタグが受け取ります。フィールドが `null` をキーの欠落として扱う場合を除き、一致するパターンでも値をチェックします。ライブラリは、宣言されたフィールドのキーとパターンの照合を型ごとに 1 回行います。
2.  それ以外の場合は、メンバの宣言順にパターンを照合し、最初に一致したパターンのマップに、呼び出し時の読み込みポリシーに従ってエントリを格納します。後から一致したパターンでも、値の制約と `yyjson::property_names` で指定したキーの制約を検証しますが、エントリのコピーは格納しません。
3.  一致しないキーは、`yyjson::extra_keys` があればそこに入ります。なければ、読み込み時に未知のキーとして扱います。

一致したパターンに対応するマップに値を格納せず、検証だけを行うときは、`yyjson::reject_missing_keys` と `yyjson::reject_null_as_missing` が適用されます。[`yyjson::one_of_variant` で一致する候補を数える](rules-variants.md#exactly-one-alternative)ときも、この 2 つのポリシーが適用されます。したがって、ネストした構造体ではデフォルト値のないフィールドのキーがすべて必要です。

##### パッチの値とオブジェクトのポリシー { #patch-values-and-object-policies }

*   `yyjson::extra_keys` と同様に、オブジェクト内の `null` はマップの値になります。値が `int` のマップはこの値を拒否します。
*   `merge_into` はパッチのメンバだけをチェックします。値が `null` のメンバについては、そのキーを持つマップからキーを削除します。それ以外のメンバは、最初に一致したパターンのマップにマージします。マップにないキーについては、[値が存在しない場合](rules-checks.md#how-constraints-are-checked)と同様に、パッチから値を読み込みます。そのキーに一致する他のパターンは、それぞれマージ後の値をチェックします。
*   [閉じた構造体](#closed-structs)と読み込みポリシー `yyjson::reject_unknown_keys` は、パターンに一致するキーを受け入れます。`yyjson::reject_duplicates` はオブジェクトに 2 回現れるキーを拒否します。
*   構造体の `yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names` は、各マップのキーをカウントやチェックの対象にします。[条件](rules-conditions.md#keywords-of-an-object-in-the-conditions)にはパターンの指定がないため、条件の中の `yyjson::additional_properties(false)` はこれらのキーを拒否します。

##### 出力順とキーの競合 { #output-order-and-conflicting-keys }

*   書き出し時には、まずフィールドとタグを、次にパターンごとのマップを宣言順に、最後に `yyjson::extra_keys` を出力します。各マップ内では、そのマップの反復順序を保ちます。通常の書き出しではパターンも値の制約もチェックしません。
*   フィールドまたはタグのキーがマップにあると、書き出し時に `std::invalid_argument` がスローされます。`yyjson::validate` も同じ例外をスローします。メッセージは `a field of yyjson::pattern_properties of Sensor has the key "name", which Sensor writes for a field or a tag` です。
*   2 つのマップに同じメンバ名がある場合も、書き出し時に `std::invalid_argument` がスローされます。メッセージは `the fields of yyjson::pattern_properties of Sensor have the key "t_in" more than once` です。2 つのうち一方が `yyjson::extra_keys` のマップの場合、メッセージは `the fields of yyjson::pattern_properties and yyjson::extra_keys of` で始まります。
*   コンパイラが許可するのは、フィールドごとに 1 つのパターン、構造体ごとに最大 64 個のパターンフィールドです。このフィールドには、上記のキーと値の制約以外の設定は指定できません。[条件](rules-conditions.md#conditions-between-fields)でこのマップフィールドを名前で指定することはできません。`yyjson::transparent`、`yyjson::as_array`、`VISITABLE_STRUCT` ではパターンフィールドを使えません。読み込みには `yyjson::pattern_matcher<>` の特殊化が必要です。

#### JSON オブジェクトのメンバ数 { #the-number-of-members-of-a-struct }

パッチで `name` と `email` のどちらを変更してもよく、空のパッチは禁止したいとします。この場合、個々のフィールドを必須にはしません。`{}` を拒否するには、`yyjson::min_properties(1)` を使います。メンバ数には未知のキーを持つメンバも含まれるため、宣言したキーだけを許可する場合は、構造体も閉じます。上限は `yyjson::max_properties(n)` で指定します。これらの設定は JSON Schema の `minProperties` と `maxProperties` に対応します。

```cpp
struct Patch
{
    std::optional<std::string> name;
    std::optional<std::string> email;
};

template <>
inline constexpr auto yyjson::annotations<Patch> = yyjson::annotate(yyjson::min_properties(1));

yyjson::read<Patch>("{}");
// throws: the object has fewer properties than the minimum 1 (line 1, column 1, pos 0); reading Patch
```

*   これらの設定は `yyjson::additional_properties(false)` と同様に型の一部です。`yyjson::read<T>`、`read_into`、`merge_into`、`cast<T>` は、読み込みポリシーの有無にかかわらず、この設定を適用します。
*   マップの[要素数に関するキーワード](rules-checks.md#how-constraints-are-checked)と同様に、JSON オブジェクトのメンバを数えます。未知のキー、[タグ](rules-tags.md#tagged-variants)のキー、値が `null` のメンバも数え、重複するキーは出現するたびに数えます。
*   [ユーザ定義の caster](rules-constraints.md#values-that-a-caster-reads) がある構造体にも指定できます。この場合は caster が読み込む JSON オブジェクトのメンバを数えます。
*   `merge_into` は[マージ後のオブジェクト](rules-checks.md#how-constraints-are-checked)のメンバを数えます。そのため、パッチに指定がなくても構造体が書き出すフィールドは数え、値が `null` のメンバは数えません。
*   エラーにはオブジェクトのパスが含まれます。構造体が閉じているか、読み込みポリシーが指定されているためにキーも拒否される場合は、キーのエラーが優先されます。
*   最小値が最大値を超えるとコンパイルエラーになります。[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) または [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体にはどちらの設定も指定できません。
*   書き出し時にはメンバ数をチェックしません。読み込み時にメンバを数えるため、`yyjson::min_properties` を指定した構造体は、`yyjson::emit_defaults` と同様に、値が[デフォルト値](rules-fields.md#default-values-and-required-keys)と等しいフィールドをすべて書き出します。空の `std::optional` と、値が[番兵値](rules-fields.md#default-values-and-required-keys)と等しいフィールドは書き出しません。構造体の `yyjson::all_of` の中に `yyjson::min_properties` を指定しても同じ効果があります。他の[条件](rules-conditions.md#keywords-of-an-object-in-the-conditions)の中や[フィールド](rules-conditions.md#keywords-of-an-object-at-a-field)に指定しても、書き出しは変わりません。

#### JSON のキー名 { #the-names-of-the-members-of-a-struct }

`yyjson::property_names(s...)` は、[マップ](rules-constraints.md#constraints-of-elements)の場合と同様に、入力のすべてのキーに[文字列の制約](rules-constraints.md#constraints)を適用します。これは JSON Schema の `propertyNames` に対応します。`Server` の読み込みでは通常 `timeout` を無視しますが、この例ではキー自体が 4 文字の上限を超えています。

```cpp
struct Server
{
    std::string host;
    int port = 0;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(yyjson::property_names(yyjson::max_length(4)));

yyjson::read<Server>(R"({"host":"a","port":80,"timeout":5})");
// throws: the key is longer than the maximum length 4 at /timeout (line 1, column 33, pos 32); reading a key of Server
```

*   この設定は `yyjson::additional_properties(false)` と同様に型の一部です。`yyjson::read<T>`、`read_into`、`merge_into`、`cast<T>` は、読み込みポリシーの有無にかかわらず、この設定を適用します。
*   JSON オブジェクトの各キーをチェックします。対象は [`yyjson::rename`](rules-fields.md#json-keys) 適用後のフィールドのキー、未知のキー、[タグ](rules-tags.md#tagged-variants)のキーで、重複するキーは出現するたびにチェックします。キーが欠落しているフィールドはチェックしません。
*   `merge_into` は[マージ後のオブジェクト](rules-checks.md#how-constraints-are-checked)の各キーをチェックします。パッチで値が `null` のキーはこのオブジェクトに含まれません。
*   エラーには、制約に違反したキーを持つメンバのパスが含まれます。違反したキーが複数ある場合は、最初のキーについてエラーを報告します。閉じた構造体や読み込みポリシーの規則でもキーが拒否される場合は、キーの拒否に関するエラーが優先されます。[メンバ数](#the-number-of-members-of-a-struct)のエラーよりも、メンバ名のエラーが優先されます。
*   [`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) または [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体には、`yyjson::property_names` を指定できません。この設定を 2 回指定するとコンパイルエラーになります。
*   書き出し時にはキーをチェックしません。

#### 重複するキー { #repeated-keys }

DOM ドキュメントは、同じキーが何度現れてもすべて入力順に保持します。`operator[]`、`find`、`contains` は最初に一致するメンバを検索します。**型を指定した変換では、最初に一致するメンバを使う保証はありません。** 次の点は未規定です。

*   構造体のフィールドまたはマップの要素に値を与えるメンバ
*   [タグ付きバリアント](rules-tags.md#tagged-variants) の選択肢を指定するメンバ
*   `merge_into` が適用するメンバとその順序

フィールドには、いずれか 1 つのメンバの値が入ります。`merge_into` では、複数のメンバの値を順にマージした結果が入ることがあります。

重複するキーを拒否するには、[読み込みポリシー](rules-policies.md#read-policies) `yyjson::reject_duplicates` を指定します。

#### `std::optional` での `null` の扱い { #null-in-a-stdoptional }

オブジェクトの `std::optional<U>` 型のフィールドでは、キーの省略と `null` が同じ意味になるとは限りません。`U` が `null` を読み込める場合、内側の値が空でも、optional 自体は値を保持していることがあります。それ以外の場合、`read<T>`、`read_into`、`cast<T>` は通常 `null` をキーの省略として扱います。[マージパッチ](#null-in-a-merge-patch)には別のルールがあります。

| `U` | フィールドの値が `null` の場合 |
| --- | --- |
| `std::shared_ptr` または `std::unique_ptr` | optional は空のポインタを保持します。 |
| `yyjson::nullable<V>`、`std::variant<std::monostate, V>`、`std::nullptr_t`、`std::optional<V>` など、`null` を読み込めるその他の型 | optional は、`U` が `null` から読み込んだ値（空の `yyjson::nullable`、`std::monostate`、`nullptr`、`std::nullopt`）を保持します。 |
| `null` を受け取る可能性のある[ユーザ定義の caster](rules-casters.md#user-defined-casters)（パラメータが `null` を読み込める translator、または `json_view` か JSON 値を受け取る `from_json`）を持つ型 | optional は、caster が `null` から読み込んだ値を保持します。 |
| `int` や、translator が `int` を受け取る型など、上記以外の型 | キーを省略した場合と同じです。フィールドは `T()` での値を保持するか、`yyjson::default_from<f>` の値を受け取ります。 |

デフォルトメンバ初期化子で別の値を指定していない限り、`T()` でのフィールドの値は `std::nullopt` です。[読み込みポリシー](rules-policies.md#read-policies) `yyjson::reject_null_as_missing` は、通常ならキーの省略と同じ扱いになる `null` を拒否します。

配列の途中で要素を省略すると、後続の要素の位置がずれます。[`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) で位置が固定されたフィールドでは、省略を表すために `null` を使うことはできません。このような `null` は、ポリシーを指定しなくても読み込み時に拒否されます。`null` を保持できるフィールドでは、値として読み込めます。

オブジェクトのフィールドが `null` をキーの欠落として扱い、かつ `yyjson::default_from<f>` を指定している場合、`null` を受け入れるたびに `f()` の結果をフィールドに代入します。これは、重複するメンバにも、その optional を包む透過的な構造体にも当てはまります。

##### キーの欠落、null、値ありの区別を保つ { #preserving-absent-null-and-present-values }

`std::optional<yyjson::nullable<V>>` または `std::optional<std::shared_ptr<V>>` を使い、デフォルトでは外側の optional を空にします。外側の optional は、キーが存在したかどうかを記録します。内側の値は、キーの値が `null` だったかどうかを記録します。書き出し時には、値を持たない optional は省略しますが、空の `yyjson::nullable`、空のポインタ、`std::monostate` に対しては `null` を出力します。

```cpp
struct Patch
{
    std::optional<yyjson::nullable<int>> limit;
};

auto a = yyjson::read<Patch>(R"({})");              // a.limit is std::nullopt
auto b = yyjson::read<Patch>(R"({"limit":null})");  // b.limit holds an empty yyjson::nullable
yyjson::write(a);  // {}
yyjson::write(b);  // {"limit":null}
```

`std::optional` を使わない場合、`yyjson::nullable<V>`、`std::shared_ptr<V>`、`std::variant<std::monostate, V>` のいずれかの型のフィールドでは、`null` とキーの欠落を区別できません。デフォルトメンバ初期化子で別の値を指定していない限り、どちらの場合もフィールドは空になるか、`std::monostate` が入ります。`yyjson::nullable<V>` のフィールドでキーが欠落していると、`V` のフィールドと同様に `T()` での値を保持し、`yyjson::reject_missing_keys` はそのキーの欠落を拒否します。

`std::optional` ではなく、かつ `null` を読み込めないフィールドに `null` があると、`yyjson::read<T>`、`read_into`、`cast<T>` は `yyjson::bad_cast` をスローします。例えば、`int retries = 3;` に対して `{"retries":null}` を指定すると、`expected an integer, got null at /retries (line 1, column 12, pos 11); reading int` と報告されます。

##### マージパッチでの null の扱い { #null-in-a-merge-patch }

パッチでキーが省略されている場合、`merge_into` は現在の値を保持します。パッチで値に `null` を指定すると、対応するフィールドはデフォルト値に戻ります。どのフィールドでも、`yyjson::default_from<f>` があれば `f()` の結果に、それ以外は `T()` での値になります。必須キーを削除すると、[マージ後のオブジェクト](rules-checks.md#which-values-a-merge-checks)にそのキーがないため、`yyjson::bad_cast` がスローされます。`T` が構造体の場合は、パッチが `null` だけのときにも `yyjson::bad_cast` がスローされます。

##### オブジェクトのフィールド以外での optional の扱い { #optionals-outside-object-fields }

ルート、シーケンスコンテナの要素、マップの値として使う `std::optional<U>` は、`null` を `std::nullopt` として読み込みます。ただし、`U` が `std::shared_ptr` または `std::unique_ptr` の場合は、代わりに optional が空のポインタを保持します。

[`as_array` を指定した構造体](rules-fields.md#a-struct-as-a-json-array)で位置が固定された要素は、コンテナの要素ではなく構造体のフィールドです。例えば、固定位置の `std::optional<int>` は、読み込みポリシーを指定しなくても `null` を拒否します。

[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) を指定した構造体は、そのフィールドとして読み込まれます。このフィールドが `std::optional<U>` で、`U` がポインタではないとします。この構造体が別の構造体のフィールドである場合、そのフィールドには `std::optional` フィールドのルールが適用されます。
