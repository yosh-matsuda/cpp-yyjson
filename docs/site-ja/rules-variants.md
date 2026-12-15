# バリアントの候補選択 { #variant-selection }

## タグなしバリアント { #untagged-variants }

[タグ付きバリアント](rules-tags.md#tagged-variants) のように JSON オブジェクトのメンバで候補を指定する場合を除き、`std::variant` の読み込みでは候補を順に試します。

数値、文字列、真偽値、配列、`null` の場合は、テンプレート引数の順に見て、値を受け付ける最初の候補を選びます。オブジェクトの場合は、[後述のとおり](#how-object-keys-affect-selection)、一致する構造体を優先することがあります。

`read<T>` と DOM の `cast<T>` は、数値から `std::vector<double>` への変換など、不可能な変換は試しません。ユーザ定義の `from_json` は常に試行の対象です。ほかにも試せる候補があれば、次の場合にはメンバや要素を変換する前に候補を除外することがあります。

*   `int` 型のフィールドに文字列が指定されているなど、JSON 値の種類が構造体の対応するフィールドに合わない場合
*   要素数がタプルや `std::array` の要素数と一致しない場合
*   入力配列が範囲の[固定容量](conversions.md#values-that-do-not-convert)を超える場合

ある候補で `yyjson::bad_cast` 例外が発生すると、次の候補を試します。`std::bad_alloc` や独自の例外を含め、それ以外の例外は呼び出し元に伝わります。

### どの候補にも一致しない場合 { #when-no-alternative-matches }

読み込み時に、`no alternative accepts the value` というメッセージを伴う `yyjson::bad_cast` 例外が発生します。`what()` はバリアントの位置を示し、その後にテンプレート引数の順で理由を列挙します。例えば、`Point` に `int x` というメンバがあるとします。`{"x":"a"}` を `std::variant<int, Point>` として読み込むと、次の 2 つの理由が示されます。

*   `alternative 0 (int): expected an integer, got an object`
*   `alternative 1 (Point) at /x: expected an integer, got a string (reading int)`

`/x` は入力全体ではなく、その候補を基準にした JSON Pointer です。バリアントが入れ子の場合、外側の診断には内側のバリアント `V` のメッセージと `(reading V)` だけが表示され、内側の候補の一覧は表示されません。

### オブジェクトのキーに基づく候補の選択 { #how-object-keys-affect-selection }

バリアントに[コンパイル時リフレクション](rules-structs.md#reflection)または `VISITABLE_STRUCT` で読み込む構造体と、オブジェクトを読み込めるほかの候補がある場合、JSON オブジェクトの読み込みは次の 3 段階で進みます。

1.  次の条件を満たす構造体を優先候補とします。
    *   構造体が必須とするキーがオブジェクトにすべて含まれています。[デフォルト値と必須キー](rules-fields.md#default-values-and-required-keys)で定義するとおり、構造体はデフォルト値のないフィールドのキーを必須とします。したがって、`std::optional` のフィールドと `yyjson::default_` を指定したフィールドは必須ではありません。
    *   必須キーがない構造体では、その構造体のキーが少なくとも 1 つオブジェクトに含まれている必要があります。
    *   閉じた構造体では、オブジェクトのキーをすべて受け付けられる必要があります。構造体に [`yyjson::additional_properties(false)`](validation.md#closed-structs) または `yyjson::reject_unknown_keys` が指定されている場合や、読み込み時に `yyjson::reject_unknown_keys` を指定した場合、その構造体は閉じた構造体です。フィールドのキーに加えて、その構造体の隣接タグのキーと外側のバリアントの[内部タグ](rules-tags.md#internal-tag)のキーも受け付けます。`yyjson::extra_keys` または `yyjson::pattern_properties` を指定した構造体は、ここでは閉じた構造体として扱いません。

    名前を変更したフィールドについては、変更後の JSON キーを数えます。[除外したフィールド](rules-fields.md#skipped-fields)にはキーがありません。[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) を指定した構造体では、フィールドに格納されている構造体のキーを使います。
2.  優先候補は、オブジェクトと共通するキーが多い順に試します。同数ならテンプレート引数の順に試します。
3.  次に、残りの候補をテンプレート引数の順に試します。

優先候補の順位を決める際、重複するキーは 1 回だけ数えます。ほかの候補と同様に、ある優先候補でオブジェクトを読み込めなければ次の候補に進みます。ユーザ定義の caster または translator がある構造体は優先候補に含めず、手順 3 でほかの候補と一緒に試します。

```cpp
struct Ok { int code; };
struct Err { int code; std::string msg; };
using Result = std::variant<Ok, Err>;

auto err = yyjson::read<Result>(R"({"code":1,"msg":"x"})");
auto ok = yyjson::read<Result>(R"({"code":1})");
auto other = yyjson::read<Result>(R"({"msg":"x"})");
```

| JSON | 結果 | 理由 |
| --- | --- | --- |
| `{"code":1,"msg":"x"}` | `Err{1, "x"}` | 両方とも優先候補ですが、`Err` のほうがオブジェクトと共通するキーが多いためです。 |
| `{"code":1}` | `Ok{1}` | `Err` に必要な `msg` がないため、優先候補は `Ok` だけです。 |
| `{"msg":"x"}` | `Ok{0}` | オブジェクトに `Ok` のキーは 1 つもなく、`Err` に必要な `code` もないため、優先候補はありません。手順 3 で `Ok` として読み込み、キーがないフィールドには `Ok()` での値が残ります。 |

手順 1 の必須キーは、どの構造体を優先して試すかを決めるための条件です。手順 3 では、必須キーが欠けていてもその構造体を試します。対応するフィールドには `T()` での値が残ります。ただし、そのフィールドに [`yyjson::required`](rules-fields.md#default-values-and-required-keys) を明示すると、読み込みは失敗します。

手順 1 と 2 によって選ばれる候補が変わることはありますが、バリアントが受け付ける入力の範囲は変わりません。手順 3 で残りの候補も試すためです。

[`yyjson::reject_missing_keys`](rules-policies.md#read-policies) または `yyjson::strict` を指定すると、構造体は必須キーが欠けているオブジェクトを拒否します。手順 3 では引き続きすべての候補を試すため、マップや `yyjson::value` の候補があれば、そのようなオブジェクトも読み込めます。上の例では `Result` にそのような候補がないため、`{"msg":"x"}` を読み込むと `yyjson::bad_cast` 例外が発生します。

次の 2 つの場合には注意が必要です。

*   空の構造体など、オブジェクトと共通するキーがない構造体は優先候補にならず、元の順序で試します。このため、空のオブジェクトを読み込むときは、それを受け付ける最初の候補を選びます。
*   マップや `yyjson::value` のようにあらゆるオブジェクトを受け付ける候補を、`std::optional` のフィールドだけを持つ構造体より前に置いたとします。その構造体のキーをまったく含まないオブジェクトはすべて、先に置いた候補に格納されます。あらゆるオブジェクトを受け付ける候補は最後に置きます。オブジェクトを確実に区別する必要があるときは、代わりに[タグ付きバリアント](rules-tags.md#tagged-variants)を使います。

次の例では、後の候補が読み込める値はすべて、先の候補でも読み込めます。

| バリアント | JSON | インデックス |
| --- | --- | --- |
| `std::variant<double, std::int64_t>` | `1` | 0 |
| `std::variant<std::int64_t, int>` | `1` | 0 |
| `std::variant<std::string, Color>`（`Color` を名前で書き出す場合） | `"red"` | 0 |
| `std::variant<yyjson::value, int>` | `1` | 0 |

読み込み時に後の候補が選ばれることはありません。このため、後の候補を保持するバリアントを書き出して読み戻すと、`index()` が変わります。このような順序でも、ライブラリは警告もエラーも出しません。受け付ける値の範囲が狭い候補を先に置くか、[`yyjson::any_of_variant`](#alternatives-with-constraints) の `yyjson::alt` に候補を区別できる設定を指定します。

## 制約付きの候補 { #alternatives-with-constraints }

`yyjson::any_of_variant<As...>` は、JSON Schema の `anyOf` と同様に各候補に[制約](rules-constraints.md#constraints)を指定できるバリアントです。各テンプレート引数には型 `T` または `yyjson::alt<T, s...>` を指定します。設定 `s` には、`T` 型のフィールドの値に指定できる設定を使います。設定のない `yyjson::alt<T>` は `T` と同じです。

```cpp
using Id = yyjson::any_of_variant<
    yyjson::alt<int, yyjson::minimum(1)>,
    yyjson::alt<std::string, yyjson::min_length(1), yyjson::max_length(8)>>;

auto num = yyjson::read<Id>("7");          // -> holds the int 7, index() is 0
auto text = yyjson::read<Id>(R"("ab")");   // -> holds the std::string "ab", index() is 1
yyjson::read<Id>("0");
// throws yyjson::bad_cast: no alternative accepts the value (line 1, column 1, pos 0); reading
// yyjson::any_of_variant<int, std::__cxx11::basic_string<char>>: alternative 0 (int): the number is less than the
// minimum 1; alternative 1 (std::__cxx11::basic_string<char>): expected a string, got a number
```

`yyjson::any_of_variant<As...>` は、`As` の各型を候補とする `std::variant` から派生し、そのコンストラクタと代入演算子を備えています。`index()`、`std::get`、`std::holds_alternative`、`std::visit` を使えます。2 つの候補が同じ型でもかまいません。インデックスで候補を区別でき、`std::in_place_index` でどちらかの候補の値を構築できます。

読み込み時には、[タグなしバリアント](#untagged-variants) と同じ手順で、同じ候補を同じ順に試します。ある候補に JSON 値を読み込めるのは、値が `T` に変換でき、かつその候補の設定を満たす場合だけです。そうでなければ、次の候補でその値を試します。どの候補にも値を読み込めない場合は、[タグなしバリアント](#untagged-variants) と同じく、候補ごとの理由を伴う `yyjson::bad_cast` 例外が発生します。値が設定を満たさない場合の理由には、`the number is less than the minimum 1` のような、その設定のメッセージが使われます。要素やメンバに関する設定でも、理由にパスは含まれません。注記には、候補の設定を省き、型だけを使ってバリアントの名前を示します。

*   構造体の候補に指定した設定のうち、`yyjson::min_properties` などオブジェクトを対象とするものは、JSON オブジェクトのキーを検査します。検査は構造体にオブジェクトを読み込んだ後に行います。
*   候補に指定した `yyjson::property(k, s...)` は、[構造体を保持するフィールド](rules-conditions.md#keywords-of-an-object-at-a-field)の場合と同じく、オブジェクトのメンバ `k` に制約を課します。設定 `s` は、そのメンバの値に対する設定です。候補に `yyjson::required(k, ...)` を指定すると、それらのキーが必須になります。`T` 型のフィールドにこれらの設定を指定できる場合に限り、候補の `T` にも指定できます。該当するのは、`T` が構造体、`yyjson::value`、`yyjson::object`、または構造体の候補がキー `k` を持つ `std::variant` の場合です。このため、定数を指定したメンバで候補を選べます。

    ```cpp
    struct Shape
    {
        std::string kind;
        double size = 0;
    };
    using Shapes = yyjson::any_of_variant<yyjson::alt<Shape, yyjson::property("kind", yyjson::const_("circle"))>,
                                          yyjson::alt<Shape, yyjson::property("kind", yyjson::const_("square"))>>;

    yyjson::read<Shapes>(R"({"kind":"square","size":2})").index();  // -> 1
    ```

*   候補に `yyjson::additional_properties(false)` を指定すると、同じ候補で `yyjson::property` に指定したキーとタグのキーだけを受け付けます。`yyjson::required` にしか指定していないキーがあるとコンパイルエラーになります。また、手順 1 でも、その構造体は同じキーだけを受け付ける閉じた構造体になります。
*   同じ型の 2 つの候補が同じ値を読み込めることがあります。この場合、読み込み時には先の候補を選びます。そのため、ある候補から書き出した値を読み戻すと、それより前の候補になることがあります。

    ```cpp
    using Count = yyjson::any_of_variant<int, yyjson::alt<int, yyjson::minimum(0)>>;
    auto json = yyjson::write(Count(std::in_place_index<1>, 5));  // -> 5
    yyjson::read<Count>(json).index();                            // -> 0
    ```

*   `yyjson::read_into` と `yyjson::merge_into` は、タグなしの `std::variant` と同様に値全体を置き換えます。
*   `yyjson::write` と DOM は、値が保持する候補を書き出します。その候補の設定は検査しません。

設定はテンプレート引数です。C++26 より前の規格では、次の設定はテンプレート引数にできません。

*   `yyjson::pattern(regex)` など、`std::string_view` 型の変数から作成した設定
*   `yyjson::dependent_required`（文字列へのポインタを保持します）

このような設定は `constexpr` 変数に格納し、`yyjson::alt<std::string, &id_pattern>` のようにその変数へのポインタを指定します。`yyjson::pattern("^a")`、`yyjson::const_("a")`、`yyjson::property("key", ...)`、`yyjson::required("key")` など、文字列リテラルから作成したほかの設定はテンプレート引数にできます。

次の場合はコンパイルエラーになります。

*   `yyjson::alt` を `yyjson::any_of_variant` または `yyjson::one_of_variant` のテンプレート引数以外の位置で使った場合や、`yyjson::alt` の中で `yyjson::alt` を使った場合
*   `yyjson::alt` の中で `yyjson::field` を使った場合や、呼び出しを伴わない `yyjson::required` など、フィールドのキーに対する設定を指定した場合
*   `yyjson::property` の中で `yyjson::rename` など、メンバを宣言する設定を使った場合
*   `T` 型のフィールドに指定できない `yyjson::property` または `yyjson::required(k, ...)` を候補に指定した場合。例えば、構造体 `T` が書き出せないキーを指定した場合です。
*   `T` 型のフィールドに指定するとコンパイルエラーになる設定を使った場合。例えば、`T` が書き出さない種類の JSON 値に対する制約や、読み込める値がなくなる設定です。
*   `yyjson::any_of_variant` に [`yyjson::internal_tag` や `yyjson::adjacent_tag`](rules-tags.md#tagged-variants) を指定した場合

設定 [`yyjson::any_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) は別の機能です。サブスキーマで 1 つのフィールドの値に制約を課すもので、型は選びません。

## 一致する候補を 1 つに限定する { #exactly-one-alternative }

`yyjson::one_of_variant<As...>` は `yyjson::any_of_variant` と同じテンプレート引数を取るバリアントで、JSON Schema の `oneOf` に対応します。JSON 値はちょうど 1 つの候補に一致しなければなりません。型、値の格納方法、`yyjson::alt`、書き出し、`yyjson::read_into`、`yyjson::merge_into` は `yyjson::any_of_variant` と同じです。

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};
struct Box
{
    int x = 0;
    int z = 0;
};
using Shape = yyjson::one_of_variant<Point, Box>;

yyjson::read<Shape>(R"({"x":1,"y":2})").index();  // -> 0: Box has no "z"
yyjson::read<Shape>(R"({"x":1,"y":2,"z":3})");
// throws yyjson::bad_cast: the value matches more than one alternative ... the alternatives 0 and 1 match
```

読み込み時には JSON 値に一致する候補を数えます。一致数は型のスキーマによって決まります。呼び出し時のポリシーのうち、一致数を変えるのは `yyjson::reject_unknown_keys` だけです。

*   `yyjson::reject_missing_keys`、`yyjson::reject_null_as_missing`、候補自身のポリシーを適用して値を読み込め、かつ値が候補の設定を満たせば、その候補は一致します。したがって、デフォルト値のないフィールドに対応するキーはオブジェクトに含まれている必要があります。ほかのキーも受け付ける構造体は、そうしたキーを含むオブジェクトにも一致します。
*   `std::set<int>` など、スキーマに `uniqueItems` が設定される集合は、重複要素を含む配列に一致しません。重複するキーを拒否するスキーマのキーワードはないため、キーの重複は一致数に影響しません。
*   呼び出し時に `yyjson::reject_unknown_keys` を指定すると、候補の読み込みにも適用されます。この場合、候補の読み込みで扱う構造体は、フィールド内の構造体も含めてすべて閉じた構造体になります。`yyjson::extra_keys` または `yyjson::pattern_properties` を指定した構造体は、引き続きほかのキーも受け付けます。したがって、構造体はどのフィールドにも対応しないキーを含むオブジェクトには一致しません。
*   ちょうど 1 つの候補が一致すれば、その候補が読み込み結果になります。その候補に呼び出し時のポリシーを適用し、値が拒否された場合は `yyjson::bad_cast` 例外が発生します。
*   どの候補にも一致しない場合は、`no alternative accepts the value` というメッセージと候補ごとの理由を伴う `yyjson::bad_cast` 例外が発生します。各理由は、一致数を数えるときのポリシーで読み込んだ結果に基づきます。2 つの候補が一致した場合は、`the value matches more than one alternative` というメッセージを伴う `yyjson::bad_cast` 例外が発生し、注記に両方のインデックスが示されます。

構造体のすべてのフィールドにデフォルト値があると、その構造体のキーをまったく含まないオブジェクトにも一致することがあります。

```cpp
struct Named
{
    std::optional<std::string> name;
};
struct Sized
{
    int size = 0;
};
yyjson::read<yyjson::one_of_variant<Named, Sized>>(R"({"size":1})");  // throws: Named matches too
```

### 単独で一致しない候補をコンパイル時に検出する { #when-the-compiler-can-rule-out-a-unique-match }

ある候補が受け付ける入力がすべて別の候補にも一致する場合、その候補だけが一致することはありません。読み込みまたは書き出しのインスタンス化時にこれを証明できる場合、ライブラリはコンパイルエラーを報告します。例えば、`yyjson::one_of_variant<int, double>` や、型と設定が同じ 2 つの候補が該当します。

構造体の場合、`reject_unknown_keys` の有無にかかわらずこの重なりが生じる必要があります。`Point` と `Box` の例で、`Box::z` を `std::optional<int> y` に置き換えてみます。これで、有効な `Point` はすべて `Box` にも一致するため、変換がコンパイルエラーになります。一方、`Point` が `x` だけを持ち、`Box` が引き続き `x` と `z` を持つ場合、`reject_unknown_keys` を指定すると `{"x":1,"z":2}` は `Box` だけに一致します。

比較には、JSON 値の種類、数値の上限と下限、列挙された値、文字列の長さ、配列のサイズ、構造体のキーとフィールドを使います。一般に、`pattern` や `multiple_of`、配列やマップの要素については重なりを証明できず、受け付ける範囲が広いほうの構造体に追加の設定がある場合も同様です。

読み込み時に最初の一致が見つかると、その候補と同時に一致する可能性がないと分かっている候補は試しません。例えば、ある候補の必須キーを別の閉じた構造体が拒否する場合、その候補とその構造体が同じオブジェクトに一致することはありません。外側のバリアントの内部タグは受け付けるので、拒否するキーには含めません。

```cpp
using Range = yyjson::one_of_variant<yyjson::alt<int, yyjson::minimum(0)>, yyjson::alt<int, yyjson::maximum(10)>>;
yyjson::read<Range>("-1").index();  // -> 1
yyjson::read<Range>("11").index();  // -> 0
yyjson::read<Range>("5");           // throws yyjson::bad_cast: 5 matches both alternatives
```

設定 [`yyjson::one_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) と `yyjson::one_of_variant` はどちらも JSON Schema の `oneOf` に対応します。`yyjson::strict` などの呼び出し時の[ポリシー](rules-policies.md#read-policies)は、どのサブスキーマや候補に一致するかに影響しません。例外は `yyjson::reject_unknown_keys` で、候補や `yyjson::matches<T>` が読み込む構造体をすべて閉じた構造体にします。両者には次の 2 つの違いがあります。

*   設定のサブスキーマでは、`yyjson::required("k")` を指定せずに `yyjson::property("k", s...)` を指定すると、JSON Schema の `properties` と同様に、キー `"k"` がないオブジェクトも受け付けます。`yyjson::one_of_variant` の構造体の候補は、[デフォルト値](rules-fields.md#default-values-and-required-keys)のないフィールドのキーをすべて含むオブジェクトだけに一致します。このため、候補を単独で通常の方法で読み込むと、バリアントが拒否する値を受け付けることがあります。

    ```cpp
    yyjson::read<Point>(R"({"x":1})");  // -> Point{1, 0}
    yyjson::read<Shape>(R"({"x":1})");  // throws yyjson::bad_cast: Point has no "y", Box has no "z"
    ```

*   設定では、あるサブスキーマが受け付ける値の範囲が、別のサブスキーマの範囲に完全に含まれていてもかまいません。その場合、範囲が含まれる側のサブスキーマだけが一致することはありません。例えば、`yyjson::one_of(yyjson::minimum(0), yyjson::minimum(5))` は 3 を受け付け、7 を拒否します。`yyjson::one_of_variant` では、候補を比較してこの関係を証明できるとコンパイルエラーになります。
