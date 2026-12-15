# Upgrade from 2.5 to 2.6 { #upgrading-from-25-to-26 }

If you use `cpp-yyjson-codegen`, regenerate your headers with the same options you used in 2.5. A schema that passed in 2.5 can now fail the nesting check. If you only use the C++ library, see [Casters and direct reads](#casters-and-direct-reads).

## Migration across releases { #upgrading-across-releases }

Start with the row for your current version and follow the table down to 2.6. On the documentation site, **Next** at the bottom of each page follows the same order. Even if you skip 2.4.0, read the 2.4.1 notes to see which changes to range handling were temporary.

| Current version | Read first | What to check |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | Exception handling, variant tags and `null` in patches |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | Stored JSON, borrowed strings, variant selection and custom casters |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | Diagnostic tests, DOM operations and array sinks |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | Side effects in `push_back` |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | Numeric diagnostics and generated string alternatives |
| 2.5.0 | [2.5 → 2.6](#schema-generation) | Shared definitions, union defaults and `allOf` |

## C++ code generation from schemas { #schema-generation }

### `schema nesting exceeds 100 levels`

The limit is still 100 levels. In 2.5, a shallow first use of a shared definition could hide a later use that exceeded the limit. In 2.6, the CLI checks more of the definition at **each use**.

1.  **Locate the failing use:** Follow the file name and JSON Pointer on standard error. If the path ends in `/$ref`, follow that reference into its definition. If it points inside a shared definition, check every path that reaches it from the root. Count the nesting at the use **and** inside the target, not the number of slashes in the pointer.
2.  **Check the deepest branch:** In [draft-07](schema-input.md#recursive-draft-07-definitions), include string alternatives and `properties` inside [groups of required keys](schema-input.md#alternatives-of-required-keys) in shared structs. In both draft-07 and [2020-12](schema-input.md#nesting-depth), include schemas the CLI checks under `patternProperties` or `additionalProperties` even if it omits them from the header. For example, `--no-pattern` does not bypass this check.
3.  **Reduce nesting and regenerate the header:** For example, replace a choice of distinct string constants with an [equivalent `enum`](upgrade-25.md#string-alternatives) if the alternatives have no other constraints. In 2020-12, a nonrecursive `$ref` itself adds a level, so moving a subtree into `$defs` does not reset the count. Inlining a simple reference can save a level; check for changes to generated type names.

For example, suppose a draft-07 property at level 99 refers to a shared object. Its string property is at level 100. If the CLI keeps a `oneOf` of string constants on that property, each branch reaches level 101. An equivalent `enum` on the string property keeps the depth at 100.

### String defaults for a nullable alternative

In draft-07 and 2020-12, a [union of distinct JSON types](schema-input.md#distinct-json-types) can now use a string default when one alternative combines [string constants with `null`](schema-input.md#two-branch-unions-with-null). Inline constants beside `null` must [convert to a string `enum`](schema-input.md#unions-of-string-constants). Put [`default` on the **outer union**](schema-input.md#union-defaults-and-annotations), alongside `anyOf` or `oneOf`. A default inside an alternative does not initialize the field.

For example, this optional property accepts `"a"`, `"b"`, `null` or a boolean:

```json
{
  "type": "object",
  "properties": {
    "x": {
      "anyOf": [
        {"anyOf": [{"oneOf": [{"const": "a"}, {"const": "b"}]}, {"type": "null"}]},
        {"type": "boolean"}
      ],
      "default": "a"
    }
  }
}
```

With the [read model](schema-codegen.md#choose-a-read-or-write-model), `{}` gives `x` the value `"a"` and `{"x":null}` keeps `null`. The write model leaves `x` absent until you set it. The read model also [preserves absence](schema-input.md#missing-keys-and-defaults) when a rule such as a required-key group depends on whether the key is present. A default of `"other"` selects the string alternative but violates its constraints, so the CLI reports [`schema-quality`](schema-diagnostics.md#read-a-warning).

### Closed objects in `allOf`

The CLI can now combine [closed objects in `allOf`](schema-input.md#object-products-in-json-schema). Each closed object must list every property in the result. If you see `closed object excludes an allOf property`, [add the missing name](schema-diagnostics.md#fix-a-closed-object-in-allof) with `{}` or `true` where another operand already defines its constraints.

## Casters and direct reads

If a caster requires an object or array, call `cast<yyjson::json_object_view>()` or `cast<yyjson::json_array_view>()` on its `json_view`. These [checked views](rules-casters.md#reading-a-json-value-in-a-caster) throw `yyjson::bad_cast` for the wrong JSON kind. Keep using `as_object()` or `as_array()` if you want `std::nullopt` instead.

For some root structs, `read<T>` and `read_into` can now [build a document for one field](api-functions.md#direct-reads-and-the-fallback-to-a-document) instead of the whole input. `merge_into` does not use this optimization. The reader can also report some [numeric `items` violations](rules-checks.md#the-cost-of-constraints) without a document.
