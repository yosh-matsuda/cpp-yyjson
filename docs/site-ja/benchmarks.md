# ベンチマーク { #benchmarks }

**比較・測定：** [C++ の構造体](#read-and-write-c-structs) · [ドキュメント](#visit-or-serialize-a-document) · [測定方法](benchmark-method.md)

**実装ガイド：** [性能のチューニング](performance.md) · [読み込みにドキュメントが必要な条件](read-paths.md) · [Direct Read/Write を試す](#try-direct-read-write)

グラフは**スループット（GB/s）** で、値が大きいほど高速です。表は **1 回あたりの所要時間の中央値**で、値が小さいほど高速です。グラフを選択すると拡大できます。

## C++ の構造体の読み書き { #read-and-write-c-structs }

各ライブラリで同じ構造体の全フィールドを読み書きします。読み込み先のオブジェクトや出力文字列は毎回新しく作成します。

=== "読み込み"

    [![C++ の型への読み込みスループット（GB/s）](benchmark/images/typed_read_throughput.svg)](benchmark/images/typed_read_throughput.svg)

    **読み込み時間（µs）：** cpp-yyjson 列は `read<T>` の所要時間です。DOM 経由の列には、cpp-yyjson でパースしてから `cast<T>()` で変換するまでの時間を示します。

    | 入力 | cpp-yyjson | DOM 経由 | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1874 | 2357 | 2130 | 3309 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.4 | 691.4 | 827.2 | 1673 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 321.4 | 404.2 | 457.7 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 430.4 | 476.1 | 635.8 | 1602 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1318 | 1729 | 1943 | 2821 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.10 | 47.46 | 59.88 | 126.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1757 | 2002 | 3410 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.6894 | 0.8960 | 0.9669 | 2.044 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.238 | 1.860 | 1.829 | 7.794 |

=== "書き出し"

    [![C++ の型からの書き出しスループット（GB/s）](benchmark/images/typed_write_throughput.svg)](benchmark/images/typed_write_throughput.svg)

    **書き出し時間（µs）：** cpp-yyjson 列は `write(t)` の所要時間です。DOM 経由の列には、cpp-yyjson でドキュメントを構築してからシリアライズするまでの時間を示します。

    | 入力 | cpp-yyjson | DOM 経由 | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1979 | 2320 | 2299 | 3394 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 119.5 | 337.5 | 167.9 | 619.1 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 73.47 | 189.6 | 143.2 | 416.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.19 | 189.3 | 144.0 | 416.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 356.2 | 875.4 | 898.0 | 2229 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.481 | 15.94 | 13.43 | 38.63 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 358.8 | 663.1 | 914.6 | 1918 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1833 | 0.5223 | 0.3300 | 1.045 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5329 | 1.168 | 0.6568 | 2.319 |

`github_event` と `twitter_status` は、`github_events` と `twitter` からそれぞれ 1 件ずつ取り出したメッセージです。cpp-yyjson 2.7.0 で 1.1 KB の `github_event` を C++ の構造体に直接読み込むと、**0.689 µs** かかりました。DOM を構築してから同じ構造体に変換すると **0.896 µs** でした。パースだけなら **0.363 µs** ですが、この時点ではまだ DOM から構造体に変換していません。

各入力名から開けるグラフには、読み込み先のオブジェクトや出力バッファを再利用した場合の結果も示しています。`gsoc-2018` では、`read_into` で読み込み先を再利用すると、読み込み時間の中央値が 1,407 µs から 821 µs に短縮されました。`canada` では、同じ変更で短縮できた時間は約 5% にとどまりました。[オブジェクトの再利用と DOM の処理段階](benchmark-typed.md#reading-into-c-types)、[出力文字列の再利用](benchmark-typed.md#writing-from-c-types)、[座標の型を変えた場合](benchmark-typed.md#other-number-types)を参照してください。

### Direct Read/Write を試す { #try-direct-read-write }

[クイックスタート](quick-start.md)で使う `read<T>` と `write(t)` は、表の cpp-yyjson 列で測定した関数です。[型や入力が対応していれば](direct-read-write.md#direct-reads-and-writes-or-a-dom)、ライブラリが自動で直接読み書きします。メッセージを連続して処理する場合は、[読み込み先と出力文字列を再利用できます](quick-start.md#try-with-server)。

## ドキュメントの走査とシリアライズ { #visit-or-serialize-a-document }

ここではアプリケーションの構造体を作りません。cpp-yyjson に同梱の [yyjson 0.13.0 のフォーク](acknowledgements.md#yyjson)と、vcpkg から入手した単体の yyjson 0.12.0 を比較しました。フォークでは AVX2 とリンク時最適化を有効にしました。測定結果の差には、C++ インターフェースだけでなく、[バージョンとビルド設定の違い](#what-affects-the-comparison)も影響しています。

読み込みでは、新しいパーサまたはアロケータを使い、固定長の読み取り専用バッファから入力を読み込んで全要素を走査します。simdjson On Demand では、測定区間内で入力をコピーしてパディングを追加し、**先頭から順に** 1 回走査します。ランダムアクセスが必要なら、simdjson DOM 列を参照してください。書き出しでは、既存のドキュメントを使い、出力バッファを新たに作成します。

=== "読み込みと走査"

    [![10 件の読み取り専用入力に対する読み込みスループット（GB/s）](benchmark/images/read_throughput.svg)](benchmark/images/read_throughput.svg)

    **読み込みと走査の時間（ms）：** simdjson のグラフは On Demand の結果です。表には simdjson DOM の結果も示します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand | nlohmann-json |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.447 | 2.785 | 3.390 | 3.079 | 3.266 | 29.88 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5970 | 0.8217 | 1.324 | 0.7444 | 0.6450 | 8.533 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 54.96 | 98.28 | 133.1 | 126.0 | 90.08 | 603.5 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01924 | 0.02887 | 0.08958 | 0.02398 | 0.02357 | 0.4544 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9322 | 1.687 | 3.838 | 1.056 | 1.012 | 14.89 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5016 | 0.5345 | 0.9516 | 0.6340 | 0.5612 | 6.163 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 203.1 | 277.0 | 260.8 | 174.2 | 1062 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.295 | 4.251 | 1.375 | 1.306 | 15.82 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2405 | 0.3079 | 0.8385 | 0.2778 | 0.2570 | 4.887 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3109 | 0.3711 | 1.004 | 0.4915 | 0.4549 | 4.818 |

=== "シリアライズ"

    [![10 件のドキュメントのシリアライズのスループット（GB/s）](benchmark/images/write_throughput.svg)](benchmark/images/write_throughput.svg)

    **シリアライズ時間（ms）：** simdjson では DOM を使って書き出します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | nlohmann-json | simdjson |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.883 | 2.534 | 6.545 | 7.094 | 7.439 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1830 | 0.2131 | 0.8422 | 1.276 | 0.5602 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 22.40 | 39.43 | 116.7 | 193.7 | 125.7 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006989 | 0.01105 | 0.06863 | 0.1632 | 0.03202 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4133 | 1.040 | 2.669 | 12.80 | 2.477 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2867 | 0.3345 | 0.9145 | 1.216 | 0.8180 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 45.18 | 68.94 | 157.1 | 283.6 | 185.0 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2946 | 0.4001 | 2.678 | 9.965 | 1.598 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09602 | 0.1263 | 0.8123 | 1.406 | 0.3342 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1372 | 0.1627 | 0.7966 | 1.405 | 0.3346 |

入力やメモリ確保の条件を変えた場合は、[in-situ パースと準備済みバッファ](benchmark-dom.md#caller-prepared-writablepadded-buffer)、[出力バッファの再利用](benchmark-dom.md#document-serialization)、[ドキュメントを一から構築する場合](benchmark-dom.md#document-building)を参照してください。

未知のキーを残したまま 1 つのフィールドを変更するには、[ドキュメントのコピーを編集します](dom.md)。一部だけ形式が変わる場合は、[そのフィールドだけを C++ の構造体に JSON のまま保持できます](mixed.md)。

## 比較に影響する条件 { #what-affects-the-comparison }

*   **元の入力の保持：** in-situ パースのために入力をコピーすると、短縮できるパース時間よりコピーにかかる時間のほうが長くなることがあります。[DOM の測定結果](benchmark-dom.md#read-only-fixed-length-input)では、元の入力を残す必要がある場合、コピーの時間も含めています。
*   **メモリの再利用：** 48.8 MB の `fgo` ドキュメントを新しいアロケータで読み込むと、cpp-yyjson で 55.0 ms、yyjson で 98.3 ms かかりました。アロケータを再利用すると、それぞれ 44.9 ms と 49.8 ms になり、差が縮まりました。測定に使った Linux 環境では、同梱のバックエンドは大きな領域を確保するときに[透過的ヒュージページ](benchmark-method.md#allocator)を要求します。
*   **ビルドとマシン：** これらの数値は、Intel Core i9-12900K と GCC 15.2 を使って 11 回以上測定した結果の中央値です。ビルド済みの yyjson と simdjson には、実行ファイルに適用した `-march=x86-64-v3` やリンク時最適化を使っていません。各ライブラリのビルド設定は[測定方法と元データ](benchmark-method.md)に掲載しています。

メモリを再利用する方法は、[性能のチューニング](performance.md)を参照してください。`read<T>` が DOM を構築するかどうかを調べるには、[読み込みにドキュメントが必要な条件](read-paths.md)を参照してください。
