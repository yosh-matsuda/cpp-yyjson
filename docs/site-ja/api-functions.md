# データバインディング関数 { #data-binding-functions }

C++ の型が分かっている場合は、これらの関数を使ってください。[Direct Read/Write の実行例](direct-read-write.md)で一連の処理を確認できます。入力の構造が一定でない場合や、入力の一部しか必要ない場合は、[ドキュメントをパースして個々の値をキャストしてください](api-dom-functions.md)。

| 呼び出し | 結果 |
| --- | --- |
| [`read<T>(text)`](#yyjsonreadt) | 新しい `T` を返します。 |
| [`read_into(text, t)`](#yyjsonread_into-yyjsonmerge_into) | `t` を置き換え、その記憶領域を再利用できます。 |
| [`merge_into(patch, t)`](#yyjsonread_into-yyjsonmerge_into) | JSON Merge Patch で `t` を更新します。 |
| [`write(t)` または `write(t, out)`](#yyjsonwrite) | データを所有する文字列を返すか、`out` を上書きします。 |
| [`emit_object(fn)` または `emit_array(fn)`](#emit) | 書き出し時に `fn` を呼び出す、書き出し可能な値を返します。 |
| [`write_to(t, sink)`](#yyjsonwrite_to) | JSON を分割してコールバックに渡します。 |
| [`validate(t)` または `write(t, with_validation)`](#yyjsonvalidate-yyjsonwith_validation) | 出力の制約を検査し、指定に応じて JSON を生成します。 |

データバインディング API と DOM は同じ[変換規則](conversions.md)を使います。`write(t)` は `value(t).write()` と同じテキストを生成します。オブジェクトに[重複するキー](validation.md#repeated-keys)がない限り、`read<T>(json)` は `read(json).cast<T>()` と同じ値を返します。テストスイートでは、[JSONTestSuite](https://github.com/nst/JSONTestSuite)、実際のドキュメント、ランダムな入力を使って 2 つの読み込み経路を比較します。

データバインディング API が読み込みと書き出しを直接行うのは、同梱のバックエンドまたは外部の yyjson 0.12.0 以降を使う場合だけです（「[バックエンドのバージョン](api-build.md#backend-versions)」を参照）。

## `yyjson::read<T>`

JSON 値を 1 つパースし、新しい `T` を返します。`read<int>("42")` のように、ルートにはスカラーも指定できます。

```cpp
template <typename T, typename... Policies>
T read(std::string_view json_string, Policies... policies);
template <typename T, typename... Policies>
T read(std::string_view json_string, ReadFlag flag, Policies... policies);
```

`T` は[読み込み可能](api-concepts.md#yyjsonreadablet-yyjsonwritablet)でなければなりません。省略可能な [`ReadFlag`](api-options.md#yyjsonreadflag) を渡す場合は、`yyjson::strict` などの[読み込みポリシー](api-options.md#read-policies)より前に指定してください。`Policies` にそれ以外の引数を指定すると、コンパイルエラーになります。

送出する例外は次のとおりです。

*   [`yyjson::read_error`](api-exceptions.md#yyjsonread_error)：JSON が不正な場合に送出します。
*   [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast)：JSON を `T` に変換できない場合に送出します。`path()` と `position()` を使って[エラーの箇所を特定してください](rules-errors.md#conversion-errors)。
*   `std::invalid_argument`：`flag` に `ReadFlag::ReadInsitu` が含まれる場合に送出します。この関数は `std::string_view` をインプレースでパースできません。

```cpp
using namespace yyjson;

struct Point
{
    int x;
    int y;
};

auto points = read<std::vector<Point>>(R"([{"x":1,"y":2},{"x":3,"y":4}])");
// -> {{1, 2}, {3, 4}}
```

**文字列の所有権：** 関数から戻るときに、パーサの記憶領域が解放されることがあります。`read<T>`、`read_into`、`merge_into` は、結果に `std::string_view` や `const char*` などの借用値が含まれるかどうかを検査します。テキストの保存には `std::string` を使ってください。文字列を借用するには、[ドキュメントからキャスト](api-dom-functions.md#yyjsoncast)し、そのドキュメントを保持してください。[変換関数](rules-casters.md#translator)は `from_json` の実行中に限り `std::string_view` を受け取れます。

この検査は `extra_keys` と `pattern_properties` のマップも対象としますが、すべての借用値を検出できるわけではありません。特に、独自のレンジは、保持する文字列をすべてコピーする必要があります。「[所有権の検査の限界](api-concepts.md#limits-of-the-ownership-check)」を参照してください。

### 直接読み込みとドキュメントへのフォールバック { #direct-reads-and-the-fallback-to-a-document }

特定の入力でどの経路を使うかを簡単に予測する方法は、「[読み込みにドキュメントが必要な場合](read-paths.md)」を参照してください。直接読み込みでは次のものを扱えます。

*   数値、文字列、`bool`、`nullptr`、レンジ、マップ、およびその他の[標準ライブラリの型](rules-standard.md#standard-library-types)
*   コンパイル時リフレクションまたは `VISITABLE_STRUCT` マクロで変換する構造体
*   ユーザのコールバックを必要としないタグなしの `std::variant`、またはタグで選択肢が決まる[タグ付きバリアント](rules-tags.md#tagged-variants)
*   タプルに類似した型。配列から読み込む場合と、各要素がキーと値のペアで、オブジェクトから読み込む場合が対象です。
*   [変換関数の `from_json`](rules-casters.md#translator)。パラメータの型で値を読み込んでから変換します。
*   [`yyjson::json_view`](rules-casters.md#reading-a-json-value-in-a-caster) を引数に取り、文字列のビューを受け取る `from_json`。ビューはその `from_json` が戻るまで有効です。

#### フィールドだけにドキュメントが必要な場合 { #when-only-a-field-needs-a-document }

DOM 値を引数に取るユーザ定義の `from_json` にはドキュメントが必要です。キーの型が `std::string` でないキーと値のペアを並べたタプルにも必要です。読み込み時には、その値だけに一時ドキュメントを使えます。レンジやマップの要素、または `std::variant` の選択肢がこのような値の場合は、入力全体を 1 つのドキュメントにパースすることがあります。`yyjson::as_array` の各要素の位置と末尾の要素にドキュメントが不要であれば、各要素を直接読み込めます。

ルートの構造体に複数のフィールドがあり、制約がない場合、`read<T>` と `read_into` はコンテナ型のフィールドを専用のドキュメントにパースできます。対象は `std::vector` と `std::deque` の要素、およびキーが `std::string` の `std::map` と `std::unordered_map` の値です。ただし、要素やマップの値の変換に DOM caster を使う場合に限ります。例えば、独自の型の値からなるベクタを 1 つのドキュメントにパースし、同じ階層にある大きな整数配列を直接読み込めます。入力にそのベクタがなければ、ベクタ用のドキュメントは不要です。

ただし、他のフィールド、必須キー、読み込みポリシー、または登録済みのシンクによっては、入力全体にドキュメントが必要になることがあります。この最適化は `merge_into` にも、このような構造体のレンジにも適用されません。

#### 独自のレンジとバリアント { #custom-ranges-and-variants }

直接読み込みの対象となる独自のレンジがルートにある場合、直接読み込みでは最初の `push_back` の前に構文を検査します。個々の要素をドキュメント経由でキャストすることもできます。登録済みの[読み込み専用の配列シンク](conversions.md#read-only-array-sinks)は、入力全体を格納したドキュメントから要素を受け取ります。

標準外のレンジであるというだけでは、ドキュメントは必要になりません。読み込みが成功しても、フォールバックによって `push_back` が繰り返し呼び出されることがあります。外部に副作用を及ぼすレンジでは、フォールバック時に同じ処理を繰り返さずに `append` を使えるよう、`array_sink<T>` を登録してください。

タグなしの `std::variant`、`yyjson::any_of_variant`、`yyjson::one_of_variant` は、ネストした型も含め、いずれかの選択肢が次のコールバックのいずれかを呼び出す可能性がある場合にドキュメントを使います。

*   ユーザ定義の `from_json` または `yyjson::with_caster`
*   `yyjson::satisfies` の述語、`yyjson::default_from` の関数、またはプログラムでその型の caster を定義できる `yyjson::matches`
*   `yyjson::pattern`、`yyjson::pattern_properties`、または形式「regex」に対応する `yyjson::pattern_matcher<>`
*   ライブラリが検査しないその他の `yyjson::format_assertion` に対応する `yyjson::format_checker<>`

DOM のキャストでは、コールバックを実行せずに、キーやフィールドの型から選択肢を除外できます。その選択肢を直接試すと、`cast<T>` が受け入れる入力に対してコールバックが例外を送出するおそれがあります。

ルートが複数のフィールドを持つ通常の構造体の場合、`read<T>` と `read_into` はドキュメントの対象をタグなしの `std::variant` または `yyjson::any_of_variant` に限定できます。バリアントは入力オブジェクトの最後のメンバでなければなりません。読み込み時には、選択肢を試す前にオブジェクトがそこで終わることを確認します。この場合、それより前のメンバを処理し直す必要はありません。ただし、読み込みポリシー、必須フィールド、制約、`merge_into` によっては、入力全体のドキュメントが必要になることがあります。

#### 制約、再試行、エラー { #constraints-retries-and-errors }

[制約](rules-checks.md#the-cost-of-constraints)によっては、JSON 値の比較にドキュメントが必要です。直接読み込みでは、サイズの上限や下限を検査する前に、セットの要素数やマップのメンバ数を数えることもあります。この追加の走査にドキュメントは不要です。

`read<T>` が直接読み込むかどうかは `flag` にも依存します（「[`yyjson::read<T>` のフラグ](api-options.md#flags-of-yyjsonreadt)」を参照）。

サポート対象の厳密な JSON では、`read<T>` はドキュメントを作成せずに変換の失敗を報告できます。例えば、`items` で指定した数値の上限や下限に違反する要素を特定できます。その場合も、構文を検査するためにテキストを走査することがあります。

`cast<T>` も同じ値を拒否します。正しい JSON に複数の変換エラーがある場合、`read<T>` と `read_into` がどのエラーを報告するかは保証されません。ドキュメントのキャストでは、フィールドを変換する前にオブジェクトのキーやプロパティ数を理由に変換を拒否することがあります。`cast<T>` と `merge_into` は、個々のフィールドより先にオブジェクト全体を検査することもあります。

JSON が不正な場合、`read<T>` は DOM パーサで再試行し、そのパーサの `yyjson::read_error` を報告します。指数部が 6 桁以上の数値や `adjacent_tag` でタグを付けたフィールドの重複など、正しい入力でも再試行とキャストが必要な場合があります。

再試行により、同じ値に対して `from_json` が複数回呼び出されることがあります。コールバック自体が例外を送出した場合、その呼び出しを再試行せずに例外が伝播します。コンストラクタ、変換、コンテナ操作、メモリ割り当てが片方の経路でのみ例外を送出することもあります。例えば、直接読み込みでは、DOM のキャストがスキップするタグなしの選択肢を構築することがあります。

## `yyjson::read_into`, `yyjson::merge_into`

**置き換え**には `read_into` を、**パッチの適用**には `merge_into` を使ってください。どちらも `const` ではなくムーブ代入が可能な `T` をインプレースで更新します。例は「[更新とメモリの再利用](updates-and-memory-reuse.md)」を参照してください。

```cpp
template <typename T, typename... Policies>
void read_into(std::string_view json_string, T& t, Policies... policies);
template <typename T, typename... Policies>
void read_into(std::string_view json_string, T& t, ReadFlag flag, Policies... policies);

template <typename T, typename... Policies>
void merge_into(std::string_view json_string, T& t, Policies... policies);
template <typename T, typename... Policies>
void merge_into(std::string_view json_string, T& t, ReadFlag flag, Policies... policies);
```

`read_into` は [`read<T>`](#yyjsonreadt) と同じ方法で[直接読み込みとドキュメントへのフォールバック](#direct-reads-and-the-fallback-to-a-document)を行います。`read_into` ではコンテナやバリアントのフィールドだけにドキュメントが必要な場合でも、`merge_into` では入力全体にドキュメントが必要になることがあります。

どちらの関数にも同じ[読み込みポリシー](api-options.md#read-policies)を指定できます。`merge_into` はポリシーを[パッチ](rules-policies.md#what-the-policies-check)に適用します。どちらも文字列の記憶領域やレンジの要素を再利用できます。キーが `std::string` で、比較に標準の `std::less`、`std::greater`、`std::equal_to` のいずれかを使う場合、`read_into` はマップのノードを再利用できます。

**失敗した場合**、どちらの関数も [`read<T>`](#yyjsonreadt) と同じ例外を送出することがあります。更新対象は有効な状態を保ちますが、内容は未規定です。置き換えに失敗しても元の値を保持する必要がある場合は、まず新しい値を読み込んでください。

### 置き換え { #replacement }

`read_into` は `t` に `t = read<T>(json_string, flag, policies...)` と同じ値を設定します。フィールドのデフォルト値は、[デフォルト値のプロバイダ](api-annotations.md#yyjsondefault_-yyjsondefault_from)が提供しない限り、値初期化した `T()` から取得します。

*   JSON オブジェクトにないフィールドにはデフォルト値を設定します。
*   JSON オブジェクトにないキーはマップから削除します。
*   レンジの要素は JSON 配列の要素と完全に一致します。

### マージパッチ { #merge-patches }

`merge_into` は、以下に示す型に応じた例外を除き、[JSON Merge Patch（RFC 7396）](https://www.rfc-editor.org/rfc/rfc7396) に従います。JSON オブジェクトを次の対象にマージします。

*   コンパイル時リフレクションまたは `VISITABLE_STRUCT` マクロで変換する構造体
*   `std::string` 型のキーが一意なマップ
*   [タグ付きバリアント](rules-tags.md#tagged-variants)が保持する選択肢
*   上記のいずれかの型を格納する `std::optional` または `yyjson::indirect` で、値を保持しているもの

空の `std::optional`、値を持たない `yyjson::indirect`、マップの新しいキー、`yyjson::write(t)` が省略するフィールド（宣言したデフォルト値と等しいフィールドなど）は、マージ前の値がないものとして扱います。この場合、`merge_into` はパッチのオブジェクトから値が `null` のメンバを再帰的に削除し、`read<T>` と同じ検査をすべて行って新しい値を読み込みます。配列の `null` 要素は残ります。

タグが[タグ付きバリアント](rules-tags.md#tagged-variants)の別の選択肢を指定すると、値が置き換わります。`merge_into` は空の `std::optional` に読み込む場合と同じ方法で、JSON オブジェクトから新しい選択肢を読み込みます。元の選択肢のメンバは引き継ぎません。これは、オブジェクトに指定のないメンバを保持する RFC 7396 の規則の例外です。

JSON オブジェクトの各メンバは、そのキーに対応するフィールドまたはマップの値に次のようにマージされます。

*   `null` の場合、フィールドにはデフォルト値を設定し、マップからはキーを削除します。
*   JSON オブジェクトは同じ方法でマージしますが、フィールドまたはキーに値がない場合は前述の方法で読み込みます。
*   それ以外の値の場合は、`read_into` で読み込むときと同様に、フィールドまたはマップの値を置き換えます。したがって、JSON 配列はレンジ全体を置き換えます。

オブジェクトに指定のないフィールドやキーは元の値を保持します。オブジェクトに同じキーが 2 回出現した場合、そのキーを持つメンバのうち、どれをどの順序で適用するかは[未規定](validation.md#repeated-keys)です。

制約のある構造体では、`merge_into` は `t` を変更する前に `t` を 1 回シリアライズし、[マージ後のオブジェクトを検査します](rules-checks.md#how-constraints-are-checked)。マージ結果は、パッチにないフィールドの検査も含め、そのオブジェクトを読み込む場合と同じ制約を満たす必要があります。

入力の JSON 値がオブジェクトでない場合、`merge_into` は `read_into` と同じ方法で `t` に読み込みます。したがって、`null` を読み込むと、構造体やマップの場合は `yyjson::bad_cast` を送出し、構造体やマップを格納する `std::optional` の場合は `std::nullopt` を設定します。

```cpp
using namespace yyjson;

struct Config
{
    std::string name;
    int retries = 3;
    std::map<std::string, int> limits;
};

auto config = Config{"a", 5, {{"cpu", 2}, {"memory", 4}}};
merge_into(R"({"retries":null,"limits":{"cpu":8,"memory":null,"disk":1}})", config);
// -> {"a", 3, {{"cpu", 8}, {"disk", 1}}}
read_into(R"({"name":"b"})", config);
// -> {"b", 3, {}}
```

### 全体を置き換える値 { #values-replaced-as-a-whole }

次の値はデフォルト値に戻してから置き換えます。

*   ユーザ定義の caster、[変換関数](rules-casters.md#translator)、または[インプレース変換関数](rules-casters.md#reading-into-an-existing-field)で変換するフィールド（caster が値全体を読み込むため）。
*   `std::atomic` など、ムーブ代入できないフィールドを持つ構造体。`read<T>` と同じ方法で読み込みます。
*   `yyjson::object` 型のフィールド。JSON オブジェクトでフィールド全体を置き換えます。

同じ JSON 文字列を 2 回マージしても結果は 1 回だけマージした場合と同じで、`merge_into` は直接読み込みが途中で失敗してドキュメントにフォールバックする際にこの性質を利用します。例外は、オブジェクトに[同じキーが 2 回](validation.md#repeated-keys)出現する文字列です。その結果は未規定です。

!!! note
    Clang と libstdc++ の組み合わせでは、デフォルトメンバ初期化子、デフォルト化した `operator==`、自身の型の `std::map` を持つ構造体に対して、`std::is_default_constructible_v` は `false` になります。この場合、`merge_into` はその構造体にマージせず、構造体を置き換えます。デフォルトメンバ初期化子またはデフォルト化した `operator==` を削除すると、この動作を回避できます。

## `yyjson::write`

[書き出し可能](api-concepts.md#yyjsonreadablet-yyjsonwritablet)な値をシリアライズします。デフォルトではコンパクトな JSON を生成します。インデントやエスケープを指定するには、[`WriteFlag`](api-options.md#yyjsonwriteflag) を渡してください。制約を検査するには、最後の引数に [`with_validation`](#yyjsonvalidate-yyjsonwith_validation) を渡してください。

```cpp
template <typename T>
json_string write(const T& t, WriteFlag flag = WriteFlag::NoFlag);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag = WriteFlag::NoFlag);

template <typename T>
json_string write(const T& t, emit_defaults_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, emit_defaults_t);
template <typename T>
void write(const T& t, std::string& out, emit_defaults_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, emit_defaults_t);
```

*   **`out` を指定しない場合**、戻り値は出力バッファを所有する [`yyjson::json_string`](api-references.md#yyjsonjson_string-yyjsonkey_string) です。
*   **`out` を指定した場合**、`write` は文字列の内容を置き換え、確保済みの容量を再利用します。`out` を `t` として渡したり、`out` の内部を指すビューやポインタを `t` に含めたりしないでください。

同じフラグを指定すると、`write(t, flag)` と `write(t, out, flag)` の出力は、どちらも `value(t).write(flag)` の出力とバイト単位で一致します。

直接書き出しで `out` の容量が不足すると、文字列は既存のバイト列をより大きなバッファにコピーします。新しいバッファに大量のデータを 1 回だけ書き出す場合は、`write(t)` のほうが速いことがあります。繰り返し書き出す場合は `out` を再利用してください。

<a id="output-capacity"></a>出力サイズが分かっている場合は、書き出す前に、それより大きい値で `out.reserve` を呼び出してください。書き出し処理は、値を書き出す前に、その値が必要とする可能性のある最大の長さを確保します。文字列では入力の 1 バイトにつき 6 バイトと小さな定数の合計、数値では最大 48 バイトです。この余裕がないと、最終的なテキストが収まる場合でも、`out` の容量が 2 倍以上に増えることがあります。再利用する文字列は、増えた容量を維持します。

[`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error) でシリアライズに失敗すると、上記のオーバーロードでは `out` が空になります。[検証](#yyjsonvalidate-yyjsonwith_validation)に失敗した場合は、元のテキストがそのまま残ります。

[`yyjson::emit_defaults`](api-annotations.md#yyjsonemit_defaults) を指定すると、宣言したデフォルト値と等しいため通常は省略されるフィールドも出力されます。空のオプショナルフィールドと[番兵値](api-annotations.md#yyjsondefault_-yyjsondefault_from)は引き続きオブジェクトから省略されます。このタグは、caster がシリアライズする構造体も含め、呼び出しで扱うすべての構造体に適用されます。

```cpp
using namespace yyjson;

struct Point
{
    int x;
    int y;
};

auto json = write(std::vector<Point>{{1, 2}, {3, 4}});
// -> [{"x":1,"y":2},{"x":3,"y":4}]

auto batches = std::vector<std::vector<Point>>{{{1, 2}}, {{3, 4}, {5, 6}}};
auto out = std::string();
for (const auto& points : batches)
{
    write(points, out);
    std::cout << out << std::endl;
}
// [{"x":1,"y":2}]
// [{"x":3,"y":4},{"x":5,"y":6}]
```

### 直接書き出しと一時ドキュメント { #direct-output-and-temporary-documents }

書き出し処理は、次の型を出力バッファに直接シリアライズします。

*   数値、文字列、`bool`、`nullptr`、レンジ、マップ、およびその他の[標準ライブラリの型](rules-standard.md#standard-library-types)
*   コンパイル時リフレクションまたは `VISITABLE_STRUCT` マクロで変換する構造体
*   `yyjson::reader` と `yyjson::value` の値
*   ユーザ定義の `to_json` が返す値、および[emitter](rules-casters.md#writing-members-with-an-emitter)を引数に取る `to_json` の出力

`writer::value_ref`、`writer::array_ref`、`writer::object_ref` のいずれかに[値を書き込む](rules-casters.md#writing-into-a-json-value-in-a-caster)ユーザ定義の `to_json` には、ドキュメントが必要です。このような caster で変換するオブジェクトは 1 つの一時ドキュメント内に構築し、周囲のオブジェクトは引き続き直接書き出します。ドキュメントのサイズが 1 メガバイトに達すると、書き出し処理はそのドキュメントを解放して新しいものを使い始めるため、大量のデータを書き出しても、このようなオブジェクトの数に応じてメモリ使用量が増えることはありません。コストについては「[C++ の値を変換する caster の作成](performance.md#write-casters-that-convert-c-values)」を参照してください。

## `yyjson::emit_object`, `yyjson::emit_array` { #emit }

専用の構造体や caster を定義せずにローカル変数からオブジェクトや配列を組み立てるには、コールバックを使います。**何を書き出すか**はコールバックで決めます。**バイト列の出力先**は [`write`](#yyjsonwrite) または [`write_to`](#yyjsonwrite_to) で指定します。

```cpp
const std::vector<int> scores{7, -1, 9};
auto accepted = yyjson::emit_array([&](yyjson::array_emitter& out) {
    for (int score : scores)
        if (score >= 0) out.emplace_back(score);
});
auto report = yyjson::emit_object([&](yyjson::object_emitter& out) {
    out.emplace("count", scores.size());
    out.emplace("accepted", accepted);
});

auto array = yyjson::write(accepted);
auto object = yyjson::write(report);
```

```json
[7,9]
```

```json
{"count":3,"accepted":[7,9]}
```

どちらの関数も、コールバックを呼び出さずに値として保持します。左辺値はコピーし、右辺値はムーブできます。書き出し時には、保持したコールバックを `const` 参照経由で呼び出し、対応する [emitter](api-casters.md#yyjsonobject_emitter-yyjsonarray_emitter) を参照で渡します。参照でキャプチャしたものは最後の書き出しが終わるまで有効にしてください。emitter はコールバックの実行中だけ使ってください。

ルートを書き出すたびに、コールバックが同期的に呼び出されます。戻り値は `write(report, out)` で再利用したり、`write_to(report, sink)` に渡したりできます。コールバックが送出した例外は呼び出し元に伝わります。コールバックが終了する前に、出力先がバイト列を受け取ることがあります。`yyjson::value(report)` で DOM を構築することもできます。

戻り値は[書き出し専用で、読み込みには使えません](api-concepts.md#yyjsonreadablet-yyjsonwritablet)。[書き出し用スキーマ](api-schema.md#yyjsonjson_schema-yyjsonschema_options)が示すのは、オブジェクトか配列かだけです。caster で emitter を使う場合と同様に、`with_validation` は `emplace` や `emplace_back` に渡した C++ の値を検査しません。これらの値に制約がある場合は、書き出す前に[検証してください](#yyjsonvalidate-yyjsonwith_validation)。

## `yyjson::write_to`

JSON を生成しながらファイルに書き出したり、圧縮器に渡したりするには、`write_to` を使ってください。入力には、[書き出し可能](api-concepts.md#yyjsonreadablet-yyjsonwritablet)な C++ の値または DOM の値を指定できます。

```cpp
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, WriteFlag flag = WriteFlag::NoFlag);
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, emit_defaults_t);
template <typename T, typename Sink>
void write_to(const T& t, Sink&& sink, WriteFlag flag, emit_defaults_t);
```

`write_to` は `sink` を同期的に呼び出し、空でないチャンクを順番に渡します。コールバックは `std::string_view` を受け取り、戻り値の型は `void` です。ビューが有効なのは、コールバックから戻るまでです。コールバック内で入力を変更しないでください。

チャンクを連結すると、同じオプションを指定した [`write`](#yyjsonwrite) の出力とバイト単位で一致します。チャンクのサイズや分割位置に依存しないでください。JSON のトークンや UTF-8 の 1 文字の途中で分割されることがあります。

### ファイルに書き出す { #write-to-a-file }

ファイルへの書き込みに失敗したときにシリアライズを中断するには、ストリームの例外を有効にしてください。

```cpp
#include <cpp_yyjson.hpp>
#include <fstream>
#include <vector>

void save(const std::vector<int>& ids)
{
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open("ids.json", std::ios::binary);
    yyjson::write_to(ids, [&](std::string_view chunk) {
        file.write(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    });
    file.close();
}
```

シリアライズ中やコールバック内で例外が発生すると、`write_to` はその例外を呼び出し元に伝えます。コールバックに渡したデータは取り消せません。データを渡し始める前に[検証](#yyjsonvalidate-yyjsonwith_validation)が必要な場合は、代わりに `write(t, with_validation)` を使ってください。`write_to` には `with_validation` を指定できません。

直接書き出しでは、JSON 全体をメモリに保持せずにバッファを再利用します。[一部の caster](#direct-output-and-temporary-documents) には引き続き一時ドキュメントが必要です。0.12.0 より前の外部 yyjson を使う場合、`write_to` は出力全体を生成してから `sink` を呼び出します。

## `yyjson::validate`, `yyjson::with_validation`

JSON の出力が不要で、[制約](api-constraints.md#constraints)を検査したい場合は、`validate(t)` を呼び出します。検査とシリアライズを 1 回の操作で行うには、`write(t, yyjson::with_validation)` を呼び出します。どちらも[書き出し可能](api-concepts.md#yyjsonreadablet-yyjsonwritablet)な型が必要です。

```cpp
template <typename T>
void validate(const T& t);
template <typename T>
void validate(const T& t, emit_defaults_t);

inline constexpr with_validation_t with_validation{};

template <typename T>
json_string write(const T& t, with_validation_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, with_validation_t);

template <typename T>
json_string write(const T& t, emit_defaults_t, with_validation_t);
template <typename T>
json_string write(const T& t, WriteFlag flag, emit_defaults_t, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, emit_defaults_t, with_validation_t);
template <typename T>
void write(const T& t, std::string& out, WriteFlag flag, emit_defaults_t, with_validation_t);
```

検証では、出力される JSON を読み込む場合と同じ制約を適用します。意図した出力に合わせてオプションを指定してください（`validate(t, emit_defaults)` は `write(t, emit_defaults)` が生成する表現を検査します）。検証に合格した場合、ほかの書き出しオプションが同じなら、`with_validation` の有無で出力は変わりません。

*   オブジェクトの検証では、キー、メンバ数、条件、`extra_keys` と `pattern_properties` のエントリを検査します。`std::multimap` に由来するものも含め、重複するキーを拒否します。
*   `as_array` を指定した構造体とユーザ定義の caster では、出力した配列または `to_json` が生成した JSON に制約が適用されます。
*   タグなしのバリアントでは、現在の選択肢で検証に失敗しても、別の選択肢が JSON を受け入れる場合があります。`one_of_variant` では、ちょうど 1 つの選択肢が一致する必要があります。

### 検証の失敗 { #validation-failures }

*   制約に違反すると [`yyjson::bad_cast`](api-exceptions.md#yyjsonbad_cast) が送出されます。`path()` は最初に拒否された値を JSON Pointer で示します。C++ の値を検査する場合、`position()` は空になり、`what()` はテキスト内の位置を省略します。読み込むと別のフィールドに入るキーには専用の診断メッセージがあります。
*   シリアライズにも失敗する場合、`with_validation` を指定した `write` は `bad_cast` よりもシリアライズエラーを優先して報告します。例えば、デフォルトのフラグで NaN を書き出すときの `yyjson::write_error` や、[隣接タグ](api-annotations.md#yyjsoninternal_tag-yyjsonadjacent_tag)が現在の選択肢と矛盾するときの `std::invalid_argument` です。
*   `validate` 自体は、タグやキーが競合すると、そのオブジェクトの制約を検査する前に `std::invalid_argument` を送出します。内部タグにはオブジェクトが必要で、異なるタグ値を置き換えることはできません。隣接タグを保持するフィールドは、現在の選択肢を指定する必要があります。名前のない `std::monostate` を書き出す際は、そのフィールドを省略する必要があります。`yyjson::extra_keys` または `yyjson::pattern_properties` のマップに、フィールドやタグのキーを含めてはなりません。
*   検査に失敗した場合は、シリアライズエラーが優先されるときでも `out` は変わりません。検証のためにシリアライズしたテキストを読み戻す必要がある場合、`write` は別の文字列を使い、検査が成功した後にのみ `out` と入れ替えます。それ以外の場合は、検証に成功すると[通常の書き出しの規則](#yyjsonwrite)が適用されます。

読み戻しによる検査については「[検証の順序とコスト](rules-checks.md#checking-a-value-before-writing)」を、一連の処理の例については「[書き出し前の検証](validation-and-errors.md#validate-before-writing)」を参照してください。

```cpp
struct Item
{
    std::string name;
    int count = 0;
};
template <>
inline constexpr auto yyjson::annotations<Item> = yyjson::annotate(yyjson::field("count", yyjson::minimum(0)));

auto items = std::vector<Item>{{"a", 1}, {"b", -1}};
yyjson::validate(items);
// throws yyjson::bad_cast: the number is less than the minimum 0 at /1/count; reading the key "count" of Item

auto out = std::string("previous");
yyjson::write(items, out, yyjson::with_validation);
// throws the same yyjson::bad_cast, and out stays "previous"
```
