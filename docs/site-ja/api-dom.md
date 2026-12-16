# DOM クラスと読み取り専用の値 { #dom-classes-and-read-only-values }

[`yyjson::read`](api-dom-functions.md#yyjsonread) は読み取り専用の `reader::value` を返します。`as_*` で値の型を調べて値を取り出し、`inspect` でビジターを呼び出し、[`cast<T>`](api-dom-functions.md#yyjsoncast) で [C++ の変換規則](conversions.md)を適用できます。ドキュメントや部分木を編集するには、[編集可能な値にコピー](api-references.md#conversion-from-immutable-to-mutable)してください。

`reader::array` と `reader::object` はドキュメントを所有します。対応する [`const_*_ref` クラス](api-references.md#reference-classes)はドキュメントを借用します。以下のシグネチャでは、要素やメンバを走査する操作に `O(N)` を付けています。イテレータ名は実装固有の型を表します。

## `yyjson::reader::value`

ドキュメントを所有する読み取り専用の JSON 値です。`yyjson::read` がこの型の値を返します。コピーは元の値とドキュメントを共有します（[寿命](api-lifetimes.md#lifetimes)）。

### コンストラクタ { #constructors }

```cpp
yyjson::reader::value() = delete;
yyjson::reader::value(const yyjson::reader::value&) = default;
yyjson::reader::value(yyjson::reader::value&&) = default;
```

### 値の操作 { #value-operations }

```cpp
// Check the type of JSON
bool is_null() const;       // null
bool is_true() const;       // true
bool is_false() const;      // false
bool is_bool() const;       // bool
bool is_uint() const;       // std::uint64_t
bool is_sint() const;       // std::int64_t
bool is_int() const;        // std::uint64_t/std::int64_t
bool is_real() const;       // double
bool is_num() const;        // std::uint64_t/std::int64_t/double
bool is_string() const;     // string
bool is_array() const;      // array
bool is_object() const;     // object
bool is_container() const;  // array/object
bool is_raw() const;        // number text read with NumberAsRaw/BignumAsRaw

// Get the content of the JSON value
std::optional<std::nullptr_t> as_null() const;
std::optional<bool> as_bool() const;
std::optional<std::uint64_t> as_uint() const;  // an integer that is not negative
std::optional<std::int64_t> as_sint() const;   // an integer that fits std::int64_t
std::optional<std::int64_t> as_int() const;    // any integer, without an overflow check
std::optional<double> as_real() const;
std::optional<double> as_num() const;
std::optional<std::string_view> as_string() const&;
std::optional<std::string> as_string() &&;
std::optional<std::string_view> as_raw() const&;
std::optional<std::string> as_raw() &&;
std::optional<yyjson::reader::const_array_ref> as_array() const&;
std::optional<yyjson::reader::array> as_array() &&;
std::optional<yyjson::reader::const_object_ref> as_object() const&;
std::optional<yyjson::reader::object> as_object() &&;

// Inspect the JSON value with a type-safe variant or visitor
yyjson::reader::value_variant inspect() const;
template <typename Visitor>
decltype(auto) inspect(Visitor&& visitor) const;

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;
```

`as_*` 関数は、値の型が異なると `std::nullopt` を返します。`as_uint` と `as_sint` は、整数が戻り値の型で表せない場合にも `std::nullopt` を返します。`as_int` はこのチェックを行わず、`INT64_MAX` を超える整数を負の数として返します。右辺値に対して `as_string`、`as_raw`、`as_array`、`as_object` を呼び出すと、所有権を持つ型の値が返り、元の値を破棄した後も有効です。

### バッファを所有する文字列への書き出し { #writing-to-an-owning-string }

`write()` と `write(alc)` は [`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string) を返します。書式を指定するには、最後の引数に [`WriteFlag`](api-options.md#yyjsonwriteflag) を渡してください。これらのオーバーロードは配列、オブジェクト、[編集可能な値](api-mutable.md)にも使えます。

出力が記憶領域を保持するので、`dynamic_allocator` または `pool_allocator` の一時オブジェクトを使っても安全です。`stack_pool_allocator` と `yyjson::allocator` は左辺値として渡し、[結果よりも長く保持してください](api-lifetimes.md#written-strings-and-allocators)。デフォルトのフラグで NaN を書き出す場合など、値をシリアライズできないときは [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error) が発生します。

### バッファへの書き出し { #writing-into-a-buffer }

`write(std::span<char>)` はメモリを確保せずに、呼び出し側のバッファに書き出します。戻り値の `std::string_view` はバッファを上書きまたは解放するまで有効です。このオーバーロードには同梱のバックエンドか、[外部の yyjson 0.13.0 以降](api-build.md#backend-versions)が必要です。

```cpp
auto v = yyjson::read("[1,2,3]");
auto buffer = std::vector<char>(v.write_max_memory_usage(yyjson::WriteFlag::Pretty));
std::string_view json = v.write(std::span(buffer), yyjson::WriteFlag::Pretty);
```

`write_max_memory_usage` と `write` には同じフラグを渡してください。上限の計算で一時的にメモリを確保することがあります。上限は各値に必要な領域を最大で見積もったもので、最終的なテキストのサイズの数倍になることがあります。実際の出力の長さに 1 バイトを足しただけでは足りない場合もあります。空き容量がなくなると、`write` はバッファの末尾を超えて書き込むことなく `yyjson::write_error` を送出します。[固定長バッファの扱い方](dom-memory.md#write-into-an-existing-buffer)を参照してください。

### 型の判別 { #type-inspection }

`inspect()` は値の内容を `yyjson::reader::value_variant` として返します。`as_*` 関数を順に試す代わりに、`std::visit` で JSON の型に応じて一度だけ分岐してください。`inspect(visitor)` はバリアントを構築せずにビジターを直接呼び出します。[数値の ID と名前を区別する](explore-and-edit-json.md#handle-several-kinds-of-json-value)場合に使ってください。構造が決まっている場合は `as_*` や `cast<T>` のほうが簡単です。

```cpp
namespace yyjson::reader
{
    using value_variant = std::variant<std::nullptr_t,
                                       bool,
                                       std::uint64_t,
                                       std::int64_t,
                                       double,
                                       std::string_view,
                                       const_array_ref,
                                       const_object_ref>;
}
```

*   配列とオブジェクトは参照クラス、文字列は `std::string_view` として渡されます。いずれも値のドキュメントを参照します。
*   非負の整数は `std::uint64_t`、負の整数は `std::int64_t` として渡されます。すべての整数を同じように扱うには、両方の型に対応してください。
*   テキストのまま保持した数値（後述）に対応する候補が `value_variant` にないため、この数値は `bool` の `false` として渡されます。

[`yyjson::overloaded`](api-utilities.md#yyjsonoverloaded) は複数のラムダ式をまとめてビジターを作ります。

### テキストのまま保持した数値 { #raw-numbers }

`ReadFlag::NumberAsRaw` はすべての数値をテキストのまま保持します。`ReadFlag::BignumAsRaw` だけを指定した場合、対象は符号付きと符号なしのどちらの 64 ビット整数にも収まらない整数と、有限の `double` で表せる範囲を超えた数値に限られます。`is_raw()` でテキストのまま保持しているかを判別でき、`as_raw()` で元の表記を取得できます。`write()` はその表記のまま書き出します。定義済みの caster でこの形式の数値を変換しようとすると、`yyjson::bad_cast` が発生します。

```cpp
auto doc = yyjson::read(R"([1.5, 123456789012345678901234567890])", yyjson::ReadFlag::BignumAsRaw);
auto arr = *doc.as_array();
arr[0].as_real();  // -> 1.5
arr[1].as_raw();   // -> "123456789012345678901234567890"
```

**例**

検索の完全な例は、[キーの検索](explore-and-edit-json.md#look-up-a-key)を参照してください。

```cpp
using namespace yyjson;

std::string_view json_str = R"(
{
    "id": 1,
    "pi": 3.141592,
    "name": "café",
    "array": [0, 1, 2, 3, 4],
    "currency": {
        "USD": 129.66,
        "EUR": 140.35,
        "GBP": 158.72
    },
    "success": true
})";

auto val = read(json_str);
std::cout << val.write(WriteFlag::Pretty) << std::endl;
// {
//     "id": 1,
//     "pi": 3.141592,
//     "name": "café",
//     "array": [
//         0,
//         1,
//         2,
//         3,
//         4
//     ],
//     "currency": {
//         "USD": 129.66,
//         "EUR": 140.35,
//         "GBP": 158.72
//     },
//     "success": true
// }
```

## `yyjson::reader::array`, `yyjson::reader::const_array_ref`

`value::as_array()` が成功すると、左辺値では借用する `const_array_ref`、右辺値では所有権を持つ `array` を格納した optional が返ります。どちらも `std::ranges::forward_range` と `std::ranges::sized_range` を満たします。`operator[]` は添字をチェックしないので、使う前に `index < size()` を確認してください。

### 配列のコンストラクタ { #array-constructors }

```cpp
yyjson::reader::array() = delete;
yyjson::reader::array(const yyjson::reader::array&) = default;
yyjson::reader::array(yyjson::reader::array&&) = default;
// Throw yyjson::bad_cast if the value is not an array
explicit yyjson::reader::array(const yyjson::reader::value&);
explicit yyjson::reader::array(yyjson::reader::value&&);

yyjson::reader::const_array_ref() = delete;
yyjson::reader::const_array_ref(const yyjson::reader::const_array_ref&) = default;
yyjson::reader::const_array_ref(yyjson::reader::const_array_ref&&) = default;
// Throw yyjson::bad_cast if the value is not an array
explicit yyjson::reader::const_array_ref(yyjson::reader::const_value_ref);
```

### 配列の操作 { #array-operations }

```cpp
// STL-like functions
yyjson::reader::const_array_iter cbegin() const;
yyjson::reader::const_array_iter begin() const;
yyjson::reader::const_array_iter cend() const;
yyjson::reader::const_array_iter end() const;
yyjson::reader::const_value_ref front() const;
yyjson::reader::const_value_ref back() const;                   // O(N) if the array holds an array or an object
yyjson::reader::const_value_ref operator[](std::size_t) const;  // the same; the index is not checked
std::size_t size() const;
bool empty() const;

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string (inherited)
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (inherited, for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
std::ranges::iterator_t<yyjson::reader::const_array_ref> -> yyjson::reader::const_array_iter
std::ranges::range_value_t<yyjson::reader::const_array_ref> -> yyjson::reader::const_value_ref
```

**例**

入れ子の配列については、[すべての値の走査](explore-and-edit-json.md#walk-every-value)を参照してください。C++23 より前の規格では、[範囲 for 文での一時オブジェクト](api-lifetimes.md#owning-and-reference-classes)に注意してください。

```cpp
using namespace yyjson;

std::string_view json_str = R"([0, "1", 2.0])";
auto val = read(json_str);
assert(val.is_array());

// Before C++23 (P2718R0), the std::optional that as_array() returns is destroyed
// before the loop body runs, so bind its value in the init-statement:
// for (const auto& v : *val.as_array()) { ... }             // undefined behavior
for (const auto arr = *val.as_array(); const auto& v : arr)  // OK
{
    std::cout << v.write() << std::endl;
}
// 0
// "1"
// 2.0
```

## `yyjson::reader::object`, `yyjson::reader::const_object_ref`

`value::as_object()` が成功すると、左辺値では借用する `const_object_ref`、右辺値では所有権を持つ `object` を格納した optional が返ります。どちらも `std::ranges::forward_range` と `std::ranges::sized_range` を満たします。反復処理では入力順が保たれます。キーがない場合、`find` は `end()` を返し、`operator[]` は `std::out_of_range` を送出します。

### オブジェクトのコンストラクタ { #object-constructors }

```cpp
yyjson::reader::object() = delete;
yyjson::reader::object(const yyjson::reader::object&) = default;
yyjson::reader::object(yyjson::reader::object&&) = default;
// Throw yyjson::bad_cast if the value is not an object
explicit yyjson::reader::object(const yyjson::reader::value&);
explicit yyjson::reader::object(yyjson::reader::value&&);

yyjson::reader::const_object_ref() = delete;
yyjson::reader::const_object_ref(const yyjson::reader::const_object_ref&) = default;
yyjson::reader::const_object_ref(yyjson::reader::const_object_ref&&) = default;
// Throw yyjson::bad_cast if the value is not an object
explicit yyjson::reader::const_object_ref(yyjson::reader::const_value_ref);
```

### オブジェクトの操作 { #object-operations }

```cpp
// STL-like functions
yyjson::reader::const_object_iter cbegin() const;
yyjson::reader::const_object_iter begin() const;
yyjson::reader::const_object_iter cend() const;
yyjson::reader::const_object_iter end() const;
yyjson::reader::const_object_iter find(std::string_view key) const;     // O(N)
yyjson::reader::const_value_ref operator[](std::string_view key) const; // O(N); throws std::out_of_range if the key is not found
std::size_t size() const;
bool empty() const;
bool contains(std::string_view key) const;  // O(N)

// Cast
template <typename T>
T cast() const;
template <typename T, typename... Policies>
T cast(Policies... policies) const;  // policies: the read policies
template <typename T>
explicit operator T() const;

// Output JSON string (inherited)
yyjson::json_string write(WriteFlag write_flag = WriteFlag::NoFlag) const;
template <allocator_like Allocator>
yyjson::json_string write(Allocator&& alc, WriteFlag write_flag = WriteFlag::NoFlag) const;

// Output JSON string into a caller-provided buffer (inherited, for yyjson >= v0.13.0)
std::string_view write(std::span<char> buffer, WriteFlag write_flag = WriteFlag::NoFlag) const;
std::size_t write_max_memory_usage(WriteFlag write_flag = WriteFlag::NoFlag) const;

// Range concept
using yyjson::reader::const_key_value_ref_pair = std::pair<yyjson::key_string, yyjson::reader::const_value_ref>;
std::ranges::iterator_t<yyjson::reader::const_object_ref> -> yyjson::reader::const_object_iter
std::ranges::range_value_t<yyjson::reader::const_object_ref> -> yyjson::reader::const_key_value_ref_pair
```

**例**

読み取り専用のオブジェクトと編集可能なオブジェクトの違いは、[検索方法の選択](explore-and-edit-json.md#choose-a-lookup)を参照してください。

```cpp
using namespace yyjson;

std::string_view json_str = R"({"USD": 129.66, "EUR": 140.35, "GBP": 158.72})";
auto val = read(json_str);
assert(val.is_object());

auto obj = *val.as_object();
std::cout << *obj["USD"].as_real() << std::endl;
std::cout << *obj["EUR"].as_real() << std::endl;
std::cout << *obj["GBP"].as_real() << std::endl;
// 129.66
// 140.35
// 158.72
```
