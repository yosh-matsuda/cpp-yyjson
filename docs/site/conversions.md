# Conversion rules

The type determines the JSON representation, whether you work with text or a DOM. For example, a nested vector becomes an array of arrays, while a map with string keys becomes an object.

*   **From text:** use the [data binding API](direct-read-write.md). `yyjson::read<T>` constructs a value, `yyjson::read_into` replaces one and `yyjson::merge_into` applies a patch. `yyjson::write` produces JSON text.
*   **From a document:** use the [DOM API](dom.md). `yyjson::cast<T>` converts a JSON value to `T`. In the other direction, construct a `yyjson::value`, `yyjson::array` or `yyjson::object` from the C++ value:

```cpp
using namespace yyjson;

auto val = value(3);
// -> 3
auto num = cast<int>(val);
// -> 3

auto arr = array(std::vector<std::vector<int>>{{1, 2}, {3, 4}});
// -> [[1,2],[3,4]]
auto vec = cast<std::vector<std::vector<int>>>(arr);
// -> {{1, 2}, {3, 4}}

auto obj = object(std::map<std::string, double>{{"first", 1.5}, {"second", 2.5}, {"third", 3.5}});
// -> {"first":1.5,"second":2.5,"third":3.5}
auto map = cast<std::map<std::string, double>>(obj);
// -> {{"first", 1.5}, {"second", 2.5}, {"third", 3.5}}
```

## Conversion topics

*   **Built-in conversions:** [numbers and containers](#type-conversion-table), [standard library types](rules-standard.md#standard-library-types) including `std::optional`, smart pointers and tuples, and [types with limited or no support](#types-that-do-not-convert).
*   **Structs:** [reflection](rules-structs.md#reflection) discovers fields without registration. Use [`VISITABLE_STRUCT`](rules-structs.md#visitable_struct) to list them explicitly, or [annotations](rules-fields.md#annotations) to rename or skip fields, set [defaults and required keys](rules-fields.md#default-values-and-required-keys), or represent a struct as [one value](rules-fields.md#a-struct-as-the-value-of-its-field) or [an array](rules-fields.md#a-struct-as-a-json-array).
*   **Enumerations and variants:** [enumerations](rules-enums.md#enumerations) use names or integers. [Untagged variants](rules-variants.md#untagged-variants) try alternatives, optionally with [constraints](rules-variants.md#alternatives-with-constraints). [Tagged variants](rules-tags.md#tagged-variants) select by key; an adjacent tag can name `std::monostate` for JSON `null`.
*   **Other representations:** retain [JSON values as fields](rules-dom.md#json-values-as-fields), model [recursive types](rules-recursive.md#recursive-types) within the depth limit, or supply a [user-defined caster](rules-casters.md#user-defined-casters).

**Precedence:** a user-defined caster takes priority over `VISITABLE_STRUCT`, which takes priority over compile-time reflection and other built-in conversions. See [Validation rules](validation.md) for input checks and the [Reference](reference.md) for function signatures.

## Type conversion table

| C++ type | JSON representation | Conversion details |
| --- | --- | --- |
| `bool` | Boolean | `true` and `false` only; `0` and `1` are numbers. |
| Integer | Number | The value must be integral and fit the target type. `2.0` qualifies, `1.5` does not. |
| `float`, `double` | Number | `0.1f` normally writes as `0.1`. Converting that same `float` to `double` first gives `0.10000000149011612`. |
| `std::string` | String | An array of characters is not a JSON string. |
| `std::vector<int>` | Array | Input order and repeated elements are preserved. |
| `std::set<int>`, `std::unordered_set<std::string>` | Array | The reader inserts in input order and keeps the first of equal elements. A multiset keeps them all. |
| `std::map<std::string, int>` | Object | Each key names a JSON member. [Other key types](#conversions-that-may-surprise) can change the shape to an array of pairs. |
| Sequence of string-keyed pairs | Object | Also accepts an array of two-element arrays on input. |

**Pair types:** Any two-element tuple-like type with a string first element qualifies, including `std::pair<std::string, int>`, `std::tuple<std::string, int>` and `std::array<std::string, 2>`. For example, `std::vector<std::array<std::string, 2>>{{"a", "b"}}` becomes `{"a":"b"}`.

**Floating-point output:** The writer uses the shortest decimal representation that reads back as the same `float`. An external yyjson older than 0.11.0 writes it as a `double` instead.

**Conversion failures:** A mismatched input throws `yyjson::bad_cast`, which normally [identifies the offending value](rules-errors.md#conversion-errors). For a `yyjson::object` or `yyjson::array` field receiving the wrong JSON kind, `read<T>`, `read_into` and `merge_into` give a path and position but no C++ type note. A DOM `cast<T>` gives no path in this case. An unsupported destination type causes a [compile error](rules-errors.md#compile-errors).

### Read-only array sinks

A sink receives array elements through `append`. It can store them or act on them as they arrive. Specialize `yyjson::array_sink<T>` before the first conversion of `T`. The specialization supplies the element type and tells the reader how to deliver each element:

```cpp
struct Total
{
    int sum = 0;
    void add(int n) { sum += n; }
};

template <>
struct yyjson::array_sink<Total>
{
    using value_type = int;
    static void append(Total& out, value_type n) { out.add(n); }
};

auto total = yyjson::read<Total>("[1,2]");  // total.sum == 3
```

`T` needs no `value_type`, `push_back`, or iterators. `read<T>` and a DOM `cast<T>` construct an empty sink with `T()`. They convert each element to `array_sink<T>::value_type` and call `append` in input order. The static function returns `void`. It can take the element by value, by const reference, or by rvalue reference.

#### Delivery and retries

An array sink does not stream the input text. `read<T>` parses the whole input into a document before delivering elements, even for a sink inside a container or struct. Budget for the document as well as the destination. For a root sink, the reader can reject a numeric `items(...)` constraint before building the document.

If element conversion or `append` throws, earlier calls can have external effects. The reader does not retry those calls through a DOM fallback.

Separate trials of `std::variant` or `yyjson::any_of_variant` alternatives can deliver the same input to different sink instances. Explicit calls to `cast<T>` can do the same. Those instances can affect the same external state.

`one_of_variant` cannot read an alternative containing a sink. It may need to read an alternative twice: once to count matches and again to construct the result under the call's policies.

#### Ranges that need no registration { #when-a-range-needs-no-registration }

For ordinary range insertion, use a non-aggregate range such as `std::vector<int>`. The reader can fill it directly. A fallback can repeat `push_back` even when the read succeeds. Registration also adapts types without a range interface, as `Total` shows.

A [reflected aggregate](rules-structs.md#reflection) with `begin()` and `end()` normally reads as an object. An unannotated aggregate that only wraps one input range base can use range conversion. An `extra_items` tail uses `clear` and `push_back` on its range, even after registration.

For example, `Samples` has a private data member, so it is not an aggregate. It needs no sink registration:

```cpp
class Samples
{
    std::vector<int> values_;

public:
    using value_type = int;
    auto begin() const { return values_.begin(); }
    auto end() const { return values_.end(); }
    void push_back(int value) { values_.push_back(value); }
};

auto samples = yyjson::read<Samples>("[1,2]");
```

If a container collects trailing strings or views, its insertion function must give the container ownership of any text it retains. Do not keep borrowed input data after the read. The [ownership check](api-concepts.md#limits-of-the-ownership-check) cannot inspect the container's private storage.

#### Constraints and supported operations

Put array constraints in `yyjson::annotations<T>`. The reader checks `items(...)`, `min_items`, `max_items`, `unique_items` and `contains(...)` on the input array before the first `append`. These constraints see JSON values. They cannot inspect converted C++ elements or the sink. Put type-specific checks on the element type.

A constraint on an enclosing field can fail after delivery. `json_schema<T>()` describes an array with the schema of `array_sink<T>::value_type` and the array constraints. Even if the input satisfies that schema, `append` can reject an element.

For a move-assignable sink, `read_into` and `merge_into` replace the destination with a new sink. They do not append to the existing sink. `write`, `validate`, `write(..., with_validation)` and the write-direction schema do not accept a sink.

### Values that do not convert

Each of the following throws `yyjson::bad_cast`:

*   JSON null into a string type such as `std::string` or `std::string_view`. Use `std::optional<std::string>` for a string that may be null.
*   A JSON number into an integer type, unless the number is an integer that fits in the type. A real number without a fractional part converts: `2.0` gives `2` and `1e2` gives `100`, while `1.5`, `NaN` and `1e300` fail.
*   A JSON number into `float` when it rounds to infinity, such as `1e39`. A number that rounds to the largest `float` or underflows to zero converts, and so do the infinities and NaN that `ReadFlag::AllowInfAndNan` reads.
*   A JSON number or boolean into a container such as `std::vector<int>`, although C++ constructs the container from an integer as its size.
*   A JSON array into a string type such as `std::string`. Another range of characters, such as `std::vector<char>`, converts from an array.
*   A JSON array into a type of a fixed number of elements, such as `std::array`, a C array, `std::pair` or `std::tuple`, unless it has exactly that many elements. Both `[1]` and `[1, 2, 3]` fail to convert to `std::array<int, 2>`.
*   A JSON object into a type of a fixed number of elements. The exceptions are a `std::tuple`, a `std::array` and a C array of [key-value pairs](rules-standard.md#standard-library-types), which read an object of exactly that many members. A `std::pair` does not read a JSON object.
*   A JSON array into a range with a capacity fixed at compile time, such as `std::inplace_vector` or `boost::container::static_vector`, when the array does not fit. The same applies to a JSON object that such a range of key-value pairs reads. The read throws `yyjson::bad_cast`, and not the exception of the range. A range has a fixed capacity when its `capacity()` is a static function. The library finds the capacity in `T::static_capacity`, or in `T::capacity()` when that function is `static constexpr`. `boost::container::small_vector` has a `static_capacity`, but its `capacity()` is not static. It grows, and it reads an array of any size. The [schema](json-schema.md) gives the capacity as `maxItems`, or as `maxProperties` for an object.
*   A JSON value other than an object into a struct that the [reflection](rules-structs.md#reflection) or `VISITABLE_STRUCT` converts, although C++20 can initialize the first field of an aggregate from a single value. To read a struct from another JSON value, define a [translator](rules-casters.md#translator).

Booleans and numbers do not mix, although C++ converts between them:

*   `bool` reads only JSON `true` and `false`. A number, a string or null does not convert to it.
*   An integer or floating-point type does not read `true` or `false`.
*   A class reads `true` and `false` only if it has a constructor that takes `bool`, and reads numbers only if it has a constructor that takes a number. `std::chrono::seconds` reads no boolean, and `struct Flag { Flag(bool); };` reads no number.

### Conversions that may surprise

The reader distinguishes a direct numeric conversion from a constructor call. It also considers the order of variant alternatives and the JSON representation of map keys.

*   **Variant order:** After [prioritizing struct alternatives for objects](rules-variants.md#untagged-variants), `std::variant` selects the first alternative that accepts the value. `std::variant<int, double>` reads `1.5` as `double` but `2.0` as the `int` `2`. With `double` first, every number is read as `double`.
*   A class that is constructible from a number, such as `struct Count { Count(int); };`, reads every JSON number that C++ converts to the parameter of its constructor, so `1.5` gives `Count(1)`. Only the integer and enumeration types themselves reject a real number with a fractional part.
*   `char`, `signed char`, `unsigned char`, `std::int8_t` and `std::uint8_t` are numbers, and `std::u8string`, `std::u16string`, `std::u32string` and `std::wstring` are written as arrays of numbers. Only ranges of `char` are JSON strings.
*   These four string types cannot be read back, and `yyjson::readable` is false for them. To read such an array of numbers, use a `std::vector` of the character type, such as `std::vector<char8_t>`.
*   A struct that is read ignores a key that it does not have. A field whose key is missing keeps its value in `T()`, unless the field has a [default or is required](rules-fields.md#default-values-and-required-keys). [Unknown and missing keys](validation.md#unknown-and-missing-keys) and [Repeated keys](validation.md#repeated-keys) give the full rules. The [read policies](rules-policies.md#read-policies) make a read reject such keys.

#### Maps represented as arrays of pairs

`std::map<int, int>` writes `[[1,2]]`, not `{"1":2}`. Object keys normally require strings or [enumerations](rules-enums.md#enumerations). A key converted by a user-defined caster, `VISITABLE_STRUCT` or reflection also selects the array representation, even if the key class converts to a string. This includes a `final` caster, which produced an object for such a class in version 2.2. `std::string` and `std::string_view` remain object keys even with a custom caster for `std::string`.

To read and write one map field as an object, use [`decimal_keys` or `key_caster<C>`](api-annotations.md#map-keys). The setting converts only the keys of that field.

For a map represented as an array:

*   It is written as an array of `[key, value]` pairs, such as `[[1,2]]`, and read back from the same form.
*   A key that appears twice in the array keeps its first value. A `std::multimap` keeps them all.
*   `merge_into` replaces such a map as a whole, as it replaces a range.
*   To have a JSON object, convert the map to `std::map<std::string, int>` with a [translator](rules-casters.md#translator).

### Types with limited or no conversion support { #types-that-do-not-convert }

The following types have no conversion of their own. Some of them can still be read, because a type that can be constructed from a JSON scalar or from null is read from that value. Use the type in the last column instead:

| Type | Written | Read | Instead |
| --- | --- | --- | --- |
| raw pointers | no | null only | `std::optional`, `std::unique_ptr`, `std::shared_ptr`, or a [translator](rules-casters.md#translator) |
| `std::chrono` durations | no | an integer as the count, in the range of its `rep` | a translator to a number or a string |
| `std::chrono` time points | no | no | a translator to a number or a string |
| `std::function` | no | null only | leave the field out with [`yyjson::skip`](rules-fields.md#skipped-fields) or `VISITABLE_STRUCT` |
| `std::any` | no | no | the same |
| unions | no | a number, into the first member | the same |
| `std::mutex` and other types that cannot be moved | no | no | the same; the struct can then be written but not read |
| a class with private fields | no | no | a translator, or `VISITABLE_STRUCT` if the fields are public |
| a struct with a constructor of its own | no | a value that a constructor takes | the same |
| `std::forward_list` | yes | no | `std::vector` or `std::list` |
| `std::unique_ptr` of an array | no | null only | `std::vector` |

A struct, a container or another type that holds one of them converts only in the direction that each of its fields and elements does. The concepts `yyjson::readable<T>` and `yyjson::writable<T>` tell which directions a type converts in; see [Compile errors](rules-errors.md#compile-errors).

### Headers

`cpp_yyjson.hpp` includes the standard headers of the types it is built on, such as `<string>`, `<vector>`, `<optional>`, `<variant>` and `<memory>`, but not those of the other containers. Include `<map>`, `<set>`, `<unordered_map>`, `<unordered_set>` or `<list>` yourself when you use them.
