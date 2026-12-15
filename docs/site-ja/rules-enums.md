# 列挙型 { #enumerations }

デフォルトでは、列挙型の値は列挙子名を表す JSON 文字列に変換されます。[形式](#formats-and-renamed-enumerators)の設定で、代わりに整数を使ったり、列挙子の名前を変更したりできます。

## 列挙子名 { #enumerator-names }

列挙型の値と、列挙子名を表す JSON 文字列は相互に変換できます。[field-reflection](https://github.com/yosh-matsuda/field-reflection) はマクロも登録も使わずに名前を検出します。

```cpp
using namespace yyjson;

enum class Level { debug, info, warning };

struct Logger
{
    std::string name;
    Level level = Level::info;
};

auto logger = read<Logger>(R"({"name":"app","level":"warning"})");
// -> Logger{"app", Level::warning}
auto json = write(logger);
// -> {"name":"app","level":"warning"}
```

*   どの列挙子名にも一致しない JSON 文字列や JSON の数値を渡すと、`yyjson::bad_cast` 例外が発生します。名前の大文字と小文字は区別されます。2 つの列挙子の値が同じ場合は、先に宣言したほうの名前を使い、もう一方の名前は読み込めません。
*   フラグの組み合わせなど、どの列挙子にも対応しない値には名前がありません。こうした値を書き出すと `yyjson::write_error` 例外が発生し、メッセージに型と値が示されます。`yyjson::validate` でも同じ例外が発生します。このような列挙型には[別の形式](#formats-and-renamed-enumerators)を指定します。
*   C++20 で field-reflection が検出するのは、値が [-128, 128] の範囲にある列挙子だけです。範囲外の列挙子も名前がないものとして扱われます。C++26 の静的リフレクションはすべての列挙子を検出します。特定の列挙型の検出範囲を広げるには、`field_reflection::enum_range` を特殊化します。ただし、コンパイル時間は長くなります。

    ```cpp
    template <>
    struct field_reflection::enum_range<Level>
    {
        static constexpr int min = 0;
        static constexpr int max = 1000;
    };
    ```

*   `std::map<Level, int>` など、列挙型をキーとするマップやペアの範囲は、列挙子名をキーとする JSON オブジェクト（`{"debug":1,"info":2}`）になります。
*   列挙型を候補に含む `std::variant` は JSON 文字列を列挙型として扱うため、`std::variant<Level, int>` は `5` を `int` として読み込みます。
*   列挙型にユーザ定義の caster がある場合は、形式や名前よりも caster による変換が優先されます。このような列挙型をキーとするマップは、整数をキーとするマップと同様に `[key, value]` のペアの配列になります。
*   `std::byte` には列挙子がなく、[`yyjson::enum_format::integer`](#formats-and-renamed-enumerators) を指定した列挙型として 0 から 255 までの整数と相互に変換されます。

## 形式の指定と列挙子名の変更 { #formats-and-renamed-enumerators }

列挙型の[アノテーション](rules-fields.md#annotations)には、次の 2 つの設定を指定できます。

*   `yyjson::enum_format` で、列挙子名と基底型の整数のどちらを使うかを選びます。
*   `yyjson::enumerator("name", yyjson::rename("json-name"))` で、JSON で使う列挙子の名前を変更します。

```cpp
enum class Permission : unsigned { read = 1, write = 2, execute = 4 };
template <>
inline constexpr auto yyjson::annotations<Permission> = yyjson::annotate(yyjson::enum_format::integer);

enum class Status { todo, in_progress, done };
template <>
inline constexpr auto yyjson::annotations<Status> =
    yyjson::annotate(yyjson::enumerator("in_progress", yyjson::rename("in-progress")));

auto json = yyjson::write(std::tuple{Permission{5}, Status::in_progress});
// -> [5,"in-progress"]
```

| `yyjson::enum_format` | 書き出し形式 | 読み込み可能な値 | マップのキー |
| --- | --- | --- | --- |
| `name`（デフォルト） | 名前。名前のない値では例外が発生 | 名前 | 名前 |
| `integer` | 基底型の整数 | JSON の数値 | `"-1"` など、整数を表す文字列 |
| `name_or_integer` | 名前。名前のない値は整数 | 名前と JSON の数値 | 名前または整数を表す文字列 |

*   JSON の数値には、列挙型の基底型と同じ読み込み規則が適用されます。`2.0` は `2` として読み込めますが、`2.5` や基底型の範囲外の数値では `yyjson::bad_cast` 例外が発生します。整数のキーを読み戻せるのは、書き出し時と同じ形式の場合だけです。符号 `+` や先頭の余分なゼロがあると読み戻せません。
*   `name_or_integer` は、フラグや、C++20 のバックエンドが検出できない値を含む列挙型に使う形式です。`std::variant` は、JSON の数値を `integer` または `name_or_integer` の列挙型として、JSON 文字列を `name` または `name_or_integer` の列挙型として扱います。
*   名前を変更した列挙子の読み書きには、新しい名前だけを使います。C++ で宣言した名前は読み込めません。
*   C++26 のアノテーションでは、列挙型に `[[=yyjson::enum_format::integer]]` を、列挙子に `[[=yyjson::rename("json-name")]]` を指定すると同じ設定になります（[C++26 のアノテーション](rules-fields.md#c26-annotations)を参照）。
*   次の場合は `static_assert` でコンパイルエラーになります。
    *   `yyjson::enumerator` に、別名や C++20 での `field_reflection::enum_range` の範囲外の列挙子など、どの列挙子にも対応しない名前を指定した場合
    *   `yyjson::enumerator` に `yyjson::rename` 以外の設定を指定した場合
    *   同じ列挙子の名前を 2 回変更した場合や、変更後に 2 つの列挙子が同じ名前になった場合
    *   名前が空の場合
    *   形式を 2 つ指定した場合
    *   `integer` の列挙型で列挙子の名前を変更した場合
    *   `name_or_integer` の列挙型で、`"5"` や `"-1"` のように、数字だけの名前や数字の先頭にマイナス記号を付けた名前を使った場合（マップのキーにすると整数と区別できないため）
