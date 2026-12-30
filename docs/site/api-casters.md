# Casters and views { #casters }

Specialize `caster<T>` to override the [default conversion](conversions.md#type-conversion-table) for data binding and the DOM. To change just one field, use [`with_caster<T, X>`](api-utilities.md#yyjsonwith_caster). For a complete example, see [Write your first caster](caster.md).

## `yyjson::array_sink<T>`

A sink processes array elements one at a time without storing the whole array in a C++ container. For example, a sink can [sum the byte counts in a transfer log](custom-conversions.md#total-an-array-without-keeping-its-elements).

The primary template is empty. Specialize it for a default-constructible, move-constructible sink in place of a custom caster. Define `value_type` and a static function `void append(T&, value_type)` in the specialization. The second parameter can also be `const value_type&` or `value_type&&`. The sink type itself needs no `value_type`, `push_back`, or iterators.

`read<T>` delivers elements from a document for the whole input. Building the document takes time and memory. `read<T>` and `cast<T>` check the sink's array constraints before the first `append`. A DOM fallback does not repeat earlier calls. Separate variant trials or explicit casts can deliver the same input again.

`json_schema<T>()` gives the read schema. `yyjson::writable<T>` is false. See [Read-only array sinks](conversions.md#read-only-array-sinks) for array constraints, replacement and failure behavior.

## `yyjson::caster<T>`

A specialization takes precedence over other conversions of `T`. Implement `from_json` to read, `to_json` to write, or both.

```cpp
template <typename T>
struct caster
{
};
```

| Form | Static member functions | Direction |
| --- | --- | --- |
| [Translator](rules-casters.md#translator) | `T from_json(U)` and `U to_json(const T&)` | read and write |
| [In-place translator](rules-casters.md#reading-into-an-existing-field) | `void from_json(T&, U)` | read |
| [Emitter](rules-casters.md#writing-members-with-an-emitter) | `void to_json(yyjson::object_emitter&, const T&)` or `void to_json(yyjson::array_emitter&, const T&)` | write |
| [`should_omit`](rules-casters.md#omitting-a-field-with-no-value) | `bool should_omit(const T&)` | write |
| [`presence_type`](rules-casters.md#presence-type) | `using presence_type = U`, a type | read |
| [`skip`](rules-casters.md#skipping-every-field-of-a-type) | `constexpr bool skip`, a variable | read and write |
| [JSON view](rules-casters.md#reading-a-json-value-in-a-caster) | `T from_json(yyjson::json_view)` or `void from_json(T&, yyjson::json_view)` | read |
| [DOM value](rules-casters.md#reading-a-json-value-in-a-caster) | `T from_json(const Json&)` or `void from_json(T&, const Json&)`, a template of `Json` | read |
| [DOM value](rules-casters.md#writing-into-a-json-value-in-a-caster) | `void to_json(writer::object_ref&, const T&)`, or the same with `writer::array_ref&` or `writer::value_ref&` | write |

`U` is any type that the library converts. A `from_json` that cannot convert the value throws `yyjson::bad_cast`. The forms that take a DOM value make the data binding API build a temporary document; see [Write casters that convert C++ values](performance.md#write-casters-that-convert-c-values). See [User-defined casters](rules-casters.md#user-defined-casters) for the rules and examples.

## `yyjson::object_emitter`, `yyjson::array_emitter`

Write object members or array elements from a caster's `to_json`. For example, [emit only the failed checks](custom-conversions.md#write-only-the-failed-checks) from a report.

```cpp
class object_emitter
{
public:
    object_emitter(const object_emitter&) = delete;

    template <typename Key, typename T, typename... Ts>
    void emplace(Key&& key, T&& t, Ts... ts);
    template <typename Key, std::invocable<object_emitter&> Func, typename... Ts>
    void emplace_object(Key&& key, Func&& func, Ts... ts);
    template <typename Key, std::invocable<array_emitter&> Func, typename... Ts>
    void emplace_array(Key&& key, Func&& func, Ts... ts);
    template <typename T, typename... Ts>
    void emplace_members(T&& t, Ts... ts);
};

class array_emitter
{
public:
    array_emitter(const array_emitter&) = delete;

    template <typename T, typename... Ts>
    void emplace_back(T&& t, Ts... ts);
    template <std::invocable<object_emitter&> Func>
    void emplace_back_object(Func&& func);
    template <std::invocable<array_emitter&> Func>
    void emplace_back_array(Func&& func);
};
```

The library constructs the emitter and passes it to `to_json` or to the callback of [`emit_object` or `emit_array`](api-functions.md#emit).

*   `emplace` and `emplace_back` write one member or element, converted by its own caster. `Key` is a type that converts to `const char*`, `std::string` or `std::string_view`.
*   `emplace_object`, `emplace_array`, `emplace_back_object` and `emplace_back_array` write a nested object or array, which `func` fills through the emitter that it is given.
*   While a nested value is in progress, use only its emitter. Appending to the outer emitter throws `std::logic_error` in both direct writes and DOM construction.
*   Let exceptions from an append operation propagate. If your callback catches one and leaves a value unfinished, the writer throws `std::logic_error` instead of returning incomplete JSON.
*   `emplace_members` writes the members of the JSON object that `t` is written as, not nested in a member of its own. `T` is a struct that the default caster writes, a type whose caster writes through `object_emitter`, or a range of key-value pairs; any other type does not compile. It does not check for a key that the object already has.
*   The emitter copies every key and string that it is given, so a caster may emplace a local string. `ts` accepts [`yyjson::copy_string`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object), which changes nothing.

See [Write members with an emitter](rules-casters.md#writing-members-with-an-emitter).

## `yyjson::json_view`

`json_view`, `json_array_view` and `json_object_view` require the [bundled backend or external yyjson 0.12.0 or later](api-build.md#backend-versions).

`from_json` can inspect a JSON value without requiring a DOM, for example to [accept either an array or an object](custom-conversions.md#read-a-host-list-in-two-formats). The view, nested views and their strings are valid **only until the caster returns**. Copy any text you need to keep.

```cpp
class json_view
{
public:
    bool is_null() const noexcept;    // also is_true, is_false, is_bool, is_uint, is_sint, is_int,
                                      // is_real, is_num, is_string, is_array, is_object, is_container
    std::optional<std::nullptr_t> as_null() const noexcept;
    std::optional<bool> as_bool() const noexcept;
    std::optional<std::uint64_t> as_uint() const;
    std::optional<std::int64_t> as_sint() const;
    std::optional<std::int64_t> as_int() const;
    std::optional<double> as_real() const;
    std::optional<double> as_num() const;
    std::optional<std::string_view> as_string() const;
    std::optional<json_array_view> as_array() const;
    std::optional<json_object_view> as_object() const;
    template <typename U>
    U cast() const;
    template <typename U, typename Policy, typename... Policies>
    U cast(Policy, Policies...) const;
};
```

`json_view` has the reading functions of [`yyjson::reader::value`](api-dom.md#yyjsonreadervalue): `is_*`, `as_*` and `cast<U>()`. `cast<yyjson::json_array_view>()` and `cast<yyjson::json_object_view>()` check the JSON kind and return a view of the same value. On a mismatch, they throw `bad_cast` with `kind() == error_kind::type`. For example, casting an array to `json_object_view` gives `expected an object, got an array`. The corresponding `as_array()` and `as_object()` return `std::nullopt` on a mismatch.

The policy overload adds [read policies](api-options.md#read-policies) to those already in effect for the enclosing read.

### `json_array_view` and `json_object_view`

Both container views support iteration, `size()`, `empty()`, `operator[]` and `cast<U>()`. The object view also has `find(key)` and `contains(key)`. `operator[]` throws `std::out_of_range` for a missing key or an out-of-bounds index. This differs from [DOM array indexing](api-dom.md#array-operations), which is unchecked. See [Read a JSON value in a caster](rules-casters.md#reading-a-json-value-in-a-caster).

!!! note
    These views require the bundled backend or external yyjson 0.12.0 or later.
