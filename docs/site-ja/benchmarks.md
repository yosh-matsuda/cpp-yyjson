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
    | [canada](benchmark/images/typed_read_canada.svg) | 1906 | 2355 | 2148 | 3342 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.1 | 689.9 | 821.2 | 1636 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 322.1 | 404.3 | 461.6 | 1557 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 433.9 | 476.3 | 635.8 | 1583 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1319 | 1741 | 1948 | 2787 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.06 | 46.29 | 59.97 | 128.6 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1749 | 1980 | 3395 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.7002 | 0.8897 | 0.9366 | 2.041 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.274 | 1.840 | 1.844 | 7.622 |

=== "書き出し"

    [![C++ の型からの書き出しスループット（GB/s）](benchmark/images/typed_write_throughput.svg)](benchmark/images/typed_write_throughput.svg)

    **書き出し時間（µs）：** cpp-yyjson 列は `write(t)` の所要時間です。DOM 経由の列には、cpp-yyjson でドキュメントを構築してからシリアライズするまでの時間を示します。

    | 入力 | cpp-yyjson | DOM 経由 | Glaze | reflect-cpp |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1984 | 2312 | 2292 | 3406 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 123.5 | 339.7 | 166.7 | 624.9 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.84 | 187.8 | 144.1 | 420.2 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.86 | 188.1 | 143.7 | 417.6 |
    | [poet](benchmark/images/typed_write_poet.svg) | 499.4 | 872.2 | 904.0 | 2233 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.727 | 16.01 | 13.35 | 38.66 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 360.5 | 662.9 | 910.0 | 1905 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1808 | 0.5263 | 0.3158 | 1.031 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5303 | 1.173 | 0.6639 | 2.331 |

`github_event` と `twitter_status` は、`github_events` と `twitter` からそれぞれ 1 件ずつ取り出したメッセージです。cpp-yyjson 2.6.0 で 1.1 KB の `github_event` を C++ の構造体に直接読み込むと、**0.700 µs** かかりました。DOM を構築してから同じ構造体に変換すると **0.890 µs** でした。パースだけなら **0.364 µs** ですが、この時点ではまだ DOM から構造体に変換していません。

各入力名から開けるグラフには、読み込み先のオブジェクトや出力バッファを再利用した場合の結果も示しています。`gsoc-2018` では、`read_into` で読み込み先を再利用すると、読み込み時間の中央値が 1,407 µs から 811 µs に短縮されました。`canada` では、同じ変更で短縮できた時間は約 5% にとどまりました。[オブジェクトの再利用と DOM の処理段階](benchmark-typed.md#reading-into-c-types)、[出力文字列の再利用](benchmark-typed.md#writing-from-c-types)、[座標の型を変えた場合](benchmark-typed.md#other-number-types)を参照してください。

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
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.451 | 2.785 | 3.402 | 3.088 | 3.267 | 29.90 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5965 | 0.8156 | 1.314 | 0.7436 | 0.6462 | 8.605 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 55.05 | 98.26 | 132.8 | 125.7 | 89.85 | 601.8 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01927 | 0.02885 | 0.08997 | 0.02410 | 0.02261 | 0.4527 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9330 | 1.687 | 3.853 | 1.056 | 1.009 | 14.87 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5022 | 0.5346 | 0.9584 | 0.6346 | 0.5601 | 6.175 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 202.7 | 271.4 | 260.2 | 173.9 | 1063 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.211 | 1.291 | 4.266 | 1.374 | 1.307 | 15.80 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2392 | 0.3120 | 0.8213 | 0.2779 | 0.2555 | 4.674 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3108 | 0.3730 | 0.9946 | 0.4927 | 0.4562 | 4.601 |

=== "シリアライズ"

    [![10 件のドキュメントのシリアライズのスループット（GB/s）](benchmark/images/write_throughput.svg)](benchmark/images/write_throughput.svg)

    **シリアライズ時間（ms）：** simdjson では DOM を使って書き出します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | nlohmann-json | simdjson |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.884 | 2.527 | 6.544 | 7.091 | 7.384 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1831 | 0.2128 | 0.8525 | 1.263 | 0.5495 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 22.42 | 39.40 | 113.7 | 192.7 | 125.7 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.007002 | 0.01112 | 0.06845 | 0.1639 | 0.03227 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4140 | 1.040 | 2.617 | 12.80 | 2.464 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2874 | 0.3346 | 0.9156 | 1.212 | 0.8163 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 45.14 | 68.80 | 153.1 | 281.6 | 185.2 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2937 | 0.4012 | 2.714 | 9.984 | 1.603 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09611 | 0.1263 | 0.7876 | 1.420 | 0.3325 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1370 | 0.1617 | 0.7825 | 1.419 | 0.3325 |

入力やメモリ確保の条件を変えた場合は、[in-situ パースと準備済みバッファ](benchmark-dom.md#caller-prepared-writablepadded-buffer)、[出力バッファの再利用](benchmark-dom.md#document-serialization)、[ドキュメントを一から構築する場合](benchmark-dom.md#document-building)を参照してください。

未知のキーを残したまま 1 つのフィールドを変更するには、[ドキュメントのコピーを編集します](dom.md)。一部だけ形式が変わる場合は、[そのフィールドだけを C++ の構造体に JSON のまま保持できます](mixed.md)。

## 比較に影響する条件 { #what-affects-the-comparison }

*   **元の入力の保持：** in-situ パースのために入力をコピーすると、短縮できるパース時間よりコピーにかかる時間のほうが長くなることがあります。[DOM の測定結果](benchmark-dom.md#read-only-fixed-length-input)では、元の入力を残す必要がある場合、コピーの時間も含めています。
*   **メモリの再利用：** 48.8 MB の `fgo` ドキュメントを新しいアロケータで読み込むと、cpp-yyjson で 55.0 ms、yyjson で 98.3 ms かかりました。アロケータを再利用すると、それぞれ 44.9 ms と 49.8 ms になり、差が縮まりました。測定に使った Linux 環境では、同梱のバックエンドは大きな領域を確保するときに[透過的ヒュージページ](benchmark-method.md#allocator)を要求します。
*   **ビルドとマシン：** これらの数値は、Intel Core i9-12900K と GCC 15.2 を使って 11 回以上測定した結果の中央値です。ビルド済みの yyjson と simdjson には、実行ファイルに適用した `-march=x86-64-v3` やリンク時最適化を使っていません。各ライブラリのビルド設定は[測定方法と元データ](benchmark-method.md)に掲載しています。

メモリを再利用する方法は、[性能のチューニング](performance.md)を参照してください。`read<T>` が DOM を構築するかどうかを調べるには、[読み込みにドキュメントが必要な条件](read-paths.md)を参照してください。
