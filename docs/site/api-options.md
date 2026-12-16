# Flags and read policies

Flags control JSON syntax and formatting. Combine flags of the same enum with `|`. [Read policies](#read-policies) control conversion to C++ types, not parsing. Pass each policy as a separate argument after any flags.

The declarations below show the bundled C constants. With external yyjson, the C constants use `YYJSON_` instead of `YYJSON_SIMD_`. Use the C++ flags with either backend.

## `yyjson::ReadFlag`

[`read`](api-dom-functions.md#yyjsonread), [`read<T>`](api-functions.md#yyjsonreadt), [`read_into` and `merge_into`](api-functions.md#yyjsonread_into-yyjsonmerge_into) accept these flags. Only the DOM overloads support [in-place parsing](api-dom-functions.md#in-place-parsing).

```cpp
enum class yyjson::ReadFlag : std::uint32_t
{
    NoFlag = YYJSON_SIMD_READ_NOFLAG,
    ReadInsitu = YYJSON_SIMD_READ_INSITU,
    AllowTrailingCommas = YYJSON_SIMD_READ_ALLOW_TRAILING_COMMAS,
    AllowComments = YYJSON_SIMD_READ_ALLOW_COMMENTS,
    AllowInfAndNan = YYJSON_SIMD_READ_ALLOW_INF_AND_NAN,
    NumberAsRaw = YYJSON_SIMD_READ_NUMBER_AS_RAW,
    AllowInvalidUnicode = YYJSON_SIMD_READ_ALLOW_INVALID_UNICODE,
    BignumAsRaw = YYJSON_SIMD_READ_BIGNUM_AS_RAW,                         // for yyjson >= v0.7.0
    AllowBom = YYJSON_SIMD_READ_ALLOW_BOM,                                // for yyjson >= v0.11.0
    AllowExtNumber = YYJSON_SIMD_READ_ALLOW_EXT_NUMBER,                   // for yyjson >= v0.12.0
    AllowExtEscape = YYJSON_SIMD_READ_ALLOW_EXT_ESCAPE,                   // for yyjson >= v0.12.0
    AllowExtWhitespace = YYJSON_SIMD_READ_ALLOW_EXT_WHITESPACE,           // for yyjson >= v0.12.0
    AllowSingleQuotedStr = YYJSON_SIMD_READ_ALLOW_SINGLE_QUOTED_STR,      // for yyjson >= v0.12.0
    AllowUnquotedKey = YYJSON_SIMD_READ_ALLOW_UNQUOTED_KEY,               // for yyjson >= v0.12.0
    Json5 = YYJSON_SIMD_READ_JSON5                                        // for yyjson >= v0.12.0
};
```

Version comments give the minimum [external yyjson version](api-build.md#backend-versions). The bundled backend supports every flag on this page.

### Choose the input syntax

Start with `NoFlag` for standard JSON. If you accept a specific extension, enable only that extension. For example, allowing comments in a configuration file need not make `NaN` or `0xFF` valid input.

| Input | Flag | Effect |
| --- | --- | --- |
| A file exported with a UTF-8 byte order mark | `AllowBom` | Skip the leading BOM. This does not transcode UTF-16 or UTF-32. |
| `// ...` or `/* ... */` | `AllowComments` | Skip comments. They are not preserved on write. |
| `[1,2,]` or `{"x":1,}` | `AllowTrailingCommas` | Accept a single trailing comma. |
| `0xFF`, `+3`, `.5` or `3.` | `AllowExtNumber` | Accept hexadecimal integers, a leading plus sign and omitted digits on one side of a decimal point. |
| `"\x41"` or a line continuation | `AllowExtEscape` | Accept extended escapes. An unrecognized escape can lose its backslash. |
| Non-breaking spaces or Unicode line separators between tokens | `AllowExtWhitespace` | Accept whitespace beyond JSON's space, tab, CR and LF. |
| `'text'` | `AllowSingleQuotedStr` | Allow single quotes around strings. |
| `{port:80}` | `AllowUnquotedKey` | Allow unquoted object keys. String values still need quotes. |
| JSON5 configuration files | `Json5` | Enable the [combined syntax extensions](files-and-formats.md#accept-comments-trailing-commas-or-json5), including non-finite numbers. |

`Json5` accepts some syntax beyond JSON5, including `\a` and `\e` escapes. A successful read is not a JSON5 conformance check. See the [yyjson reader flags](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html#reader-flag) for the complete grammar.

```cpp
auto doc = yyjson::read("[1, 2, /* three */ 3,]", yyjson::ReadFlag::AllowComments | yyjson::ReadFlag::AllowTrailingCommas);
std::cout << doc.write() << std::endl;
// [1,2,3]
```

### Choose how to store the input

*   **Writable input buffer:** [`ReadInsitu`](api-dom-functions.md#in-place-parsing) lets the DOM borrow strings from that buffer. Keep the buffer alive and do not overwrite it.
*   **Exact number text:** [`BignumAsRaw`](files-and-formats.md#preserve-integers-larger-than-64-bits) preserves integers outside both 64-bit ranges and numbers too large for a finite `double`. `NumberAsRaw` takes precedence and preserves every number, including `1.00`. A raw number is not a JSON string.
*   **Non-finite numbers:** [`AllowInfAndNan`](files-and-formats.md#read-and-write-nan-and-infinity) accepts `NaN`, infinities and overflow such as `1e999`. Choose an output policy separately.
*   **Malformed text:** `AllowInvalidUnicode` permits invalid UTF-8 bytes in strings. It does not repair them or make malformed Unicode escapes valid. Leave it off when downstream code expects valid UTF-8.

## `yyjson::WriteFlag`

Pass these flags to [`yyjson::write`](api-functions.md#yyjsonwrite) or a [DOM `write` member function](api-dom.md#writing-to-an-owning-string). `NoFlag` produces compact JSON.

```cpp
enum class yyjson::WriteFlag : std::uint32_t
{
    NoFlag = YYJSON_SIMD_WRITE_NOFLAG,
    Pretty = YYJSON_SIMD_WRITE_PRETTY,
    EscapeUnicode = YYJSON_SIMD_WRITE_ESCAPE_UNICODE,
    EscapeSlashes = YYJSON_SIMD_WRITE_ESCAPE_SLASHES,
    AllowInfAndNan = YYJSON_SIMD_WRITE_ALLOW_INF_AND_NAN,
    InfAndNanAsNull = YYJSON_SIMD_WRITE_INF_AND_NAN_AS_NULL,
    AllowInvalidUnicode = YYJSON_SIMD_WRITE_ALLOW_INVALID_UNICODE,
    PrettyTwoSpaces = YYJSON_SIMD_WRITE_PRETTY_TWO_SPACES,    // for yyjson >= v0.7.0
    NewlineAtEnd = YYJSON_SIMD_WRITE_NEWLINE_AT_END,          // for yyjson >= v0.9.0
    FpToFloat = YYJSON_SIMD_WRITE_FP_TO_FLOAT,         // for yyjson >= v0.11.0
    LowercaseHex = YYJSON_SIMD_WRITE_LOWERCASE_HEX            // for yyjson >= v0.13.0
};
```

### Choose the output format

With yyjson 0.11.0 or later, `yyjson::write_fp_to_fixed(n)` returns a `WriteFlag` for up to `n` decimal places. It throws `std::invalid_argument` outside the range 1 through 15. `WriteFlag::FpToFloat` converts doubles to single precision before writing. Fixed precision takes precedence.

| Goal | Flag | What changes |
| --- | --- | --- |
| Indent a document | `Pretty` or `PrettyTwoSpaces` | Four spaces or two. `PrettyTwoSpaces` takes precedence. |
| Write one record per line | `NewlineAtEnd` | Appends a newline. Leave indentation off so each record fits on one line. |
| Send ASCII-only text | `EscapeUnicode` | Escapes non-ASCII characters in strings and keys as `\uXXXX` sequences. |
| Match an existing escape style | `LowercaseHex` | Uses `a`–`f` in Unicode escapes. To escape non-ASCII characters too, combine it with `EscapeUnicode`. |
| Escape forward slashes | `EscapeSlashes` | Writes `/` as `\/`. This changes the bytes, not the decoded string. |
| Write non-finite floating-point values | `AllowInfAndNan` or `InfAndNanAsNull` | Emit non-standard literals or replace them with `null`. The latter wins if both are set. Neither flag changes [raw number text](api-dom.md#raw-numbers). |
| Handle invalid UTF-8 | `AllowInvalidUnicode` | Copies invalid bytes, which can produce invalid JSON. With `EscapeUnicode`, each invalid byte becomes a replacement character (U+FFFD). |

See [ASCII-only output](files-and-formats.md#write-ascii-only-json) and [NaN and infinity](files-and-formats.md#read-and-write-nan-and-infinity) for complete examples. Formatting flags apply to `write(t)` and to the DOM's `write()` member.

```cpp
std::cout << yyjson::write(std::vector{1, 2, 3}, yyjson::WriteFlag::Pretty | yyjson::WriteFlag::NewlineAtEnd);
// [
//     1,
//     2,
//     3
// ]
```

## Flags of `yyjson::read<T>`

This table assumes the [type and backend support direct reads](api-functions.md#direct-reads-and-the-fallback-to-a-document). The same flag rules apply to `read_into` and `merge_into`.

| `flag` | How `read<T>` reads the string |
| --- | --- |
| `NoFlag`, `AllowInvalidUnicode` | Directly. |
| `AllowBom` | Skips a leading byte order mark and reads the remainder directly. |
| `AllowComments`, `AllowTrailingCommas`, `AllowInfAndNan`, `AllowExtNumber`, `AllowExtEscape`, `AllowExtWhitespace`, `AllowSingleQuotedStr`, `AllowUnquotedKey`, `Json5`, in any combination with one another, `AllowBom` and `AllowInvalidUnicode` | Tries strict JSON first. If the input uses extended syntax, retries from the beginning with the DOM parser. |
| `NumberAsRaw` or `BignumAsRaw`, alone or combined with any other flag except `ReadInsitu` | Into a document, which is then cast. A raw number converts only to a JSON class such as `yyjson::value`. For a C++ number or string type, `read<T>` throws `yyjson::bad_cast`. |
| `ReadInsitu`, alone or combined with any other flag | It does not read. The functions take the string as a `std::string_view` and cannot parse it in place, so they throw `std::invalid_argument`. |

Enabling comments does not force every input through the DOM. If a comment occurs near the end, however, the direct reader may have processed almost the entire input before retrying. For inputs that routinely use extensions, `read(json_string, flag).cast<T>()` can avoid that extra work. See [Direct reads and temporary documents](read-paths.md).

## Read policies

`strict` combines three checks but **allows unknown keys**. Add `reject_unknown_keys` to [reject them too](unknown-keys-and-values.md#reject-unknown-keys).

```cpp
inline constexpr reject_unknown_keys_t reject_unknown_keys{};
inline constexpr reject_missing_keys_t reject_missing_keys{};
inline constexpr reject_null_as_missing_t reject_null_as_missing{};
inline constexpr reject_duplicates_t reject_duplicates{};
inline constexpr strict_t strict{};  // reject_missing_keys, reject_null_as_missing and reject_duplicates
```

The `Policies` parameter pack of a [read function](api-functions.md) takes only these tags. Another type is a compile error.

| Policy | The read throws `yyjson::bad_cast` when |
| --- | --- |
| `reject_unknown_keys` | a key has no matching field, tag, [`pattern_properties`](api-annotations.md#yyjsonpattern_properties) or [`extra_keys`](api-annotations.md#yyjsonextra_keys) map in the target struct |
| `reject_missing_keys` | an object omits a field without a [default](api-annotations.md#yyjsondefault_-yyjsondefault_from); a `std::optional` field has a default even without an annotation |
| `reject_null_as_missing` | a `std::optional` field gets `null` that it would read as a missing key |
| `reject_duplicates` | an object read into a struct, a map or a tuple of key-value pairs has a key twice, or an array read into a set has an element twice |
| `strict` | any of `reject_missing_keys`, `reject_null_as_missing` and `reject_duplicates` applies |

*   **Per call:** `read<T>`, `read_into` and `merge_into` take policies after the optional `ReadFlag`. Free and member `cast<T>` functions take policies directly, without a flag. Repeating a policy is allowed.
*   **Per struct:** pass policies to [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate), or use C++26 reflection, as in `struct [[=yyjson::strict]] Point`. Every read of that struct adds its checks to the call's policies. The struct's policies do not propagate to its field types. Annotating a variant, enumeration or [transparent struct](api-annotations.md#yyjsontransparent) with a policy is a compile error.

For exceptions involving patches, optional fields and captured keys, see [Checks for each policy](rules-policies.md#what-the-policies-check).

```cpp
struct Point
{
    int x;
    int y;
};

auto p = yyjson::read<Point>(R"({"x":1,"y":2})", yyjson::strict);  // -> {1, 2}
yyjson::read<Point>(R"({"x":1,"z":2})", yyjson::strict, yyjson::reject_unknown_keys);
// throws yyjson::bad_cast: the object has a key that is not allowed at /z (line 1, column 12, pos 11); reading Point
```
