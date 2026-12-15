# 再帰型とバリアント { #recursive-and-variant-types }

構造体の中に同じ型の値を持たせるには、[どこでネストを終えるか](#copy-a-chain-of-fallbacks)を決めます。フィールドの型に複数の候補がある場合は、[JSON 内にタグがあるか](#read-a-tag-beside-the-payload)を確認します。タグがなければ、[同じ入力が複数の候補に一致したときの処理](#choose-between-untagged-alternatives)を決める必要があります。

各例は個別の C++20 プログラムとしてビルドしてください。

## 子ノードを共有せずに再帰構造をコピーする { #copy-a-chain-of-fallbacks }

サービスごとに予備の接続先を指定でき、その接続先にもさらに予備を指定できるとします。元の設定を変えずに別の接続先を試したいので、予備の接続先も含めて設定全体をコピーします。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>

struct Service
{
    std::string host;
    std::optional<yyjson::indirect<Service>> fallback;
};

int main()
{
    const auto original = yyjson::read<Service>(
        R"({"host":"east","fallback":{"host":"west"}})");
    auto trial = original;
    trial.fallback.value()->host = "north";
    std::cout << yyjson::write(original) << '\n';
    std::cout << yyjson::write(trial) << '\n';
}
```

```text
{"host":"east","fallback":{"host":"west"}}
{"host":"east","fallback":{"host":"north"}}
```

`Service` は別の `Service` を直接保持できません。[`yyjson::indirect<Service>`](api-utilities.md#yyjsonindirect) は次のサービスをヒープに格納し、設定をコピーするときにそのサービスもコピーします。`std::unique_ptr` を使うと、暗黙のコピーコンストラクタが使えません。`std::shared_ptr` を使うと、どちらの設定からも同じ予備サービスを編集できてしまいます。

連鎖の終端を表すのが `std::optional` です。`fallback` がない場合、読み込み時には値を空のままにし、書き出し時にはキーを省略します。`indirect<Service>` を単独で使うと、各段階で別の `Service` をデフォルト構築し続け、止める手段がありません。最後のサービスで `"fallback":null` を書き出す必要がある場合は、代わりに `std::variant<std::monostate, yyjson::indirect<Service>>` を使ってください。

デフォルトでは、ネストが 256 段を超えるサービスを読み込むと `yyjson::bad_cast` が送出されます。もっと長い連鎖を扱う場合は、[再帰の上限](rules-recursive.md#recursive-types)を確認してください。この上限は書き出しには適用されないので、書き出す構造には循環を含めないでください。

## ペイロードと同じ階層のタグを読み込む { #read-a-tag-beside-the-payload }

`{"type":"deleted","data":{"id":42}}` では、`type` と `data` は同じ階層にあります。作成イベントも削除イベントも `id` しか持たないので、`data` だけを読み込んでも区別できません。そこで、タグを含む外側のオブジェクト全体を読み込みます。C++ 側では `data` フィールドに `adjacent_tag` を指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <variant>

struct Created { int id; };
struct Deleted { int id; };

struct Event
{
    std::variant<Created, Deleted, int> data;
};

template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::field("data",
        yyjson::adjacent_tag("type", {"created", "deleted", "count"})));

int main()
{
    auto event = yyjson::read<Event>(R"({"data":{"id":42},"type":"deleted"})");
    std::cout << std::get<Deleted>(event.data).id << '\n';
    event.data = 3;
    std::cout << yyjson::write(event) << '\n';
}
```

```text
42
{"type":"count","data":3}
```

タグはペイロードの後にあっても構いません。名前はバリアントの候補の型と同じ順序で並べるので、`int` を代入すると 3 番目の名前 `"count"` が選ばれます。別途更新が必要な `type` メンバはありません。[隣接タグ](rules-tags.md#adjacent-tag)はこのフィールドだけに適用され、ペイロードには数値も使えます。

`{"type":"deleted","id":42}` では、タグは識別対象のオブジェクトの中にあります。この場合は代わりに、[バリアント型に `internal_tag` を指定します](cpp-type-conversions.md#select-a-variant-by-a-tag)。このとき、名前を付けた候補の型はそれぞれ[オブジェクトを書き出す](rules-tags.md#internal-tag)必要があるため、件数だけを表す場合も `{"type":"count","value":3}` のように件数専用のフィールドが必要です。

## タグがない場合に候補の型を選ぶ { #choose-between-untagged-alternatives }

アカウントの検索には `id` または `name` を指定できます。古いクライアントは両方を送信することがあり、ID が不明なら `0` を指定します。ここでは、ID が不明なときに名前で検索するか、ID と名前がどちらも有効なときにどう扱うかで、バリアントを選びます。

*   C++ の型に変換できれば十分な場合は、`std::variant` を使います。`0` は `int` として有効です。
*   特定の候補に制約を設け、最初に一致した候補を採用するには、`yyjson::any_of_variant` を使います。例えば、ID を正の値に限定すれば、`0` は制約を満たさないので次に名前を試します。
*   ID と名前の両方が有効なリクエストを拒否するには、`yyjson::one_of_variant` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <variant>

struct ById { int id; };
struct ByName { std::string name; };

using PositiveId = yyjson::alt<ById, yyjson::property("id", yyjson::minimum(1))>;
using Plain = std::variant<ById, ByName>;
using PreferId = yyjson::any_of_variant<PositiveId, ByName>;
using Unambiguous = yyjson::one_of_variant<PositiveId, ByName>;

int main()
{
    const auto legacy = R"({"id":0,"name":"sam"})";
    const auto both = R"({"id":7,"name":"sam"})";
    const auto require_keys = yyjson::reject_missing_keys;

    std::cout << yyjson::write(yyjson::read<Plain>(legacy, require_keys)) << '\n';
    std::cout << yyjson::write(yyjson::read<PreferId>(legacy, require_keys)) << '\n';
    std::cout << yyjson::write(yyjson::read<PreferId>(both, require_keys)) << '\n';
    try
    {
        (void)yyjson::read<Unambiguous>(both);
    }
    catch (const yyjson::bad_cast& e)
    {
        std::cout << e.message() << '\n';
    }
}
```

```text
{"id":0}
{"name":"sam"}
{"id":7}
the value matches more than one alternative
```

最初の 3 行に示すように、書き出し時には選ばれたフィールドだけが残るため、候補の選び方が重要です。各構造体は片方のキーだけを認識し、もう片方を無視するため、[オブジェクトの優先順位](rules-variants.md#how-object-keys-affect-selection)は同じです。読み込み時には `ById` を先に試します。`Plain` は `0` を受け入れますが、`PreferId` は [`PositiveId` の制約](rules-variants.md#alternatives-with-constraints)により、この値を受け入れずに次の候補に進みます。`reject_missing_keys` を指定すると、クライアントが `{"id":0}` だけを送信した場合に、空の `ByName` にフォールバックするのを防げます。

`Unambiguous` では、[一致する候補を数える](rules-variants.md#exactly-one-alternative)時点で、各構造体に対応するキーが必須です。古い形式のリクエストは名前で受け入れますが、有効な検索値が 2 つあるリクエストは拒否します。`"id":0` の場合も含めて、両方のキーを含むリクエストを **すべて** 拒否するには、`yyjson::reject_unknown_keys` を渡して、各構造体がもう片方のキーを拒否するようにします。

この例を応用する際には、次の 2 つの制限に注意してください。

*   `Created` と `Deleted` のように、2 つの候補が受け入れる入力がまったく同じ場合は、[`std::variant` にタグを付けてください](#read-a-tag-beside-the-payload)。ある候補が単独で一致することはないとライブラリが証明できる場合、`one_of_variant` の変換は[コンパイルに失敗します](rules-variants.md#when-the-compiler-can-rule-out-a-unique-match)。
*   読み込み後にコードで ID を変更する場合は、[書き出し前に検証してください](validation-and-errors.md#validate-before-writing)。通常の `yyjson::write` は、`PositiveId` であっても `0` を書き出します。
