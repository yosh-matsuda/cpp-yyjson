# エラーの報告と診断メッセージ { #error-reporting-and-diagnostics }

ライブラリの関数は次のいずれかの例外で失敗を報告します。

| 例外 | 送出元 | 送出する条件 |
| --- | --- | --- |
| `yyjson::read_error` | `yyjson::read`、`read<T>`、`read_into`、`merge_into` | テキストが JSON の規則に違反している場合、またはメモリを割り当てられない場合です。`ReadFlag` で規則を緩和したときは、緩和後の規則で判定します。`what()` は `at line 1, column 7, pos 6` のように位置を示し、`code()` は `yyjson_read_code` を返します。 |
| `yyjson::bad_cast` | `cast<T>`、`read<T>`、`read_into`、`merge_into`、値から `yyjson::array` や `yyjson::object` を構築するコンストラクタ | JSON 値を C++ の型に変換できない場合や、値が[再帰の上限](rules-recursive.md#recursive-types)を超えた場合です。例外はその値の[パスと位置](#conversion-errors)を示します。 |
| `yyjson::write_error` | `write`、`write` メンバ関数、`yyjson::as_array` を指定した構造体からドキュメントへの変換、変更可能な値のコンストラクタ | `WriteFlag::AllowInfAndNan` を指定していない場合の NaN や、値の前に空の `std::optional` がある [`yyjson::as_array`](rules-fields.md#a-struct-as-a-json-array) 指定の構造体など、値を書き出せない場合です。列挙型を名前で書き出す場合、名前のない値も書き出せません。このような列挙型では `yyjson::validate` もこの例外を送出します。バッファが小さすぎる場合やメモリを割り当てられない場合にも送出します。`code()` は `yyjson_write_code` を返します。 |
| `std::invalid_argument` | `yyjson::read` | 指定した長さが `std::string` または `std::string_view` の長さを超えた場合です。`char*` または `const char*` と一緒に指定した長さは、ライブラリでは検査できません。 |
| `std::invalid_argument` | `yyjson::read` | const の文字列に `ReadFlag::ReadInsitu` を指定した場合です。`std::string` では、長さを指定しなかった場合や、指定した長さの後に `YYJSON_PADDING_SIZE` バイト分の領域がない場合です。`char*` のパディングはライブラリでは検査できません。 |
| `std::invalid_argument` | `read<T>`、`read_into`、`merge_into` | `ReadFlag::ReadInsitu` を指定した場合です。これらの関数は const の文字列を読み込みます。 |
| `std::invalid_argument` | `write`、変更可能な値のコンストラクタ、`yyjson::validate` | [タグ付きバリアント](rules-tags.md#tagged-variants)をタグと一緒に書き出せない場合です。内部タグの選択肢が JSON オブジェクトでない場合や、[タグを保持するフィールド](rules-tags.md#a-field-that-holds-the-tag)が別の選択肢を指す場合が該当します。名前のない `std::monostate` に隣接タグのフィールドを付けることはできません。追加のキーやパターンに一致するキーのマップには、フィールドやタグのキーを含められません。ムーブ後の [`yyjson::indirect`](rules-recursive.md#recursive-types) に値がない場合も該当します。 |
| `std::logic_error` | [直接書き出しの `write`](api-build.md#backend-versions) | `emplace_object` または `emplace_array` に渡した関数の実行中に、caster が外側の[emitter](rules-casters.md#writing-members-with-an-emitter)に追記した場合です。 |
| `std::out_of_range` | オブジェクトの `operator[]`（DOM API の変更可能かつ非 const のオブジェクトを除く）、`json_object_view` または `json_array_view` の `operator[]` | 指定したキーやインデックスが存在しない場合です。caster 内で発生した場合、この例外は `std::out_of_range` のまま `read<T>` または `cast<T>` の呼び出し元に伝播します。 |
| `std::format_error` | JSON 値または `yyjson::json_string` に対する `std::vformat` | `{:q}` など、書式指定が空でない場合です。`std::format` では、このような書式指定はコンパイルエラーになります。 |
| `std::bad_alloc` | メモリを割り当てる関数 | メモリを割り当てられない場合です。読み込みでは `read_error`、書き出しでは `write_error` として報告されることもあります。 |

以降の節では、読み込みと変換のエラーについて説明します。

*   [読み込みエラー](#read-errors)：テキストが正しい JSON ではありません。
*   [変換エラー](#conversion-errors)：JSON 値を C++ の型に変換できません。
*   [コンパイルエラー](#compile-errors)：C++ の型そのものが変換に対応していません。

## 読み込みエラー { #read-errors }

`yyjson::read`、`read<T>`、`read_into`、`merge_into` は、テキストが正しい JSON でない場合に `yyjson::read_error` を送出します。`what()` はエラーの原因と位置を示します。`code()` は [`yyjson_read_code`](https://ibireme.github.io/yyjson/doc/doxygen/html/yyjson_8h.html) を返すので、プログラムはメッセージを解析せずに、メモリ割り当ての失敗（`YYJSON_READ_ERROR_MEMORY_ALLOCATION`）とテキストの形式不正を区別できます。

```cpp
try
{
    auto val = yyjson::read(R"({"a":1,})");
}
catch (const yyjson::read_error& e)
{
    e.what();  // "Read JSON error: trailing comma is not allowed at line 1, column 7, pos 6"
    e.code();  // YYJSON_READ_ERROR_JSON_STRUCTURE
}
```

`ReadFlag::AllowTrailingCommas` などの [`ReadFlag`](api-options.md#yyjsonreadflag) を使うと、正しい JSON として受け入れる条件を緩和できます。

## 変換エラー { #conversion-errors }

`yyjson::bad_cast` の `what()` は次の 4 つの部分で構成されます。

1.  `expected an integer, got a string` など、JSON の用語による説明。数値が範囲外の場合、`what()` は `the number is greater than the maximum 255, got 3000` のように変換エラーと入力の数値を示します。
2.  ` at ` の後に続く、キャスト対象の値からエラーが発生した値までのパス。
3.  `read<T>`、`read_into`、`merge_into` がテキストを読み込んだ場合に、丸括弧で囲んで示すテキスト内の位置。
4.  `; ` の後に続く開発者向けの補足。`reading int` や `reading the key "age" of User` のように C++ の型を示します。型名は `std::__cxx11::basic_string<char>` のようにコンパイラの表記に従います。

数値が C++ の型の上限を超え、さらに厳しい上限が宣言されている場合、`message()` は宣言された上限を報告します。下限を下回った場合も同様です。境界値自体を許可しない制約も対象です。`what()` はその型への変換エラーを示します。ライブラリの他の変換エラーでは、`what()` は `message()` で始まります。

`message()` には、C++ の型、パス、位置、入力から取得したテキストは含まれません。宣言したキーや上限、下限は、入力に同じ表記があってもメッセージに含まれることがあります。例えば、名前を変更したフィールドでは、宣言した JSON 名を使います。`extra_keys` が取得したキーや `pattern_properties` に一致したキーは入力に由来します。

構造体自体に `dependent_required` を指定した場合、メッセージには条件となるキーが表示されます。さらに、違反した規則で必須のキーが、すでに存在するものも含めてすべて列挙されます。それ以外の位置に指定した場合、メッセージにこれらのキーの名前は含まれません。例と、依存関係および必須グループの一覧のサイズ制限については、[リファレンス](api-exceptions.md#yyjsonbad_cast)を参照してください。

文言はリリースによって変わることがあります。プログラムの処理やローカライズには `kind()`、`keyword()`、`path()`、`position()` を使います。[ユーザ定義の caster](rules-casters.md#user-defined-casters) が構築した `bad_cast` では、`what()` は独自のテキストを保持し、`message()` は汎用のメッセージを返します。

```cpp
struct Item { int x; };
struct Doc { std::vector<Item> items; };

try
{
    auto doc = yyjson::read<Doc>(R"({"items":[{"x":1},{"x":"a"}]})");
}
catch (const yyjson::bad_cast& e)
{
    e.what();      // "expected an integer, got a string at /items/1/x (line 1, column 24, pos 23); reading int"
    e.message();   // "expected an integer, got a string"
    e.kind();      // yyjson::error_kind::type
    e.path();      // "/items/1/x"
    e.position();  // yyjson::text_position{.line = 1, .column = 24, .pos = 23}
}
```

```cpp
namespace yyjson
{
    struct text_position
    {
        std::size_t line = 0;    // from 1
        std::size_t column = 0;  // from 1, in characters
        std::size_t pos = 0;     // from 0, in bytes
        bool operator==(const text_position&) const = default;
    };

    class bad_cast : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
        const char* what() const noexcept override;
        std::string_view path() const noexcept;
        std::optional<text_position> position() const noexcept;
        error_kind kind() const noexcept;
        std::string message() const;
        std::string_view keyword() const noexcept;
    };
}
```

*   `path()` は `cast`、`read<T>`、`read_into`、`merge_into` の呼び出し対象の値を起点とする [JSON Pointer](https://www.rfc-editor.org/rfc/rfc6901) です。配列の要素はインデックス、オブジェクトのメンバはキーで表します。`~` は `~0`、`/` は `~1` と書きます。起点の値自体を指す場合は空です。オブジェクトに同じキーが複数回出現すると、各メンバのパスは同じになりますが、位置からどのメンバで失敗したかが分かります。
*   `position()` はテキスト内で値が始まる位置を示します。行と列は `yyjson_locate_pos` と同じ方法で数えます。UTF-8 の各シーケンスを 1 文字とし、バイトオーダーマークは除外します。文字列の先頭からのオフセット `pos` はバイト単位です。`cast` でキャストしたドキュメントにはテキストがなく、位置も得られません。`ReadFlag::AllowExtWhitespace` または `ReadFlag::Json5` を指定して読み込むと、空白と値を区別できないため、位置は得られません。値の前にコメントや単一引用符で囲んだ文字列がある場合も、位置は得られません。
*   C 文字列はヌル文字で終わるため、`what()` ではキーの制御文字を `\u0000` から `\u001f` までの形式で表します。バリアントの補足にある各選択肢のパスも同じ形式です。`path()` はキーをそのまま保持します。
*   [ユーザ定義の caster](rules-casters.md#user-defined-casters) が送出する `bad_cast` には、caster に渡した値のパスと、その `from_json` がさらにキャストする値のパスが設定されます。
*   [再帰の上限](rules-recursive.md#recursive-types)を超えたときの `bad_cast` には、パス（あれば値のネストの深さと同じ長さになります）も位置も含まれません。書き出し中に送出される `bad_cast` にも、どちらも含まれません。

## コンパイルエラー { #compile-errors }

ある方向に型を変換できるのは、そのすべてのフィールドと要素を同じ方向に変換できる場合だけです（主な例外は「[変換できない型](conversions.md#types-that-do-not-convert)」を参照）。型を変換できるかどうかを示す次の 3 つのコンセプトを、`static_assert` や独自のテンプレートの制約に使えます。

*   `yyjson::readable<T>`：`yyjson::read<T>` で `T` を読み込めます。
*   `yyjson::writable<T>`：`yyjson::write` で `T` を書き出せます。
*   `yyjson::castable<Json, T>`：`yyjson::cast<T>` で `Json` 型の JSON 値から `T` を読み込めます。

```cpp
struct Event
{
    std::string name;
    std::chrono::seconds duration;
};

static_assert(yyjson::readable<Event>);
static_assert(!yyjson::writable<Event>);  // a duration is not written
```

`yyjson::write`、`yyjson::read<T>`、`yyjson::read_into`、`yyjson::merge_into` に、その方向に変換できない型を指定すると、削除されたオーバーロードが呼び出されます。そのテンプレート引数 `cannot_be_written` または `cannot_be_read` は、名前空間 `yyjson::diagnostic` の次の型を使って、`T` から変換できない最初のフィールドまたは要素までのパスを示します。

| 型 | 意味 |
| --- | --- |
| `field<Struct, name<N>{"member"}, Cause>` | `Cause` が原因で `Struct` のフィールド `member` を変換できません（JSON キーではなく宣言時の名前で示します）。 |
| `element<Container, Cause>` | `Cause` が原因で `Container` の要素、マップの値、バリアントの選択肢、オプショナルまたはポインタが保持する値を変換できません。 |
| `caster_result<T, Cause>` | `Cause` が原因で `T` の caster が返す値を書き出せません。この型が表示されるのは、`yyjson::write` が `T` の caster を呼び出し、戻り値が、コンテナの派生クラスを介して自身を保持する型を含む場合だけです。ユーザ定義の caster が値の一部を変換する場合や、値の一部が文字列に変換でき、かつそのような型を含む場合には表示されません。「[派生コンテナを介して自身を保持する型](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container)」を参照してください。 |
| `not_writable<T>`、`not_readable<T>` | `T` 自体を変換できず、どのフィールドや要素も原因ではありません。 |

例えば、次の `P` を書き出そうとすると、GCC は以下のエラーを表示します。フィールド `items` の各要素にあるフィールド `d` の型が `std::chrono::seconds` であることが分かります。

```cpp
struct Inner
{
    int x;
    std::chrono::seconds d;
};
struct P
{
    int a;
    std::vector<Inner> items;
};

auto json = yyjson::write(P{});
```

```text
error: use of deleted function 'yyjson::json_string yyjson::write(const T&, WriteFlag) [with T = P; cannot_be_written = diagnostic::field<P, diagnostic::name<5>{"items"}, diagnostic::element<std::vector<Inner>, diagnostic::field<Inner, diagnostic::name<1>{"d"}, diagnostic::not_writable<std::chrono::duration<long int> > > > >]'
```

Clang も、削除された候補に関する補足に同じ型を表示します。C++26 モードでは、削除された関数のメッセージをサポートするコンパイラは、`cannot_be_written` が何を示すかも説明します。`yyjson::value(t)` や `yyjson::cast<T>` などの DOM API に変換できない型を指定すると、`requires` 節のエラーになりますが、フィールド名は表示されません。フィールドを特定するには、`yyjson::write` または `yyjson::read<T>` で型を確認します。

[再帰型](rules-recursive.md#recursive-types)のフィールドも、そこからたどれるすべての型にわたって検査します。変換できないフィールドを持つ再帰型では `yyjson::readable` と `yyjson::writable` は偽になり、`yyjson::read<T>` と `yyjson::write` は前述のようにそのフィールド名を表示します。`yyjson::castable<Json, T>` と DOM API は再帰型を 1 階層しか検査しないため、このような型では、ライブラリ内部の変換できないフィールドの箇所でコンパイルエラーが発生します。
