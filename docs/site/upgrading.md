# Upgrade from 2.7 to 2.8 { #upgrading-from-27-to-28 }

If you copy the headers by hand or include `<field_reflection.hpp>`, [update your header paths](#field-reflection-header). If you use constraints, [run your validation tests again](#validation): 2.8 rejects some invalid values that 2.7 accepted. If you write [emitter callbacks](#emitters), check for appends to an outer emitter and for caught exceptions. If you write [casters](#casters), check their member names and any `to_json` that takes `yyjson::copy_string`.

## Migration across releases { #upgrading-across-releases }

Start with the row for your current version and follow the table down to 2.8. On the documentation site, **Next** at the bottom of each page follows the same order. Even if you skip 2.4.0, read the 2.4.1 notes to see which changes to range handling were temporary.

| Current version | Read first | What to check |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | Exception handling, variant tags and `null` in patches |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | Stored JSON, borrowed strings, variant selection and custom casters |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | Diagnostic tests, DOM operations and array sinks |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | Side effects in `push_back` |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | Numeric diagnostics and generated string alternatives |
| 2.5.0 | [2.5 → 2.6](upgrade-26.md) | Shared definitions, union defaults and `allOf` |
| 2.6.0 | [2.6 → 2.7](upgrade-27.md) | Generated headers and bundled C names |
| 2.7.0 | [2.7 → 2.8](#field-reflection-header) | Header layout, validation results, emitters and casters |
| 2.8.0 | [2.8.0 → 2.8.1](#upgrading-from-280-to-281) | Setters that run during `read_into` |

## Bundled `field_reflection.hpp` { #field-reflection-header }

The bundled header moved from `field_reflection.hpp` to `cpp_yyjson/field_reflection.hpp`. If you only link `cpp_yyjson::cpp_yyjson` and include `cpp_yyjson.hpp`, you do not need to change your code.

*   **Headers copied by hand:** Copy the `cpp_yyjson` directory next to `cpp_yyjson.hpp`. Delete the old copy of `field_reflection.hpp`.
*   **Installation in the same prefix:** Remove the `field_reflection.hpp` that 2.7 installed. A separate field-reflection package can then install its own header there.
*   **Your code includes `<field_reflection.hpp>`:** Install [field-reflection](https://github.com/yosh-matsuda/field-reflection) 1.2.0 or later. Configure cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF`. Do not include the bundled path directly.

See [External field-reflection](api-build.md#external-field-reflection) for subprojects, installed packages and builds without CMake.

## Validation and `merge_into` { #validation }

These corrections can change whether a call throws `yyjson::bad_cast`, and the `path()` and `keyword()` of the exception. Update any test or stored data that depends on the 2.7 result.

| Your code | In 2.7 | In 2.8 |
| --- | --- | --- |
| `merge_into` patches a map with enum keys, and the patch uses the other spelling of a key, such as `"1"` for `"admin"` | A violated constraint on the merged value could pass, or a valid patch could fail. | The constraint checks the merged entry. |
| `merge_into` checks map values with both `yyjson::satisfies` and a constraint on the JSON, such as `yyjson::min_properties` | If the patch added a key that the map orders before an existing key, the check could combine two different entries. A `std::set`, or a patch that repeats a key, could have the same problem. | Each entry is checked with its own JSON. |
| `validate`, `with_validation` or `merge_into` checks the elements of a map or an array with such a combination inside `yyjson::property`, and the predicate reads a field with `yyjson::skip` | The predicate could see the default instead of the value of the field. | The predicate sees the value of the field. |
| `validate` checks a range that returns key-value pairs by value, such as `std::views::transform` | Different keys could fail as duplicates. The check read destroyed strings. | Only repeated keys fail. |
| `validate` checks a key type of your own that converts to a null `const char*` | The program crashed. | `validate` skips the key. The direct writer still throws `yyjson::write_error`. |

For example, this patch breaks the rule `low <= high` for the `admin` entry. In 2.7, `merge_into` accepted it. In 2.8, it throws `yyjson::bad_cast` at `/roles/1`:

```cpp
enum class Role { admin = 1, guest = 2 };

template <>
inline constexpr auto yyjson::annotations<Role> =
    yyjson::annotate(yyjson::enum_format::name_or_integer);

struct Quota
{
    int low = 0;
    int high = 0;
};
inline constexpr auto ordered = [](const Quota& q) { return q.low <= q.high; };

struct Limits
{
    std::map<Role, Quota> roles;
};

template <>
inline constexpr auto yyjson::annotations<Limits> = yyjson::annotate(
    yyjson::field("roles", yyjson::additional_properties(yyjson::satisfies<ordered>)));

Limits limits{{{Role::admin, {1, 5}}}};
yyjson::merge_into(R"({"roles":{"1":{"high":0}}})", limits);
```

With MSVC, the bundled field-reflection 1.2.0 also finds names of negative enumerators that 2.7 could miss. Such a value can now be read and written by name.

## Emitters { #emitters }

2.8 throws `std::logic_error` for two mistakes that 2.7 could accept, in both direct writes and DOM construction.

**A callback appends to the outer emitter while a nested value is in progress.** In 2.7, `yyjson::value(t)` added the member to the outer object. If the caster of a nested value made the append, `write(t)` could put the member in the nested object instead. Move the append outside the nested value.

**A callback catches an exception from an append operation, then returns or appends a fallback.** In 2.7, `yyjson::value(t)` accepted this, and `write(t)` could return invalid JSON such as `{"t":,"t":"fallback"}`. Rethrow the exception, or convert the value before you append it.

With external yyjson before 0.12.0, `write(t)` in 2.7 behaved like `yyjson::value(t)`. See [Writing members with an emitter](rules-casters.md#writing-members-with-an-emitter).

## Casters { #casters }

Most casters need no change. Check yours for these cases:

| Your caster | In 2.7 | In 2.8 |
| --- | --- | --- |
| `to_json` returns a value by value, and the caster of that value returns a view of it, such as a `std::string_view` | The writer could read freed memory. | The value lives until the writer has read it. |
| `to_json` returns a value and takes `yyjson::copy_string` or a parameter pack, and `yyjson::value` receives a temporary object | `to_json` received `yyjson::copy_string` only if the call passed it. | `to_json` always receives it, because the document must copy the strings of a temporary object. A `to_json` that [fills a JSON value](rules-casters.md#writing-into-a-json-value-in-a-caster) still receives it only from the call. |
| The caster has a member `static constexpr bool skip = true` | The member had no meaning. | Structs [skip every field](rules-casters.md#skipping-every-field-of-a-type) of the type. |
| The caster has a member type `presence_type` | The member had no meaning. | It decides whether the JSON [may leave out a field](rules-casters.md#presence-type) of the type. |

If a caster wraps a `std::optional`, declare `presence_type` to let `yyjson::strict` accept JSON without the key. To avoid a copy of a large member, return [`std::cref`](rules-casters.md#what-to_json-returns) from `to_json`. A `to_json` that returns `const T&` still copies the object.

## Upgrade from 2.8.0 to 2.8.1 { #upgrading-from-280-to-281 }

Most programs need no change. Check your code if an [in-place `from_json`](rules-casters.md#reading-into-an-existing-field) stores the value in another member of the same struct, as a property with a setter does:

*   **Result of `read_into`:** The stored value now stays, as with `read<T>`. In 2.8.0 and earlier, a direct read could reset that member to its default after the caster ran.
*   **Calls of a setter:** For a struct with a field that an in-place `from_json` reads, `read_into` first assigns the fields of `T()`. If the assignment of a property calls its setter, the setter now runs with the default before it runs with the value from the JSON. In 2.8.0, this happened only for some fields.
