# caster とビュー { #casters }

`caster<T>` を特殊化すると、データバインディング API と DOM の[デフォルトの変換](conversions.md#type-conversion-table)を上書きできます。1 つのフィールドだけ変換方法を変えるには、[`with_caster<T, X>`](api-utilities.md#yyjsonwith_caster) を使います。[初めての caster](caster.md) では、変換処理の実装例を紹介します。

## `yyjson::array_sink<T>`

シンクを使うと、配列全体を C++ コンテナに格納せずに、要素を 1 つずつ処理できます。例えば、[転送ログに記録されたバイト数を合計する](custom-conversions.md#total-an-array-without-keeping-its-elements)場合に使えます。

プライマリテンプレートは空です。デフォルト構築とムーブ構築が可能なシンクには、独自の caster を作る代わりに、このテンプレートを特殊化してください。特殊化では `value_type` と静的関数 `void append(T&, value_type)` を定義します。第 2 引数の型は `const value_type&` または `value_type&&` でも構いません。シンクの型自体には `value_type`、`push_back`、イテレータは不要です。

`read<T>` は入力全体からドキュメントを構築し、その要素をシンクに渡します。ドキュメントの構築には時間とメモリが必要です。`read<T>` と `cast<T>` は、最初の `append` の前にシンクの配列制約をチェックします。DOM にフォールバックしても、それまでの呼び出しは繰り返しません。バリアントの候補を別々に試したり、明示的にキャストしたりすると、同じ入力が再び渡されることがあります。

`json_schema<T>()` は読み込み用のスキーマを返します。`yyjson::writable<T>` は false です。配列制約、置き換え、失敗時の動作は、[読み込み専用の配列シンク](conversions.md#read-only-array-sinks)を参照してください。

## `yyjson::caster<T>`

特殊化は `T` のほかの変換より優先されます。読み込みには `from_json`、書き出しには `to_json` を実装します。必要な方向だけ実装できます。

```cpp
template <typename T>
struct caster
{
};
```

| 形式 | 静的メンバ関数 | 変換の方向 |
| --- | --- | --- |
| [translator](rules-casters.md#translator) | `T from_json(U)` と `U to_json(const T&)` | 読み込みと書き出し |
| [インプレースの translator](rules-casters.md#reading-into-an-existing-field) | `void from_json(T&, U)` | 読み込み |
| [emitter](rules-casters.md#writing-members-with-an-emitter) | `void to_json(yyjson::object_emitter&, const T&)` または `void to_json(yyjson::array_emitter&, const T&)` | 書き出し |
| [`should_omit`](rules-casters.md#omitting-a-field-with-no-value) | `bool should_omit(const T&)` | 書き出し |
| [`presence_type`](rules-casters.md#presence-type) | `using presence_type = U`（型） | 読み込み |
| [`skip`](rules-casters.md#skipping-every-field-of-a-type) | `constexpr bool skip`（変数） | 読み込みと書き出し |
| [JSON ビュー](rules-casters.md#reading-a-json-value-in-a-caster) | `T from_json(yyjson::json_view)` または `void from_json(T&, yyjson::json_view)` | 読み込み |
| [DOM 値](rules-casters.md#reading-a-json-value-in-a-caster) | `T from_json(const Json&)` または `void from_json(T&, const Json&)`（`Json` をパラメータとするテンプレート） | 読み込み |
| [DOM 値](rules-casters.md#writing-into-a-json-value-in-a-caster) | `void to_json(writer::object_ref&, const T&)` または第 1 引数を `writer::array_ref&` か `writer::value_ref&` に置き換えたもの | 書き出し |

`U` にはライブラリが変換できる任意の型を指定できます。`from_json` は値を変換できない場合に `yyjson::bad_cast` を送出します。DOM 値を受け取る形式では、データバインディング API が一時的なドキュメントを構築します（[C++ の値を変換する caster の作成](performance.md#write-casters-that-convert-c-values)を参照）。規則と例は、[ユーザ定義の caster](rules-casters.md#user-defined-casters)を参照してください。

## `yyjson::object_emitter`, `yyjson::array_emitter`

caster の `to_json` からオブジェクトのメンバや配列の要素を書き出します。例えば、レポートから[失敗したチェックだけを書き出す](custom-conversions.md#write-only-the-failed-checks)ことができます。

```cpp
class object_emitter
{
public:
    object_emitter(const object_emitter&) = delete;

    template <typename Key, typename T, typename... Ts>
    void emplace(Key&& key, T&& t, Ts... ts);
    template <typename Key, std::invocable<object_emitter&> Func, typename... Ts>
    void emplace_object(Key&& key, Func&& func, Ts... ts);
    template <typename Key, std::invocable<array_emitter&> Func, typename... Ts>
    void emplace_array(Key&& key, Func&& func, Ts... ts);
    template <typename T, typename... Ts>
    void emplace_members(T&& t, Ts... ts);
};

class array_emitter
{
public:
    array_emitter(const array_emitter&) = delete;

    template <typename T, typename... Ts>
    void emplace_back(T&& t, Ts... ts);
    template <std::invocable<object_emitter&> Func>
    void emplace_back_object(Func&& func);
    template <std::invocable<array_emitter&> Func>
    void emplace_back_array(Func&& func);
};
```

ライブラリが emitter を構築し、`to_json` または [`emit_object` や `emit_array`](api-functions.md#emit) のコールバックに渡します。

*   `emplace` と `emplace_back` は、メンバまたは要素をその型の caster で変換し、1 つ書き出します。`Key` は `const char*`、`std::string`、`std::string_view` のいずれかに変換できる型です。
*   `emplace_object`、`emplace_array`、`emplace_back_object`、`emplace_back_array` は入れ子のオブジェクトまたは配列を書き出します。`func` は引数で受け取った emitter を使って、その中に値を追加します。
*   入れ子の値を書き出している間は、その値の emitter だけを使ってください。外側の emitter に追加すると、直接書き出しでも DOM の構築でも `std::logic_error` が発生します。
*   追加操作で発生した例外は呼び出し元に伝播させてください。コールバックが例外を捕捉し、値を書きかけのままにすると、書き出し処理は不完全な JSON を返さずに `std::logic_error` を送出します。
*   `emplace_members` は、`t` を JSON オブジェクトに変換したときの各メンバを、入れ子にせずに書き出し先のオブジェクトに直接追加します。`T` にはデフォルトの caster で書き出せる構造体、caster が `object_emitter` を使って書き出す型、またはキーと値のペアからなる範囲を指定できます。それ以外の型ではコンパイルエラーになります。オブジェクトに同じキーがすでにあるかどうかはチェックしません。
*   emitter は渡されたキーと文字列をすべてコピーするので、caster からローカル変数の文字列を挿入できます。`ts` に [`yyjson::copy_string`](api-references.md#yyjsoncopy_string-yyjsonempty_array-yyjsonempty_object) を渡しても動作は変わりません。

[emitter を使ったメンバの書き出し](rules-casters.md#writing-members-with-an-emitter)を参照してください。

## `yyjson::json_view`

`json_view`、`json_array_view`、`json_object_view` には、[同梱のバックエンドまたは外部の yyjson 0.12.0 以降](api-build.md#backend-versions)が必要です。

`from_json` は、例えば[配列とオブジェクトのどちらも受け付ける](custom-conversions.md#read-a-host-list-in-two-formats)場合に、DOM を使わずに JSON 値を調べることができます。ビュー、入れ子のビュー、それらが参照する文字列が有効なのは、**caster から戻るまで**です。保持したいテキストはコピーしてください。

```cpp
class json_view
{
public:
    bool is_null() const noexcept;    // also is_true, is_false, is_bool, is_uint, is_sint, is_int,
                                      // is_real, is_num, is_string, is_array, is_object, is_container
    std::optional<std::nullptr_t> as_null() const noexcept;
    std::optional<bool> as_bool() const noexcept;
    std::optional<std::uint64_t> as_uint() const;
    std::optional<std::int64_t> as_sint() const;
    std::optional<std::int64_t> as_int() const;
    std::optional<double> as_real() const;
    std::optional<double> as_num() const;
    std::optional<std::string_view> as_string() const;
    std::optional<json_array_view> as_array() const;
    std::optional<json_object_view> as_object() const;
    template <typename U>
    U cast() const;
    template <typename U, typename Policy, typename... Policies>
    U cast(Policy, Policies...) const;
};
```

`json_view` には [`yyjson::reader::value`](api-dom.md#yyjsonreadervalue) と同じ読み込み関数 `is_*`、`as_*`、`cast<U>()` があります。`cast<yyjson::json_array_view>()` と `cast<yyjson::json_object_view>()` は JSON の種類をチェックし、同じ値を参照するビューを返します。種類が一致しない場合は、`kind() == error_kind::type` となる `bad_cast` を送出します。例えば、配列を `json_object_view` にキャストすると、`expected an object, got an array` というメッセージが得られます。対応する `as_array()` と `as_object()` は種類が一致しない場合に `std::nullopt` を返します。

ポリシーを受け取るオーバーロードは、呼び出し元の読み込みで有効なポリシーに[読み込みポリシー](api-options.md#read-policies)を追加します。

### `json_array_view` と `json_object_view` { #json_array_view-and-json_object_view }

どちらのコンテナビューも、反復処理、`size()`、`empty()`、`operator[]`、`cast<U>()` に対応しています。オブジェクトのビューには `find(key)` と `contains(key)` もあります。`operator[]` は、キーがない場合や添字が範囲外の場合に `std::out_of_range` を送出します。添字をチェックしない [DOM 配列への添字アクセス](api-dom.md#array-operations)とはこの点が異なります。[caster での JSON 値の読み込み](rules-casters.md#reading-a-json-value-in-a-caster)を参照してください。

!!! note
    これらのビューには同梱のバックエンドまたは外部の yyjson 0.12.0 以降が必要です。
