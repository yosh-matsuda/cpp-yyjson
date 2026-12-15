# 標準ライブラリの型 { #standard-library-types }

ライブラリには、[文字列、範囲、マップ、集合](conversions.md#type-conversion-table)に加えて、次の型の caster があります。

*   `std::optional`
*   `std::shared_ptr`
*   `std::unique_ptr`（デフォルトのデリータを使い、配列を指さないもの）
*   C++26 の `std::indirect` と、このライブラリが C++20 向けに提供する `yyjson::indirect`（[構造体自身と同じ型のフィールド](rules-recursive.md#fields-of-the-type-that-holds-them)を参照）
*   `std::variant`
*   `std::tuple` と同様に扱える型
*   `std::vector<bool>`（特殊化あり）

構造体のフィールドを `std::optional` にすると、対応するキーを省略できます。

*   構造体の書き出し時には、値のないフィールドを省略します。それ以外の場所では、空の `std::optional` を null として書き出します。例えば、配列の要素、マップの値、ルートが該当します。
*   キーがない場合、`yyjson::read<T>` と `read_into` はフィールドを `T()` での値のままにします。`merge_into` はフィールドの現在の値を保持します。ほかにキーを省略できるフィールドについては、[デフォルト値と必須キー](rules-fields.md#default-values-and-required-keys)を参照してください。
*   `yyjson::read<T>` と `read_into` は、`U` 自体が null を読み込めない場合、`std::optional<U>` 型のフィールドに対応する値が null なら、キーがないものとして扱います。null を読み込める `U` の例は、`std::shared_ptr`、`std::unique_ptr`、`std::monostate` を候補に含む `std::variant`、`yyjson::value`、入れ子の `std::optional` です。これらの型では、次の例の `explicit_limit` のように、フィールドは null を `U` に変換した値を保持します。そのため、null とキーの欠落を区別できます。規則の詳細は、[`std::optional` での `null` の扱い](validation.md#null-in-a-stdoptional)を参照してください。
*   JSON で null が指定された場合、`merge_into` は `U` の型にかかわらず、フィールドを `T()` での値に戻します。`int` や `std::string` など、ほかのどの型のフィールドでも同様です。

構造体のフィールド以外では、`std::optional<U>` は JSON の null を `std::nullopt` として読み込みます。ルート、配列の要素、マップの値、`cast<std::optional<U>>` での変換が該当します。`std::monostate` を候補に含む `std::variant` など、`U` 自体が null を読み込める場合にもこの規則が適用されます。例外は `U` が `std::shared_ptr` または `std::unique_ptr` の場合だけで、このとき optional は空のポインタを保持します。null 以外の値は、optional も `U` と同じように読み込みます。JSON の null をフィールドの値として保持するには、[`yyjson::nullable<U>`](rules-fields.md#default-values-and-required-keys)、`std::shared_ptr`、`std::unique_ptr`、または `std::monostate` を候補に含む `std::variant` を使います。空の `nullable`、空のポインタ、`std::monostate` は null として書き出され、null を読み込むとそれぞれの値になります。

```cpp
using namespace yyjson;

struct Settings
{
    std::optional<int> timeout;
    std::shared_ptr<int> limit;
    std::optional<std::shared_ptr<int>> explicit_limit;
};

auto settings1 = Settings{};
auto obj1 = object(settings1);
// -> {"limit":null}

auto obj2 = object{{"timeout", nullptr}, {"limit", nullptr}, {"explicit_limit", nullptr}};
auto settings2 = cast<Settings>(obj2);
// -> timeout == std::nullopt
// -> limit == nullptr
// -> explicit_limit.has_value() && *explicit_limit == nullptr

auto ptr_json = value(std::make_shared<int>(3));                          // serialize
// -> 3
auto ptr = cast<std::shared_ptr<int>>(ptr_json);                          // deserialize
// -> std::shared_ptr<int> to 3

using Variant = std::variant<std::monostate, int, std::string>;
auto null_json = value(Variant());                                        // serialize
// -> null
auto null_var = cast<Variant>(null_json);                                 // deserialize
// -> std::monostate()

auto int_json = value(Variant(1));                                        // serialize
// -> 1
auto int_var = cast<Variant>(int_json);                                   // deserialize
// -> 1

auto str_json = value(Variant("a"));                                      // serialize
// -> "a"
auto str_var = cast<Variant>(str_json);                                   // deserialize
// -> "a"
```

`std::variant` の読み込み方法はタグの有無で決まります。[タグなしバリアント](rules-variants.md#untagged-variants)では候補を順に試し、[タグ付きバリアント](rules-tags.md#tagged-variants)では JSON オブジェクトのメンバで候補を指定します。

`std::tuple` は、異なる型の要素を格納できる JSON 配列に変換されます。キーと値を組にした `std::pair` のタプルは、各ペアが 1 つのメンバに対応する JSON オブジェクトに変換されます。読み込み時にはメンバを順に取り出し、そのキーと値をタプルの同じ位置にあるペアに格納します。メンバのキーとタプルのキーは比較しません。このタプルには、要素数が 2 の配列を並べた JSON 配列も読み込めます。

```cpp
using namespace yyjson;

auto tpl_arr = std::tuple{nullptr, true, "2", 3.0, std::tuple{4.0, "5", false}};
auto json_arr = array(tpl_arr);                             // serialize
// -> [null,true,"2",3.0,[4.0,"5",false]]
auto tpl_arr2 = cast<decltype(tpl_arr)>(json_arr);          // deserialize
// -> {nullptr, true, "2", 3.0, {4.0, "5", false}}

auto tpl_obj = std::tuple{std::pair{"number", 1.5}, std::pair{"error", nullptr}, std::pair{"text", "abc"}};
auto json_obj = object(tpl_obj);                            // serialize
// -> {"number":1.5,"error":null,"text":"abc"}
auto tpl_obj2 = cast<decltype(tpl_obj)>(json_obj);          // deserialize
// -> {{"number", 1.5}, {"error", nullptr}, {"text", "abc"}}
```

JSON 配列やオブジェクトの要素数がタプルより多い場合も少ない場合も、`std::array` と同様に `yyjson::bad_cast` 例外が発生します。単独の `std::pair<std::string, int>` には配列を読み込めます。オブジェクトを渡すと、`bad_cast::message()` は `expected an array, got an object` を返します。
