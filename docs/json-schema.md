[Documentation](README.md) › JSON Schema

# JSON Schema

`yyjson::json_schema<T>()` writes the [JSON Schema](https://json-schema.org/draft/2020-12) of a C++ type. The read schema describes the JSON that `yyjson::read<T>` reads. The write schema describes the JSON that `yyjson::write` writes. The library makes the schema from the type and its [annotations](conversions.md#annotations). Thus the schema changes together with the code.

In short:

*   The functions are in the header `cpp_yyjson_schema.hpp`, which includes `cpp_yyjson.hpp`.
*   `json_schema<T>()` returns the schema as a [`yyjson::object`](reference.md#yyjsonobject). `write()` gives its text.
*   The default dialect is JSON Schema 2020-12. The tag `yyjson::openapi_3_1` gives the schema objects of OpenAPI 3.1.
*   [`yyjson::schema_collection`](#openapi-and-schema-collections) collects the schemas of more than one type, for example for the `components/schemas` of an OpenAPI document.
*   JSON that is valid against the read schema is read by `read<T>`. JSON that `write` writes for a value that `yyjson::validate` accepts is valid against the write schema. A [short list of exceptions](#exceptions) applies.
*   Both schema directions describe a named `std::monostate` with its adjacent tag and a `null` value.
*   The C++ library writes no other dialect, such as draft-07 or OpenAPI 3.0. The optional [CLI](#generating-types-from-json-schema) reads schemas and generates C++ types.

This page describes:

*   How to [generate a schema](#generating-a-schema), and the [read and write schemas](#read-and-write-schemas)
*   [What the schema guarantees](#what-the-schema-guarantees), and its [exceptions](#exceptions)
*   [Required keys and defaults](#required-keys-and-defaults), and the [names of types](#names-of-types)
*   [Metadata](#metadata), and [declared schemas](#declared-schemas) for what the library cannot derive
*   [Variants](#variants), [casters](#casters) and [`yyjson::matches<T>`](#yyjsonmatchest)
*   [OpenAPI and schema collections](#openapi-and-schema-collections), the [options](#options), the [formats](#formats), the [limits](#limits) and the [errors](#errors)
*   How to generate C++ types from [JSON Schema](#generating-types-from-json-schema) or [OpenAPI](#generating-types-from-openapi) with the optional CLI
*   Which [draft-07 schemas the CLI accepts](#draft-07-input)
*   How to [generate a header at build time](#generating-a-header-with-cmake) from an installed package

## Generating types from JSON Schema

The optional `cpp-yyjson-codegen` CLI reads a supported JSON Schema before you compile your program. Build it with `CPPYYJSON_BUILD_CODEGEN=ON`. The CLI accepts JSON Schema 2020-12 and [draft-07](#draft-07-input). The C++ library does not load a schema at run time.

Save the [closed `allOf` example](#object-products-in-json-schema) as `record.json`. These commands generate separate headers for incoming and outgoing records:

```sh
cpp-yyjson-codegen record.json --namespace incoming --root-name Record --model=read -o incoming.hpp
cpp-yyjson-codegen record.json --namespace outgoing --root-name Record --model=write -o outgoing.hpp
```

Read incoming JSON with `yyjson::read<incoming::Record>(text)`. For output, construct an `outgoing::Record` and call `yyjson::write(record, yyjson::with_validation)`. The read model can apply a schema default to a missing optional field. The write model keeps the field absent until you set it.

## Generating types from OpenAPI

Build the CLI with `CPPYYJSON_BUILD_CODEGEN=ON`. Use `--input=openapi` for an OpenAPI 3.0 or 3.1 JSON document:

```sh
cpp-yyjson-codegen api.json --input=openapi --namespace api --model=read -o api.hpp
```

Each entry in `components/schemas` gives one named type. The CLI generates no HTTP code and no document root. Do not pass `--root-name`. Components can refer to each other with `#/components/schemas/Name`. The CLI rejects unsupported constraints. It does not validate paths or operations. A constrained scalar component has a transparent struct with one field.

The default `--model=read` reads incoming JSON. For values that your application constructs, use `--model=write` and `yyjson::write(value, yyjson::with_validation)`. Neither model selects an HTTP role. In 3.0, a common model permits omission of a required `readOnly` or `writeOnly` property. The diagnostic names the role that needs the key. In 3.1, the generator preserves the access annotation and the `required` list. A discriminator does not change which objects satisfy `anyOf` or `oneOf`. The regenerated schemas omit the discriminator hint.

The CLI generates `std::int64_t` for an integer. An integer schema without `enum` and `const`, and without `minimum` or without `maximum`, also accepts an integer outside `std::int64_t`. Thus such an integer can make a value match two alternatives of the schema, but only one alternative of the type. The CLI reports this case at the `oneOf` keyword.

The CLI looks for an integer without one of the bounds below a property of each alternative. It also checks whether another alternative keeps the value of that property as `yyjson::value` or as a `double`. A `double` keeps such a value if its bounds accept an integer less than -2^63 or at least 2^63. With `enum` or `const`, it keeps such a value if one of its values is such an integer and the bounds accept it. A `required` key separates the two alternatives if the other alternative rejects that key. It also separates them if the other alternative needs another type or another value of `enum` or `const` at it. If no key separates them, the CLI reports `accepts-invalid` for the read and `output-unchecked` for the write. In 3.0, a required `readOnly` or `writeOnly` key does not separate them. The check does not compare the positions of the keys, so it can report a union that no such value reaches.

A number becomes `double`. It can have `minimum`, `maximum`, `exclusiveMinimum` and `exclusiveMaximum` in a property, an array element, a map value and a component. The CLI writes a bound in the range of `std::int64_t` or `std::uint64_t` as an integer, so the read compares an integer token with it exactly. Another bound must have a `double` whose shortest text gives the same decimal value. The read compares an integer token with the exact `double`. Thus that `double` must not be a whole number in the range of `std::int64_t` or `std::uint64_t`. `0.1` and `1e20` are valid bounds. `1.00000000000000001`, `1e400` and `-9223372036854776000` stop generation. The `double` of `-9223372036854776000` is -2^63. Generation also stops if no number satisfies the bounds. The CLI rejects `format` and `multipleOf` on a number. It also rejects a number at the root, and a type list with `integer` and `number`.

A number default becomes the initializer of the field, such as `0.5`. The `double` must keep the decimal value of the default, and it must satisfy the bounds only if the default does. Otherwise the field has no default and the CLI reports `metadata-loss`. For example, `9007199254740993` has no `double` of the same value. The read rejects a number outside the range of `double`, such as `1e400`, in any part of the document. A `double` rounds an integer outside `std::int64_t` and `std::uint64_t`, so a bound can accept an integer that the schema rejects. See [Exceptions](#exceptions).

A schema with only `title`, `description`, `$comment`, `default` and `examples` accepts any JSON value. The CLI gives it the type `yyjson::value`. This rule applies to a property, an array element, a map value and a component. In JSON Schema and OpenAPI 3.1, the schema `true` is the same as `{}`. OpenAPI 3.0 has no `true` schema. The CLI rejects `false`.

If a scalar schema omits `type`, a nonempty `enum` of strings implies `type: string`. The CLI generates `std::string` with `yyjson::enum_` and keeps the values in both schemas. This applies to properties, array elements, map and pattern values, and supported reference targets. In OpenAPI 3.0, `{"enum":["a"],"nullable":true}` accepts only `"a"`. Without an explicit or inferred type, the CLI rejects `nullable: true`. The object requirements for JSON Schema roots and definitions do not change.

The validated write checks each value it emits. For an optional field with `enum: ["a"]` and `default: "bad"`, the CLI reports `schema-quality` and `metadata-loss`. The read model omits the field when its value is `"bad"`. The write model rejects an explicit `"bad"`.

In 2020-12, draft-07 and OpenAPI 3.1, a scalar `const` can also give the type. The CLI infers `string`, `boolean` or `integer` from the constant. An integer must fit in `std::int64_t`. For example, `2e0` gives `integer`, but `2.5` gives no type. Both schemas and the validated write keep the exact integer constant. When reading a JSON number with a decimal point, the library can round it before validation.

For a `yyjson::value` field, the default becomes its initializer, such as `yyjson::read("[1,2]")`. The CLI writes each number of the default in its shortest form. An integer from -2^63 to 2^64-1 stays an integer. Another number must have a `double` whose shortest text gives the same decimal value. A default cannot become an initializer if it holds a duplicate key, another number or more than 100 levels of arrays and objects. Then the field is `std::optional` and the CLI reports `metadata-loss`.

In 3.0, `nullable: true` extends only an explicit `type` in the same schema. An `enum` still applies to `null`. A 3.0 reference ignores siblings of `$ref`. In 3.1, the CLI rejects sibling constraints it cannot represent.

In JSON Schema and OpenAPI 3.1, a property, an array element or a map value can be a union with `null`. This union is `anyOf` or `oneOf` of two schemas, and one of them is `{"type": "null"}`. The CLI then wraps the type of the other schema in `yyjson::nullable`. The other schema must reject `null`, and so must the target of its `$ref`. Thus `anyOf` and `oneOf` give the same type, in either order.

For inline [alternatives on one string](#alternatives-on-one-string) beside `null`, the CLI must be able to convert the alternatives to a string `enum`. In draft-07, this restriction also applies to a `$ref` to those alternatives. In 2020-12, a `$ref` can instead name a transparent struct that keeps the string alternatives.

Beside `anyOf` or `oneOf`, the CLI accepts only `title`, `description`, `$comment`, `default` and `examples`. The null schema can hold only `type` and `$comment`, and the CLI drops its comment. A `$defs` entry and the root cannot have this form. A component of this form becomes a transparent struct with one field, `value`, such as `yyjson::nullable<std::string> value`.

The outer `title`, `description`, `$comment`, `default` and `examples` belong to the field. An array element and a map value lose them, as the rules below say. If the other schema is a scalar, an array or a map, the outer keywords replace its keywords of the same name. The CLI drops the `default` of that schema, because a missing key does not use it. Each dropped or replaced keyword gives `metadata-loss` for both schema directions.

Every type accepts the outer default `null`. In JSON Schema 2020-12 and OpenAPI 3.1, a `$ref` beside `null` accepts no other default. A struct beside `null` accepts no other default either, and the CLI rejects a `default` inside the struct.

A property, an array element, a map value and an alternative can also be `anyOf` or `oneOf` of schemas that accept distinct JSON types. The CLI counts six JSON types: `null`, `boolean`, `object`, `array`, `string` and `number`. An `integer` is a `number`. `anyOf` becomes `yyjson::any_of_variant`, and `oneOf` becomes `yyjson::one_of_variant`. An alternative with settings becomes `yyjson::alt`. For example, `{"anyOf": [{"type": "string", "minLength": 1}, {"type": "integer"}]}` gives `yyjson::any_of_variant<yyjson::alt<std::string, yyjson::min_length(1)>, std::int64_t>`.

An alternative can be a type list with `null` or a 3.0 schema with `nullable: true`. It can also be a union with `null`, another union of this kind or a `$ref`. Each alternative keeps its own title, description, `$comment` and `examples`, as a field of its type does. The CLI drops a `$comment` beside a `$ref` and the `$comment` of an inner union. In a union of distinct JSON types, only the alternative of the JSON type of a value can accept it. `anyOf` and `oneOf` then accept the same values. Each alternative keeps the limits of its C++ type. For example, the union of `integer` and `string` rejects `9223372036854775808`.

Object alternatives can also share a required string tag. Each alternative must generate a struct with `type: object`, either inline or through a supported `$ref`. Each struct must require the same property and give it a different string `const` or single-value string `enum`. OpenAPI 3.0 accepts only `enum` here. A tag that the common model makes optional cannot distinguish the alternatives.

Each generated struct keeps its tag as a `std::string` field. The variant keeps the input keyword, and the read and validated write check the whole branch. An OpenAPI `discriminator` is a hint: the CLI checks its format and reports `metadata-loss` for both schema directions. Its mapping does not select a branch. To accept `null`, put the tagged union beside `{"type":"null"}` in a separate two-branch union. The result is `yyjson::nullable<Variant>`.

Without a separating tag, generation at these inline positions stops at the first repeated JSON type. It also stops at an alternative whose JSON types the CLI cannot find, such as `{}` or a cycle of unions. Beside `anyOf` or `oneOf`, the CLI accepts only `title`, `description`, `$comment`, `default` and `examples`. The field keeps the title, the description and the examples. The CLI drops the outer `$comment` and the `default` of each alternative. It reports `metadata-loss` at each of them for both schema directions. A default that the alternative rejects also gives `schema-quality`. An array element and a map value also lose the outer title, description and examples, as the rules below say.

The outer `default` selects the alternative of its JSON type. Generation stops if no alternative accepts that JSON type. The field holds the default in the selected alternative, such as `yyjson::any_of_variant<std::string, std::int64_t> x{std::in_place_index<1>, 3}`. The CLI rejects an object default and a nonempty array or map default on the union itself. This restriction also applies when the array alternative accepts a nonempty default. Other defaults follow the rules of a field of the selected type. A default that the selected alternative rejects gives `schema-quality`.

A component of this form becomes a transparent struct with one field, `value`. A definition in another file gets the same struct. A JSON Schema root or `$defs` entry accepts an object or [alternatives on one string](#alternatives-on-one-string). In 3.0, the CLI rejects `nullable: true` beside `anyOf` or `oneOf`.

A string can have `minLength` and `maxLength`. The CLI gives them as `yyjson::min_length` and `yyjson::max_length`, which count Unicode code points. The read and the validated write check both bounds. Each bound must be an integer from 0 to 4294967295. If `maxLength` is less than `minLength`, generation stops. Generation also stops if no value of an `enum` satisfies the bounds. A string default outside the bounds gives `schema-quality`. The bounds apply to a property, an array element and a map value.

A string can have `pattern`. The CLI gives it as `yyjson::pattern`, and the read and the validated write check it with the [pattern matcher](validation.md#pattern-matcher) of the program. Thus the program must specialize `yyjson::pattern_matcher<>` before the first read of a type with a pattern. Otherwise the compilation stops with a static assertion. The pattern applies to a property, an array element and a map value. Generation stops for a pattern that is not a string or that holds a NUL character. It also stops for `enum` with `pattern`.

A string can have `const` in JSON Schema 2020-12, draft-07 and OpenAPI 3.1. OpenAPI 3.0 has no `const`, and the CLI rejects it there. The CLI gives the constant as `yyjson::const_`, and the read and the validated write accept only that string. The constant applies to a property, an array element and a map value. Generation stops for a constant that is not a string or that holds a NUL character. It also stops for `const` with `enum`, `format` or `pattern`. If the constant is outside the length bounds, generation stops unless the field accepts `null`. A type list with `null`, such as `["string", "null"]`, keeps the constant, so the field rejects `null`. In a [union with `null`](#generating-types-from-openapi), the CLI gives `yyjson::enum_` with the constant and `nullptr`, so the field also accepts `null`. A default that the field rejects gives `schema-quality`.

For JSON Schema, the CLI keeps the operator for [alternatives on one string](#alternatives-on-one-string). Exceeding a limit of this form stops generation. The CLI does not switch to `enum` to bypass a limit.

The CLI still converts some unions of string constants to a string `enum`. Examples include OpenAPI 3.1, a single constant branch and a union of constants inside a union with `null`. For this conversion, each alternative can contain only `const`, `"type": "string"`, `title`, `description`, `$comment` and `examples`. The CLI removes duplicate `anyOf` constants and rejects duplicate `oneOf` constants. The enum rule excludes `format`, `pattern` and a constant with a NUL character. OpenAPI 3.0 rejects `const`.

An integer, a number and a boolean can have `enum`, and `const` where a string can have it. The CLI gives them as `yyjson::enum_` and `yyjson::const_`, and the read and the validated write accept only these values. They apply to a property, an array element, a map value and an alternative of a union. Each value of an integer must be a signed 64-bit integer, and each value of a boolean must be a boolean. Each value of a number must have a `double` whose shortest text gives the same decimal value. This rule applies to a 64-bit integer too, so `9007199254740993` stops generation. The field compares the values as JSON numbers, so `const: 2` on an integer accepts `2.0` and rejects `true`. Generation stops for a duplicate value, such as `1` and `1.0`, and for `const` with `enum`. It also stops if the bounds reject the constant or every value of an `enum`, unless the field accepts `null`. With a type list with `null` or with `nullable: true`, an `enum` can hold `null`, and the field accepts `null` only then. A `const` on such a type rejects `null`. In a union with `null`, the CLI adds `nullptr` to the values, so the field accepts `null`. An `enum` there must not hold `null`. A default that the field rejects gives `schema-quality`.

The CLI checks a string default against the pattern with its own matcher. This matcher follows ECMA-262 with the `u` flag in each input format, so it matches code points. A default that does not match gives `schema-quality`. The matcher does not handle lookaround, named groups, backreferences, `\p` and modifier groups. It also stops above 10000 states, 100 nested groups or 1000000 steps of the match. If it cannot decide and the default satisfies the other constraints, generation stops. Then remove the default or use `--no-pattern`. The matcher of the program can follow another dialect, and then the read can disagree with the CLI about a default. For example, `std::regex` matches the bytes of UTF-8, so `^.$` does not match `"é"`.

With `--no-pattern`, the CLI drops each pattern. It reports `accepts-invalid` for the read and `output-unchecked` for the write at each pattern. The program then needs no matcher. The other constraints alone decide whether a default is valid. A default that the matcher of the CLI rejects still gives `schema-quality`. Generation stops if an alternative of `oneOf` has a pattern below it, and no `required` key separates that alternative from another one. A key separates two alternatives as in the integer check above. Without the pattern, a value can match both alternatives, and the read then rejects it. The check does not look at the strings that a pattern accepts, so it can stop for a pattern that separates nothing. Neither check counts the members of an object, so `minProperties` and `maxProperties` separate no alternatives in them.

The CLI writes each text, such as a pattern, a title, a description, the key of a field or a default, as a string literal. MSVC stops with error C2026 for a string literal longer than 16380 single-byte characters. Thus the CLI splits a literal longer than 1024 characters into adjacent literals of 1024 characters or fewer. It wraps such a text in `std::string_view` or `std::string` with its size in bytes. Before C++26, the library then points to the text and does not copy it one character at a time in a constant evaluation. A text with a NUL character gets the same wrapper at any length. Two limits remain. If one text is longer than 65536 bytes, clang with `-pedantic-errors` stops with `-Woverlength-strings`. The library reads the key of each field and each `enum` value one byte at a time in a constant evaluation. Thus a value longer than 262144 bytes can reach the default `-fconstexpr-loop-limit` of GCC.

Clang 17–21 has a default bracket depth of 256. At that depth, instantiating a generated `oneOf` or `anyOf` with 300 tagged alternatives exceeds the fold expression limit in libstdc++ 15's `std::variant`.

An array with one `items` schema becomes `std::vector<E>`, where `E` is the element type. This rule applies to OpenAPI, JSON Schema 2020-12 and [draft-07](#draft-07-input) input. The element can be a scalar, an inline object, a `$ref` or another array. An inline object element becomes a struct, such as `Root_tags_item` for the elements of the property `tags` of `Root`. The CLI puts the constraints of a scalar element in `yyjson::items`. Use `minItems` and `maxItems` to constrain the length on read and validated write. Each bound must be an integer from 0 to 4294967295. Without a default, both models distinguish an absent array from `[]`. A nullable array or a nullable element uses `yyjson::nullable`.

In draft-07, JSON Schema 2020-12 and OpenAPI 3.1, an array without `items` becomes `std::vector<yyjson::value>`. For a complete schema in the supported subset, omission gives the same validation as `items: true`. In 2020-12 and OpenAPI 3.1, only the explicit keyword marks the elements as evaluated. The CLI does not support `unevaluatedItems`. OpenAPI 3.0 requires an `items` schema object.

An array with `uniqueItems: true` gets `yyjson::unique_items`, and the read and the validated write reject an array with two equal elements. `uniqueItems: false` gives no setting. Generation stops for another value, also in a definition that no type uses. Draft-07 input ignores such a definition. The library compares the elements as JSON values. Thus a struct in an element of such an array keeps a missing key absent. At any depth below the element, a property with a `default` keeps no default in the read model, and the CLI reports `metadata-loss`. Then `[{}, {"a": false}]` stays an array of two different elements after the read. The [check before a write](validation.md#checking-a-value-before-writing) compares a number also by the text that the write gives for it.

Both spellings have the numeric limits of `yyjson::value`. With `uniqueItems: true`, both reject `[18446744073709551616,18446744073709551617]` and accept `[9007199254740993,9007199254740993.0]`. An arbitrary-precision validator accepts the first array and rejects the second.

An array can have the default `[]`, and a map can have the default `{}`. A nullable array or map can also have the default `null`. A nullable field with the default `[]` or `{}` starts as an empty container.

An array schema can declare a nonempty default, such as `"default": ["a","b"]`. Its `items` must give a string, integer, number or boolean type, which can also admit null. The CLI accepts inferred scalar types here. It rejects a nonempty array default for other elements, including references and unions. It also rejects this default on an enclosing `anyOf` or `oneOf`. A default on the array alternative alone does not initialize the union.

For an optional field in the read model, `yyjson::default_` uses the initializer when the key is absent. For example, `std::vector<std::string> tags{"a","b"}` starts with two elements. A plain write omits that value. Use `yyjson::emit_defaults` to write a valid default. The write model and fields that preserve absence keep optional keys absent. A required field can have a C++ initializer but no schema default.

The CLI checks each element, both length bounds and `uniqueItems`. It compares numbers in the default by their exact decimal values. For example, `[9007199254740993,9007199254740993.0]` violates `uniqueItems` for integers. A runtime read can round the second token and accept this input. Two identical integer tokens still fail the check.

A default that violates a constraint gives `schema-quality`. For example, `minItems: 1` excludes `[]`, and `minProperties: 1` excludes `{}`. An optional field in the read model can keep an invalid value as an initializer. The write omits an invalid sentinel even with `yyjson::emit_defaults`.

A valid default can also exceed the precision of the element type, such as `[9007199254740993]` for `number`. Then the CLI reports `metadata-loss` and omits the initializer. Neither schema direction includes a default that the field cannot keep.

An element or map value `$ref` to an object that the CLI is still generating becomes `yyjson::indirect<T>`. An empty array or an empty map ends the recursion, so a required field of either kind can refer back to its own object. A recursive element or value reference to another kind of type stops generation. For draft-07, the target must be a named, non-nullable struct.

`yyjson::items` cannot hold a title, a description, examples or a default. If a scalar element or an inner array has one of these keywords, the CLI drops it and reports `metadata-loss` for both schema directions. The struct of an inline object element keeps its title, description and examples.

The CLI rejects `contains`, `prefixItems` and tuple `items`. Draft-07 `additionalItems` also stops generation, even without `items`. An inline union element can be a union with `null`, a union of distinct JSON types or a tagged object union. For JSON Schema input, `allOf` also accepts [object products and annotation wrappers](#object-products-in-json-schema). An element `$ref` can name a union type. A 2020-12 root or `$defs` entry can also use [alternatives on one string](#alternatives-on-one-string). An OpenAPI component and a definition in another file can be an array.

An object without declared properties, `dependentRequired` entries and `patternProperties` becomes a map. This rule applies to OpenAPI, JSON Schema 2020-12 and draft-07 input. The object can have `properties: {}` and `required: []`. In JSON Schema 2020-12 and OpenAPI 3.1, it can also have `dependentRequired: {}`. Its `additionalProperties` must not be `false`. By default, a map property becomes `std::map<std::string, V>`. The `additionalProperties` schema gives `V` in the same way as `items` gives an element type. If `additionalProperties` is absent, `true` or `{}`, `V` is `yyjson::value`. An inline object value becomes a struct, such as `Root_labels_value` for the values of the property `labels` of `Root`. The CLI puts the constraints of a scalar value in `yyjson::additional_properties`.

A named map becomes a transparent struct with one field, `value`. A component, a `$defs` entry and the root of a JSON Schema document are named maps. An inline map alternative of a union of objects becomes a transparent struct too. A nullable map uses `yyjson::nullable`. Without a default, both models distinguish an absent map, `null` and `{}`. A map value has the limits of an array element. The CLI drops its title, description, examples and default, and reports `metadata-loss` for both schema directions. An inline map in an element or a value also loses its own title, description and examples. The CLI rejects a map default that is not empty and other object keywords, such as `unevaluatedProperties`.

A map can also limit its keys with a pattern. The CLI reads two forms of such a map. In the first form, `patternProperties` holds one pattern, and `additionalProperties` is `false`. The schema of that pattern gives `V`. In the second form, `propertyNames` holds only `pattern`, and `additionalProperties` is absent, `true` or a schema. Both forms need `type: object` or a type list of `object` and `null`. The CLI then gives the pattern as `yyjson::property_names(yyjson::pattern(...))`, and the read and the validated write check each key. The pattern needs the pattern matcher of the program, as a string pattern does. The schema that the program writes holds `propertyNames` and `additionalProperties` instead of `patternProperties`. Generation stops for a key pattern that holds a NUL character. Every key of an object is a string, so a `propertyNames` that holds only `"type": "string"` constrains nothing. The CLI drops it from each schema, also beside `properties` or beside the first form. Beside a `$ref`, JSON Schema 2020-12 and OpenAPI 3.1 reject it, and draft-07 and OpenAPI 3.0 ignore it. OpenAPI 3.0 has no `propertyNames` and no `patternProperties`, and the CLI rejects them there. Other uses of `propertyNames` stop generation. The next paragraph gives the other uses of `patternProperties`. With `--no-pattern`, the CLI drops the key pattern too.

An object can also hold other `patternProperties`. Each value of `patternProperties` must be a schema or `true`. The patterns `.*` and `""` match every key. Suppose that such a pattern is the only one and that the object has no declared properties, `required` keys and `dependentRequired` entries. If `additionalProperties` is not `false`, the object then becomes a map. The schema of the pattern gives `V`. No key reaches `additionalProperties`, so the map drops it. If that schema holds a `title`, a `description`, `examples`, a `default` or a `$comment` at any depth, the CLI reports `metadata-loss` for both schema operations. Other patterns, such as `.`, `.+` and `^.*$`, do not match every key. For example, `.` does not match the empty key, and `^.*$` does not match a key that ends with a newline. Any other such object becomes a struct. The struct holds the field of each declared property first. Each pattern then gives a map field `patternN` with `yyjson::pattern_properties`, in the order of the document. The schema of the pattern gives the value type of that map, as for `V`. If `additionalProperties` is not `false`, the struct also gets the field `extra` with `yyjson::extra_keys`. If `additionalProperties` is a schema, it gives the value type of `extra`. Otherwise, the value type is `yyjson::value`. The read checks each key against each pattern that matches it. It keeps a key that no property declares in the first of these fields. A key that no property and no pattern matches goes to `extra`. If `additionalProperties` is `false`, the read rejects that key. The validated write checks the keys and the values in the same way, and the plain write does not check them. The patterns need the pattern matcher of the program. A struct holds at most 64 pattern fields. The schema that the program writes holds `properties` beside `patternProperties`, and `properties` is `{}` if the object declares no property. Generation stops for a pattern with the value `false` and for `propertyNames` beside `patternProperties`. With `--no-pattern`, a struct without declared properties and `dependentRequired` entries becomes a map of `yyjson::value`. Another struct keeps its declared fields and gets the field `extra` of `yyjson::value`. Both keep `minProperties` and `maxProperties`. The CLI reports `accepts-invalid` for the read and `output-unchecked` for the write at each pattern. It reports them also at `additionalProperties` when it is `false` or a schema with a keyword other than `$comment`. A map of `.*` or `""` has no pattern to drop, so it keeps `V`.

A declared property and a pattern can match the same key. The field of the property then reads the value, and each such pattern checks the value too. The validated write checks the field against these patterns in the same way. [Keys that a pattern matches](validation.md#keys-that-a-pattern-matches) gives the rules of the library. The plain write leaves out a field that is equal to its default, and the pattern can require the key. Thus the field of such a property becomes a `std::optional` without the default, and a missing key stays absent. The CLI reports `metadata-loss` at the default, as for `minProperties`. The same applies to each default inside the value of the property, also through `$ref`. The CLI decides with its own matcher whether a pattern can match the key. A pattern that the matcher cannot decide counts as a match. A key with a character outside printable ASCII also counts as a match, and so does a pattern outside a common subset of the dialects. Each character of a pattern in that subset is printable ASCII. A backslash in it comes before one of `dDwWsSbB` or before a character that is not a letter or a digit. The subset has no `[^]` and no `[` before `:`, `.`, `=` or `]`. The matcher of the program must agree with ECMA-262 on the subset. In a test with random patterns and keys, `std::regex` of libstdc++ agreed with the CLI. A value that the read accepts can still fail the validated write. For example, the read rounds a number to a `double`, and a pattern of the key can reject the rounded value. Also, each pattern checks every value of a repeated key, and the field keeps one of them. See [Exceptions](#exceptions). A `required` key needs a declared property, also if a pattern matches the key. The CLI drops a `dependentRequired` entry that requires no key other than its own key. In an object with `additionalProperties: false`, each key that another entry names must be a declared property or a key that a pattern can match. Otherwise generation stops. Without C++26 reflection, a struct holds at most 100 fields, and the pattern fields and `extra` count toward this limit.

`--map` selects the container of each map property and each `yyjson::extra_keys` field. Its value is `std::map` (default), `std::unordered_map` or `std::flat_map`. `std::flat_map` needs C++23 and a standard library with `<flat_map>`. Otherwise, the header stops compilation with `#error`. A `std::flat_map` of `bool` values stores the values in `std::deque<bool>`, because `std::vector<bool>` has no random access iterator. The container does not change which JSON the type accepts, the validation or the generated schemas. `std::map` and `std::flat_map` write the keys in ascending order. The order of `std::unordered_map` is unspecified. The writer puts the keys of `yyjson::extra_keys` after the declared fields.

An object with declared properties or `dependentRequired` entries keeps unknown keys in a map field with `yyjson::extra_keys`, unless `additionalProperties` is `false`. That field uses the same container as a map property. If `additionalProperties` is a schema, the values of that field follow the rules of map values.

A struct or a map can have `minProperties` and `maxProperties`. This rule applies to OpenAPI, JSON Schema 2020-12 and draft-07 input. The CLI gives them as `yyjson::min_properties` and `yyjson::max_properties`, and the read and the validated write check both bounds. The read of a struct counts the [members of the JSON object](validation.md#the-number-of-members-of-a-struct), also a member with `null`. Each bound must be an integer from 0 to 4294967295. If `maxProperties` is less than `minProperties`, generation stops. The CLI rejects either keyword on another schema, such as an object without `type`, a union, or a string. It also rejects either keyword beside a `$ref` in JSON Schema 2020-12 and OpenAPI 3.1. Draft-07 and OpenAPI 3.0 ignore each keyword beside a `$ref`.

A struct with `minProperties` writes each field that has a value, also a field equal to its default. Thus an optional property with a `default` keeps no default in the read model of such a struct, and a missing key stays absent. The CLI reports `metadata-loss` at each such default. A struct with only `maxProperties` keeps its defaults.

The generated types can nest at most 100 levels below each component. Deeper input stops generation with `schema nesting exceeds 100 levels`. JSON Schema 2020-12 input has the same limit below its root. Each property, each `items` schema, each `additionalProperties` object and each value of `patternProperties` adds one level. So does each `anyOf` or `oneOf` alternative and each `$ref`. The CLI counts each use of a shared component or `$defs` entry at the depth of that use.

For string constants, the alternatives add one level if the CLI keeps `oneOf` or `anyOf`. They add no level if it converts the union to an `enum`.

A `$ref` that becomes `yyjson::indirect` adds no levels. In a cycle, the generation order decides which reference becomes `yyjson::indirect`. For OpenAPI, the CLI starts at each component that it did not reach yet, in the order of the component names. For JSON Schema 2020-12, the CLI starts at the root. Property names and the order of `anyOf` and `oneOf` alternatives also set the generation order. Thus a rename can change the result for a cycle.

<a id="open-object-products-in-json-schema"></a>

### Object products in JSON Schema

For JSON Schema 2020-12 and draft-07, `allOf` can combine objects into one struct. Give each object operand `"type": "object"`, either inline or through a reference to a named definition in the same document. Together, the operands and the outer object must declare at least one property and every name in `required`.

Each object with `"additionalProperties": false` must list **all** the properties in its own `properties`, including optional ones. This rule also applies to the outer object. To list a property that another object defines, use `{}` or `true` for its schema. Only one declaration of each property can supply constraints or annotations.

For example, the second operand below must list `id`. Without that declaration it would forbid `id`, even though the first operand requires it.

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "allOf": [
    {"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]},
    {"type": "object", "properties": {"id": {}, "name": {"type": "string"}}, "additionalProperties": false}
  ]
}
```

If any object is closed, the generated struct rejects unknown keys on read. Otherwise it keeps them in one `yyjson::extra_keys` field. Both schema directions describe the flat object and preserve whether it is closed.

An annotation-only operand can accompany a typed schema or a single local reference. Supported annotations are `title`, `description`, `$comment` and `examples`. The CLI reports `metadata-loss` at each annotation it omits from the generated schemas. A reference does not change the original definition.

Generation stops if a closed object excludes a property that another object declares. The CLI also rejects a schema-valued `additionalProperties`, `patternProperties`, `unevaluatedProperties`, a nested resource or a composition cycle. This subset excludes conditionals and OpenAPI documents.

### Alternatives of required keys

A JSON Schema object with declared properties can have one `oneOf` or `anyOf` with one to 16 branches. Each branch must list distinct declared keys in a nonempty `required` array. Its `properties` entries can only give `{}` or `true` for declared keys. The CLI reports branch annotations that it cannot keep. It rejects other branch constraints.

Each key can use up to 254 UTF-8 bytes. Each branch has 256 bytes for the keys and their lengths. A length takes one byte for a key shorter than 128 bytes and two bytes otherwise.

Each branch matches when the object contains all its keys. An explicit `null` counts as present if the property schema accepts it. For optional keys in these lists, the generator preserves absence even when the schema gives a default. `oneOf` counts identical branches separately. `anyOf` accepts one or more matches. Both generated schemas keep the operator and its required lists.

### Alternatives on one string

The CLI can use one `std::string` for two to 16 `oneOf` or `anyOf` branches in a JSON Schema. Give the outer schema `"type": "string"`, or make each branch imply that type. A string `const`, an `enum` of strings, or `"type": "string"` implies the type. `pattern` and length bounds alone do not.

A branch can constrain the string with `const`, `enum`, `minLength`, `maxLength` or `pattern`. The scalar rules still apply. Each branch can contain up to 16 literals and 256 bytes of literal and pattern text. If any branch uses `pattern`, the CLI rejects `--no-pattern`.

The generated schemas keep the counting operator. For example, `"rose"` matches both `{"enum":["red","rose"]}` and `{"minLength":4}`. Thus `anyOf` accepts `"rose"` and `oneOf` rejects it.

The limits also apply when every branch contains a string `const`. The CLI counts duplicate branches separately. It drops branch annotations such as `title` and `description` and reports `metadata-loss`, even when it converts a union to `enum`.

### YAML input

The CLI accepts JSON only. For YAML, use a separate YAML 1.2 parser, such as Python's `ruamel.yaml`. For example, save this document as `api.yaml`:

```yaml
openapi: 3.0.3
info: {title: Switch, version: '1'}
paths: {}
components:
  schemas:
    Mode: {type: string, enum: [on, off, 2026-01-01]}
```

Convert the example, then generate the header:

```sh
python3 tools/codegen/yaml_to_json.py < api.yaml > api.json
cpp-yyjson-codegen api.json --input=openapi --namespace api -o api.hpp
```

Run the conversion from the source tree. The example preserves `on`, `off` and the unquoted date as strings. The converter uses Python `float` for fractional numbers. Neither the CLI nor the C++ library needs the YAML parser.

### Draft-07 input

For JSON Schema input, the CLI defaults to 2020-12. To select draft-07, declare `"$schema": "http://json-schema.org/draft-07/schema#"` at the root. The final `#` is optional. For example:

```sh
cpp-yyjson-codegen metadata.json --root-name Metadata --model=write -o metadata.hpp
```

A draft-07 root accepts an object or [alternatives on one string](#alternatives-on-one-string). The root can also refer to a definition of either kind. Scalar properties can have a single type: `string`, `integer`, `number`, `boolean` or `null`. A property, an `items` schema, an `additionalProperties` schema or a definition can also list one other type and `null`, such as `["string", "null"]` or `["null", "object"]`. The CLI then wraps the C++ type in `yyjson::nullable`. Other type lists stop generation. Each of these schemas can also be a [union with `null`](#generating-types-from-openapi) or a [union of distinct JSON types](#generating-types-from-openapi). Draft-07 also accepts tagged object unions at these positions and in referenced definitions. A `$ref` to a union of distinct JSON types can stand beside `null`. The outer schema then accepts only the default `null` and no `examples`. The field takes the title, description and `examples` of the definition, and the outer keywords replace them. The CLI rejects such a union at the root. Without `type`, a scalar property follows the same rules as in 2020-12. The CLI accepts `required`, `additionalProperties`, titles, descriptions, scalar defaults and the array and map defaults of the OpenAPI section. It supports signed 64-bit integer bounds, number bounds, string length bounds, string patterns, enums and constants within the same limits as its 2020-12 input.

An array property follows the [array rules of the OpenAPI section](#generating-types-from-openapi). The `items` schema can have one of the types above, `object` or `array`, no type, or a `$ref` to a definition. The CLI copies a referenced scalar, array or map definition into the element settings. Thus it drops the title, description, examples and default of a scalar definition, and the title, description and examples of an array or map definition. It also drops the title, description and examples of a definition that is a union of distinct JSON types. It reports `metadata-loss` at each of them.

A property with `"type": "object"` becomes a struct. A nested object accepts the same keywords as the root, except `$id`, `definitions` and `$defs`. The CLI makes one struct for each inline object, such as `Root_child` for the property `child` of `Root`. All references to one definition share a struct, and the definition key gives its name. An optional object field uses `std::optional`. Both models reject `null` unless the type list holds `null`. An object without declared properties follows the [map rules](#generating-types-from-openapi). The CLI copies a map definition into each property that refers to it. An open object keeps unknown keys in a map field with `yyjson::extra_keys`. The CLI rejects the default of a struct and other object keywords, such as `propertyNames` beside `properties`. A nullable struct can have the default `null`. Properties, `items` schemas, `additionalProperties` objects and the alternative beside `null` in a [union with `null`](#generating-types-from-openapi) can nest at most 100 levels deep. The alternatives of a [union of distinct JSON types](#generating-types-from-openapi) have the same limit.

A `$ref` can point back to a named, non-nullable struct `T` that the CLI is still generating. An optional property then has type `std::optional<yyjson::indirect<T>>`. An array item or map value has type `yyjson::indirect<T>`, even in a required container. This includes values of `additionalProperties` and supported `patternProperties` in a struct.

The reference that closes the cycle determines whether generation succeeds. For example, suppose `A` has an optional `B`, and `B` has a required `A`. Starting at `A` fails at the required property. Starting at `B` succeeds because the optional property closes the cycle. A direct union alternative, including a reference beside `null`, cannot close a cycle. Generation also stops when the reference points back to a nullable struct or to an array, map or union definition under expansion.

A property can refer to an entry in the root `definitions` object, for example `{"$ref":"#/definitions/Count"}`. Draft-07 does not know `$defs`. A JSON Pointer can still select an entry of the root `$defs` object, for example `{"$ref":"#/$defs/Count"}`. A selected entry follows the rules of a `definitions` entry. The CLI does not check whether an entry of `$defs` that no reference selects is a schema. When both objects hold the same key, each entry gives a separate type. The entry can itself refer to another definition. The last definition supplies the property type, constraints, annotations and any default. Draft-07 ignores keywords beside `$ref`, including `default` and `$id`. For optional fields, `--model=write` still distinguishes an absent value from an explicit default.

The root can also refer to a definition, for example `{"$ref":"#/definitions/Config"}`. Draft-07 ignores the keywords beside the root `$ref`, `$id` included. For an object with declared properties, the CLI names the struct after the definition key and makes the root name an alias. A map definition gives a struct with the root name, as a map root does. [Alternatives on one string](#alternatives-on-one-string) give a transparent struct with the root name. When `--root-name` is absent, the CLI still takes the root name from the entry `title`.

To refer to another document, register its retrieval URI and local JSON file. For example, a property with `"$ref": "https://schemas.example/limits#/definitions/Count"` can use this command:

```sh
cpp-yyjson-codegen metadata.json --resource https://schemas.example/limits local/limits.json -o metadata.hpp
```

Repeat `--resource URI FILE` for each resource. Each file must contain a JSON object and can omit the draft-07 dialect declaration. The CLI loads all registered files, even unused ones. It does not search for other files or fetch URLs. Registration also works when the entry schema comes from standard input.

At each reference, the CLI resolves relative URIs against the current document's root `$id`, or its retrieval URI if it has no `$id`. An entry without `$id` has no base URI, and an entry with a root `$ref` has none either. Its properties can still use absolute URIs or fragment-only references. Use the same URI spelling for lookup and registration. The CLI resolves path segments `.` and `..` and preserves percent escapes in the resource URI.

Each reference must select a top-level `definitions` or `$defs` entry by JSON Pointer. Anchors, references to a document root, and cycles made entirely of aliases stop generation. A chain can contain at most 100 references. Registration rejects repeated retrieval URIs, identifiers shared by different files, files with a root `$ref`, and nested `$id` keywords in schema positions. Without registration, the CLI rejects nested identifiers on the reference path.

By default, the CLI preserves a string `format` as an annotation. In draft-07, `--formats=assertion` supports `date-time`, `date`, `time`, `ipv4`, `ipv6`, `uri`, `uri-reference`, `uri-template`, `json-pointer` and `relative-json-pointer`. Other formats stop generation in assertion mode. In particular, draft-07 and 2020-12 cite different rules for `email` and `hostname`.

Retrieval URIs and root `$id` values must be absolute, with no fragment or an empty fragment. The generated type describes a new 2020-12 schema. It omits the entry's `$id` and reports `metadata-loss` for both schema directions. An entry with a root `$ref` gives no such report, because draft-07 ignores its `$id`.

JSON Schema and OpenAPI 3.1 input can include an `examples` array in each schema that can have a title. An example can be any JSON value. Both schema directions keep each example, even if the example does not satisfy the schema. Examples do not change which values the type accepts. The CLI writes each number in its shortest form, so the regenerated schema gives `1` for `1.0`. The number rules of a default apply to each example. Thus the CLI drops the whole array if an example holds a duplicate key, another number or more than 100 levels of arrays and objects. It then reports `metadata-loss` for both schema directions. An array element and a map value that are not structs lose their examples, as the rules above say. A type list such as `["object", "null"]` gives the examples to the struct, as it gives the title. The CLI rejects `examples` in an OpenAPI 3.0 Schema Object. In draft-07, it also rejects them beside a nullable `$ref` to a union of distinct JSON types, as the draft-07 section says.

JSON Schema and OpenAPI 3.1 input can include `$comment` in each schema that the CLI reads, and the value must be a string. A comment does not change the generated type or the values that the type accepts. The regenerated schema keeps the comment of a struct and of a property, also when the property holds a `$ref`. An array element or a map value that is not a struct loses its own comment, and so does a union. A union with `null` keeps the outer comment on its field. A comment beside a `$ref` is lost, unless the `$ref` is the schema of a property. In each of these cases, the CLI reports `metadata-loss` for both schema directions.

A value schema that holds only `$comment` accepts every value, like `{}`. The CLI rejects `$comment` in an OpenAPI 3.0 Schema Object. In OpenAPI 3.0 and draft-07 input, the CLI ignores a `$comment` beside a `$ref`.

In JSON Schema 2020-12 and OpenAPI 3.1, a property can hold `title`, `description` and `examples` beside its `$ref`, as it can hold `$comment`. The field keeps these annotations, and the rules of `examples` above apply to them. The definition keeps its own annotations in the regenerated schema. If the `$ref` names a union, the regenerated schema can give the union inline instead of the `$ref`. The CLI rejects these three keywords beside each other reference, for example in an array element, a map value, an alternative or the root. It also rejects a `default` beside a reference. In draft-07 and OpenAPI 3.0 input, the CLI ignores each keyword beside a reference.

A property can hold `deprecated`, and the value must be a boolean. For `true`, the CLI gives the field `yyjson::deprecated`, and both schema directions keep `"deprecated": true` on the property. For `false`, the CLI drops the keyword and reports `metadata-loss` for both schema directions. In JSON Schema 2020-12 and OpenAPI 3.1, `deprecated` can stand beside the `$ref` of a property. In draft-07 and OpenAPI 3.0 input, the CLI ignores it there, as it ignores each keyword beside a reference. The CLI rejects `deprecated` in each other schema, for example in an array element, a map value, an alternative, a definition or the root.

In an [object product](#object-products-in-json-schema), an unknown keyword such as `x-taplo` directly on an object operand stops generation. Elsewhere the CLI normally ignores keywords that no dialect of JSON Schema or OpenAPI defines, such as `markdownDescription` or `x-taplo`. It reports `unknown-keyword` for each such keyword in each schema that it reads. Use `--warnings-as-errors=unknown-keyword` to stop generation instead.

The CLI does not read the value of an ignored keyword. Thus a `$ref` into that value stops generation, and an `$id` or an `$anchor` in it has no effect. In OpenAPI 3.0, the CLI ignores only a keyword that starts with `x-`. Beside a `$ref`, it ignores each keyword, as the paragraph above says.

A known keyword in an unsupported place still stops generation. This rule also applies to a keyword of another dialect, such as `nullable` in 2020-12 or `prefixItems` in draft-07. The CLI rejects `$vocabulary` at the root of the entry and at the root of a file that a `$ref` selects as a whole. In JSON Schema 2020-12 and OpenAPI 3.1, if a `$ref` selects a definition of another file, the CLI reads `$vocabulary` at the root of that file. It then rejects a required vocabulary that the 2019-09 and 2020-12 specifications do not define. It also rejects the required `format-assertion` vocabulary of 2020-12 and the required `format` vocabulary of 2019-09, also with `--formats=assertion`.

## Generating a header with CMake

The default installation contains the library only. To install the CLI with it, build cpp-yyjson with `CPPYYJSON_BUILD_CODEGEN=ON`:

```sh
cmake -S . -B build -DCPPYYJSON_BUILD_CODEGEN=ON -DCPPYYJSON_BUILD_TEST=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix /path/to/prefix
```

In the consumer, set `CMAKE_PREFIX_PATH` to the installation prefix. Call `cpp_yyjson_generate()` in the directory that defines the target:

```cmake
cmake_minimum_required(VERSION 3.21)
project(example LANGUAGES CXX)
find_package(cpp_yyjson CONFIG REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE cpp_yyjson::cpp_yyjson)
cpp_yyjson_generate(example schema.json OUTPUT generated/model.hpp
                    NAMESPACE api ROOT_NAME Message MODEL write)
```

The function adds the header and its include directory to `example`. Use `#include "model.hpp"` in `main.cpp`. Relative input paths start in the current source directory. Relative output paths start in the current binary directory. Without `OUTPUT`, the header name is the input name up to its first dot, followed by `.hpp`.

| CMake argument | CLI equivalent or effect |
| --- | --- |
| `MODEL read` or `MODEL write` | `--model=read` (default) or `--model=write` |
| `INPUT json-schema` or `INPUT openapi` | `--input=json-schema` (default) or `--input=openapi` |
| `NAMESPACE ns`, `ROOT_NAME name` | `--namespace ns`, `--root-name name` |
| `RESOURCES uri file [uri file ...]` | One `--resource URI FILE` per draft-07 resource. Relative file paths start in the current source directory. |
| `CPP26`, `FORMATS assertion` | `--cpp26`, `--formats=assertion` |
| `NO_PATTERN` | `--no-pattern` |
| `MAP std::unordered_map` | `--map=std::unordered_map`. `std::flat_map` needs C++23. |
| `WARNINGS_AS_ERRORS` | `--warnings-as-errors` |
| `WARNINGS_AS_ERRORS metadata-loss rejects-valid` | `--warnings-as-errors=metadata-loss,rejects-valid` |
| `PRIVATE` (default), `PUBLIC`, `INTERFACE` | Visibility of the generated include directory |
| `DEPENDS file...` | Additional build dependencies |

Warning promotion applies only to generation. A promoted warning stops the build and leaves the existing header unchanged. `yyjson::strict` controls a read at run time.

Quote each resource file path that contains spaces. `RESOURCES` does not accept semicolons or generator expressions in a URI or file path.

The function invokes the same executable as the CLI. It needs CMake 3.21 or later with Ninja, Makefiles, Visual Studio or Xcode. The library alone keeps its existing CMake requirements. When cross-compiling, set `CPPYYJSON_CODEGEN_EXECUTABLE` to a matching CLI built for the host.

### References to other files

For 2020-12 and OpenAPI input, a relative `$ref` starts in the directory of the referring document. For example, `../common/types.json#/$defs/Item` selects a definition in a JSON Schema file. `models.json#/components/schemas/Item` selects an OpenAPI component of the same dialect. A relative filename without a fragment selects the schema at the file root. The CLI loads referenced files as JSON and does not fetch URLs. In these dialects, it does not resolve anchors, use `$id` to change the base URI, or resolve external references from standard input.

The root of a 2020-12 entry can hold `$id`. Its value must be an absolute URI, with no fragment or an empty fragment. Such an entry cannot reference another document. Thus the CLI rejects each `$ref` that holds a URI before `#`, also a `$ref` that repeats the root `$id`. It also rejects `$id`, `$anchor` and `$dynamicAnchor` in each other schema of the entry, also in a definition that no reference uses. The generated type omits the root `$id` and reports `metadata-loss` for both schema directions.

The CMake function tracks transitive references. Editing a referenced file regenerates the header on the next build. Avoid `#` and `$` in filenames for the CMake function: CMake can drop their depfile escapes. A JSON Pointer fragment such as `#/$defs/Item` does not form part of the filename. For another build system, `--depfile model.d -o model.hpp` writes a Make-style dependency rule.

## Generating a schema

Include `cpp_yyjson_schema.hpp` and call `yyjson::json_schema<T>()`:

```cpp
#include <cpp_yyjson_schema.hpp>
#include <iostream>

namespace shop
{
    enum class Status
    {
        active,
        retired
    };

    struct Item
    {
        std::string name;
        double price = 0;
        std::vector<std::string> tags;
        std::optional<std::string> note;
        Status status = Status::active;
    };
}

template <>
inline constexpr auto yyjson::annotations<shop::Item> =
    yyjson::annotate(yyjson::schema_name("Item"), yyjson::description("An item in the catalog"),
                     yyjson::field("name", yyjson::required, yyjson::min_length(1)),
                     yyjson::field("price", yyjson::minimum(0)),
                     yyjson::field("tags", yyjson::items(yyjson::max_length(16)), yyjson::unique_items));
template <>
inline constexpr auto yyjson::annotations<shop::Status> = yyjson::annotate(yyjson::schema_name("Status"));

int main()
{
    std::cout << yyjson::json_schema<shop::Item>().write(yyjson::WriteFlag::PrettyTwoSpaces) << std::endl;
}
```

The output:

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$defs": {
    "Item": {
      "description": "An item in the catalog",
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "minLength": 1
        },
        "price": {
          "type": "number",
          "minimum": 0,
          "maximum": 1.7976931348623157e308,
          "default": 0.0
        },
        "tags": {
          "type": "array",
          "items": {
            "type": "string",
            "maxLength": 16
          },
          "uniqueItems": true,
          "default": []
        },
        "note": {
          "type": "string"
        },
        "status": {
          "$ref": "#/$defs/Status",
          "default": "active"
        }
      },
      "required": [
        "name",
        "price",
        "tags",
        "status"
      ]
    },
    "Status": {
      "type": "string",
      "enum": [
        "active",
        "retired"
      ]
    }
  },
  "$ref": "#/$defs/Item"
}
```

*   Each struct and each enumeration is a definition in `$defs`. The root refers to the definition of `T` with `$ref`.
*   A field takes the keywords of its type and of its [constraints](validation.md#constraints). The keyword names are in [JSON Schema keywords](validation.md#json-schema-keywords).
*   A number type gives the bounds of its type, such as the `maximum` of `double`.
*   A field that has a value in `T()` gives that value as `default`. A member initializer, such as `double price = 0`, is not a declared default, so the key of `price` is still required. See [Required keys and defaults](#required-keys-and-defaults).
*   `json_schema<T>(yyjson::write_direction)` gives the write schema. For `shop::Item`, it is the same as the read schema.

To get the text of one definition, read it from `$defs`:

```cpp
auto schema = yyjson::json_schema<shop::Item>();
auto item = (*schema["$defs"].as_object())["Item"].write();
```

## Read and write schemas

`json_schema<T>` takes tags, as `read` and `write` do. The tags select the direction, the read policies and the dialect:

| Tag | Effect |
| --- | --- |
| none | The read schema of `read<T>(json)`. |
| [`yyjson::reject_unknown_keys`](validation.md#read-policies) | Adds `"additionalProperties": false` to each struct. |
| `yyjson::strict`, `yyjson::reject_missing_keys`, `yyjson::reject_null_as_missing`, `yyjson::reject_duplicates` | No change. The read schema already requires these keys and rejects `null` in these fields. JSON Schema has no keyword for a repeated key. |
| `yyjson::write_direction` | The write schema of `write(t)`. |
| [`yyjson::emit_defaults`](conversions.md#default-values-and-required-keys) | With `yyjson::write_direction` only. The write schema requires the keys of the fields that have a default, because `write` writes them. |
| `yyjson::json_schema_2020_12`, `yyjson::openapi_3_1` | The dialect. See [Formats](#formats). |
| [`yyjson::schema_options`](#options) | The `$id` and the prefix of each `$ref`. |

Give `yyjson::write_direction`, `yyjson::emit_defaults`, `yyjson::schema_options` and the dialect one time at most. A read policy with `yyjson::write_direction` is a compile error, and so is `yyjson::emit_defaults` without it.

```cpp
struct Account
{
    std::string id;
    int level = 1;
    std::optional<std::string> email;
};

template <>
inline constexpr auto yyjson::annotations<Account> = yyjson::annotate(yyjson::field("level", yyjson::default_));

yyjson::json_schema<Account>();
// "Account": {"type":"object","properties":{"id":{"type":"string","default":""},
//   "level":{"type":"integer","minimum":-2147483648,"maximum":2147483647,"default":1},
//   "email":{"type":"string"}},"required":["id"]}
yyjson::json_schema<Account>(yyjson::reject_unknown_keys);
// the same, with "additionalProperties":false
yyjson::json_schema<Account>(yyjson::write_direction);
// the same as the read schema
yyjson::json_schema<Account>(yyjson::write_direction, yyjson::emit_defaults);
// the same as the read schema, with "required":["id","level"]
```

The two directions also differ where the conversion is not symmetric. A [translator](conversions.md#translator) reads one type and writes another. Its read schema gives the type that `from_json` takes. Its write schema gives the type that `to_json` returns.

A [read-only array sink](conversions.md#read-only-array-sinks) has an array read schema. Its items have the schema of `array_sink<T>::value_type`. The sink has no write schema.

## What the schema guarantees

Subject to the [exceptions below](#exceptions), the schema gives two guarantees:

*   JSON that is valid against the read schema is read by `yyjson::read<T>`. Give the same tags to `json_schema<T>` and to `read<T>`.
*   For a value `t` that [`yyjson::validate`](validation.md#checking-a-value-before-writing) accepts, the JSON of `yyjson::write(t)` is valid against the write schema.

A plain `write` does not check the constraints. Thus it can write a value outside the write schema. Use `yyjson::write(t, yyjson::with_validation)` to check the value and write it in one call.

The read schema does not describe all of the JSON that `read<T>` accepts. A read accepts these forms, and the read schema rejects them:

*   An absent object member or trailing position for a field with no declared default. If no annotation or active policy requires the field, the read keeps its value in `T()`. For an `as_array` struct, the schema can still require that [position](conversions.md#a-struct-as-a-json-array) through `minItems`.
*   `null` in a `std::optional` field. The read reads it as a [missing key](validation.md#null-in-a-stdoptional).
*   An element repeated in a `std::set`. The read schema has `uniqueItems`.
*   An object read into a tuple or a `std::array` of key-value pairs whose value types differ. The read schema requires each value to satisfy every value type. For example, `std::tuple<std::pair<std::string, int>, std::pair<std::string, std::string>>` reads `{"a":1,"b":"x"}`, and its read schema rejects it.

### Exceptions

In these cases, JSON that is valid against the read schema is not read, or a written value is not valid against the write schema:

*   A [declared schema](#declared-schemas). The library does not compare the declared text with the type. For example, `yyjson::schema_extend(R"({"type":"string"})")` on an `int` field accepts `"x"`, and the read rejects it.
*   [`yyjson::satisfies<f>`](validation.md#constraints). The schema has no keyword for it. Inside `yyjson::not_`, the subschema becomes `{}`, so `"not": {}` rejects every value. The read applies `f` and can accept the value.
*   A [format](#formats). The library checks only `yyjson::format_assertion`, and many validators check no format. Other validators check the formats of `yyjson::format` too. Then `yyjson::not_(yyjson::format("email"))` accepts `"abc"` in the validator, and the read rejects every string.
*   A [caster](#casters) that rejects some values of the type that its `from_json` takes. The schema describes that type. For example, a `from_json(const std::string&)` that throws for `"abc"` gives `{"type":"string"}`, and the read rejects `"abc"`. Give the rest of the schema with [`yyjson::schema_extend`](#declared-schemas).
*   A [read-only array sink](conversions.md#read-only-array-sinks) whose `append` rejects an element. The read can fail even when the input satisfies the array schema.
*   A `pattern`. The program gives the [pattern matcher](validation.md#pattern-matcher) of the library. The validator matches the pattern with its own engine, and the two can disagree.
*   A real that the read gives, with the bounds or `yyjson::multiple_of`. The read compares the JSON number, as the validator does. `write` writes the shortest text of the real, and that text can give another number. For example, `yyjson::maximum(0.099999999)` on a `float` accepts the JSON number `0.099999999`. The read rounds it to the `float` that `write` writes as `0.1`. Also, `yyjson::multiple_of(3)` on a `double` accepts `9007199254740993`. The read rounds it to the `double` that `write` writes as `9007199254740992.0`. The written value is not valid against the write schema. [`yyjson::validate`](validation.md#checking-a-value-before-writing) rejects the value.
*   A JSON number that is not a 64-bit integer, and that is more precise than a `double`. The read compares the `double` of the number, and the validator can compare the number itself. For example, `yyjson::maximum(9007199254740992)` on a `double` accepts `9007199254740993.0`. Also, `yyjson::maximum(1e20)` on a `double` accepts `100000000000000000001`.
*   A real bound that a `double` does not keep exactly. The schema gives the shortest text of the bound, and the read compares an integer token with the exact `double`. For example, `yyjson::minimum(1000000000000000100.0)` writes `1000000000000000100.0`, and its `double` is `1000000000000000128`. Thus the read rejects `1000000000000000100`. `yyjson::minimum(1000000000000000100)` compares the integer exactly.
*   A written `double` of 2^53 or more in magnitude, with a bound, `yyjson::const_` or `yyjson::enum_`. [`yyjson::validate`](validation.md#checking-a-value-before-writing) compares the `double`, and `write` writes its shortest text. That text can give another integer. For example, `yyjson::maximum(72057594037927937)` on a `double` accepts `72057594037927936`, and `write` writes `72057594037927940.0`. A validator that compares the number of the text rejects that JSON.
*   `yyjson::multiple_of`. The read decides exactly on a JSON integer, and on the shortest decimal of a real. A validator can divide in binary reals. Then, for `yyjson::multiple_of(0.1)`, it can reject `0.3` or accept `0.30000000000000004`. A validator can also round a large integer to a binary real. Then, for `yyjson::multiple_of(3)`, it can reject `9007199254740993`.
*   A repeated key. `{"a":1,"a":2}` is valid against `yyjson::max_properties(1)`, because the validator keeps one member. The read counts two members and rejects the object. With `yyjson::reject_duplicates` or `yyjson::strict`, the read rejects each repeated key, and the schema accepts it.
*   A `std::chrono::duration` with an integer count. JSON Schema takes `5.0` as an integer, and the read rejects it. `read<int>` reads `5.0`.
*   The depth of a [recursive type](conversions.md#recursive-types). The read rejects JSON deeper than `CPPYYJSON_RECURSION_DEPTH_LIMIT`. The schema has no limit.

`test/test_schema.cpp` checks the guarantees with the validator of [jsoncons](https://github.com/danielaparker/jsoncons).

## Required keys and defaults

A field has a declared default when it has `yyjson::default_` or `yyjson::default_from<f>`, or when it is a `std::optional`. See [Default values and required keys](conversions.md#default-values-and-required-keys). A default member initializer, such as `double price = 0`, is not a declared default.

*   The read schema requires the key of each field without a declared default.
*   The write schema requires the key of each field that `write` always writes. A field with a declared default is not required, because `write` can leave it out. With `yyjson::emit_defaults`, the write schema requires it.
*   A field of `std::unique_ptr`, `std::shared_ptr`, `yyjson::nullable<U>`, or `std::variant` with `std::monostate` is required. Its type includes `"null"`, and its default is `null`.
*   A `std::optional<U>` field takes the schema of `U` without `"null"`. To allow `null` in the schema, use `yyjson::nullable<U>`. A root type of `std::optional<U>` takes `"null"` in its type.

Each schema gives `default` for each field, also for a required key. The value is the value of the field in `T()`, or `f()` for `yyjson::default_from<f>`. The schema gives no `default` in these cases:

*   The field is a `std::optional` that is empty in `T()`.
*   The field has `yyjson::required`.
*   The value violates a constraint of the field, such as an empty string with `yyjson::min_length(1)`.
*   The declared default is a [sentinel](conversions.md#default-values-and-required-keys). The key is then not required either.
*   The value cannot be written, such as infinity, or a read under `yyjson::strict` and `yyjson::reject_unknown_keys` rejects its written text. The type of the field cannot be written, such as a `std::chrono` duration.
*   `T` has no default constructor, and the field has no declared default.
*   The field has a text of `yyjson::schema(...)` for the direction of the schema. The text replaces the whole schema of the field, and it can give its own `default`.

The value of a `std::variant` field must be valid against the read schema of its alternative in `T()`. The check includes the settings of its `yyjson::alt`. If those settings have `yyjson::matches`, or if only another alternative takes the value, the field has no `default`.

For an [`as_array` struct](conversions.md#a-struct-as-a-json-array), the write schema counts positions through the last field that the writer cannot omit. It excludes trailing empty optionals and positions that can equal a sentinel. A non-optional floating-point field with a NaN default still occupies its position: NaN does not equal itself. An ordinary default also occupies its position. An explicit `yyjson::min_items(n)` can raise the minimum.

## Names of types

The schema puts each struct and each enumeration in `$defs`. The name of the definition comes from the name of the C++ type. Each `::` becomes `.`, and each other character outside `[A-Za-z0-9._-]` becomes `_`. For example, `ns::Box<int>` gives `ns.Box_int_`.

Give a name with `yyjson::schema_name("Name")` in the [annotations](conversions.md#annotations) of a struct, an enumeration, a variant or a type with a caster. Only a variant or a type with a caster that has a name goes to `$defs`. The name can hold only the characters `[A-Za-z0-9._-]`. Another character or an empty name is a compile error. Two types with the same name make `json_schema` throw `std::invalid_argument`.

The schema can give one type more than one definition:

*   A struct whose keywords see the key of an [internal tag](conversions.md#internal-tag) takes the definition `Name-key`, where `key` is the key of the tag. For example, an alternative with `yyjson::additional_properties(false)` must accept the key of the tag.
*   A [caster](#casters) with two `from_json` forms can read a field in another way than an element. The field takes the definition `Name-field`.
*   A [collection](#openapi-and-schema-collections) gives `Name-Input` and `Name-Output` when the read and write schemas of a type differ.

A name from `yyjson::schema_name` has priority over a name that the schema makes, such as `Name-field`. When the two names are equal, the made name takes a suffix such as `_2`.

## Metadata

These settings give the annotation keywords of JSON Schema. They change no read and no write.

| Setting | Keyword |
| --- | --- |
| `yyjson::title("text")` | `title` |
| `yyjson::description("text")` | `description` |
| `yyjson::deprecated` | `"deprecated": true` |
| `yyjson::read_only` | `"readOnly": true` |
| `yyjson::write_only` | `"writeOnly": true` |
| `yyjson::examples("json", ...)` | `examples` |

Give them to a struct, an enumeration, a variant or a type with a caster in its annotations. Give them to a field in `yyjson::field`, or to an alternative of a `yyjson::alt`. The metadata comes before the generated keywords. The metadata of a field goes into the schema of the field. For a type in `$defs`, it comes beside the `$ref` to the definition. A [`yyjson::transparent`](reference.md#yyjsontransparent) struct gives the schema of its field. When the struct and the field give the same keyword, the schema uses the value of the struct.

`yyjson::examples` takes the JSON text of each example. The schema reads each example as the field reads it, and checks the constraints of the field. The read schema gives each example as it is written. The write schema gives the JSON that a write of the read value makes. When the read rejects an example, `json_schema` throws `std::invalid_argument`.

```cpp
struct Price
{
    double amount = 0;
    std::string currency = "USD";
    int legacy_code = 0;
};

template <>
inline constexpr auto yyjson::annotations<Price> = yyjson::annotate(
    yyjson::schema_name("Price"), yyjson::title("Price"), yyjson::examples(R"({"amount":2,"currency":"EUR","legacy_code":0})"),
    yyjson::field("amount", yyjson::minimum(0), yyjson::description("The amount in the currency")),
    yyjson::field("currency", yyjson::min_length(3), yyjson::max_length(3), yyjson::examples(R"("USD")", R"("EUR")")),
    yyjson::field("legacy_code", yyjson::deprecated, yyjson::read_only));

auto out = yyjson::json_schema<Price>(yyjson::write_direction);
(*out["$defs"].as_object())["Price"].write();
// -> {"title":"Price","examples":[{"amount":2.0,"currency":"EUR","legacy_code":0}],"type":"object",
//     "properties":{"amount":{"description":"The amount in the currency","type":"number","minimum":0,
//     "maximum":1.7976931348623157e308,"default":0.0},"currency":{"examples":["USD","EUR"],"type":"string",
//     "minLength":3,"maxLength":3,"default":"USD"},"legacy_code":{"deprecated":true,"readOnly":true,
//     "type":"integer","minimum":-2147483648,"maximum":2147483647,"default":0}},
//     "required":["amount","currency","legacy_code"]}
```

The read schema gives the example as `{"amount":2,...}`. The write schema gives `2.0`, because `write` writes a `double` in that form.

Metadata on these positions is a compile error:

*   A field of `yyjson::extra_keys`, `yyjson::pattern_properties` or `yyjson::extra_items`
*   A subschema, such as in `yyjson::items` or `yyjson::not_`.

## Declared schemas

The library cannot derive the schema of some types, such as a caster that reads a JSON value. Give the schema by hand with these settings:

*   `yyjson::schema(R"({...})")` replaces the generated schema. `yyjson::schema({.read = "...", .write = "..."})` gives one text for each direction. A direction without a text keeps the generated schema.
*   `yyjson::schema_extend(R"({...})")` adds keywords to the generated schema. A keyword of the same name replaces the generated keyword. The added keywords come at the end. On a field, the generated `default` stays, and a `default` in the text replaces it.

Give either setting to a type or field. For a `yyjson::alt` alternative, pass a pointer to a `constexpr` setting. A type, field or alternative takes only one of the two. The text of `yyjson::schema` must be a JSON object or a boolean. `true` gives no keyword, and `false` gives `"not": {}`. The text of `yyjson::schema_extend` must be a JSON object.

```cpp
struct Rgb
{
    unsigned char r = 0, g = 0, b = 0;
};

template <>
struct yyjson::caster<Rgb>
{
    static std::string to_json(const Rgb& c)
    {
        char text[8];
        std::snprintf(text, sizeof(text), "#%02x%02x%02x", c.r, c.g, c.b);
        return text;
    }
    static Rgb from_json(const std::string& s)
    {
        unsigned r = 0, g = 0, b = 0;
        if (s.size() != 7 || std::sscanf(s.c_str(), "#%2x%2x%2x", &r, &g, &b) != 3) throw std::invalid_argument("not #rrggbb");
        return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b)};
    }
};

template <>
inline constexpr auto yyjson::annotations<Rgb> = yyjson::annotate(
    yyjson::schema_name("Rgb"), yyjson::schema(R"({"type":"string","pattern":"^#[0-9a-f]{6}$"})"));

struct Theme
{
    Rgb background;
    int width = 80;
};

template <>
inline constexpr auto yyjson::annotations<Theme> = yyjson::annotate(
    yyjson::field("background", yyjson::description("The color behind the text")),
    yyjson::field("width", yyjson::schema_extend(R"({"$comment":"columns","maximum":200})")));

yyjson::json_schema<Theme>().write();
// -> {"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"Theme":{"type":"object",
//     "properties":{"background":{"description":"The color behind the text","$ref":"#/$defs/Rgb","default":"#000000"},
//     "width":{"type":"integer","minimum":-2147483648,"default":80,"$comment":"columns","maximum":200}},
//     "required":["background","width"]},"Rgb":{"type":"string","pattern":"^#[0-9a-f]{6}$"}},"$ref":"#/$defs/Theme"}
```

*   The library does not check the keywords of a declared text against the type. A declared schema that accepts more than the read is an [exception](#exceptions) to the guarantees.
*   The library copies the text as it is. It does not change a `$ref` in the text. Write each `$ref` for the place where the schema is.
*   `json_schema` throws `std::invalid_argument` when a text is not JSON. It also throws it when the text of `yyjson::schema` is not a JSON object or a boolean. A text of `yyjson::schema_extend` that is not a JSON object makes it throw too.

## Variants

| C++ type | Keyword |
| --- | --- |
| `std::variant`, `yyjson::any_of_variant` | `anyOf`. When each alternative gives only a JSON type, the schema merges them into one `type`, such as `["integer","string"]`. |
| `yyjson::one_of_variant` | `oneOf` in the read schema and in the write schema. The schema keeps `oneOf` also when each alternative gives only a JSON type. A variant of one alternative gives the schema of that alternative alone, because `oneOf` of one schema accepts the same values. |
| [internal tag](conversions.md#internal-tag) | `oneOf`. Each alternative is a `$ref` with `properties` that give the `const` of the tag and `required` that gives its key. |
| [adjacent tag](conversions.md#adjacent-tag) | The value can match any alternative. The key of the tag takes `enum` of the names. `if` and `then` connect each name to its alternative. A named `std::monostate` requires `null` for that name. With an unnamed `std::monostate`, a non-null value requires the tag. A separate tag field can have its own `required` rule. |

The generator cannot round-trip the schema of a field with `internal_tag`. The tag constraint is beside each `$ref`, outside the referenced struct. For the second alternative, generation stops with `expected alternatives of distinct JSON types`. Use a required string tag in each struct for a schema that the generator can read.

## Casters

The schema of a type with a [user-defined caster](conversions.md#user-defined-casters) comes from the C++ type that the caster converts:

*   A caster whose `from_json` takes a C++ type gives the schema of that type. For example, `from_json(const std::string&)` gives `{"type":"string"}`.
*   A [translator](conversions.md#translator) gives the type of `from_json` in the read schema and the type of `to_json` in the write schema.
*   A caster whose `from_json` takes a JSON value, such as `yyjson::json_view`, gives `{}` in the read schema. Declare its schema with [`yyjson::schema`](#declared-schemas).
*   A caster with two `from_json` forms reads a field through the form that reads into an existing value. Other positions read through the form that returns a value. The field can thus take the definition `Name-field`.
*   The [constraints on a field of a caster type](validation.md#values-that-a-caster-reads) check the JSON that the caster reads. The schema gives them as keywords.

## `yyjson::matches<T>`

[`yyjson::matches<T>`](validation.md#values-of-the-dom-that-read-as-a-type) in a combinator gives the schema of `T`. A named type gives a `$ref` to its definition. For example, `yyjson::not_(yyjson::matches<Circle>)` on a `yyjson::value` field gives `{"not":{"$ref":"#/$defs/Circle"},"default":null}`.

In a subschema of `yyjson::all_of`, `yyjson::any_of`, `yyjson::one_of` or `yyjson::prefix_items`, the schema can find `T` only in two cases. `T` is a kind of JSON, such as `bool`, `double`, `std::string` or a DOM type. Or another setting of the same type has `yyjson::matches<T>` outside such a subschema. In other cases, `json_schema` is a compile error.

## OpenAPI and schema collections

`yyjson::schema_collection` collects the schemas of more than one type into one object of named schemas. Use it for the `components/schemas` of an OpenAPI document.

*   The constructor takes the read policies, `yyjson::emit_defaults`, a dialect and `yyjson::schema_collection::options`. The read policies apply to the read schemas, and `yyjson::emit_defaults` applies to the write schemas. The default dialect is OpenAPI 3.1, and the default prefix of `$ref` is `#/components/schemas/`.
*   `add<T>()` adds the read schema of `T`. `add<T>(yyjson::write_direction)` adds the write schema. In a template, write `c.template add<T>()`.
*   `build()` returns a `result`. `result::schemas()` gives the object of all definitions, without `$schema`. `result::schema<T>()` gives the schema of an added type, usually a `$ref`.
*   `result::schema<T>()` for a type that was not added throws `std::logic_error`. A type that the collection reaches only through another type is in `schemas()`, but it is not added.
*   When the read and write schemas of a type differ, the definitions are `Name-Input` and `Name-Output`. When they are the same, the type has one definition.

```cpp
struct Point
{
    int x = 0;
    int y = 0;
};

struct Marker
{
    std::string label;
    Point at;
    int size = 1;
};

template <>
inline constexpr auto yyjson::annotations<Point> = yyjson::annotate(yyjson::schema_name("Point"));
template <>
inline constexpr auto yyjson::annotations<Marker> =
    yyjson::annotate(yyjson::schema_name("Marker"), yyjson::field("size", yyjson::default_));

const auto collected = yyjson::schema_collection(yyjson::emit_defaults)
                           .add<Marker>()
                           .add<Marker>(yyjson::write_direction)
                           .add<Point>(yyjson::write_direction)
                           .build();
collected.schema<Marker>().write();
// -> {"$ref":"#/components/schemas/Marker-Input"}
collected.schema<Marker>(yyjson::write_direction).write();
// -> {"$ref":"#/components/schemas/Marker-Output"}
collected.schemas().write();
// -> {"Marker-Input":{"type":"object","properties":{"label":{"type":"string","default":""},
//       "at":{"$ref":"#/components/schemas/Point","default":{"x":0,"y":0}},
//       "size":{"type":"integer","format":"int32","minimum":-2147483648,"maximum":2147483647,"default":1}},
//       "required":["label","at"]},
//     "Marker-Output":{..., "required":["label","at","size"]},
//     "Point":{"type":"object","properties":{"x":{"type":"integer","format":"int32",...,"default":0},
//       "y":{"type":"integer","format":"int32",...,"default":0}},"required":["x","y"]}}
collected.schema<Point>();
// throws std::logic_error: yyjson::schema_collection::result::schema: Point was not added for read
```

`yyjson::emit_defaults` changes only the write schemas. Thus `Marker` has two definitions, and `Point` has one.

## Options

`yyjson::schema_options` sets the options of `json_schema`:

| Member | Default | Effect |
| --- | --- | --- |
| `id` | empty | The `$id` of the schema. An empty `id` gives no `$id`. |
| `ref_prefix` | `"#/$defs/"` | The prefix of each `$ref` to a definition. The definitions stay in `$defs`. |

```cpp
yyjson::json_schema<shop::Item>(yyjson::schema_options{.id = "https://example.com/item.json"});
```

`yyjson::schema_collection::options` has the member `ref_prefix`, with the default `"#/components/schemas/"`.

## Formats

The dialect decides `$schema` and the `format` of number types:

| Dialect | `$schema` | `format` of a number type |
| --- | --- | --- |
| `yyjson::json_schema_2020_12` (default of `json_schema`) | `https://json-schema.org/draft/2020-12/schema` | none |
| `yyjson::openapi_3_1` (default of `schema_collection`) | none | `int32` for an integer type up to 31 value bits, `int64` up to 63 value bits, none for `std::uint64_t`. `float` for `float`, `double` for `double`. |

`yyjson::format("name")` and `yyjson::format_assertion("name")` both give `"format": "name"`. The library checks only `yyjson::format_assertion`. A validator can check both or neither. See [Exceptions](#exceptions).

## Limits

*   The library writes JSON Schema 2020-12 and the schema objects of OpenAPI 3.1 only.
*   Metadata is not allowed on an element, a key or a subschema.
*   The library does not change a `$ref` in a [declared schema](#declared-schemas).
*   The C++ library does not load schemas at run time. Use the [CLI](#generating-types-from-json-schema) to generate C++ types before compilation.

## Errors

`json_schema` and `build()` throw `std::invalid_argument` in these cases:

*   The read rejects an example. The message is like `json_schema: the example "x" of Bad::a is not read: expected an integer, got a string; reading int`.
*   A declared schema is not a JSON object or a boolean. The message is like `json_schema: the yyjson::schema of Bad2::a is not an object or a boolean`.
*   The text of `yyjson::schema_extend` is not a JSON object. The message is like `json_schema: the yyjson::schema_extend of X1::a is not an object`.
*   The text of a declared schema is not JSON. The message is like `json_schema: the yyjson::schema of X3::a is not JSON: Read JSON error: unexpected end of data at line 1, column 2, pos 1`.
*   A field with `yyjson::adjacent_tag` has `yyjson::examples`. The message is like `json_schema: the example 1 of AT::v is not read: a field with yyjson::adjacent_tag reads its tag beside the value`.
*   A [caster](#casters) converts a value that holds its own type again. The message is like `json_schema: the caster of T converts a value that holds the type again, which has no name in $defs`.
*   Two types have the same name. The message is like `json_schema: t1::Same and t2::Same have the same yyjson::schema_name "Same"`.

These are compile errors:

*   A read policy with `yyjson::write_direction`, or `yyjson::emit_defaults` without it.
*   `yyjson::write_direction`, `yyjson::emit_defaults` or `yyjson::schema_options` twice, or two dialects.
*   A character other than `[A-Za-z0-9._-]` in `yyjson::schema_name`, or `yyjson::schema_name` on a field.
*   `yyjson::schema` and `yyjson::schema_extend` on the same field, type or `yyjson::alt` alternative.
*   Metadata on a position that [does not take it](#metadata).
