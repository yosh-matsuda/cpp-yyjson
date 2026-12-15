# JSON Schema のキーワード { #json-schema-keywords }

以下の表に、[JSON Schema 2020-12](https://json-schema.org/draft/2020-12) で値をチェックするキーワードと、同じ JSON を読み込むための cpp-yyjson の設定や型を示します。C++ ライブラリは実行時にスキーマを読み込みません。[オプションの CLI](schema-input.md#generating-types-from-json-schema) で対応するスキーマから C++ の型を生成するか、表を参考に自分で制約を宣言します。C++ の型からスキーマを書き出すには、[`yyjson::json_schema<T>`](json-schema.md) を使います。

## 数値と文字列 { #numbers-and-strings }

| キーワード | cpp-yyjson | 相違点 |
| --- | --- | --- |
| `minimum`、`maximum` | `yyjson::minimum(m)`、`yyjson::maximum(m)` | 整数型は変換後の値をチェックします。実数型は JSON の数値をチェックします。 |
| `exclusiveMinimum`、`exclusiveMaximum` | `yyjson::exclusive_minimum(m)`、`yyjson::exclusive_maximum(m)` | JSON Schema 2020-12 に従い、境界値を数値で指定します。 |
| `multipleOf` | `yyjson::multiple_of(m)` | 数値の最短の 10 進表現で厳密に判定します。 |
| `minLength`、`maxLength` | `yyjson::min_length(n)`、`yyjson::max_length(n)` | なし |
| `pattern` | `yyjson::pattern("regex")`。`allOf` に複数の `pattern` がある場合は複数回指定します。 | 正規表現の構文は、[パターンマッチャ](rules-formats.md#pattern-matcher)が使うエンジンによって決まります。 |
| `format` | `yyjson::format("name")`。書式をチェックする場合は `yyjson::format_assertion("name")` | `yyjson::format_assertion` は[書式の一覧表](rules-formats.md#formats)にある書式をチェックします。`regex` はパターンマッチャで、その他の書式は `yyjson::format_checker<>` でチェックします。 |
| `const`、`enum` | `yyjson::const_(v)`、`yyjson::enum_(v...)`、または[列挙型](rules-enums.md#enumerations) | JSON 値として比較します。オブジェクトと配列は `yyjson::json_text` として指定します。 |

## 配列 { #arrays }

| キーワード | cpp-yyjson | 相違点 |
| --- | --- | --- |
| `items` | `yyjson::items(settings...)` | `items: false` には、タプル、`std::array`、`yyjson::max_items`、または [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) を指定した構造体の `yyjson::items(false)` が対応します。 |
| `prefixItems` | `yyjson::prefix_items(...)`、タプル、または `yyjson::as_array` を指定した構造体のフィールド | タプルに読み込めるのは、タプルと要素数が完全に一致する配列だけです。 |
| `contains`、`minContains`、`maxContains` | `yyjson::contains(settings...)`、`yyjson::min_contains(n)`、`yyjson::max_contains(n)` | `$ref` を伴う `contains` には、DOM の値に対する `yyjson::matches<T>` が対応します。 |
| `minItems`、`maxItems` | `yyjson::min_items(n)`、`yyjson::max_items(n)` | なし |
| `uniqueItems` | `yyjson::unique_items` または集合 | `yyjson::unique_items` は JSON 値を比較します。集合は等しい要素のうち 1 つを保持し、`yyjson::reject_duplicates` は重複した要素を拒否します。[`yyjson::one_of_variant`](rules-variants.md#exactly-one-alternative) の選択肢は、重複する要素を含む配列には一致しません。 |

## オブジェクト { #objects }

| キーワード | cpp-yyjson | 相違点 |
| --- | --- | --- |
| `properties` | 構造体のフィールド、または構造体、その条件、[構造体が現れる位置](rules-conditions.md#keywords-of-an-object-at-a-field)のいずれかに指定した `yyjson::property("key", settings...)` | キーはメンバ名か、[`yyjson::rename`](rules-fields.md#json-keys) で指定した名前です。マップにはまだ `yyjson::property` を指定できません。 |
| `required` | `yyjson::required("key", ...)`、フィールドに指定する `yyjson::required`、またはすべてのフィールドを対象とする `yyjson::reject_missing_keys` | 指定がなければ、キーが欠落したフィールドは `T()` での値を保持します。マップにはまだ `yyjson::required("key", ...)` を指定できません。 |
| `additionalProperties: false` | 構造体、その条件、構造体が現れる位置のいずれかに指定する `yyjson::additional_properties(false)`、または読み込みポリシー `yyjson::reject_unknown_keys` | 指定がなければ、構造体はどのフィールドにも対応しないキーを無視します。 |
| スキーマを指定した `additionalProperties` | マップや構造体に指定する `yyjson::additional_properties(settings...)`、またはこの設定を指定した [`yyjson::extra_keys`](validation.md#keys-that-no-field-names) のフィールド | `yyjson::extra_keys` がなければ、構造体はどのフィールドにも対応しないキーを無視します。 |
| `patternProperties` | [`yyjson::pattern_properties("regex")`](validation.md#keys-that-a-pattern-matches) のフィールドに `yyjson::additional_properties(settings...)` と `yyjson::property_names(settings...)` を指定します。 | パターンの照合には[パターンマッチャ](rules-formats.md#pattern-matcher)を使います。書き出し時には、マップのキーがそのパターンに一致するかどうかをチェックしません。 |
| `propertyNames` | 構造体、その条件、構造体が現れる位置、マップのいずれかに指定する `yyjson::property_names(settings...)` | なし |
| `minProperties`、`maxProperties` | 構造体、その条件、構造体が現れる位置、マップのいずれかに指定する `yyjson::min_properties(n)`、`yyjson::max_properties(n)` | なし |
| `dependentRequired` | 構造体、その条件、構造体が現れる位置のいずれかに指定する `yyjson::dependent_required("key", {"keys"...})` | なし |

## スキーマの組み合わせ { #combining-schemas }

| キーワード | cpp-yyjson | 相違点 |
| --- | --- | --- |
| `allOf` | 1 つのフィールドに指定した制約（すべて適用）、または `yyjson::all_of(...)` | なし |
| `anyOf` | `yyjson::any_of(...)`、または選択肢の型が異なる場合は `std::variant` か [`yyjson::any_of_variant`](api-utilities.md#yyjsonany_of_variant-yyjsonalt) | `std::variant` は値を受け入れる最初の選択肢に読み込みます。 |
| `oneOf` | `yyjson::one_of(...)`、選択肢の型が異なる場合の [`yyjson::one_of_variant`](api-utilities.md#yyjsonone_of_variant)、または[タグ付きバリアント](rules-tags.md#tagged-variants) | タグ付きバリアントでは、タグで選択肢を指定します。タグのない `std::variant` は、値を受け入れる選択肢が 1 つだけかどうかをチェックしません。 |
| `not` | `yyjson::not_(...)` | なし |
| `if`、`then`、`else` | `yyjson::if_then_else(...)` | なし |
| `$ref`、`$defs` | C++ の型、または DOM の値に対する `yyjson::matches<T>` | 制約があり、オブジェクトではない定義には、[`yyjson::transparent`](rules-fields.md#a-struct-as-the-value-of-its-field) を指定した構造体が対応します。 |
