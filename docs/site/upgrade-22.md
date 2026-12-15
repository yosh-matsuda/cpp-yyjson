# Upgrade from 2.1 to 2.2 { #upgrading-from-21-to-22 }

Version 2.2 adds constraints, read policies and JSON Schema. For existing code, check [error handling](#error-handling), [variant casters](#untagged-variants), [writes](#writing-json) and [merge patches](#merge-patches). If you use C++26 reflection, also check [where you put annotations](#c26-annotations-on-a-struct).

## Error handling

### The text of `bad_cast::what()`

If you compare exception text, switch to `kind()`, `path()` and `position()` to identify a [conversion error](rules-errors.md#conversion-errors). Use `message()` if you need just the explanation. In 2.2, `yyjson::bad_cast::what()` starts with that explanation, followed by the path, the position and a note for the developer:

```text
2.1: int is not constructible from JSON string at /x/a/k (line 1, column 37, pos 36)
2.2: expected an integer, got a string at /x/a/k (line 1, column 37, pos 36); reading int
```

If your own caster throws `bad_cast`, `what()` still starts with the text you supplied. In that case `message()` is `the value is not valid`.

### Object input for a single pair { #reading-an-object-as-a-single-pair }

Both versions reject `read<std::pair<std::string, int>>(R"({"a":1})")`. In 2.1, `what()` said the pair `is not constructible from JSON`. In 2.2, `message()` is `expected an array, got an object`. Test for `kind() == yyjson::error_kind::type`. To read one pair, supply an array such as `["a",1]`.

## Untagged variants

### Exceptions in an untagged variant

To reject a value and let an [untagged `std::variant`](rules-variants.md#untagged-variants) try the next alternative, throw `yyjson::bad_cast` from your caster. Other exceptions, such as `std::logic_error`, now propagate to the caller. In 2.1 the variant tried the next alternative for those exceptions too.

If no alternative accepts the value, the reader may call a caster again to diagnose a failure it did not record.

### A field caster in a skipped struct alternative

Move side effects out of field casters and act on the selected alternative after the cast. A DOM cast can now skip a whole struct when a JSON member has a kind its field cannot read, such as a string for an `int`.

In 2.1, a caster for an earlier member could throw `std::logic_error` before the cast reached the `int` field. The variant caught the exception and tried the next alternative. In 2.2, the cast can select the same alternative without ever calling that caster.

## JSON output { #writing-json }

### Adjacent tags for an unnamed `std::monostate` { #writing-a-tag-beside-an-unnamed-stdmonostate }

If a struct stores its adjacent tag in a field, reading `{"d":null}` can leave that field empty. When `d` holds an unnamed `std::monostate`, `write` now throws `std::invalid_argument` if it would emit the tag, even as `""`. In 2.1 a tag naming the string alternative `s` could produce `{"kind":"s","d":null}`. Reading it back failed because a string cannot accept `null`.

Either omit the empty tag with `yyjson::field("kind", yyjson::default_, yyjson::min_length(1))`, or name `std::monostate` in `ids` and set the tag field to that name. See [A field that holds the tag](rules-tags.md#a-field-that-holds-the-tag).

### An enumerator value without a name

Catch `yyjson::write_error` instead of `yyjson::bad_cast` when writing an unnamed enum value such as `static_cast<Color>(7)`. The change applies to `write`, `yyjson::value(t)` and other DOM constructors. To allow such values, select [`yyjson::enum_format::integer` or `yyjson::enum_format::name_or_integer`](rules-enums.md#formats-and-renamed-enumerators).

## Merge patches

### `null` in a new value of `merge_into`

When a patch creates an object, `merge_into` now [removes members with `null` values](updates-and-memory-reuse.md#reset-a-field-or-delete-a-map-entry) even though no previous object existed. Check patches that add a map entry, populate an empty `std::optional` or switch a tagged variant to a new alternative.

*   In a `std::map<std::string, yyjson::value>`, `{"k":{"z":null,"a":1}}` creates `k` with `{"a":1}`. Version 2.1 kept `"z":null`. The same change applies when the new value is a range of pairs such as `std::vector<std::pair<std::string, std::optional<int>>>`.
*   When `{"type":"circle","r":null}` switches the variant to a circle, the circle gets the default `r`. Version 2.1 threw `bad_cast`.

### `null` for a variant with an adjacent tag

To clear `body` with `yyjson::adjacent_tag("t", ...)`, send `{"body":null,"t":null}`. Version 2.1 cleared the field on `{"body":null}` alone. In 2.2, that patch leaves `t` naming an alternative without a value, so `merge_into` throws `bad_cast`. See [Tagged variants with `read_into` and `merge_into`](rules-tags.md#tagged-variants-with-read_into-and-merge_into).

## C++26 annotations on a struct

With C++26 static reflection, the library now reads annotations on the struct itself. Version 2.1 ignored a member setting placed on a struct, such as `struct [[=yyjson::skip]] S`. In 2.2 it fails to compile. Remove the setting or [move it to the intended member](rules-fields.md#c26-annotations).

**Next:** [Upgrade from 2.2 to 2.3](upgrade-23.md)
