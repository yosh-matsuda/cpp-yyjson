# 検証の順序とコスト { #validation-order-and-cost }

同じ制約でも、読み込み時と書き出し時で検証する値が異なることがあります。例えば、`[1,1]` を `std::set<int>` に読み込むと、入力の配列は `min_items(2)` を満たします。集合には `1` が 1 つしか残らないため、[書き出し前の検証](#checking-a-value-before-writing)には失敗します。マージでは、マージ先のうちパッチで変更しない部分も検証の対象になります。

## 制約の検証方法 { #how-constraints-are-checked }

`yyjson::read<T>`、`read_into`、`merge_into`、`cast<T>` は、[読み込みポリシー](rules-policies.md#read-policies)を指定しなくてもフィールドの制約を適用します。制約の判定結果を変えることがあるポリシーは 1 つだけです。`yyjson::reject_unknown_keys` を渡すと、`yyjson::matches<T>` が検証する型や、`yyjson::one_of_variant` が数える候補の判定にも影響します。

### キーの欠落とデフォルト値 { #missing-keys-and-defaults }

フィールドの制約は、JSON で指定した値に適用されます。読み込み時にデフォルト値を代入したというだけでは、その値を検証しません。例えば、`5` で初期化した `std::optional<int>` は、`yyjson::maximum(3)` を指定していても `5` を保持することがあります。

*   オブジェクトにキーがない場合、検証する入力値はありません。特定のキーを必須にするには `yyjson::required` を、デフォルト値のないすべてのフィールドを必須にするには `yyjson::reject_missing_keys` を使います。
*   optional が [`null` をキーの欠落として扱う](validation.md#null-in-a-stdoptional)場合、`yyjson::required` を含む[フィールド間の条件](rules-conditions.md#conditions-between-fields)でもそのキーがないものとして扱います。この `null` を拒否するには `yyjson::reject_null_as_missing` を使います。[`as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体は常にこの値を拒否します。
*   マージパッチでは、`null` はキーを削除し、フィールドをデフォルト値に戻します。

### マージ時に検証する値 { #which-values-a-merge-checks }

構造体の場合、`merge_into` が検証するのは*マージ後のオブジェクト*です。これは、マージ**前**の構造体を `yyjson::write` で書き出したときの JSON に、RFC 7396 に従ってパッチを適用したものです。パッチで省略したキーは残り、`null` を指定したキーは削除されます。[フィールド間の条件](rules-conditions.md#conditions-between-fields)、[メンバ数](validation.md#the-number-of-members-of-a-struct)、[フィールドに指定したオブジェクトの制約](rules-conditions.md#keywords-of-an-object-at-a-field)は、いずれもこのオブジェクトを使います。[読み込みポリシー](rules-policies.md#what-the-policies-check)の `reject_unknown_keys` と `reject_duplicates` はパッチ自体を調べます。

この規則はフィールド、要素、マップのメンバに再帰的に適用され、それぞれの型の制約も対象になります。

*   値を置き換える場合、読み込み時にパッチで指定した JSON を検証します。
*   値を保持する場合、マージ先の元の JSON を検証します。次の例では、マージ先の `x` がすでに無効な値なので、`n` だけを変更しても検証に失敗します。

    ```cpp
    struct Limits { int x = 0; int n = 0; };
    template <>
    inline constexpr auto yyjson::annotations<Limits> = yyjson::annotate(yyjson::field("x", yyjson::maximum(0)));

    auto limits = Limits{1, 0};
    yyjson::merge_into(R"({"n":1})", limits);  // throws yyjson::bad_cast at /x
    yyjson::read<Limits>(R"({"x":1,"n":1})");  // throws yyjson::bad_cast at /x
    ```

`merge_into` は、`T` またはネストした型に制約、条件、キーワード付きの caster のいずれかがある場合に限り、`t` を 1 回書き出してマージ後のオブジェクトを構築します。`T` をもう 1 つ構築することなく、`read<T>` と同じ制約を適用します。ネストした型に `to_json` がなく JSON 表現もない場合や、`yyjson::write` が `t` をシリアライズできない場合は、パッチの値だけを検証します。この場合、C++ の述語ではその場で更新した値を検証できません。

### マージ失敗時のマージ先の状態 { #when-a-failed-merge-can-change-the-destination }

マージ先を更新する**前**にマージ後の JSON の検証に失敗した場合、caster と `yyjson::satisfies` の述語が引数を変更しない限り、`t` は変わりません。C++ の値を必要とする述語は、保持する値を `t` から直接取得して使うか、パッチから変換した置換後の値を使えます。ただし、パッチで構造体をその場で更新する場合、述語の評価には更新後の C++ 構造体が必要です。

述語の評価に更新後の値が必要でも、コンビネータの結果は更新前に決まることがあります。例えば、`yyjson::any_of` は別のオペランドが成功した時点で成功します。結果が決まらない場合は、更新後の C++ の値と、すでに作成したマージ後の JSON を使ってコンビネータを評価します。シリアライズは繰り返しません。

次の検証は、**更新中または更新後**に失敗することがあります。失敗しても `t` は有効な状態を保ちますが、内容は未規定です。

*   その場で更新する値に対する C++ の述語、またはその述語に結果が依存するコンビネータ。
*   読み込み時に更新が終わるまで選択できない分岐内の述語（その分岐が保持する値を検証する場合も含みます）。

    *   次の例では、`pos` の結果から `then` の分岐を選ぶには、更新後の `f` が必要です。分岐が決まって初めて、変更のない `y` に対して `no` を呼び出せます。マージ後の JSON を `read<H>` で読み込んでも失敗します。

        ```cpp
        struct F { int x = 0, y = 0; };
        struct H { F f; };
        bool pos(const F& f) { return f.x > 0; }
        bool no(int) { return false; }
        template <>
        inline constexpr auto yyjson::annotations<H> = yyjson::annotate(yyjson::field(
            "f", yyjson::if_then_else(yyjson::if_(yyjson::satisfies<pos>),
                                      yyjson::then(yyjson::property("y", yyjson::satisfies<no>)),
                                      yyjson::else_(yyjson::max_properties(0)))));

        auto h = H{};
        yyjson::merge_into(R"({"f":{"x":1}})", h);  // throws yyjson::bad_cast at /f, and h.f.x is 1
        ```

*   `yyjson::all_of(yyjson::satisfies<p>, yyjson::not_(yyjson::satisfies<p>))` のように、評価を遅らせた同じ述語を同じ値に対して複数回呼び出し、結果がどちらでも失敗する条件。受け入れる値は `read<T>` と同じで、違いは例外発生後の `t` の状態です。
*   パッチで置き換えるオブジェクトのうち、値が `null` のメンバに適用する[読み込みポリシー](rules-policies.md#read-policies)。
*   [重複するキー](validation.md#repeated-keys)が出現するたびに行う検証。

### パッチで追加または置換する値 { #new-and-replaced-values-in-a-patch }

*値が存在しない*場合は、マージ先に元の JSON オブジェクトがありません。例えば、空の `std::optional`、値のない `yyjson::indirect`、マップの新しいエントリ（`yyjson::extra_keys` と `yyjson::pattern_properties` のエントリを含む）、宣言したデフォルト値と等しいために `yyjson::write` が省略したフィールドが該当します。

値が存在しない場合、`merge_into` はパッチのオブジェクトとその中にネストしたオブジェクトから値が `null` のメンバを削除し、配列の要素はそのまま残します。その結果を、`read<T>` と同じ検証をすべて行って読み込みます。`yyjson::required` と `yyjson::min_properties` を満たすために使えるのは、パッチに残ったメンバだけです。

ほかにも、メンバを組み合わせずに値を置き換える場合が 2 つあります。

*   **[タグ付きバリアント](rules-tags.md#tagged-variants)の候補の切り替え：** 新しい候補には、値が存在しない場合の規則が適用されます。同名のメンバも引き継ぎません。候補が変わらない場合、内部タグ付きのバリアントではマージ後のオブジェクトにタグが含まれます。
*   **[ユーザ定義の caster](rules-constraints.md#values-that-a-caster-reads) を使うフィールド：** 制約は caster に渡すパッチのメンバに適用されます。構造体 `T` の `U` 型のフィールドに `yyjson::default_from<f>` を指定したとします。パッチの値が null でなければ、`from_json(U&, yyjson::json_view)` は `T()` でのフィールドの値から処理を始めます。フィールドが `f()` の戻り値に戻るのは、パッチで `null` を指定したときだけです。

### JSON の値と変換後の値の違い { #json-values-versus-converted-values }

ほとんどの制約は変換後の C++ の値を検証します。例えば、`yyjson::contains` は入力の各要素を変換先の要素型として検証します。変換で情報が失われる場合は、次の違いが重要です。

*   **個数：** `yyjson::min_items` と `yyjson::max_items` は入力の要素を数え、`yyjson::min_contains` と `yyjson::max_contains` は入力のうち条件に一致する要素を数えます。マップと[構造体](validation.md#the-number-of-members-of-a-struct)では、`yyjson::min_properties` と `yyjson::max_properties` は JSON のメンバをすべて数え、重複するキーも出現するたびに数えます。
*   **マージ後の個数：** マージ後のマップまたは構造体のメンバを数えます。マップの値に対する制約では、値を置き換える場合はパッチの JSON を、エントリを保持する場合は格納済みの値を、ネストした構造体の場合はマージ後のオブジェクトを対象に数えます。
*   **等価性：** `yyjson::const_`、`yyjson::enum_`、`yyjson::unique_items` は JSON の値を比較し、`merge_into` ではマージ後のオブジェクトを使います。例えば、`yyjson::unique_items` は `std::set<int>` の場合でも `[1,1]` を拒否します。
*   **JSON の値の種類：** `std::optional`、`yyjson::nullable`、スマートポインタ、`std::variant` に対する制約は JSON の値の種類に従います。数値の上限は `null` を無視するため、`yyjson::nullable<int>` に `yyjson::maximum(3)` を指定しても `null` は制約を満たします。`yyjson::const_` と `yyjson::enum_` は、明示的に列挙されていない限り `null` を拒否します。optional のフィールドがない場合、検証する値はありません。

### 数値の上下限と丸め { #numeric-bounds-and-rounding }

浮動小数点型のフィールドでは、変換で同じ `double` に丸められる 2 つの JSON 整数でも、上下限の判定で区別できることがあります。数値の表記が判定に影響します。

| JSON 入力 | `yyjson::maximum(9007199254740992)` と比較する値 | 結果 |
| --- | --- | --- |
| `9007199254740993` | フィールドの型に変換する前の正確な整数 | 拒否 |
| `9007199254740993.0` | 最も近い `double` の値 `9007199254740992` | 受け入れ |

上下限には任意の整数型または浮動小数点型の値を指定できます。格納した境界値との比較は厳密です。浮動小数点の境界値は `double` として格納するため、精度が失われる `long double` の境界値を指定するとコンパイルエラーになります。

`float`、`double`、`long double` のフィールドでは、上下限、`yyjson::multiple_of`、`yyjson::const_`、`yyjson::enum_` はフィールドの型に変換する前の JSON の数値を比較します。この規則は要素、バリアントの候補、コンビネータにも適用されます。

**出力時**に比較する数値は、フィールドによって異なります。

*   `float` の場合、[書き出し前の検証](#checking-a-value-before-writing)では、実際に出力する数値を使います。デフォルトでは、読み戻すと元の値になる最短の 10 進表記を使います。例えば、`yyjson::maximum(0.099999999)` は入力の `0.099999999` を受け入れますが、`float` に変換すると、シリアライズ時に `0.1` と表記される値になります。この値は検証で拒否されます。
*   `double` の場合は格納した値を検証に使います。`long double` の場合は `double` に変換した値を使います。`yyjson::write_fp_to_fixed(n)` または `yyjson::WriteFlag::FpToFloat` を指定すると、出力に対して [2 回目の検証](#when-validation-reads-the-output-back)を行うことがあります。
*   2<sup>53</sup> 以上では、`double` に読み戻すと元の値になる最短の 10 進表記が、別の整数を表すことがあります。例えば、`yyjson::maximum(72057594037927937)` は `double` の値 `72057594037927936` を受け入れますが、シリアライズすると `72057594037927940.0` になります。読み込むと元の `double` の値に戻ります。`yyjson::value` に指定した `yyjson::const_` と `yyjson::enum_` も同じ方法で比較しますが、[10 進数を厳密に比較するスキーマバリデータ](schema-output.md#exceptions)は出力を拒否することがあります。

**10 進数の倍数：** `yyjson::multiple_of(m)` には正の除数が必要です。整数は 64 ビットまで正確な値を使い、浮動小数点型の除数と `double` の値には、指数にかかわらず読み戻すと元の値になる最短の 10 進表記を使います。したがって、`19.99` は `0.01` の倍数であり、`3e-18` は `1e-18` の倍数です。`0.3` は `0.1` の倍数ですが、`0.30000000000000004` と `0.35` は違います。`yyjson::multiple_of(9007199254740992)` は整数 `9007199254740993` を拒否します。

### 文字列、定数、述語の扱い { #strings-constants-and-predicates }

*   **文字列：** 長さは Unicode コードポイントの数で表し、`"日本語"` の長さは 3 です。フィールドには `yyjson::pattern` を複数指定できますが、文字列はすべてのパターンに一致する必要があります。コンビネータも繰り返し指定できます。ほかの制約はサブスキーマごとに 1 回だけ指定できます。
*   **名前付きの列挙子：** `yyjson::const_` と `yyjson::enum_` は `yyjson::rename` 適用後の JSON での名前を使います。未知の名前を指定するとコンパイルエラーになります。
*   **JSON リテラル：** オブジェクトや配列など任意の JSON 値を渡すには、[`yyjson::json_text`](api-constraints.md#constraints) を使います。コンパイラがテキストを検証します。読み込みで初めて使うときには、`yyjson::strict` を適用してフィールドの型への変換も行います。変換に失敗すると `std::invalid_argument` を送出します。以降の比較には JSON の値を使います。
*   **述語：** `yyjson::satisfies<f>` には、フィールドの型またはその中に格納する値の型を引数に取る関数か、キャプチャのないラムダ式を指定できます。例えばドキュメント内でネストしたエラーの位置を特定する際に、読み込み処理が同じ値に対して `f` を複数回呼び出すことがあります。`f` が送出した例外は呼び出し元に伝わります。
*   **バリアントの候補：** タグのない `std::variant` では、制約を満たさない場合に後続の候補を試すことができます。`yyjson::reject_missing_keys` を指定しないと、未知のキーを無視する構造体はほぼすべてのオブジェクトを受け入れることがあります。読み込み時の候補を名前で指定したものだけに限定するには、[`yyjson::internal_tag` または `yyjson::adjacent_tag`](rules-tags.md#tagged-variants) を使います。

### 無効な制約の宣言 { #invalid-constraint-declarations }

コンパイラは、指定位置が不適切な制約や矛盾する制約を、通常は `static_assert` で拒否します。型、フィールド、コンビネータや要素の制約内のサブスキーマといった指定位置ごとに、個別に検証します。

*   **指定位置に適さない設定：**
    *   `yyjson::transparent` を指定した構造体に、特定の種類の JSON 値に対するキーワードを指定した場合。キーワードは構造体内のフィールドに指定します。
    *   集合に対する `yyjson::prefix_items` のように、JSON の値の種類以外の理由でフィールドの型に適用できない制約を指定した場合。
    *   型が表現できない種類の JSON 値に対するキーワードを指定した場合。上下限と `yyjson::multiple_of` には数値が、長さと `yyjson::pattern` には文字列が必要です。配列とオブジェクトのキーワードは、型の JSON 表現に合わせて使います。例えば、構造体は通常オブジェクトを表しますが、[`as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体は配列を表します。`yyjson::value` はどの種類の値も表現できます。[caster](rules-constraints.md#values-that-a-caster-reads) の場合は、`from_json` が扱う値の種類も `to_json` が扱う値の種類も対象です。バリアントでは、適合する候補が 1 つあれば十分です。`yyjson::min_items` は `std::variant<int, std::string>` では無効ですが、`std::variant<int, std::vector<int>>` では有効です。
    *   `std::optional<int>` など、`null` になれないフィールドの `yyjson::const_` または `yyjson::enum_` に `nullptr` を指定した場合。指定できるのは、`yyjson::nullable`、所有権を持つポインタ、DOM の値、ユーザ定義の caster が `null` を読み込む型だけです。`yyjson::json_view` を受け取る caster は `null` を読み込みます。
    *   [スキップするフィールド](rules-fields.md#skipped-fields)か、[`yyjson::adjacent_tag`](rules-tags.md#tagged-variants) でタグを付けるフィールドに制約を指定した場合。[`as_array`](rules-fields.md#a-struct-as-a-json-array) を指定していない構造体に指定できるのは、[オブジェクトのキーワード](rules-conditions.md#keywords-of-an-object-at-a-field)と、それらを組み合わせるコンビネータだけです。
*   **無効な引数または組み合わせ：**
    *   `yyjson::pattern` とコンビネータ以外の制約を、1 つのサブスキーマに 2 回指定した場合。
    *   `yyjson::multiple_of` に 0 以下の値を指定した場合。
    *   `yyjson::min_contains` または `yyjson::max_contains` を指定し、同じサブスキーマに `yyjson::contains` を指定しなかった場合。
    *   `yyjson::prefix_items` にタプルの要素数を超える数の位置を指定した場合、または集合やマップにこの制約を指定した場合。
    *   サブスキーマが[サイズの上限](#limits)を超えた場合。

**矛盾：** 対応するどの種類の値でも制約を満たせない場合、コンパイラはその位置の指定を拒否します。例えば、`yyjson::minimum(1)` と `yyjson::maximum(0)` の組み合わせ、`yyjson::exclusive_minimum(1)` と `yyjson::maximum(1)` の組み合わせ、`unsigned char` に対する `yyjson::minimum(256)` が該当します。長さ、要素数、一致数、プロパティ数の上下限が逆転している場合や、`yyjson::const_` または `yyjson::enum_` に数値や長さの範囲を満たす値がない場合も同じです。

*   `yyjson::all_of` 内の制約は、それを含む位置の制約に加わります。例えば、`yyjson::minimum(1), yyjson::all_of(yyjson::maximum(0))` はすべての数値を除外します。`int` に指定するとエラーになります。`yyjson::value` や `std::variant<int, std::string>` なら、文字列は引き続き使えます。
*   `yyjson::min_contains` と `yyjson::max_contains` は指定したサブスキーマ内でのみ適用されます。暗黙の下限は 1 なので、`yyjson::contains(s), yyjson::max_contains(0)` は矛盾します。
*   `yyjson::any_of`、`yyjson::one_of`、`yyjson::not_`、`yyjson::if_`、`yyjson::then`、`yyjson::else_` の中で、条件を満たせない分岐の評価結果は偽になります。例えば、`yyjson::not_(yyjson::minimum(256))` は `unsigned char` のすべての値を受け入れます。

## 書き出し前の検証 { #checking-a-value-before-writing }

通常の `yyjson::write(t)` は、指定した制約に違反する JSON を生成することがあります。オブジェクトの検証だけを行うには `yyjson::validate(t)` を、1 回の呼び出しで検証と書き出しを行うには `yyjson::write(t, yyjson::with_validation)` を使います。次の例では、数量を格納した配列の 2 番目の要素が 0 です。エラーのパスから、マップのエントリと配列のインデックスの両方が分かります。オーバーロードと例外については、[`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) を参照してください。

```cpp
struct Order
{
    std::string id;
    std::vector<int> quantities;
};
template <>
inline constexpr auto yyjson::annotations<Order> =
    yyjson::annotate(yyjson::field("quantities", yyjson::items(yyjson::minimum(1))));

auto orders = std::map<std::string, Order>{{"a/b", {"x", {1, 0}}}};
try
{
    auto json = yyjson::write(orders, yyjson::with_validation);
}
catch (const yyjson::bad_cast& e)
{
    std::cout << e.path() << std::endl;  // /a~1b/quantities/1
}
```

`path()` は出力内の位置を示す JSON Pointer です。RFC 6901 では `/` を `~1` に、`~` を `~0` にエスケープするため、キーが `a/b` ならパスは `/a~1b/quantities/1` になります。ペアの配列で表すマップでは、`/by_id/0/1` は最初のペアの値を指します。

検証では、出力を読み込む場合と同じ制約を適用し、同じメッセージを報告します。範囲、マップ、タプル、`std::optional`、ポインタ、`yyjson::indirect` がどれだけ深くネストしていても、その中のフィールドや要素をたどります。通常は[出力を読み戻しません](#when-validation-reads-the-output-back)。

### オブジェクトのメンバと省略されるデフォルト値 { #object-members-and-omitted-defaults }

検証対象のオブジェクトには、書き出すフィールド、`yyjson::extra_keys` と `yyjson::pattern_properties` のマップのエントリ、内部タグがあればそのタグが含まれます。デフォルト値についてはこの区別が重要で、`yyjson::default_` を指定したフィールドに C++ で値があっても、JSON にはキーがないことがあります。

*   **キーの有無：** フィールドの `yyjson::required` と `yyjson::reject_missing_keys` は、メモリを確保せずに検証できます。`yyjson::dependent_required` で必須としたキーが出力から省略されると、その出力を読み込む場合と同じく検証に失敗します。
*   **デフォルト値：** 省略したフィールドには検証する値がありません。通常のデフォルト値も出力に含めて検証するには、フィールドの設定または呼び出し時の引数に `yyjson::emit_defaults` を指定します。[番兵値](rules-fields.md#default-values-and-required-keys)は常にオブジェクトから除外されます。
*   **空の optional：** 空の `std::optional` を省略すると読み込み時に空でないデフォルト値が復元される場合、検証に失敗します。透過ラッパーがどれだけ深くネストしていても同様です。デフォルト値は `yyjson::default_from<f>` または `T()` から取得します。検証時に型ごとに 1 回だけ `T()` を構築してキャッシュするため、コンストラクタに副作用があってはなりません。
*   **明示的な `null`：** `null` として書き出すフィールドは `null` として検証します。例えば、`yyjson::not_(yyjson::minimum(0))` は、内側の数値制約が `null` を受け入れるため、空の `std::shared_ptr<int>` を拒否します。

オブジェクトの制約には、`yyjson::additional_properties(false)`、`yyjson::property_names`、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::required("key", ...)`、`yyjson::dependent_required`、`yyjson::property`、コンビネータがあります。これらは、構造体を値に持つフィールドやサブスキーマ内でも適用されます。オブジェクトの検証に、シリアライズしたキー、条件、マップのいずれかが必要な場合は、該当する最も外側の構造体を 1 回書き出し、それをパースしてドキュメントを構築します。ネストした構造体は、このとき確保したメモリを共有します。

### マップに集めたキー { #keys-collected-in-maps }

`yyjson::extra_keys` の各値は、フィールドの `yyjson::additional_properties` 制約を満たす必要があります。`yyjson::pattern_properties` の値は、キーに一致する**すべての**パターンの制約を満たす必要があります。

検証では、読み込み時の各エントリの格納先も確認します。キーは最初に一致したパターンに対応するフィールドに格納され、どのパターンにも一致しないキーは `yyjson::extra_keys` があればそこに格納されます。キーが別のフィールドに格納される場合は、`message()` が `the value is not valid` を返します。例えば、`what()` は `the value is not valid at /abc; validating S: a read gives this key of the field "a" to the field "ab"` と報告することがあります。キーを受け入れるフィールドがない場合、メッセージの末尾は `to no field` になります。

### 配列として書き出す構造体 { #structs-written-as-arrays }

`yyjson::as_array` の場合、検証では出力する位置の数を数え、続いて `yyjson::extra_items` の要素を数えます。`yyjson::min_items`、`yyjson::max_items`、`yyjson::unique_items`、`yyjson::contains` とその上下限、およびこれらの設定を含むコンビネータを適用します。エラーのメッセージとパスは読み込み時と同じです。`yyjson::unique_items` の場合、パスは重複する要素のうち後に現れるほうを指します。

*   **省略する位置と途中の空き：**
    *   書き出し時に省略する末尾の番兵値は要素として数えません。書き出し時に残す番兵値のうち、後続の要素があるものには、それぞれフィールドの制約を適用します。
    *   省略した空の optional が読み込み時に空でないデフォルト値に置き換わる場合、検証ではそのインデックスにある元の値を拒否します。
    *   構造体で必須の位置を省略した場合、検証では読み込み時と同じ要素欠落エラーを報告します。
    *   後続の値がある位置に空の `std::optional` があると、シリアライズできません。`yyjson::with_validation` を指定しても、配列全体の制約の検証はスキップされ、`write` が `yyjson::write_error` を送出します。
*   **メモリ確保：** `yyjson::max_properties` などのオブジェクトのキーワードを含む `yyjson::contains` のサブスキーマには、シリアライズ済みの配列が必要です。外側の構造体からその配列をすでに取得できる場合を除き、検証時に構造体を 1 回シリアライズし、そのためのメモリを確保します。

### 出力で重複するキー { #duplicate-output-keys }

デフォルトの読み込みで受け入れる場合でも、検証では重複するキーを拒否します。この違いは、`std::multimap`、`std::unordered_multimap`、`std::vector<std::pair<std::string, int>>` などの範囲、ペアのタプルで重要です。`the object has a duplicate key at /a; reading std::multimap<std::string, int>` のように、パスはキーが 2 回目に現れる位置を指します。

RFC 8259 は名前を一意にすることを推奨しています。入力時には `yyjson::strict` と `yyjson::reject_duplicates` が一意性を必須にします。出力時の検証では、**シリアライズしたキーのテキスト**を比較します。

*   キーが `std::string`、`std::string_view`、列挙型のいずれかである `std::map` と `std::unordered_map` では、重複を検証する必要がありません。ほかの型では、等しくないキーから同じテキストが生成されることがあります。例えば、`std::map<const char*, int>` はポインタが指す文字列ではなく、ポインタを比較します。
*   上記の文字列型または列挙型のキーとデフォルトの比較方法を使う `std::multimap` と `std::unordered_multimap` では、等しいキーがまとまっているため、検証時にメモリを確保する必要がありません。
*   ほかのマップやペアの範囲では、キーの数が 16 を超える場合に限り、検証時にメモリを確保します。

### NaN と無限大 { #nan-and-infinity }

書き出し時に `long double` を `double` に変換するため、範囲外の `long double` の値は無限大として扱います。非有限数の場合、検証の対象は書き出しフラグで決まります。

| 書き出しフラグ | 検証と出力 |
| --- | --- |
| `WriteFlag::AllowInfAndNan` | `ReadFlag::AllowInfAndNan` で読み込む場合と同じ制約を適用します。例えば、NaN は `yyjson::minimum(0)` を満たしません。 |
| フラグなし（`validate(t)` を含む） | 同じ数値制約を適用します。制約を満たしても、非有限数を書き出すと `yyjson::write_error` が送出されます。 |
| `WriteFlag::InfAndNanAsNull` | [`yyjson::reject_null_as_missing`](validation.md#null-in-a-stdoptional) で読み込む場合と同様に、その位置の `null` を検証します。`double` または `std::optional<double>` のフィールドでは検証に失敗し、`yyjson::bad_cast` が送出されます。`std::optional<double>` の配列要素や `yyjson::nullable<double>` は `null` を受け入れます。 |

### 検証で出力を読み戻す場合 { #when-validation-reads-the-output-back }

丸めによって、制約を満たす数値が変わることがあります。`yyjson::write_fp_to_fixed(1)` を指定すると、`0.12` を保持する `double` は `0.1` になります。この場合、まず `t` を検証し、次にシリアライズした JSON に対して `yyjson::read<T>` を呼び出します。**両方の検証に成功する必要があります。** `yyjson::satisfies<f>` の述語は 2 回目の検証で `0.1` を受け取ります。同様に、`yyjson::value` のフィールドに指定した `yyjson::exclusive_minimum(0.1)` は、`yyjson::value(0.1F)` が `0.1` としてシリアライズされると、その値を拒否します。

2 回目の検証の対象となるのは、実数または `yyjson::value` を書き出すことができ、かつ `read<T>` が所有できる型です。`std::string_view`、`yyjson::json_view`、ルートの C 配列は対象外です。値または emitter に書き込む caster は、`yyjson::value` を生成できるものとして扱います。

対象の型では、次のいずれかの条件を満たすと 2 回目の検証を行います。

*   書き出し時に `yyjson::write_fp_to_fixed(n)` または `yyjson::WriteFlag::FpToFloat` を使う場合。
*   `T` が `yyjson::value` を保持でき、バックエンドが yyjson 0.11 以降の場合。これらのバージョンは `yyjson::value` 内で `float` を保持し、最短の 10 進表記で出力します。`validate(t)` を含め、`WriteFlag` を指定しない場合でも適用されます。
*   `T` が `yyjson::value` を保持でき、`WriteFlag::InfAndNanAsNull` によって非有限数が `null` に置き換わる可能性がある場合。

2 回目の検証では出力内の位置を報告し、ユーザ定義の `from_json` 関数が送出した例外を呼び出し元に伝えます。`yyjson::emit_defaults` は引き継ぎません。JSON からバリアントの候補を選ぶため、`t` が保持する候補とは異なる候補が選ばれることがあります。`WriteFlag::InfAndNanAsNull` を指定すると、読み込み時に `yyjson::reject_null_as_missing` を使うため、これによっても通常の `yyjson::read<T>` とは異なる候補が選ばれることがあります。

**コンパイル時と実行時の違い：** yyjson 0.11 以降では、`yyjson::with_validation` と一緒に何らかの `WriteFlag` を `write` に渡すと、`WriteFlag::NoFlag` であっても、実数を書き出せる対象の型について `yyjson::read<T>` がインスタンス化されます。各 `from_json` がコンパイルできなければなりません。フラグを省略してこの要件を回避できるのは、`T` が `yyjson::value` を保持できない場合だけです。

### 検証で保証できないこと { #what-validation-cannot-guarantee }

[2 回目の検証を行う場合](#when-validation-reads-the-output-back)を除き、検証に成功しても `yyjson::read<T>` が出力を受け入れる保証はありません。数値制約では出力する数値を使いますが、述語や `from_json` 内の検証では C++ の値を使います。`long double` での精度の低下や、`float` を返す caster での精度の低下によって判定結果が変わることがあります。また、書き出し処理はある `to_json` の戻り値を次の呼び出しにムーブして渡すため、検証では `to_json` が const の値とムーブした値から同じ JSON を生成することを前提とします。

検証では、不正な UTF-8 を `ReadFlag::AllowInvalidUnicode` で読み込む場合と同様に扱います。それでも `WriteFlag::AllowInvalidUnicode` を渡さずに書き出すと `yyjson::write_error` が送出されます。

### シリアライズエラー { #serialization-errors }

`validate` と `yyjson::with_validation` を指定した `write` は、どちらも次のエラーを書き出し時の例外型で報告します。

| 無効な状態 | 例外 |
| --- | --- |
| 内部タグを入れるオブジェクトがない、タグが現在の候補と一致しない、または名前のない `std::monostate` に隣接タグのフィールドが存在します。 | `std::invalid_argument` |
| `yyjson::extra_keys` または `yyjson::pattern_properties` のマップにフィールドまたはタグのキーが含まれています。 | 構造体の制約を検証する前に `std::invalid_argument` |
| 名前で書き出す列挙型が、マップのキーとして使う場合も含め、名前のない値を持っています。 | `yyjson::write_error` |
| ムーブ元の `yyjson::indirect` または `std::indirect` が値を保持していません。 | `std::invalid_argument` |

### バリアントの候補 { #variant-alternatives }

検証は現在の候補から始めます。`yyjson::any_of_variant` と `yyjson::one_of_variant` では、その候補の `yyjson::alt` の設定も適用します。

*   **内部タグまたは隣接タグ：** 一致し得るのは、名前で指定した候補だけです。エラーもその候補に起因します。
*   **タグのないバリアント：** 現在の候補の検証に失敗しても、シリアライズした JSON を別の候補が受け入れることがあります。例えば、`std::variant<std::multimap<std::string, int>, yyjson::value>` では、`yyjson::value` が重複するキーを受け入れるため、キーが重複しても検証に成功することがあります。出力を読み戻すと、別の候補が選ばれ、その候補が無視するキーが失われることがあります。どの候補も一致しない場合、検証では読み込みエラーを報告します。
*   **一致する候補を 1 つに限定する場合：** `yyjson::one_of_variant` は、どの候補か一意に決まらない出力も拒否します。例えば、`what()` は `the value matches more than one alternative; reading V: the alternatives 0 and 1 match` と報告することがあります。

シリアライズした JSON を使って候補を試すときは、`yyjson::reject_missing_keys` と同様にキーの欠落を拒否します。書き出し用のスキーマは、これらのキーを[必須](rules-fields.md#default-values-and-required-keys)とします。

検証時に一時ドキュメントを確保せずに済むのは、次の 3 つの条件をすべて満たす場合だけです。

1.  現在の候補の検証がメモリを確保せずに成功します。内部タグには一時オブジェクトが必要なことがあります。
2.  現在の候補に、`yyjson::max_properties` のようにシリアライズしたメンバや要素の数を数える設定がありません。
3.  `yyjson::one_of_variant` の場合、同じ JSON を受け入れる候補がほかにないことをコンパイラが判定できます。

それ以外の場合は、検証時にバリアントをシリアライズし、その結果をパースして一時ドキュメントを構築します。

### ユーザ定義の caster { #user-defined-casters }

[ユーザ定義の caster](rules-constraints.md#values-that-a-caster-reads) の検証では、**`to_json` の出力**にフィールド、要素、サブスキーマ、型の制約を適用します。内部タグ付きのバリアントでは、読み込み時と同様に、そのオブジェクトにタグが含まれます。

*   **`to_json` の実行時：**
    *   戻り値が `bool`、整数、`double`、文字列の場合は、ドキュメントなしで検証できます。
    *   それ以外の場合は、検証時に値を書き出し、その JSON を一時ドキュメントに読み込みます。そのため、この値の検証にはメモリを確保します。違反が見つかった場合や、書き出しフラグで `double` の表記が変わる場合も同じ処理を行います。その際に `to_json` を再度呼び出します。
    *   値を含む構造体の検証ですでに書き出し後のオブジェクトが必要な場合は、そのドキュメントを使います。
    *   `yyjson::with_validation` を指定した `write` は、書き出しのために `to_json` を再度呼び出します。
    *   `to_json` が構造体など別の型を返す場合、検証ではその型とその中にネストした型の制約も適用します。内部タグは出力されるオブジェクトの一部です。
*   **非有限数が `null` になる場合：**
    *   `WriteFlag::InfAndNanAsNull` を指定すると、検証時に書き出した JSON を読み込みます。読み込み先の型は、その位置の caster の `from_json` に通常の読み込みで渡す引数の型です。この JSON を読み込むのは、値に NaN または無限大が含まれ、それが `null` として書き出される場合だけです。`yyjson::with_caster<T, X>` でも同様です。
    *   フィールドの読み込みでは、フィールドに代入する `from_json` が caster にあれば、それを使います。ほかの位置での読み込みでは、値を返す `from_json` が caster にあれば、それを使います。
    *   この検証では、検証対象の caster の `from_json` は呼び出しません。引数の型に読み込む際に、その型の中にあるほかの caster の `from_json` を呼び出します。読み込みには、`double` のフィールドの場合と同じく `yyjson::reject_null_as_missing` を使います。
    *   引数の型と書き出した値の型が同じ場合、検証では `null` だけを 1 つずつ読み込みます。
    *   `from_json` が JSON の値を直接受け取る場合、`null` を受け入れるかどうかを決められるのは caster だけです。この場合は検証をスキップします。
*   **デフォルトの変換と制約のない値：**
    *   `X` に `to_json` がない場合、`yyjson::with_caster<T, X>` は `T` の通常の書き出し処理と制約を使います。
    *   caster を使う値と `to_json` の戻り値がどちらも検証を必要としない場合、検証時には `to_json` をスキップします。

### コンパイラが検証を省略できる場合 { #when-the-compiler-can-omit-validation }

検証では読み込み時と同じ方法で再帰の深さを数え、`CPPYYJSON_RECURSION_DEPTH_LIMIT` を超えると `yyjson::bad_cast` を送出します。再帰的でない型では、コンパイラが検証をすべて省略できることがよくあります。

型自体またはネストしたいずれかの型に次のいずれかがある場合、コンパイラは検証を残します。

*   制約、再帰型、構造体の `yyjson::reject_missing_keys`、フィールドの `yyjson::required` のいずれか。
*   候補と矛盾する可能性のある内部タグ、または隣接タグを保持するフィールド。
*   `yyjson::extra_keys` または `yyjson::pattern_properties` のマップ、あるいは文字列をキーとする `std::multimap` のように重複するキーを出力できる型。
*   `yyjson::any_of_variant` または `yyjson::one_of_variant` の `yyjson::alt` 設定、あるいは `yyjson::one_of_variant` で同じ値を受け入れ得る複数の候補。
*   JSON にフィールド、要素、型のいずれかの制約があるユーザ定義の caster、またはそれ自体に検証が必要な `to_json` の戻り値。
*   デフォルト構築可能な構造体に属するか、`yyjson::default_from<f>` を指定した `std::optional` フィールド（[省略した optional](#object-members-and-omitted-defaults) が読み込み時に再び値を持つことがあるため）。

それ以外の場合、`validate` が行うのは、`WriteFlag::InfAndNanAsNull` 指定時の非有限数の検索と、必要に応じて行う[出力の 2 回目の検証](#when-validation-reads-the-output-back)だけです。

## 制約の指定数と文字数の上限 { #limits }

ライブラリは各フィールドの制約をコンパイル時に固定長の配列に構築します。`yyjson::prefix_items` の各位置と、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` の各サブスキーマには、次の上限があります。

| 項目 | 上限 |
| --- | --- |
| `yyjson::prefix_items` の位置の数、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` のサブスキーマ数 | 16 |
| 1 つの位置またはサブスキーマ内のサブスキーマとコンビネータの数 | 8 |
| 1 つの位置またはサブスキーマ内の `yyjson::const_` と `yyjson::enum_` の値の数 | 16 |
| 1 つの位置またはサブスキーマ内のパターン数 | 8 |
| 1 つの位置またはサブスキーマ内の文字列の文字数。`yyjson::required("key", ...)` のキーごとに 1 文字分、128 文字以上のキーでは 2 文字分を加算 | 256（C++26 では上限なし） |

サブスキーマが上限を超えるとコンパイルエラーになります。これらの位置やサブスキーマの外でフィールドに指定する制約には、このような上限はありません。

## 制約のコスト { #the-cost-of-constraints }

制約によって処理が増えるのは、その制約を宣言したフィールドだけです。`yyjson::format` はメタデータなので、検証は増えません。コストの差が最も大きくなるのは、多数の要素を比較する場合、一時ドキュメントを構築する場合、エラー後に変換を繰り返す場合です。

### 等価性と一時ドキュメント { #equality-and-temporary-documents }

*   `yyjson::unique_items` は要素のすべてのペアを比較するため、所要時間は要素数の 2 乗に比例して増えます。数値、列挙型、文字列、またはそれらのペアを要素とする範囲で、要素数が 16 を超える場合は、先にソートします。信頼できない JSON からほかの範囲を読み込む場合は、`yyjson::max_items` でサイズを制限します。
*   `yyjson::const_`、`yyjson::enum_`、`yyjson::unique_items` は JSON の値を比較します。型付きの値で比較しても同じ結果になるのは、一部の型だけです。次の型では、これらのキーワードを指定しても直接読み込みを行います。
    *   `bool`、整数型（`char`、`wchar_t`、`char8_t`、`char16_t`、`char32_t` を除く）、`std::string`、`std::string_view`、列挙型。
    *   これらのいずれかの型を保持する `std::optional`。
    *   これらの型を要素とする `std::vector`、`std::deque`、`std::array`、またはこれらのうち 1 種類の型だけを要素とする `std::tuple`、`std::pair`。
    *   `std::vector<std::optional<int>>` のように、これらの型をネストしたもの。`std::optional` を保持する `std::optional` は含みません。
*   ほかの型では、`yyjson::read<T>` はまず JSON をドキュメントに読み込み、そのドキュメント上でキーワードを検証します。次の位置が該当します。
    *   構造体、集合、マップ、`double`、異なる 2 つの型のペアなど、ほかの型の要素に対する `yyjson::unique_items`。
    *   `float`、`double`、バリアントに対する `yyjson::const_` または `yyjson::enum_`。
    *   ほかの型に対する `yyjson::const_` または `yyjson::enum_` 内の `yyjson::json_text`。
    *   [ユーザ定義の caster](rules-constraints.md#values-that-a-caster-reads) を使う型の下にある `yyjson::unique_items` または `yyjson::json_text`。
    *   `yyjson::extra_items` を指定したフィールドで、その制約が範囲のユーザ定義の caster に渡す元の JSON を検証する場合。
*   集合やマップの直接読み込みでは、要素やメンバを読み込む前に入力の個数を数えることがあります。この追加の走査で、`yyjson::min_items` や `yyjson::max_properties` などのサイズの上下限を検証します。ドキュメントは必要ありません。
*   ドキュメントは yyjson が読み込んだとおりに数値を保持します。`9007199254740993.0` など 2<sup>53</sup> を超える実数は、最も近い `double` の値として読み込みます。64 ビットに収まらない整数も `double` として読み込みます。そのため、こうした 2 つの数値は、表記が異なっても比較すると等しくなることがあります。
*   `WriteFlag::AllowInvalidUnicode` と `WriteFlag::EscapeUnicode` を指定すると、`write` は文字列の不正なバイトを 1 バイトずつ `\uFFFD` として書き出します。[書き出し前の検証](#checking-a-value-before-writing)では、文字列のバイトを比較します。そのため、書き出すと同じテキストになる 2 つの文字列を受け入れます。
*   JSON の値の種類以外の型を指定した `yyjson::matches<T>` は、値を `T` に読み込みます。
*   [ユーザ定義の caster](rules-constraints.md#values-that-a-caster-reads) を使う型のフィールドに指定した制約は、caster が JSON の値を読み込んだ後にその値を検証します。長さと `yyjson::pattern` の検証では、文字列を再度読み込むことがあります。`yyjson::unique_items` は要素を JSON の値として比較します。`yyjson::read<T>` では、`yyjson::min_items` と `yyjson::max_items` は caster が走査しなかった配列を走査します。要素とメンバの制約およびコンビネータは、JSON の値を一時ドキュメントに再度読み込みます。`yyjson::validate` は `to_json` で値を書き出し、その JSON を一時ドキュメントに読み込みます。`bool`、数値、文字列の場合はこの処理を行いません。caster 自体で検証すれば、このコストはかかりません。

### 直接読み込みと再試行 { #direct-reads-and-retries }

*   対応する厳密な JSON の直接読み込みでは、ドキュメントを構築せずに、順序のある範囲での数値の `items` 制約違反を報告できます。`extra_items` を持つ `as_array` 構造体で、固定位置の要素に続く数値も対象です。その場合でも、構文を検証するためにテキストを走査することがあります。
*   構造体に必須フィールドかユーザ定義の caster を使うフィールドがあると、別のフィールドが制約を満たさない場合に入力全体の読み込みを再試行することがあります。例えば、`minimum` を満たさないと、`read<T>` が入力全体をパースしてドキュメントを構築し、すでに行った変換を繰り返すことがあります。必須フィールドの欠落でも、入力全体の読み込みを再試行することがあります。
*   再試行の判定には、入力にないフィールドの内側の型も使います。例えば、構造体にフィールド `a` と `b` があり、`b` の型が `std::optional<std::vector<T>>` だとします。`T` に必須フィールドやユーザ定義の caster があると、入力に `b` がなくても、`a` の数値が `items` 制約に違反したときに入力全体を読み直すことがあります。`from_json` の引数の型に必須フィールドがある caster も対象です。
*   型エラーでは、問題のある値だけにドキュメントが必要なことがあります。例えば、`e` が必須で `s` が文字列フィールドの場合、`{"e":1,"s":1}` の読み込みでは 2 番目の `1` だけをパースしてその型を特定できます。`yyjson_simd_read_opts` が呼び出されたというだけでは、入力全体をパースしたとは限りません。
*   translator は、数値の `items` 制約を持つ C++ の型を引数に取ることができます。例えば、`from_json(std::vector<Term>)` は、各インデックスに境界値を設定した項を受け取れます。直接読み込みでは、ドキュメントを構築せずに `from_json` の呼び出し前にインデックスの制約違反を報告できます。それでも、読み込みポリシー、必須フィールド、バリアント、別の caster によっては、ドキュメントを使って入力全体の読み込みを再試行することがあります。この最適化を適用しても、`merge_into` がパッチの読み込み前に行う検証は省略されません。
*   順序のある整数の範囲が 2 重にネストしている場合、直接読み込みでは数値の `items(items(...))` 制約に違反した位置をテキスト内で特定できます。例えば、`std::vector<std::vector<int>>` に `items(items(maximum(5)))` を指定すると、ドキュメントなしで違反した整数を報告できます。行に対するほかの制約や独自の変換がある場合は、フィールドの一時ドキュメントが必要なことがあります。浮動小数点数の範囲をネストした場合は、読み込みに成功するときでもそのドキュメントが必要なことがあります。

### 挿入と副作用 { #insertion-and-side-effects }

*   登録済みの `array_sink` は、入力全体のドキュメントから要素を受け取ります。後で読み込みに失敗する場合でも、それまでに要素を受け取ることがあります。読み込み処理が DOM にフォールバックしても、その `append` の呼び出しは繰り返しません。通常の範囲では、読み込みに成功した場合でもフォールバックによって挿入を繰り返すことがあります。バリアントの候補を別々に試す場合や明示的にキャストする場合は、同じ入力が再度渡されることがあります。
*   ルートにある独自の範囲が直接読み込みの対象であれば、最初の `push_back` の前に構文を検証します。要素にドキュメントが必要な場合は、その要素だけをキャストできます。ほかの型や読み込みフラグでは、入力全体のドキュメントが必要なことがあります。
*   [読み込み専用の配列シンク](conversions.md#read-only-array-sinks)の場合、読み込み時に最初の `append` の前に `yyjson::annotations<T>` の配列制約を検証します。要素を渡した後に、外側のフィールドの制約の検証に失敗することがあります。
*   `read_into` または `merge_into` が失敗しても、読み込み先は有効な状態を保ちます。[マージ前の検証](#how-constraints-are-checked)によって読み込み先が変更されずに済む場合を除き、内容は未規定です。

### 出力を読み戻すコスト { #reading-serialized-output }

[2 回目の検証](#when-validation-reads-the-output-back)では、出力全体を `T` としてパースし、ドキュメントのメモリを確保します。yyjson 0.11 以降では、`yyjson::value` を保持できる対象の型には、制約がなくても `yyjson::with_validation` を指定して `write` を呼び出すたびにこのコストがかかります。`validate(t)` もこの検証のために値をシリアライズします。実数も `yyjson::value` も保持できない型では、この検証は不要です。
