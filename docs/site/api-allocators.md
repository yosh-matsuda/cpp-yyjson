# Allocators

Pass an allocator to [DOM `read`](api-dom-functions.md#yyjsonread) or [a DOM `write` member](api-dom.md#writing-to-an-owning-string) to control memory use across documents. The typed `read<T>` and free `write` functions manage their own memory. See [Reuse a DOM allocator](updates-and-memory-reuse.md#reuse-a-dom-allocator) for a loop and [performance guidance](performance.md#reuse-an-allocator-with-the-dom-api) for trade-offs.

`Allocator` accepts any type satisfying [`yyjson::allocator_like`](api-concepts.md#yyjsonallocator_like). For the built-in classes, [choose by buffer size](dom-memory.md#choose-a-dom-allocator) and [lifetime](api-lifetimes.md#written-strings-and-allocators).

## `yyjson::allocator`

This alias names the C allocator of the selected backend. It holds three callbacks (`malloc`, `realloc`, `free`) and a context pointer (`ctx`). It does not own the storage. See [how to share callbacks with upstream yyjson](api-build.md#backend-migration).

## `yyjson::dynamic_allocator`

Wraps the dynamic allocator of yyjson, which grows as needed. Use it when the size of the documents is not known. Its copies share the allocator, and every document and `json_string` made with it keeps the allocator alive.

!!! note
    With an external yyjson, this class requires yyjson 0.8.0 or later.

**Constructors**

```cpp
dynamic_allocator();
dynamic_allocator(const dynamic_allocator&);      // shares the allocator
dynamic_allocator(dynamic_allocator&&) noexcept;
```

**Member function**

```cpp
// Replace the allocator with a new one; documents made before keep the old one alive
void reset();
```

**Example**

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

Uses a fixed-size heap buffer. Construct it from the input text and flags to size it for one read, or specify the size in bytes. Copies share the buffer. Documents and `json_string` results keep it alive.

`check_capacity` measures the capacity of an **empty** pool, not the bytes currently available. If the pool runs out of space:

*   `yyjson::read` throws `yyjson::read_error` with `yyjson::ReadErrorCode::MemoryAllocation`;
*   a `write` member function throws `yyjson::write_error`.

`reset` replaces the buffer with a new one of the given size. `reserve` does the same only if the given size is larger than the buffer. Documents made before keep the old buffer alive.

**Constructors**

```cpp
pool_allocator();  // no buffer
pool_allocator(const pool_allocator&);  // shares the buffer
pool_allocator(pool_allocator&&) noexcept;

// Allocate a buffer of size_byte bytes
explicit pool_allocator(std::size_t size_byte);
// Allocate a buffer large enough to read json with flag
explicit pool_allocator(std::string_view json, ReadFlag flag = ReadFlag::NoFlag);
```

**Member functions**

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

**Example**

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

Stores `Byte` bytes inline. The size is fixed at compile time, and the buffer can live on the stack.

Documents and `json_string` results [borrow the pool](api-lifetimes.md#written-strings-and-allocators). Do not reset, reassign or destroy it while any of them are in use.

**Constructors**

```cpp
stack_pool_allocator();
// A copy or a moved-to allocator starts empty, on its own buffer
stack_pool_allocator(const stack_pool_allocator&) noexcept;
stack_pool_allocator(stack_pool_allocator&&) noexcept;
```

**Member functions**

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

The pool keeps its state in its own buffer, so copying the buffer would not give a working pool. A copy, a move and an assignment therefore all leave the target allocator empty on its own buffer, and do not change the source.

**Example**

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
