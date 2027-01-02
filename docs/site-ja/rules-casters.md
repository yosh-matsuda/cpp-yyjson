# ユーザ定義の caster { #user-defined-casters }

ユーザ定義の caster を使うと、[組み込みの変換](conversions.md)が対応していない型を変換したり、既存の型の変換方法を変えたりできます。`yyjson::caster<X>` を特殊化し、以下の静的メンバ関数を定義します。完全な例は[初めての caster の作成](caster.md)を参照してください。

通常、caster はその型のほかの変換よりも優先されます。ただし、再帰的なマップは、caster が配列を返しても書き出しの可否の検査に失敗することがあります。[コンテナの派生クラスを介した再帰](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container)を参照してください。同じ型のほかの値に影響を与えずに 1 つのフィールドだけ変換方法を変えるには、[特定のフィールド用の caster](#a-caster-for-one-field) を参照してください。

次の用途には caster がなくても対応できます。

| 目的 | caster を使わない方法 |
| --- | --- |
| 構造体のフィールド名とは異なる JSON キーを指定する、またはフィールドを除外する | [`yyjson::annotations`、C++26 のアノテーション、`VISITABLE_STRUCT` のいずれか](rules-fields.md#annotations) |
| `std::variant` の候補を、候補名を示すメンバで区別する | [`internal_tag` または `adjacent_tag`](rules-tags.md#tagged-variants) |
| JSON の一部をそのまま保持する | [`yyjson::value`](rules-dom.md#json-values-as-fields) 型のフィールド |

caster の形式を優先順に示します。

| 目的 | 形式 | 変換の方向 |
| --- | --- | --- |
| 構造体と文字列のように、別の型と相互に変換する | [translator](#translator)：`X from_json(U)` と `U to_json(const X&)` | 読み込みと書き出し |
| コピーもムーブもできないフィールドに読み込む | [インプレースの translator](#reading-into-an-existing-field)：`void from_json(X&, U)` | 読み込み |
| 値に応じて異なるメンバを書き出す | [emitter](#writing-members-with-an-emitter)：`void to_json(object_emitter&, const X&)` | 書き出し |
| JSON オブジェクトからフィールドを省略する | [`should_omit`](#omitting-a-field-with-no-value)：`bool should_omit(const X&)` | 書き出し |
| この型のフィールドを JSON で省略できるようにする | [`presence_type`](#presence-type)：`using presence_type = std::optional<T>` | 読み込み |
| 実行時にしかキーが分からないオブジェクトなど、値の内容に応じて読み込み方法を決める | [`json_view` を受け取る `from_json`](#reading-a-json-value-in-a-caster) | 読み込み |
| 同じ処理を DOM API で行う | [JSON 値を受け取る `from_json`](#reading-a-json-value-in-a-caster) | 読み込み |

C++ の値を変換する caster や [`yyjson::json_view`](#reading-a-json-value-in-a-caster) を読み込む caster では、一時ドキュメントの作成を省けます。DOM の値を受け取る caster もデータバインディング API で使えますが、この場合はドキュメントを介して値を読み込みます。JSON のどのオブジェクトにも重複するキーがなく、emitter が[規則](#writing-members-with-an-emitter)に従っていれば、どの形式でも 2 つの API で同じ結果が得られます。

すべての形式に共通する規則は次のとおりです。

*   caster には、読み込み用の `from_json` と書き出し用の `to_json` のうち、使う関数だけを定義します。この 2 つの変換は対称でなくてもかまいません。
*   caster は再帰的に適用されます。translator が返す値や emitter に渡す値は、それぞれの caster で変換されます。
*   `to_json` は値の後にパラメータパック `Ts... ts` を受け取ることができます。ドキュメントに渡した文字列をコピーするよう指定すると、このパラメータパックに `yyjson::copy_string` が渡されます（[寿命](api-lifetimes.md#lifetimes)を参照）。このパラメータパックが必要なのは、[JSON 値に書き込む](#writing-into-a-json-value-in-a-caster) `to_json` だけです。translator が返す値は呼び出し時の `copy_string` の指定に従って変換され、emitter は渡された文字列をコピーするので、どちらもパラメータパックを省略できます。

## translator { #translator }

translator は、`X` と cpp-yyjson がすでに対応している別の型 `U` を相互に変換します。`to_json` は書き出す値を返し、`from_json` は読み込んだ値を受け取ります。

```cpp
#include <charconv>
#include <format>
using namespace yyjson;

struct Color
{
    std::uint8_t r, g, b;
};

template <>
struct yyjson::caster<Color>
{
    // "#rrggbb"
    static Color from_json(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#') throw yyjson::bad_cast("Color is not constructible from JSON");
        const auto byte = [&](std::size_t i)
        {
            const auto* first = hex.data() + i;
            auto v = std::uint8_t();
            const auto [end, ec] = std::from_chars(first, first + 2, v, 16);
            if (ec != std::errc() || end != first + 2) throw yyjson::bad_cast("Color is not constructible from JSON");
            return v;
        };
        return {byte(1), byte(3), byte(5)};
    }
    static std::string to_json(const Color& c)
    {
        return std::format("#{:02x}{:02x}{:02x}", c.r, c.g, c.b);
    }
};

auto colors = read<std::vector<Color>>(R"(["#ff8000","#000000"])");
// -> {{255, 128, 0}, {0, 0, 0}}
auto json = write(colors);
// -> ["#ff8000","#000000"]
auto arr = array(colors);  // the DOM API uses the same caster
auto first = cast<Color>(arr[0]);
// -> {255, 128, 0}
```

このとき、`cast<Color>(json)` は `caster<Color>::from_json(cast<std::string_view>(json))` と同じ処理になり、`yyjson::read<Color>` は文字列を引数に直接読み込みます。`to_json` は `yyjson::value` を構築できる値なら何でも返すことができ、`yyjson::value` 自体を返すとそのまま書き出されます。大きなメンバのコピーを避ける方法は、[`to_json` の戻り値](#what-to_json-returns)を参照してください。

`from_json` のパラメータには、`cast` が JSON 値から変換できる任意の型を使えます。

*   JSON の構造に対応する構造体または構造体の範囲。`from_json` がこれを `X` に変換することで、2 つの異なるデータ構造の間で変換できます。
*   独自の translator を持つ型。
*   [`yyjson::value`、`yyjson::object`、`yyjson::array` のいずれか](rules-dom.md#json-values-as-fields)。JSON 値のコピーを受け取り、`X` はそのコピーを保持できます。

パラメータは値渡し、`const&`、`&&` のいずれでも受け取ることができ、非 const 左辺値参照には読み込んだ値が渡されます。`std::string_view` が JSON 文字列を参照できるのは呼び出し中だけです。

ライブラリは関数の型からパラメータの型を特定するため、次の規則が適用されます。

*   関数は各形式につき 1 つです。`from_json(int)` と `from_json(double)` のように同じ形式の関数が 2 つある場合や、関数テンプレートの場合は、パラメータの型を特定できません。
*   `const reader::const_value_ref&` やテンプレートパラメータなどで DOM API の JSON 値を受け取る `from_json` は、translator ではなく [JSON 値を受け取る形式](#reading-a-json-value-in-a-caster)です。caster が両方を持つ場合は、JSON 値を受け取る形式が使われます。パラメータの型が `yyjson::value`、`yyjson::object`、`yyjson::array` の場合は、これらの型がドキュメントを所有するため translator になります。
*   caster の `from_json` をどの形式でも呼び出せない場合や、パラメータの型が `X` の場合はコンパイルエラーになります。

### 値を返すか、参照するかを選ぶ { #what-to_json-returns }

書き出し時にデータをコピーするかどうかは、`to_json` の戻り値の型で決まります。データを所有する型を返すと、値を渡すことになります。データを参照するだけの型を返すと、書き出し処理は元のオブジェクトを直接読み取ります。

| 戻り値 | 書き出し処理の動作 | 適した用途 |
| --- | --- | --- |
| `std::string`、`std::vector<T>`、構造体などの値 | 値を受け取る | `to_json` の中で作成したデータ |
| `const T&` | オブジェクトをコピーし、そのコピーを書き出す | 値を返す場合と同じ |
| `std::string_view` または `const char*` | 文字を直接読み取る | メンバの文字列 |
| `std::span<const T>` | 要素を直接読み取る | メモリ上で連続する配列、またはその一部 |
| `std::views::filter` や `std::views::transform` などのビュー | ビューが返す要素を読み取る | 一部の要素、または変換した要素 |
| `std::cref(x)` | `x` を元の型のまま直接読み取る | 構造体、独自の caster や設定を持つ型、型が決まっていない値 |

例えば、ビューを使うと、別の `std::vector` を作らずに非公開の曲を除外できます。

```cpp
struct Track
{
    std::string title;
    bool hidden = false;
};
struct Album
{
    std::vector<Track> tracks;
};

template <>
struct yyjson::caster<Album>
{
    static auto to_json(const Album& album)
    {
        return album.tracks | std::views::filter([](const Track& t) { return !t.hidden; });
    }
};

auto json = yyjson::write(Album{{{"Intro"}, {"Demo", true}}});
// -> [{"title":"Intro","hidden":false}]
```

任意の型を保持するラッパーでは、`std::cref` を返せます。中の値は、その型の caster と[設定](api-annotations.md)に従って書き出されます。

```cpp
template <typename T>
struct Tracked
{
    T value{};
    int changes = 0;
};

template <typename T>
struct yyjson::caster<Tracked<T>>
{
    static auto to_json(const Tracked<T>& t)
    {
        return std::cref(t.value);
    }
};

auto text = yyjson::write(Tracked<Track>{{"Intro"}});
// -> {"title":"Intro","hidden":false}
auto list = yyjson::write(Tracked<std::vector<int>>{{1, 2}});
// -> [1,2]
```

次の順に選びます。

1.  `to_json` の中で作成した値は、値として返します。
2.  データの一部、または変換した結果を JSON に含める場合は、ビューを返します。
3.  既存のオブジェクトをそのまま JSON に含める場合は、`std::cref` を返します。メンバの文字列には `std::string_view` を使っても同じ結果になります。

参照先のオブジェクトは、書き出し処理が読み取る間、有効なまま変更されないようにしてください。

*   `yyjson::write` は、呼び出しが終わるまで参照先を読み取ります。
*   `yyjson::value(t)` などの[ドキュメント](api-lifetimes.md#strings-that-a-mutable-document-is-built-from)は、使い終わるまで文字列を参照します。文字列をコピーするには `yyjson::copy_string` を渡してください。`t` が一時オブジェクトの場合、caster が返す文字列は自動的にドキュメントへコピーされます。スマートポインタが指す文字列はコピーされないため、`yyjson::copy_string` を渡してください。[JSON 値に書き込む](#writing-into-a-json-value-in-a-caster) caster では、caster の中で `yyjson::copy_string` を指定して文字列をコピーする必要があります。

`std::cref` に C 配列は渡せません。C 配列には `std::span` を返してください。

次の 2 つの誤りがあると、書き出し処理が無効なデータを読み取ります。

*   **`to_json` のローカル変数を参照しないでください。** ローカル変数は関数の終了時に破棄されます。値として返してください。
*   **caster が使い回すバッファを参照しないでください。** 入れ子の値が同じ caster を呼び出すと、外側の値を読み取っている途中でバッファの内容が変わります。値または `const T&` で返すと、コピーが作られます。

コンテナのビューを返すと、コンテナの型自体の caster や設定は使われません。`std::cref` を返すと使われます。`std::reference_wrapper` がこの意味を持つのは、バージョン 2.8 以降で `to_json` の戻り値として使った場合だけです。

## 既存のフィールドへの読み込み { #reading-into-an-existing-field }

`from_json` には、新しいオブジェクトを返す代わりに既存のオブジェクトに値を書き込むインプレース形式があります。

```cpp
static void from_json(X& field, U value);
```

`std::atomic<int>` や他のメンバの代理となるプロキシオブジェクトなど、コピーもムーブもできず、戻り値として返せないフィールドには、この形式を使ってください。

```cpp
template <>
struct yyjson::caster<std::atomic<int>>
{
    static void from_json(std::atomic<int>& field, int value)
    {
        field = value;
    }
    static int to_json(const std::atomic<int>& field)
    {
        return field.load();
    }
};
```

ライブラリがすでに読み込み先のオブジェクトを所有している場合は、インプレース形式を呼び出します。コンパイル時リフレクションで変換する構造体や、`VISITABLE_STRUCT` マクロで登録する構造体のフィールドが該当します。ルートの値やコンテナの要素など、それ以外の値は、`X` がデフォルト構築可能かつムーブ可能なら、インプレース形式に `X()` を渡して読み込みます。そうでなければ、caster には `X` を返す形式が必要です。caster が両方の形式を持つ場合、フィールドにはインプレース形式、それ以外の値には `X` を返す形式を使います。

プロキシオブジェクトのように、インプレース形式が同じ構造体の別のメンバに値を保存することもあります。`from_json` がこのように保存した値は、`yyjson::read<T>` と同じく、`yyjson::read_into` の結果にも残ります。そのために、読み込む前に `T()` の各フィールドを構造体に代入します。

フィールドの読み込みでは、次の順に方法を選びます。

1.  caster に `caster<field_type>::from_json(field, json)` があれば使います。これは、[caster での JSON 値の読み込み](#reading-a-json-value-in-a-caster)で説明する、JSON 値自体を受け取る `from_json` のインプレース形式です。`std::optional` はこの形式を使い、JSON の null をキーの欠落として扱い、JSON オブジェクトをフィールドの値に直接読み込みます。
2.  caster にインプレースの translator `caster<field_type>::from_json(field, cast<U>(json))` があれば使います。
3.  `cast<field_type>` を使います。これは、caster に値を返す `from_json` があればそれを呼び出し、なければ定義済みの変換を使います。

`cast` と `yyjson::read<T>` は構造体を値で返すため、インプレースで読み込むフィールドを持つ構造体もムーブ可能である必要があります。`yyjson::read<T>` では、さらにデフォルト構築可能であることが必要です。フィールドがコピー操作やムーブ操作に対応していない場合は、構造体のコピー操作やムーブ操作を自分で定義します。

```cpp
struct Counter
{
    std::string name;
    std::atomic<int> hits;

    Counter() = default;
    Counter(const Counter& other) : name(other.name), hits(other.hits.load()) {}
    Counter& operator=(const Counter& other)
    {
        name = other.name;
        hits = other.hits.load();
        return *this;
    }
};
VISITABLE_STRUCT(Counter, name, hits);

auto counter = yyjson::read<Counter>(R"({"name":"b","hits":9})");
// -> Counter{.name = "b", .hits = 9}
```

## emitter によるメンバの書き出し { #writing-members-with-an-emitter }

`to_json` は *emitter* を介して、JSON オブジェクトのメンバや JSON 配列の要素を 1 つずつ書き出せます。値に応じてメンバが変わる場合に使います。第 1 パラメータには、JSON オブジェクトを書き出す場合は `yyjson::object_emitter&`、JSON 配列を書き出す場合は `yyjson::array_emitter&` を指定します。

```cpp
struct Shape
{
    std::string kind;
    std::optional<double> radius;
    std::vector<std::string> tags;
};

template <>
struct yyjson::caster<Shape>
{
    static void to_json(yyjson::object_emitter& out, const Shape& s)
    {
        out.emplace("kind", s.kind);
        if (s.radius) out.emplace("r", *s.radius);
        out.emplace_array("tags", [&](yyjson::array_emitter& tags) {
            for (const auto& t : s.tags) tags.emplace_back(t);
        });
    }
};

auto json = yyjson::write(Shape{"circle", 1.5, {"a", "b"}});
// -> {"kind":"circle","r":1.5,"tags":["a","b"]}
```

| `object_emitter` | `array_emitter` |
| --- | --- |
| `emplace(key, value)` | `emplace_back(value)` |
| `emplace_object(key, [](object_emitter&) {...})` | `emplace_back_object([](object_emitter&) {...})` |
| `emplace_array(key, [](array_emitter&) {...})` | `emplace_back_array([](array_emitter&) {...})` |
| `emplace_members(value)` | 配列には名前付きメンバがないため、対応する関数はありません。 |

`yyjson::value` を構築できる値なら何でも渡せるので、その値にも caster が再帰的に適用されます。`emplace_object` や `emplace_array` に渡す関数が、入れ子のオブジェクトや配列に値を書き込みます。

どちらの API でも同じ emitter が使えます。[`yyjson::write`](api-functions.md#yyjsonwrite) では、メンバを文字列に直接書き出します。`yyjson::value` や `yyjson::object` などでドキュメントを構築する場合は、メンバをドキュメントに追加します。どちらの場合も emitter は渡されたキーと文字列をすべてコピーするので、caster でローカル変数の文字列を追加できます。`emplace`、`emplace_object`、`emplace_array`、`emplace_members`、`emplace_back` は最後の引数に `yyjson::copy_string` を受け取れますが、動作は変わりません。

`emplace_members` は、渡した値を 1 つのメンバの値として追加するのではなく、その値を書き出したときに得られる JSON オブジェクトの各メンバを追加します。渡せる値は、[コンパイル時リフレクション](rules-structs.md#reflection)か `VISITABLE_STRUCT` マクロで書き出す構造体、caster が `object_emitter` を介して書き出す型の値、または `std::map` などのキーと値のペアからなる範囲です。構造体のフィールドには、その構造体を通常どおり書き出すときと同じ規則が適用されます。値を持たないフィールドは[省略](#omitting-a-field-with-no-value)し、`yyjson::field` の指定に従って名前の変更、除外、タグ付けを行います。数値、配列、caster が `yyjson::writer::object_ref&` を受け取る型、translator を使う型など、これ以外の型ではコンパイルエラーになります。

```cpp
struct Params
{
    int timeout = 1000;
    std::optional<int> num_gpus;
};

struct Request
{
    Params params;
    std::vector<std::vector<double>> terms;
};

template <>
struct yyjson::caster<Request>
{
    static void to_json(yyjson::object_emitter& out, const Request& r)
    {
        out.emplace_members(r.params);
        out.emplace_array("sparse_objective", [&](yyjson::array_emitter& a) {
            for (const auto& t : r.terms) a.emplace_back(t);
        });
    }
};

auto json = yyjson::write(Request{{.timeout = 500}, {{1.5, 0, 1}, {2.0, 1}}});
// -> {"timeout":500,"sparse_objective":[[1.5,0.0,1.0],[2.0,1.0]]}
```

メンバは追加した時点で書き出されます。

*   emitter は書き出した内容を削除したり、置き換えたり、読み込んだりできません。`emplace_members` で追加したメンバとほかのメンバの間も含め、キーの重複は検査しません。書き出す内容は追加する前に決めます。
*   入れ子のコールバック内では、引数で受け取った emitter（例では `tags`）だけを使って追加してください。外側の emitter（`out`）に追加すると、直接書き出しでも DOM の構築でも `std::logic_error` が発生します。

単一のオブジェクトや配列を書き出す場合は、[`emit_object` と `emit_array`](api-functions.md#emit) を使うと、caster を定義せずに同じ emitter を利用できます。どちらの方法でも、書き出し時に追加した値を変換しますが、その値に対する C++ の制約は検査しません。

emitter が書き出すのは JSON オブジェクトまたは JSON 配列です。値に応じて文字列やオブジェクトなど JSON の種類が変わる場合は、代わりに `std::variant` を返す translator を使ってください。

emitter は書き出し専用です。emitter を持つ caster で型を読み込むには、translator 形式の `from_json` を使うか、`from_json` を定義せずにコンパイル時リフレクションで読み込みます。

## 値を持たないフィールドの省略 { #omitting-a-field-with-no-value }

値を持たない `std::optional` 型のフィールドは、JSON オブジェクトに書き出されません。[リフレクションの例](rules-structs.md#reflection)では、構造体 `X` のフィールド `b` がこれに当たります。

他の型でも、その型の caster で同じ扱いにできます。静的メンバ関数 `should_omit` は、JSON オブジェクトに含めてはならない値に対して `true` を返します。プログラムで定義した型 `maybe<T>` の例を示します。

```cpp
template <typename T>
struct maybe
{
    bool has_value = false;
    T value{};
    explicit operator bool() const { return has_value; }
    const T& operator*() const { return value; }
};

template <typename T>
struct yyjson::caster<maybe<T>>
{
    static bool should_omit(const maybe<T>& m)
    {
        return !m;
    }
    static T to_json(const maybe<T>& m)
    {
        return *m;
    }
};

struct Config
{
    int port = 8080;
    maybe<std::string> host;
};

auto json = yyjson::write(Config());
// -> {"port":8080}
```

これは、コンパイル時リフレクションで変換する構造体にも、`VISITABLE_STRUCT` マクロで登録する構造体にも適用されます。

`std::optional` では、ライブラリが `caster<std::optional<T>>` に `should_omit` を定義しているため、追加の作業は不要です。`std::optional` 型に独自の特殊化を定義すると、ライブラリが提供する特殊化が置き換わります。`std::optional` 型のフィールドの動作を保つには、その特殊化にも `should_omit` とインプレース形式の `from_json(T&, json_view)` を定義してください。

コンパイル時リフレクションですでに書き出せる型なら、caster には `should_omit` があれば十分で、`to_json` は不要です。値の書き出しは引き続きリフレクションが行い、`should_omit` はフィールドを出力に含めるかどうかだけを決めます。

## JSON でのフィールドの省略を許可する { #presence-type }

`std::optional<int>` のフィールドは、[`yyjson::strict`](rules-policies.md#read-policies) を指定しても JSON から省略できます。一方、caster を持つ型のフィールドは、通常は省略できません。ライブラリから見えるのはフィールドの型だけで、caster が内部に何を保持しているかは分からないためです。省略できることは、caster の `presence_type` で伝えます。

```cpp
template <typename T>
struct Setting
{
    T value{};
    bool from_user = false;
};

template <typename T>
struct yyjson::caster<Setting<T>>
{
    using presence_type = T;

    static auto to_json(const Setting<T>& s)
    {
        return std::cref(s.value);
    }
    static void from_json(Setting<T>& s, T value)
    {
        s.value = std::move(value);
        s.from_user = true;
    }
    static bool should_omit(const Setting<T>& s)
    requires requires { yyjson::caster<T>::should_omit(s.value); }
    {
        return yyjson::caster<T>::should_omit(s.value);
    }
};

struct Options
{
    Setting<int> port;
    Setting<std::optional<int>> threads;
};

auto options = yyjson::read<Options>(R"({"port":80})", yyjson::strict);
auto text = yyjson::write(options);
// -> {"port":80}
yyjson::read<Options>(R"({"threads":4})", yyjson::strict);
// throws: the required key "port" is missing (line 1, column 1, pos 0); reading the key "port" of Options
```

`presence_type` には型を指定します。ライブラリは、キーを省略できるかどうかと、`null` をキーの省略と見なすかどうかを、その型のフィールドと同じ規則で判断します。この例では、`threads` は `std::optional<int>` の規則に、`port` は `int` の規則に従います。

変わるのは、構造体がこの型のフィールドを読み込むときの動作だけです。

| `threads` の JSON | 読み込みポリシー | `presence_type` がない場合 | `presence_type = std::optional<int>` の場合 |
| --- | --- | --- | --- |
| キーなし | なし | フィールドは初期値のまま | 同じ |
| キーなし | `yyjson::reject_missing_keys` または `yyjson::strict` | エラー | フィールドは初期値のまま |
| `null` | なし | `from_json` が空の `std::optional` を受け取る | フィールドは初期値のまま。`from_json` は呼ばれない |
| `null` | `yyjson::reject_null_as_missing` または `yyjson::strict` | `from_json` が空の `std::optional` を受け取る | エラー |
| `4` | 任意 | `from_json` が `4` を受け取る | 同じ |

右端の列は、通常の `std::optional<int>` のフィールドと同じ動作です。

*   **値の変換は引き続き caster が行います。** `presence_type` は変換に関与しません。`presence_type` が `std::optional<int>` でも、`from_json` は `std::string_view` など別の型を受け取れます。
*   **キーの省略と見なす `null` では `from_json` を呼びません。** セッターの呼び出しなど、`null` でも `from_json` の処理が必要な場合は、`presence_type` を宣言しないでください。
*   **書き出す JSON は変わりません。** 空の値を省略するには [`should_omit`](#omitting-a-field-with-no-value) を追加します。`should_omit` がなければ空の値は `null` として書き出され、その JSON を `yyjson::strict` で読み込むとエラーになります。`yyjson::validate` はこの問題を報告しません。
*   **配列の要素、マップの値、ルートは、`null` でも常に `from_json` に渡されます。** 省略できるキーがないためです。
*   **[`yyjson::as_array`](api-annotations.md#yyjsonas_array-yyjsonextra_items) を指定した構造体では、要素の `null` は常にエラーです。** これは `std::optional` のフィールドと同じです。`should_omit` がないと、書き出した配列を読み戻せないことがあります。
*   `yyjson::merge_into` は、このフィールドの `null` を、指定した型のフィールドの `null` と同じように扱います。
*   構造体の読み込み用の [JSON Schema](json-schema.md) でも、キーを `required` に含めるかどうかと、`null` を受け入れるかどうかは、同じ規則で決まります。書き出し用のスキーマは、`to_json` が返す可能性のある `null` を引き続き許可します。

`presence_type` には、フィールドの型として使える完全型を指定できます。値を包む型では、通常は中の値の型を指定します。

| `presence_type` | `yyjson::strict` での動作 |
| --- | --- |
| `int` や `std::string` など、デフォルト値のない型 | 宣言しない場合と同じく、キーが必要 |
| `std::optional<int>` | キーを省略できる。`null` はエラー |
| `std::optional<std::optional<int>>` | キーを省略できる。`null` は値として `from_json` に渡される |
| caster に `presence_type` がある別の型、または[透過構造体](rules-fields.md#a-struct-as-the-value-of-its-field) | 中の型の規則に従う |

`presence_type` をたどって同じ型に戻る宣言は、コンパイルエラーになります。`presence_type` によって省略できるフィールドに [`yyjson::required`](api-annotations.md#yyjsonrequired) を指定した場合も同様です。[`with_caster<T, X>`](api-utilities.md#yyjsonwith_caster) のフィールドには `X` の `presence_type` が使われます。`presence_type` はバージョン 2.8 以降で有効です。それより前のバージョンでは無視されます。

## 値を包むテンプレートの caster を書く { #wrapper-templates }

メンバが非公開のクラスが何を保持しているかは、ライブラリからは分かりません。分かるのは、型の名前と caster だけです。値を包むテンプレートでは、次の 2 点に注意してください。

```cpp
template <typename Owner, typename T>
class Field
{
    T value_{};

public:
    const T& get() const { return value_; }
    void set(T value) { value_ = std::move(value); }
};

template <typename Owner, typename T>
struct yyjson::caster<Field<Owner, T>>
{
    static const T& to_json(const Field<Owner, T>& field)
    {
        return field.get();
    }
    static void from_json(Field<Owner, T>& field, T value)
    {
        static_assert(yyjson::readable<T>, "T keeps a view of the JSON");
        field.set(std::move(value));
    }
};

struct User
{
    Field<User*, int> id;
    Field<User*, std::string> name;
};

auto user = yyjson::read<User>(R"({"id":7,"name":"Ann"})");
auto text = yyjson::write(user);
// -> {"id":7,"name":"Ann"}
```

**値がデータを所有しているか検査してください。** `from_json` が終わった後も、`value` は保持されます。`T` が `std::string_view` を含むと、`read<T>` が解放した JSON を参照し続けることがあります。caster は呼び出しの間だけビューを使うこともできるため、包む型の `yyjson::readable` ではこの問題を検出できません。代わりに、`static_assert` でコンパイルエラーにします。`T` が持つ構造体の中のビューも検出できます。

*   検査は `from_json` の本体に書いてください。`requires` 節に書くと、自分自身を保持する型でコンパイルエラーになります。
*   `readable<Field<...>>` は真のままです。エラーは、その型を読み込む箇所で発生します。
*   保持しているドキュメントの文字列を参照する `doc.cast<T>()` も拒否されます。このようなキャストが必要な場合は検査を省き、参照の有効期間を文書に記載してください。

**目印としてだけ使う型は、ポインタで渡してください。** この例の `User` は所有者を示すだけで、`Field` は `User` を保持しません。メンバが非公開のクラスについて、ライブラリは、クラス型のテンプレート引数を保持していると見なします。`Field<User, int>` と書くと、`User` は[再帰型](rules-recursive.md)として扱われます。その結果、読み込めない型で `castable` が真になったり、一部の変換がコンパイルできなくなったりします。`User*` と書けば、この問題を避けられます。

## 特定の型のフィールドをすべて除外する { #skipping-every-field-of-a-type }

キャッシュやコールバックのように JSON に含めない型では、その型の caster に `static constexpr bool skip = true` を宣言します。リフレクションで変換する構造体は、各フィールドに [`yyjson::skip`](api-annotations.md#yyjsonskip) を指定した場合と同じように、この型のフィールドを読み書きしません。

```cpp
struct Cache
{
    std::map<int, double> values;
};

template <>
struct yyjson::caster<Cache>
{
    static constexpr bool skip = true;
};

struct Model
{
    int order = 2;
    Cache cache;
};

auto json = yyjson::write(Model());
// -> {"order":2}
```

*   caster にほかの関数は必要ありません。
*   `skip` の型は `bool` にしてください。`skip` という名前の関数、列挙子、整数は効果がありません。
*   `read_into` では、`yyjson::skip` を指定したフィールドと同じく、`T()` での値に戻ります。`merge_into` では、もとの値が残ります。
*   このフィールドに `yyjson::rename` などのほかの設定は指定できません。
*   `skip` は、コンパイル時リフレクションで変換する構造体のフィールドだけに適用されます。`VISITABLE_STRUCT` では、対象のフィールドをマクロに列挙します。

## caster での JSON 値の読み込み { #reading-a-json-value-in-a-caster }

[ビュークラス](api-casters.md#yyjsonjson_view)には、同梱のバックエンドまたは外部の yyjson 0.12.0 以降が必要です。後述の DOM 形式は、より古いバックエンドでも使えます。

`from_json` は JSON 値自体を `yyjson::json_view` として受け取り、`X` を返すこともできます。実行時にしかキーが分からないオブジェクトや、[タグ付きバリアント](rules-tags.md#tagged-variants) では表せない共用体など、値の内容に応じて caster が読み込み方法を決める場合に使ってください。

```cpp
template <>
struct yyjson::caster<X>
{
    static X from_json(yyjson::json_view json)
    {
        const auto obj = json.cast<yyjson::json_object_view>();
        auto result = X();
        for (const auto& [key, value] : obj)
        {
            if (key == "a")
                result.a = value.cast<decltype(result.a)>();
            else if (key == "b")
                result.b = value.cast<decltype(result.b)>();
            else if (key == "c")
                result.c = value.cast<decltype(result.c)>();
        }
        return result;
    }
};
```

`json_view` は JSON 値の読み取り専用ビューです。

*   `yyjson::reader::const_value_ref` の読み込み用の関数 `is_*`、`as_*`、`cast<U>()` を備えています。
*   オブジェクトまたは配列を必須とするには、`cast<yyjson::json_object_view>()` または `cast<yyjson::json_array_view>()` を使います。JSON の種類が異なる場合は、`kind() == yyjson::error_kind::type` を満たす `yyjson::bad_cast` が送出されます。
*   例外を送出せずに種類を確かめるには、`as_object()` または `as_array()` を使います。種類が異なる場合は空の `std::optional` が返ります。どちらの形式でも、イテレータ、`size()`、`empty()`、`operator[]`、`cast<U>()` を備えた同じビューが得られます。
*   `cast<U>()` は `std::vector<yyjson::json_view>` や `std::map<std::string, yyjson::json_view>` など、ビューのコンテナを返すこともできます。これらのビューは、caster が受け取ったビューが有効な間は有効です。
*   オブジェクトのビューには、指定したキーを持つ最初のメンバを探す `find(key)` と `contains(key)` もあります。
*   `operator[]` は、存在しないインデックスやキーに対して `std::out_of_range` を送出します。
*   ビューとそこから得られる文字列は、caster から戻るまで有効です。内側の型の caster が戻り値にビューを保持している場合も同様で、外側の caster はそのビューを使ってはなりません。変更可能なドキュメントのキャストでは、内側の caster から戻ると内側の値のコピーが解放されます。

どちらの API も caster にビューを渡します。選択したメンバや要素の内部で `cast<U>()` が失敗すると、エラーパスが原因となった値を示します。テキストからの読み込みで値の位置を特定できる場合に限り、その位置も示されます。

*   `cast` はドキュメント内の値のビューを渡します。`yyjson::value` など、変更可能なドキュメントの値は、まず変更不可のドキュメントにコピーされます。コピー先のドキュメントは caster から戻ると解放されます。コピーした値の変換で発生した `yyjson::bad_cast` のパスは、変更可能なドキュメント内の値を指します。
*   直接読み込みに対応している場合、`yyjson::read<T>` は範囲やマップの要素に対しても文字列のビューを渡します。ビューは caster が必要とする部分を読み込みます。caster から戻った後、読み込み処理では値の残りの部分に構文エラーがないか検査します。caster は `cast<U>()` を使って、選択した値を `U` として読み込めます。処理コストは[キーの検索](performance.md#key-lookup)を参照してください。

`from_json` は、テンプレートパラメータを使って DOM API の JSON 値を受け取ることもできます。

```cpp
template <typename Json>
static X from_json(const Json& json);
```

結果は `cast` と同じですが、この形式では `yyjson::read<T>` がドキュメントを構築します。直接読み込みに対応していれば、`json_view` または [translator](#translator) を使うことで、このドキュメントの構築を避けられます。ただし、外側の型や読み込みフラグによっては、ドキュメントが必要になることがあります。[C++ の値を変換する caster を書く](performance.md#write-casters-that-convert-c-values)を参照してください。JSON 値を保持する caster は、[`yyjson::value`](rules-dom.md#json-values-as-fields) から変換する translator として実装できます。

パラメータの型を `const yyjson::reader::const_value_ref&` や `const yyjson::writer::const_value_ref&` などにして、片方の DOM API の値だけを受け取ることもできます。もう一方の API でキャストすると、値は caster が使う API のドキュメントにコピーされ、caster はそのコピーを受け取ります。このコピーは caster から戻ると解放されるため、戻り値から参照してはなりません。コピーした値の変換で発生した `yyjson::bad_cast` のパスは、元のドキュメント内の値を指します。`yyjson::read<T>` はこのような caster に reader API の値を渡します。

どちらの形式にも、[インプレースの translator](#reading-into-an-existing-field) と同様に、フィールドに値を書き込むインプレース形式があります。

```cpp
static void from_json(X& field, yyjson::json_view json);
template <typename Json>
static void from_json(X& field, const Json& json);
```

## caster での JSON 値への書き込み { #writing-into-a-json-value-in-a-caster }

`to_json` は DOM API の JSON 値に書き込むこともできます。書き込み先を受け取る第 1 パラメータには `writer::object_ref&`、`writer::array_ref&`、`writer::value_ref&` のいずれかを指定します。この場合、`yyjson::write` は caster が書き込む値ごとに一時的なドキュメントを構築します。JSON オブジェクトや配列には [emitter](#writing-members-with-an-emitter) を、それ以外の値には [translator](#translator) を優先して使います。どちらの API でも、この 2 つの形式ではドキュメントを使いません。

caster に emitter が渡されるのは、`to_json` がこの 3 種類の参照型をどれも受け取らない場合だけです。そのため、`template <typename V> static void to_json(V& out, const X& x)` のようなテンプレートには `writer::object_ref&` が渡されます。

このような `to_json` が書き込むドキュメントは、コピーを指定しない限り、左辺値として渡された文字列を参照し、右辺値として渡された `std::string` はコピーします。呼び出し元が `copy_string` を指定したときにコピーされるよう、変換対象の値が持つ文字列には `ts...` を添えて渡してください。ローカル変数の文字列は `to_json` から戻ると破棄されるため、ムーブするか `copy_string` を指定してください。

```cpp
struct Account
{
    std::string name;
    std::string domain;
    int id;
};

template <>
struct yyjson::caster<Account>
{
    template <typename... Ts>
    static void to_json(yyjson::writer::object_ref& obj, const Account& a, Ts... ts)
    {
        obj.emplace("name", a.name, ts...);              // a string of the value
        auto label = a.name + "@" + a.domain;
        obj.emplace("label", std::move(label));          // a local string, moved
        auto id = std::to_string(a.id);
        obj.emplace(id, a.domain, yyjson::copy_string);  // a local key, copied
    }
};
```

`yyjson::value`、`yyjson::object`、`yyjson::array` を返す translator でも、戻り値が参照する文字列は関数から戻った後も有効でなければなりません。そのため、ローカル変数の文字列は戻り値にムーブまたはコピーします。戻り値の文字列は呼び出し元のドキュメントにコピーされるため、translator に `ts...` は不要です。

## 特定のフィールド用の caster { #a-caster-for-one-field }

`yyjson::caster<T>` を特殊化すると、すべての箇所で `T` の変換方法が変わります。1 つのフィールドだけ、または 1 つの範囲の要素だけを別の方法で変換するには、フィールドの型に [`yyjson::with_caster<T, X>`](api-utilities.md#yyjsonwith_caster) を使ってください。この型は `T` を保持し、`T` 用の caster の静的メンバ関数を持つクラス `X` でその値を変換します。`T` 型の他の値の変換方法は変わりません。

```cpp
#include <charconv>
#include <format>

struct Hex
{
    static std::string to_json(int v) { return std::format("{:x}", v); }
    static int from_json(std::string_view s)
    {
        auto v = 0;
        const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
        if (ec != std::errc() || end != s.data() + s.size()) throw yyjson::bad_cast("int is not constructible from JSON");
        return v;
    }
};

struct Mask
{
    static std::string to_json(const std::string&) { return "***"; }
};

struct Account
{
    yyjson::with_caster<int, Hex> id;
    yyjson::with_caster<std::string, Mask> password;
    std::vector<yyjson::with_caster<int, Hex>> keys;
    int level = 0;
};

auto json = yyjson::write(Account{255, "pw", {10, 11}, 1});
// -> {"id":"ff","password":"***","keys":["a","b"],"level":1}
auto account = yyjson::read<Account>(R"({"id":"1f","password":"secret","keys":["c"]})");
// -> id 31, password "secret", keys {12}
int& id = account.id;  // the wrapper converts to a reference to the value that it holds
```

規則は次のとおりです。

*   `X` には caster と同じ形式を使えます。[translator](#translator)、[インプレースの translator](#reading-into-an-existing-field)、[emitter](#writing-members-with-an-emitter)、[`json_view` または JSON 値](#reading-a-json-value-in-a-caster)を受け取る `from_json`、[JSON 値に書き込む](#writing-into-a-json-value-in-a-caster) `to_json` です。`X` が不完全型の場合、または `from_json` も `to_json` も持たない場合は、ラッパーの `yyjson::readable` と `yyjson::writable` が `false` になります。この場合、ラッパーの読み込みも書き出しもコンパイルエラーになります。
*   `X` が持つ `to_json` が `const T&` を受け取れない場合、ラッパーの `yyjson::writable` は `false` になります。この場合、`yyjson::write(w)` はコンパイルエラーになります。`X` が持つ `from_json` から `T` が得られない場合、ラッパーの `yyjson::readable` は `false` になります。
*   `X` が `final` の場合、ライブラリがオーバーロードやテンプレートのある `to_json` や `from_json` を検出するのは、その関数を `T` で呼び出せる場合だけです。その関数では `T` を変換できず、逆方向には `X` が `T` を変換できるとします。この場合、ライブラリはその関数を無視します。無視した関数の方向では、バージョン 2.2 と同様に、`T` の caster と同じ方法で `T` を変換します。
*   `w` が `with_caster<int, X>` で、`X` が `"converted"` を書き出すとします。転送コンストラクタは `explicit` ではないので、`yyjson::value v(w)` と `yyjson::value v = w` はどちらも `"converted"` を書き出します。代入（`v = w`）でも `"converted"` を書き出します。空の `yyjson::array arr` に対して `arr.emplace_back({w})` を呼び出すと、リストに変換後の値が入るので、結果は `[["converted"]]` になります。
*   `with_caster<yyjson::value, X>` の左辺値は、`yyjson::value&` に直接変換できます。`w` が `42` を保持し、`X` が `"converted"` を書き出すとします。直接初期化と代入では、引き続き `"converted"` が書き出されます。一方、`yyjson::value v = w` は保持している値 `42` をコピーし、最初は空の配列に対して `arr.emplace_back({w})` を呼び出すと `[[42]]` になります。
*   `arr.emplace_back(yyjson::empty_array)` は `empty_array_t` タグを受け取り、`[]` を追加します。引数が `with_caster<empty_array_t, X>` で、`X` が文字列を書き出す場合、転送用のオーバーロードは `X` を使います。書き出し時に `X` が `int` しか受け取れない場合は、ラッパーがタグに変換され、引数の型が固定のオーバーロードが `[]` を追加します。
*   `X` で定義しなかった方向では、`T` の caster と同じ方法で `T` を変換します。この例では、`Mask` に `from_json` がないので、`password` は JSON 文字列をそのまま読み込みます。このようなフィールドでは、書き出した値を再び読み込んでも元の値には戻らず、`"***"` は `"***"` として読み込まれます。
*   `X` に `from_json` がない場合、`merge_into` は [translator](#translator) の場合と同様に `T` 全体を置き換えます。
*   `X` に [`should_omit`](#omitting-a-field-with-no-value) があり、それが `true` を返す場合、ラッパー型のフィールドは省略されます。`T` の caster の `should_omit` は呼び出されません。
*   [`yyjson::default_`](rules-fields.md#default-values-and-required-keys) が比較するのは、`X` が書き出す JSON ではなく `T` の値です。`Mask` の場合、どのパスワードでも JSON では同じ `"***"` になりますが、デフォルト値と異なるパスワードは書き出されます。`yyjson::default_from<&f>` はラッパー型を返す関数を受け取ります。
*   キーを省略可能にするには `std::optional<yyjson::with_caster<T, X>>` のようにラッパーを内側に置き、`null` を扱うには `yyjson::nullable<...>` の内側に置いてください。`yyjson::with_caster<std::optional<T>, X>` では、`X` が `std::optional` 全体を変換し、フィールドにデフォルト値がないため、他の型と同様にキーは必須です。
*   ラッパーをキーとするマップは、キーにユーザ定義の caster があるマップと同様に、`[key, value]` のペアの配列として書き出されます。
*   `X` が送出した例外はそのまま呼び出し元に伝わります。`yyjson::bad_cast` には、他の caster と同様に `/id` などのフィールドのパスが付きます。タグのないバリアントが次の候補を試すのは、`yyjson::bad_cast` が送出された場合だけです。
*   フィールドには[制約](rules-constraints.md#constraints)を指定できます。`yyjson::satisfies<f>` はラッパー型または `T` を引数に取る関数を受け取ります。`yyjson::max_length` など、JSON の種類に応じたキーワードは、[caster が読み込む値](rules-constraints.md#values-that-a-caster-reads)の説明どおり、`X` が読み込む JSON 値を検査します。
