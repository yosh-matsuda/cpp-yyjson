# スキーマのカスタマイズ { #schema-customization }

## 型名 { #names-of-types }

デフォルトでは、ライブラリは C++ の構造体名や列挙型名から、`$defs` 内の名前を決めます。`::` はすべて `.` に置き換え、それ以外の文字で `[A-Za-z0-9._-]` に含まれないものはそれぞれ `_` に置き換えます。例えば `ns::Box<int>` は `ns.Box_int_` になります。

C++ の型名を変更しても公開名を維持するには、[型のアノテーション](rules-fields.md#annotations)に `yyjson::schema_name("Name")` を指定します。構造体、列挙型、バリアント、caster を持つ型に名前を付けられます。バリアントと caster を持つ型が `$defs` に含まれるのは、名前を付けた場合だけです。

名前が空の場合や `[A-Za-z0-9._-]` 以外の文字を含む場合は、コンパイルエラーになります。2 つの型が同じ名前を使うと、`json_schema` は `std::invalid_argument` を送出します。

型の使い方によっては、1 つの型から複数の定義が生成されます。

*   構造体のキーワードが[内部タグ](rules-tags.md#internal-tag)のキーも対象とする場合、その構造体の定義名は `Name-key` になります。ここで `key` はタグのキーです。例えば、`yyjson::additional_properties(false)` を指定した選択肢でも、タグのキーは受け付ける必要があります。
*   `from_json` に 2 つの形式がある [caster](#casters) では、フィールドと要素で読み込み方法が異なることがあります。フィールドの定義名は `Name-field` になります。
*   [コレクション](schema-options.md#openapi-and-schema-collections)では、ある型の読み込み用スキーマと書き出し用スキーマが異なる場合、定義名は `Name-Input` と `Name-Output` になります。

明示的に指定した `yyjson::schema_name` は、`Name-field` のように自動生成された名前より優先されます。名前が重複すると、ライブラリは自動生成した名前に `_2` などの接尾辞を付けます。

## メタデータ { #metadata }

次の設定で、プログラムによるデータの読み込み方法や書き出し方法を変えずに、エクスポートするスキーマにアノテーションキーワードを追加できます。

| 設定 | キーワード |
| --- | --- |
| `yyjson::title("text")` | `title` |
| `yyjson::description("text")` | `description` |
| `yyjson::deprecated` | `"deprecated": true` |
| `yyjson::read_only` | `"readOnly": true` |
| `yyjson::write_only` | `"writeOnly": true` |
| `yyjson::examples("json", ...)` | `examples` |

メタデータは、構造体、列挙型、バリアント、caster を持つ型、`yyjson::field` で指定するフィールド、または `yyjson::alt` の選択肢に指定します。メタデータは自動生成されたキーワードより前に出力されます。フィールドのメタデータはそのフィールドに残り、型の定義が `$defs` にある場合は `$ref` と並びます。

[`yyjson::transparent`](api-annotations.md#yyjsontransparent) を指定した構造体では、唯一のフィールドのスキーマをエクスポートします。構造体とフィールドに同じアノテーションを指定した場合は、構造体に指定したアノテーションの値が優先されます。

各例を JSON テキストとして `yyjson::examples` に渡します。エクスポート時に、ライブラリはフィールドの制約を適用して各例を読み込みます。読み込みに失敗すると、`json_schema` は `std::invalid_argument` を送出します。読み込み用スキーマは入力した例をそのまま保持し、書き出し用スキーマは変換後の C++ の値をシリアライズします。

```cpp
struct Price
{
    double amount = 0;
    std::string currency = "USD";
    int legacy_code = 0;
};

template <>
inline constexpr auto yyjson::annotations<Price> = yyjson::annotate(
    yyjson::schema_name("Price"), yyjson::title("Price"), yyjson::examples(R"({"amount":2,"currency":"EUR","legacy_code":0})"),
    yyjson::field("amount", yyjson::minimum(0), yyjson::description("The amount in the currency")),
    yyjson::field("currency", yyjson::min_length(3), yyjson::max_length(3), yyjson::examples(R"("USD")", R"("EUR")")),
    yyjson::field("legacy_code", yyjson::deprecated, yyjson::read_only));

auto out = yyjson::json_schema<Price>(yyjson::write_direction);
(*out["$defs"].as_object())["Price"].write();
// -> {"title":"Price","examples":[{"amount":2.0,"currency":"EUR","legacy_code":0}],"type":"object",
//     "properties":{"amount":{"description":"The amount in the currency","type":"number","minimum":0,
//     "maximum":1.7976931348623157e308,"default":0.0},"currency":{"examples":["USD","EUR"],"type":"string",
//     "minLength":3,"maxLength":3,"default":"USD"},"legacy_code":{"deprecated":true,"readOnly":true,
//     "type":"integer","minimum":-2147483648,"maximum":2147483647,"default":0}},
//     "required":["amount","currency","legacy_code"]}
```

読み込み用スキーマでは例が `{"amount":2,...}` となります。書き出し用スキーマでは、`write` が `double` を書き出すときの表記に従って、例の数値が `2.0` になります。

次の位置にメタデータを指定すると、コンパイルエラーになります。

*   `yyjson::extra_keys`、`yyjson::pattern_properties`、`yyjson::extra_items` のフィールド
*   `yyjson::items` や `yyjson::not_` 内のサブスキーマなど、任意のサブスキーマ

## スキーマの明示的な宣言 { #declared-schemas }

JSON 値を直接読み込む caster を持つ型など、ライブラリがスキーマを自動生成できない型があります。その場合は、次の設定でスキーマを明示的に指定します。

*   `yyjson::schema(R"({...})")` は自動生成されたスキーマを置き換えます。`yyjson::schema({.read = "...", .write = "..."})` では、読み込み用と書き出し用にそれぞれテキストを指定します。テキストを指定しなかった方向では、自動生成されたスキーマをそのまま使います。
*   `yyjson::schema_extend(R"({...})")` は自動生成されたスキーマにキーワードを追加します。同名のキーワードを指定すると、自動生成されたキーワードが置き換わります。追加したキーワードは末尾に並びます。フィールドでは、自動生成された `default` が残りますが、テキストに `default` を指定するとその値に置き換わります。

いずれかの設定を型またはフィールドに指定します。`yyjson::alt` の選択肢には、`constexpr` の設定へのポインタを渡します。型、フィールド、選択肢のそれぞれに指定できるのは、2 つの設定のうち 1 つだけです。`yyjson::schema` のテキストには JSON オブジェクトまたはブール値を指定する必要があります。`true` ならキーワードは出力されず、`false` なら `"not": {}` が出力されます。`yyjson::schema_extend` のテキストには JSON オブジェクトを指定する必要があります。

```cpp
struct Rgb
{
    unsigned char r = 0, g = 0, b = 0;
};

template <>
struct yyjson::caster<Rgb>
{
    static std::string to_json(const Rgb& c)
    {
        char text[8];
        std::snprintf(text, sizeof(text), "#%02x%02x%02x", c.r, c.g, c.b);
        return text;
    }
    static Rgb from_json(const std::string& s)
    {
        unsigned r = 0, g = 0, b = 0;
        if (s.size() != 7 || std::sscanf(s.c_str(), "#%2x%2x%2x", &r, &g, &b) != 3) throw std::invalid_argument("not #rrggbb");
        return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b)};
    }
};

template <>
inline constexpr auto yyjson::annotations<Rgb> = yyjson::annotate(
    yyjson::schema_name("Rgb"), yyjson::schema(R"({"type":"string","pattern":"^#[0-9a-f]{6}$"})"));

struct Theme
{
    Rgb background;
    int width = 80;
};

template <>
inline constexpr auto yyjson::annotations<Theme> = yyjson::annotate(
    yyjson::field("background", yyjson::description("The color behind the text")),
    yyjson::field("width", yyjson::schema_extend(R"({"$comment":"columns","maximum":200})")));

yyjson::json_schema<Theme>().write();
// -> {"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"Theme":{"type":"object",
//     "properties":{"background":{"description":"The color behind the text","$ref":"#/$defs/Rgb","default":"#000000"},
//     "width":{"type":"integer","minimum":-2147483648,"default":80,"$comment":"columns","maximum":200}},
//     "required":["background","width"]},"Rgb":{"type":"string","pattern":"^#[0-9a-f]{6}$"}},"$ref":"#/$defs/Theme"}
```

*   ライブラリは、宣言したテキストのキーワードが型と一致するかどうかを検証しません。ライブラリが読み込み時に拒否する値を、宣言したスキーマが受け付ける場合は、保証の[例外](schema-output.md#exceptions)となります。
*   ライブラリはテキストをそのままコピーします。テキスト内の `$ref` は変更しません。各 `$ref` は、スキーマが配置される場所に合わせて記述してください。
*   テキストが JSON でない場合、`json_schema` は `std::invalid_argument` を送出します。`yyjson::schema` のテキストが JSON オブジェクトでもブール値でもない場合も、同じ例外を送出します。`yyjson::schema_extend` のテキストが JSON オブジェクトでない場合も同様です。

## バリアント { #variants }

| C++ の型 | キーワード |
| --- | --- |
| `std::variant`、`yyjson::any_of_variant` | `anyOf`。各選択肢が JSON の型だけを指定する場合、スキーマはそれらを `["integer","string"]` のように 1 つの `type` にまとめます。 |
| `yyjson::one_of_variant` | 読み込み用と書き出し用のどちらのスキーマでも `oneOf` を使います。各選択肢が JSON の型だけを指定する場合も、`oneOf` を保持します。選択肢が 1 つのバリアントでは、その選択肢のスキーマだけを出力します。スキーマが 1 つだけの `oneOf` と受け付ける値が同じだからです。 |
| [内部タグ](rules-tags.md#internal-tag) | `oneOf`。各選択肢は `$ref` で表し、`properties` にタグの `const` を、`required` にタグのキーを指定します。 |
| [隣接タグ](rules-tags.md#adjacent-tag) | 値はいずれの選択肢に一致してもかまいません。タグのキーには名前を列挙した `enum` を指定します。`if` と `then` で各名前を対応する選択肢に結び付けます。タグが `std::monostate` を指す場合、読み込み用と書き出し用のどちらのスキーマでも、値は `null` に限られます。名前のない `std::monostate` がある場合、値が null 以外ならタグが必要です。独立したタグフィールドには、独自の `required` 規則を指定できます。 |

ジェネレータは、`internal_tag` を指定したフィールドのスキーマから元の型を再生成できません。タグの制約は参照先の構造体の外側にあり、各 `$ref` と並んでいます。2 つ目の選択肢で `expected alternatives of distinct JSON types` と表示され、生成が停止します。ジェネレータが読み込めるスキーマにするには、各構造体で文字列のタグを必須にしてください。

## caster { #casters }

[ユーザ定義の caster](rules-casters.md#user-defined-casters) を持つ型のスキーマは、caster が変換する C++ の型から決まります。

*   caster の `from_json` が C++ の型を受け取る場合は、その型のスキーマになります。例えば、`from_json(const std::string&)` なら `{"type":"string"}` です。
*   [translator](rules-casters.md#translator) の場合、読み込み用スキーマには `from_json` の引数の型を、書き出し用スキーマには `to_json` の戻り値の型を使います。
*   caster の `from_json` が `yyjson::json_view` などの JSON 値を受け取る場合、読み込み用スキーマは `{}` になります。[`yyjson::schema`](#declared-schemas) でスキーマを宣言してください。
*   `from_json` に 2 つの形式がある caster では、フィールドに読み込むときは既存の値を更新する形式を使います。それ以外の位置では値を返す形式を使います。そのため、フィールドには `Name-field` という定義名が付くことがあります。
*   [caster を持つ型のフィールドに指定した制約](rules-constraints.md#values-that-a-caster-reads)は、caster が読み込む JSON を検証します。スキーマではこれらの制約をキーワードで表します。

## `yyjson::matches<T>`

コンビネータ内の [`yyjson::matches<T>`](rules-conditions.md#values-of-the-dom-that-read-as-a-type) は、`T` のスキーマになります。名前付きの型では、その定義を指す `$ref` になります。例えば、`yyjson::value` フィールドに `yyjson::not_(yyjson::matches<Circle>)` を指定すると、`{"not":{"$ref":"#/$defs/Circle"},"default":null}` になります。

`yyjson::all_of`、`yyjson::any_of`、`yyjson::one_of`、`yyjson::prefix_items` のサブスキーマ内で、スキーマ生成時に `T` を特定できるのは次の 2 つの場合だけです。1 つは、`T` が `bool`、`double`、`std::string`、DOM 型など、JSON の値の種類を表す型である場合です。もう 1 つは、同じ型の別の設定で、こうしたサブスキーマの外に `yyjson::matches<T>` がある場合です。それ以外の場合、`json_schema` はコンパイルエラーになります。
