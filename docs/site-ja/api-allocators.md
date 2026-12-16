# アロケータ { #allocators }

複数のドキュメントにわたってメモリ使用量を管理するには、[DOM の `read`](api-dom-functions.md#yyjsonread) または [DOM の `write` メンバ関数](api-dom.md#writing-to-an-owning-string)にアロケータを渡してください。型を指定する `read<T>` と非メンバ関数 `write` は、それぞれ自分でメモリを管理します。ループの例は [DOM アロケータの再利用](updates-and-memory-reuse.md#reuse-a-dom-allocator)、トレードオフは[性能に関する指針](performance.md#reuse-an-allocator-with-the-dom-api)を参照してください。

`Allocator` には [`yyjson::allocator_like`](api-concepts.md#yyjsonallocator_like) を満たす任意の型を指定できます。組み込みのクラスは[バッファサイズ](dom-memory.md#choose-a-dom-allocator)と[寿命](api-lifetimes.md#written-strings-and-allocators)に応じて選んでください。

## `yyjson::allocator`

選択したバックエンドの C アロケータ型の別名です。3 つのコールバック（`malloc`、`realloc`、`free`）とコンテキストへのポインタ（`ctx`）を保持します。記憶領域は所有しません。[上流の yyjson とコールバックを共有する方法](api-build.md#backend-migration)を参照してください。

## `yyjson::dynamic_allocator`

必要に応じて容量が増える yyjson の動的アロケータをラップします。ドキュメントのサイズが分からない場合に使ってください。コピーはアロケータを共有し、そのアロケータで作ったすべてのドキュメントと `json_string` がアロケータを保持します。

!!! note
    外部の yyjson を使う場合、このクラスには yyjson 0.8.0 以降が必要です。

**コンストラクタ**

```cpp
dynamic_allocator();
dynamic_allocator(const dynamic_allocator&);      // shares the allocator
dynamic_allocator(dynamic_allocator&&) noexcept;
```

**メンバ関数**

```cpp
// Replace the allocator with a new one; documents made before keep the old one alive
void reset();
```

**例**

```cpp
using namespace yyjson;

auto alc = dynamic_allocator();
for (auto json : {R"([1,2])", R"({"a":3})"})
{
    auto doc = read(json, alc);
    std::cout << doc.write(alc) << std::endl;
}
// [1,2]
// {"a":3}
```

## `yyjson::pool_allocator`

ヒープ上の固定長バッファを使います。1 回の読み込みに必要な容量を確保するには、コンストラクタに入力テキストとフラグを渡します。容量を直接指定する場合はバイト数を渡します。アロケータをコピーすると、コピー元とコピー先でバッファを共有します。ドキュメントと戻り値の `json_string` がバッファを保持します。

`check_capacity` が調べるのは、現在の空きバイト数ではなく、**空の**プールの容量です。プールの空き容量がなくなると、次の例外が発生します。

*   `yyjson::read` はエラーコードが `yyjson::ReadErrorCode::MemoryAllocation` の `yyjson::read_error` を送出します。
*   `write` メンバ関数は `yyjson::write_error` を送出します。

`reset` はバッファを指定サイズの新しいバッファに置き換えます。`reserve` は指定サイズが現在のバッファより大きい場合に限り、同じ処理を行います。置き換える前に作成したドキュメントは元のバッファを保持します。

**コンストラクタ**

```cpp
pool_allocator();  // no buffer
pool_allocator(const pool_allocator&);  // shares the buffer
pool_allocator(pool_allocator&&) noexcept;

// Allocate a buffer of size_byte bytes
explicit pool_allocator(std::size_t size_byte);
// Allocate a buffer large enough to read json with flag
explicit pool_allocator(std::string_view json, ReadFlag flag = ReadFlag::NoFlag);
```

**メンバ関数**

```cpp
// Return the size of the buffer
std::size_t size() const;
// Replace the buffer with a new one of the given size
void reset(std::size_t size_byte = 0);
void reset(std::string_view json, ReadFlag flag = ReadFlag::NoFlag);
// Replace the buffer with a larger one if it is smaller than the given size
void reserve(std::size_t size_byte);
void reserve(std::string_view json, ReadFlag flag = ReadFlag::NoFlag);
// Whether the buffer, when empty, is large enough to read json with flag
bool check_capacity(std::string_view json, ReadFlag flag = ReadFlag::NoFlag) const;
```

**例**

```cpp
using namespace yyjson;

auto alc = pool_allocator();
for (std::string_view json : {R"([1,2])", R"({"a":[3,4,5]})"})
{
    alc.reserve(json);  // grow the buffer if this input needs more
    auto doc = read(json, alc);
    std::cout << doc.write() << std::endl;
}
// [1,2]
// {"a":[3,4,5]}
```

## `yyjson::stack_pool_allocator<std::size_t Byte>`

`Byte` バイトの領域をインラインで保持します。サイズはコンパイル時に決まり、バッファをスタック上に配置できます。

ドキュメントと戻り値の `json_string` は[プールを借用](api-lifetimes.md#written-strings-and-allocators)します。いずれかを使用している間は、プールをリセット、再代入、破棄しないでください。

**コンストラクタ**

```cpp
stack_pool_allocator();
// A copy or a moved-to allocator starts empty, on its own buffer
stack_pool_allocator(const stack_pool_allocator&) noexcept;
stack_pool_allocator(stack_pool_allocator&&) noexcept;
```

**メンバ関数**

```cpp
// Make the buffer empty, as it was after construction
stack_pool_allocator& operator=(const stack_pool_allocator&);
// Return the size of the buffer, Byte
constexpr std::size_t size() const;
// Make the buffer empty, as it was after construction
void reset();
// Whether the buffer, when empty, is large enough to read json with flag
bool check_capacity(std::string_view json, ReadFlag flag = ReadFlag::NoFlag) const;
```

プールは自身のバッファに状態を保持するため、バッファをコピーしてもプールとして機能しません。そのため、コピー、ムーブ、代入のいずれでも、操作先のアロケータは自身のバッファを使った空の状態になり、操作元は変化しません。

**例**

```cpp
using namespace yyjson;

auto json = std::string_view(R"({"a":[1,2,3]})");
auto alc = stack_pool_allocator<1024>();
if (alc.check_capacity(json))
{
    auto doc = read(json, alc);
    std::cout << doc.write() << std::endl;
}
// {"a":[1,2,3]}
```
