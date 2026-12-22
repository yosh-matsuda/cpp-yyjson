# Symbol index

Follow a symbol to its signature and behavior. For worked examples, see the [how-to guides](how-to.md). For a specific C++ type or JSON Schema keyword, use the [conversion table](conversions.md#type-conversion-table) or the [keyword tables](rules-keywords.md).

## Namespaces

Names below are relative to `yyjson::` unless otherwise noted. Include `cpp_yyjson.hpp` for data binding and the DOM, or `cpp_yyjson_schema.hpp` for schema export. `reader::` contains the immutable DOM classes. The mutable classes in `writer::` also have aliases `yyjson::value`, `yyjson::array` and `yyjson::object`.

## Functions

| Operation | Symbol | Example |
| --- | --- | --- |
| Parse into a new C++ value | [`read<T>`](api-functions.md#yyjsonreadt) | [Nested configuration](direct-read-write.md) |
| Replace or patch an existing value | [`read_into`, `merge_into`](api-functions.md#yyjsonread_into-yyjsonmerge_into) | [Updates and reuse](updates-and-memory-reuse.md) |
| Serialize a C++ value | [`write`](api-functions.md#yyjsonwrite) | [Reuse the output string](updates-and-memory-reuse.md#reuse-the-output-string) |
| Build an object or array with a callback | [`emit_object`, `emit_array`](api-functions.md#emit) | [Filter scores](api-functions.md#emit) |
| Send JSON to a callback in chunks | [`write_to`](api-functions.md#yyjsonwrite_to) | [Write to a file](api-functions.md#write-to-a-file) |
| Check output constraints | [`validate`, `with_validation`](api-functions.md#yyjsonvalidate-yyjsonwith_validation) | [Validate before writing](validation-and-errors.md#validate-before-writing) |
| Parse into an immutable document | [`read`](api-dom-functions.md#yyjsonread) | [Look up a key](explore-and-edit-json.md#look-up-a-key) |
| Convert a JSON value | [`cast<T>`](api-dom-functions.md#yyjsoncast) | [Partial conversion](mixed.md) |
| Generate a schema | [`json_schema<T>`](api-schema.md#yyjsonjson_schema-yyjsonschema_options) | [Read and write schemas](schema-export.md) |
| Collect named schemas | [`schema_collection`, `add<T>`, `build`, `schema<T>`, `schemas`](api-schema.md#yyjsonschema_collection) | [OpenAPI components](schema-export.md#build-openapi-31-components) |

## DOM classes

| Kind | Immutable | Mutable |
| --- | --- | --- |
| Value | [`reader::value`, `reader::value_variant`, `inspect`, `as_*`, `is_*`](api-dom.md#yyjsonreadervalue) | [`value`](api-mutable.md#yyjsonvalue) |
| Array | [`reader::array`, `reader::const_array_ref`](api-dom.md#yyjsonreaderarray-yyjsonreaderconst_array_ref) | [`array`, `emplace_back`, `emplace_front`](api-mutable.md#yyjsonarray) |
| Object | [`reader::object`, `reader::const_object_ref`, `find`, `contains`](api-dom.md#yyjsonreaderobject-yyjsonreaderconst_object_ref) | [`object`, `emplace`, `try_emplace`, `erase`](api-mutable.md#yyjsonobject) |
| Borrowed nodes | [`reader::const_value_ref`](api-references.md#reference-classes) | [`writer::value_ref`, `writer::array_ref`, `writer::object_ref`](api-references.md#reference-classes) |
| Read-only views of mutable nodes | Not applicable | [`writer::const_value_ref`, `writer::const_array_ref`, `writer::const_object_ref`](api-references.md#reference-classes) |

*   Output: [`write`, `write_max_memory_usage`](api-dom.md#writing-into-a-buffer), [`json_string`, `key_string`](api-references.md#yyjsonjson_string-yyjsonkey_string), [`std::format`](api-references.md#stdformat-support).
*   Construction: [`key_value_pair`](api-mutable.md#yyjsonobject), [`copy_string`, `empty_array`, `empty_object`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object), [copying a parsed value](api-references.md#conversion-from-immutable-to-mutable), [inserting a node twice](api-references.md#inserting-the-same-value-more-than-once).
*   Comparison: [`operator==`, `operator!=`](api-references.md#comparison).

## Options

| Scope | Names |
| --- | --- |
| [`ReadFlag`](api-options.md#yyjsonreadflag) | `NoFlag`, `ReadInsitu`, `NumberAsRaw`, `BignumAsRaw`, `AllowInvalidUnicode`, `AllowInfAndNan`, `AllowBom` |
| [Extended input syntax](api-options.md#flags-of-yyjsonreadt) | `ReadFlag::Json5`, `AllowComments`, `AllowTrailingCommas`, `AllowExtNumber`, `AllowExtEscape`, `AllowExtWhitespace`, `AllowSingleQuotedStr`, `AllowUnquotedKey` |
| [`WriteFlag`](api-options.md#yyjsonwriteflag) | `NoFlag`, `Pretty`, `PrettyTwoSpaces`, `NewlineAtEnd`, `EscapeUnicode`, `EscapeSlashes`, `LowercaseHex`, `AllowInvalidUnicode`, `AllowInfAndNan`, `InfAndNanAsNull` |
| [Floating-point output](api-options.md#choose-the-output-format) | `write_fp_to_fixed(n)`, `WriteFlag::FpToFloat` |
| [Read policies](api-options.md#read-policies) | `strict`, `reject_unknown_keys`, `reject_missing_keys`, `reject_null_as_missing`, `reject_duplicates` |
| [Write tags](api-functions.md#yyjsonvalidate-yyjsonwith_validation) | [`emit_defaults`](api-annotations.md#yyjsonemit_defaults), `with_validation` |
| [Schema generation](api-schema.md#yyjsonjson_schema-yyjsonschema_options) | `write_direction`, `json_schema_2020_12`, `openapi_3_1`, `schema_options::id`, `schema_options::ref_prefix`, [`schema_collection::options::ref_prefix`](api-schema.md#yyjsonschema_collection) |

## Annotations

*   Registration: [`annotations<T>`, `annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate), [`VISITABLE_STRUCT`](api-constraints.md#visitable_struct).
*   Members and keys: [`field`](api-annotations.md#yyjsonfield), [`property`](api-annotations.md#yyjsonproperty), [`rename`](api-annotations.md#yyjsonrename), [`skip`](api-annotations.md#yyjsonskip), [`extra_keys`](api-annotations.md#yyjsonextra_keys), [`pattern_properties`](api-annotations.md#yyjsonpattern_properties).
*   Map keys: [`decimal_keys`, `key_caster<C>`, `from_key`, `to_key`](api-annotations.md#map-keys).
*   Representation: [`transparent`](api-annotations.md#yyjsontransparent), [`as_array`, `extra_items`, `items(false)`](api-annotations.md#yyjsonas_array-yyjsonextra_items).
*   Presence and defaults: [`required`](api-annotations.md#yyjsonrequired), [`default_`, `default_from`](api-annotations.md#yyjsondefault_-yyjsondefault_from), [`emit_defaults`](api-annotations.md#yyjsonemit_defaults).
*   Variants and enums: [`internal_tag`, `adjacent_tag`](api-annotations.md#yyjsoninternal_tag-yyjsonadjacent_tag), [`enumerator`, `enum_format::name`, `integer`, `name_or_integer`](api-annotations.md#yyjsonenum_format-yyjsonenumerator).

## Constraints

| Check | Settings |
| --- | --- |
| Allowed values | [`const_`, `enum_`, `json_text`](api-constraints.md#constraints), [`satisfies`](api-constraints.md#yyjsonsatisfiesf), [`matches<T>`](api-constraints.md#yyjsonmatchest) |
| Numbers | [`minimum`, `maximum`, `exclusive_minimum`, `exclusive_maximum`, `multiple_of`](api-constraints.md#constraints) |
| Strings | [`min_length`, `max_length`, `pattern`, `format`, `format_assertion`](api-constraints.md#constraints), [`pattern_matcher<>`, `format_checker<>`](api-constraints.md#yyjsonpattern_matcher-yyjsonformat_checker) |
| Arrays | [`min_items`, `max_items`, `items`, `prefix_items`, `unique_items`, `contains`, `min_contains`, `max_contains`](api-constraints.md#constraints-of-elements) |
| Objects | [`min_properties`, `max_properties`, `property_names`, `additional_properties`](api-constraints.md#constraints-of-elements), [`dependent_required`](api-constraints.md#yyjsondependent_required) |
| Conditions | [`not_`, `if_then_else`, `if_`, `then`, `else_`, `all_of`, `any_of`, `one_of`](api-constraints.md#combinators-and-conditions) |

For schema export only: [`title`, `description`, `deprecated`, `read_only`, `write_only`, `examples`](api-constraints.md#schema-metadata) and [`schema`, `schema_extend`, `schema_name`](api-constraints.md#yyjsonschema-yyjsonschema_extend-yyjsonschema_name).

## Casters

Worked examples: [accumulate a total](custom-conversions.md#total-an-array-without-keeping-its-elements), [read two formats](custom-conversions.md#read-a-host-list-in-two-formats) or [filter output](custom-conversions.md#write-only-the-failed-checks).

*   Conversion hooks: [`caster<T>`, `from_json`, `to_json`, `should_omit`](api-casters.md#yyjsoncastert), [`with_caster`](api-utilities.md#yyjsonwith_caster).
*   Input: [`json_view`](api-casters.md#yyjsonjson_view), [`json_array_view`, `json_object_view`](api-casters.md#json_array_view-and-json_object_view), [`array_sink<T>`, `append`](api-casters.md#yyjsonarray_sinkt).
*   Output: [`object_emitter`, `array_emitter`, `emplace_members`](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter).

## Concepts

*   Conversions: [`readable<T>`, `writable<T>`](api-concepts.md#yyjsonreadablet-yyjsonwritablet), [`castable<Json, T>`](api-concepts.md#yyjsoncastablejson-t) and the [limits of the ownership check](api-concepts.md#limits-of-the-ownership-check).
*   DOM parameters: [`json_value`, `json_object`, `json_array`](api-concepts.md#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array) and [`allocator_like`](api-concepts.md#yyjsonallocator_like).
*   Reflected members: [`field_assignable`, `all_fields_castable`](api-concepts.md#yyjsonfield_assignable-yyjsonall_fields_castable).

## Exceptions

*   Parsing and serialization: [`read_error`, `code()`, `ReadErrorCode`](api-exceptions.md#yyjsonread_error), [`write_error`, `code()`, `WriteErrorCode`](api-exceptions.md#yyjsonwrite_error).
*   Conversion and validation: [`bad_cast`, `error_kind`, `text_position`, `kind()`, `path()`, `position()`, `keyword()`, `message()`, `what()`](api-exceptions.md#yyjsonbad_cast). See [how to locate a bad value](validation-and-errors.md#locate-a-bad-value).

## Allocators

[`allocator`](api-allocators.md#yyjsonallocator) holds the backend callbacks. For in-place reads, [`padding_size`](api-dom-functions.md#in-place-parsing) gives the required padding in bytes.

[`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) grows on demand. [`pool_allocator`](api-allocators.md#yyjsonpool_allocator) uses a heap buffer. [`stack_pool_allocator<Byte>`](api-allocators.md#yyjsonstack_pool_allocatorstdsize_t-byte) stores the buffer inline. See [how to reuse a DOM allocator](updates-and-memory-reuse.md#reuse-a-dom-allocator).

## Lifetimes

Check what keeps a [node](api-lifetimes.md#owning-and-reference-classes), [string view](api-lifetimes.md#strings-that-a-document-returns), [borrowed input string](api-lifetimes.md#strings-that-a-mutable-document-is-built-from) or [output buffer](api-lifetimes.md#written-strings-and-allocators) alive. See also [thread safety](faq.md#can-several-threads-use-cpp-yyjson-at-once).

## Utilities

*   Fields: [`nullable<T>`](api-utilities.md#yyjsonnullable) for explicit `null`, [`indirect<T>`](api-utilities.md#yyjsonindirect) for recursive values.
*   Alternatives and visitors: [`any_of_variant`, `alt`](api-utilities.md#yyjsonany_of_variant-yyjsonalt), [`one_of_variant`](api-utilities.md#yyjsonone_of_variant), [`overloaded`](api-utilities.md#yyjsonoverloaded).

## Build configuration

*   [Compiler support](api-build.md#compiler-support), [backend versions: `CPPYYJSON_BACKEND_VERSION_HEX`, `yyjson_required_version`](api-build.md#backend-versions), [external yyjson](api-build.md#options-with-an-external-yyjson), [`cpp_yyjson_enable_lto`](api-build.md#link-time-optimization).
*   [Backend settings](api-build.md#cmake-options): `CPPYYJSON_USE_BUNDLED_YYJSON`, `CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION`, `CPPYYJSON_ENABLE_AVX2`, `CPPYYJSON_READER_DEPTH_LIMIT`, `CPPYYJSON_WRITER_DEPTH_LIMIT`, `CPPYYJSON_RECURSION_DEPTH_LIMIT`, `CPPYYJSON_DISABLE_FILE`, `CPPYYJSON_DISABLE_HUGE_PAGES`.
*   [Build targets](api-build.md#cmake-options): `CPPYYJSON_BUILD_TEST`, `CPPYYJSON_BUILD_BENCH`, `CPPYYJSON_CHECK_CONSUMER_WARNINGS`, `CPPYYJSON_BUILD_CODEGEN`. See [repository build instructions](api-build.md#building-this-repository).
*   Code generation: [CLI options](codegen-cli.md#options), [input limits](codegen-cli.md#supported-input-and-limits), [`cpp_yyjson_generate`](schema-cmake.md).
