# DOM 値の読み込みとキャスト { #reading-and-casting-dom-values }

ドキュメントを保持して内容を調べたり、繰り返し変換したりするには、`read(text)` を使ってください。C++ の値だけが必要な場合は、[`read<T>(text)`](api-functions.md#yyjsonreadt) を使ってください。検索、走査、編集の例は、[JSON の内容の確認と編集](explore-and-edit-json.md)を参照してください。

## `yyjson::read`

読み取り専用ドキュメントの[ルート値](api-dom.md#yyjsonreadervalue)を返します。シグネチャでは、省略可能な引数を角括弧で囲み、呼び出し時に渡す順に示します。

```cpp
yyjson::reader::value read(std::string_view json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(const std::string& json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(const char* json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(std::string& json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
yyjson::reader::value read(char* json_string, [std::size_t len,] [Allocator&& alc,] ReadFlag flag = ReadFlag::NoFlag);
```

*   `len` を指定すると、先頭の `len` バイトだけを解析します。省略すると、パーサは文字列またはビューの全体を使い、ポインタの場合は最初の NUL までの長さを使います。
*   `alc` には[アロケータ](api-allocators.md#allocators)のいずれかを指定します。省略すると、`read` は yyjson のデフォルトのアロケータを使います。
*   `flag` は [`ReadFlag`](api-options.md#yyjsonreadflag) の値の組み合わせです。

`read` が `len` をチェックするのは `std::string` と `std::string_view` の場合だけです。`char*` または `const char*` の場合、文字列には少なくとも `len` バイトが必要です。

ドキュメントがメモリを保持するため、`alc` には `dynamic_allocator` または `pool_allocator` の一時オブジェクトを渡せます。`stack_pool_allocator` または `yyjson::allocator` には、ドキュメントよりも寿命の長い変数を使う必要があります。どちらも一時オブジェクトを渡すとコンパイルエラーになります。

### インプレース解析 { #in-place-parsing }

パディングを追加した `std::string` と複数のフラグを使う完全な例は、[インプレース解析](dom-memory.md#parse-in-situ)を参照してください。

[`ReadFlag::ReadInsitu`](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html#yyjson_read_insitu) を指定すると、yyjson は入力を変更し、入力内を指すポインタを保存できます。書き込み可能な領域（`std::string&` または `char*`）と、パディングを除いた JSON の長さを渡してください。ドキュメントの使用中は、バッファを同じアドレスに保持し、再利用も変更もしないでください。

テキストの末尾に少なくとも [`yyjson::padding_size`](https://ibireme.github.io/yyjson/doc/doxygen/html/yyjson_8h.html#abbe8e69f634b1a5a78c1dae08b88e0ef) バイトの領域を追加してください。`std::string` の場合、この領域を `size()` に含める必要があり、`reserve()` だけでは不十分です。`char*` の場合、`read` はパディングをチェックできません。

### 解析に失敗したときの例外 { #parse-failures }

*   テキストが有効な JSON でない場合、またはアロケータのメモリが不足した場合は [`yyjson::read_error`](api-exceptions.md#yyjsonread_error) が発生します。
*   `len` が `std::string` または `std::string_view` のサイズを超えると、`std::invalid_argument` が発生します。
*   `flag` に `ReadFlag::ReadInsitu` が含まれ、文字列が `const` または `std::string_view` の場合は、`std::invalid_argument` が発生します。
*   `flag` に `ReadFlag::ReadInsitu` を含めて `std::string&` を渡す場合は、`len` の指定が必要です。指定を省略した場合や、文字列が `len` と `yyjson::padding_size` の合計より短い場合は、`std::invalid_argument` が発生します。

```cpp
auto doc = yyjson::read(R"({"id":1,"name":"cpp-yyjson"})");
auto obj = *doc.as_object();
std::cout << *obj["id"].as_int() << ", " << *obj["name"].as_string() << std::endl;
// 1, cpp-yyjson
```

## `yyjson::cast`

JSON の値を C++ の型に変換します。

```cpp
template <typename T, typename Json, typename... Policies>
T cast(const Json& json, Policies... policies);
```

`json` には、読み取り専用または編集可能な DOM 値か、caster の [`yyjson::json_view`](api-casters.md#yyjsonjson_view) を指定できます。`yyjson::cast<T>(json, policies...)` と `json.cast<T>(policies...)` は同じ[変換規則](conversions.md#type-conversion-table)と[読み込みポリシー](api-options.md#read-policies)を使います。変換に失敗すると [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast) が発生します。

型を指定してテキストを読み込む場合と異なり、DOM のキャストでは借用したデータを返すことがあります。`T` が `std::string_view` を含む場合、ビューを使い終えるまで[参照先の記憶領域](api-lifetimes.md#strings-that-a-document-returns)を保持してください。

```cpp
auto doc = yyjson::read(R"({"x":1,"y":2})");
auto point = yyjson::cast<std::map<std::string, int>>(doc);
// -> {{"x", 1}, {"y", 2}}
```
