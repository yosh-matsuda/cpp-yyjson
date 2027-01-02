# コンセプト { #concepts }

特定の **C++ の型**を関数が受け取れるかどうかを判定するには、コンセプトを使ってください。実行時に特定の JSON 値を調べるには、`as_object()`、`as_array()` または[型変換](api-dom-functions.md#yyjsoncast)を使ってください。

| 確認する内容 | 使うコンセプト |
| --- | --- |
| テキストを `T` に読み込めるか、または `T` を書き出せるか | [`readable<T>` または `writable<T>`](#yyjsonreadablet-yyjsonwritablet) |
| 特定の型から変換できるか | [`castable<Json, T>`](#yyjsoncastablejson-t) |
| DOM の型か | [`json_value`, `json_object`, `json_array`](#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array) |
| 読み込み時にリフレクションの対象となるフィールドに値を設定できない理由 | [フィールドへの代入のチェック](#yyjsonfield_assignable-yyjsonall_fields_castable) |
| 独自のアロケータを DOM 操作に渡せるか | [`allocator_like`](#yyjsonallocator_like) |

## `yyjson::readable<T>`, `yyjson::writable<T>`

[`read<T>`](api-functions.md#yyjsonreadt) には `readable<T>` が必要です。[`write`](api-functions.md#yyjsonwrite) と [`validate`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) には `writable<T>` が必要です。

```cpp
template <typename T>
concept readable = /* see below */;
template <typename T>
concept writable = /* see below */;
```

*   `readable<T>` は `T` が参照でなく、ムーブ構築できることをチェックします。`castable<yyjson::reader::const_value_ref, T>` と、`T` が保持する各型の変換もチェックします。後述の制限の範囲で、`std::string_view` や `yyjson::json_view` などの借用する値がないかもチェックします。`yyjson::read_into` と `yyjson::merge_into` では、さらに `T` がムーブ代入可能で `const` でないことも必要です。
*   `writable<T>` は、書き出し時に `const T&` から `yyjson::value` を構築できるかどうかをチェックします。DOM 値の型もこのチェックに通ります。このコンセプトは、`T` が保持する再帰型のフィールドと要素もチェックします。`to_json` が `T&&` だけを受け取る場合、`writable<T>` が false でも `yyjson::value(T{})` をコンパイルできることがあります。
*   `yyjson::write(t)` には `writable<T>` が必要ですが、このコンセプトは書き出し処理の本体をコンパイルしません。caster の戻り値が書き出せない再帰型を含む場合、書き出し処理がコンパイルエラーになっても `writable<T>` が true を返すことがあります。戻り値に含まれる型は通常のコンテナやコンテナの派生型を介して再帰することがあります。
*   `const T&` に対して `yyjson::value(t)` をコンパイルできても、`writable<T>` が false を返すこともあります。例えば、テンプレートの `to_json` を持つ `final` な caster は、書き出せない再帰フィールドがあっても DOM 値を構築できることがあります。[コンテナの派生型を介して自身を保持する型](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container)を参照してください。
*   次の 2 つの場合は、`readable<T>` または `writable<T>` が false にならずにコンパイルエラーになることがあります。1 つ目は、caster の制約が、変換対象の型に対して `readable` または `writable` を要求する場合です。変換対象の型を保持する型に同じ要件を課す制約でも同様です。リフレクションの対象となる構造体で、先に現れるフィールドを書き出せない場合、`writable` はこのような caster までチェックしません。2 つ目は、ある型が caster の `to_json` の戻り値だけを介して自分自身を保持する場合です。

### 所有権チェックの限界 { #limits-of-the-ownership-check }

読み込みに[範囲の派生型](rules-structs.md#reflection)を使う場合、所有権のチェックでは、ユーザ定義のコンテナがデータを格納するフィールドまでは調べません。読み込み後もコンテナが保持する文字列は、コンテナの挿入関数ですべてコピーする必要があります。

リフレクションでは、`extra_keys` と `pattern_properties` のマップの各キーを JSON のメンバ名から構築します。`std::string_view` 型のキーはその名前を借用します。ユーザ定義の型では、`from_json` caster が永続的な記憶領域を持つキーを返す場合でも、マップのキーがメンバ名を借用することがあります。`readable<T>` が true でも、`read<T>`、`read_into`、`merge_into` が終了すると借用したキーの参照先が無効になることがあります。次のような例があります。

*   `final` でない caster が `from_json(T&, const yyjson::reader::const_value_ref&)` だけを持つ場合です。リフレクションで `T` 全体を構築するとき、チェックでは `extra_keys` マップを含め、リフレクションの対象となるフィールドをスキップします。
*   リフレクションの対象となる集成体が `extra_keys` フィールドを持ち、キーと値のペアからなる範囲としての挿入にも対応している場合です。オブジェクト全体の変換が曖昧でも、読み込み時にリフレクションを使ってこの型のフィールドに値を設定できることがあります。
*   `final` な caster が、フィールドの読み込み時に呼ばれるインプレース形式の `from_json` だけを持つ場合です。ルートやベクタ内では、代わりにリフレクションを使って読み込み、借用したキーを格納することがあります。

このチェックは、caster が保存する値までは調べません。`from_json(T&, U)` が保存する `U` に `std::string_view` が含まれていると、`readable<T>` が true でも、`read<T>` の終了後に参照先が無効になります。このような `U` を拒否する方法は、[値を包むテンプレートの caster](rules-casters.md#wrapper-templates)を参照してください。

このチェックでは、`extra_keys` と `pattern_properties` のマップでキーに対応する値が借用されていても、検出できないことがあります。テキストを読み込む場合、キーとそれに対応する値には、保持する文字列を自ら所有する型を使ってください。例えば、文字列のキーには `std::string` を使います。借用したキーや値を保持するには、ドキュメントを解析して `doc.cast<T>()` を呼び出してください。2 つ目の例では、`T` はフィールドを持つ型です。これらのキーや値を使い終えるまで、ドキュメントを保持してください。キャストは新しい値を構築するので、`merge_into` のようにパッチを適用することはありません。

[変換規則](conversions.md#type-conversion-table)と[コンパイルエラー](rules-errors.md#compile-errors)を参照してください。

## `yyjson::castable<Json, T>`

変換元の型が `Json` のとき、[`yyjson::cast<T>(json)`](api-dom-functions.md#yyjsoncast) が適格な式かどうかをチェックします。キャストでは変換元から値を借用できるため、`readable` が false でも `castable` が true になることがあります。

```cpp
template <typename Json, typename T>
concept castable = requires(Json json) {
    { yyjson::cast<T>(json) };
};
```

```cpp
static_assert(yyjson::readable<std::vector<int>>);
static_assert(!yyjson::readable<std::string_view>);
static_assert(yyjson::castable<yyjson::reader::value, std::string_view>);
static_assert(yyjson::writable<std::map<std::string, int>>);
```

## `yyjson::json_value`, `yyjson::json_object`, `yyjson::json_array`

解析済みの DOM 値と編集可能な DOM 値の両方を受け取るヘルパーには、`yyjson::json_value` を使ってください。関数がオブジェクトや配列の操作を必要とするときは、対象を絞ったコンセプトを使ってください。例えば、検索ヘルパーなら、検索処理のコードを重複させずに、読み取り専用のオブジェクト参照と編集可能なオブジェクトの両方を受け取れます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

template <yyjson::json_object Object>
bool has_port(const Object& object)
{
    return object.contains("port");
}

int main()
{
    auto doc = yyjson::read(R"({"port":443})");
    static_assert(yyjson::json_value<decltype(doc)>);
    static_assert(!yyjson::json_object<decltype(doc)>);
    auto object = doc.as_object();
    if (!object)
    {
        std::cerr << "Expected an object\n";
        return 1;
    }
    yyjson::object edited(doc);
    edited.erase("port");
    std::cout << std::boolalpha << has_port(*object) << '\n';
    std::cout << has_port(edited) << '\n';
}
```

```text
true
false
```

`doc` の静的な型は、入力が `{}` でも `[]` でも同じです。コンセプトではどちらを読み込んだかを判別できません。左辺値のドキュメントに対して `as_object()` を呼び出すと、`json_object` を満たす `reader::const_object_ref` を格納できる optional が返ります。

| コンセプト | 読み込み側の型 | 書き出し側の型 |
| --- | --- | --- |
| `json_value<T>` | DOM 値、配列、オブジェクト、およびそれらの参照 | DOM 値、配列、オブジェクト、およびそれらの参照 |
| `json_object<T>` | `reader::const_object_ref` のみ | `object`, `object_ref`, `const_object_ref` |
| `json_array<T>` | `reader::const_array_ref` のみ | `array`, `array_ref`, `const_array_ref` |

2.8 では、所有クラスの `reader::object` と `reader::array` は `json_value` を満たしますが、対象を絞ったコンセプトは**満たしません**。転送参照の型を推論する場合は、参照と修飾子を取り除いた `std::remove_cvref_t<T>` で判定してください。caster の [`json_view`](api-casters.md#yyjsonjson_view) は DOM の型ではありません。

## `yyjson::field_assignable`, `yyjson::all_fields_castable`

[読み込みのオーバーロードが削除されている](rules-errors.md#compile-errors)原因を調べるときは、値の構築と既存のメンバへの代入を区別してください。例えば、整数を `int` に変換できても、読み込み時に `const int` のフィールドに代入することはできません。

```cpp
struct Server { int port; };
using Source = yyjson::reader::const_value_ref;
static_assert(yyjson::field_assignable<Source, int>);
static_assert(!yyjson::field_assignable<Source, const int>);
static_assert(yyjson::all_fields_castable<yyjson::reader::const_object_ref, Server>);
```

`field_assignable<Json, T>` は代入先のフィールドを 1 つチェックします。C 配列や、[既存のフィールドに直接値を設定する](rules-casters.md#reading-into-an-existing-field) caster も考慮します。`all_fields_castable<Json, T>` は `json_object` を変換元として、リフレクションの対象となる構造体の各フィールドにこのチェックを適用します。いずれも低レベルのチェックで、特に再帰型や借用した文字列がある場合、テキストからの読み込み処理を完了できることまでは保証しません。アプリケーションで必要な操作が読み込みやキャストの場合は、`readable<T>` または `castable<Json, T>` で制約を指定してください。

<a id="yyjsonyyjson_allocator"></a>

## `yyjson::allocator_like`

`yyjson::allocator_like<T>` は、DOM API で使えるアロケータの型かどうかを判定します。従来の名前 `yyjson::yyjson_allocator<T>` も引き続き使えます。次の型がこのコンセプトを満たします。

*   [アロケータクラス](api-allocators.md#allocators)のいずれか
*   `ptr()` が `std::shared_ptr<yyjson::allocator>` または `yyjson::allocator*` を返すクラス
*   C バックエンドのメモリ管理用コールバックとそのコンテキストをまとめた `yyjson::allocator`

`yyjson::allocator` は、[結果よりも寿命の長い変数](api-lifetimes.md#written-strings-and-allocators)として渡してください。コンセプトだけでは寿命を確認できません。
