# フィールドのマッピングとデフォルト値 { #field-mapping-and-defaults }

デフォルトでは、リフレクションの対象となる構造体は、フィールドごとに 1 つのキーを持つ JSON オブジェクトに変換されます。アノテーションを使うと、C++ のレイアウトを保ったまま JSON の表現を変更できます。`@context` などのキーには `rename`、数値として書き出す ID には `transparent`、`[2,"always"]` のように位置で項目を識別するレコードには `as_array` を使います。

## アノテーション { #annotations }

`T` を初めて変換する前に、変数テンプレート `yyjson::annotations<T>` を特殊化します。型全体の設定は `yyjson::annotate(...)` に直接渡します。個々のメンバの設定は `yyjson::field("member", ...)` に記述します。JSON キーとメンバ名が異なる場合も、ここでは **C++ のメンバ名**を使います。

| 設定 | 対象 | 効果 | 参照先 |
| --- | --- | --- | --- |
| `yyjson::field("member", s...)` | 構造体 | フィールド `member` に以下の設定 `s...` を適用します | [JSON キー](#json-keys) |
| `yyjson::rename("key")` | フィールド | JSON キー `key` でフィールドを読み書きします | [JSON キー](#json-keys) |
| `yyjson::skip` | フィールド | フィールドを読み込みと書き出しの対象から除外します | [除外するフィールド](#skipped-fields) |
| `yyjson::required` | フィールド | `yyjson::strict` を指定しなくてもキーを必須とします | [デフォルト値と必須キー](#default-values-and-required-keys) |
| `yyjson::default_`、`yyjson::default_from<f>` | フィールド（`default_` は構造体にも指定可） | フィールドにデフォルト値を設定します。キーを省略でき、デフォルト値と等しい値は書き出しません | [デフォルト値と必須キー](#default-values-and-required-keys) |
| `yyjson::emit_defaults` | デフォルト値があるフィールド | 通常のデフォルト値は書き出しますが、オブジェクト内の番兵値は引き続き省略します | [デフォルト値と必須キー](#default-values-and-required-keys) |
| `yyjson::minimum(m)` や `yyjson::items(s...)` などの[制約](rules-constraints.md#constraints) | フィールド | 制約を満たさない値を拒否します | [制約](rules-constraints.md#constraints) |
| `yyjson::not_`、`yyjson::if_then_else`、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` | フィールドまたは構造体 | サブスキーマを組み合わせた条件を満たさない値や構造体のオブジェクトを拒否します | [制約の組み合わせ](rules-conditions.md#combining-constraints)、[フィールド間の条件](rules-conditions.md#conditions-between-fields) |
| `yyjson::property("key", s...)` | 構造体または構造体を保持するフィールド | キーに対応する値に設定 `s` を適用します | [制約](rules-constraints.md#constraints)、[フィールドに指定するオブジェクトのキーワード](rules-conditions.md#keywords-of-an-object-at-a-field) |
| `yyjson::required("key", ...)`、`yyjson::dependent_required` | 構造体または構造体を保持するフィールド | 構造体を表すオブジェクトに、設定で必須としたキーがなければ、そのオブジェクトを拒否します | [他のキーを必要とするキー](rules-conditions.md#keys-that-need-other-keys)、[フィールドに指定するオブジェクトのキーワード](rules-conditions.md#keywords-of-an-object-at-a-field) |
| `yyjson::extra_keys`、`yyjson::pattern_properties("regex")` | 構造体のマップ型フィールド | どのフィールドにも対応しないキー、またはパターンに一致するキーを受け取ります | [どのフィールドにも対応しないキー](validation.md#keys-that-no-field-names)、[パターンに一致するキー](validation.md#keys-that-a-pattern-matches) |
| `yyjson::additional_properties(false)`、`yyjson::min_properties(n)`、`yyjson::max_properties(n)`、`yyjson::property_names(s...)` | 構造体 | 構造体のオブジェクトに未知のキーがある場合、メンバ数が下限未満または上限を超える場合、あるいは `s` を満たさないキーがある場合に、そのオブジェクトを拒否します | [未知のキーを許さない構造体](validation.md#closed-structs)、[JSON オブジェクトのメンバ数](validation.md#the-number-of-members-of-a-struct)、[JSON のキー名](validation.md#the-names-of-the-members-of-a-struct) |
| `yyjson::reject_unknown_keys` などの[読み込みポリシー](rules-policies.md#read-policies) | 構造体 | 構造体を読み込むたびにポリシーを適用します | [ポリシーの指定](rules-policies.md#giving-the-policies) |
| `yyjson::transparent` | 構造体 | 構造体を唯一のフィールドの値として読み書きします | [`transparent` で構造体を 1 つの値として表す](#a-struct-as-the-value-of-its-field) |
| `yyjson::as_array` | 構造体 | 構造体を各フィールドが要素となる JSON 配列として読み書きします | [構造体を JSON 配列として扱う](#a-struct-as-a-json-array) |
| `yyjson::extra_items` | `yyjson::as_array` を指定した構造体で、読み書きの対象となる最後のフィールド | 固定位置の要素に続く、残りの要素を受け取ります | [構造体を JSON 配列として扱う](#a-struct-as-a-json-array) |
| `yyjson::items(false)`、`yyjson::min_items(n)` などの配列全体の設定 | `yyjson::as_array` を指定した構造体 | 末尾に余分な要素がある配列や、設定を満たさない配列を拒否します | [構造体を JSON 配列として扱う](#a-struct-as-a-json-array) |
| `yyjson::adjacent_tag(key, ids)` | `std::variant` 型のフィールド | 同じ階層の別のキーを使って候補の型を選びます | [タグ付きバリアント](rules-tags.md#tagged-variants) |
| `yyjson::internal_tag(key, ids)` | `std::variant` | バリアントのオブジェクト内のキーを使って候補の型を選びます | [タグ付きバリアント](rules-tags.md#tagged-variants) |
| `yyjson::enum_format::...`、`yyjson::enumerator("name", s...)` | 列挙型 | 名前と整数のどちらを使うかを選び、列挙子の名前を変更します | [列挙型](rules-enums.md#formats-and-renamed-enumerators) |
| `yyjson::schema_name`、`yyjson::title` などのメタデータ、`yyjson::schema`、`yyjson::schema_extend` | 型、フィールド | 型の [JSON Schema](json-schema.md) だけを変更し、読み込みにも書き出しにも影響しません | [型名](schema-customization.md#names-of-types)、[メタデータ](schema-customization.md#metadata)、[宣言したスキーマ](schema-customization.md#declared-schemas) |

C++26 の静的リフレクションを使うと、フィールドの設定をメンバ自体にも記述できます（[C++26 のアノテーション](#c26-annotations)を参照）。

### JSON キー { #json-keys }

`yyjson::rename` は、読み込みと書き出しの両方でキーを変更します。例えば、`@context` は C++ の識別子として無効なので、`Project` ではその値を `context` に格納します。アノテーションのない `name` フィールドは、名前をそのまま使います。

```cpp
struct Project
{
    std::string context;
    std::string type;
    std::string name;
};

template <>
inline constexpr auto yyjson::annotations<Project> =
    yyjson::annotate(yyjson::field("context", yyjson::rename("@context")),
                     yyjson::field("type", yyjson::rename("@type")));

auto project = yyjson::read<Project>(R"({"@context":"https://schema.org","@type":"Project","name":"x"})");
// -> Project{.context = "https://schema.org", .type = "Project", .name = "x"}
auto json = yyjson::write(project);
// -> {"@context":"https://schema.org","@type":"Project","name":"x"}
```

`VISITABLE_STRUCT` マクロでは、`yyjson::rename` の短縮記法として、メンバ名の代わりに次のように括弧で囲んだペアも指定できます。

```cpp
VISITABLE_STRUCT(Project, (context, "@context"), (type, "@type"), name);
```

*   キーを指定しなかったフィールドは、メンバ名をそのままキーに使います。
*   上の例のように、特殊化には `inline` を付けます。特殊化は定義なので、`inline` がないと、そのヘッダを複数の翻訳単位にインクルードしたときにリンクエラーになります。型を初めて使う前に特殊化を定義します。
*   フィールド名を使う箇所では、`cast`、`object(t)`、`value(t)`、`yyjson::read<T>`、`yyjson::write` のいずれもこのキーを使います。JSON キーはエスケープを解除してから比較するので、`"\u0040context"` の値も `context` に読み込まれ、書き出し時にはフラグの指定に従ってキーがエスケープされます。
*   `yyjson::annotations` は、コンパイル時リフレクションで変換する構造体にも、`VISITABLE_STRUCT` マクロで登録する構造体にも使えます。マクロで登録する場合は、マクロの前に特殊化を定義します。フィールドのキーはマクロ内のペアか `yyjson::field` のどちらか一方だけで指定します。
*   次の場合、`static_assert` でコンパイルエラーになります。
    *   `yyjson::field` で、存在しないメンバや未登録のメンバを指定した場合
    *   1 つのフィールドの名前を 2 回変更した場合、または同じ設定を 2 回指定した場合
    *   最終的に 2 つのフィールドのキーが同じになる場合

### 除外するフィールド { #skipped-fields }

コールバックなど、プログラム内部の状態を保持するフィールドには `yyjson::skip` を指定します。読み込みにも書き出しにも `on_change` の変換は不要です。

```cpp
struct Task
{
    std::string name;
    std::function<void()> on_change;
};

template <>
inline constexpr auto yyjson::annotations<Task> = yyjson::annotate(yyjson::field("on_change", yyjson::skip));

auto json = yyjson::write(Task{"x", [] {}});
// -> {"name":"x"}
```

*   除外したフィールドは書き出されず、読み込み時にはそのキーも未知のキーと同様に無視されます。別のフィールドにそのキーを割り当てることもできます。
*   除外するフィールドには、`std::function` やポインタなど、変換できない型も使えます。`const` メンバを除外しても、それが原因で構造体を読み込めなくなることはありません。
*   除外するフィールドには他の設定を指定できません。
*   `yyjson::read<T>`、`cast<T>`、`read_into` では、除外したフィールドの値は `T()` での値のままです。`merge_into` はそのフィールドの現在の値を保持します。
*   読み込み時には、構造体自体の要件を引き続き満たす必要があります。`yyjson::read<T>` と `cast<T>` では `T` がデフォルト構築可能かつムーブ可能であること、`read_into` と `merge_into` ではムーブ代入可能であることが必要です。そのため、`std::mutex` を除外した構造体は書き出ししかできず、`const` メンバや参照メンバを除外した構造体は `read_into` や `merge_into` では読み込めません。
*   `VISITABLE_STRUCT` は列挙したメンバだけを変換するので、除外するメンバはマクロに記述しないでください。このマクロで登録する構造体に `yyjson::skip` を指定すると、コンパイルエラーになります。

### デフォルト値と必須キー { #default-values-and-required-keys }

`int limit = 20;` のような初期化子は、C++ で `T()` を構築するときのフィールドの値を決めます。初期化子だけでは、`yyjson::strict` を指定したときに `limit` を**省略できません**。厳密な読み込みでキーの省略を許可し、通常の書き出しで `20` を省略するには、`yyjson::default_` を追加します。

| フィールドの宣言または設定 | 新規読み込み時にキーがない場合の値 | オブジェクトの通常の書き出し |
| --- | --- | --- |
| デフォルト値のアノテーションを明示しない `std::optional<U>` | `T()` での値（通常は `std::nullopt`） | 値がある場合だけ書き出します |
| `yyjson::default_` | `T()` での値 | その値と等しければ省略します |
| `yyjson::default_from<f>` | `f()` | `f()` と等しければ省略します |
| `yyjson::required` | ポリシーを指定しなくてもキーがなければエラー | フィールドを書き出します |

構造体に指定した `yyjson::default_` は、必須フィールド、optional 型のフィールド、個別にデフォルト値を指定したフィールドには適用されません。名前の変更や制約の追加だけなら適用されます。書き出し専用の構造体にデフォルトコンストラクタがない場合は、代わりにフィールドに `yyjson::default_from<f>` を指定します。`std::optional<U>`、`yyjson::nullable<U>`、スマートポインタ、`yyjson::indirect<U>` の場合、`f` は `U` を返します。`T()` の構築時に `f` は呼び出されません。

#### 書き出すデフォルト値の選択 { #choosing-which-defaults-to-write }

`Query` では `text` が必須です。読み込み時に `limit` や `user` がなければ値が補われますが、通常の書き出しではこれらのデフォルト値は省略されます。`version` にもデフォルト値がありますが、フィールドに `yyjson::emit_defaults` を指定しているため、出力に含まれます。

```cpp
std::string guest() { return "guest"; }

struct Query
{
    std::string text;
    int limit = 20;
    std::string user;
    int version = 1;
    std::optional<std::string> cursor;
};

template <>
inline constexpr auto yyjson::annotations<Query> = yyjson::annotate(
    yyjson::field("text", yyjson::required), yyjson::field("limit", yyjson::default_),
    yyjson::field("user", yyjson::default_from<guest>), yyjson::field("version", yyjson::default_, yyjson::emit_defaults));

auto q = yyjson::read<Query>(R"({"text":"cpp"})", yyjson::strict);
// -> Query{.text = "cpp", .limit = 20, .user = "guest", .version = 1, .cursor = std::nullopt}
yyjson::write(q);
// -> {"text":"cpp","version":1}
yyjson::write(q, yyjson::emit_defaults);
// -> {"text":"cpp","limit":20,"user":"guest","version":1}
yyjson::read<Query>(R"({"limit":5})");
// throws yyjson::bad_cast: the required key "text" is missing ... reading the key "text" of Query
```

`yyjson::write` に `yyjson::emit_defaults` を渡すと、オブジェクトツリー全体で通常のデフォルト値が出力に含まれます。どちらの指定方法でも、オブジェクト内の空の `std::optional` や[番兵値](#sentinel-defaults)は書き出されません。読み込み時に値と一緒にタグも必要なので、[`adjacent_tag`](rules-tags.md#tagged-variants) を保持するフィールドは、番兵値と等しい場合を除いて必ず書き出されます。

#### キーの欠落とマージパッチ { #missing-keys-and-merge-patches }

*   キーがない場合、`yyjson::read<T>`、`read_into`、`cast<T>` は宣言したデフォルト値を使います。`merge_into` は、キーがない場合は現在の値を保持し、`null` の場合はフィールドをデフォルト値に戻します。
*   [`yyjson::strict`](rules-policies.md#read-policies) と `yyjson::reject_missing_keys` では、デフォルト値があるフィールドだけを省略できます。どちらのポリシーも指定しない場合、デフォルト値を宣言していないフィールドは、`yyjson::required` を指定しない限り `T()` での値を保持します。
*   必須フィールドにはデフォルト値を設定できず、`std::optional` も使えません。構造体に [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired) を指定すると、列挙したキーがそれぞれ必須になります。

#### フィールドとデフォルト値の比較 { #comparing-a-field-with-its-default }

*   ライブラリは、JSON Schema の値の比較規則に従ってフィールドの値とデフォルト値を比較します。そのため、`-0.0` はデフォルト値の `0.0` と等しいとみなされ、`write` はこのフィールドを省略します。値をそのまま書き出すには `yyjson::emit_defaults` を使います。
*   ユーザ定義の caster で書き出す型の場合、ライブラリはその型の `operator==` で値を比較します。caster が `final` の場合は、バージョン 2.2 と同様に、代わりにその型のフィールドを比較します。
*   `default_from<f>` の `f` は、呼び出すたびに同じ値を返す必要があります。ライブラリはこの関数を 1 回呼び出し、比較に使う値を保持します。

#### 番兵値としてのデフォルト値 { #sentinel-defaults }

下限を明示する場合は非負の値が必要ですが、`Range::low` では「指定なし」を `-1` で表します。`yyjson::default_` を指定すると、読み込み時に `{}` は受け入れられますが、`{"low":-1}` は拒否されます。デフォルト値を書き出すよう指定しても、番兵値は省略されます。

ライブラリは、`yyjson::default_` または `yyjson::default_from<f>` で明示したデフォルト値を初回の比較時に 1 回だけ検査します。次の検査の**いずれか**に失敗すると、そのデフォルト値を番兵値として扱います。

1.  フィールドの[制約](rules-constraints.md#constraints)を満たすこと。
2.  フラグに `yyjson::emit_defaults` だけを指定して書き出せること。
3.  書き出した結果を `yyjson::strict` と `yyjson::reject_unknown_keys` を指定して読み込めること。

例えば、後の呼び出しで `yyjson::WriteFlag::AllowInfAndNan` を指定しても、無限大は 2 番目の検査に失敗します。

```cpp
struct Range
{
    int low = -1;
    int high = 10;
};

template <>
inline constexpr auto yyjson::annotations<Range> = yyjson::annotate(
    yyjson::field("low", yyjson::default_, yyjson::minimum(0)), yyjson::field("high", yyjson::default_));

yyjson::write(Range(), yyjson::emit_defaults);
// -> {"high":10}
yyjson::read<Range>("{}", yyjson::strict);
// -> Range{.low = -1, .high = 10}
yyjson::validate(Range());
// does not throw
```

*   `yyjson::min_properties` と `yyjson::emit_defaults` のどちらを指定しても、オブジェクト内の番兵値を強制的に書き出すことはできません。`yyjson::emit_defaults` は警告を出しません。[`as_array`](#a-struct-as-a-json-array) を指定した構造体では、配列の途中にある番兵値はその位置に残ります。
*   キーがない場合は、番兵値を検査せずに復元します。`yyjson::validate` も、オブジェクトで省略したフィールドを検査しません。
*   生成されるスキーマでは、キーは必須にならず、`default` も設定されません。
*   初期化子だけで番兵値になることはありません。例えば、デフォルト値のアノテーションを明示していない `std::optional` が値を持つ場合、通常どおり書き出しと検証を行います。

#### キーの欠落と null の区別 { #distinguishing-a-missing-key-from-null }

`yyjson::nullable<U>` はどの位置でも `null` を読み書きできます。キーを省略できる条件は `U` 型のフィールドと同じです。「キーがない」「明示的に `null` が指定されている」「キーがあり、値が null ではない」という 3 つの状態を区別して保持するには、`std::optional` で包みます。`Profile` の出力には必ず `email` キーがありますが、`age` キーはない場合があります。

```cpp
struct Profile
{
    std::string name;
    yyjson::nullable<std::string> email;
    std::optional<yyjson::nullable<int>> age;
};

yyjson::write(Profile{"Bob", std::nullopt, std::nullopt});
// -> {"name":"Bob","email":null}
yyjson::write(Profile{"Ann", "a@example.com", yyjson::nullable<int>()});
// -> {"name":"Ann","email":"a@example.com","age":null}
```

#### デフォルト値と null 許可の設定エラー { #invalid-default-and-nullability-settings }

次の組み合わせでは、コンパイラが `static_assert` でエラーを報告します。

*   `yyjson::required` とデフォルト値の併用、1 つのフィールドへの 2 つのデフォルト値の指定、デフォルト値のないフィールドへの `yyjson::emit_defaults` の指定
*   除外するフィールド、`yyjson::adjacent_tag` でタグを付けるフィールド、または透過的な構造体とそのフィールドへのデフォルト値や `yyjson::required` の指定
*   `yyjson::nullable<std::optional<U>>` と `yyjson::nullable<yyjson::nullable<U>>`

### `transparent` で構造体を 1 つの値として表す { #a-struct-as-the-value-of-its-field }

`yyjson::transparent` を使うと、JSON では `{"value":42}` の代わりに `42` と表せます。C++ では `UserId` とほかの整数を区別できます。この型をどこで使っても、ラッパーは JSON に現れません。

```cpp
struct UserId
{
    std::int64_t value = 0;
};

template <>
inline constexpr auto yyjson::annotations<UserId> = yyjson::annotate(yyjson::transparent);

struct Order
{
    UserId buyer;
    std::vector<UserId> watchers;
    std::map<std::string, UserId> roles;
};

auto order = yyjson::read<Order>(R"({"buyer":42,"watchers":[7],"roles":{"admin":1}})");
// -> order.buyer.value == 42
auto json = yyjson::write(order);
// -> {"buyer":42,"watchers":[7],"roles":{"admin":1}}
```

`std::int64_t` に変換する [translator](rules-casters.md#translator) でも同じ JSON が得られますが、2 つの関数を持つ caster の特殊化が必要です。`yyjson::transparent` ならアノテーションだけで済みます。

*   構造体には、[除外](#skipped-fields)しないフィールドがちょうど 1 つ必要です。構造体を読み込むとき、除外したフィールドは `T()` での値を保持します。
*   構造体は、フィールド、要素、マップの値、`std::variant` の候補、ルートのどの位置でも、そのフィールドの値として扱われます。タグのないバリアントはフィールドの値に基づいてこの構造体を選びます。[内部タグ](rules-tags.md#internal-tag)はフィールドのオブジェクトに入ります。
*   構造体をマップのキーにしても、JSON オブジェクトのキーにはなりません。構造体をキーとする他のマップと同様に、このマップは `[key, value]` のペアの配列として書き出されます。[注意が必要な変換](conversions.md#conversions-that-may-surprise)を参照してください。
*   エラーパスにはラッパーのフィールドが含まれません。例えば、`watchers` の **2 番目**の要素が文字列なら、パスは `/watchers/1` となり、末尾に `/value` は付きません。
*   `read_into` と `merge_into` はフィールドに値を読み込みます。フィールドが構造体またはマップの場合、`merge_into` は入力オブジェクトで省略されたメンバの値を保持します。
*   この構造体を別の構造体のフィールドとして使い、内部のフィールドが `std::optional<U>` 型の場合は、`std::optional` 型のフィールドと同じ規則が適用されます。`U` にポインタは使えません。値が空ならキーを省略し、読み込み時には `null` をキーの欠落として扱います。この構造体をフィールド以外の位置で使う場合は、`null` を読み込むと内部のフィールドが空になり、空の値は `null` として書き出されます。
*   `yyjson::object(t)` がこの構造体を受け入れるのは、フィールドがオブジェクトとして書き出される場合だけです。整数など、それ以外のフィールドではコンパイルエラーになります。
*   このような構造体は `VISITABLE_STRUCT` でも登録できます。特殊化はマクロの前に定義してください。
*   次の場合、`static_assert` でコンパイルエラーになります。
    *   `yyjson::transparent` を 2 回指定した場合
    *   除外しないフィールドが 1 つもない場合、または複数ある場合
    *   フィールドに `yyjson::rename` や `yyjson::adjacent_tag` などの設定を指定した場合。ただし、フィールドには[制約](rules-constraints.md#constraints)を指定でき、その制約はどの位置でも構造体に適用されます。
    *   独自のキーを持たないこの構造体に `yyjson::not_`、`yyjson::if_then_else`、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` のいずれかを指定した場合。これらはフィールドに指定してください。
    *   構造体に `yyjson::additional_properties(false)`、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names` のいずれかを指定した場合。フィールドが保持する構造体やマップには指定できます。
    *   フィールドに `yyjson::extra_keys` または `yyjson::pattern_properties` を指定した場合。フィールドが保持する構造体には指定できます。
    *   構造体に `yyjson::property`、`yyjson::required("key", ...)`、`yyjson::dependent_required` のいずれかを指定した場合。フィールドが保持する構造体には指定できます。

フィールドは、範囲、マップ、`yyjson::indirect`、`std::unique_ptr`、`std::shared_ptr`、`std::variant` を介して構造体自身を保持することもできます。[再帰型](rules-recursive.md#recursive-types)の上限を判定するときは、各階層を数えます。

```cpp
struct Expr
{
    std::variant<std::string, std::vector<Expr>> value;
};

template <>
inline constexpr auto yyjson::annotations<Expr> = yyjson::annotate(yyjson::transparent);

auto expr = yyjson::read<Expr>(R"(["add",["mul","x","y"],"z"])");
// -> an Expr of three Exprs: "add", ["mul","x","y"] and "z"
```

### 構造体を JSON 配列として扱う { #a-struct-as-a-json-array }

ESLint のルールのように位置で項目を識別する形式には、`yyjson::as_array` を使います。`[2,"always"]` ではインデックス 0 が `level`、インデックス 1 が `mode` で、末尾の `limit` は省略されています。C++ コードでは引き続き名前付きのフィールドを使います。フィールドの宣言順で JSON 内の位置が決まるため、フィールドを並べ替えると通信時のデータ形式が変わります。

```cpp
struct Rule
{
    int level = 0;
    std::optional<std::string> mode;
    std::optional<int> limit;
};

template <>
inline constexpr auto yyjson::annotations<Rule> =
    yyjson::annotate(yyjson::as_array, yyjson::field("level", yyjson::minimum(0)));

auto rule = yyjson::read<Rule>(R"([2,"always"])");
// -> Rule{2, "always", std::nullopt}
auto json = yyjson::write(rule);
// -> [2,"always"]
yyjson::read<Rule>("[-1]");
// throws: the number is less than the minimum 0 at /0 (line 1, column 2, pos 1); reading an element of Rule
```

[`std::tuple`](rules-standard.md#standard-library-types) でも異なる型の要素を持つ配列を表せますが、タプルの要素ごとに入力要素がちょうど 1 つ必要です。

#### 要素の位置、欠落、null { #positions-missing-elements-and-null }

*   **位置：** フィールドには宣言順に 0 から番号を付けます。[除外したフィールド](#skipped-fields)には位置を割り当てず、値は `T()` での値のままです。
*   **要素の欠落：** 配列の末尾では、フィールドに対応する要素が欠けていることがあります。こうしたフィールドには、キーがない場合の規則が適用されます。フィールドは `T()` での値を保持するか、[デフォルト値](#default-values-and-required-keys)を取ります。`yyjson::reject_missing_keys` または `yyjson::strict` を指定すると、デフォルト値のないフィールドに対応する要素が欠けている場合に入力を拒否します。`yyjson::required` を指定したフィールドに対応する要素が欠けていれば、必ず入力を拒否します。メッセージは `a required element is missing` で、補足には `reading the field "level" of Rule from the element 0` のように要素とフィールド名が示されます。
*   **`null`：** オブジェクトではキーを省略できますが、配列では後続の要素を残したまま手前の要素を省略できません。そのため、`null` を保持できないフィールドに対応する要素が `null` なら、`yyjson::reject_null_as_missing` を指定しなくても、どの読み込みでもエラーになります。`yyjson::read<Rule>(R"([2,"always",null])")` は `the value must not be null at /2 (line 1, column 13, pos 12); reading std::optional<int>` という例外を送出します。`null` を保持できる型のフィールドは、それを値として読み込みます。該当する型は `yyjson::nullable<U>`、スマートポインタ、`std::monostate` を候補に持つ `std::variant`、およびこれらのいずれかを保持する `std::optional` です。`yyjson::extra_items` を指定したフィールドの要素は、範囲の要素と同じ方法で `null` を読み込みます。したがって、`std::optional<U>` 型の要素はこれを `std::nullopt` として読み込みます。

#### 余分な配列要素の扱い：無視、拒否、収集 { #ignoring-rejecting-or-collecting-extra-elements }

*   **無視：** デフォルトでは、`yyjson::strict` を指定しても余分な要素は無視されます。
*   **拒否：** 1 回の呼び出しに限って拒否するには、`yyjson::reject_unknown_keys` を渡します。すべての読み込みで拒否するには、構造体に `yyjson::items(false)` を指定します。後者は JSON Schema の `items: false` に対応します。エラー `the array has an element that is not allowed` は最初の余分な要素のインデックスを指し、`Rule` では `/3` になります。
*   **収集：** 除外しないフィールドのうち最後のものに `yyjson::extra_items` を指定します。このフィールドは、`std::vector<double>` や `std::vector<yyjson::value>` のように `push_back` と `clear` を持つ範囲である必要があります。書き出し時には、位置が固定された要素の後にこのフィールドの要素が追加されます。各要素に制約を課すには、範囲に `yyjson::items(settings...)` を指定します。配列の末尾には、`Series` では測定値が、`Node` では子ノードが入ります。

    ```cpp
    struct Series
    {
        std::string label;
        std::vector<double> values;
    };

    template <>
    inline constexpr auto yyjson::annotations<Series> = yyjson::annotate(
        yyjson::as_array, yyjson::field("values", yyjson::extra_items, yyjson::items(yyjson::minimum(0))));

    auto series = yyjson::read<Series>(R"(["cpu",0.5,0.75])");
    // -> Series{"cpu", {0.5, 0.75}}
    yyjson::read<Series>(R"(["cpu",0.5,-1])");
    // throws: the number is less than the minimum 0 at /2 (line 1, column 12, pos 11); reading an element of Series

    struct Node
    {
        std::string name;
        std::vector<Node> children;
    };

    template <>
    inline constexpr auto yyjson::annotations<Node> =
        yyjson::annotate(yyjson::as_array, yyjson::field("children", yyjson::extra_items));

    auto tree = yyjson::read<Node>(R"(["a",["b"],["c",["d"]]])");
    // -> tree.children.size() == 2
    ```

[容量が固定](conversions.md#values-that-do-not-convert)の範囲では、配列の要素数の上限は、位置が固定された要素の数と範囲の容量の和になります。スキーマではこの上限を `maxItems` で示します。位置が固定された要素が 1 つで容量が 2 の場合、上限を超える入力は `expected an array of at most 3 elements` というエラーになり、補足に `reading T` と表示されます。

#### 配列の末尾と途中の要素の書き出し { #writing-trailing-and-interior-positions }

*   **末尾の省略：** 空の `std::optional` を保持するフィールドや、宣言した[番兵値](#sentinel-defaults)と値が等しいフィールドが末尾に連続している場合、書き出し時にそれらを省略します。`yyjson::emit_defaults` を指定してもこの規則は変わりません。それ以外のデフォルト値はすべて書き出します。例えば、番兵値が `-1` なら、`{1, -1, std::nullopt}` は `[1]` として書き出されます。
*   **配列の途中：** 後続のフィールドに値がある場合、手前の番兵値は元のインデックスのまま書き出します。例えば、`{1, -1, 7}` は `[1,-1,7]` として書き出します。そのフィールドの値が非負でなければならない場合、検証時に `/1` の `-1` が拒否されます。書き出す要素の手前に空の optional があると、`yyjson::write_error` が送出されます。`yyjson::extra_items` の要素も後続の要素として扱います。
*   **明示的な null：** `null` を書き出すには `yyjson::nullable<U>` を使ってください。スマートポインタや `std::monostate` を候補に持つ `std::variant` でも `null` を書き出せます。末尾の `std::optional<yyjson::nullable<int>>` が空なら、要素は書き出しません。空の `yyjson::nullable<int>` を保持している場合は `null` を書き出します。

#### 配列全体の制約 { #constraints-on-the-whole-array }

各フィールドを読み込んだ後、`yyjson::min_items(n)`、`yyjson::max_items(n)`、`yyjson::unique_items`、`yyjson::contains(settings...)`、`yyjson::min_contains(n)`、`yyjson::max_contains(n)` を適用します。対応する JSON Schema のキーワードは、`prefixItems` と並ぶ `minItems`、`maxItems`、`uniqueItems`、`contains`、`minContains`、`maxContains` です。

*   **エラー：** [制約のエラーメッセージ](rules-constraints.md#constraints)は通常、構造体を指し、補足に `reading T` と表示されます。`yyjson::unique_items` の場合、`the item is equal to an earlier item` は重複する要素のうち後の要素を指します。
*   **要素数：** 実際に JSON にある要素だけを数えます。省略された位置は、フィールドにデフォルト値が設定されても数えません。`null` は要素数に含め、空の `yyjson::nullable<U>` など、対応するフィールドが読み込んだ値を使います。`yyjson::min_items` と `yyjson::max_items` では、無視した末尾の要素も数えます。

    ```cpp
    struct Banner
    {
        std::string name;
        std::optional<std::string> tag;
        std::vector<std::string> rest;
    };

    template <>
    inline constexpr auto yyjson::annotations<Banner> =
        yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::min_items(2));

    yyjson::read<Banner>(R"(["kk","a"])");  // -> accepted
    yyjson::read<Banner>(R"(["kk"])");
    // throws: the array has fewer items than the minimum 2 (line 1, column 1, pos 0); reading Banner

    struct Ranks
    {
        int a = 0;
        int b = 0;
        std::vector<int> rest;
    };

    template <>
    inline constexpr auto yyjson::annotations<Ranks> =
        yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items), yyjson::unique_items);

    yyjson::read<Ranks>("[0]");  // -> accepted
    yyjson::read<Ranks>("[1,2,1]");
    // throws: the item is equal to an earlier item at /2 (line 1, column 6, pos 5); reading an element of Ranks
    ```

    `["kk","a"]` は要素数の下限 2 を満たします。`[0]` を読み込むと `Ranks{0, 0, {}}` になりますが、入力にあったのは最初の 0 だけです。重複はありません。

*   **組み合わせ：** これらの設定は `yyjson::not_`、`yyjson::if_then_else`、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` の中で使ってください。例えば、`yyjson::annotate(yyjson::as_array, yyjson::not_(yyjson::min_items(3)))` は、すべての読み込みで要素が 3 つ以上ある配列を拒否します。

*   **入れ子の配列：** 外側の構造体では、`yyjson::field("p", yyjson::min_items(2))` のようにフィールドに直接制約を課すことも、`yyjson::items` などの設定を使って要素、マップの値、バリアントの候補に制約を課すこともできます。この場合、エラーにはフィールドとそのパスが示されます。
*   **すべての要素が必要な検査：** `yyjson::unique_items`、`yyjson::contains`、`yyjson::min_contains`、`yyjson::max_contains` には、外側のフィールドで宣言する場合でも `yyjson::extra_items` か `yyjson::items(false)` のどちらかが必要です。`unique_items` は C++ の型が異なる場合も JSON の値を比較します。`contains` では、特定の JSON の種類にだけ適用するキーワードは他の種類の値も受け入れますが、どの位置にも適用できないキーワードはコンパイルエラーになります。

#### エラーパスと値の置き換え { #error-paths-and-replacement-semantics }

*   **エラー：** フィールドの値に関する制約エラーの補足では、上の `reading an element of Rule` のように、フィールドを構造体の要素として示します。JSON 配列にはフィールドに対応するキーがないため、補足にフィールド名は表示されません。上の `reading an element of Series` のように、`yyjson::extra_items` を指定したフィールドの要素にも同じ規則が適用されます。型エラーの補足には、`reading int` のようにフィールドの型が表示されます。パスは要素のインデックスを示し、上の例では `/0`、フィールド `rules` のインデックス 1 にある構造体では `/rules/1/0` となります。オブジェクトなど、配列ではない JSON 値を読み込むと、`expected an array, got an object` という例外が送出されます。
*   **適用範囲：** 構造体は、別の構造体のフィールド、要素、マップの値、`std::variant` の候補、ルートのどの位置でも配列として扱われます。タグのない `std::variant` は、JSON 配列に対して `std::vector` を選ぶのと同じように、この構造体を選びます。`read_into` と `merge_into` は配列全体を構造体に読み込みます。`merge_into` は配列を構造体の既存のフィールド値にマージしないため、`point` が `Point{5, 6}` のときに `yyjson::merge_into("[7]", point)` を呼び出すと `Point{7, 0}` になります。

#### 配列のアノテーションと制限 { #valid-and-invalid-array-annotations }

*   **指定できる設定：** フィールドには[制約](rules-constraints.md#constraints)、`yyjson::required`、`yyjson::default_`、`yyjson::default_from<f>`、`yyjson::skip` を指定できます。構造体には[読み込みポリシー](rules-policies.md#read-policies)、`yyjson::items(false)`、配列全体の制約とその組み合わせ演算子を指定できます。配列として扱う構造体は `VISITABLE_STRUCT` でも登録できます。
*   次の場合、`static_assert` でコンパイルエラーになります。
    *   `yyjson::as_array` を 2 回指定した場合、または `yyjson::transparent` と併用した場合
    *   フィールドに `yyjson::rename`、`(member, "key")` のペア、`yyjson::adjacent_tag` のいずれかを指定した場合。要素にはキーがないためです。
    *   構造体またはその型のフィールドに `yyjson::items(settings...)` や `yyjson::prefix_items` を指定した場合（`yyjson::not_`、`yyjson::if_then_else`、`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of` のサブスキーマ内も含みます）。要素の設定はフィールドと `yyjson::extra_items` で指定します。
    *   構造体に上下限や長さなど、数値や文字列のキーワードを指定した場合（組み合わせ演算子のサブスキーマ内も含みます）。構造体は JSON 配列として扱われます。
    *   構造体に `yyjson::additional_properties(false)`、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names`、`yyjson::property`、`yyjson::required("key", ...)`、`yyjson::dependent_required` のいずれかを指定した場合、またはフィールドに `yyjson::extra_keys` や `yyjson::pattern_properties` を指定した場合。要素にはキーがないためです。構造体に指定した組み合わせ演算子のサブスキーマにも、これらは指定できません。フィールドに対応する要素より後の要素を拒否するには `yyjson::items(false)`、受け取るには `yyjson::extra_items` を使ってください。
    *   デフォルト値の宣言がなく省略できないフィールドの前に、`std::optional` など空になり得るフィールドがある場合。除外したフィールドと `yyjson::extra_items` は考慮しません。
    *   `yyjson::extra_items` を指定したフィールドがなく、`yyjson::items(false)` も指定していない構造体に、`yyjson::unique_items`、`yyjson::contains`、`yyjson::min_contains`、`yyjson::max_contains` のいずれかを指定した場合。この構造体を型とするフィールドにも指定できません。
    *   配列全体に制約を指定した結果、その構造体を表す配列がどれも制約を満たせなくなる場合。`yyjson::items(false)` を指定した場合、`yyjson::min_items` はフィールド数を超えてはなりません。容量が固定の `extra_items` フィールドがある場合、`min_items` は位置が固定された要素の数とその容量の和を超えてはなりません。`yyjson::max_items` には、先頭から最後の省略できないフィールドまでのフィールド数以上の値を指定する必要があります。
    *   `yyjson::as_array` を指定していない構造体に `yyjson::items(false)` または配列全体の設定を指定した場合、あるいは `yyjson::items(false)` を 2 回指定した場合
    *   `yyjson::extra_items` を指定したフィールドがあり、その構造体に `yyjson::as_array` を指定していない場合。また、同じ構造体の 2 つのフィールドに指定した場合や、除外しないフィールドのうち最後のもの以外に指定した場合
    *   `yyjson::extra_items` を、構造体に指定した `yyjson::items(false)` と併用した場合、または `yyjson::items(settings...)` 以外の設定と併用した場合

### C++26 のアノテーション { #c26-annotations }

C++26 の静的リフレクション（例えば GCC 16 で `-std=c++26 -freflection` を指定）を使うと、対象のメンバに[アノテーション](https://wg21.link/p3394)を直接記述できます。`Project` では JSON の名前を C++ の名前のそばに記述し、`skip` でコールバックを除外しています。

```cpp
struct Project
{
    [[=yyjson::rename("@context")]] std::string context;
    [[=yyjson::rename("@type")]] std::string type;
    std::string name;
    [[=yyjson::skip]] std::function<void()> on_change;
};

auto project = yyjson::read<Project>(R"({"@context":"https://schema.org","@type":"Project","name":"x"})");
auto json = yyjson::write(project);
// -> {"@context":"https://schema.org","@type":"Project","name":"x"}
```

#### 各設定の記述場所 { #where-to-put-each-setting }

`yyjson::field("member", ...)` に指定できる設定は、どれもメンバ自体に記述しても同じ意味になります。これには、`[[=yyjson::adjacent_tag(key, ids)]]`、`[[=yyjson::extra_items]]`、`[[=yyjson::extra_keys]]`、`[[=yyjson::pattern_properties("regex")]]` のほか、`[[=yyjson::minimum(0)]]` や `[[=yyjson::items(yyjson::maximum(9))]]` などの[制約](rules-constraints.md#constraints)、`[[=yyjson::title("Name")]]` などの[スキーマのメタデータ](api-constraints.md#schema-metadata)が含まれます。

*   メンバのアノテーションと `yyjson::annotations` の特殊化は併用できます。フィールドに同じ設定を 2 回指定すると、コンパイルエラーになります。
*   構造体自体に設定を指定するには、`struct [[=yyjson::transparent]] UserId { ... };` のように記述します。ライブラリは `yyjson::transparent`、`yyjson::default_`、`yyjson::additional_properties(false)`、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names`、[読み込みポリシー](rules-policies.md#read-policies)を読み取ります。`yyjson::as_array`、`yyjson::items(false)`、配列全体の設定、`yyjson::property`、`yyjson::required("key", ...)`、`yyjson::dependent_required` を含む[フィールド間の条件](rules-conditions.md#conditions-between-fields)も同様です。メンバに指定したオブジェクトのキーワードは、[構造体を保持するフィールド](rules-conditions.md#keywords-of-an-object-at-a-field)の場合と同様に、メンバが保持する構造体に適用されます。
*   `[[=yyjson::strict]] Address address;` のように、型の設定をメンバに指定するとコンパイルエラーになります。これには `yyjson::transparent`、`yyjson::as_array`、`yyjson::items(false)`、読み込みポリシー、`yyjson::schema_name`、`yyjson::enum_format`、`yyjson::internal_tag`、`yyjson::field` が含まれます。代わりにメンバの型にアノテーションを付けてください。逆に、`yyjson::rename`、`yyjson::skip`、呼び出しの括弧を付けない `yyjson::required`、`yyjson::default_from`、`yyjson::emit_defaults`、`yyjson::extra_items`、`yyjson::extra_keys`、`yyjson::pattern_properties`、`yyjson::adjacent_tag` といったメンバの設定を構造体に指定しても、コンパイルエラーになります。`yyjson::default_` はどちらにも指定できます。
*   `struct [[=yyjson::title("Address")]] Address { ... };` のようにクラスや列挙型の宣言に指定した[スキーマのメタデータ](api-constraints.md#schema-metadata)と `yyjson::schema_name` は、`yyjson::annotate` で指定した場合と同じ意味になります。各設定は、型のアノテーションと `yyjson::annotate` を合わせて型ごとに 1 回だけ指定できます。構造体に `yyjson::enum_format`、`yyjson::enumerator`、`yyjson::internal_tag` を指定するとコンパイルエラーになります。

#### メンバと入れ子のキーを必須にする { #requiring-a-member-and-a-nested-key }

`Customer::address` に `yyjson::required` を指定すると、顧客情報の `address` キーが必須になります。`yyjson::required("zip")` は、その住所の中で `zip` を必須にします。さらに `yyjson::property("zip", yyjson::min_length(5))` を指定すると、郵便番号には 5 コードポイント以上が必要になります。

```cpp
struct Address
{
    std::string city;
    std::optional<std::string> zip;
};

struct Customer
{
    // "address" must be in the customer, and "zip" in its address, with 5 characters
    [[=yyjson::required, =yyjson::required("zip"), =yyjson::property("zip", yyjson::min_length(5))]]
    Address address;
};
```

#### 列挙型、エイリアス、リフレクションのサポート { #enumerations-aliases-and-reflection-support }

*   `enum class [[=yyjson::enum_format::integer]] Permission : unsigned { ... };` のように列挙型に[形式](rules-enums.md#formats-and-renamed-enumerators)を指定します。個々の列挙子の名前は `in_progress [[=yyjson::rename("in-progress")]],` のように変更します。これらの設定はフィールドの設定と同様に、`yyjson::annotations<E>` と併用できます。列挙子の値が先に宣言した列挙子と同じ場合、ライブラリは後から宣言した列挙子のアノテーションを無視します。
*   `using Id [[=yyjson::transparent]] = UserId;` などの型エイリアスに付けたアノテーションと、基底クラス指定子に付けたアノテーションは読み取られません。
*   アノテーションは、コンパイル時リフレクションで変換する構造体に適用されます。`VISITABLE_STRUCT` で登録する構造体のメンバにこのライブラリのアノテーションを付けるとコンパイルエラーになるので、マクロのペアか `yyjson::annotations` を使ってください。
*   マクロ `FIELD_RFL_ANNOTATIONS` が `1` のときにアノテーションが読み取られます。`yyjson::annotations` では常にすべての設定を使えます。
