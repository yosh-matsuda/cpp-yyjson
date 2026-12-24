# Troubleshooting

If a program throws, start with the **exception type**. If the problem started after an update, [check the changes since your previous release](upgrading.md#upgrading-across-releases).

| Symptom | Where to start |
| --- | --- |
| CMake, include or linker error | [Build failures](#build-failures) |
| Deleted overload, failed constraint or `static_assert` | [Compiler messages](#compiler-messages) |
| `read_error` or `bad_cast` while reading | [JSON input](#reading-json) |
| A read succeeds but a value changes or disappears | [Check the read policy and update operation](#a-read-succeeds-but-fields-disappear-or-change) |
| `write_error`, invalid output or a failed validation | [JSON output](#writing-json) |
| `cpp-yyjson-codegen` is missing, fails or leaves an old header in place | [Code generation](#code-generation) |

For other exceptions, [look up the throwing function](rules-errors.md#error-reporting-and-diagnostics).

## Build failures

| Symptom | What to check |
| --- | --- |
| CMake cannot find `cpp_yyjson` | For [vcpkg](installation.md#vcpkg), configure CMake with the vcpkg toolchain. For a custom installation prefix, set `-DCMAKE_PREFIX_PATH=/path/to/prefix` to the prefix, not its include directory. For a source checkout, [add the project to your build](installation.md#add-the-library-to-cmake). |
| CMake cannot find a C compiler | The default build compiles the bundled yyjson backend. Install a C compiler as well as a [C++20 toolchain](installation.md#requirements). |
| `cpp_yyjson.hpp` is missing or the linker reports undefined `yyjson_…` symbols | Add `target_link_libraries(my_app PRIVATE cpp_yyjson::cpp_yyjson)` after defining your target, replacing `my_app` with its name. An include path alone leaves out the backend. Compare the [Quick start build](quick-start.md#2-build-and-run). |
| CMake cannot find external yyjson | With `CPPYYJSON_USE_BUNDLED_YYJSON=OFF`, [provide the backend](installation.md#use-an-existing-yyjson) before adding cpp-yyjson, point CMake at the yyjson package prefix or switch the option back to `ON`. |
| `FIELD_RFL_STD_REFLECTION is defined by field_reflection.hpp` or `field_reflection.hpp is already included` | One translation unit includes both the bundled and an external field-reflection. [Use the external package](api-build.md#external-field-reflection) for cpp-yyjson too. |
| `file format not recognized` after enabling LTO | With Clang 17 or earlier or MSVC, [enable LTO](api-build.md#link-time-optimization) on every target that links cpp-yyjson. |

## Compiler messages

### A deleted function mentions `cannot_be_read` or `cannot_be_written`

Read the template arguments from the outside in. For example, a `cannot_be_written` diagnostic might contain these nested parts:

1.  `diagnostic::field` names `items`. Look for that **C++ member**, even if you renamed its JSON key.
2.  `diagnostic::element` points to the type inside the container.
3.  Another `field` names `d`, followed by `not_writable<std::chrono::duration<…>>`. A duration can read a count but needs a [caster](caster.md) to write one.

[Check each direction separately](validation-and-errors.md#check-a-type-at-compile-time). For a [time point](cpp-type-conversions.md#convert-a-time-point-to-seconds) or a [class with private fields](cpp-type-conversions.md#convert-a-class-with-private-members), define a translator. If a DOM call reports only an unsatisfied `requires` clause, try `read<T>` or `write` to get the [full diagnostic path](rules-errors.md#compile-errors).

If the class is default-constructible and has public members, [register the fields](cpp-type-conversions.md#register-a-class-with-a-constructor) instead of relying on aggregate reflection. For a reflected member, [check whether the reader can assign to it](api-concepts.md#yyjsonfield_assignable-yyjsonall_fields_castable).

### A `static_assert` mentions a field, a string view or a pattern

| Message refers to | What to change |
| --- | --- |
| An invalid annotation | Check `yyjson::annotations<T>` for conflicting settings such as two renames of one field. [Map the member to one JSON key](field-names-and-defaults.md#rename-a-json-key). |
| `std::string_view` or `const char*` | Use `std::string` for text reads or [keep the document alive and cast from it](faq.md#can-i-read-a-struct-with-stdstring_view-fields). |
| `pattern_matcher` | [Supply a matcher](rules-formats.md#pattern-matcher) before the first use of a type with `yyjson::pattern` or `yyjson::pattern_properties`. This also applies to generated types. |

## JSON input { #reading-json }

### `read_error`: the input could not be parsed

Check `e.code()` first. `yyjson::ReadErrorCode::MemoryAllocation` means an allocation failed. For a syntax error, inspect the line, column and byte offset in `e.what()`. For `unexpected end of data`, check that you read the whole file and closed every string, array and object.

If the producer deliberately sends [comments, trailing commas or JSON5](files-and-formats.md#accept-comments-trailing-commas-or-json5), enable the corresponding read flags. For [JSON Lines](files-and-formats.md#read-json-lines), pass one line per read.

### `bad_cast`: the JSON does not match the C++ type

1.  **Locate the value:** `e.path()` is a JSON Pointer relative to the value you passed in. For example, `/1/port` means `port` in the second array element. In a key, decode `~1` as `/` and `~0` as `~`.
2.  **Check the original text:** When available, `e.position()` gives the line and column (starting at 1) and byte offset `pos` (starting at 0). This distinguishes repeated keys with the same path. A DOM cast has no text position, and [some text reads omit it](rules-errors.md#conversion-errors).
3.  **Compare the value with the expected type:** If `e.message()` says `expected an integer, got a string`, change `"443"` to `443` at that path or [translate the string](caster.md) if the producer cannot change. See the [worked example](validation-and-errors.md#locate-a-bad-value).

For missing keys, duplicates or constraint violations, [look up the diagnostic](validation-and-errors.md#look-up-a-diagnostic). In code, use `e.kind()` and `e.keyword()` rather than parsing `what()`. An empty path normally means the root. A [recursion-limit failure](rules-recursive.md#recursive-types) has neither a path nor a position.

### Missing or changed fields after a successful read { #a-read-succeeds-but-fields-disappear-or-change }

*   **Extra keys disappear:** [capture them with `yyjson::extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) or [reject them explicitly](unknown-keys-and-values.md#reject-unknown-keys). `yyjson::strict` alone permits unknown keys.
*   **A missing field resets:** `read_into` replaces the destination. [Use `merge_into` for a patch](direct-read-write.md#replace-or-patch). If either call throws, the destination is valid but its contents are unspecified. Read a replacement into a new value or apply a patch to an independent copy to preserve the original on failure.
*   **A different occurrence of a key wins:** typed reads do not guarantee which [repeated key](validation.md#repeated-keys) supplies the value. Use `yyjson::reject_duplicates` to detect the conflict.

## JSON output { #writing-json }

### An explicit `null` disappears on write { #missing-null-on-output }

For a normal read, [use an optional of `nullable`](field-names-and-defaults.md#preserve-an-explicit-null) to distinguish a missing key from `null`. In a [merge patch](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry), `null` resets a field or deletes a map entry.

### `write_error`: no JSON was produced

Inspect `e.code()` and `e.what()`. A [`write_error` constructed from a message alone](api-exceptions.md#yyjsonwrite_error) returns `yyjson::WriteErrorCode::Success` from `code()` even though the write failed. For `nan or inf number is not allowed`, [write non-finite numbers as `null`](files-and-formats.md#read-and-write-nan-and-infinity) if that suits the receiver. Also check for [unnamed enum values](cpp-type-conversions.md#map-enums-to-names-or-integers), insufficient buffer space or an [allocation failure](rules-errors.md#error-reporting-and-diagnostics).

To find the NaN or infinity, write the value again with `InfAndNanAsNull` and `with_validation` inside the `catch` block:

```cpp
catch (const yyjson::write_error&)
{
    // throws yyjson::bad_cast: expected a number, got null at /terms/1/c; reading double
    (void)yyjson::write(model, yyjson::WriteFlag::InfAndNanAsNull, yyjson::with_validation);
}
```

`path()` of that `bad_cast` gives the location. Use the second write only for diagnosis:

*   It returns `null` in the JSON when it does not throw.
*   It accepts a number where `null` is valid, such as an element of `std::vector<std::optional<double>>`. It also accepts a number in a `yyjson::value` that allows `null`, and it does not check values given to `yyjson::emit_object` or `yyjson::emit_array`.
*   It reports another constraint violation instead if it finds that first.
*   It calls your casters again.

For `doc.write(buffer, flags)`, [size the buffer](dom-memory.md#write-into-an-existing-buffer) with `doc.write_max_memory_usage(flags)`. A buffer that fits the final text may still lack space for the writer's temporary data.

For a [positional struct](rules-fields.md#a-struct-as-a-json-array), look for an empty `std::optional` before a later value. Omitting that position would shift the remaining elements. Supply the missing value or make the omitted positions a trailing sequence.

### The output violates a constraint

Plain `write` does not recheck constraints after you edit a C++ object. Use [`yyjson::write(value, yyjson::with_validation)`](validation-and-errors.md#validate-before-writing) or call `yyjson::validate(value)` separately. Catch `yyjson::bad_cast` for a constraint violation. A [tag or key conflict](api-functions.md#yyjsonvalidate-yyjsonwith_validation) can instead throw `std::invalid_argument`. Check that the tag names the active alternative and that extra keys do not duplicate a field or tag.

### Strings change or the text is no longer valid

For a mutable document, [copy borrowed keys and strings](faq.md#why-did-a-string-in-a-mutable-value-change) with `yyjson::copy_string`. For serialized output, keep the `yyjson::json_string` returned by `write` or copy it to a `std::string`. A `std::string_view` into a temporary result does not extend its lifetime.

## Code generation

### `cpp-yyjson-codegen` is missing

The CLI is optional. With [vcpkg](installation.md#vcpkg), select the `codegen` feature. Look for the executable in `tools/cpp-yyjson` under the host triplet directory. For a source build, [enable `CPPYYJSON_BUILD_CODEGEN=ON`](installation.md#generate-c-from-a-schema), then build and install the CLI.

If the CLI is on `PATH`, run `cpp-yyjson-codegen --help` to check which options the executable supports. When cross-compiling, check [how CMake locates the host CLI](schema-cmake.md#generating-a-header-with-cmake).

### The CLI exits without generating a header

Check the [exit status](codegen-cli.md#exit-status) before compiling. Without `-o`, a successful invocation writes the header to standard output. With `-o`, a schema error or promoted warning leaves an existing header unchanged. If you still see the old declarations, check standard error for a path such as `record.json#/properties/port`. It points into the **schema**, not the JSON data.

| Symptom | Next step |
| --- | --- |
| Exit `2`: invalid arguments or file error | Check the [CLI syntax](codegen-cli.md), input path and output permissions. Use one input and keep output paths separate from input files. `--depfile` requires `-o`. For OpenAPI, pass `--input=openapi` and omit `--root-name`. |
| Exit `1`: JSON parse error | The CLI only reads JSON. [Convert YAML with a YAML 1.2 parser](schema-codegen.md#convert-yaml-to-json) first. |
| Exit `1`: `expected an object schema` at the root | Check the [root forms for your dialect](codegen-cli.md#supported-input-and-limits). A standalone `{"type":"string"}` fails even though some string alternatives are supported. For a single JSON string, use `yyjson::read<std::string>(text)` directly. |
| Exit `1`: unsupported schema or unresolved `$ref` | Check the [supported schema forms](schema-codegen.md) and [reference rules](schema-cmake.md#references-to-other-files). For 2020-12 and OpenAPI, resolve relative paths from the referring document's directory and use a file input for external references. For draft-07, [register external resources](schema-input.md#register-draft-07-resources) with `--resource URI FILE`. |
| Exit `1`: `schema nesting exceeds 100 levels` | [Trace the deepest use of the referenced schema](upgrade-26.md#schema-nesting-exceeds-100-levels). Changing the C++ reader's recursion limit does not change the generator's limit. |
| Exit `1`: `closed object excludes an allOf property` | [List the property in every closed operand](schema-diagnostics.md#fix-a-closed-object-in-allof), even if another operand defines its type. |
| Exit `1`: `error [category]` instead of `warning [category]` | Check `--warnings-as-errors` or CMake's `WARNINGS_AS_ERRORS`. [Review the warning](schema-diagnostics.md#read-a-warning) for the selected model. `yyjson::strict` only affects reads at run time. |
