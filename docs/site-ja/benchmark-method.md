# ベンチマークの測定方法と再現手順 { #benchmark-method-and-reproduction }

[比較表](benchmarks.md)とグラフには、リリース版 2.6.0 で各処理にかかった**経過時間の中央値**を使っています。表とグラフに示す個々の所要時間は、有効数字 4 桁まで表示します。概要では桁数を減らすことがあります。比率は丸める前の中央値から求めています。

## 比較対象 { #what-is-compared }

| 測定項目 | 処理開始時のデータ | 測定に含める処理 |
| --- | --- | --- |
| [C++ の型への読み込み](benchmark-typed.md#reading-into-c-types) | JSON テキスト | 文字列やコンテナを含め、C++ オブジェクトに値を格納 |
| [C++ の型からの書き出し](benchmark-typed.md#writing-from-c-types) | 値を格納済みの C++ オブジェクト | JSON 文字列の生成（中間ドキュメントを使う場合はその構築も含む） |
| [ドキュメントの読み込み](benchmark-dom.md#read-performance) | JSON テキスト | パースと全要素の走査、個数と合計値の集計 |
| [ドキュメントのシリアライズ](benchmark-dom.md#document-serialization) | 既存のツリー | JSON 文字列の生成 |
| [ドキュメントの構築](benchmark-dom.md#document-building) | C++ のデータ | ドキュメントの構築とシリアライズ |

**C++ オブジェクトの読み書き：** [C++ モデル](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/bench_typed.hpp)には、すべてのキーに対応するメンバがあります。結果の照合は、各ベンチマークの実行ごとに測定区間の外で 1 回行います。読み込みでは結果を基準のオブジェクトと比較します。書き出しでは出力を読み戻し、同じ基準のオブジェクトと比較します。

各実行ファイルでは、`yyjson::read(json)` でドキュメントを構築し、`yyjson::cast<T>` で基準のオブジェクトに変換します。reflect-cpp の測定では、基準のオブジェクトの生成にも、reflect-cpp と同じ vcpkg 版の yyjson を使います。

短いメッセージ 2 件については、それぞれ 100 回の読み込みをまとめて測定し、メッセージ 1 件あたりの時間を示します。読み込みで新たに生成した C++ オブジェクトは、一括測定が終わるたびに破棄します。

Glaze は JSON と C++ オブジェクトを直接変換します。reflect-cpp は yyjson のドキュメントを構築し、ドキュメントと C++ オブジェクトの間で変換します。cpp-yyjson では、直接読み書きする API に加えて、reflect-cpp と同様に DOM を経由する場合も測定します。C++20 ビルドでは、simdjson が C++26 のリフレクションで構造体を書き出す機能は使いません。

**ドキュメントの読み書き：** simdjson On Demand は先頭から順に走査しますが、DOM API では、任意の順序で値を再び参照することもできます。このため、On Demand の読み込み結果は DOM とは別の列に示します。On Demand のシリアライズの結果はありません。ドキュメントの書き出し結果を検証するには、出力をパースし、最上位の値の種類と要素数を確認します。これは、C++ の型に変換した結果全体を比較するテストほど厳密ではありません。

[入力ドキュメント](https://github.com/ibireme/yyjson_benchmark#json-datasets)は、サイズ、インデント、文字列の内容、数値の密度がそれぞれ異なります。`github_event` は `github_events` の最初のオブジェクトです。`twitter_status` は `twitter.statuses` の最初の要素です。どちらのメッセージも、トークン間に空白を入れずにシリアライズしています。

## 元データ { #source-data }

リリースには次の 7 つのテキストログが含まれます。末尾が `_median` の行を探し、**CPU** 列ではなく **Time** 列を確認してください。表とグラフには同じ測定結果を使っています。どちらも、Google Benchmark がログ用に丸める前の `real_time` の値を使います。測定をやり直すと、スクリプトはローカルに JSON ファイルも生成します。

| テストスイート | 結果ファイル | 表の単位 |
| --- | --- | --- |
| C++ の型 | [cpp-yyjson](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/cpp_yyjson_bench_typed.log)、[Glaze](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/glaze_bench_typed.log)、[reflect-cpp](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/reflectcpp_bench_typed.log) | µs |
| ドキュメントの読み込み | [cpp-yyjson などの C++ ライブラリの読み込み](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/cpp_yyjson_bench_read.log)、[yyjson C](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/yyjson_bench_read.log) | ms |
| ドキュメントの書き出し | [cpp-yyjson などの C++ ライブラリの書き出し](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/cpp_yyjson_bench_write.log)、[yyjson C](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/yyjson_bench_write.log) | ms |

C++ の型とドキュメントのテストスイートでは、入力に割り当てる番号が異なります。ログの各行の末尾にあるファイル名を照合するか、[データセットと系列の対応](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/docs/benchmark/plot_benchmarks.py)を参照してください。例えば、C++ の型のテストスイートで `/7` は GitHub イベント 1 件を表します。

| 系列 | 測定対象 |
| --- | --- |
| `typed_read_cpp_yyjson_direct` | `read<T>(json)` |
| `typed_read_cpp_yyjson` | `read(json).cast<T>()` |
| `typed_read_cpp_yyjson_dom` | `read(json)` のみ |
| `typed_read_cpp_yyjson_single` | プールを再利用して DOM に読み込み、**新しい** C++ オブジェクトにキャスト |

スループットのグラフでは、入力ごとに共通のバイト数を使い、各ライブラリの所要時間の中央値で割ります。読み込みでは入力のバイト数を使います。書き出しでは cpp-yyjson が生成した JSON のバイト数を使います。ライブラリによって実際の出力サイズが異なる場合も、同じデータ量を基準に処理時間の差を比較できます。

## マシンとビルド { #machine-and-build }

測定には Ubuntu 26.04.1 LTS、Linux 7.0.0-44-generic 上で GCC 15.2.0 を使いました。Intel Core i9-12900K の 8 個の P コアを使い、ガバナを `performance` に設定しました。E コア、Hyper-Threading、Turbo Boost は無効にしました。cpp-yyjson のドキュメントの測定日は 2026 年 12 月 13 日、C++ の型の測定日は同 14 日です。他のライブラリは 12 月 9 日と 10 日に測定しました。

ベンチマークの実行ファイルには `-O3`、`-march=x86-64-v3`、リンク時最適化を適用しました。ライブラリのコンパイル設定は次の表のとおり、実行ファイルとは異なる場合があります。vcpkg のベースラインは `cd61e1e` です。

| ライブラリ | バージョン | ビルド方法 |
| --- | --- | --- |
| cpp-yyjson | 2.6.0 | 0.13.0 を基にした同梱の [yyjson のフォーク](acknowledgements.md#yyjson)で AVX2 とリンク時最適化を有効化 |
| [yyjson](https://github.com/ibireme/yyjson) | 0.12.0 | ビルド済み。`-march=x86-64-v3` とリンク時最適化は未使用 |
| [simdjson](https://github.com/simdjson/simdjson) | 4.6.4 | ビルド済みで yyjson と同じ制限あり。ベンチマークではインラインコードの `SIMDJSON_DEVELOPMENT_CHECKS` を無効化 |
| [RapidJSON](https://github.com/Tencent/rapidjson/) | 2025-02-26 | ヘッダのみ。ベンチマークと一緒にコンパイル |
| [nlohmann-json](https://github.com/nlohmann/json) | 3.12.0#2 | ヘッダのみ。ベンチマークと一緒にコンパイル |
| [Glaze](https://github.com/stephenberry/glaze) | 7.8.3 | ヘッダのみ。別の C++23 実行ファイルで使用 |
| [reflect-cpp](https://github.com/getml/reflect-cpp) | 0.25.0 | ビルド済みの yyjson 0.12.0 にリンクした別の実行ファイル |

## 測定精度 { #precision }

[Google Benchmark](https://github.com/google/benchmark) 1.9.5 を使い、ケースごとに独立したプロセスで測定します。最初に 11 回測定し、中央値の相対標準誤差の目標を 0.5% とします。次の 3 ケースでは、上限の 101 回まで繰り返しても相対標準誤差が目標値を上回りました。

*   `github_events` に対する `write(t)`：0.58%
*   `twitter_status` に対する `write(t)`：0.56%
*   `github_event` に対する `glz::write`：0.52%

この目標値で評価するのは、同じ実行内でのばらつきです。ビルドやマシンの違いによる変動は考慮していません。

## アロケータ { #allocator }

測定前に各プロセスで 16 MiB の確保済み領域を解放します。これにより、glibc が動的に設定する `mmap` とトリムのしきい値を引き上げます。新しいパーサが呼び出しごとにカーネルにメモリを返すかどうかが、前のテストのメモリ確保履歴に左右されないようにするためです。

32 MiB を超えるブロックには、引き続き新しいマッピングが必要です。glibc を使う Linux 環境では、同梱のバックエンドは大きなブロックに対して `MADV_HUGEPAGE` を要求します。Ubuntu の `madvise` ポリシーでは、これによりページフォールトが減ることがあります。この効果が最も顕著なのは `fgo` と `otfcc` で、特に新しいアロケータを使う場合です。長時間稼働するサーバでの性能を推定する前に、[確保済みの領域を再利用した場合の結果](benchmark-dom.md#read-findings)と比較してください。

## 測定を再現する { #reproduce-the-results }

他の処理を実行していないマシンと、測定専用にチェックアウトした `v2.6.0` を使ってください。[測定スクリプト](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/docs/benchmark/run_benchmarks.sh)は、その作業ツリーのログ、JSON 形式の測定結果、グラフを更新します。すべての測定を実行すると、既存の結果が置き換わります。公開している表はリリース時の測定結果で、ローカルでの測定結果ではありません。

Linux では、`VCPKG_ROOT` に vcpkg のインストール先を設定します。x86-64 でベンチマークの実行ファイルを使うには、x86-64-v3 対応の CPU が必要です。チェックアウトした作業ツリーのルートで、次のコマンドを実行します。

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_FEATURES=bench -DCPPYYJSON_BUILD_BENCH=ON
bash docs/benchmark/run_benchmarks.sh --scope all --build --preflight
```

チェックに合格したら、`bash docs/benchmark/run_benchmarks.sh --scope all` を実行します。デフォルトの測定対象は cpp-yyjson だけです。フィルタと出力オプションは `--help` で確認できます。

## 読み込み経路の診断 { #read-path-diagnostics }

読み込み時に一時 DOM を構築したかどうかを調べるには、[診断例](read-paths.md#check-the-path-with-diagnostics)を参照してください。64 ビットの x86 または Arm の Linux では、同梱のバックエンドを使い、LTO を無効にしてテスト用にビルドしてください。これらの診断結果はグラフには含めません。Ninja Multi-Config では次のように実行します。

```sh
cmake --build build --config Release --target count_read_paths bench_read_paths
build/test/Release/count_read_paths translated 100000 last
build/test/Release/bench_read_paths translated 100000 last
```

Ninja または Unix Makefiles を使う場合は、`-DCMAKE_BUILD_TYPE=Release` を指定して構成し、`--config Release` を省略して `build/test/` からプログラムを実行します。プロセスごとに 1 ケースを実行してください。各入力は `values` キーに配列を持ち、末尾に `id` があります。個数には正の値を指定する必要があります。

| ケース | 個数の単位 | 操作 |
| --- | --- | --- |
| `partial`、`local` | スピン数 | 配列を読み飛ばし、`id` を直接または DOM の caster を介して読み込み |
| `spins`、`variant`、`caster` | スピン数 | 交互に並ぶ 1 と -1 を、バイト、バリアント、または DOM の caster を使う要素に読み込み |
| `sparse`、`translated`、`sink` | 項数 | `[1.5,0,1]` 形式の項をベクタに読み込むか、translator を介して読み込むか、登録済みのシンクに読み込み |
| `dense`、`nested` | 行数 | 制約なし、またはネストした `items` を指定して、行ごとに 100 個の整数を読み込み |

`sparse`、`translated`、`sink`、`nested` では、末尾に `first`、`middle`、`last` のいずれかを追加すると、指定した行で `maximum` の制約に違反します。制約を満たす入力を使う場合は、この引数を省略してください。

どちらのプログラムも、読み込み結果またはエラーの内容が想定どおりかを確認します。ピーク RSS は入力の構築も含めて `VmHWM` から取得し、KiB で示します。

`bench_read_paths` が測定するのは、読み込み 1 回分の所要時間（ナノ秒）です。入力の構築、結果のチェック、結果の破棄は測定に含めません。所要時間を比較するときは、ほかの負荷がないマシンで、毎回プロセスを起動し直して各ケースを複数回測定します。

`count_read_paths` は時間を測定する代わりにリンカのプローブを使います。

*   `initial_dom` は、読み込みを始める前に、型に基づいて入力全体をドキュメントにする方法を選んだかどうかを記録します。`attempts` は、再試行と診断用の読み込みを含め、`yyjson_simd_read_opts` の呼び出し回数を数えます。
*   `requested_bytes` は入力の長さを合計しますが、入力範囲が重なる場合もあります。`failed_offsets` は失敗した試行で報告されたオフセットの合計です。
*   `documents` はパースに成功した回数です。`largest_dom_bytes` は、パースに成功した各回で消費した入力バイト数の最大値です。`input_bytes` と比較すると、フィールドだけをパースしたのか、ドキュメント全体をパースしたのかを区別できます。`initial_dom=0` でドキュメント全体をパースしていれば、再試行した可能性があります。
*   `allocations` と `allocation_bytes` は、読み込み中に `malloc`、`calloc`、`realloc`、および例外を送出する通常の `new` と `new[]` にメモリ確保を要求した回数とバイト数を集計します。共有ライブラリ内の呼び出しは除外し、再確保のたびに、使用中のメモリの増減量ではなく要求したサイズ全体を数えます。
