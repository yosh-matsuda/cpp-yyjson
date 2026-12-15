# 読み書きのカスタマイズ { #custom-reads-and-writes }

基本的な [caster](caster.md) は、ある C++ の値を別の C++ の値に変換します。[配列の要素を集計する](#total-an-array-without-keeping-its-elements)にはシンクを、[型を選ぶ前に入力を調べる](#read-a-host-list-in-two-formats)にはビューを使います。出力時に[書き出すメンバを選ぶ](#write-only-the-failed-checks)には、emitter を使います。

## 要素を保持せずに配列の合計を求める { #total-an-array-without-keeping-its-elements }

転送ログには、完了したダウンロードごとにバイト数が記録されています。後で個々のバイト数が必要なら、`std::vector<std::uint64_t>` に読み込みます。合計だけが必要な使用量レポートでは、`yyjson::array_sink<Usage>` を特殊化して、各バイト数を `Usage::bytes` に加算します。

```cpp
#include "cpp_yyjson.hpp"
#include <cstdint>
#include <iostream>
#include <limits>

struct Usage
{
    std::uint64_t bytes = 0;
};

template <>
struct yyjson::array_sink<Usage>
{
    using value_type = std::uint64_t;

    static void append(Usage& usage, value_type bytes)
    {
        if (bytes > std::numeric_limits<value_type>::max() - usage.bytes)
            throw yyjson::bad_cast("Byte total out of range");
        usage.bytes += bytes;
    }
};

int main()
{
    const auto usage = yyjson::read<Usage>("[1024,512,256]");
    std::cout << usage.bytes << " bytes\n";
}
```

```text
1792 bytes
```

シンクを使うと C++ のベクタを確保せずに済みますが、JSON をストリーミング処理するわけではありません。`read<Usage>` は **入力全体** を解析してドキュメントを構築してから、`append` を呼び出します。各要素は `value_type` の範囲内に収まる必要があり、`append` 内のチェックで合計も範囲内に収まることを確認します。配列が空なら `bytes` はゼロのままです。シンクは読み込み専用なので、合計をシリアライズするには `usage.bytes` を `yyjson::write` に渡します。

`append` で更新するのは `usage` だけにしてください。最後の要素の変換に失敗しても、読み込み処理では、それまでに行った共有カウンタの更新を取り消せません。DOM にフォールバックしても受け入れ済みの要素は再度渡されませんが、[バリアントの候補を個別に試したり、キャストを繰り返したりする](conversions.md#delivery-and-retries)と、同じ入力が再度渡されることがあります。共有カウンタは、読み込み全体が成功した後に更新してください。

## 2 つの形式でホスト一覧を読み込む { #read-a-host-list-in-two-formats }

古い設定ファイルでは、データベースのホストを配列に列挙します。新しい設定ファイルでは、ほかの設定と並ぶ `"hosts"` キーの値にその配列を指定します。クライアントに必要なのは最初のホストだけです。`json_view` を使うと、クライアントは残りのホストを C++ の文字列に変換せずに、どちらの形式も認識できます。

この例には、[同梱のバックエンドまたは外部の yyjson 0.12.0 以降](api-build.md#backend-versions)が必要です。古いバックエンドでは、代わりに [caster で DOM の値を受け取ってください](rules-casters.md#reading-a-json-value-in-a-caster)。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Primary
{
    std::string host;
};

template <>
struct yyjson::caster<Primary>
{
    static Primary from_json(yyjson::json_view input)
    {
        auto hosts = input.as_array();
        if (!hosts)
        {
            const auto config = input.cast<yyjson::json_object_view>();
            if (!config.contains("hosts"))
                throw yyjson::bad_cast("Missing hosts");
            hosts = config["hosts"].cast<yyjson::json_array_view>();
        }
        if (hosts->empty()) throw yyjson::bad_cast("Empty host list");
        return {(*hosts)[0].cast<std::string>()};
    }
};

int main()
{
    const auto old = R"(["db1","db2"])";
    const auto current = R"({"hosts":["db3","db4"],"port":5432})";
    std::cout << yyjson::read<Primary>(old).host << '\n';
    std::cout << yyjson::read<Primary>(current).host << '\n';
}
```

```text
db1
db3
```

別の形式もあり得る場合は、`as_array()` または `as_object()` を使います。JSON の値の種類が異なると、`std::nullopt` が返ります。形式が分かったら `cast` で値の種類を限定するので、入力が `{"hosts":false}` なら、配列へのキャスト時に `/hosts` で `yyjson::bad_cast` が送出されます。`contains` と `empty` で確認しておくと、`operator[]` が `std::out_of_range` を送出するのを防げます。

[ビューと、ビューが借用する文字列](api-casters.md#yyjsonjson_view)は、`from_json` が戻ると無効になります。`cast<std::string>()` によって、`Primary` は自分で所有するコピーを取得します。すべてのホストが文字列である必要がある場合は、この caster は最初のホストしか確認しないので、代わりに[一覧全体を読み込んでください](cpp-type-conversions.md#read-and-write-nested-structs)。

## 失敗したチェックだけを書き出す { #write-only-the-failed-checks }

ヘルスチェック用のエンドポイントは、すべてのチェックに成功すると `{"ok":true}` を返します。失敗したチェックがあれば、その名前も列挙します。emitter を使えば、失敗したチェックだけを別のベクタに集めておく必要はありません。[直接書き出しに対応したバックエンド](api-build.md#backend-versions)では、名前をそのまま出力文字列に書き込めます。

```cpp
#include "cpp_yyjson.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

struct Check
{
    std::string name;
    bool passed;
};

struct Report
{
    std::vector<Check> checks;
};

template <>
struct yyjson::caster<Report>
{
    static void to_json(yyjson::object_emitter& out, const Report& report)
    {
        const bool ok = std::ranges::all_of(report.checks, &Check::passed);
        out.emplace("ok", ok);
        if (ok) return;

        out.emplace_array("failed", [&](yyjson::array_emitter& failed) {
            for (const auto& check : report.checks)
                if (!check.passed) failed.emplace_back(check.name);
        });
    }
};

int main()
{
    Report report{{{"disk", true}, {"dns", false}}};
    std::cout << yyjson::write(report) << '\n';
    report.checks[1].passed = true;
    std::cout << yyjson::write(report) << '\n';
}
```

```text
{"ok":false,"failed":["dns"]}
{"ok":true}
```

`"failed"` キーを出力するかどうかは、`emplace_array` を呼び出す **前に** 決めてください。いったん呼び出すと、コールバック内で要素を追加しなくても `"failed":[]` が出力されます。emitter では、書き出したメンバを削除したり、同じキーをもう一度書いて値を置き換えたりできません。コールバック内では `failed` だけを使ってください。[外側の `out` を使う](rules-casters.md#writing-members-with-an-emitter)と、直接書き出す場合は `std::logic_error` が発生します。0.12.0 より前の外部の yyjson では、`write` は DOM を構築するため、この誤りを検出しません。

一覧がすでにフィールドになっていて、値がないときにそのフィールドを省略するだけでよければ、単純な構造体で `std::optional` を使ってください。値がない状態を独自に定めている型の場合は、フィールドの caster に [`should_omit` を定義してください](rules-casters.md#omitting-a-field-with-no-value)。
