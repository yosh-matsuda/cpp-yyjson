# Upgrade from 2.4 to 2.5 { #upgrading-from-24-to-25 }

## Numeric range errors

If a number exceeds the range of its C++ type, `bad_cast::message()` now reports the declared bound if it is stricter on that side. For example, `4294967296` exceeds both the maximum of `std::uint32_t` and a field's `maximum(4294967294u)`. The message now says `the number is greater than the maximum 4294967294`.

If your tests expect `what()` to start with `message()`, update them for this case. `what()` still reports the C++ type's bound. `kind()` remains `out_of_range`, `keyword()` remains empty, and `path()` and `position()` are unchanged. See [Conversion errors](rules-errors.md#conversion-errors).

## String alternatives

If you generate C++ from JSON Schema 2020-12 or draft-07, check both the generated header and any schema you export from it. The CLI now preserves `oneOf` and `anyOf` for [supported string alternatives](schema-input.md#alternatives-on-one-string) instead of always reducing string constants to an `enum`. OpenAPI input is unchanged.

**Repeated constants:** Each occurrence counts separately. For example, with `"red"`, `"red"` and `"blue"` as alternatives, `"red"` matches twice. The generated `oneOf` rejects `"red"` and accepts `"blue"`.

**Code generation limits:** Both models can now fail on a schema that worked in 2.4. The CLI accepts at most 16 branches, even if each contains only a string `const`. Each branch allows up to 256 UTF-8 bytes for its pattern or for all its string literals combined. For the 100-level nesting limit, each branch counts as one level below the union.

If you only need a list of distinct string values, use an explicit `enum` in the input schema. For example, replace `{"oneOf":[{"const":"red"},{"const":"blue"}]}` with `{"type":"string","enum":["red","blue"]}`. Do not make this substitution for a `oneOf` with duplicate constants or for branches with other constraints. It can change which values the schema accepts.

**Next:** [Upgrade from 2.5 to 2.6](upgrading.md#schema-generation)
