# スキーマの出力と保証範囲 { #schema-output-and-guarantees }

このページでは、エクスポートしたスキーマの読み方と保証範囲を説明します。スキーマから C++ ヘッダを生成する手順は、「[CLI をビルドする](schema-codegen.md#build-the-cli)」を参照してください。

## スキーマの生成 { #generating-a-schema }

`cpp_yyjson_schema.hpp` をインクルードし、`yyjson::json_schema<T>()` を呼び出します。

```cpp
#include <cpp_yyjson_schema.hpp>
#include <iostream>

namespace shop
{
    enum class Status
    {
        active,
        retired
    };

    struct Item
    {
        std::string name;
        double price = 0;
        std::vector<std::string> tags;
        std::optional<std::string> note;
        Status status = Status::active;
    };
}

template <>
inline constexpr auto yyjson::annotations<shop::Item> =
    yyjson::annotate(yyjson::schema_name("Item"), yyjson::description("An item in the catalog"),
                     yyjson::field("name", yyjson::required, yyjson::min_length(1)),
                     yyjson::field("price", yyjson::minimum(0)),
                     yyjson::field("tags", yyjson::items(yyjson::max_length(16)), yyjson::unique_items));
template <>
inline constexpr auto yyjson::annotations<shop::Status> = yyjson::annotate(yyjson::schema_name("Status"));

int main()
{
    std::cout << yyjson::json_schema<shop::Item>().write(yyjson::WriteFlag::PrettyTwoSpaces) << std::endl;
}
```

出力は次のとおりです。

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$defs": {
    "Item": {
      "description": "An item in the catalog",
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "minLength": 1
        },
        "price": {
          "type": "number",
          "minimum": 0,
          "maximum": 1.7976931348623157e308,
          "default": 0.0
        },
        "tags": {
          "type": "array",
          "items": {
            "type": "string",
            "maxLength": 16
          },
          "uniqueItems": true,
          "default": []
        },
        "note": {
          "type": "string"
        },
        "status": {
          "$ref": "#/$defs/Status",
          "default": "active"
        }
      },
      "required": [
        "name",
        "price",
        "tags",
        "status"
      ]
    },
    "Status": {
      "type": "string",
      "enum": [
        "active",
        "retired"
      ]
    }
  },
  "$ref": "#/$defs/Item"
}
```

ルートの `$ref` をたどって、`$defs` 内の `Item` を確認します。`status` フィールドは 2 つ目の定義 `Status` を指します。`Item` の 3 つのフィールドを比較します。

*   `price` の `minimum` はアノテーションから、`maximum` は `double` から決まります。初期化子により `"default":0.0` が設定されますが、`price` を**省略できるようにはなりません**。[必須キーとデフォルト値](#required-keys-and-defaults)を参照してください。
*   `tags` は[制約](rules-constraints.md#constraints)と[スキーマのキーワード](rules-keywords.md#json-schema-keywords)の対応を示しています。`maxLength` は各要素に、`uniqueItems` は配列に適用されます。
*   `note` の型は `std::optional<std::string>` です。スキーマではこのキーを省略できますが、指定する場合は値が文字列でなければなりません。

`json_schema<T>(yyjson::write_direction)` は書き出し用スキーマをエクスポートします。`shop::Item` では読み込み用スキーマと一致します。

1 つの定義のテキストを取得するには、`$defs` からその定義を読み出します。

```cpp
auto schema = yyjson::json_schema<shop::Item>();
auto item = (*schema["$defs"].as_object())["Item"].write();
```

## 読み込み用と書き出し用のスキーマ { #read-and-write-schemas }

読み込み用スキーマは、`T` に変換する前の JSON を記述します。書き出し用スキーマは、`T` から変換した後の JSON を記述します。読み込みと書き出しで同じフィールドを使っていても、[1 つの型に 2 つのスキーマが対応する場合があります](schema-overview.md#read-or-write)。

`json_schema<T>` では、タグで変換の方向、読み込みポリシー、方言を選びます。

| タグ | 効果 |
| --- | --- |
| なし | `read<T>(json)` に対応する読み込み用スキーマを生成します。 |
| [`yyjson::reject_unknown_keys`](rules-policies.md#read-policies) | 各構造体に `"additionalProperties": false` を追加します。 |
| `yyjson::strict`、`yyjson::reject_missing_keys`、`yyjson::reject_null_as_missing`、`yyjson::reject_duplicates` | 変化はありません。読み込み用スキーマでは、該当するキーはすでに必須で、該当するフィールドの `null` は拒否されます。JSON Schema にはキーの重複を扱うキーワードがありません。 |
| `yyjson::write_direction` | `write(t)` に対応する書き出し用スキーマを生成します。 |
| [`yyjson::emit_defaults`](rules-fields.md#default-values-and-required-keys) | `yyjson::write_direction` と併用する場合に限り指定できます。この指定により、値がデフォルト値と等しくてもキーを書き出す場合、そのキーはスキーマでも必須になります。空の optional や番兵値は引き続き省略できます。 |
| `yyjson::json_schema_2020_12`、`yyjson::openapi_3_1` | 方言を指定します。[書式](schema-options.md#formats)を参照してください。 |
| [`yyjson::schema_options`](schema-options.md#options) | `$id` と各 `$ref` のプレフィックスを指定します。 |

`yyjson::write_direction`、`yyjson::emit_defaults`、`yyjson::schema_options`、方言は、それぞれ 1 回まで指定できます。`yyjson::write_direction` と一緒に読み込みポリシーを指定した場合や、このタグを付けずに `yyjson::emit_defaults` を指定した場合は、コンパイルエラーになります。

```cpp
struct Account
{
    std::string id;
    int level = 1;
    std::optional<std::string> email;
};

template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("level", yyjson::default_));

yyjson::json_schema<Account>();
// "Account": {"type":"object","properties":{"id":{"type":"string","default":""},
//   "level":{"type":"integer","minimum":-2147483648,"maximum":2147483647,"default":1},
//   "email":{"type":"string"}},"required":["id"]}
yyjson::json_schema<Account>(yyjson::reject_unknown_keys);
// the same, with "additionalProperties":false
yyjson::json_schema<Account>(yyjson::write_direction);
// the same as the read schema
yyjson::json_schema<Account>(yyjson::write_direction, yyjson::emit_defaults);
// the same as the read schema, with "required":["id","level"]
```

読み込みと書き出しの変換が対称でない場合も、スキーマに違いが生じます。[translator](rules-casters.md#translator) は読み込みと書き出しで異なる型を使います。読み込み用スキーマは `from_json` が受け取る型を示します。書き出し用スキーマは `to_json` が返す型を示します。

[読み込み専用の配列シンク](conversions.md#read-only-array-sinks)には、配列を記述する読み込み用スキーマが生成されます。各要素には `array_sink<T>::value_type` のスキーマを使います。このシンクに書き出し用スキーマはありません。

## スキーマの保証範囲 { #what-the-schema-guarantees }

[後述の例外](#exceptions)を除き、スキーマは次の 2 点を保証します。

*   **入力：** 読み込み用スキーマを満たす JSON は、`yyjson::read<T>` が受け付けます。`json_schema<T>` と `read<T>` には同じ読み込みポリシーを渡してください。
*   **出力：** `t` が [`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) の検証に合格すれば、`yyjson::write(t)` が生成する JSON は書き出し用スキーマを満たします。`emit_defaults` の設定はスキーマの生成時、検証時、書き出し時でそろえてください。

通常の `write` は制約を検証しません。そのため、書き出し用スキーマを満たさない値を書き出すことがあります。1 回の呼び出しで値の検証と書き出しを行うには、`yyjson::write(t, yyjson::with_validation)` を使ってください。

逆が成り立つとは限りません。例えば、デフォルトの読み込み設定では、読み込み用スキーマが拒否する次の入力を受け付けることがあります。

*   オブジェクトのメンバや配列末尾の要素がなく、対応するフィールドにデフォルト値を宣言していない場合です。アノテーションでも適用中のポリシーでもフィールドを必須にしていなければ、読み込み時には `T()` での値が保持されます。`as_array` を指定した構造体では、その場合でもスキーマの `minItems` によって[その位置](rules-fields.md#a-struct-as-a-json-array)の要素が必須になることがあります。
*   通常の `std::optional` フィールドにある `null` です。`yyjson::reject_null_as_missing` などのポリシーで禁止しない限り、読み込み時には[キーの欠落](validation.md#null-in-a-stdoptional)として扱われます。
*   `std::set` に読み込む要素の重複です。読み込み用スキーマには `uniqueItems` があります。
*   キーと値のペアをタプルまたは `std::array` に読み込むときに、ペアによって値の型が異なる場合です。読み込み用スキーマでは、各ペアが値に要求する型の条件を、オブジェクトの各値がすべて満たす必要があります。例えば、`std::tuple<std::pair<std::string, int>, std::pair<std::string, std::string>>` には `{"a":1,"b":"x"}` を読み込めますが、読み込み用スキーマはこの入力を拒否します。

### 例外 { #exceptions }

次の場合は、スキーマバリデータが受け付ける値をライブラリが拒否することも、逆にライブラリが受け付ける値をバリデータが拒否することもあります。

#### スキーマ外の検証 { #checks-outside-the-schema }

*   [明示的に宣言したスキーマ](schema-customization.md#declared-schemas)。ライブラリは宣言したテキストと型を照合しません。例えば `int` フィールドに `yyjson::schema_extend(R"({"type":"string"})")` を指定すると、スキーマは `"x"` を受け付けますが、読み込み時には拒否されます。
*   [`yyjson::satisfies<f>`](rules-constraints.md#constraints)。スキーマには対応するキーワードがありません。`yyjson::not_` の中ではサブスキーマが `{}` になるため、`"not": {}` はすべての値を拒否します。読み込み時には `f` が適用され、値を受け付けることがあります。
*   [書式](schema-options.md#formats)。ライブラリが検証するのは `yyjson::format_assertion` だけで、多くのバリデータはどの書式も検証しません。一方、バリデータによっては `yyjson::format` の書式も検証します。その場合、`yyjson::not_(yyjson::format("email"))` に対してバリデータは `"abc"` を受け付けますが、読み込み時にはすべての文字列が拒否されます。
*   `from_json` の引数の型に合う値の一部を拒否する [caster](schema-customization.md#casters)。スキーマはその型を記述します。例えば、`"abc"` に対して例外を送出する `from_json(const std::string&)` からは `{"type":"string"}` が生成されますが、読み込み時には `"abc"` が拒否されます。スキーマに不足する部分は [`yyjson::schema_extend`](schema-customization.md#declared-schemas) で指定してください。
*   `append` が要素を拒否する[読み込み専用の配列シンク](conversions.md#read-only-array-sinks)。入力が配列のスキーマを満たしても、読み込みに失敗することがあります。
*   `pattern`。ライブラリが使う[パターンマッチャ](rules-formats.md#pattern-matcher)はプログラムが指定します。バリデータは独自のエンジンでパターンを照合し、ライブラリと結果が異なることがあります。

#### 精度と丸め { #precision-and-rounding }

読み込みに成功しても、得られた C++ の値が出力時の検証に合格するとは限りません。読み込み時には、JSON の数値を検証してから変換先の型に変換します。丸めによって、`write` が出力する最短の 10 進表記が変わることがあります。

| フィールドと制約 | 受け付ける入力 | 変換後に通常の書き出しを行った結果 |
| --- | --- | --- |
| `float`、`yyjson::maximum(0.099999999)` | `0.099999999` | `0.1`（上限を超える） |
| `double`、`yyjson::multiple_of(3)` | `9007199254740993` | `9007199254740992.0`（3 の倍数ではない） |

[`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) は変換後の値をどちらも拒否します。ライブラリとバリデータが同じキーワードを使っていても、次のような違いが生じることがあります。

*   64 ビット整数ではなく、`double` より精度が高い JSON の数値。読み込み時にはその数値を `double` に変換して比較しますが、バリデータは数値そのものを比較することがあります。例えば、`double` に `yyjson::maximum(9007199254740992)` を指定すると `9007199254740993.0` を受け付けます。また、`double` に `yyjson::maximum(1e20)` を指定すると `100000000000000000001` を受け付けます。
*   `double` で正確に表せない実数の境界値。スキーマには境界値の最短表記が出力されますが、読み込み時には整数トークンを `double` が実際に保持する値と比較します。例えば `yyjson::minimum(1000000000000000100.0)` は `1000000000000000100.0` を書き出しますが、`double` の値は `1000000000000000128` です。そのため、読み込み時には `1000000000000000100` が拒否されます。`yyjson::minimum(1000000000000000100)` なら整数のまま正確に比較します。
*   境界値、`yyjson::const_`、`yyjson::enum_` のいずれかを指定し、絶対値が 2^53 以上の `double` の値を書き出す場合です。[`yyjson::validate`](rules-checks.md#checking-a-value-before-writing) は `double` の値を比較し、`write` はその最短表記を書き出します。この表記が別の整数を表すことがあります。例えば `double` に `yyjson::maximum(72057594037927937)` を指定すると `72057594037927936` を受け付けますが、`write` は `72057594037927940.0` を書き出します。テキストが表す数値を比較するバリデータは、この JSON を拒否します。
*   `yyjson::multiple_of`。読み込み時には、JSON の整数はそのまま、実数は最短の 10 進表記を使って正確に判定します。バリデータによっては 2 進浮動小数点数で除算します。その場合、`yyjson::multiple_of(0.1)` に対して `0.3` を拒否したり、`0.30000000000000004` を受け付けたりすることがあります。また、大きな整数を 2 進浮動小数点数に丸めるバリデータもあります。その場合、`yyjson::multiple_of(3)` に対して `9007199254740993` を拒否することがあります。

#### オブジェクトのメンバ、時間間隔、再帰 { #object-members-durations-and-recursion }

*   キーの重複。メンバを 1 つだけ保持するバリデータは、`maxProperties: 1` でも `{"a":1,"a":2}` を受け付けます。読み込み時にはメンバを 2 つと数え、`yyjson::max_properties(1)` が指定されていればこの入力を拒否します。`yyjson::reject_duplicates` または `yyjson::strict` を指定すると、サイズの制約がなくても読み込み時にキーの重複が拒否されます。
*   カウントが整数の `std::chrono::duration`。JSON Schema は `5.0` を整数として扱いますが、読み込み時には拒否されます。`read<int>` では `5.0` を読み込めます。
*   [再帰型](rules-recursive.md#recursive-types)の深さ。読み込み時には、`CPPYYJSON_RECURSION_DEPTH_LIMIT` より深い JSON が拒否されます。スキーマに深さの制限はありません。

`test/test_schema.cpp` では、[jsoncons](https://github.com/danielaparker/jsoncons) のバリデータで保証内容を確認しています。

## 必須キーとデフォルト値 { #required-keys-and-defaults }

`required` と `default` は別々に考えてください。**キーを省略できるかどうか**は、フィールドで宣言したデフォルト値と変換の方向によって決まります。**`default` に出力される値**は、必須キーでも通常は `T()` を構築したときの値です。

フィールドに `yyjson::default_` または `yyjson::default_from<f>` がある場合と、フィールドが `std::optional` の場合は、[デフォルト値が宣言されている](rules-fields.md#default-values-and-required-keys)とみなします。`double price = 0` のようなメンバ初期化子だけでは、デフォルト値の宣言にはなりません。

*   読み込み用スキーマでは、デフォルト値を宣言していない各フィールドのキーが必須です。
*   書き出し用スキーマでは、常に書き出されるキーが必須です。`yyjson::emit_defaults` を指定すると、デフォルト値を持つ通常のフィールドが必須になりますが、空の `std::optional` や番兵値に等しいフィールドは引き続き省略されます。
*   `std::unique_ptr`、`std::shared_ptr`、`yyjson::nullable<U>`、または `std::monostate` を含む `std::variant` のフィールドは必須です。その型には `"null"` が含まれ、デフォルト値は `null` です。
*   `std::optional<U>` フィールドには `U` のスキーマを使い、省略可能というだけでは `null` は追加されません。キーの省略と明示的な `null` を区別するには、`std::optional<yyjson::nullable<U>>` を使ってください。ルートの `std::optional<U>` は型に `null` を含みます。

読み込み用と書き出し用のどちらのスキーマにも、キーが必須かどうかにかかわらず、各フィールドの `default` が出力されます。通常は `T()` を構築したときのフィールドの値を使いますが、`yyjson::default_from<f>` の場合は `f()` の戻り値を使います。次の場合、スキーマに `default` は出力されません。

*   フィールドが `std::optional` で、`T()` では空の場合です。
*   フィールドに `yyjson::required` が指定されている場合です。
*   `yyjson::min_length(1)` を指定したフィールドの値が空文字列であるなど、値がフィールドの制約に違反する場合です。
*   宣言したデフォルト値が[番兵値](rules-fields.md#default-values-and-required-keys)の場合です。この場合、キーも必須ではありません。
*   無限大などの書き出せない値の場合、または書き出したテキストが `yyjson::strict` と `yyjson::reject_unknown_keys` を指定した読み込みで拒否される場合です。`std::chrono` の時間間隔など、フィールドの型自体が書き出せない場合も該当します。
*   `T` にデフォルトコンストラクタがなく、フィールドにデフォルト値の宣言もない場合です。
*   フィールドの `yyjson::schema(...)` に、このスキーマの変換方向に対応するテキストがある場合です。そのテキストがフィールドのスキーマ全体を置き換え、独自の `default` を指定できます。

`std::variant` フィールドの値は、`T()` で選択される型の読み込み用スキーマを満たす必要があります。検証には、その選択肢の `yyjson::alt` の設定も含まれます。設定に `yyjson::matches` がある場合や、別の選択肢だけがその値を受け付ける場合、フィールドに `default` は出力されません。

[`as_array` を指定した構造体](rules-fields.md#a-struct-as-a-json-array)では、書き出し時に省略できない最後のフィールドまでの要素数が、書き出し用スキーマの最小要素数になります。末尾にある空の optional や、番兵値を取り得る位置は数に含めません。`std::optional` で包んでいない浮動小数点型のフィールドは、デフォルト値が NaN でも数に含めます。NaN は自分自身と等しくないためです。通常のデフォルト値も数に含めます。`yyjson::min_items(n)` を明示的に指定すると、最小要素数を引き上げることができます。
