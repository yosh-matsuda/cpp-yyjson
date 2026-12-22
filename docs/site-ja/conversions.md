# 変換規則 { #conversion-rules }

テキストと DOM のどちらを扱う場合も、JSON での表現は型によって決まります。例えば、入れ子のベクタは配列の配列に、文字列をキーとするマップはオブジェクトになります。

*   **テキストからの変換：** [データバインディング API](direct-read-write.md) を使います。`yyjson::read<T>` は値を構築し、`yyjson::read_into` は値を置き換え、`yyjson::merge_into` はパッチを適用します。`yyjson::write` は JSON テキストを生成します。
*   **ドキュメントからの変換：** [DOM API](dom.md) を使います。`yyjson::cast<T>` は JSON 値を `T` に変換します。逆に、C++ の値からは次のように `yyjson::value`、`yyjson::array`、`yyjson::object` を構築します。

```cpp
using namespace yyjson;

auto val = value(3);
// -> 3
auto num = cast<int>(val);
// -> 3

auto arr = array(std::vector<std::vector<int>>{{1, 2}, {3, 4}});
// -> [[1,2],[3,4]]
auto vec = cast<std::vector<std::vector<int>>>(arr);
// -> {{1, 2}, {3, 4}}

auto obj = object(std::map<std::string, double>{{"first", 1.5}, {"second", 2.5}, {"third", 3.5}});
// -> {"first":1.5,"second":2.5,"third":3.5}
auto map = cast<std::map<std::string, double>>(obj);
// -> {{"first", 1.5}, {"second", 2.5}, {"third", 3.5}}
```

## 変換規則の一覧 { #conversion-topics }

*   **組み込みの変換：** [数値とコンテナ](#type-conversion-table)、`std::optional`、スマートポインタ、タプルなどの[標準ライブラリの型](rules-standard.md#standard-library-types)、[変換に制限がある型](#types-that-do-not-convert)を扱います。
*   **構造体：** [リフレクション](rules-structs.md#reflection)を使うと、登録しなくてもフィールドを検出できます。フィールドを明示的に列挙するには [`VISITABLE_STRUCT`](rules-structs.md#visitable_struct) を使います。フィールド名を変更する、フィールドを省略する、[デフォルト値や必須キー](rules-fields.md#default-values-and-required-keys)を指定する、構造体を [1 つの値](rules-fields.md#a-struct-as-the-value-of-its-field)や[配列](rules-fields.md#a-struct-as-a-json-array)で表すといった場合には、[アノテーション](rules-fields.md#annotations)を使います。
*   **列挙型とバリアント：** [列挙型](rules-enums.md#enumerations)には名前または整数を使います。[タグなしバリアント](rules-variants.md#untagged-variants) は候補を順に試し、必要に応じて[制約](rules-variants.md#alternatives-with-constraints)も適用します。[タグ付きバリアント](rules-tags.md#tagged-variants) はキーで候補を選び、隣接タグでは JSON の `null` に対応する `std::monostate` を指定できます。
*   **その他の表現：** [フィールドに JSON 値を保持する](rules-dom.md#json-values-as-fields)、深さの上限内で[再帰型](rules-recursive.md#recursive-types)をモデル化する、[ユーザ定義の caster](rules-casters.md#user-defined-casters) を用意するといった方法があります。

**優先順位：** ユーザ定義の caster、`VISITABLE_STRUCT`、コンパイル時リフレクションやその他の組み込みの変換の順に優先されます。入力の検証については[検証規則](validation.md)を、関数のシグネチャについては[リファレンス](reference.md)を参照してください。

## 型変換表 { #type-conversion-table }

| C++ の型 | JSON での表現 | 変換の詳細 |
| --- | --- | --- |
| `bool` | 真偽値 | `true` と `false` のみです。`0` と `1` は数値です。 |
| 整数型 | 数値 | 値は変換先の型で表せる整数でなければなりません。`2.0` は変換できますが、`1.5` は変換できません。 |
| `float`、`double` | 数値 | 通常、`0.1f` は `0.1` として書き出されます。同じ `float` の値を先に `double` に変換すると `0.10000000149011612` になります。 |
| `std::string` | 文字列 | 文字の配列は JSON 文字列ではありません。 |
| `std::vector<int>` | 配列 | 入力順も重複要素も保持します。 |
| `std::set<int>`、`std::unordered_set<std::string>` | 配列 | 読み込み時に入力順に挿入し、等しい要素のうち最初のものを残します。マルチセットではすべて残します。 |
| `std::map<std::string, int>` | オブジェクト | 各キーが JSON のメンバ名になります。[キーの型](#conversions-that-may-surprise)によっては、ペアの配列になることがあります。 |
| 文字列をキーとするペアのシーケンス | オブジェクト | 読み込み時には、要素数が 2 の配列を並べた配列も受け付けます。 |

**ペアとして扱う型：** 要素数が 2 で最初の要素が文字列なら、`std::pair<std::string, int>`、`std::tuple<std::string, int>`、`std::array<std::string, 2>` など、タプルと同様に扱える型はすべて該当します。例えば、`std::vector<std::array<std::string, 2>>{{"a", "b"}}` は `{"a":"b"}` になります。

**浮動小数点数の書き出し：** 書き出しには、読み戻したときに元の `float` の値と一致する最短の十進表記を使います。バージョン 0.11.0 より前の外部の yyjson を使う場合は、代わりに `double` として書き出します。

**変換の失敗：** 入力が型に合わない場合は `yyjson::bad_cast` 例外が発生し、通常は[原因となった値を特定できます](rules-errors.md#conversion-errors)。`yyjson::object` または `yyjson::array` のフィールドに種類の異なる JSON 値を渡すと、`read<T>`、`read_into`、`merge_into` はパスと位置を示しますが、C++ の型に関する注記はありません。この場合、DOM の `cast<T>` はパスを示しません。変換先の型がサポート対象外の場合は[コンパイルエラー](rules-errors.md#compile-errors)になります。

### 読み込み専用の配列シンク { #read-only-array-sinks }

シンクは `append` を通じて配列の要素を受け取ります。要素を保存することも、受け取るたびに処理することもできます。`T` を初めて変換する前に、`yyjson::array_sink<T>` を特殊化します。特殊化では、要素の型と、読み込み時に各要素をシンクに渡す方法を指定します。

```cpp
struct Total
{
    int sum = 0;
    void add(int n) { sum += n; }
};

template <>
struct yyjson::array_sink<Total>
{
    using value_type = int;
    static void append(Total& out, value_type n) { out.add(n); }
};

auto total = yyjson::read<Total>("[1,2]");  // total.sum == 3
```

`T` に `value_type`、`push_back`、イテレータは必要ありません。`read<T>` と DOM の `cast<T>` は `T()` で空のシンクを構築します。各要素を `array_sink<T>::value_type` に変換し、入力順に `append` を呼び出します。この静的関数の戻り値の型は `void` です。要素は値、const 参照、右辺値参照のいずれでも受け取れます。

#### 要素の受け渡しと再試行 { #delivery-and-retries }

配列シンクは入力テキストをストリーム処理しません。シンクがコンテナや構造体の中にある場合も、`read<T>` は入力全体を解析してドキュメントを構築してから要素を渡します。変換先に加えてドキュメントのメモリも見込んでください。ルートがシンクの場合、数値に対する `items(...)` 制約に違反する入力は、ドキュメントを構築する前に拒否できることがあります。

要素の変換中や `append` の実行中に例外が発生した場合、それまでの呼び出しが外部に影響を及ぼしている可能性があります。読み込み処理が DOM にフォールバックしてそれらの呼び出しを再試行することはありません。

`std::variant` や `yyjson::any_of_variant` の候補を個別に試すと、同じ入力が別々のシンクのインスタンスに渡ることがあります。`cast<T>` を明示的に呼び出した場合も同様です。それらのインスタンスが同じ外部状態に影響を及ぼすことがあります。

`one_of_variant` ではシンクを含む候補を読み込めません。一致する候補を数えるときと、呼び出し時のポリシーに従って結果を構築するときに、同じ候補を計 2 回読み込まなければならない場合があるためです。

#### 範囲の登録が不要な場合 { #when-a-range-needs-no-registration }

範囲に通常の方法で要素を挿入するには、`std::vector<int>` など、集成体ではない範囲を使ってください。読み込み時にその範囲に直接要素を格納できます。読み込みが成功した場合でも、フォールバックによって `push_back` が再度呼び出されることがあります。`Total` の例のように、シンクとして登録すれば範囲のインターフェースを持たない型も使えます。

`begin()` と `end()` を持つ[リフレクション対象の集成体](rules-structs.md#reflection)は、通常はオブジェクトとして読み込みます。入力範囲である基底クラスを 1 つだけラップする集成体にアノテーションがなければ、範囲として変換できます。末尾の `extra_items` では、登録後もその範囲の `clear` と `push_back` を使います。

例えば、`Samples` は非公開のデータメンバを持つため、集成体ではありません。シンクとして登録する必要はありません。

```cpp
class Samples
{
    std::vector<int> values_;

public:
    using value_type = int;
    auto begin() const { return values_.begin(); }
    auto end() const { return values_.end(); }
    void push_back(int value) { values_.push_back(value); }
};

auto samples = yyjson::read<Samples>("[1,2]");
```

配列の末尾を受け取るコンテナに文字列やビューを格納する場合は、挿入時にコンテナ自身が文字列データを所有するようにしてください。入力テキストの読み込み後も使うデータを、借用したままにはできません。[所有権の検査](api-concepts.md#limits-of-the-ownership-check)では、コンテナ内部の非公開の記憶領域までは調べられません。

#### 配列シンクの制約と対応する操作 { #constraints-and-supported-operations }

配列の制約は `yyjson::annotations<T>` に指定します。読み込み時には、`append` を初めて呼び出す前に、入力配列に対して `items(...)`、`min_items`、`max_items`、`unique_items`、`contains(...)` を検査します。これらの制約の対象は JSON 値です。変換後の C++ の要素やシンクは検査できません。型固有の検査は要素の型に指定します。

要素を渡した後に、シンクを含むフィールドの制約に違反していると判明することがあります。`json_schema<T>()` は、`array_sink<T>::value_type` のスキーマと配列の制約を使って配列を記述します。入力がそのスキーマを満たしていても、`append` が要素を拒否することがあります。

ムーブ代入できるシンクの場合、`read_into` と `merge_into` は変換先を新しいシンクで置き換えます。既存のシンクに要素を追加することはありません。`write`、`validate`、`write(..., with_validation)`、書き出し用のスキーマではシンクを使えません。

### 変換できない値 { #values-that-do-not-convert }

次の変換では、いずれも `yyjson::bad_cast` 例外が発生します。

*   JSON の null から `std::string` や `std::string_view` などの文字列型への変換。null になり得る文字列には `std::optional<std::string>` を使ってください。
*   JSON の数値から整数型への変換（その型で表せる整数を除く）。小数部のない実数は変換でき、`2.0` は `2` に、`1e2` は `100` になりますが、`1.5`、`NaN`、`1e300` は変換できません。
*   `1e39` など、丸めると無限大になる JSON の数値から `float` への変換。丸めると `float` の最大値になる数値や、アンダーフローでゼロになる数値は変換でき、`ReadFlag::AllowInfAndNan` で読み込む正負の無限大と NaN も変換できます。
*   JSON の数値や真偽値から `std::vector<int>` などのコンテナへの変換。C++ では整数をサイズとしてコンテナを構築できますが、この変換はできません。
*   JSON 配列から `std::string` などの文字列型への変換。`std::vector<char>` など、ほかの文字範囲には配列から変換できます。
*   JSON 配列から `std::array`、C 配列、`std::pair`、`std::tuple` など、要素数が固定の型への変換（配列の要素数が指定の数と一致する場合を除く）。`[1]` も `[1, 2, 3]` も `std::array<int, 2>` には変換できません。
*   JSON オブジェクトから要素数が固定の型への変換。例外は[キーと値のペア](rules-standard.md#standard-library-types)を要素とする `std::tuple`、`std::array`、C 配列で、要素数とメンバ数が一致するオブジェクトを読み込めます。`std::pair` では JSON オブジェクトを読み込めません。
*   JSON 配列から `std::inplace_vector` や `boost::container::static_vector` など、容量がコンパイル時に決まる範囲への変換で、配列が容量を超える場合。キーと値のペアを要素とするこうした範囲に JSON オブジェクトを読み込む場合も同様です。読み込み時に発生するのは範囲の例外ではなく、`yyjson::bad_cast` です。`capacity()` が静的関数なら、その範囲の容量は固定です。ライブラリは `T::static_capacity` から容量を取得しますが、`T::capacity()` が `static constexpr` の場合はこの関数からも取得できます。`boost::container::small_vector` には `static_capacity` がありますが、`capacity()` は静的関数ではありません。容量は可変で、どのサイズの配列でも読み込めます。[スキーマ](json-schema.md)では、容量を `maxItems` で表し、オブジェクトの場合は `maxProperties` で表します。
*   オブジェクト以外の JSON 値から、[リフレクション](rules-structs.md#reflection)や `VISITABLE_STRUCT` で変換する構造体への変換。C++20 では 1 つの値で集成体の最初のフィールドを初期化できますが、この変換はできません。オブジェクト以外の JSON 値を構造体に読み込むには、[translator](rules-casters.md#translator) を定義してください。

C++ では真偽値と数値を相互に変換できますが、JSON の読み込みでは両者を区別します。

*   `bool` に読み込めるのは JSON の `true` と `false` だけです。数値、文字列、null は変換できません。
*   整数型や浮動小数点型には `true` も `false` も読み込めません。
*   クラスに `true` と `false` を読み込むには `bool` を受け取るコンストラクタが必要です。数値を読み込むには数値を受け取るコンストラクタが必要です。`std::chrono::seconds` には真偽値を読み込めず、`struct Flag { Flag(bool); };` には数値を読み込めません。

### 注意が必要な変換 { #conversions-that-may-surprise }

読み込み時には、数値を直接変換する場合とコンストラクタを呼び出す場合を区別します。バリアントの候補の順序やマップのキーの JSON 表現も考慮します。

*   **バリアントの候補の順序：** `std::variant` は、[オブジェクトの場合は構造体の候補を優先](rules-variants.md#untagged-variants)した上で、値を受け付ける最初の候補を選びます。`std::variant<int, double>` は `1.5` を `double` として読み込みますが、`2.0` は `int` の `2` として読み込みます。`double` を先頭にすると、すべての数値を `double` として読み込みます。
*   `struct Count { Count(int); };` など、数値から構築できるクラスには、コンストラクタの引数の型に C++ で変換できる JSON の数値をすべて読み込めます。例えば、`1.5` は `Count(1)` になります。小数部のある実数を拒否するのは、変換先が整数型または列挙型そのものの場合だけです。
*   `char`、`signed char`、`unsigned char`、`std::int8_t`、`std::uint8_t` は数値として扱い、`std::u8string`、`std::u16string`、`std::u32string`、`std::wstring` は数値の配列として書き出します。JSON 文字列になるのは `char` の範囲だけです。
*   この 4 種類の文字列型には読み戻せず、いずれも `yyjson::readable` は false です。このような数値の配列を読み込むには、`std::vector<char8_t>` など、その文字型を要素とする `std::vector` を使ってください。
*   構造体への読み込みでは、構造体にないキーを無視します。キーがないフィールドは、[デフォルト値がある場合や必須の場合](rules-fields.md#default-values-and-required-keys)を除き、`T()` での値を保持します。規則の詳細は[未知のキーと欠落したキー](validation.md#unknown-and-missing-keys)および[重複するキー](validation.md#repeated-keys)を参照してください。[読み込みポリシー](rules-policies.md#read-policies)を適用すると、読み込み時にこうしたキーを拒否します。

#### ペアの配列で表すマップ { #maps-represented-as-arrays-of-pairs }

`std::map<int, int>` の書き出し結果は `[[1,2]]` で、`{"1":2}` ではありません。通常、オブジェクトのキーには文字列か[列挙型](rules-enums.md#enumerations)が必要です。ユーザ定義の caster、`VISITABLE_STRUCT`、リフレクションでキーを変換する場合も、キーのクラスが文字列に変換できるかどうかにかかわらず、配列で表します。これには `final` の caster も含まれますが、バージョン 2.2 ではこのようなクラスに対してオブジェクトを生成していました。`std::string` 用の独自の caster があっても、`std::string` と `std::string_view` は引き続きオブジェクトのキーになります。

特定のマップフィールドをオブジェクトとして読み書きするには、[`decimal_keys` または `key_caster<C>`](api-annotations.md#map-keys) を使います。変換の対象は、そのフィールドのキーだけです。

配列で表すマップには、次の規則が適用されます。

*   `[[1,2]]` のように `[key, value]` のペアを並べた配列として書き出し、同じ形式から読み戻します。
*   配列に同じキーが 2 回現れると、最初の値を残します。`std::multimap` はすべての値を残します。
*   `merge_into` は範囲と同様に、こうしたマップも全体を置き換えます。
*   JSON オブジェクトにするには、[translator](rules-casters.md#translator) を使ってマップを `std::map<std::string, int>` に変換してください。

### 変換に制限がある型 { #types-that-do-not-convert }

次の型には専用の変換規則がありません。ただし、JSON のスカラー値や null から構築できる型には、その値を読み込めます。これらの型の代わりに、右端の列に示す方法を使います。

| 型 | 書き出し | 読み込み | 代替手段 |
| --- | --- | --- | --- |
| 生ポインタ | 不可 | null のみ | `std::optional`、`std::unique_ptr`、`std::shared_ptr`、または [translator](rules-casters.md#translator) |
| `std::chrono` の時間間隔 | 不可 | `rep` の範囲内の整数をカウント値として読み込み | 数値や文字列に変換する translator |
| `std::chrono` の時点 | 不可 | 不可 | 数値や文字列に変換する translator |
| `std::function` | 不可 | null のみ | [`yyjson::skip`](rules-fields.md#skipped-fields) または `VISITABLE_STRUCT` でフィールドを除外 |
| `std::any` | 不可 | 不可 | 同上 |
| 共用体 | 不可 | 数値を最初のメンバに読み込み | 同上 |
| `std::mutex` などのムーブできない型 | 不可 | 不可 | 同上。ただし、構造体を書き出せるようになっても読み込みは不可 |
| 非公開フィールドを持つクラス | 不可 | 不可 | translator、またはフィールドが公開されている場合は `VISITABLE_STRUCT` |
| 独自のコンストラクタを持つ構造体 | 不可 | コンストラクタが受け取れる値 | 同上 |
| `std::forward_list` | 可 | 不可 | `std::vector` または `std::list` |
| 配列の `std::unique_ptr` | 不可 | null のみ | `std::vector` |

これらの型を含む構造体やコンテナなどを読み込むには、すべてのフィールドと要素を読み込める必要があります。書き出しも同様です。型がどの方向に変換できるかは、コンセプト `yyjson::readable<T>` と `yyjson::writable<T>` で分かります（[コンパイルエラー](rules-errors.md#compile-errors)を参照）。

### ヘッダ { #headers }

`cpp_yyjson.hpp` は、実装に使う型の標準ヘッダ（`<string>`、`<vector>`、`<optional>`、`<variant>`、`<memory>` など）をインクルードしますが、それ以外のコンテナのヘッダはインクルードしません。`<map>`、`<set>`、`<unordered_map>`、`<unordered_set>`、`<list>` を使う場合は、自分でインクルードしてください。
