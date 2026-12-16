# DOM のバッファとアロケータ { #dom-buffers-and-allocators }

デフォルトでは、`yyjson::read(input)` が戻るとすぐに入力バッファを再利用できます。`doc.write()` が返すテキストは、ドキュメントを破棄した後も使えます。出力先、文字列をデコードする場所、ツリーを格納する場所を自分で指定する場合は、それぞれのメモリをいつまで保持する必要があるか確認してください。

## 既存のバッファに書き出す { #write-into-an-existing-buffer }

ロガーに JSON 1 行分の作業用バッファがすでにあるとします。このバッファを `std::span<char>` としてドキュメントの [`write` メンバ関数](api-dom.md#writing-into-a-buffer)に渡します。この例では、バッファの容量が書き出しに必要なメモリ量の上限に満たない場合、その行には代わりにデータを所有する文字列を使います。

```cpp
#include "cpp_yyjson.hpp"
#include <array>
#include <iostream>
#include <span>
#include <string_view>

void log_record(const yyjson::reader::value& doc, std::span<char> buffer)
{
    const auto flags = yyjson::WriteFlag::NewlineAtEnd;
    if (doc.write_max_memory_usage(flags) <= buffer.size())
    {
        std::string_view line = doc.write(buffer, flags);
        std::cout << line;
    }
    else
    {
        std::cout << doc.write(flags);
    }
}

int main()
{
    std::array<char, 512> buffer;
    log_record(yyjson::read(R"({"port":443})"), buffer);
    log_record(yyjson::read(R"({"port":8080})"), buffer);
}
```

```text
{"port":443}
{"port":8080}
```

サイズの算出と書き出しには、**同じフラグと、内容を変更していない同じドキュメント** を使ってください。書き出し処理ではバッファの一部を作業領域として使うため、最終的なテキストの長さに 1 バイトを加えた容量でも足りないことがあります。上限は余裕を持って見積もるため、小さいバッファでも書き出せる場合があります。上限の算出ではツリーを走査し、算出用の作業領域を別途確保することもあります。

*   出力バッファは、ドキュメントがまだ使っている入力とは別にしてください。戻り値のビューが示す `size()` バイトだけを送信します。ビューが借用するのは、ドキュメントではなくバッファです。次の書き出しや、バッファの移動、スコープの終了より前にビューの使用を終えてください。
*   キューで後からテキストが必要になる場合は、代わりに `auto line = doc.write(flags);` で戻り値を保持します。戻り値の [`yyjson::json_string`](api-lifetimes.md#written-strings-and-allocators) がテキストを所有します。`std::string_view` に代入しても、元の文字列の寿命は延びません。
*   サイズの確認を省略して容量が不足すると、`write` は [`yyjson::write_error`](api-exceptions.md#yyjsonwrite_error) を送出します。バッファの内容は破棄してください。同梱のバックエンドでは、`code()` は容量不足の場合に `yyjson::WriteErrorCode::MemoryAllocation` を、空の span の場合に `yyjson::WriteErrorCode::InvalidParameter` を返します。容量不足と関係のないエラーを容量不足と見なして再試行しないでください。

span を受け取るオーバーロードとサイズの見積もりには、[同梱のバックエンドまたは外部の yyjson 0.13.0 以降](api-build.md#backend-versions)が必要です。DOM ではなく C++ の構造体を扱う場合は、[`std::string` を再利用してください](updates-and-memory-reuse.md#reuse-the-output-string)。

## 入力バッファ上で直接解析する { #parse-in-situ }

書き込み可能な受信バッファを所有し、次のメッセージが届く前にドキュメントの処理を終えられる場合は、`ReadInsitu` を使ってください。パーサがそのバッファ内で文字列を直接デコードするため、入力をコピーせずに済みます。ツリーを格納する領域は引き続き必要です。ログ記録や再試行に元のバイト列が必要な場合や、書き込み可能にするためだけに入力をコピーする必要がある場合は、通常の `read` を優先してください。

この例のメッセージには末尾のカンマも含まれています。パディングを追加する **前に** バイト数を保存し、次に 2 つのフラグを `|` で組み合わせます。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

int main()
{
    std::string input = R"({"path":"logs\/today",})";
    const auto length = input.size();
    input.append(yyjson::padding_size, '\0');
    const auto flags = yyjson::ReadFlag::ReadInsitu | yyjson::ReadFlag::AllowTrailingCommas;
    {
        auto doc = yyjson::read(input, length, flags);
        std::cout << doc.write() << '\n';
    }
    input.clear();
}
```

```json
{"path":"logs/today"}
```

*   JSON 本文の直後に、書き込み可能な領域を `yyjson::padding_size` バイト以上用意します。この領域は `input.size()` に含めますが、パーサに渡す本文の長さには含めません。`reserve()` だけでは不十分です。`char*` を渡す場合は、呼び出し側で十分な領域があることを確認してください。
*   ドキュメント **と** 借用したすべてのキーや文字列ビューを使い終わるまで、バッファを破棄せず、内容もアドレスも変えないでください。解析エラーが発生した場合でも、元のテキストがそのまま残っているとは限りません。
*   [DOM の `read`](api-dom-functions.md#in-place-parsing) は、`const` 文字列や `std::string_view` を渡した場合、または `std::string&` を渡す際に長さの明示か十分なパディングのいずれかを欠いた場合に、`std::invalid_argument` を送出します。[`read<T>`、`read_into`、`merge_into`](api-options.md#flags-of-yyjsonreadt) は、元のバッファが書き込み可能であっても `ReadInsitu` を拒否します。

## DOM アロケータの選び方 { #choose-a-dom-allocator }

小さなドキュメントを 1 つの関数内で処理することが多い場合は、`stack_pool_allocator` をローカル変数として用意します。次の例では、最初のメッセージは 512 バイトのプールで読み込めます。2 番目のメッセージでは、`check_capacity` が 512 バイトでは足りない可能性を示します。この場合、`host_name` はデフォルトのアロケータを使います。どちらの場合も、呼び出し元に返すのはホスト名のコピーです。

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <string_view>

std::string host_name(std::string_view input)
{
    yyjson::stack_pool_allocator<512> pool;
    auto doc = pool.check_capacity(input) ? yyjson::read(input, pool) : yyjson::read(input);
    auto object = doc.as_object().value();
    auto host = object["host"];
    return std::string(host.as_string().value());
}

int main()
{
    std::cout << host_name(R"({"host":"api"})") << '\n';
    std::cout << host_name(R"({"host":"web","ports":[80,443]})") << '\n';
}
```

```text
api
web
```

この例では、メッセージの構造が分かっていることを前提としています。任意の入力を扱う場合は、[キーと型を確認してください](explore-and-edit-json.md#look-up-a-key)。`object` と `host` は `doc` 内の値への参照であり、`host.as_string()` は記憶領域を借用するビューを返します。いずれを返しても、呼び出し元は寿命の切れた記憶領域を参照することになります。同じ理由で、ローカルな文字列から変更可能なドキュメントを構築するときは、[挿入時に `copy_string` を使ってください](explore-and-edit-json.md#build-json-without-a-struct)。

| 用途とアロケータ | メモリの格納場所と寿命 |
| --- | --- |
| 入力が小さく、サイズの上限が分かっている場合は [`stack_pool_allocator<N>`](api-allocators.md#yyjsonstack_pool_allocatorstdsize_t-byte) | アロケータ内部の `N` バイトです。プールのリセット、再代入、破棄の前に、ドキュメントと `doc.write(pool)` のすべての戻り値を破棄してください。シリアライズしたテキストを関数から返すには、代わりに `doc.write()` を使います。 |
| サイズが既知または測定できる入力を繰り返し読む場合は [`pool_allocator`](updates-and-memory-reuse.md#reuse-a-dom-allocator) | ヒープ上の固定長バッファです。次の読み込みに備えて領域を広げるには、`reserve(input)` を呼び出します。ドキュメントや書き出した文字列が存在する間は、そのバッファも存続します。 |
| サイズを予測できない入力には [`dynamic_allocator`](api-allocators.md#yyjsondynamic_allocator) | 必要に応じて拡張します。ドキュメントや書き出した文字列が存在する間は、アロケータも存続します。 |

`check_capacity(input, flags)` は、指定したフラグで 1 回読み込むのに **空の** プールの容量が足りるかどうかを確認します。既存のドキュメントが使っている容量は考慮せず、書き出し用の領域も確保しません。プールが小さすぎる場合、`read` は `yyjson::ReadErrorCode::MemoryAllocation` を伴う `yyjson::read_error` を送出し、自動的にアロケータを切り替えることはありません。どのアロケータも、[借用した入力文字列](api-lifetimes.md#strings-that-a-document-returns)の寿命は延ばしません。
