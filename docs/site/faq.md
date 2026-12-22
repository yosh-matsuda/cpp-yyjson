# FAQ

[Troubleshooting by error message](troubleshooting.md) · [Behavior changes by version](upgrading.md#upgrading-across-releases) · [Working examples by task](how-to.md)

## Reading

### What happens to unknown, missing or repeated keys?

For an ordinary struct, `read<T>` handles each case separately:

| Input | Default behavior | To change it |
| --- | --- | --- |
| An unknown key | The reader ignores it. | [Keep it with `yyjson::extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) or [reject it](unknown-keys-and-values.md#reject-unknown-keys). |
| A missing key | The field keeps its value in `T()`, including any member initializer. | [Require the key](validation-and-errors.md#require-one-field) with `yyjson::required` or [declare a default](field-names-and-defaults.md#supply-a-default-for-a-missing-key). |
| A [repeated key](validation.md#repeated-keys) | The field gets one of the values. Neither the first nor the last is guaranteed. | Pass `yyjson::reject_duplicates` to the read. |

[Read policies](rules-policies.md#read-policies) can apply to the entire read. If you need to inspect every occurrence of a key, iterate over a [DOM object](dom.md) before converting it.

### Why does `yyjson::strict` still accept unknown keys?

An older reader can use `strict` and still accept fields added by a newer writer. `strict` combines three checks:

*   `reject_missing_keys` rejects a missing key if the field has no default. A `std::optional` field has a default. For `int port = 80`, the initializer alone does not count as a [declared default](field-names-and-defaults.md#supply-a-default-for-a-missing-key).
*   `reject_null_as_missing` rejects `null` in a `std::optional` field when the reader would otherwise treat the key as missing.
*   `reject_duplicates` rejects duplicates.

To reject unknown keys too, call [`yyjson::read<T>(text, yyjson::strict, yyjson::reject_unknown_keys)`](direct-read-write.md#reject-unexpected-input) or [close a particular struct](validation.md#closed-structs) with `yyjson::additional_properties(false)`.

### How do I distinguish a missing key from `null`? { #how-can-i-tell-a-missing-key-from-null }

Use [`std::optional<yyjson::nullable<int>>`](field-names-and-defaults.md#preserve-an-explicit-null) without an initializer. The outer optional records whether the key was present. The inner `nullable` records whether it held a number.

| Input to `read<T>` | State of `limit` | Output of `write` |
| --- | --- | --- |
| `{}` | Empty optional | `{}` |
| `{"limit":null}` | Engaged optional holding an empty `nullable` | `{"limit":null}` |
| `{"limit":0}` | Engaged optional holding the number `0` | `{"limit":0}` |

`std::optional<std::variant<std::monostate, int>>` works the same way, with `std::monostate` representing `null`. By contrast, a plain `std::optional<int>` field normally [treats `null` as missing](validation.md#null-in-a-stdoptional). A `std::shared_ptr<int>` or `std::variant<std::monostate, int>` alone also gives the same result for both inputs unless initialized otherwise.

In a [merge patch](direct-read-write.md#replace-or-patch), omission keeps the current value and `null` resets this optional field.

### Why does `std::variant<int, double>` read `2.0` as `int`?

Both alternatives accept `2.0` because it has no fractional part. The [first matching numeric alternative](rules-variants.md#untagged-variants) wins. Put `double` first if you always want a `double`. To let the sender choose, put the variant in a field and use an [adjacent tag](recursive-and-variant-types.md#read-a-tag-beside-the-payload), as in `{"type":"real","value":2.0}`. An internal tag needs an object and cannot go inside a number.

### Can I reject input that matches two alternatives?

Use [`one_of_variant`](recursive-and-variant-types.md#choose-between-untagged-alternatives) when the alternatives overlap but each can also match alone. The library [rejects some combinations at compile time](rules-variants.md#when-the-compiler-can-rule-out-a-unique-match). For example, `one_of_variant<int, double>` cannot select `int` alone because `double` accepts every `int`. If two events have identical fields but different meanings, give them a tag [inside the object](cpp-type-conversions.md#select-a-variant-by-a-tag) or [next to the payload](recursive-and-variant-types.md#read-a-tag-beside-the-payload).

### Why does a date pass schema validation but fail a read?

The exported `format` keyword describes the date, but many validators do not enforce it by default. [`format_assertion("date")`](validation-recipes.md#reject-an-invalid-calendar-date) checks the calendar during a C++ read. See [which rules another validator can enforce](schema-export.md#check-what-another-validator-will-enforce).

### Why can't I read `0` or `1` as `bool`?

`bool` accepts JSON `true` and `false`. Likewise, `std::string` accepts a string, not a number. Check the [conversion rules](conversions.md#type-conversion-table) or [write a translator](caster.md) to accept a different representation.

## Writing

### In what order does `write` emit keys? { #in-what-order-does-write-emit-object-keys }

Struct fields follow declaration order. `std::map` follows its key ordering and `std::unordered_map` follows its iteration order, which can vary between implementations. For the same ordinary struct, `yyjson::write(t)` and `yyjson::value(t).write()` produce the same text. If your tests compare text and need a predictable map order, use `std::map`.

### How are floating-point numbers written?

The writer uses the shortest digits that round-trip to the same `double` or `float`. For example, `1.0` keeps its `.0` and `0.1f` becomes `0.1`. NaN and infinity are not JSON numbers. Writing them throws `yyjson::write_error` unless you [choose a write flag](files-and-formats.md#read-and-write-nan-and-infinity).

## Lifetimes and threads

### Which values keep the document alive?

`yyjson::reader::value`, `yyjson::reader::array` and `yyjson::reader::object` own their document. Copies share it. The mutable `yyjson::value`, `yyjson::array` and `yyjson::object` also share their document on copy, so edits through a copy affect the original.

Keep the owner alive while using a reference such as the `const_object_ref` from `doc.as_object()` on an lvalue. A `std::string_view` into the document does not own its characters either. See [Lifetimes](api-lifetimes.md#lifetimes) for examples and allocator requirements.

### Can I read a struct with `std::string_view` fields?

Use `std::string` with `read<T>`, `read_into` and `merge_into`. They can release temporary documents or unescaped text before returning, so they reject ordinary fields of type `std::string_view` or `const char*` at compile time. Keeping the input string alive is not enough. For custom ranges and annotated maps, check the [limits of the ownership check](api-concepts.md#limits-of-the-ownership-check) even if the read compiles.

You can still write a struct with borrowed fields. To borrow strings on read, [parse a DOM document](dom.md) and call `doc.cast<T>()`. Keep `doc` alive for as long as you use those fields.

### Why did a string in a mutable value change?

The [mutable DOM](api-lifetimes.md#strings-that-a-mutable-document-is-built-from) can borrow strings and keys. Changing the original characters changes the output; reallocating or destroying the source can leave a dangling pointer. Pass `yyjson::copy_string` when building the value to copy the characters. An rvalue `std::string` is already copied. If you only need the text, `yyjson::write(t)` writes it immediately and returns an owning `yyjson::json_string`.

### Can several threads use cpp-yyjson at once?

Yes. Independent calls to `read`, `read<T>`, `write` and `cast` can run concurrently. To read one immutable document, give each thread a cheap copy of its `yyjson::reader::value`.

Do not access a mutable document while another thread modifies it. Copies share the same document. Give each thread its own allocator: yyjson's allocators are not thread-safe.

## Errors and builds

### Why won't my type compile?

Look for `cannot_be_read` or `cannot_be_written` in the deleted overload. `diagnostic::field` names the C++ member. [Check each direction](validation-and-errors.md#check-a-type-at-compile-time) with `yyjson::readable<T>` and `yyjson::writable<T>`, then [match the compiler message to a fix](troubleshooting.md#compiler-messages).

### Can I use cpp-yyjson without exceptions?

No. Enable exceptions and remove `-fno-exceptions`. `yyjson::read_error`, `yyjson::bad_cast` and `yyjson::write_error` derive from `std::runtime_error`. Other [possible exceptions](rules-errors.md#error-reporting-and-diagnostics) include `std::invalid_argument`, `std::logic_error`, `std::out_of_range`, `std::bad_alloc` and `std::format_error`. To return error codes, [catch specific exceptions](validation-and-errors.md#distinguish-syntax-errors-from-type-errors) in a wrapper and handle `std::exception` as a fallback.

### Is cpp-yyjson header-only?

No. The C++ interface consists of `cpp_yyjson.hpp` and the bundled `cpp_yyjson/field_reflection.hpp`, plus `cpp_yyjson_schema.hpp` for JSON Schema output. By default, CMake compiles `src/yyjson_simd.c` into a static library. [Link `cpp_yyjson::cpp_yyjson`](installation.md#add-the-library-to-cmake) for both the headers and the backend.

### Can I use my project's yyjson?

Yes. [Configure the source build](installation.md#use-an-existing-yyjson) with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`. As a subproject, cpp-yyjson uses an existing `yyjson` target or looks for the package. An installed cpp-yyjson package already has its backend selected.

External yyjson 0.6.0 or later works. The bundled backend is faster. With external versions before 0.12.0, `read<T>` and `write` also build an intermediate document. Check [which build options require the bundled backend](api-build.md#options-with-an-external-yyjson).

## Limitations

| What cpp-yyjson does not do | What to use instead |
| --- | --- |
| Read or write files for you | [Read the file into a string](files-and-formats.md#read-a-json-file-into-a-struct) or [write the result to a stream](files-and-formats.md#write-json-to-a-file). |
| Read JSON Lines or a stream of values in one call | [Read one record at a time](files-and-formats.md#read-json-lines). |
| Provide `operator<<` for JSON values | [Print a DOM value](explore-and-edit-json.md#print-a-dom-value) with `write()` or `std::format`. |
| Look up a value by JSON Pointer | [Read selected fields](unknown-keys-and-values.md#read-selected-fields) or [use `find` and `operator[]`](explore-and-edit-json.md#choose-a-lookup) one level at a time. |
| Rename all keys by one rule | [Rename each field](field-names-and-defaults.md#map-snake_case-to-camelcase). |
| Return error codes instead of throwing | [Catch exceptions](#can-i-use-cpp-yyjson-without-exceptions) and return your own codes. |
| Report every invalid value in a single call | A read or `yyjson::validate` reports one failure. [Check its path](validation-and-errors.md#locate-a-bad-value); another failure may occur earlier in the input. |
| Load a JSON Schema to validate input at run time | [Generate C++ types](schema-codegen.md) from a supported schema before compiling, or [declare constraints](validation-and-errors.md#limit-string-lengths-and-numeric-ranges) in `yyjson::annotations<T>`. |
| Supply a regular expression engine for `yyjson::pattern` | Specialize [`yyjson::pattern_matcher<>`](rules-formats.md#pattern-matcher) with an engine such as `std::regex`. |
| Convert `std::chrono` time points or write durations automatically | Use a [translator](rules-casters.md#translator) to choose the representation and unit, for example [seconds since the epoch](cpp-type-conversions.md#convert-a-time-point-to-seconds). |
| Automatically map raw pointers or private fields | Consider [smart pointers or an optional](conversions.md#types-that-do-not-convert), or [translate a class with private members](cpp-type-conversions.md#convert-a-class-with-private-members). |
