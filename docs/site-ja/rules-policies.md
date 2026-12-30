# 読み込みポリシー { #read-policies }

読み込みポリシーを指定すると、[デフォルトの規則](validation.md#what-a-read-checks)では受け入れる JSON を読み込み時に拒否します。[キーの欠落と重複の例](validation-and-errors.md#reject-missing-or-duplicate-keys)と[未知のキーの例](unknown-keys-and-values.md#reject-unknown-keys)を参照してください。各ポリシーはタグです。

| ポリシー | 読み込み時に `yyjson::bad_cast` を送出する条件 |
| --- | --- |
| `yyjson::reject_unknown_keys` | 構造体に読み込むオブジェクトに、その構造体のどのフィールドにも対応しないキーがある場合 |
| `yyjson::reject_missing_keys` | 構造体に読み込むオブジェクトに、デフォルト値のないフィールドのキーがない場合。`std::optional` のフィールドと、`yyjson::default_` または `yyjson::default_from<f>` を指定したフィールドにはデフォルト値があります。 |
| `yyjson::reject_null_as_missing` | `std::optional` 型のフィールドに、[通常はキーの省略と同じ扱いになる `null`](validation.md#null-in-a-stdoptional) が指定された場合 |
| `yyjson::reject_duplicates` | 構造体、マップ、キーと値のペアのタプルに読み込むオブジェクトに同じキーが 2 回現れる場合、または集合に読み込む配列に同じ要素が 2 回現れる場合 |
| `yyjson::strict` | `reject_missing_keys`、`reject_null_as_missing`、`reject_duplicates` のいずれかが入力を拒否する場合 |

`yyjson::strict` は未知のキーを拒否しません。そのため、新しいバージョンで書き出した JSON を `strict` で読み込んでも、そのバージョンで追加されたキーを受け入れられます。これらのキーも拒否するには、`strict` と一緒に `yyjson::reject_unknown_keys` を指定するか、[構造体を閉じます](validation.md#closed-structs)。

## 読み込みポリシーの指定 { #giving-the-policies }

ポリシーは `ReadFlag` の後に指定します。数と順序は任意です。

```cpp
struct Point
{
    int x;
    int y;
};

auto p = yyjson::read<Point>(R"({"x":1,"y":2})", yyjson::strict);
auto q = yyjson::read<Point>(R"({"x":1,"y":2})", yyjson::ReadFlag::AllowComments, yyjson::strict, yyjson::reject_unknown_keys);
yyjson::read<Point>(R"({"x":1})", yyjson::strict);
// throws: the required key "y" is missing (line 1, column 1, pos 0); reading the key "y" of Point
```

`read<T>`、`read_into`、`merge_into`、`cast<T>`、および JSON の値のメンバ関数 `cast<T>` にポリシーを指定できます。

構造体を読み込むたびに使うポリシーを、[`yyjson::annotate`](api-annotations.md#yyjsonannotationst-yyjsonannotate) の設定として構造体に宣言することもできます。

```cpp
struct Request
{
    std::string method;
    std::optional<int> id;
};

template <>
inline constexpr auto yyjson::annotations<Request> = yyjson::annotate(yyjson::reject_unknown_keys);

yyjson::read<Request>(R"({"method":"get","verbose":true})");
// throws: the object has a key that is not allowed at /verbose (line 1, column 27, pos 26); reading Request
```

構造体のポリシーは、その構造体に読み込むオブジェクトだけに適用されます。構造体のフィールドの型には適用されません。読み込み時には、呼び出し時に指定したポリシーと構造体のポリシーを併用します。どちらのポリシーも検証を追加するだけで、もう一方の検証を無効にはできません。

[ユーザ定義の caster](rules-casters.md#user-defined-casters) が `from_json` 内で値をキャストする場合、その値の読み込みには外側の呼び出しで指定したポリシーを使います。

## 各ポリシーの検証内容 { #what-the-policies-check }

*   `reject_unknown_keys`：フィールドのキーと[タグ](rules-tags.md#tagged-variants)のキーは既知のキーです。[スキップするフィールド](rules-fields.md#skipped-fields)のキーは未知のキーです。マップはすべてのキーを受け入れます。呼び出し時に指定したポリシーは、読み込むすべての構造体に適用されます。[`yyjson::one_of_variant`](rules-variants.md#exactly-one-alternative) が数える候補や、[`yyjson::matches<T>`](rules-conditions.md#values-of-the-dom-that-read-as-a-type) で指定した型も対象です。そのため、`yyjson::not_`、`yyjson::if_then_else`、設定 `yyjson::one_of`、`yyjson::one_of_variant` では、このポリシーを指定しないときに拒否する値を、指定すると受け入れることがあります。JSON Schema の `additionalProperties: false` でも同じことが起こります。
*   `reject_missing_keys`：省略できるのはデフォルト値のあるフィールドだけです。デフォルト値があるのは、`std::optional` のフィールド、[`yyjson::default_` または `yyjson::default_from<f>`](rules-fields.md#default-values-and-required-keys) を指定したフィールド、`yyjson::default_` を指定した構造体のフィールドです。`std::optional` を包む[透過構造体](rules-fields.md#a-struct-as-the-value-of-its-field)と、caster の [`presence_type`](rules-casters.md#presence-type) でこれらの型を指定した型にもデフォルト値があります。ポインタ、`std::monostate` を含む `std::variant`、`yyjson::nullable`、[`yyjson::indirect`](api-utilities.md#yyjsonindirect) ではキーが必要です。[タグのない `std::variant`](rules-variants.md#untagged-variants) は、構造体の候補に必要なキーが 1 つでも欠けていると、その候補にオブジェクトを読み込みません。ほかの候補を試すので、マップや `yyjson::value` の候補には引き続きオブジェクトを読み込めます。
*   `reject_null_as_missing`：`std::optional<U>` 型のフィールドでは、通常ならキーの省略と見なす `null` だけを拒否します。内側の型 `U` が `null` を読み込める場合、このポリシーは読み込みに影響しません。オブジェクトのメンバがこの optional を包む透過構造体の場合や、caster の [`presence_type`](rules-casters.md#presence-type) でこの optional を指定した型の場合も同様です。
    このポリシーは配列の要素、マップの値、ルートには影響しません。`yyjson::as_array` で位置が固定されたフィールドでは、通常ならキーの省略と見なす `null` を、このポリシーの有無にかかわらず拒否します。
    `yyjson::indirect<std::optional<int>>` のフィールドは `null` を受け入れ、optional の値を保持します。そのメンバが最初に現れたときの値が `null` なら、`read_into` は `T()` でのフィールドの値を保持します。
*   `reject_duplicates`：構造体、マップ、マルチマップ、キーと値のペアのタプル、タグ付きバリアントのオブジェクトは、重複するキーを拒否します。`std::set` と `std::unordered_set` は重複する要素を拒否します。`std::multiset` は受け入れます。

`merge_into` は JSON パッチにポリシーを適用します。

*   `reject_unknown_keys` と `reject_duplicates` はパッチのキーを検証します。
*   パッチで省略したキーに対応するフィールドはマージ後のオブジェクトに残るため、`reject_missing_keys` はそのキーを検証しません。`null` を指定するとフィールドが `T()` での値になるため、デフォルト値のないフィールドでは `null` を拒否します。
*   `reject_null_as_missing` はマージ後のオブジェクトのフィールドには適用されません。
*   パッチで値全体を置き換える場合は、すべてのポリシーを適用してその値を読み込みます。

## 読み込みポリシーのコスト { #the-cost-of-the-policies }

ポリシーを指定しない読み込みでは、キーを検証しません。ポリシーを指定した `read<T>`、`read_into`、`merge_into` は、キーの並びが構造体のフィールドの並びと異なる場合に限り、想定外のメンバや欠落したメンバがないかを検証します。JSON の値の `cast<T>` は、構造体に読み込むオブジェクトごとにキーを検証します。`read<T>` が一時ドキュメントに読み込む値についても同様です。

`yyjson::strict` または `yyjson::reject_duplicates` を指定して `std::map`、`std::unordered_map`、`std::flat_map` の直接読み込みに成功する場合、マップに値を格納しながら重複を検出します。`read<T>`、`read_into`、置換後の値を読み込む `merge_into` では、1 回の走査で済みます。既存のマップへのマージでは、パッチを適用する前に重複を検証します。マルチマップ、ペアの範囲、オブジェクトを読み込むタプルでも、読み込み前に重複を検証します。DOM のキャストでは、メンバ数が 16 以下のオブジェクトについては、キーのペアごとに比較します。それより大きいオブジェクトではキーをソートします。
