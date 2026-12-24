# 例外 { #exceptions }

cpp-yyjson の 3 つの例外はすべて `std::runtime_error` から派生しています。[構文エラーと変換の失敗を区別する](validation-and-errors.md#distinguish-syntax-errors-from-type-errors)には、例外を種類ごとに捕捉してください。

| 例外 | 失敗の原因 | 診断情報 |
| --- | --- | --- |
| [`read_error`](#yyjsonread_error) | パースまたはパーサによるメモリ割り当て | `code()`、`what()` |
| [`bad_cast`](#yyjsonbad_cast) | 変換または検証 | `kind()`、`path()`、`position()`、`keyword()`、`message()`、`what()` |
| [`write_error`](#yyjsonwrite_error) | シリアライズまたは出力領域の不足 | `code()`、`what()` |

次の `std::logic_error` 系の例外は、引数や操作が不正であることを示します。

*   `std::invalid_argument`：`yyjson::read` に文字列と整合しない `len` または `ReadInsitu` フラグを渡した場合です（[`yyjson::read`](api-dom-functions.md#yyjsonread)）。`read<T>`、`read_into`、`merge_into` に `ReadInsitu` を渡した場合も該当します。書き出し時または `yyjson::validate` で[タグやキーの競合](api-functions.md#yyjsonvalidate-yyjsonwith_validation)を検出した場合にも送出します。ムーブ後に値を持たない `yyjson::indirect` を書き出した場合や、`yyjson::validate` で検査した場合にも送出します。
*   `std::out_of_range`：読み取り専用オブジェクトの `operator[]` に存在しないキーを渡すと発生します。一方、`find` は `end()` を返します。[caster のビュー](api-casters.md#yyjsonjson_view)で存在しないキーや範囲外のインデックスを添字に指定した場合も例外が発生します。[編集可能な非 const オブジェクト](api-mutable.md#object-operations)では、`operator[]` は存在しないキーを挿入します。DOM の配列ではインデックスの範囲を検査しません。
*   `std::logic_error`：コールバックが入れ子の値を書き出している間に外側の [emitter](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter) に追加した場合や、[スキーマコレクション](api-schema.md#yyjsonschema_collection)で指定の変換方向に登録されていない型を検索した場合です。

ライブラリは次の標準例外も送出します。

*   `std::format_error`：JSON クラスが受け入れない書式指定を `std::vformat` に渡した場合です（「[`std::format` のサポート](api-references.md#stdformat-support)」を参照）。`std::format` では、このような書式指定はコンパイルエラーになります。
*   `std::bad_alloc`：値の変換中など、`yyjson::read_error` と `yyjson::write_error` の対象外の処理でメモリが不足した場合です。

## `yyjson::read_error`

パーサが入力を拒否したか、メモリを割り当てられなかったことを示します。

```cpp
std::uint32_t code() const noexcept;
```

`what()` はエラーの原因と位置を示します。`code()` はエラーコードを `std::uint32_t` で返します。`yyjson::ReadErrorCode::MemoryAllocation` かどうかを調べれば、メッセージを解析せずに、メモリ割り当ての失敗と入力の形式不正を区別できます。メッセージだけで構築した `read_error` は `yyjson::ReadErrorCode::Success` を返します。

```cpp
try
{
    auto doc = yyjson::read("[1,");
}
catch (const yyjson::read_error& e)
{
    std::cout << e.what() << std::endl;
    // Read JSON error: unexpected end of data at line 1, column 4, pos 3
}
```

外部の yyjson が 0.10.0 より古い場合、位置の表示は `at pos 3` だけです。

## `yyjson::write_error`

値や空き容量によっては、次のようにシリアライズが失敗することがあります。

*   デフォルトの[書き出しフラグ](api-options.md#yyjsonwriteflag)で非有限数を書き出す場合です。
*   [`as_array` を指定した構造体](api-annotations.md#yyjsonas_array-yyjsonextra_items)で、空の `std::optional` の後に別の要素がある場合です。
*   [列挙型の形式](api-annotations.md#yyjsonenum_format-yyjsonenumerator)で名前が必須なのに、列挙子に名前がない場合です。`code()` は `yyjson::WriteErrorCode::InvalidValueType` を返します。`validate`、`value(t)`、`object(t)` も同じエラーを報告することがあります。
*   アロケータがメモリを使い切った場合や、[出力バッファ](api-dom.md#writing-into-a-buffer)が小さすぎる場合です。

```cpp
std::uint32_t code() const noexcept;
```

`code()` はエラーコードを `std::uint32_t` で返します。メッセージだけで構築した `write_error` は `yyjson::WriteErrorCode::Success` を返します。

## `yyjson::bad_cast`

`cast`、変換演算子、型を指定した読み込みは、JSON 値を指定の C++ の型に変換できない場合に `bad_cast` を送出します。他にも次の 2 つの操作で送出されることがあります。

*   [`yyjson::validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) が制約違反を検出した場合です。C++ の値の検査には入力中の位置がありません。
*   配列クラスまたはオブジェクトクラスのコンストラクタに、別の種類の JSON 値を渡した場合です。このとき `what()` は `expected an array, got a number` のようなメッセージを返し、補足は付きません。

```cpp
class bad_cast : public std::runtime_error
{
public:
    const char* what() const noexcept override;
    std::string_view path() const noexcept;
    std::optional<text_position> position() const noexcept;
    error_kind kind() const noexcept;
    std::string message() const;
    std::string_view keyword() const noexcept;
};

enum class error_kind : std::uint8_t
{
    type, out_of_range, size, unknown_key, missing_key, duplicate, null, unknown_enum, tag,
    no_alternative, ambiguous_alternative, keyword, recursion_limit, other
};

struct text_position
{
    std::size_t line = 0;
    std::size_t column = 0;
    std::size_t pos = 0;

    bool operator==(const text_position&) const = default;
};
```

*   `message()` は JSON の用語で失敗の内容を説明します。文言はリリースによって変わることがあります。C++ の型、パス、位置、入力から取得したテキストは含まれません。下の表に例を示します。caster が独自のテキストで構築した `bad_cast` では、`message()` は汎用のメッセージを返します。`other` の行に示す `yyjson::validate` の読み戻しの失敗 2 種類でも、同じメッセージを返します。

    名前を変更したフィールドの JSON 名、リテラルで指定した必須キー、必須グループのキー、数値の上限や下限は、宣言から取得できます。入力に同じ表記がある場合でも、メッセージには宣言を使います。実行時に `extra_keys` が取得したキーや `pattern_properties` に一致したキーは入力の一部です。メッセージにはそのキーを引用しません。

    メッセージでは、宣言したキー名を JSON 文字列として引用し、UTF-8 を保持します。構造体の `one_of` と `any_of` では、各サブスキーマがキーを必須とし、他に何も検査しない場合に限り、メッセージにグループを列挙します。構造体自体の `dependent_required` では、メッセージに条件となるキーを示し、違反した規則で必須のキーをすべて列挙します。その一覧には、すでに存在するキーも含まれることがあります。それ以外の位置では、`dependent_required` は汎用のメッセージを返します。

    グループの一覧や依存関係がエスケープ後に 256 バイトを超える場合、メッセージでは名前を省略します。バイト数には引用符、角括弧、区切り文字も含めます。`dependent_required` では、条件となるキーを引用符で囲んだ部分、コンマと空白、角括弧で囲んだ一覧のバイト数を合計します。
*   `what()` は通常、このメッセージで始まります。`out_of_range` の場合は、`the number is greater than the maximum 255, got 3000` のように変換エラーと入力の数値を示します。範囲を外れた側に、より厳しい上限または下限が宣言されていれば、`message()` は代わりにその宣言値を示します。` at ` の後にパスが続き、その後に位置が丸括弧で囲まれて続きます。`; ` の後には開発者向けの補足が続きます。補足には `reading int` や `reading the key "age" of User` のように C++ の型を示します。`what()` は不明な部分をそれぞれ省略します。caster が構築した `bad_cast` は、メッセージの代わりに独自のテキストを保持します。

    ```text
    expected an integer, got a string at /items/1/x (line 1, column 24, pos 23); reading int
    ```

*   `path()` は `/users/3/name` のように、キャストを開始した値を起点として、対象の値を指す JSON Pointer（RFC 6901）を返します。パスと位置は報告されたエラーの箇所を示します。テキスト内のそれより前の箇所で別のエラーが発生することもあります。
*   `read<T>`、`read_into`、`merge_into` がエラーの原因となった値をテキスト内で特定できる場合、`position()` はその位置を示します。`json_view` を使う caster が選んだメンバや要素の内部でのエラーも対象です。`line` と `column` は 1 から始まり、`pos` は 0 からバイト数を数えます。DOM のキャストではテキスト内の位置は得られません。
*   `kind()` はエラーの分類を返します。プログラムは `what()` を解析せずに、分類に応じて処理を選択できます。
*   `keyword()` は `maxLength` など、値が満たしていない JSON Schema のキーワードを返します。`kind()` が `error_kind::keyword` でない場合は空です。

| `kind()` | エラーの内容 | `message()` の例 |
| --- | --- | --- |
| `type` | `int` に対する文字列や `int` に対する整数以外の数値など、C++ の型で読み込めない種類の JSON 値です。 | `expected an integer, got a string`。受け入れる値の種類は C++ の型で決まります。 |
| `out_of_range` | 数値が C++ の型の範囲に収まりません。より厳しい上限や下限が宣言されている場合、`message()` にはその宣言値を使います。 | `the number is greater than the maximum 4294967294` |
| `size` | 配列の要素数が `std::array`、C 配列、`std::tuple`、`std::pair` の要素数と異なるか、固定容量のレンジに収まる要素数を超えています。`yyjson::as_array` を指定した構造体が保持できる要素数の上限は、`yyjson::extra_items` を指定したフィールドにある固定容量のレンジの容量と、他のフィールド数の合計です。オブジェクトのメンバ数が、キーと値のペアを格納する `std::array`、C 配列、`std::tuple` の要素数と異なるか、固定容量のレンジに収まるメンバ数を超えています。 | `expected an array of 2 elements`、固定容量のレンジでは `of at most 2 elements`。オブジェクトでは `expected an object of 2 members` または `of at most 2 members`。 |
| `unknown_key` | `yyjson::reject_unknown_keys` を指定した場合や[閉じた構造体](validation.md#closed-structs)の場合に、オブジェクトに構造体が受け入れないキーがあります。[`decimal_keys` または `key_caster`](api-annotations.md#map-keys) を指定したマップのフィールドが、キーを変換できない場合もあります。`yyjson::as_array` を指定した構造体の場合は、配列にフィールドの数を超える要素があります。 | `the object has a key that is not allowed` または `the array has an element that is not allowed` |
| `missing_key` | オブジェクトに構造体の必須キーがありません。どの読み込みでも [`yyjson::required`](api-annotations.md#yyjsonrequired) を指定したフィールドのキーは必須で、`yyjson::reject_missing_keys` または `yyjson::strict` を指定した場合はデフォルト値のないフィールドのキーも必須です。`yyjson::as_array` を指定した構造体の場合は、必須フィールドに対応する要素が配列にありません。 | `the required key "expression" is missing` または `a required element is missing` |
| `duplicate` | `yyjson::reject_duplicates` または `yyjson::strict` を指定した読み込みで、オブジェクトに同じキーが 2 回出現したか、セットが同じ要素を 2 回読み込みました。[`decimal_keys` または `key_caster`](api-annotations.md#map-keys) を指定したマップのフィールドでは、どの読み込みでも、2 つのキーの変換結果が同じ場合に発生します。[検証](rules-checks.md#duplicate-output-keys)では、出力に同じキーが 2 回現れる場合に発生します。 | `the object has a duplicate key` または `the array has a duplicate element` |
| `null` | `yyjson::reject_null_as_missing` または `yyjson::strict` を指定した場合に、null をキーの欠落として読み込む `std::optional` フィールドの値が null です。`yyjson::as_array` を指定した構造体の `std::optional` フィールドに対応する要素が null の場合は、どの読み込みでも該当します。`yyjson::reject_missing_keys` を指定した `merge_into` が、構造体の必須キーの値として null を受け取った場合も該当します。`int` など null を読み込めない型に null を指定すると、`type` になります。 | `the value must not be null` |
| `unknown_enum` | 文字列がどの列挙子の名前にも一致しません。名前だけを読み込む列挙型に数値を指定すると、`type` になります。 | `the value is not one of the allowed values` |
| `tag` | タグ付きバリアントのタグがないか、文字列でないか、読み込み時に構築できるどの選択肢も指していません。 | `the tag "type" names no alternative`、`the tag "type" is not a string`、`the object has no tag "type"` または `the object has no value for the tag "type"`。`"type"` は型で指定したタグのキーです。 |
| `no_alternative` | `std::variant`、`yyjson::any_of_variant`、`yyjson::one_of_variant` のどの選択肢も値を読み込めません。 | `no alternative accepts the value` |
| `ambiguous_alternative` | `yyjson::one_of_variant` の 2 つ以上の選択肢が値を読み込めます。 | `the value matches more than one alternative` |
| `keyword` | 値が[制約](rules-constraints.md#constraints)を満たしていません。`keyword()` はどの制約かを示します。 | `the string is longer than the maximum length 8` または `the object has "card" but does not have all required keys ["address", "postal"]` |
| `recursion_limit` | 値のネストの深さが[再帰の上限](rules-recursive.md#recursive-types)を超えています。 | `the value is nested too deeply` |
| `other` | caster が独自のテキストで `bad_cast` を構築しました。または、書き出した JSON を読み戻しても復元できない値を `yyjson::validate` が検出しました。復元できないのは、読み戻すとデフォルト値が設定される空の `std::optional` フィールドと、マップフィールドのキーのうち、読み戻すと別のフィールドに入るものや、どのフィールドにも入らないものです。 | `the value is not valid` |

`keyword()` は、[キーワードの表](rules-keywords.md#json-schema-keywords)で制約に対応付けた JSON Schema 2020-12 のキーワード名を返します。JSON Schema のキーワードではない制約が 2 つあり、`yyjson::satisfies` では `satisfies`、`yyjson::matches<T>` では `matches` を返します。値が `yyjson::not_`、`yyjson::any_of`、`yyjson::one_of` などのコンビネータを満たさない場合、`keyword()` は内部の制約ではなくコンビネータの名前を返します。値が `yyjson::if_then_else` を満たさない場合、`keyword()` は条件に応じて `then` または `else` を返します。コンビネータが別のコンビネータを含む場合は、外側の名前を返します。コンビネータや条件の中の `yyjson::required` に対しては `required` を返します。`yyjson::dependent_required` で必須となるキーに対しては `dependentRequired` を返します。

例は「[変換エラー](rules-errors.md#conversion-errors)」を参照してください。
