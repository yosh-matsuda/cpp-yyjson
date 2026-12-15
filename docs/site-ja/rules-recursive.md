# 再帰型 { #recursive-types }

構造体は、範囲、マップ、`yyjson::indirect`、`std::unique_ptr`、`std::shared_ptr`、`std::variant` を介して自身と同じ型の値を保持できます。異なる構造体が互いに相手の型の値を保持することもできます。このような再帰型も、ほかの構造体と同じく、コンパイル時リフレクション、`VISITABLE_STRUCT` マクロ、ユーザ定義の caster のいずれかを使って JSON と相互に変換できます。

```cpp
using namespace yyjson;

struct Tree
{
    int value;
    std::vector<Tree> children;
};

auto tree = read<Tree>(R"({"value":1,"children":[{"value":2,"children":[]}]})");
// -> Tree{1, {Tree{2, {}}}}
auto json = write(tree);
// -> {"value":1,"children":[{"value":2,"children":[]}]}
```

再帰型の読み込みでは階層ごとに関数を呼び出すため、深さを制限しなければ、入れ子が深すぎる JSON テキストでスタックオーバーフローが発生します。これを防ぐため、読み込み時には現在のスレッドで入れ子になっている再帰型の値を数えます。その数が `CPPYYJSON_RECURSION_DEPTH_LIMIT`（デフォルトは 256）を超えると、`yyjson::bad_cast` 例外が発生します。この上限は `cast`、`read<T>`、`read_into`、`merge_into` のすべてに適用されます。数え方は次のとおりです。

*   数えるのは再帰型の値だけです。ほかの型の入れ子の深さは型の定義で決まります。
*   構造体の値は 1 つにつき 1 回数えます。`std::shared_ptr<Tree>` など、その値を保持する型の組み込みの caster は数えません。`A` が `B` を保持し、その中で `A` を保持する場合など、互いに相手を保持する型では、`A` と `B` の両方を数えます。
*   再帰型かどうかは、コンパイル時リフレクションや `VISITABLE_STRUCT` マクロで検出したフィールドと、クラスのテンプレート引数から判定します。ユーザ定義の caster を持つクラスで、この方法ではフィールドを検出できない場合、caster がそのクラス自身の値を読み込んでも数に含めません。そのため、caster 自身が深さを制限する必要があります。
*   出力の深さは C++ オブジェクトの深さと同じなので、書き出しには上限がありません。`std::shared_ptr` が自身を保持するオブジェクトを指す場合など、値の間に循環があってはいけません。このような値を書き出すと、スタックオーバーフローが発生するまで再帰が続きます。

タグなしの `std::variant` は候補を順に試し、ある候補で失敗すると次の候補で値を読み直します。例えば、候補の 2 つの構造体がどちらも JSON オブジェクトを読み込み、内部に同じバリアントを保持しているとします。このように、2 つ以上の候補が同じバリアントを再び保持し、同じ種類の JSON 値を受け付ける場合、最も内側で読み込みに失敗すると、入れ子が 1 階層深くなるごとに読み込み時間が 2 倍になる可能性があります。そこで、読み込み時にはこのバックトラッキングを次のように制限します。

*   入れ子になったバリアントごとに、こうした候補のうち値を受け付けるものを数え、各階層の候補数を掛け合わせます。積の上限は 256 で、各階層に該当する候補が 2 つあれば 8 階層、3 つあれば 5 階層までです。
*   上限を超えると、これらの候補のいずれかで読み込みに失敗した時点で、バリアントは次の候補を試さずに `yyjson::bad_cast` 例外を送出します。
*   これらの候補のうち最初に試す候補で読み込める値は、引き続き `CPPYYJSON_RECURSION_DEPTH_LIMIT` までのどの深さでも読み込めます。

このようなバリアントでさらに深い値を読み込むには、[タグを付けて](rules-tags.md#tagged-variants)、タグが指定する候補だけを読み込みます。

上限を変更するには、`cpp_yyjson.hpp` をインクルードする前に `CPPYYJSON_RECURSION_DEPTH_LIMIT` を定義します。同名の CMake 変数を設定して、cpp-yyjson をリンクするすべてのターゲットで定義する方法もあります。`0` を指定すると、深さとバックトラッキングの両方の制限がなくなります。プログラムのすべての翻訳単位で同じ値を使う必要があります。

## 構造体自身と同じ型のフィールド { #fields-of-the-type-that-holds-them }

構造体は自身と同じ型のメンバを値として直接保持できません。範囲を使えば、そのような値をいくつでも保持できます。1 つだけ保持するには、[`yyjson::indirect<T>`](api-utilities.md#yyjsonindirect) を使います。`T` の値はヒープに格納され、コピー時にはその値も複製されます。読み書きでは `T` の値として扱います。`std::unique_ptr` を使う場合と異なり、構造体はコピー可能なままです。値はムーブで取り出すまで保持されます。

```cpp
using namespace yyjson;

struct Expr
{
    std::string op;
    std::optional<indirect<Expr>> lhs;
    std::optional<indirect<Expr>> rhs;
};

auto expr = read<Expr>(R"({"op":"+","lhs":{"op":"1"},"rhs":{"op":"2"}})");
auto copy = expr;        // copies the operands too
(*copy.lhs)->op = "x";   // expr is unchanged
auto json = write(expr);
// -> {"op":"+","lhs":{"op":"1"},"rhs":{"op":"2"}}
```

*   `indirect<T>` は `T` が読み込める JSON 値を読み込みますが、null は読み込めません。キーを省略できるようにするには、ほかの値と同じく `std::optional` で包んでください。null を扱うには `std::variant<std::monostate, indirect<T>>` を使ってください。
*   ムーブ後の `indirect` は値を保持していません。書き出そうとすると、`yyjson::indirect<T> has been moved from and holds no value to write` というメッセージを伴う `std::invalid_argument` 例外が発生します。`yyjson::validate` でも同じ例外が発生します。読み込むと新しい値が設定されます。
*   デフォルトコンストラクタはヒープ上に `T()` を構築し、`std::indirect` と同様に `explicit` です。このため、`indirect<U>` 型のフィールドを持つ構造体は `read<S>` が使う `S()` では値初期化できますが、`S{}` では値初期化できず、`std::default_initializable<S>` は false になります。`S` 自身に `indirect<S>` 型のフィールドを置くと、`S()` による構築が際限なく続きます。このフィールドは `std::optional`、最初の候補の構築が有限回で終わる `std::variant`、または範囲の中に置いてください。
*   クラス `T` は `T` またはその派生クラスから構築します。ほかの引数を使う場合は、`indirect<std::string>(std::in_place, "text")` のように `std::in_place` の後に指定します。`std::indirect` のコンストラクタは `T` を構築できる引数ならどれでも受け付けるため、この点だけインターフェースが異なります。C++20 のリフレクションでは、そのような引数から構造体を構築できるかどうかを調べて、構造体のフィールドを数えます。`std::indirect` を介してその構造体を保持するメンバがあると、同じ構造体を構築できるかどうかを再び調べることになり、コンパイルエラーになります。

C++26 の `std::indirect` も同じ方法で読み書きします。`yyjson::indirect` はどの規格でもこのライブラリ独自のクラスです。`std::indirect` を介して自身を保持する構造体では、`std::indirect` のコンストラクタが原因で C++20 の[リフレクション](rules-structs.md#reflection)がコンパイルエラーになることがあります。例えば、そのメンバが先頭にある場合はコンパイルエラーになります。C++26 のリフレクション（`-freflection`）と `VISITABLE_STRUCT` では、このような構造体も変換できます。C++20 のリフレクションでコンパイルする必要があるコードでは、`yyjson::indirect` を使ってください。

## コンテナの派生クラスを介した再帰 { #a-type-that-holds-itself-through-a-derived-container }

ある型の値は、次の `Twigs` のように標準コンテナから派生したクラスを介して、自身と同じ型の値を保持できます。書き出し時にはコンテナの要素をたどります。再帰を止めるため、`writable` は同じフィールドを再度検査しません。このため、再帰的な要素に書き出せないフィールドがあると、変換方法の選択に次のような影響があります。

```cpp
struct Twig;
struct Twigs : std::vector<Twig> {};
struct Twig
{
    int* raw;  // cannot be written
    Twigs kids;
};
```

*   `Twigs` を保持し、`std::string_view` に変換できる構造体は、`writable` の検査に失敗することがあります。バージョン 2.2 では、GCC で文字列を書き出していました。Clang では制約が自身に依存するため、書き出しが拒否されていました。引き続き文字列を書き出すには、構造体の文字列変換を呼び出す caster を定義してください。
*   構造体が `Twig` を保持し、`final` の caster を持つ場合を考えます。`to_json` にオーバーロードがある場合や、テンプレートの場合は、`writable` が false を返すことがあります。バージョン 2.2 では caster を使って構造体を書き出していました。`to_json` の宣言を 1 つにするか、`final` を外してください。
*   `T` の `to_json` が、`Twigs` を保持する構造体のコンテナを返す場合を考えます。`to_json` にオーバーロードがある場合や、テンプレートの場合は、`yyjson::write(t)` がコンパイルエラーになるにもかかわらず `writable<T>` が true を返すことがあります。戻り値にユーザ定義の caster を持つ別のフィールドが含まれる場合も同様です。バージョン 2.2 では、GCC で false を返し、マップの caster を使って `T` のマップを書き出せました。Clang では制約が自身に依存するため、問い合わせが拒否されていました。
*   caster の戻り値の一部が文字列に変換できる場合、バージョン 2.2 では GCC でその部分を文字列として書き出せました。2.3 では `T` やそれを含む型の書き出しがコンパイルエラーになるにもかかわらず、`writable<T>` が true を返すことがあります。
*   caster の戻り値が再び `T` を保持していると、`writable<T>` 自体がコンパイルエラーになります。
*   ある範囲に `to_json` が 1 つだけあり、`Twigs` を保持する構造体のコンテナを返す場合を考えます。元の範囲の要素を書き出せる場合でも、`writable` が false を返すことがあります。バージョン 2.2 では、GCC で caster を使わずにそれらの要素を書き出せました。
*   再帰的なマップでは、caster が書き出し可能な要素のベクタを返す場合でも、書き出しの可否の検査に失敗することがあります。元のマップに戻る経路は、別のコンテナの派生クラスを経由することも、通常のコンテナを経由することもあります。例えば、`Berries` のキーに対応する値の構造体が `std::vector<std::variant<int*, Berries>>` を保持する場合があります。バージョン 2.2 では、GCC でこのマップを caster を使って書き出していました。Clang では制約が自身に依存するため、書き出しが拒否されていました。引き続き配列として書き出すには、インプレースの caster でベクタを `yyjson::writer::value_ref` に代入してください。
*   ユーザ定義の caster には、引数が `yyjson::writable` を満たすことを要求するテンプレート `to_json` を定義できます。コンテナから派生した再帰型がその型を含むと、外側の型の `writable` がコンパイルエラーになることがあります。バージョン 2.2 では、GCC で外側の型の caster が値を書き出すときに、この制約を適用せずに済むことがありました。`to_json` を `const T&` を受け取る関数として宣言してください。
