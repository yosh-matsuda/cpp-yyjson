# 構造体 { #structs }

構造体は、フィールド名をキーとする JSON オブジェクトに変換されます。ライブラリは次の 2 つの方法のいずれかでフィールドを特定します。

*   [リフレクション](#reflection)では、登録なしでコンパイル時にフィールドを検出します。対象は集成体です。
*   [`VISITABLE_STRUCT`](#visitable_struct) では、マクロでフィールドを登録します。独自のコンストラクタを持つ型など、フィールドが公開されている構造体やクラスで使え、リフレクションより優先されます。

## リフレクション { #reflection }

コンパイル時リフレクションでは、caster の定義も登録も不要で、フィールド名に基づいて C++ の構造体と JSON オブジェクトを相互に変換できます。この機能は、このライブラリに同梱の [field-reflection](https://github.com/yosh-matsuda/field-reflection) が提供します。

```cpp
using namespace yyjson;

struct X
{
    int a;
    std::optional<double> b;
    std::string c = "default";
};

auto reflectable = X{.a = 1, .b = std::nullopt, .c = "x"};
auto serialized = object(reflectable);
// -> {"a":1,"c":"x"}

auto deserialized = cast<X>(serialized);
// -> X{.a = 1, .b = std::nullopt, .c = "x"}
```

構造体が `field_reflection::field_namable` コンセプトを満たし、すべてのフィールドの型が変換可能であれば、その構造体を変換できます。具体的には、構造体が次の条件を満たす必要があります。

*   [集成体型](https://en.cppreference.com/w/cpp/types/is_aggregate)であること。すべてのフィールドが公開され、コンストラクタも仮想関数も宣言されていないこと。
*   デフォルト初期化できること。

独自のコンストラクタと公開フィールドを持つ構造体は、代わりに [`VISITABLE_STRUCT`](#visitable_struct) で登録できますが、非公開フィールドを持つ構造体には[ユーザ定義の caster](rules-casters.md#user-defined-casters) が必要です。

ほかの条件は C++ の規格によって異なります。GCC 16 で `-std=c++26 -freflection` を指定しても C++20 の規則を維持するには、マクロ `FIELD_RFL_DISABLE_STD_REFLECTION` を定義します。このマクロを定義しなければ、C++26 の静的リフレクションが使われます。

| 項目 | C++20 | C++26 のリフレクション |
| --- | --- | --- |
| 基底クラス | 変換不可 | 基底クラスのフィールドから順に変換 |
| フィールド数 | 最大 100 | 制限なし |
| `const` メンバ | 書き出しのみ可 | 書き出しのみ可 |
| 参照メンバ | 変換不可 | 書き出しのみ可 |
| [名前](rules-enums.md#enumerations)で変換できる列挙子 | 範囲を広げない限り [-128, 128] の値 | すべて |
| フィールドの設定をメンバに直接指定 | 不可。[`yyjson::annotations`](rules-fields.md#annotations) を使用 | [C++26 のアノテーション](rules-fields.md#c26-annotations) |

*   `const` メンバを持つ構造体など、書き出し専用の構造体を `cast<T>`、`yyjson::read<T>` などで読み込もうとすると、どの関数を使っても呼び出し箇所でコンパイルエラーになります。
*   C++26 では、派生クラスの `yyjson::annotations` で基底クラスのフィールド名も変更できます。
*   リフレクション対象の構造体は、`begin()` と `end()` を持っていても、フィールドに対応する JSON オブジェクトになります。`std::array` は JSON 配列に変換されます。
*   入力範囲である基底クラスを 1 つだけラップする集成体にアノテーションがなければ、C++20 でも C++26 でも範囲として変換します。集成体自体が入力範囲であり、独自のデータメンバを持たないことが条件です。

`int a[3]` や `double m[2][3]` などの C 配列のフィールドは、`std::array` と同様に JSON 配列と相互に変換できます。JSON 配列と C 配列の要素数が異なると、`yyjson::bad_cast` 例外が発生します。`char` 配列のフィールドは `std::array<char, N>` と同じく整数の配列です。テキストには `std::string` を使います。これらの規則は、`VISITABLE_STRUCT` で登録した構造体のフィールドにも適用されます。`char` 配列が文字列リテラルと同様に文字列として扱われるのは、`value` または `write` に直接渡した場合だけです。文字列は最初の NUL 文字か配列の末尾で終わります。

```cpp
struct Matrix
{
    char tag[2];
    double m[2][2];
};

auto json = yyjson::write(Matrix{{'a', 'b'}, {{1.0, 2.0}, {3.0, 4.0}}});
// -> {"tag":[97,98],"m":[[1.0,2.0],[3.0,4.0]]}
```

`struct Tag {};` などの空の構造体は `{}` と相互に変換され、JSON オブジェクトを読み込むときはそのメンバを無視します。標準ライブラリや cpp-yyjson の空のクラスはそれぞれ固有の意味を持ち、例えば `std::monostate` は JSON の null を表します。

## `VISITABLE_STRUCT`

[コンストラクタと公開フィールドを持つクラス](cpp-type-conversions.md#register-a-class-with-a-constructor)、C++20 でフィールドが 100 個を超える構造体、一部のフィールドだけを JSON に含める型には `VISITABLE_STRUCT` を使ってください。このマクロには最大 1365 個のフィールドを指定できます。マクロは `yyjson::visit_struct<T>` を特殊化し、リフレクションより優先されます。書き出しだけでも登録にはデフォルトコンストラクタが必要で、ない場合は `static_assert` でコンパイルエラーになります。

[リフレクションの例](#reflection)を次のように変更します。`X` の定義の直後で、初めて変換する前にフィールドを登録します。これで `c` は JSON に現れなくなり、読み込み時には初期化子で指定した値がそのまま残ります。

```cpp
// register the fields except `c`
VISITABLE_STRUCT(X, a, b);

auto visitable = X{.a = 1, .b = std::nullopt, .c = "x"};
auto serialized = object(visitable);
// -> {"a":1}

auto deserialized = cast<X>(serialized);
// -> X{.a = 1, .b = std::nullopt, .c = "default"}
```
