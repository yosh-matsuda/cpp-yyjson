# フィールドと型のアノテーション { #field-and-type-annotations }

アノテーションを使うと、cpp-yyjson が C++ の型を JSON にどう対応付けるかを指定できます。型を設定するには、`yyjson::annotations<T>` を特殊化するか、`[[=yyjson::rename("key")]]` のように宣言に直接 [C++26 のアノテーション](rules-fields.md#c26-annotations)を付けます。

使用例は、[フィールド名、デフォルト値、null](field-names-and-defaults.md)、[未知のキーと値](unknown-keys-and-values.md)、[タグ付きバリアント](rules-tags.md)を参照してください。値の制限については、[制約](api-constraints.md)を参照してください。

## `yyjson::annotations<T>`, `yyjson::annotate`

`annotate` は、`T` のコンパイル時の設定をまとめます。ライブラリで初めて `T` を使う前に、`annotations<T>` を特殊化してください。

```cpp
template <typename T>
inline constexpr auto annotations = annotate();

template <typename... As>
consteval auto annotate(As... values);  // returns a type that the library does not name
```

コンパイラは、型に応じて次の設定をチェックします。

| `T` | 設定 |
| --- | --- |
| 構造体：フィールドの対応付け | [`field`](#yyjsonfield)、[`property`](#yyjsonproperty)、[`required("key", ...)`](#yyjsonrequired)、[`default_`](#yyjsondefault_-yyjsondefault_from)、[読み込みポリシー](api-options.md#read-policies) |
| 構造体：表現形式 | [`transparent`](#yyjsontransparent)、[`as_array` と `items(false)`](#yyjsonas_array-yyjsonextra_items)、`as_array` を使う場合は[配列の制約](api-constraints.md#constraints-of-elements) |
| 構造体：オブジェクトの制約 | [`additional_properties(false)`、`additional_properties(s...)`、`min_properties`、`max_properties`、`property_names`](api-constraints.md#constraints-of-elements)、[コンビネータ](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)、[`dependent_required`](api-constraints.md#yyjsondependent_required) |
| `std::variant` | [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) |
| 列挙型 | [`yyjson::enumerator` と `yyjson::enum_format`](#yyjsonenum_format-yyjsonenumerator) |
| [caster](rules-casters.md#user-defined-casters) を持つ型 | オブジェクトのキーワード（[`yyjson::property`](#yyjsonproperty)、[`yyjson::required("key", ...)`](#yyjsonrequired)、[`yyjson::dependent_required`](api-constraints.md#yyjsondependent_required)、`yyjson::additional_properties`、`yyjson::min_properties`、`yyjson::max_properties`、`yyjson::property_names`）、配列のキーワード（`yyjson::min_items`、`yyjson::max_items`、`yyjson::items`、`yyjson::items(false)`、`yyjson::prefix_items`、`yyjson::contains`、`yyjson::min_contains`、`yyjson::max_contains`、`yyjson::unique_items`）、[コンビネータ](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)。各キーワードが制約する JSON の値の種類は、caster が読み込むか書き出すものでなければなりません。caster を持つ列挙型にも同じ条件が適用されます。[caster が読み込む値](rules-constraints.md#values-that-a-caster-reads)を参照してください。 |
| 上記のすべての型 | [スキーマのメタデータ](api-constraints.md#schema-metadata)、[`schema`、`schema_extend`、`schema_name`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) |

[アノテーション](rules-fields.md#annotations)を参照してください。

```cpp
struct User
{
    std::string name;
    int age;
    std::string password;
};

template <>
inline constexpr auto yyjson::annotations<User> =
    yyjson::annotate(yyjson::field("name", yyjson::rename("user_name")), yyjson::field("password", yyjson::skip));

std::cout << yyjson::write(User{"Ann", 30, "secret"}) << std::endl;
// {"user_name":"Ann","age":30}
```

## `yyjson::field`

名前を変更した後も、`field` では **C++ のメンバ名**を指定します。**JSON キー**に制約を設けるには、[`property`](#yyjsonproperty) を使ってください。

```cpp
template <typename... As>
consteval field_annotation<As...> field(std::string_view member, As... values);
```

`values` に 1 つ以上の設定を渡してください。以下の名前では `yyjson::` を省略しています。

| 目的 | 設定 |
| --- | --- |
| メンバを JSON に対応付ける | [`rename`](#yyjsonrename)、[`skip`](#yyjsonskip)、[`adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) |
| マップのキーを変換する | [`decimal_keys`、`key_caster<C>`](#map-keys) |
| フィールドの有無とデフォルト値を制御する | [`required`](#yyjsonrequired)、[`default_`、`default_from<f>`](#yyjsondefault_-yyjsondefault_from)、[`emit_defaults`](#yyjsonemit_defaults) |
| 一致しなかった入力を集める | [`extra_items`](#yyjsonas_array-yyjsonextra_items)、[`extra_keys`](#yyjsonextra_keys)、[`pattern_properties`](#yyjsonpattern_properties) |
| 値をチェックする | [制約](api-constraints.md#constraints)、[要素の制約](api-constraints.md#constraints-of-elements)、[コンビネータ](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) |
| スキーマを記述する | [メタデータ](api-constraints.md#schema-metadata)、[`schema`、`schema_extend`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name) |

`yyjson::field` は `yyjson::annotate` の直下に置いてください。別のフィールド、コンビネータ、`alt`、`items`、`property` の中に置くとコンパイルエラーになります。

メンバの設定は C++ のメンバに適用されます。値の設定は、そのメンバの JSON キー（名前を変更した場合は変更後のキー）に [`yyjson::property("key", s...)`](#yyjsonproperty) を指定するのと同じ効果があります。`yyjson::required` を呼び出さずにタグとして指定すると、[`yyjson::required("key")`](#yyjsonrequired) も暗黙に指定されます。

構造体を格納するフィールドには、その構造体に対するオブジェクトのキーワード（[`yyjson::property("key", s...)`](#yyjsonproperty)、[`yyjson::required("key", ...)`](#yyjsonrequired)、`yyjson::additional_properties(false)`、`yyjson::min_properties(n)`、`yyjson::max_properties(n)`、`yyjson::property_names(s...)`、[`yyjson::dependent_required`](api-constraints.md#yyjsondependent_required)）も指定できます。構造体の範囲に指定する `yyjson::items`、構造体を値とするマップに指定する `yyjson::additional_properties(s...)`、およびこれらの位置にあるコンビネータでも同様です。各キーは、その構造体のフィールドに対応する JSON キーです。[フィールドに指定するオブジェクトのキーワード](rules-conditions.md#keywords-of-an-object-at-a-field)を参照してください。

## `yyjson::decimal_keys`, `yyjson::key_caster<C>` { #map-keys }

整数をキーとするマップを JSON オブジェクトとして読み書きするには、`decimal_keys` を使います。表現が変わるのはアノテーションを付けたフィールドだけです。同じ型のほかのフィールドは、引き続き[ペアの配列](conversions.md#maps-represented-as-arrays-of-pairs)で表します。

```cpp
struct Request
{
    std::map<int, int> initial_state;
    std::map<int, int> other;
};

template <>
inline constexpr auto yyjson::annotations<Request> =
    yyjson::annotate(yyjson::field("initial_state", yyjson::decimal_keys));

Request request{{{0, 1}, {5, -1}}, {{5, -1}}};
auto text = yyjson::write(request);
auto copy = yyjson::read<Request>(text);
```

```json
{"initial_state":{"0":1,"5":-1},"other":[[5,-1]]}
```

`decimal_keys` は、`bool` を除く 64 ビット以下の整数型に対応します。C++ の型で表せる範囲の整数を 10 進数の文字列で指定してください。先頭に余分なゼロがある数、`+` を付けた数、`-0`、空白を含む文字列、小数は読み込めません。

独自の変換には `yyjson::field("users", yyjson::key_caster<UserIds>)` を使います。例えば次の変換では、`"u:42"` から、文字列 `"42"` を所有する `UserId` を作ります。

```cpp
struct UserId
{
    std::string id;
    auto operator<=>(const UserId&) const = default;
};

struct UserIds
{
    static UserId from_key(std::string_view text)
    {
        if (!text.starts_with("u:")) throw std::invalid_argument("expected u: prefix");
        return {std::string(text.substr(2))};
    }

    static std::string to_key(const UserId& user) { return "u:" + user.id; }
};
```

使う方向の関数だけを定義してください。`from_key` だけを定義すると、マップを持つ構造体は読み込み専用になります。`to_key` だけを定義すると、書き出し専用になります。定義しなかった方向の[コンセプト](api-concepts.md#yyjsonreadablet-yyjsonwritablet)は `false` になります。そのフィールドを代わりにペアの配列として扱うことはありません。

例えば、ユーザ ID を送信するだけのクライアントでは、ユーザ ID を解析する処理は不要です。

```cpp
struct WriteIds
{
    static std::string to_key(const UserId& user) { return "u:" + user.id; }
};

struct Update
{
    std::map<UserId, int> users;
};

template <>
inline constexpr auto yyjson::annotations<Update> =
    yyjson::annotate(yyjson::field("users", yyjson::key_caster<WriteIds>));

static_assert(yyjson::writable<Update> && !yyjson::readable<Update>);
auto body = yyjson::write(Update{{{UserId{"42"}, 7}}});
```

```json
{"users":{"u:42":7}}
```

`from_key` はマップの `key_type` を返す必要があります。入力のビューを保持しないでください。名前を拒否するには `std::invalid_argument` を送出します。読み込み時には、そのメンバの位置で `error_kind::unknown_key` の `yyjson::bad_cast` が発生します。`decimal_keys` では、形式が正しくないキーや範囲外のキーも同じ種類のエラーになります。`to_key` は文字列か、ライブラリがコピーするまで有効なビューを返す必要があります。定義した関数はそれぞれ繰り返し呼び出せるようにしてください。

オブジェクトの名前付きフィールドには、`std::map` や `std::unordered_map` など、キーが重複しないマップを使ってください。このフィールドは JSON オブジェクトを受け取り、ペアの配列は受け取りません。どちらの設定も、フィールド自体に対する制約とは併用できません。コンビネータの中や、この構造体を持つ別の構造体から、`yyjson::property` でこのフィールドを制約することもできません。`read<T>` では、キーの型に `std::string_view` や `const char*` を含めることはできません。マップの値には通常の変換と制約が適用されます。

読み込み時には、`reject_duplicates` を指定しなくても、変換後のキーが重複するとエラーになります。書き出し時に 2 つのキーから同じ名前を生成すると、`std::invalid_argument` が発生します。`validate` と `with_validation` では、代わりにそのメンバの位置で `error_kind::duplicate` の `yyjson::bad_cast` が発生します。`merge_into` は `from_key` で変換したキーごとにメンバをマージし、値が `null` の項目を削除します。

生成されるスキーマはオブジェクトを表し、`additionalProperties` でマップの値を定義します。`decimal_keys` の場合は、`propertyNames` で 10 進数の書式と範囲も検査します。スキーマの生成時には、独自の変換が受け付ける名前を推定できません。

片方向だけを定義した場合は、その方向の[読み込み用または書き出し用スキーマ](api-schema.md#yyjsonjson_schema-yyjsonschema_options)だけを生成してください。書き出した値を読み戻せるか確認できないため、スキーマではそのフィールドの `default` を省略します。スキーマの生成時に `yyjson::examples` の各例を読み込んで検査するため、書き出し用スキーマでも例を指定するには `from_key` が必要です。

## `yyjson::property`

`property` は JSON Schema の `properties` と同様に、JSON キーに対応する値に制約を設けます。キーの存在は必須になりません。キーを必須にするには、[`required("key")`](#yyjsonrequired) を使ってください。

```cpp
template <typename... As>
consteval member_schema<As...> property(std::string_view key, As... values);
```

`key` はフィールドの JSON キーで、[`yyjson::rename`](#yyjsonrename) による変更後のキーを指します。`values` には[制約](api-constraints.md#constraints)、[要素の制約](api-constraints.md#constraints-of-elements)、[コンビネータ](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)を指定でき、値が構造体の場合はオブジェクトのキーワードも指定できます。設定を渡さずに `yyjson::property("key")` と書くと、キーの名前だけを指定できます。同じ位置に [`yyjson::additional_properties(false)`](api-constraints.md#constraints-of-elements) を指定しても、このキーは許可されます。

*   構造体に対して `yyjson::annotate` で `yyjson::property` を指定するか、C++26 のリフレクションを使って `struct [[=yyjson::property("key", s...)]] S` と書くと、そのキーに対応するフィールドに設定が適用されます。この設定は、同じフィールドに `yyjson::field` で指定した設定と組み合わされます。両方に同じキーワードを指定するとコンパイルエラーになります。
*   `yyjson::property` はコンビネータの中や `yyjson::alt` の中、構造体を格納するフィールドにも指定できます。その場合は、その位置でキーに対応する値のサブスキーマを指定します。C++26 のリフレクションを使う場合、メンバに `[[=yyjson::property("zip", s...)]] Address address;` と書くと `yyjson::field("address", yyjson::property("zip", s...))` と同じ意味になります。

次の場合はコンパイルエラーになります。

*   構造体が書き出さないキー、つまり構造体のどのフィールドにも対応しないキーや、スキップするフィールドのキーを指定した場合。隣接タグのキーはエラーになりません。[`yyjson::extra_keys`](#yyjsonextra_keys) または [`yyjson::pattern_properties`](#yyjsonpattern_properties) を指定したフィールドを持つ構造体は、ほかのどのキーでも書き出せます。
*   構造体を格納するバリアントの [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) のキーを、その構造体に指定した場合（構造体は自身を格納するバリアントの情報を持たないため）。バリアントを格納するフィールドにこのキーを指定してもエラーにはなりません。
*   [`yyjson::extra_keys`](#yyjsonextra_keys) または [`yyjson::pattern_properties`](#yyjsonpattern_properties) を指定したフィールドのキーを指定した場合。
*   `values` に `yyjson::rename`、`yyjson::skip`、`yyjson::required`、`yyjson::default_` などのメンバの設定を指定した場合。
*   マップ、または [`yyjson::as_array`](#yyjsonas_array-yyjsonextra_items) や [`yyjson::transparent`](#yyjsontransparent) を指定した構造体に `yyjson::property` を指定した場合。

```cpp
struct Address
{
    std::string city;
    std::string zip;
};

struct Customer
{
    std::string name;
    Address address;
};

template <>
inline constexpr auto yyjson::annotations<Customer> =
    yyjson::annotate(yyjson::property("name", yyjson::min_length(1)),
                     yyjson::field("address", yyjson::property("zip", yyjson::min_length(5), yyjson::max_length(5))));

yyjson::read<Customer>(R"({"name":"Ann","address":{"city":"Oslo","zip":"123"}})");
// throws yyjson::bad_cast: the object does not satisfy properties at /address (line 1, column 25, pos 24); reading the key "address" of Customer
```

## `yyjson::rename`

フィールドの JSON キー、または列挙子の JSON 上の名前を指定します。

```cpp
struct rename
{
    consteval explicit rename(std::string_view key);
    constexpr std::string_view key() const noexcept;
};
```

[`yyjson::field`](#yyjsonfield) または [`yyjson::enumerator`](#yyjsonenum_format-yyjsonenumerator) に指定する設定です。[JSON キー](rules-fields.md#json-keys)と[表現形式と列挙子の名前の変更](rules-enums.md#formats-and-renamed-enumerators)を参照してください。

## `yyjson::skip`

フィールドを読み込みと書き出しの両方から除外します。

```cpp
inline constexpr skip_t skip{};
```

`yyjson::read<T>` と `yyjson::read_into` は、スキップするフィールドに `T()` の対応するフィールドと同じ値を設定します。`yyjson::merge_into` はフィールドの現在の値を保持します。[スキップするフィールド](rules-fields.md#skipped-fields)を参照してください。

## `yyjson::transparent`

構造体を JSON オブジェクトで囲まず、スキップしない唯一のフィールドの値で表します。

```cpp
inline constexpr transparent_t transparent{};
```

[`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate) に渡す構造体の設定です。C++26 のリフレクションを使う場合は、`struct [[=yyjson::transparent]] UserId` のように構造体に直接書くこともできます。

*   構造体には、スキップしないフィールドがちょうど 1 つ必要です。構造体を読み込むとき、スキップするフィールドは `T()` での値を保持します。
*   構造体は、フィールド、要素、マップの値、バリアントの選択肢、ルートのどの位置でも、そのフィールドの値で表します。マップのキーに使うと、マップは `[key, value]` のペアの配列になります。
*   エラーパスには、このフィールドに対応するセグメントがありません。
*   フィールドの型を `std::optional<U>` とし、`U` はポインタではないものとします。この構造体が別の構造体のフィールドである場合、そのフィールドには `std::optional` フィールドの規則が適用されます。それ以外の位置では、`null` を読み込むと値が空になり、空の値は `null` として書き出されます。
*   `yyjson::object(t)` がこの構造体を受け付けるのは、そのフィールドがオブジェクトとして書き出される場合だけです。

この設定を 2 回指定するとコンパイルエラーになります。スキップしないフィールドがない場合や複数ある場合、そのフィールドに[制約](api-constraints.md#constraints)以外の設定を指定した場合も同様です。構造体にコンビネータを指定してもコンパイルエラーになるので、フィールドに指定してください。「[`transparent` で構造体を 1 つの値として表す](rules-fields.md#a-struct-as-the-value-of-its-field)」を参照してください。

```cpp
struct UserId
{
    std::int64_t value = 0;
};

template <>
inline constexpr auto yyjson::annotations<UserId> = yyjson::annotate(yyjson::transparent);

auto ids = yyjson::read<std::vector<UserId>>("[7,42]");  // -> {UserId{7}, UserId{42}}
auto json = yyjson::write(ids);                          // -> [7,42]
```

## `yyjson::as_array`, `yyjson::extra_items`

`as_array` は、宣言順にフィールドを配列の各位置に対応付けます。追加の要素を取り込むには、範囲型のフィールドを末尾に置いて `extra_items` を指定します。追加の要素を拒否するには `items(false)` を指定します。

```cpp
inline constexpr as_array_t as_array{};
inline constexpr extra_items_t extra_items{};
consteval explicit items(bool allowed);  // items<bool>, as yyjson::items(false)
```

`yyjson::as_array` と `yyjson::items(false)` は、[`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate) に渡す構造体の設定です。`yyjson::extra_items` はフィールドの設定です。C++26 のリフレクションを使う場合は、`struct [[=yyjson::as_array]] Rule` のように宣言に直接書くこともできます。

*   スキップしない各フィールドが、宣言順に配列の要素になります。
*   要素が欠けている場合は、キーがない場合の規則に従います。`std::optional<int>` など、`null` を格納できないフィールドに対応する要素が `null` の場合は、どの読み込み処理でも拒否します。
*   読み込み時には、フィールドに対応する要素より後の要素を無視します。`yyjson::reject_unknown_keys` と `yyjson::items(false)` はこれらの要素を拒否しますが、`yyjson::strict` は拒否しません。`items(true)` はコンパイルエラーになります。caster を持つ型では、`yyjson::items(false)` を指定するのに `yyjson::as_array` は必要ありません。JSON 配列のうち、`yyjson::prefix_items` に対応する要素より後の要素はすべて拒否されます。
*   `yyjson::extra_items` を指定したフィールドには、ほかのフィールドに対応する要素より後の要素が入ります。このフィールドは、スキップしないフィールドのうち最後のもので、`push_back` と `clear` を持つ範囲でなければなりません。要素に対する [`yyjson::items(settings...)`](api-constraints.md#constraints-of-elements) 以外の設定は指定できません。
*   `write` は、空の `std::optional` を格納するか、宣言した[番兵値](#yyjsondefault_-yyjsondefault_from)と等しいフィールドが末尾に連続していれば、それらを省略します。後続の要素がある場合、`write` は番兵値を元のインデックスに残します。書き出す要素の前に空の `std::optional` があると、[`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error) が送出されます。`yyjson::extra_items` の要素も対象です。`null` を書き出すには `yyjson::nullable<U>` を使ってください。
*   `read_into` と `merge_into` は、配列の場合と同様に値全体を置き換えます。
*   構造体には [`yyjson::min_items`、`yyjson::max_items`、`yyjson::unique_items`、`yyjson::contains`、`yyjson::min_contains`、`yyjson::max_contains`](api-constraints.md#constraints-of-elements) を指定できます。読み込み時には JSON 配列の要素に対してこれらの制約をチェックします。`null` は要素として数えますが、欠けている要素は数えません。`yyjson::min_items` と `yyjson::max_items` では、読み込み時に無視する要素も数えます。この構造体を型とするフィールドにこれらの設定を指定した場合も同じ規則が適用されます。構造体とフィールドには、これらの設定を組み合わせたコンビネータも指定できます。[`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) は、書き出しで得られる配列に対してこれらの制約をチェックします。

次の場合はコンパイルエラーになります。

*   `yyjson::as_array` を 2 回指定した場合、または `yyjson::transparent` と併用した場合。
*   フィールドにキーの設定または `yyjson::adjacent_tag` を指定した場合。
*   構造体またはその型のフィールドに、`yyjson::items(settings...)`、`yyjson::prefix_items`、または数値、文字列、オブジェクトのキーワードを指定した場合。コンビネータの中にも指定できません。
*   `yyjson::as_array` を指定せずに `yyjson::items(false)` または配列全体の設定を指定した場合。
*   `yyjson::extra_items` を `yyjson::as_array` なしで指定した場合、2 回指定した場合、またはスキップしない最後のフィールド以外に指定した場合。
*   `yyjson::extra_items` を `yyjson::items(settings...)` 以外の設定と併用した場合、または `yyjson::items(false)` と併用した場合。
*   デフォルト値の宣言がなく省略できないフィールドの前に、`std::optional` など空になり得るフィールドがある場合。
*   `yyjson::extra_items` を指定したフィールドがなく、`yyjson::items(false)` の指定もない構造体、またはその型のフィールドに、`yyjson::unique_items` または `contains` の設定を指定した場合。

[構造体を JSON 配列で表す](rules-fields.md#a-struct-as-a-json-array)を参照してください。

```cpp
struct Rule
{
    int level = 0;
    std::optional<std::string> mode;
    std::optional<int> limit;
};

template <>
inline constexpr auto yyjson::annotations<Rule> =
    yyjson::annotate(yyjson::as_array, yyjson::items(false), yyjson::field("level", yyjson::minimum(0)));

auto rule = yyjson::read<Rule>(R"([2,"always"])");  // -> Rule{2, "always", std::nullopt}
auto json = yyjson::write(rule);                     // -> [2,"always"]
yyjson::write(Rule{1, std::nullopt, 80});
// throws yyjson::write_error: Rule cannot be written as an array: the field "mode" at the element 1 has no value and a later element has one
yyjson::read<Rule>(R"([1,"always",80,4])");
// throws yyjson::bad_cast: the array has an element that is not allowed at /3 (line 1, column 16, pos 15); reading Rule
```

## `yyjson::extra_keys`

宣言したフィールド、タグ、[パターン](#yyjsonpattern_properties)のいずれにも一致しなかったメンバをマップに取り込みます。[未知のキーを保持する](unknown-keys-and-values.md#keep-unknown-keys)を参照してください。

```cpp
inline constexpr extra_keys_t extra_keys{};
```

`yyjson::extra_keys` は [`yyjson::field`](#yyjsonfield) に渡すフィールドの設定です。C++26 のリフレクションを使う場合は、`[[=yyjson::extra_keys]]` のようにメンバに直接書くこともできます。

*   フィールドは `std::map<std::string, yyjson::value>` や `std::unordered_map<std::string, int>` など、文字列をキーとし、JSON オブジェクトとして書き出されるマップです。
*   このフィールド自体にはキーがありません。どの読み込み処理でも、フィールドやタグの名前になく、どの[パターン](#yyjsonpattern_properties)にも一致しないキーをすべて、値と共にマップに格納します。`read<T>` と `read_into` は `T()` のマップを初期状態とします。`merge_into` はパッチのメンバをマップに追加し、値が `null` のメンバについては対応するキーを削除します。
*   このフィールドには、値に対して [`yyjson::additional_properties(s...)`](api-constraints.md#constraints-of-elements) を、キーに対して `yyjson::property_names(s...)` を指定できます。読み込み時には、値より先にキーをチェックします。`merge_into` はマージ後のマップをチェックします。これらの設定がどのコンビネータにも含まれていない場合は、パッチのうち値が `null` でないメンバだけをチェックしますが、結果は同じです。
*   `yyjson::min_properties` や `yyjson::property_names` などの構造体の設定では、マップのキーも数え、チェックします。`yyjson::reject_unknown_keys` はこれらのキーを受け付けます。
*   どの書き出し処理でも、フィールドとタグの後にマップのメンバを書き出します。マップに構造体のフィールドまたはタグと同じキーがあると、`std::invalid_argument` を送出します。

次の場合はコンパイルエラーになります。

*   `yyjson::extra_keys` を 2 つのフィールドに指定した場合、または文字列をキーとするマップ以外のフィールドに指定した場合。
*   このフィールドに `yyjson::rename`、`yyjson::required`、`yyjson::skip` などのほかの設定を指定した場合。
*   `yyjson::additional_properties(false)`、`yyjson::transparent`、`yyjson::as_array` のいずれかを指定した構造体、または `VISITABLE_STRUCT` で登録した構造体で `yyjson::extra_keys` を使った場合。
*   `yyjson::property`、`yyjson::required("key", ...)`、条件、`yyjson::dependent_required` のいずれかでこのフィールドを名指しした場合。

[どのフィールドにも対応しないキー](validation.md#keys-that-no-field-names)を参照してください。

```cpp
struct Item
{
    std::string name;
    std::map<std::string, int> counts;
};

template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("counts", yyjson::extra_keys, yyjson::additional_properties(yyjson::minimum(0))));

auto item = yyjson::read<Item>(R"({"name":"pen","red":2,"blue":5})");  // -> Item{"pen", {{"blue", 5}, {"red", 2}}}
auto json = yyjson::write(item);                                       // -> {"name":"pen","blue":5,"red":2}
yyjson::merge_into(R"({"red":null,"green":1})", item);                 // -> Item{"pen", {{"blue", 5}, {"green", 1}}}
yyjson::write(Item{"pen", {{"name", 1}}});
// throws std::invalid_argument: the field of yyjson::extra_keys of Item has the key "name", which Item writes for a field or a tag
```

## `yyjson::pattern_properties`

キーを正規表現と照合し、一致したメンバをマップに振り分けます。正規表現を評価するために [`pattern_matcher<>`](api-constraints.md#yyjsonpattern_matcher-yyjsonformat_checker) を用意してください。

```cpp
struct pattern_properties
{
    consteval explicit pattern_properties(std::string_view regex);
    constexpr std::string_view regex() const noexcept;
};
```

`yyjson::pattern_properties` は [`yyjson::field`](#yyjsonfield) に渡すフィールドの設定です。C++26 のリフレクションを使う場合は、`[[=yyjson::pattern_properties("regex")]]` のようにメンバに直接書くこともできます。パターンを照合するエンジンはプログラム側で用意します。そのために [`yyjson::pattern_matcher<>`](rules-formats.md#pattern-matcher) を特殊化してください。

*   [`yyjson::extra_keys`](#yyjsonextra_keys) と同様に、フィールドは文字列をキーとするマップです。
*   このフィールド自体にはキーがありません。どの読み込み処理でも、フィールド名にもタグ名にも該当しないキーは、メンバの順に各フィールドのパターンと照合します。キーは、最初に一致したパターンを持つフィールドのマップに格納します。
*   このフィールドには、値に対して [`yyjson::additional_properties(s...)`](api-constraints.md#constraints-of-elements) を、キーに対して `yyjson::property_names(s...)` を指定できます。キーに一致したすべてのパターンでそのキーをチェックし、フィールドやタグのキーも対象にします。後から一致したパターンでは、自身のマップを変更せずに値をチェックします。このチェックで読み込んだ値はどのフィールドにも格納しないため、`yyjson::reject_missing_keys` と `yyjson::reject_null_as_missing` を適用して読み込みます。
*   `read<T>` と `read_into` は `T()` のマップを初期状態とします。`merge_into` はパッチのメンバを最初に一致したパターンのマップに追加します。値が `null` のメンバについては、対応するキーを削除します。キーに一致したほかのすべてのパターンで、マージ後の値をチェックします。
*   未知のキーを許可しない構造体でも、`yyjson::reject_unknown_keys` を指定した場合でも、マップのキーは受け付けます。構造体の設定に従ってキーを数えたりチェックしたりするときも、マップのキーを対象にします。
*   どの書き出し処理でも、フィールドとタグの後に、メンバの順序に従って各マップのメンバを書き出します。`yyjson::extra_keys` のマップはその後に続きます。マップにフィールドやタグと同じキーがある場合、または 2 つのマップに同じキーがある場合、書き出し時に `std::invalid_argument` を送出します。

次の場合はコンパイルエラーになります。

*   同じフィールドに `yyjson::pattern_properties` を 2 回指定した場合、または文字列をキーとするマップ以外のフィールドに指定した場合。
*   このフィールドに `yyjson::rename`、`yyjson::required`、`yyjson::skip`、`yyjson::extra_keys` などのほかの設定を指定した場合。
*   1 つの構造体で 64 個を超えるフィールドに `yyjson::pattern_properties` を指定した場合、`yyjson::transparent` または `yyjson::as_array` を指定した構造体で使った場合、または `VISITABLE_STRUCT` で登録した構造体で使った場合。
*   `yyjson::property`、`yyjson::required("key", ...)`、条件、`yyjson::dependent_required` のいずれかでこのフィールドを名指しした場合。
*   `yyjson::pattern_matcher<>` を特殊化せずに構造体を読み込んだ場合。

[パターンに一致するキー](validation.md#keys-that-a-pattern-matches)を参照してください。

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

auto sensor = yyjson::read<Sensor>(R"({"name":"s1","t_in":21.5,"l_room":"lab"})");
// -> Sensor{"s1", {{"t_in", 21.5}}, {{"l_room", "lab"}}}
auto json = yyjson::write(sensor);  // -> {"name":"s1","t_in":21.5,"l_room":"lab"}
yyjson::write(Sensor{"s1", {{"t_in", 21.5}}, {{"t_in", "x"}}});
// throws std::invalid_argument: the fields of yyjson::pattern_properties of Sensor have the key "t_in" more than once
```

## `yyjson::required`

[読み込みポリシー](api-options.md#read-policies)を指定しなくてもキーを必須にするには、フィールドに `required` を指定してください。JSON Schema と同様に、オブジェクトの 1 つ以上の JSON キーを必須にするには、`required("key", ...)` を使ってください。[1 つのフィールドを必須にする](validation-and-errors.md#require-one-field)を参照してください。

```cpp
inline constexpr required_t required{};

struct required_t
{
    template <typename... Ss>  // each convertible to std::string_view
    consteval auto operator()(const Ss&... keys) const;  // returns a type that the library does not name
};
```

呼び出しの形を取らない `yyjson::required` は、[`yyjson::field`](#yyjsonfield) の設定です。C++26 のリフレクションを使う場合は、`[[=yyjson::required]] int id;` のようにメンバに直接書くこともできます。それ以外の位置に書くとコンパイルエラーになります。

*   オブジェクトにフィールドのキーがない場合、`yyjson::read<T>`、`yyjson::read_into`、`cast<T>` は `yyjson::bad_cast` を送出します。`required` を指定しない場合は、`T()` でのフィールドの値を保持します。
*   マージパッチには変更しないキーを含めないため、`yyjson::merge_into` はそのキーがないオブジェクトも受け付けます。
*   [`yyjson::reject_missing_keys`](api-options.md#read-policies) を指定すると、デフォルト値のないすべてのフィールドでキーが必須になります。`required` は、どの読み込み処理でも 1 つのフィールドだけを対象にキーを必須にします。

`std::optional` フィールドに `required` を指定した場合や、`required` を [`yyjson::default_` または `yyjson::default_from`](#yyjsondefault_-yyjsondefault_from) と併用した場合は、コンパイルエラーになります。[デフォルト値と必須キー](rules-fields.md#default-values-and-required-keys)を参照してください。

`yyjson::required("key", ...)` にはフィールドの JSON キー、つまり [`yyjson::rename`](#yyjsonrename) による変更後のキーを渡します。

*   構造体に指定するには、`yyjson::annotate` または構造体の `yyjson::all_of` の中に書くか、C++26 のリフレクションを使って `struct [[=yyjson::required("key")]] S` と書きます。この場合、各キーに対応するフィールドに `yyjson::field("member", yyjson::required)` を指定するのと同じ意味になります。
*   構造体のほかのコンビネータの中では、オブジェクトのキーに対する条件になります。[フィールド間の条件](rules-conditions.md#conditions-between-fields)を参照してください。
*   構造体を格納するフィールド、`yyjson::alt` の中、`yyjson::items` の中では、その位置のオブジェクトに必須のキーを指定します。C++26 のリフレクションを使ってメンバに `[[=yyjson::required("zip")]] Address address;` と書くと、そのメンバのオブジェクトに必須のキーを指定できます。
*   2 回呼び出した場合も、呼び出しと `yyjson::field("member", yyjson::required)` を併用した場合も、指定したすべてのキーが必須になります。

2 つの形式は、適用先のオブジェクトが異なります。`yyjson::field("address", yyjson::required, yyjson::required("zip"))` では、`yyjson::required` の指定によって、構造体のキー `"address"` が必須になります。`yyjson::required("zip")` の呼び出しによって、`"address"` のオブジェクトのキー `"zip"` が必須になります。

次の場合はコンパイルエラーになります。

*   キーを指定せずに呼び出した場合、または引数に同じキーを 2 回指定した場合。
*   構造体が書き出さないキー、つまり構造体のどのフィールドにも対応しないキーや、スキップするフィールドのキーを指定した場合。隣接タグのキーはエラーになりません。[`yyjson::extra_keys`](#yyjsonextra_keys) または [`yyjson::pattern_properties`](#yyjsonpattern_properties) を指定したフィールドを持つ構造体は、ほかのどのキーでも書き出せます。
*   構造体を格納するバリアントの [`yyjson::internal_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) のキーを、その構造体に指定した場合（構造体は自身を格納するバリアントの情報を持たないため）。バリアントを格納するフィールドにこのキーを指定してもエラーにはなりません。
*   [`yyjson::extra_keys`](#yyjsonextra_keys) または [`yyjson::pattern_properties`](#yyjsonpattern_properties) を指定したフィールドのキーを指定した場合。
*   構造体またはその `yyjson::all_of` で、デフォルト値を持つフィールド（`yyjson::default_` または `yyjson::default_from<f>` を指定したフィールド、あるいは `std::optional` フィールド）のキーを指定した場合。
*   マップ、または [`yyjson::as_array`](#yyjsonas_array-yyjsonextra_items) や [`yyjson::transparent`](#yyjsontransparent) を指定した構造体で呼び出した場合。
*   フィールドで [`yyjson::additional_properties(false)`](api-constraints.md#constraints-of-elements) と併用し、同じ位置の [`yyjson::property`](#yyjsonproperty) でそのキーを指定していない場合。両方の条件を満たすオブジェクトはありません。
*   構造体またはその `yyjson::all_of` でキーを必須にした場合で、その `yyjson::all_of` のサブスキーマに `yyjson::additional_properties(false)` があり、同じサブスキーマの `yyjson::property` でそのキーを指定していないとき。

```cpp
struct Account
{
    int id = 0;
    std::string name;
};

template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("id", yyjson::required));

yyjson::read<Account>(R"({"name":"Ann"})");
// throws yyjson::bad_cast: the required key "id" is missing (line 1, column 1, pos 0); reading the key "id" of Account

struct Contact
{
    std::optional<std::string> email;
    std::optional<std::string> phone;
};

template <>
inline constexpr auto yyjson::annotations<Contact> =
    yyjson::annotate(yyjson::any_of(yyjson::required("email"), yyjson::required("phone")));

yyjson::read<Contact>(R"({})");
// throws yyjson::bad_cast: the object has all the keys of none of ["email"], ["phone"] (line 1, column 1, pos 0); reading Contact without all the keys of one of ["email"], ["phone"]
```

## `yyjson::default_`, `yyjson::default_from`

キーがないときにフィールドに設定する値を宣言します。通常、`write` は宣言したデフォルト値と等しいフィールドを省略します。[C++ の初期化子を使う場合は `default_`](field-names-and-defaults.md#supply-a-default-for-a-missing-key)、[ファイル用に別のデフォルト値を指定する場合は `default_from`](field-names-and-defaults.md#use-a-different-default-for-json-input) を使ってください。

```cpp
inline constexpr default_t default_{};

template <auto F>
inline constexpr default_from_t default_from = /* the value that F() returns */;
```

*   `yyjson::default_` は `T()` でのフィールドの値を使います。[フィールド](#yyjsonfield)または構造体全体に指定してください。構造体全体のデフォルト値の指定は、`std::optional` フィールド、個別にデフォルト値を指定したフィールド、`required` または `required("key", ...)` で必須にしたフィールドには適用されません。`T` はデフォルト構築可能でなければなりません。
*   `yyjson::default_from<f>` は `f()` をフィールドのデフォルト値にします。これは `yyjson::field` の設定です。`f` はフィールドに格納する値を返し、フィールドの型が `std::optional<U>`、`yyjson::nullable<U>`、スマートポインタ、`yyjson::indirect<U>` のいずれかであれば `U` を返します。`T()` は `f` を呼び出しません。`yyjson::read<T>`、`yyjson::read_into`、`cast<T>` のいずれかで読み込んだオブジェクトにキーがない場合は、フィールドに `f()` が設定されます。
*   C++26 のリフレクションを使う場合は、どちらも `[[=yyjson::default_]]` のようにメンバに直接書くことができ、`yyjson::default_` は `struct [[=yyjson::default_]] S` のように構造体にも書けます。

デフォルト値を持つフィールドには、次の規則が適用されます。

*   [`yyjson::reject_missing_keys`](api-options.md#read-policies) や `yyjson::strict` を指定しても、キーを省略できます。
*   `yyjson::merge_into` がそのフィールドの値として `null` を読み込むと、デフォルト値が設定されます。`yyjson::reject_missing_keys` を指定した場合、`merge_into` が `null` を受け付けるのはデフォルト値を持つフィールドだけです。
*   JSON の値としてデフォルト値と等しい場合、[`yyjson::emit_defaults`](#yyjsonemit_defaults) が適用されない限り、`yyjson::write` はそのフィールドを省略します。[`yyjson::adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) のタグを格納するフィールドは常に書き出されます。数値は JSON Schema や [JSON 値の比較](api-references.md#comparison)と同様に比較するので、`-0.0` と `0.0` は等しくなります。ライブラリは、そのフィールドを初めて書き出すときに 1 回だけデフォルト値を生成し、各値をそのデフォルト値と比較します。そのため、`f` は毎回同じ値を返す必要があります。
*   フィールドの値が番兵値と等しければ、そのフィールドがオブジェクトに書き出されることはありません。デフォルト値がフィールドの制約に違反すると、そのデフォルト値は番兵値になります。フラグに `yyjson::emit_defaults` だけを指定してデフォルト値の書き出しに失敗する場合も、そのデフォルト値は番兵値になります。デフォルト値を書き出したテキストを、`yyjson::strict` と `yyjson::reject_unknown_keys` を指定した読み込み処理が拒否する場合も同様です。`yyjson::emit_defaults` や `yyjson::min_properties` を指定してもこの動作は変わらず、`yyjson::validate` はこのフィールドをチェックせず、JSON Schema にもこのフィールドの `default` は含まれません。[デフォルト値と必須キー](rules-fields.md#default-values-and-required-keys)を参照してください。

`std::optional` フィールドにもデフォルト値があり、`T()` での値が使われます。値があれば書き出され、空なら省略されます。`yyjson::default_` または `yyjson::default_from<f>` を指定した場合は、そのデフォルト値と等しいときに省略されます。

同じフィールドにデフォルト値を 2 つ指定した場合、またはスキップするフィールド、[透過的な構造体](#yyjsontransparent)のフィールド、[`yyjson::adjacent_tag`](#yyjsoninternal_tag-yyjsonadjacent_tag) でタグを付けるフィールドのいずれかにデフォルト値を指定した場合は、コンパイルエラーになります。[デフォルト値と必須キー](rules-fields.md#default-values-and-required-keys)を参照してください。

```cpp
struct Page
{
    int size = 20;
    int offset = 0;
    std::optional<std::string> cursor;
};

template <>
inline constexpr auto yyjson::annotations<Page> = yyjson::annotate(yyjson::field("size", yyjson::default_));

yyjson::write(Page());                                     // -> {"offset":0}
yyjson::write(Page{50, 0, "c1"});                          // -> {"size":50,"offset":0,"cursor":"c1"}
yyjson::read<Page>(R"({"offset":40})", yyjson::strict);    // -> {20, 40, std::nullopt}
```

## `yyjson::emit_defaults`

宣言したデフォルト値と等しいために通常は省略されるフィールドも書き出します。

```cpp
inline constexpr emit_defaults_t emit_defaults{};
```

*   [`yyjson::field`](#yyjsonfield) の設定として指定すると、そのフィールドに適用されます。フィールドにはデフォルト値が必要で、フィールドに `yyjson::default_` または `yyjson::default_from<f>` を指定するか、構造体に `yyjson::default_` を指定します。指定しないとコンパイルエラーになります。C++26 のリフレクションを使う場合は、`[[=yyjson::emit_defaults]]` のようにメンバに直接書くこともできます。
*   [`yyjson::write`](api-functions.md#yyjsonwrite) の引数として渡すと、その呼び出しで書き出すすべてのフィールドに適用されます。

`emit_defaults` を指定してもフィールドにはデフォルト値があるため、入力オブジェクトではそのキーを省略できます。書き出し時には、空の `std::optional` フィールドと[番兵値](#yyjsondefault_-yyjsondefault_from)に等しいフィールドは、`emit_defaults` を指定しても省略されます。デフォルト値が番兵値のフィールドに `emit_defaults` を指定しても、ライブラリは警告を出しません。

```cpp
yyjson::write(Page(), yyjson::emit_defaults);  // -> {"size":20,"offset":0}
```

## `yyjson::internal_tag`, `yyjson::adjacent_tag`

[オブジェクトの中](cpp-type-conversions.md#select-a-variant-by-a-tag)または[ペイロードの隣](recursive-and-variant-types.md#read-a-tag-beside-the-payload)にあるキーで、`std::variant` の選択肢を選びます。

```cpp
template <std::size_t N>
consteval auto internal_tag(std::string_view key, const std::string_view (&ids)[N]);
template <std::size_t N>
consteval auto adjacent_tag(std::string_view key, const std::string_view (&ids)[N]);
```

`ids` にはテンプレート引数の順に名前を並べます。`internal_tag` では `std::monostate` を省略してください。`adjacent_tag` では、`std::monostate` を省略するか、すべての選択肢に名前を付けてください。名前を付けた `std::monostate` のタグは `null` の隣に書き出されます。値を読み込むには、`null` であってもそのタグが必要です。

*   `internal_tag` は `{"type":"circle","radius":1}` のように、選択肢のオブジェクトの中にタグを置きます。これは [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate) に渡すバリアント型の設定です。
*   `adjacent_tag` は `{"type":"circle","shape":{"radius":1}}` のように、バリアントを格納する構造体のオブジェクト内で、そのフィールドの隣にタグを置きます。これは [`yyjson::field`](#yyjsonfield) に渡す、そのフィールドの設定です。

[タグ付きバリアント](rules-tags.md#tagged-variants) を参照してください。

## `yyjson::enum_format`, `yyjson::enumerator`

列挙型の書き出し方法と読み込み方法、および個々の列挙子の JSON 上の名前を指定します。

```cpp
enum class enum_format : std::uint8_t
{
    name,
    integer,
    name_or_integer
};

template <typename... As>
consteval enumerator_annotation<As...> enumerator(std::string_view name, As... values);
```

*   デフォルトの `enum_format::name` は、列挙子の名前で列挙型を変換します。`integer` は、列挙型の基底型の整数として変換します。`name_or_integer` は名前を書き出し、名前のない値には整数を使い、読み込み時には両方を受け付けます。
*   `enumerator(name, yyjson::rename("json-name"))` は、列挙子 `name` に JSON 上で別の名前を付けます。指定できる設定は [`yyjson::rename`](#yyjsonrename) だけです。

どちらも [`yyjson::annotate`](#yyjsonannotationst-yyjsonannotate) に渡す列挙型の設定です。[表現形式と列挙子の名前の変更](rules-enums.md#formats-and-renamed-enumerators)を参照してください。
