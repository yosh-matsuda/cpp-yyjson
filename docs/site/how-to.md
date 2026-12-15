# How-to guides

To run a C++20 example, replace `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run).

[Symbol index](reference.md) · [Troubleshooting](troubleshooting.md) · [Schemas and code generation](#schemas-and-code-generation)

## Direct Read/Write { #direct-read-write }

*   [Read JSON into a C++ struct and write it back](direct-read-write.md)
*   [Compare direct reads and writes with conversion through the DOM](direct-read-write.md#direct-vs-dom-timing)
*   [Find out when a read needs a temporary document](read-paths.md)
*   [Check which types the writer can serialize directly](api-functions.md#direct-output-and-temporary-documents)

## Updates and memory reuse

*   [Choose between replacing a value and applying a patch](updates-and-memory-reuse.md#replace-or-patch)
*   [Reset a field or delete a map entry with JSON Merge Patch](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry)
*   [Reuse a C++ object when reading many documents](updates-and-memory-reuse.md#reuse-a-c-object)
*   [Reuse the output string across writes](updates-and-memory-reuse.md#reuse-the-output-string)
*   [Reuse a DOM allocator](updates-and-memory-reuse.md#reuse-a-dom-allocator)

## Files and formats

*   [Read a JSON file into a struct](files-and-formats.md#read-a-json-file-into-a-struct)
*   [Write JSON to a file](files-and-formats.md#write-json-to-a-file)
*   [Pretty-print JSON](files-and-formats.md#pretty-print-json)
*   [Write ASCII-only JSON and control escape sequences](files-and-formats.md#write-ascii-only-json)
*   [Read JSON Lines, one record at a time](files-and-formats.md#read-json-lines)
*   [Accept comments, trailing commas or JSON5](files-and-formats.md#accept-comments-trailing-commas-or-json5)
*   [Keep all the digits of an integer larger than 64 bits](files-and-formats.md#preserve-integers-larger-than-64-bits)
*   [Read and write NaN and infinity](files-and-formats.md#read-and-write-nan-and-infinity)

## Field names, defaults and null

*   [Use a different JSON key for a C++ member](field-names-and-defaults.md#rename-a-json-key)
*   [Handle `snake_case` and `camelCase`](field-names-and-defaults.md#map-snake_case-to-camelcase) by renaming individual fields
*   [Skip a member on both read and write](field-names-and-defaults.md#skip-a-member)
*   [Supply a default when a key is missing](field-names-and-defaults.md#supply-a-default-for-a-missing-key)
*   [Use a default for JSON input that differs from the C++ initializer](field-names-and-defaults.md#use-a-different-default-for-json-input)
*   [Omit an empty `std::optional` field from the output](field-names-and-defaults.md#omit-an-empty-optional-field)
*   [Distinguish a missing key from an explicit `null`](field-names-and-defaults.md#preserve-an-explicit-null) or [compare how field declarations affect the result](field-names-and-defaults.md#compare-missing-keys-and-null)

## Unknown keys and values

*   [Read only the fields you need and ignore the rest](unknown-keys-and-values.md#read-selected-fields) or [compare ignoring, keeping and rejecting keys](unknown-keys-and-values.md#ignore-keep-or-reject-extra-keys)
*   [Keep unknown keys alongside struct members with `extra_keys`](unknown-keys-and-values.md#keep-unknown-keys)
*   [Accept extension keys with a specific prefix](unknown-keys-and-values.md#accept-keys-with-a-prefix)
*   [Reject unknown keys, even in nested objects](unknown-keys-and-values.md#reject-unknown-keys)
*   [Read an object with arbitrary keys into a map](unknown-keys-and-values.md#read-arbitrary-keys-into-a-map)
*   [Keep a field as JSON when its shape varies](unknown-keys-and-values.md#keep-a-field-as-json)
*   [Convert a JSON field to a vector without replacing the original array](unknown-keys-and-values.md#convert-an-array-to-a-vector)

## Validation and errors

*   [Reject missing or duplicate keys](validation-and-errors.md#reject-missing-or-duplicate-keys)
*   [Mark a specific field as required](validation-and-errors.md#require-one-field)
*   [Limit string lengths and numeric ranges](validation-and-errors.md#limit-string-lengths-and-numeric-ranges)
*   [Validate a C++ object before writing it](validation-and-errors.md#validate-before-writing)
*   [Tell malformed JSON from a type mismatch](validation-and-errors.md#distinguish-syntax-errors-from-type-errors) or [look up a diagnostic](validation-and-errors.md#look-up-a-diagnostic)
*   [Find the path, line and column of a bad value](validation-and-errors.md#locate-a-bad-value)
*   [Check at compile time whether a type can be read or written](validation-and-errors.md#check-a-type-at-compile-time)

## Conditional and custom validation

*   [Require a field only when another field is true](validation-recipes.md#require-a-field-when-another-field-is-true)
*   [Set limits on the number of array elements that match a condition](validation-recipes.md#count-matching-array-elements)
*   [Check both the input and the value returned by a caster](validation-recipes.md#check-the-input-array-and-the-converted-value)
*   [Reject invalid calendar dates rather than just describing the format](validation-recipes.md#reject-an-invalid-calendar-date)

## Type conversions between C++ and JSON { #c-type-conversions }

*   [Choose between the default conversion, annotations and a caster](cpp-type-conversions.md#choose-a-conversion)
*   [Read and write nested structs and containers](cpp-type-conversions.md#read-and-write-nested-structs)
*   [Map enum values to names or integers](cpp-type-conversions.md#map-enums-to-names-or-integers)
*   [Select a `std::variant` alternative by an internal tag](cpp-type-conversions.md#select-a-variant-by-a-tag)
*   [Represent a struct as an array or a string](cpp-type-conversions.md#represent-a-struct-as-an-array-or-a-string)
*   [Read a fixed prefix followed by a variable number of array elements](cpp-type-conversions.md#collect-trailing-array-elements)
*   [Register a class with a constructor and public fields](cpp-type-conversions.md#register-a-class-with-a-constructor)
*   [Convert a class with private members](cpp-type-conversions.md#convert-a-class-with-private-members)
*   [Convert a `std::chrono` time point to seconds since the epoch](cpp-type-conversions.md#convert-a-time-point-to-seconds)
*   [Write a caster for a type](caster.md) or [customize just one field](cpp-type-conversions.md#customize-just-one-field)

## Recursive and variant types

*   [Copy a recursive structure without sharing child nodes](recursive-and-variant-types.md#copy-a-chain-of-fallbacks)
*   [Select a variant when the tag is next to the payload](recursive-and-variant-types.md#read-a-tag-beside-the-payload)
*   [Choose the first matching type or reject ambiguous input](recursive-and-variant-types.md#choose-between-untagged-alternatives)

## Custom reads and writes

*   [Process array elements without storing them in a C++ container](custom-conversions.md#total-an-array-without-keeping-its-elements)
*   [Read multiple JSON formats into one C++ type with a caster](custom-conversions.md#read-a-host-list-in-two-formats)
*   [Write selected elements without building an intermediate container](custom-conversions.md#write-only-the-failed-checks)

## Explore and edit JSON

*   [Look up a key and check the type of its value](explore-and-edit-json.md#look-up-a-key)
*   [Dispatch on the type of a JSON value with `inspect`](explore-and-edit-json.md#handle-several-kinds-of-json-value)
*   [Share a lookup helper between parsed and editable objects](api-concepts.md#yyjsonjson_value-yyjsonjson_object-yyjsonjson_array)
*   [Walk every value in a document](explore-and-edit-json.md#walk-every-value)
*   [Edit a copy while keeping the original document](explore-and-edit-json.md#edit-an-independent-copy)
*   [Add, change or remove an object member](explore-and-edit-json.md#add-change-or-remove-a-member)
*   [Build JSON without defining a struct](explore-and-edit-json.md#build-json-without-a-struct)
*   [Compare two JSON values regardless of object key order](explore-and-edit-json.md#compare-two-json-values)
*   [Print a DOM value with `write()` or `std::format`](explore-and-edit-json.md#print-a-dom-value)

## DOM buffers and allocators

*   [Serialize a document into an existing buffer](dom-memory.md#write-into-an-existing-buffer)
*   [Parse in place when the input buffer is disposable](dom-memory.md#parse-in-situ)
*   [Choose between an inline pool, a heap pool and a growing allocator](dom-memory.md#choose-a-dom-allocator)

## Schemas and code generation

The JSON your program accepts can differ from the JSON it sends. [Compare the two schemas for one type](schema-overview.md#read-or-write).

*   [Export JSON Schema from a C++ type](schema-export.md)
*   [Keep a public schema name stable across C++ renames](schema-export.md#keep-a-public-schema-name-stable)
*   [Check which constraints another validator will enforce](schema-export.md#check-what-another-validator-will-enforce)
*   [Build OpenAPI 3.1 components from C++ types](schema-export.md#build-openapi-31-components)
*   [Generate C++ types from JSON Schema 2020-12 or draft-07](schema-codegen.md#json-schema-input)
*   [Generate C++ types from OpenAPI 3.0 or 3.1 component schemas](schema-codegen.md#openapi-component-schemas)
*   [Convert YAML to JSON before generation](schema-codegen.md#convert-yaml-to-json)
*   [Regenerate a header when a referenced schema changes](schema-codegen.md#generate-the-header-with-cmake)
*   [Choose a read or write model for optional fields with defaults](schema-codegen.md#choose-a-read-or-write-model)
*   [Make selected code generator warnings fail the build](schema-diagnostics.md#fail-the-build-on-selected-warnings)
*   [Combine object schemas into one struct with `allOf`](schema-input.md#object-products-in-json-schema)
*   [Select schema alternatives by required keys](schema-codegen.md#select-alternatives-by-required-keys)
*   [Check a string against `oneOf` or `anyOf` alternatives](schema-codegen.md#check-alternatives-on-one-string)

---

For questions about behavior, see the [FAQ](faq.md), [limitations](faq.md#limitations) and [troubleshooting guide](troubleshooting.md).
