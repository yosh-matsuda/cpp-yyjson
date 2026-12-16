# 所有権と寿命 { #lifetimes }

DOM 参照を使っている間は、ドキュメントを保持してください。ドキュメントがテキストを借用している場合は、その記憶領域も保持してください。一方、[`read<T>`](api-functions.md#yyjsonreadt) は結果が所有権を持つことを前提とし（[所有権チェックの限界](api-concepts.md#limits-of-the-ownership-check)を参照）、`write(t)` は所有権を持つ文字列を返します。

## 所有クラスと参照クラス { #owning-and-reference-classes }

`yyjson::reader::value`、`reader::array`、`reader::object` のコピーは、元の値と同じドキュメントを保持します。JSON は複製しません。

左辺値に対して `as_object()` が返す `const_object_ref` などの[参照クラス](api-references.md#reference-classes)は、ドキュメントを所有しません。参照を保持している間は、ドキュメントを所有する元の値も保持してください。右辺値に対して `as_object()` を呼び出すと、代わりに所有クラスのインスタンスが返ります。

```cpp
using namespace yyjson;

auto doc = read(R"({"a":1})");
auto ref = *doc.as_object();                  // reader::const_object_ref: valid while doc lives
auto obj = *read(R"({"b":2})").as_object();  // reader::object: keeps its document alive
std::cout << ref.write() << " ";
std::cout << obj.write() << std::endl;
// {"a":1} {"b":2}
```

C++20 では、`for (const auto& v : *doc.as_array())` は反復処理の前に `std::optional` の一時オブジェクトが破棄されるため、未定義動作になります。C++23 では[一時オブジェクトの寿命が延長されます](https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2022/p2718r0.html)。次の書き方はどちらのバージョンでも使え、`doc` が配列であることも確認できます。

```cpp
if (auto array = doc.as_array())
{
    for (const auto& value : *array)
        std::cout << value.write() << '\n';
}
```

編集可能な `yyjson::value`、`array`、`object` をコピー構築するとノードを共有するので、どちらの所有者から変更しても両方に反映されます。独立したコピーを作るには、`yyjson::object(yyjson::writer::const_object_ref(obj))` のように[読み取り専用の参照クラス](api-references.md#reference-classes)から明示的に構築してください。

## ドキュメントが返す文字列 { #strings-that-a-document-returns }

左辺値に対する `as_string()`、`as_raw()`、またはオブジェクトのキーから取得した `std::string_view` は、参照先の文字データを借用します。通常は解析済みのドキュメントが文字データを所有します。[`ReadFlag::ReadInsitu`](api-dom-functions.md#in-place-parsing) を指定すると、文字データが入力バッファ内にある場合もあります。編集可能なドキュメントは、呼び出し側のコードから文字列を借用することもあります。記憶領域を解放または再利用する前に、テキストを `std::string` にコピーしてください。

## 編集可能なドキュメントの構築に使う文字列 { #strings-that-a-mutable-document-is-built-from }

編集可能なクラスのコンストラクタと挿入関数は、通常、文字列を借用します。文字データを同じアドレスに保持するか、[`yyjson::copy_string`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object) を渡してドキュメントにコピーしてください。右辺値の `std::string` は自動的にコピーされ、右辺値の範囲、マップ、構造体に含まれるものも同様です。

```cpp
using namespace yyjson;

struct Tag
{
    std::string name;
};

auto tag = Tag{"red"};
auto refers = object(tag);
auto copies = object(tag, copy_string);
tag.name[0] = 'b';
tag.name[1] = 'l';
tag.name[2] = 'u';

std::cout << refers.write() << std::endl;
// {"name":"blu"}
std::cout << copies.write() << std::endl;
// {"name":"red"}
```

個々の文字を変更してもバッファの位置は変わらないため、`refers` から変更後のバイト列を参照できます。DOM は元の長さを保持するので、文字列のサイズを変更すると長さが実際と異なる場合があり、バッファを再確保または破棄するとポインタは無効になります。`emplace` に渡すキーにも同じ借用規則が適用されます。一方、[編集可能なオブジェクトの `operator[]`](api-mutable.md#yyjsonobject) が存在しないキーを挿入するときは、キーをコピーします。

## 書き出した文字列とアロケータ { #written-strings-and-allocators }

[`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string) はバッファを所有し、ドキュメントを破棄した後も使えます。その結果を参照する通常の `std::string_view` はバッファを保持しません。[span を受け取るオーバーロード](api-dom.md#writing-into-a-buffer)は、代わりに呼び出し側のバッファを参照するビューを返します。

| アロケータ | 作成したドキュメントや文字列がアロケータを保持するか |
| --- | --- |
| `dynamic_allocator`, `pool_allocator` | はい |
| `stack_pool_allocator`、`yyjson::allocator` | いいえ。ドキュメントや文字列を使っている間、プログラム側でアロケータを変更せずに保持する必要があります。 |
