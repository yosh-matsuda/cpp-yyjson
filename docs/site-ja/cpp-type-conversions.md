# C++ と JSON の間の型変換 { #c-type-conversions }

同じ点を JSON オブジェクト `{"x":2,"y":3}` で表すことも、配列 `[2,3]` で表すこともできます。まず、必要な JSON の形式を確認します。次に、すべての `Point` に同じ形式を使うか、特定のフィールドだけ形式を変えるかに応じて、変換方法を選びます。例ごとに `Point` の定義が異なるため、各例は個別にビルドしてください。

## 変換方法の選び方 { #choose-a-conversion }

アノテーションで形式を指定できる場合は、変換関数を書く必要はありません。

| 目的 | 使うもの |
| --- | --- |
| 単純な構造体 `Point` を `{"x":2,"y":3}` で表す | [デフォルトの変換](#read-and-write-nested-structs) |
| フィールドの宣言順に `[2,3]` で表す | [`as_array` アノテーション](#represent-a-struct-as-an-array-or-a-string) |
| 座標を非公開にしたクラスを `[2,3]` で表す | [型ごとの caster](#convert-a-class-with-private-members) |
| 1 つのフィールドだけを `[2,3]` で表し、ほかではオブジェクトで表す | [`with_caster` ラッパー](#customize-just-one-field) |

JSON のキーだけが異なる場合は、[フィールドの名前を変更してください](field-names-and-defaults.md#rename-a-json-key)。`from_json` と `to_json` の使い方は「[初めての caster](caster.md)」を参照してください。

## ネストした構造体を読み書きする { #read-and-write-nested-structs }

オブジェクトの配列は、構造体を要素とする `std::vector` に対応します。構造体の中でもルートと同じ規則が適用されます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Point
{
    int x;
    int y;
};

struct Route
{
    std::vector<Point> stops;
};

int main()
{
    auto route = yyjson::read<Route>(R"({"stops":[{"x":2,"y":3}]})");
    route.stops.push_back({4, 5});
    std::cout << yyjson::write(route) << '\n';
}
```

```json
{"stops":[{"x":2,"y":3},{"x":4,"y":5}]}
```

最上位が配列の場合は、`Route` を使わずに `yyjson::read<std::vector<Point>>` を使います。各経由地を `{"x":2,"y":3}` の代わりに `[2,3]` で表すには、[`Point` の表現を変更します](#represent-a-struct-as-an-array-or-a-string)。

木構造では、`Node` の子ノードを `std::vector<Node>` で表せます。各ノードの子が最大 1 つなら、`yyjson::indirect` を使って[予備の接続先を含めて設定をコピーする例](recursive-and-variant-types.md#copy-a-chain-of-fallbacks)を参照してください。

## 列挙値を名前や整数に対応付ける { #map-enums-to-names-or-integers }

デフォルトでは、列挙型には C++ の列挙子名を使います。`"in-progress"` などの文字列に合わせて、個々の列挙子の名前を変更します。列挙型全体で数値コードを使う場合は、`enum_format::integer` を指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

enum class State { queued, in_progress };
enum class Priority { low = 1, high = 2 };

template <>
inline constexpr auto yyjson::annotations<State> =
    yyjson::annotate(yyjson::enumerator(
        "in_progress", yyjson::rename("in-progress")));

template <>
inline constexpr auto yyjson::annotations<Priority> =
    yyjson::annotate(yyjson::enum_format::integer);

struct Job
{
    State state;
    Priority priority;
};

int main()
{
    auto job = yyjson::read<Job>(
        R"({"state":"in-progress","priority":2})");
    std::cout << yyjson::write(job) << '\n';
    job.state = State::queued;
    job.priority = Priority::low;
    std::cout << yyjson::write(job) << '\n';
}
```

```text
{"state":"in-progress","priority":2}
{"state":"queued","priority":1}
```

読み込みと書き出しの両方で、`"in_progress"` に代わって新しい名前が使われます。整数形式では、数値が列挙型の基底となる整数型の範囲内にあるかどうかを確認しますが、その数値に対応する名前付きの列挙子が存在するかどうかは確認しません。

## タグでバリアントの型を選ぶ { #select-a-variant-by-a-tag }

次の 2 種類のイベントは、どちらも `id` しか持ちません。フィールドでイベントを区別する代わりに、`internal_tag` を使って `"type"` キーの値から候補の型を選びます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <variant>

struct Created { int id; };
struct Deleted { int id; };
using Event = std::variant<Created, Deleted>;

template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::internal_tag("type", {"created", "deleted"}));

int main()
{
    auto event = yyjson::read<Event>(R"({"type":"deleted","id":42})");
    std::cout << std::get<Deleted>(event).id << '\n';
    std::cout << yyjson::write(event) << '\n';
}
```

```text
42
{"type":"deleted","id":42}
```

`std::variant` の候補の型と同じ順序でタグ名を並べます。タグはライブラリが自動で書き出します。`{"type":"deleted","data":{"id":42}}` の場合は、代わりに [`data` フィールドに `adjacent_tag` を指定します](recursive-and-variant-types.md#read-a-tag-beside-the-payload)。タグがない場合と `null` の扱いについては、[タグの規則](rules-tags.md#tagged-variants)を参照してください。

タグがないと、`id` だけではこれらのイベントを区別できません。候補の型によってフィールドや制約が異なる場合は、[複数の候補が一致したときの処理を選んでください](recursive-and-variant-types.md#choose-between-untagged-alternatives)。

## 構造体を配列または文字列で表す { #represent-a-struct-as-an-array-or-a-string }

配列の要素がフィールドの宣言順に並ぶ場合は、`as_array` を使います。フィールドを 1 つだけ持つラッパーに、そのフィールドと同じ JSON 表現を使う場合は、`transparent` を指定します。この例では、`Label` はフィールドの型が `std::string` なので、JSON 文字列になります。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Point
{
    int x;
    int y;
};

struct Label
{
    std::string text;
};

template <>
inline constexpr auto yyjson::annotations<Point> =
    yyjson::annotate(yyjson::as_array);

template <>
inline constexpr auto yyjson::annotations<Label> =
    yyjson::annotate(yyjson::transparent);

struct Marker
{
    Label label;
    Point at;
};

int main()
{
    auto marker = yyjson::read<Marker>(R"({"label":"A","at":[2,3]})");
    std::cout << marker.label.text << ": " << marker.at.x << '\n';
    std::cout << yyjson::write(marker) << '\n';
}
```

```text
A: 2
{"label":"A","at":[2,3]}
```

座標の順序は宣言順で決まり、`x` が先に来ます。フィールドの順序を変えると形式が変わります。この表現が必要な `Point` 型のフィールドが 1 つだけなら、代わりに[そのフィールドだけをカスタマイズしてください](#customize-just-one-field)。

## 配列の末尾の要素をまとめて受け取る { #collect-trailing-array-elements }

センサは `["cpu",12,17]` のように、名前に続けて任意の個数の測定値を送ります。`as_array` だけを指定すると、ベクタ型のメンバは配列の 1 要素を占め、その位置にネストした配列が必要になります。ネストのない形式で読み書きするには、最後のフィールドに `extra_items` を指定します。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <vector>

struct Series
{
    std::string sensor;
    std::vector<int> readings;
};

template <>
inline constexpr auto yyjson::annotations<Series> = yyjson::annotate(
    yyjson::as_array, yyjson::field("sensor", yyjson::required),
    yyjson::field("readings", yyjson::extra_items));

int main()
{
    auto series = yyjson::read<Series>(R"(["cpu",12,17])");
    series.readings.push_back(21);
    std::cout << yyjson::write(series) << '\n';
}
```

```json
["cpu",12,17,21]
```

`required` を指定すると `[]` は拒否されますが、`["cpu"]` は有効で、空のベクタが得られます。フィールド数が固定のレコードに `as_array` だけを指定した場合、`strict` を使っても余分な要素は無視されます。想定外の要素がバージョンの不一致を示す場合は、[`extra_items` の代わりに `items(false)` を使ってください](rules-fields.md#ignoring-rejecting-or-collecting-extra-elements)。

## コンストラクタのあるクラスを登録する { #register-a-class-with-a-constructor }

ユーザがコンストラクタを宣言すると、集成体のリフレクションは使えません。クラスがデフォルト構築可能で、フィールドが公開されていれば、`VISITABLE_STRUCT` で必要なフィールドだけを登録できます。caster を書く必要はありません。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>

struct Job
{
    int id = 0;
    bool queued = false;

    Job() = default;
    explicit Job(int number) : id(number) {}
};

VISITABLE_STRUCT(Job, (id, "jobId"));

int main()
{
    auto job = yyjson::read<Job>(R"({"jobId":42})");
    job.queued = true;
    std::cout << yyjson::write(job) << '\n';
}
```

```json
{"jobId":42}
```

読み込み時には `Job()` でインスタンスを作って `id` に値を設定し、`Job(int)` は呼び出しません。`queued` はローカルな状態です。変換を使う前に、グローバルスコープで[登録](rules-structs.md#visitable_struct)してください。構築時に不変条件を満たす必要がある場合は、代わりに caster からコンストラクタを呼び出してください。

## 非公開メンバを持つクラスを変換する { #convert-a-class-with-private-members }

`Point` がフィールドの代わりにコンストラクタとアクセサを公開している場合は、ライブラリがすでに対応している型を介して変換します。`std::array<int, 2>` を使えば、配列のパーサを書かずに、ちょうど 2 つの座標値を取得できます。

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>

class Point
{
public:
    Point(int x, int y) : x_(x), y_(y) {}
    int x() const { return x_; }
    int y() const { return y_; }

private:
    int x_;
    int y_;
};

template <>
struct yyjson::caster<Point>
{
    static Point from_json(const std::array<int, 2>& pair)
    {
        return Point(pair[0], pair[1]);
    }

    static std::array<int, 2> to_json(const Point& point)
    {
        return {point.x(), point.y()};
    }
};

int main()
{
    auto point = yyjson::read<Point>("[2,3]");
    std::cout << point.x() << ',' << point.y() << '\n';
    std::cout << yyjson::write(point) << '\n';
}
```

```text
2,3
[2,3]
```

ライブラリは `from_json` を呼び出す前に、入力を引数の型に変換します。例えば `[2]` を渡すと、コンストラクタの実行前に `yyjson::bad_cast` が送出されます。フィールドが非公開のクラスをオブジェクトで表すには、配列の代わりに、必要な JSON フィールドを持つ単純な構造体を使います。

## 時刻を秒数に変換する { #convert-a-time-point-to-seconds }

単位は明示的に選んでください。この caster は `std::chrono::sys_seconds` をミリ秒や日付の文字列ではなく、Unix エポックからの経過秒数を示す整数で表します。

```cpp
#include "cpp_yyjson.hpp"
#include <chrono>
#include <cstdint>
#include <iostream>

template <>
struct yyjson::caster<std::chrono::sys_seconds>
{
    static std::chrono::sys_seconds from_json(std::int64_t seconds)
    {
        return std::chrono::sys_seconds{std::chrono::seconds{seconds}};
    }

    static std::int64_t to_json(std::chrono::sys_seconds time)
    {
        return time.time_since_epoch().count();
    }
};

int main()
{
    auto time = yyjson::read<std::chrono::sys_seconds>("1700000000");
    time += std::chrono::seconds{30};
    std::cout << yyjson::write(time) << '\n';
}
```

```json
1700000030
```

この特殊化は、フィールドやコンテナの要素を含め、`sys_seconds` を使うすべての箇所に適用されます。2 つのフィールドで異なる単位を使う場合は、[一方のフィールドに専用の caster を指定してください](#customize-just-one-field)。

## 1 つのフィールドだけをカスタマイズする { #customize-just-one-field }

線分の `start` はオブジェクトで、`end` は配列で表すとします。`start` は `Point` のままにして、`end` の C++ の型を `yyjson::with_caster<Point, Coordinates>` に変更します。ラッパーを使ったフィールドだけが `Coordinates` を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>

struct Point
{
    int x;
    int y;
};

struct Coordinates
{
    static Point from_json(const std::array<int, 2>& pair)
    {
        return {pair[0], pair[1]};
    }

    static std::array<int, 2> to_json(const Point& point)
    {
        return {point.x, point.y};
    }
};

struct Segment
{
    Point start;
    yyjson::with_caster<Point, Coordinates> end;
};

int main()
{
    const auto input = R"({"start":{"x":0,"y":1},"end":[2,3]})";
    auto segment = yyjson::read<Segment>(input);
    segment.end->y = 4;
    std::cout << yyjson::write(segment) << '\n';
}
```

```json
{"start":{"x":0,"y":1},"end":[2,4]}
```

メンバにアクセスするには `segment.end->y` を使い、点全体を参照で扱うには `Point& endpoint = *segment.end;` を使います。`Coordinates` は通常のクラスで、`yyjson::caster<Point>` の特殊化ではありません。すべての `Point` に同じ表現を使う場合は、フィールドごとではなく[型に対して変換方法を指定します](#choose-a-conversion)。
