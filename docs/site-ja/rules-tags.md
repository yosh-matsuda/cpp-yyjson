# タグ付きバリアント { #tagged-variants }

JSON では、オブジェクトの構造で種類を区別する代わりに、`"type": "circle"` のようなメンバで種類を明示することがよくあります。このメンバをタグと呼びます。`std::variant` では、次の 2 か所のどちらかにタグを置いて候補を読み書きできます。

*   `yyjson::internal_tag(key, ids)` は、候補のオブジェクト自体にタグを置きます。バリアント型の設定として `yyjson::annotations<V>` に指定します。
*   `yyjson::adjacent_tag(key, ids)` は、構造体を表す JSON オブジェクト内で、バリアントのフィールドの隣にタグを置きます。そのフィールドの設定として、`yyjson::field` またはメンバの [C++26 のアノテーション](rules-fields.md#c26-annotations)で指定します。

`ids` にはテンプレート引数の順に名前を並べます。`internal_tag` では `std::monostate` を省略します。`adjacent_tag` では `std::monostate` を省略するか、すべての候補に名前を付けます。次に例を示します。

```cpp
struct Circle
{
    double r;
};
struct Rect
{
    int w;
    int h;
};

using Shape = std::variant<Circle, Rect>;
template <>
inline constexpr auto yyjson::annotations<Shape> = yyjson::annotate(yyjson::internal_tag("type", {"circle", "rect"}));

auto shapes = yyjson::read<std::vector<Shape>>(R"([{"type":"circle","r":1.5},{"w":2,"h":3,"type":"rect"}])");
// -> {Circle{1.5}, Rect{2, 3}}
auto json = yyjson::write(shapes);
// -> [{"type":"circle","r":1.5},{"type":"rect","w":2,"h":3}]

using Payload = std::variant<Circle, Rect, int>;

struct Event
{
    int id;
    Payload data;
};
template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::field("data", yyjson::adjacent_tag("kind", {"circle", "rect", "count"})));

auto event = yyjson::read<Event>(R"({"id":1,"data":5,"kind":"count"})");
// -> Event{1, 5}
auto json2 = yyjson::write(Event{2, Rect{1, 2}});
// -> {"id":2,"kind":"rect","data":{"w":1,"h":2}}
```

これらは [serde](https://serde.rs/enum-representations.html) の内部タグ表現と隣接タグ表現に対応します。タグのないバリアントは、[タグなしバリアント](rules-variants.md#untagged-variants) で説明するとおり、候補を順に試します。

どちらのタグにも次の規則が適用されます。

*   タグは、ほかのメンバの前後を問わず、オブジェクト内のどこに置いてもかまいません。
*   タグが文字列でない場合や、どの候補の名前にも一致しない場合は、`yyjson::bad_cast` 例外が発生します。タグがない場合も、`adjacent_tag` で[メンバの省略が認められる場合](#adjacent-tag)を除いて同じ例外が発生します。`std::monostate` を含むバリアントでも同様です。
*   オブジェクト内にタグのキーが複数回現れる場合は、[重複するキー](validation.md#repeated-keys)の規則が適用されます。
*   `std::monostate` として読み込めるのは JSON の `null` だけです。名前のない `std::monostate` の書き出し時にはタグを省略します。
*   名前のある候補はタグから書き出します。`internal_tag` ではオブジェクトの先頭のメンバとして、`adjacent_tag` ではバリアントのフィールドの直前のメンバとしてタグを書き出します。ただし、タグが[構造体のフィールド](#a-field-that-holds-the-tag)であれば、そのフィールドの宣言位置で書き出します。
*   DOM API の `cast`、`value`、`object` でも、`yyjson::read<T>` や `yyjson::write` と同じ方法でタグ付きバリアントを読み書きします。
*   [ほかのアノテーション](rules-fields.md#annotations)と同様に、特殊化には `inline` を指定します。
*   次の場合は `static_assert` でコンパイルエラーになります。
    *   バリアントに `std::monostate` が複数回現れる場合
    *   `ids` で `std::monostate` 以外の候補を省略した場合、名前が多すぎる場合、空の名前や重複する名前がある場合
    *   `internal_tag` で `std::monostate` に名前を付けた場合
    *   キーが空の場合
    *   `yyjson::annotations<V>` に複数の `internal_tag` を指定した場合や、`yyjson::field` を指定した場合
    *   構造体に `internal_tag` を指定した場合

テキストからタグを探すコストについては、[キーの検索](performance.md#key-lookup)を参照してください。

## 内部タグ { #internal-tag }

`internal_tag` では、`std::monostate` 以外の各候補を JSON オブジェクトとして書き出します。対象は構造体、マップ、または caster がオブジェクトを書き出す型です。ほかの種類の値になる候補を書き出すと、`std::invalid_argument` 例外が発生します。`yyjson::validate` や `yyjson::with_validation` を指定した `write` でも、同じ例外が発生します。

候補にはタグを含むオブジェクト全体を読み込みます。

*   候補の構造体では、タグのキーも既知のキーとして扱います。対応するフィールドがなければ、タグの値は構造体に保存しません。[同じキーのフィールドを定義していれば](#a-field-that-holds-the-tag)、ほかのフィールドと同じようにタグの値を読み込みます。
*   マップはタグを要素として保持します。そのため、マップの値の型は、JSON 文字列であるタグを読み込める必要があります。タグを `std::map<std::string, int>` に読み込むと `yyjson::bad_cast` 例外が発生しますが、`std::map<std::string, std::string>` や `std::map<std::string, yyjson::value>` には読み込めます。

## 隣接タグ { #adjacent-tag }

`adjacent_tag` では、タグはバリアント型ではなくフィールドに属します。フィールドを持つ構造体は、コンパイル時リフレクションで変換するものでも、`VISITABLE_STRUCT` で登録したものでもかまいません。同じバリアント型でも、ルート、範囲の要素、別のフィールドなど、ほかの場所ではタグなしとして扱われ、候補を順に試します。別のフィールドでは別のキーでタグを付けることもできます。

同じ構造体内の 2 つのバリアントがタグに同じキーを使う場合は、[タグを保持するフィールド](#a-field-that-holds-the-tag)が必要です。このフィールドがないと、`static_assert` でコンパイルエラーになります。

`{"kind":"circle","data":{"r":1.5}}` では、タグは `kind`、バリアントのフィールドは `data` です。読み込み時には、タグがない場合とペイロードがない場合で処理が異なります。

| タグ | ペイロードあり | ペイロードなし |
| --- | --- | --- |
| あり | タグが指定する候補を読み込みます。 | フィールドを `T()` での値のままにします。その値が別の候補を保持していると、`yyjson::bad_cast` 例外が発生します。 |
| なし | ペイロードが `null` で、かつバリアントに名前のない `std::monostate` が含まれる場合を除き、`yyjson::bad_cast` 例外が発生します。 | フィールドを `T()` での値のままにします。 |

例えば、`none` という名前を付けた `std::monostate` は `{"kind":"none","d":null}` として書き出されます。`d` があれば、その値が `null` でも `kind` が必要です。タグ `none` はそれ以外の値を受け付けません。

## タグを保持するフィールド { #a-field-that-holds-the-tag }

構造体には、タグと同じキーを持つフィールドを定義できます。

*   `internal_tag` の場合は、候補となる構造体のフィールドです。そのキーを持つマップも同様に扱います。
*   `adjacent_tag` の場合は、バリアントを持つ構造体のフィールドです。

バリアントが名前のない `std::monostate` を保持している場合は、書き出し時に隣接タグのフィールドを省略する必要があります。`""` を書き出すフィールドでも、`write` と `yyjson::validate` で `std::invalid_argument` 例外が発生します。例えば、`{"d":null}` を読み込むと空の `kind` が残ることがあり、その場合は書き出し時に拒否されます。空のタグを省略するには、`yyjson::field("kind", yyjson::default_, yyjson::min_length(1))` で番兵値を宣言してください。あるいは、`ids` で `std::monostate` に名前を付け、`kind` にその名前を設定してください。

フィールドには、文字列か、変更後の名前も含めて列挙子名が `ids` と一致する[列挙型](rules-enums.md#enumerations)を使います。ここに `yyjson::enum_format::integer` の列挙型を使うとコンパイルエラーになります。このフィールドはほかのフィールドと同様に読み書きされ、ライブラリがタグを重ねて書き出すことはありません。構造体を書き出すとき、フィールドがバリアントの保持する候補を指定していないと、`std::invalid_argument` 例外が発生します。

```cpp
enum class Kind { circle, rect, count };

struct TypedEvent
{
    Kind kind;
    Payload data;
};
template <>
inline constexpr auto yyjson::annotations<TypedEvent> =
    yyjson::annotate(yyjson::field("data", yyjson::adjacent_tag("kind", {"circle", "rect", "count"})));

auto typed = yyjson::read<TypedEvent>(R"({"kind":"rect","data":{"w":1,"h":2}})");
// -> TypedEvent{Kind::rect, Rect{1, 2}}
```

## タグ付きバリアントの更新（`read_into`、`merge_into`） { #tagged-variants-with-read_into-and-merge_into }

`read_into` は `read<T>` と同じ方法でタグ付きバリアントを読み込みます。`merge_into` はタグに基づいてマージ対象を選びます。

*   JSON にタグがない場合や、タグがバリアントの現在の候補を指定する場合は、その候補に JSON をマージします。`std::monostate` を保持するバリアントにはマージ先がないため、タグのない JSON を渡すと `yyjson::bad_cast` 例外が発生します。
*   タグが別の候補を指定する場合は、その候補として JSON を読み込みます。読み込み時には、空の `std::optional` の場合と同様に、JSON 内のオブジェクトから値が null のメンバをすべて取り除きます。新しい候補に同名のメンバがある場合でも、以前の候補のメンバは引き継ぎません。
*   `internal_tag` では、タグを含むオブジェクトが対象です。`adjacent_tag` では、バリアントに対応するメンバが対象です。値の種類は問いません。タグは同じ階層の別のメンバです。
*   バリアントに対応するメンバがなくタグだけがある場合、`read<T>` と同じく、タグはバリアントが保持している候補を指定する必要があります。
*   JSON の null を渡すと、ほかのフィールドと同じく、フィールドは `T()` での値に戻ります。JSON でタグにも null を指定しない限り、タグはオブジェクトに残ります。このとき、バリアントに対応するメンバがなくタグだけがある場合は、[隣接タグ](#adjacent-tag)で説明したとおり、タグは `T()` でフィールドが保持する候補を指定する必要があります。

タグなしバリアントは、ほかの値と同様に全体を置き換えます。
