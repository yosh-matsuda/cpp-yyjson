# 参照、文字列、DOM 操作 { #references-strings-and-dom-operations }

シグネチャは[読み取り専用の値](api-dom.md)と[編集可能な値](api-mutable.md)を参照してください。部分木をコピーしてから編集する実行例は、[独立したコピーの編集](explore-and-edit-json.md#edit-an-independent-copy)を参照してください。

## 参照クラス { #reference-classes }

JSON クラスのメンバ関数は、ドキュメントを所有せずにその中の値を参照する*参照クラス*を返します。

| 名前空間 | 値 | 配列 | オブジェクト |
| --- | --- | --- | --- |
| `yyjson::reader` | `const_value_ref` | `const_array_ref` | `const_object_ref` |
| `yyjson::writer` | `value_ref`, `const_value_ref` | `array_ref`, `const_array_ref` | `object_ref`, `const_object_ref` |

参照クラスには、対応する所有クラスと同じメンバ関数がありますが、`const_` で始まるクラスには `const` メンバ関数だけがあります。`value_ref` に代入すると、ドキュメント内の参照先の値が変わります。

[参照の寿命](api-lifetimes.md#owning-and-reference-classes)が尽きた後も部分木を保持するには、編集可能な所有クラス（`yyjson::value`、`array`、`object`）のインスタンスを構築してください。新しい所有者が元のノードを共有するかどうかは、構築元の型で決まります。

| 構築元 | 構築結果 |
| --- | --- |
| `reader::const_*_ref` | 新しい編集可能なドキュメントに、独立した部分木のコピーを作ります。 |
| `writer::const_*_ref` | 元のドキュメントが編集可能でも、独立したディープコピーを作ります。 |
| `writer::value_ref`, `writer::array_ref`, `writer::object_ref` | ノードとドキュメントを共有します。どちらの所有者から変更しても、もう一方に反映されます。 |

```cpp
using namespace yyjson;

auto doc = read(R"({"point":{"x":1,"y":2}})");
auto point = object((*doc.as_object())["point"]);  // a mutable copy
point["x"] = 10;

std::cout << point.write() << " " << doc.write() << std::endl;
// {"x":10,"y":2} {"point":{"x":1,"y":2}}
```

## `yyjson::json_string`, `yyjson::key_string`

次の 2 つのクラスは `std::string_view` から派生しています。

*   `yyjson::json_string` は `write` 関数が返す JSON テキストを保持します。バッファを所有し、コピー間で共有するので、コピーが 1 つでも残っている限りテキストは有効です。`std::string` に暗黙に変換できるため、結果を使って `std::string` を初期化したり、代入したり、`std::string` を受け取る関数に渡したりできますが、変換のたびにテキストがコピーされます。`dynamic_allocator` または `pool_allocator` を使って書き出した `json_string` はアロケータを保持しますが、`stack_pool_allocator` または `yyjson::allocator` を使って書き出したものは保持しません（[寿命](api-lifetimes.md#lifetimes)）。
*   `yyjson::key_string` は、オブジェクトを走査するときに得られる各ペアの第 1 要素です。キーを借用します。`explicit operator const char*() const` はキーの文字列を指すポインタを返します。キーは NUL で終端されますが、`yyjson::copy_string` を指定せずに渡した `std::string_view` に終端の NUL がない場合は例外です。[`std::format`](#stdformat-support) には `std::string_view` と同じオプションを指定できます。

```cpp
using namespace yyjson;

auto text = read(R"({"a":1})").write();  // the document is destroyed here, the text is not
std::cout << text << std::endl;
// {"a":1}
```

## `yyjson::copy_string`, `yyjson::empty_array`, `yyjson::empty_object`

編集可能なクラスのコンストラクタと挿入関数が受け取るタグ値です。

```cpp
struct copy_string_t {} inline constexpr copy_string;
struct empty_array_t {} inline constexpr empty_array;
struct empty_object_t {} inline constexpr empty_object;
```

*   `yyjson::copy_string` を渡すと、ドキュメントは構築に使う文字列を参照する代わりにコピーします（[寿命](api-lifetimes.md#lifetimes)を参照）。
*   `yyjson::empty_array` と `yyjson::empty_object` を渡すと、[`yyjson::array`](api-mutable.md#yyjsonarray) と [`yyjson::object`](api-mutable.md#yyjsonobject) の `emplace` 系の関数に示すように、空の配列またはオブジェクトを挿入し、その参照を返します。

```cpp
auto str = std::string("temporary");
auto obj = yyjson::object();
obj.emplace("name", str, yyjson::copy_string);
auto items = obj.emplace("items", yyjson::empty_array);
items.emplace_back(1);
str.clear();
std::cout << obj.write() << std::endl;
// {"name":"temporary","items":[1]}
```

## 比較 { #comparison }

```cpp
template <typename L, typename R>  // JSON values: DOM classes and reference classes, immutable or mutable
bool operator==(const L& left, const R& right);
```

`operator==` は、同じドキュメントかどうかではなく、JSON の内容を比較します。

*   数値は値で比較します。整数と実数は数値が厳密に一致するときに等しいので、`1` と `1.0` は等しく、`9007199254740993` と `9007199254740992.0` は等しくありません。`0.0` と `-0.0` は等しくなります。yyjson が NaN を読み込むのは、呼び出し側が `yyjson::ReadFlag::AllowInfAndNan` を指定した場合だけです。NaN はどの値とも等しくありません。
*   文字列はバイト単位で比較します。`ReadFlag::NumberAsRaw` または `ReadFlag::BignumAsRaw` でテキストのまま保持した数値は、同じくテキストのまま保持した値とテキストが一致する場合に限り、等しいと判定されます。一方、[制約](rules-constraints.md#values-of-several-json-kinds)の `const_`、`enum_`、`unique_items` は、テキストのまま保持した数値も数値として比較します。
*   配列は同じ要素が同じ順序で並んでいれば等しいと判定されます。
*   オブジェクトは順序にかかわらず同じメンバを持っていれば等しいと判定されます。一方のオブジェクトのメンバは、もう一方のオブジェクトにある、名前が同じで値が等しいメンバと一致します。同じ名前が複数回現れる場合、もう一方のオブジェクトにも該当する各メンバがそれぞれ同じ回数だけ現れる必要があります。

読み取り専用の値と編集可能な値を比較でき、所有クラスと参照クラスも比較できます。`!=` は等値比較の否定です。JSON 値と C++ の値は直接比較できないので、先に JSON 値を[キャスト](api-dom-functions.md#yyjsoncast)してください。メンバ数がそれぞれ n の 2 つのオブジェクトの比較には、メンバの順序が同じなら n に、異なるなら n log n に比例する時間がかかります。同じ名前が k 回現れると、さらに k² に比例する時間がかかります。

```cpp
using namespace yyjson;

auto doc = read(R"({"id":1,"tags":["a","b"]})");
auto obj = object{{"tags", array{"a", "b"}}, {"id", 1.0}};
std::cout << std::boolalpha << (doc == obj) << std::endl;
// true
```

## `std::format` への対応 { #stdformat-support }

cpp-yyjson は JSON クラスと参照クラス用に `std::formatter` を特殊化しています。`write()` と同じく、コンパクトな JSON テキストに整形します。

```cpp
using namespace yyjson;

auto obj = object{{"a", 1}, {"b", "text"}};
std::cout << std::format("{}", obj) << std::endl;
// {"a":1,"b":"text"}
```

オブジェクトのメンバのキー `yyjson::key_string` は、`std::string_view` と同じオプションで書式を指定できます。

```cpp
using namespace yyjson;

auto doc = read(R"({"a":1,"bc":[2]})");
for (const auto obj = *doc.as_object(); const auto& [key, value] : obj)
{
    std::cout << std::format("{:>3}: {}", key, value) << std::endl;
}
//   a: 1
//  bc: [2]
```

`write` が返す文字列 `yyjson::json_string` に使えるのは、`std::format("{}", yyjson::write(x))` のように空の書式指定 `{}` だけです。

## 読み取り専用の値から編集可能な値への変換 { #conversion-from-immutable-to-mutable }

`yyjson::read` が返したドキュメントを変更するには、そのドキュメントから編集可能なクラスのインスタンスを構築してください。これでドキュメントがコピーされます。

```cpp
using namespace yyjson;

auto doc = read(R"({"id":1,"name":"café","tags":["a","b"]})");
auto obj = object(doc);
obj["name"] = "tea";
obj["tags"].as_array()->emplace_back("c");
std::cout << obj.write() << std::endl;
// {"id":1,"name":"tea","tags":["a","b","c"]}
```

## 同じ値を複数回挿入する { #inserting-the-same-value-more-than-once }

編集可能な `yyjson::value`、`array`、`object` では、挿入と代入で動作が異なります。

*   `emplace` 系の関数と初期化リストは、まだコンテナに属していないノードをリンクします。その後、挿入元を変更すると、そのコンテナにも変更が反映されます。
*   すでにリンクされているノードを挿入すると、その時点の値がコピーされます。
*   `obj["a"] = v` や `arr[0] = v` のようにメンバや要素に代入すると、必ず値がコピーされます。

```cpp
using namespace yyjson;

auto v = value(1);
auto arr = array();
arr.emplace_back(v);  // links v into arr
arr.emplace_back(v);  // copies v
v = 2;
std::cout << arr.write() << std::endl;
// [2,1]
```
