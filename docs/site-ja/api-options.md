# フラグと読み込みポリシー { #flags-and-read-policies }

フラグは JSON の構文と書式を制御します。同じ列挙型のフラグは `|` で組み合わせてください。[読み込みポリシー](#read-policies)が制御するのは、解析ではなく C++ の型への変換です。各ポリシーは個別の引数として渡します。フラグも指定する場合は、フラグの後にポリシーを並べます。

以下の宣言には同梱版の C 定数を示します。外部の yyjson では、C 定数の接頭辞は `YYJSON_SIMD_` ではなく `YYJSON_` です。どちらのバックエンドでも C++ のフラグを使ってください。

## `yyjson::ReadFlag`

[`read`](api-dom-functions.md#yyjsonread)、[`read<T>`](api-functions.md#yyjsonreadt)、[`read_into` と `merge_into`](api-functions.md#yyjsonread_into-yyjsonmerge_into) は次のフラグを受け取ります。[インプレース解析](api-dom-functions.md#in-place-parsing)に対応するのは DOM のオーバーロードだけです。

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

バージョンを記載したコメントは、必要な[外部の yyjson の最小バージョン](api-build.md#backend-versions)を示します。同梱のバックエンドは、このページのすべてのフラグに対応しています。

### 入力構文の選択 { #choose-the-input-syntax }

標準の JSON を読み込む場合は、まず `NoFlag` を使ってください。特定の拡張構文を受け付ける場合は、その拡張だけを有効にしてください。例えば、設定ファイルでコメントを許可しても、`NaN` や `0xFF` まで有効な入力として扱う必要はありません。

| 入力 | フラグ | 効果 |
| --- | --- | --- |
| UTF-8 のバイトオーダーマーク付きで出力したファイル | `AllowBom` | 先頭の BOM を読み飛ばします。UTF-16 や UTF-32 の文字コード変換は行いません。 |
| `// ...` または `/* ... */` | `AllowComments` | コメントを読み飛ばします。書き出し時にもコメントは残りません。 |
| `[1,2,]` または `{"x":1,}` | `AllowTrailingCommas` | 末尾のカンマを 1 つだけ許可します。 |
| `0xFF`、`+3`、`.5` または `3.` | `AllowExtNumber` | 16 進整数、先頭のプラス記号、小数点の前後どちらか一方の数字の省略を許可します。 |
| `"\x41"` または行継続 | `AllowExtEscape` | 拡張エスケープを受け付けます。認識できないエスケープではバックスラッシュが失われることがあります。 |
| トークン間のノーブレークスペースや Unicode 行区切り文字 | `AllowExtWhitespace` | JSON で使えるスペース、タブ、CR、LF 以外の空白文字も受け付けます。 |
| `'text'` | `AllowSingleQuotedStr` | 文字列をシングルクォートで囲めます。 |
| `{port:80}` | `AllowUnquotedKey` | オブジェクトのキーの引用符を省略できます。文字列の値には引き続き引用符が必要です。 |
| JSON5 の設定ファイル | `Json5` | 非有限数を含む[複数の拡張構文](files-and-formats.md#accept-comments-trailing-commas-or-json5)をまとめて有効にします。 |

`Json5` は、`\a` や `\e` のエスケープなど、JSON5 の範囲を超える構文も一部受け付けます。読み込みの成功だけでは JSON5 への準拠を確認できません。文法の全体は [yyjson の読み込みフラグ](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html#reader-flag)を参照してください。

```cpp
auto doc = yyjson::read("[1, 2, /* three */ 3,]", yyjson::ReadFlag::AllowComments | yyjson::ReadFlag::AllowTrailingCommas);
std::cout << doc.write() << std::endl;
// [1,2,3]
```

### 入力の保持方法 { #choose-how-to-store-the-input }

*   **書き込み可能な入力バッファ：** [`ReadInsitu`](api-dom-functions.md#in-place-parsing) を指定すると、DOM は入力バッファから文字列を借用できます。バッファを保持し、上書きしないでください。
*   **数値の表記をそのまま保持：** [`BignumAsRaw`](files-and-formats.md#preserve-integers-larger-than-64-bits) は、符号付きと符号なしのどちらの 64 ビット整数の範囲にも収まらない整数と、有限の `double` で表すには大きすぎる数値をそのまま保持します。`NumberAsRaw` のほうが優先され、`1.00` を含むすべての数値をそのまま保持します。テキストのまま保持した数値は JSON 文字列ではありません。
*   **非有限数：** [`AllowInfAndNan`](files-and-formats.md#read-and-write-nan-and-infinity) は `NaN`、無限大、`1e999` のようにオーバーフローする数値を受け付けます。出力時のポリシーは別途選んでください。
*   **不正なテキスト：** `AllowInvalidUnicode` は文字列内に UTF-8 として不正なバイトがあっても許可します。不正なバイトを修復したり、形式が正しくない Unicode エスケープを有効にしたりはしません。後続の処理が有効な UTF-8 を前提とする場合は、無効のままにしてください。

## `yyjson::WriteFlag`

次のフラグを [`yyjson::write`](api-functions.md#yyjsonwrite) または [DOM の `write` メンバ関数](api-dom.md#writing-to-an-owning-string)に渡してください。`NoFlag` はコンパクトな JSON を出力します。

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

### 出力形式の選択 { #choose-the-output-format }

yyjson 0.11.0 以降では、`yyjson::write_fp_to_fixed(n)` は小数点以下を最大 `n` 桁にする `WriteFlag` を返します。1 から 15 までの範囲外では `std::invalid_argument` を送出します。`WriteFlag::FpToFloat` は書き出す前に倍精度の値を単精度に変換します。小数点以下の桁数の指定が優先されます。

| 目的 | フラグ | 動作の変化 |
| --- | --- | --- |
| ドキュメントをインデントする | `Pretty` または `PrettyTwoSpaces` | スペース 4 個または 2 個でインデントします。`PrettyTwoSpaces` が優先されます。 |
| 1 行に 1 レコードずつ書き出す | `NewlineAtEnd` | 末尾に改行を追加します。各レコードを 1 行に収めるため、インデントは無効にしてください。 |
| ASCII だけのテキストを送る | `EscapeUnicode` | 文字列とキーの非 ASCII 文字を `\uXXXX` 形式でエスケープします。 |
| 既存のエスケープ形式に合わせる | `LowercaseHex` | Unicode エスケープに `a`～`f` を使います。非 ASCII 文字もエスケープするには `EscapeUnicode` と組み合わせてください。 |
| スラッシュをエスケープする | `EscapeSlashes` | `/` を `\/` として書き出します。バイト列は変わりますが、デコード後の文字列は変わりません。 |
| 有限でない浮動小数点値を書き出す | `AllowInfAndNan` または `InfAndNanAsNull` | 非標準のリテラルを出力するか、`null` に置き換えます。両方を指定すると後者が優先されます。どちらのフラグも[テキストのまま保持した数値](api-dom.md#raw-numbers)の表記は変更しません。 |
| 不正な UTF-8 を扱う | `AllowInvalidUnicode` | 不正なバイトをコピーするため、無効な JSON が出力されることがあります。`EscapeUnicode` を併用すると、不正なバイトは 1 バイトずつ置換文字（U+FFFD）に変わります。 |

完全な例は、[ASCII だけの出力](files-and-formats.md#write-ascii-only-json)と [NaN と無限大](files-and-formats.md#read-and-write-nan-and-infinity)を参照してください。書式のフラグは `write(t)` と DOM の `write()` メンバ関数に適用されます。

```cpp
std::cout << yyjson::write(std::vector{1, 2, 3}, yyjson::WriteFlag::Pretty | yyjson::WriteFlag::NewlineAtEnd);
// [
//     1,
//     2,
//     3
// ]
```

## `yyjson::read<T>` のフラグ { #flags-of-yyjsonreadt }

以下の表では、[型とバックエンドが直接読み込みに対応している](api-functions.md#direct-reads-and-the-fallback-to-a-document)ことを前提とします。`read_into` と `merge_into` にも同じフラグの規則が適用されます。

| `flag` | `read<T>` による文字列の読み込み方法 |
| --- | --- |
| `NoFlag`、`AllowInvalidUnicode` | 直接読み込みます。 |
| `AllowBom` | 先頭のバイトオーダーマークを読み飛ばし、残りを直接読み込みます。 |
| `AllowComments`、`AllowTrailingCommas`、`AllowInfAndNan`、`AllowExtNumber`、`AllowExtEscape`、`AllowExtWhitespace`、`AllowSingleQuotedStr`、`AllowUnquotedKey`、`Json5`（これらのフラグ同士や `AllowBom`、`AllowInvalidUnicode` との任意の組み合わせ） | まず厳密な JSON として読み込みを試みます。入力に拡張構文が使われている場合は、DOM パーサで最初から読み直します。 |
| `NumberAsRaw` または `BignumAsRaw`（単独または `ReadInsitu` 以外の任意のフラグとの組み合わせ） | ドキュメントに読み込んでからキャストします。テキストのまま保持した数値を変換できるのは `yyjson::value` などの JSON クラスだけです。C++ の数値型や文字列型を指定すると、`read<T>` は `yyjson::bad_cast` を送出します。 |
| `ReadInsitu`（単独または任意の他のフラグとの組み合わせ） | 読み込みません。これらの関数は文字列を `std::string_view` として受け取るため、インプレース解析ができず、`std::invalid_argument` を送出します。 |

コメントを許可しても、すべての入力が DOM を経由するわけではありません。ただし、入力の末尾近くにコメントがあると、直接読み込みで入力のほぼ全体を処理してから読み直すことがあります。拡張構文を日常的に使う入力では、`read(json_string, flag).cast<T>()` でこの余分な処理を避けられることがあります。[読み込みにドキュメントが必要な場合](read-paths.md)を参照してください。

## 読み込みポリシー { #read-policies }

`strict` は 3 つのチェックを組み合わせますが、**未知のキーは許可します**。[未知のキーも拒否する](unknown-keys-and-values.md#reject-unknown-keys)には `reject_unknown_keys` を追加してください。

```cpp
inline constexpr reject_unknown_keys_t reject_unknown_keys{};
inline constexpr reject_missing_keys_t reject_missing_keys{};
inline constexpr reject_null_as_missing_t reject_null_as_missing{};
inline constexpr reject_duplicates_t reject_duplicates{};
inline constexpr strict_t strict{};  // reject_missing_keys, reject_null_as_missing and reject_duplicates
```

[読み込み関数](api-functions.md)のパラメータパック `Policies` は、次のタグだけを受け付けます。他の型を渡すとコンパイルエラーになります。

| ポリシー | 読み込み時に `yyjson::bad_cast` が発生する条件 |
| --- | --- |
| `reject_unknown_keys` | 変換先の構造体で、キーがフィールド、タグ、[`pattern_properties`](api-annotations.md#yyjsonpattern_properties) または [`extra_keys`](api-annotations.md#yyjsonextra_keys) のマップのいずれにも対応しない場合 |
| `reject_missing_keys` | オブジェクトで[デフォルト値](api-annotations.md#yyjsondefault_-yyjsondefault_from)のないフィールドが省略されている場合。`std::optional` フィールドはアノテーションがなくてもデフォルト値を持ちます。 |
| `reject_null_as_missing` | `std::optional` フィールドに、通常ならキーがないものとして読み込む `null` が指定された場合 |
| `reject_duplicates` | 構造体、マップ、キーと値のペアからなるタプルに読み込むオブジェクトに同じキーが 2 回現れる場合、または集合に読み込む配列に同じ要素が 2 回現れる場合 |
| `strict` | `reject_missing_keys`、`reject_null_as_missing`、`reject_duplicates` のいずれかの条件に該当する場合 |

*   **呼び出しごとの指定：** `read<T>`、`read_into`、`merge_into` は省略可能な `ReadFlag` の後にポリシーを受け取ります。非メンバ関数とメンバ関数の `cast<T>` は、フラグなしでポリシーを直接受け取ります。同じポリシーを繰り返し指定しても構いません。
*   **構造体ごとの指定：** [`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate) にポリシーを渡すか、`struct [[=yyjson::strict]] Point` のように C++26 のリフレクションを使ってください。その構造体を読み込むたびに、呼び出し時のポリシーに構造体のチェックが追加されます。構造体のポリシーは、そのフィールドの型には伝播しません。バリアント、列挙型、[透過的な構造体](api-annotations.md#yyjsontransparent)にポリシーのアノテーションを付けるとコンパイルエラーになります。

パッチ、省略可能なフィールド、取り込んだキーに関する例外は、[ポリシーのチェック項目](rules-policies.md#what-the-policies-check)を参照してください。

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
