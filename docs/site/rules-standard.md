# Standard library types

In addition to [strings, ranges, maps and sets](conversions.md#type-conversion-table), the library has casters for these types:

*   `std::optional`
*   `std::shared_ptr`
*   `std::unique_ptr`, with the default deleter and not of an array
*   `std::indirect` of C++26, and `yyjson::indirect` of the library for C++20. See [Fields of the enclosing type](rules-recursive.md#fields-of-the-type-that-holds-them)
*   `std::variant`
*   `std::tuple`-like
*   `std::vector<bool>` (specialized)

A `std::optional` field of a struct marks a key that may be absent:

*   A field that holds no value is left out when the struct is written. Elsewhere, an empty `std::optional` is written as null. Examples are an element of an array, a value of a map and the root.
*   When the key is missing, `yyjson::read<T>` and `read_into` leave the field at its value in `T()`. `merge_into` keeps the value that the field has. [Default values and required keys](rules-fields.md#default-values-and-required-keys) gives the other fields whose keys may be left out.
*   `yyjson::read<T>` and `read_into` read JSON null in a `std::optional<U>` field as a missing key, unless `U` reads null. Examples of such a `U` are `std::shared_ptr`, `std::unique_ptr`, a `std::variant` with `std::monostate`, `yyjson::value` and another `std::optional`. The field then holds the value that `U` reads from null, as `explicit_limit` below does. This type tells a null from a missing key. [`null` in a `std::optional`](validation.md#null-in-a-stdoptional) gives the full rule.
*   When the JSON gives null, `merge_into` sets the field to its value in `T()`, for every `U`. It does the same for a field of any other type, such as `int` or `std::string`.

Outside a field of a struct, `std::optional<U>` reads JSON null as `std::nullopt`. This applies at the root, in an element of an array, in a value of a map and with `cast<std::optional<U>>`. The rule holds also for a `U` that reads null, such as a `std::variant` with `std::monostate`. Only a `U` of `std::shared_ptr` or `std::unique_ptr` is different: the optional then holds an empty pointer. The optional reads any other value as `U` does. To keep JSON null as a value of a field, use [`yyjson::nullable<U>`](rules-fields.md#default-values-and-required-keys), `std::shared_ptr`, `std::unique_ptr` or a `std::variant` with `std::monostate`: an empty `nullable`, an empty pointer and `std::monostate` are written as null, and null is read as them.

```cpp
using namespace yyjson;

struct Settings
{
    std::optional<int> timeout;
    std::shared_ptr<int> limit;
    std::optional<std::shared_ptr<int>> explicit_limit;
};

auto settings1 = Settings{};
auto obj1 = object(settings1);
// -> {"limit":null}

auto obj2 = object{{"timeout", nullptr}, {"limit", nullptr}, {"explicit_limit", nullptr}};
auto settings2 = cast<Settings>(obj2);
// -> timeout == std::nullopt
// -> limit == nullptr
// -> explicit_limit.has_value() && *explicit_limit == nullptr

auto ptr_json = value(std::make_shared<int>(3));                          // serialize
// -> 3
auto ptr = cast<std::shared_ptr<int>>(ptr_json);                          // deserialize
// -> std::shared_ptr<int> to 3

using Variant = std::variant<std::monostate, int, std::string>;
auto null_json = value(Variant());                                        // serialize
// -> null
auto null_var = cast<Variant>(null_json);                                 // deserialize
// -> std::monostate()

auto int_json = value(Variant(1));                                        // serialize
// -> 1
auto int_var = cast<Variant>(int_json);                                   // deserialize
// -> 1

auto str_json = value(Variant("a"));                                      // serialize
// -> "a"
auto str_var = cast<Variant>(str_json);                                   // deserialize
// -> "a"
```

A `std::variant` is read by trying its alternatives, as [Untagged variants](rules-variants.md#untagged-variants) describes, or by a member of the JSON object that names the alternative, as a [tagged variant](rules-tags.md#tagged-variants).

A `std::tuple` converts to a JSON array whose elements have different types. A tuple of `std::pair`s of a key and a value converts to a JSON object, with one member for each pair. Reading takes the members in their order and gives each pair the key and the value of its member. It does not compare the keys with the keys of the tuple. The tuple also reads a JSON array of two-element arrays:

```cpp
using namespace yyjson;

auto tpl_arr = std::tuple{nullptr, true, "2", 3.0, std::tuple{4.0, "5", false}};
auto json_arr = array(tpl_arr);                             // serialize
// -> [null,true,"2",3.0,[4.0,"5",false]]
auto tpl_arr2 = cast<decltype(tpl_arr)>(json_arr);          // deserialize
// -> {nullptr, true, "2", 3.0, {4.0, "5", false}}

auto tpl_obj = std::tuple{std::pair{"number", 1.5}, std::pair{"error", nullptr}, std::pair{"text", "abc"}};
auto json_obj = object(tpl_obj);                            // serialize
// -> {"number":1.5,"error":null,"text":"abc"}
auto tpl_obj2 = cast<decltype(tpl_obj)>(json_obj);          // deserialize
// -> {{"number", 1.5}, {"error", nullptr}, {"text", "abc"}}
```

A JSON array or object with more or fewer elements than the tuple throws `yyjson::bad_cast`, as it does for a `std::array`. A single `std::pair<std::string, int>` reads an array. For an object, its `bad_cast::message()` is `expected an array, got an object`.
