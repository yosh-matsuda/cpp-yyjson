# ユーティリティ { #utilities }

## `yyjson::nullable`

空のフィールドを JSON の `null` として表すには、`nullable<T>` を使ってください。キーがない場合と `null` が明示された場合の区別については、[明示的な null の保持](field-names-and-defaults.md#preserve-an-explicit-null)を参照してください。

```cpp
template <typename T>
class nullable
{
public:
    using value_type = T;

    constexpr nullable() noexcept;                    // empty
    constexpr nullable(std::nullopt_t) noexcept;      // empty
    template <typename U = T>
    constexpr explicit(!std::is_convertible_v<U, T>) nullable(U&& u);
    template <typename... Us>
    constexpr explicit nullable(std::in_place_t, Us&&... us);

    constexpr nullable& operator=(std::nullopt_t) noexcept;
    template <typename U = T>
    constexpr nullable& operator=(U&& u);

    constexpr bool has_value() const noexcept;
    constexpr explicit operator bool() const noexcept;
    constexpr const T& operator*() const& noexcept;   // and the overloads for T&, const T&& and T&&
    constexpr const T* operator->() const noexcept;
    constexpr T* operator->() noexcept;
    constexpr const T& value() const&;                // throws std::bad_optional_access when empty; and the other overloads
    template <typename U>
    constexpr T value_or(U&& u) const&;               // and the overload for &&

    constexpr void reset() noexcept;
    template <typename... Us>
    constexpr T& emplace(Us&&... us);
    constexpr void swap(nullable& other) noexcept(std::is_nothrow_swappable_v<std::optional<T>>);
    friend constexpr void swap(nullable& lhs, nullable& rhs) noexcept(noexcept(lhs.swap(rhs)));
};
template <typename T>
nullable(T) -> nullable<T>;

// == and <=> with std::nullopt and with nullable<U>: an empty nullable is equal to an empty one and less than a value
// == with a value of U
```

`nullable<T>` は `std::optional<T>` のインターフェースの一部に対応しています。[変換規則](rules-fields.md#default-values-and-required-keys)には次の違いがあります。

*   `null` を読み込むと空の `nullable` になり、空の `nullable` は `null` として書き出されます。ルート、フィールド、要素、マップの値、タプルの要素のどの位置でも同じです。
*   構造体のフィールドに使っても、それだけでキーが省略可能になるわけではありません。[`yyjson::reject_missing_keys`](api-options.md#read-policies) を指定すると、`T` 型のフィールドと同様に、そのキーのないオブジェクトは拒否されます。このポリシーを指定しない場合、キーがなければフィールドは初期化子の値を保持します。
*   フィールドに `std::optional<yyjson::nullable<T>>` を使うと、キーがない（`std::nullopt`）、値が `null`（空の `nullable`）、値が `T` の 3 つの状態を区別できます。

`nullable<std::optional<U>>` と `nullable<nullable<U>>` はコンパイルエラーになります。

```cpp
struct Profile
{
    std::string name;
    yyjson::nullable<std::string> email;
    std::optional<yyjson::nullable<int>> age;
};

auto p = yyjson::read<Profile>(R"({"name":"Ann","email":null,"age":null})");
// -> p.email is empty, p.age holds an empty nullable
yyjson::write(Profile{"Bob", std::nullopt, std::nullopt});  // -> {"name":"Bob","email":null}
```

## `yyjson::indirect`

コピー可能な再帰モデルについては、[予備の接続先を含めて設定をコピーする例](recursive-and-variant-types.md#copy-a-chain-of-fallbacks)を参照してください。

[再帰構造体](rules-recursive.md#fields-of-the-type-that-holds-them)が自身と同じ型の値を持てるように、`T` をヒープ上に格納します。JSON 表現は `T` と同じです。

```cpp
template <typename T>
class indirect
{
public:
    using value_type = T;
    using pointer = T*;
    using const_pointer = const T*;

    constexpr explicit indirect();                    // holds T()
    constexpr indirect(const indirect& other);        // copies the value
    constexpr indirect(indirect&& other) noexcept;    // other holds no value afterwards
    template <typename U = T>
    constexpr explicit indirect(U&& u);               // T(std::forward<U>(u)); a class T from T or a class derived from T only
    template <typename... Us>
    constexpr explicit indirect(std::in_place_t, Us&&... us);
    template <typename I, typename... Us>
    constexpr explicit indirect(std::in_place_t, std::initializer_list<I> il, Us&&... us);
    constexpr ~indirect();

    constexpr indirect& operator=(const indirect& other);
    constexpr indirect& operator=(indirect&& other) noexcept;
    template <typename U = T>
    constexpr indirect& operator=(U&& u);             // a class T from T or a class derived from T only

    constexpr const T& operator*() const& noexcept;   // and the overloads for T&, const T&& and T&&
    constexpr const_pointer operator->() const noexcept;
    constexpr pointer operator->() noexcept;
    constexpr bool valueless_after_move() const noexcept;

    constexpr void swap(indirect& other) noexcept;
    friend constexpr void swap(indirect& lhs, indirect& rhs) noexcept;
};
template <typename T>
indirect(T) -> indirect<T>;

// ==, <=> of two indirects and of an indirect and a value, by the values they hold;
// one that holds no value compares equal to another that holds none and less than any other
template <typename T>
struct std::hash<yyjson::indirect<T>>;  // when std::hash<T> is enabled
```

インターフェースは C++26 の `std::indirect` からアロケータ対応を除いたもので、さらに制限が 1 つあります。`T` がクラス型の場合、直接構築と代入で受け取れるのは `T` とその派生クラスだけです。それ以外のコンストラクタ引数は、`std::in_place` の後に渡してください。C++20 のリフレクションでは、ある引数を `T` が受け取れるかどうかを調べます。上記の制限により、このチェックの途中で `std::indirect` が同じチェックを再帰的に行うのを避けられます。

*   `indirect<T>` をメンバの型として使う箇所では、`T` は不完全型でも構いません。
*   ムーブ後の `indirect` を逆参照すると未定義動作になります。書き出すと `std::invalid_argument` が発生し、読み込むと新しい値が設定されます。
*   デフォルトコンストラクタは `explicit` です。`indirect<U>` 型のメンバを持つ構造体は、`S{}` ではなく `S()` で値初期化します。
*   `std::indirect` の読み込みと書き出しも同じ方法で行います。C++26 でも `yyjson::indirect` はその別名ではありません。

```cpp
struct Expr
{
    std::string op;
    std::optional<yyjson::indirect<Expr>> lhs;
};

auto expr = Expr{.op = "-", .lhs = yyjson::indirect<Expr>(Expr{.op = "1", .lhs = std::nullopt})};
yyjson::write(expr);  // -> {"op":"-","lhs":{"op":"1"}}

auto text = yyjson::indirect<std::string>(std::in_place, "text");  // not from "text" alone: std::string is a class
```

## `yyjson::with_caster`

`X` を使って特定の箇所だけで `T` の変換方法を変更します。他の箇所での `T` の変換方法は変わりません。[1 つのフィールド用の caster](rules-casters.md#a-caster-for-one-field)を参照してください。

```cpp
template <typename T, typename X>
class with_caster
{
public:
    using value_type = T;
    using caster_type = X;

    T value;

    constexpr with_caster() = default;
    template <typename U = T>
    constexpr explicit(!std::is_convertible_v<U, T>) with_caster(U&& u);  // not from a with_caster or std::in_place
    constexpr with_caster(std::initializer_list<E> list);                 // when T has a value_type E and takes such a list
    template <typename... Args>
    constexpr explicit with_caster(std::in_place_t, Args&&... args);

    constexpr T& operator*() & noexcept;          // and the overloads for const T& and T&&
    constexpr T* operator->() noexcept;           // and the overload for const T*
    constexpr operator T&() & noexcept;
    constexpr operator const T&() const& noexcept;
    constexpr operator T() &&;
};

// == and <=> of two with_casters of the same T and X, and of a with_caster and a value of U, by the values;
// == and <=> of with_casters of another T or X are deleted
template <typename T, typename X>
struct std::hash<yyjson::with_caster<T, X>>;               // when std::hash<T> is enabled
template <typename T, typename X, typename CharT>
struct std::formatter<yyjson::with_caster<T, X>, CharT>;   // formats the value as std::formatter<T, CharT> does
// std::basic_common_reference: the common reference of T and U, so that with_caster<int, X> and int are comparable
```

`X` には [caster の静的関数](api-casters.md#yyjsoncastert)として `from_json` と `to_json` のいずれかまたは両方を定義し、必要に応じて `should_omit` と `presence_type` も定義します。関数を定義しなかった方向には、`T` の通常の変換を使います。

*   ラッパーのサイズは `T` と同じです。`T` がトリビアル型ならラッパーもトリビアル型ですが、集成体ではありません。
*   `operator*`、`operator->`、参照への変換が返す参照は `value` を指します。`const std::string& s = make().password;` のように一時ラッパーの値に参照を束縛すると、コンパイラが警告を出すことがあります。
*   `with_caster<with_caster<T, X>, Y>` はコンパイルエラーになります。
*   フォーマッタは `X` が書き出す JSON ではなく、値自体を整形します。
*   `std::string` と `std::string_view` には共通参照型がないため、`with_caster<std::string, X>` と `std::string_view` にも共通参照型はありません。

```cpp
yyjson::with_caster<int, Hex> h = 26;
yyjson::write(h);                                         // -> "1a"
yyjson::read<yyjson::with_caster<int, Hex>>(R"("ff")");  // -> holds 255
auto less = h < 30;                                       // -> true
std::format("{}", h);                                     // -> "26"
```

## `yyjson::any_of_variant`, `yyjson::alt`

`any_of_variant` は、JSON Schema の `anyOf` と同様に、[候補ごとに制約を指定できる](rules-variants.md#alternatives-with-constraints)バリアントです。

[アカウント検索の例](recursive-and-variant-types.md#choose-between-untagged-alternatives)では、ID と名前の両方を指定したときの `std::variant`、`any_of_variant`、`one_of_variant` の動作を比較しています。

```cpp
template <typename T, auto... Settings>
struct alt;  // declared only

template <typename... As>
struct any_of_variant : std::variant</* T of each A */...>
{
    using variant_type = std::variant</* T of each A */...>;
    using variant_type::variant_type;
    using variant_type::operator=;
};

// std::variant_size and std::variant_alternative of any_of_variant<As...> are those of variant_type
```

*   `As` の各 `A` には、型 `T` または `yyjson::alt<T, settings...>` を指定します。`yyjson::alt<T>` は `T` です。
*   `T` 型のフィールドと同じ設定（[制約](api-constraints.md#constraints)、[要素の制約](api-constraints.md#constraints-of-elements)、[コンビネータ](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of)、[`yyjson::matches<T>`](api-constraints.md#yyjsonmatchest)、構造体の場合はさらにオブジェクト用のキーワード）を使ってください。
*   JSON のキーを参照するには、[`yyjson::property("key", s...)`](api-annotations.md#yyjsonproperty) または [`yyjson::required("key", ...)`](api-annotations.md#yyjsonrequired) を使ってください。[入れ子のオブジェクトに関する規則](rules-conditions.md#keywords-of-an-object-at-a-field)に従えば、構造体、`yyjson::value`、`yyjson::object`、構造体を候補に含むバリアントに使えます。`yyjson::alt` の中では、`yyjson::field` も `yyjson::required` タグ単体も使えません。
*   `yyjson::alt` の中で `yyjson::additional_properties(false)` を指定すると、その候補の `yyjson::property` で指定したキーとタグのキーだけを受け付けます。
*   設定は値で渡すか、`constexpr` 変数へのポインタで渡してください。C++26 より前の規格では、`std::string_view` 変数から作った設定と `yyjson::dependent_required` にはポインタを使ってください。
*   読み込みではタグなしの `std::variant` と同じように各候補を試します。候補が値を読み込むのは、値を `T` に変換でき、かつその候補の設定を満たす場合だけです。`write` は設定をチェックしません。[`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) と、`with_validation` を指定した `write` は設定をチェックします。
*   どの候補でも値を読み込めない場合は、読み込み時に `yyjson::bad_cast` が発生します。[タグなしバリアント](rules-variants.md#untagged-variants)と同じく、メッセージには候補ごとの理由が示されます。
*   `yyjson::alt` を別の位置に置く場合、`yyjson::alt` の中に `yyjson::alt` を置く場合、`yyjson::alt` の直下に `yyjson::required` を置く場合、`yyjson::alt` 内の `yyjson::field` に `yyjson::rename` を指定する場合、バリアントに `yyjson::internal_tag` または `yyjson::adjacent_tag` を指定する場合は、コンパイルエラーになります。

設定の [`yyjson::any_of`](api-constraints.md#yyjsonnot_-yyjsonif_then_else-yyjsonall_of-yyjsonany_of-yyjsonone_of) は別の機能で、フィールドの値に制約を課します。

```cpp
using Id = yyjson::any_of_variant<yyjson::alt<int, yyjson::minimum(1)>, yyjson::alt<std::string, yyjson::max_length(8)>>;

auto id = yyjson::read<Id>(R"("ab")");  // -> holds "ab", id.index() is 1
yyjson::write(Id(std::in_place_index<0>, 7));  // -> 7
```

## `yyjson::one_of_variant`

JSON Schema の `oneOf` と同様に、値がちょうど 1 つの候補に一致する必要があるバリアントです。[ちょうど 1 つの候補に一致する場合](rules-variants.md#exactly-one-alternative)を参照してください。

```cpp
template <typename... As>
struct one_of_variant : std::variant</* T of each A */...>
{
    using variant_type = std::variant</* T of each A */...>;
    using variant_type::variant_type;
    using variant_type::operator=;
};

// std::variant_size and std::variant_alternative of one_of_variant<As...> are those of variant_type
```

*   テンプレート引数、`yyjson::alt`、書き出し、コンパイルエラーは [`yyjson::any_of_variant`](#yyjsonany_of_variant-yyjsonalt) と同じです。
*   `yyjson::reject_missing_keys`、`yyjson::reject_null_as_missing`、候補自身のポリシーを適用して値を読み込め、かつ値がその候補の設定を満たすとき、候補は値に一致します。呼び出し時のポリシーのうち一致判定に影響するのは `yyjson::reject_unknown_keys` だけで、候補が読み込むすべての構造体で未知のキーを拒否します。そのため、候補だけを通常どおり読み込むと、バリアントが拒否する値を受け付けることがあります。
*   読み込みでは、一致する唯一の候補に呼び出し時のポリシーを適用し、その候補を返します。どの候補にも一致しない場合や 2 つの候補に一致する場合、読み込み時に `yyjson::bad_cast` が発生します。どの候補にも一致しない場合は、メッセージに候補ごとの理由が示されます。
*   直接読み込みでほかの候補も一致するかどうかを判定できない場合は、ドキュメントを介して読み込みます。一致する候補が見つかると、同じ値に一致する可能性のない候補はスキップします。例えば、2 つの構造体で同じキーをそれぞれ 1 回だけ指定し、その値に異なる文字列定数を要求する場合です。スキップした候補のコンストラクタは実行されません。呼び出し側のポリシーがより厳しい場合、選んだ候補を読み直すことがあります。再帰的なバリアントでは、この 2 回目の読み込みも[バックトラッキングの上限](rules-recursive.md#recursive-types)の判定に含めます。
*   ある候補が読み込める値を、すべて別の候補でも読み込める場合があります。ライブラリがそのことを証明できる場合、その候補はコンパイルエラーになります。ライブラリは null、真偽値、数値、文字列、配列をそれぞれの上限と下限で比較します。構造体はキーとフィールドの上限・下限で、その他の型は対応する JSON 値の種類で比較します。配列の要素は比較しません。設定の `yyjson::one_of` はこのようなサブスキーマを受け付けます。

```cpp
using Range = yyjson::one_of_variant<yyjson::alt<int, yyjson::minimum(0)>, yyjson::alt<int, yyjson::maximum(10)>>;

yyjson::read<Range>("-1").index();  // -> 1
yyjson::read<Range>("5");           // throws yyjson::bad_cast: the value matches more than one alternative
```

## `yyjson::overloaded`

`std::visit` とメンバ関数 `inspect(visitor)` 用に、複数のラムダ式を 1 つの関数オブジェクトにまとめます。

```cpp
template <typename... Ts>
struct overloaded : Ts...
{
    using Ts::operator()...;
};
```

ラムダ式をオーバーロードする一般的なヘルパーと同じように、呼び出し先を解決します。

```cpp
auto val = yyjson::read(R"({"id":1,"name":"cpp-yyjson","ok":true})");
auto obj = *val.as_object();

auto id = std::visit(yyjson::overloaded{
                         [](std::uint64_t value) { return std::to_string(value); },
                         [](std::int64_t value) { return std::to_string(value); },
                         [](const auto&) { return std::string(); }
                     },
                     obj["id"].inspect());

auto name = std::visit(yyjson::overloaded{
                           [](std::string_view value) { return std::string(value); },
                           [](const auto&) { return std::string(); }
                       },
                       obj["name"].inspect());

std::cout << id << ", " << name << std::endl;
// 1, cpp-yyjson
```

再帰的なビジターにも対応しています。呼び出しの引数に一致するラムダ式がない場合、`overloaded` は自身を第 1 引数にして自分自身を呼び直し、ラムダ式はこの引数を `self` パラメータで受け取ります。`self` は `overloaded&` として渡されるため、再帰的なビジターは `const` でないオブジェクトに格納してください。

```cpp
using namespace yyjson;

// Count the values in a document
auto count = std::size_t{0};
auto walk = overloaded{
    [&](auto& self, reader::const_value_ref value) -> void {
        ++count;
        value.inspect(self);
    },
    [](auto&, auto) {},
    [](auto& self, reader::const_array_ref array) {
        for (const auto child : array)
        {
            self(child);
        }
    },
    [](auto& self, reader::const_object_ref object) {
        for (const auto& [key, child] : object)
        {
            self(child);
        }
    }
};

auto doc = yyjson::read(R"({"items":[1,{"nested":[2,3]}]})");
// Pass a reference: a reader::value would match the catch-all lambda exactly
walk(reader::const_value_ref(doc));
std::cout << count << std::endl;
// 7
```
