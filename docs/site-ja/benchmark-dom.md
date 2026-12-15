# DOM のベンチマーク { #dom-benchmarks }

[読み込みと走査](#read-performance) · [シリアライズ](#document-serialization) · [構築とシリアライズ](#document-building) · [合計時間](#how-much-do-the-largest-documents-matter) · [データバインディングのベンチマーク](benchmark-typed.md)

cpp-yyjson は [yyjson のフォーク](acknowledgements.md#yyjson)を使います。パッケージ版の yyjson とフォークでは、バージョン、コンパイラオプション、メモリ確保の動作が異なります。ビルドと入力データについては、[ベンチマークの測定方法](benchmark-method.md)で説明しています。

所要時間は**中央値（ミリ秒）** で示します。棒が短いほど高速です。グラフごとに縮尺が異なります。グラフを選択すると拡大でき、タブを切り替えると表で数値を確認できます。ダッシュは、該当する測定結果がないことを示します。

## 読み込み性能 { #read-performance }

各測定では、すべての要素を走査し、個数や合計値を確認します。DOM なら、後から任意の順序で値を検索できます。simdjson On Demand では先頭から順に 1 回走査します。この走査が高速でも、任意の順序で値を検索するときに同じコストで済むとは限りません。

### 固定長の読み取り専用入力 { #read-only-fixed-length-input }

パーサが元の入力を上書きできない場合の比較です。「**新規作成**」と「**再利用**」では、元の文字列をそのままライブラリに渡します。「**コピーあり**」の 2 つのタブでは、書き込み可能なコピーまたはパディング付きのコピーを作成する時間も含めます。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![canada：読み取り専用入力の読み込み](benchmark/images/read_canada_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_canada_fixed_input.svg)
    - [![citm_catalog：読み取り専用入力の読み込み](benchmark/images/read_citm_catalog_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_citm_catalog_fixed_input.svg)
    - [![fgo：読み取り専用入力の読み込み](benchmark/images/read_fgo_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_fgo_fixed_input.svg)
    - [![github_events：読み取り専用入力の読み込み](benchmark/images/read_github_events_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_github_events_fixed_input.svg)
    - [![gsoc-2018：読み取り専用入力の読み込み](benchmark/images/read_gsoc-2018_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_gsoc-2018_fixed_input.svg)
    - [![lottie：読み取り専用入力の読み込み](benchmark/images/read_lottie_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_lottie_fixed_input.svg)
    - [![otfcc：読み取り専用入力の読み込み](benchmark/images/read_otfcc_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_otfcc_fixed_input.svg)
    - [![poet：読み取り専用入力の読み込み](benchmark/images/read_poet_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_poet_fixed_input.svg)
    - [![twitter：読み取り専用入力の読み込み](benchmark/images/read_twitter_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_twitter_fixed_input.svg)
    - [![twitterescaped：読み取り専用入力の読み込み](benchmark/images/read_twitterescaped_fixed_input.svg){ loading=lazy width=840 height=1720 }](benchmark/images/read_twitterescaped_fixed_input.svg)

    </div>

=== "新規作成"

    読み込みごとにパーサまたはアロケータを作成します。simdjson 列は DOM API を使った結果です。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | nlohmann-json |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.451 | 2.785 | 3.402 | 3.088 | 29.90 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5965 | 0.8156 | 1.314 | 0.7436 | 8.605 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 55.05 | 98.26 | 132.8 | 125.7 | 601.8 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01927 | 0.02885 | 0.08997 | 0.02410 | 0.4527 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9330 | 1.687 | 3.853 | 1.056 | 14.87 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5022 | 0.5346 | 0.9584 | 0.6346 | 6.175 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 202.7 | 271.4 | 260.2 | 1063 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.211 | 1.291 | 4.266 | 1.374 | 15.80 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2392 | 0.3120 | 0.8213 | 0.2779 | 4.674 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3108 | 0.3730 | 0.9946 | 0.4927 | 4.601 |

=== "再利用"

    cpp-yyjson と yyjson は、入力の長さに合わせて確保したメモリプールを再利用します。RapidJSON は値の格納用とパース用のアロケータを再利用し、パースのたびに両方の `Clear()` を呼び出します。simdjson はパーサを再利用します。この比較では、nlohmann-json に再利用できるパーサはありません。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.457 | 2.798 | 3.400 | 3.077 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5957 | 0.8127 | 1.292 | 0.7391 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 44.95 | 49.84 | 101.1 | 65.40 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01941 | 0.02890 | 0.08513 | 0.02380 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9328 | 1.692 | 3.399 | 1.062 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5025 | 0.5333 | 0.9669 | 0.6337 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.7 | 196.8 | 173.5 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.200 | 1.289 | 3.896 | 1.388 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2385 | 0.3098 | 0.8076 | 0.2773 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3090 | 0.3730 | 0.9645 | 0.4922 |

=== "コピーあり・新規作成"

    cpp-yyjson、yyjson、RapidJSON は入力のコピーを in-situ パースします。simdjson の 2 つの API には、どちらにもパディング付きのコピーを渡します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.449 | 2.786 | 3.537 | 3.071 | 3.267 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5941 | 0.8155 | 1.271 | 0.7456 | 0.6462 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 69.53 | 96.76 | 126.9 | 125.8 | 89.85 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01900 | 0.02889 | 0.06129 | 0.02378 | 0.02261 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9350 | 1.686 | 2.553 | 1.057 | 1.009 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5020 | 0.5350 | 0.8108 | 0.6383 | 0.5601 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 142.2 | 201.3 | 265.2 | 260.3 | 173.9 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.206 | 1.299 | 2.844 | 1.374 | 1.307 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2393 | 0.3114 | 0.5726 | 0.2773 | 0.2555 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3081 | 0.3700 | 0.6882 | 0.4901 | 0.4562 |

=== "コピーあり・再利用"

    **コピーあり・新規作成**と同じ条件ですが、パーサまたはアロケータと、コピー先のバッファを再利用します。バイト列は引き続き読み込みごとにコピーします。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.453 | 2.795 | 3.601 | 3.085 | 3.278 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.6065 | 0.8145 | 1.280 | 0.7409 | 0.6408 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 45.08 | 49.74 | 78.54 | 63.35 | 52.36 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01929 | 0.02899 | 0.06076 | 0.02390 | 0.02241 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9274 | 1.689 | 2.542 | 1.060 | 1.011 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5007 | 0.5335 | 0.8143 | 0.6362 | 0.5574 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.8 | 162.8 | 158.7 | 119.1 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.209 | 1.284 | 2.817 | 1.374 | 1.309 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2389 | 0.3093 | 0.5706 | 0.2778 | 0.2564 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3082 | 0.3741 | 0.6927 | 0.4889 | 0.4565 |

### 呼び出し側で用意する入力バッファ（書き込み可・パディング付き・両方） { #caller-prepared-writablepadded-buffer }

これらの測定結果には、バッファの準備時間を含めていません。cpp-yyjson、yyjson、RapidJSON は入力を変更するため、書き込み可能なバッファを使います。このうち前の 2 つはパディングが必要ですが、RapidJSON では不要です。simdjson はパディング付きのバッファを読み込みます。simdjson の 2 列には、DOM の構築と On Demand による走査の結果を分けて示します。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![canada：準備済みバッファからの読み込み](benchmark/images/read_canada_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_canada_prepared_input.svg)
    - [![citm_catalog：準備済みバッファからの読み込み](benchmark/images/read_citm_catalog_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_citm_catalog_prepared_input.svg)
    - [![fgo：準備済みバッファからの読み込み](benchmark/images/read_fgo_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_fgo_prepared_input.svg)
    - [![github_events：準備済みバッファからの読み込み](benchmark/images/read_github_events_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_github_events_prepared_input.svg)
    - [![gsoc-2018：準備済みバッファからの読み込み](benchmark/images/read_gsoc-2018_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_gsoc-2018_prepared_input.svg)
    - [![lottie：準備済みバッファからの読み込み](benchmark/images/read_lottie_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_lottie_prepared_input.svg)
    - [![otfcc：準備済みバッファからの読み込み](benchmark/images/read_otfcc_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_otfcc_prepared_input.svg)
    - [![poet：準備済みバッファからの読み込み](benchmark/images/read_poet_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_poet_prepared_input.svg)
    - [![twitter：準備済みバッファからの読み込み](benchmark/images/read_twitter_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_twitter_prepared_input.svg)
    - [![twitterescaped：準備済みバッファからの読み込み](benchmark/images/read_twitterescaped_prepared_input.svg){ loading=lazy width=840 height=1036 }](benchmark/images/read_twitterescaped_prepared_input.svg)

    </div>

=== "新規作成"

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.346 | 2.681 | 3.424 | 2.976 | 3.170 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5179 | 0.7395 | 1.193 | 0.6661 | 0.5653 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 48.59 | 77.06 | 106.5 | 105.8 | 70.06 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01807 | 0.02755 | 0.06005 | 0.02268 | 0.02118 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7653 | 1.519 | 2.398 | 0.9029 | 0.8493 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4915 | 0.5237 | 0.8024 | 0.6255 | 0.5501 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 114.2 | 175.1 | 237.4 | 232.0 | 146.7 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.043 | 1.118 | 2.677 | 1.210 | 1.139 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2145 | 0.2838 | 0.5578 | 0.2519 | 0.2340 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2883 | 0.3503 | 0.6721 | 0.4650 | 0.4358 |

=== "再利用"

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.344 | 2.685 | 3.499 | 2.981 | 3.169 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5138 | 0.7317 | 1.203 | 0.6630 | 0.5633 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 42.34 | 47.22 | 75.88 | 60.52 | 49.21 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01783 | 0.02762 | 0.05959 | 0.02245 | 0.02136 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7679 | 1.522 | 2.388 | 0.9076 | 0.8618 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4921 | 0.5240 | 0.8054 | 0.6245 | 0.5528 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 96.44 | 100.2 | 158.7 | 155.1 | 115.3 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.038 | 1.117 | 2.673 | 1.213 | 1.146 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2145 | 0.2852 | 0.5403 | 0.2498 | 0.2304 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2905 | 0.3522 | 0.6752 | 0.4638 | 0.4355 |

### 読み込み時間とメモリの再利用 { #read-findings }

サイズが最も大きい 2 件のドキュメント、`fgo`（48.8 MB）と `otfcc`（66.4 MB）が合計時間の大半を占めます。読み取り専用の入力では、アロケータの再利用により、cpp-yyjson での `fgo` の読み込み時間が 55.0 ms から 44.9 ms に短縮されました。新たにメモリを確保する条件で、in-situ パースのためだけに入力をコピーすると 69.5 ms かかりましたが、準備済みのバッファを使うと 48.6 ms でした。

**準備済みの入力 10 件すべてを 1 回ずつ走査**したときの所要時間を比較します。新たにメモリを確保した場合、中央値の合計は cpp-yyjson で 168.48 ms、simdjson On Demand で 223.74 ms でした。メモリを再利用した場合の合計は、それぞれ 144.46 ms と 171.50 ms でした。On Demand の所要時間は cpp-yyjson と比べて、新規確保では 1.33×、再利用では 1.19× でした。これらの比率は合計時間を比較したもので、ドキュメントごとの比率 10 件の平均ではありません。

## 書き出し性能 { #write-performance }

### ドキュメントのシリアライズ { #document-serialization }

ベンチマークでは、測定区間の外で各ドキュメントをパースします。各ライブラリは、自身が構築したツリーをシリアライズします。simdjson は On Demand ではなく、DOM に対して `simdjson::to_string` を使います。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![canada：ドキュメントのシリアライズ](benchmark/images/write_canada_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_canada_document.svg)
    - [![citm_catalog：ドキュメントのシリアライズ](benchmark/images/write_citm_catalog_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_citm_catalog_document.svg)
    - [![fgo：ドキュメントのシリアライズ](benchmark/images/write_fgo_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_fgo_document.svg)
    - [![github_events：ドキュメントのシリアライズ](benchmark/images/write_github_events_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_github_events_document.svg)
    - [![gsoc-2018：ドキュメントのシリアライズ](benchmark/images/write_gsoc-2018_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_gsoc-2018_document.svg)
    - [![lottie：ドキュメントのシリアライズ](benchmark/images/write_lottie_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_lottie_document.svg)
    - [![otfcc：ドキュメントのシリアライズ](benchmark/images/write_otfcc_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_otfcc_document.svg)
    - [![poet：ドキュメントのシリアライズ](benchmark/images/write_poet_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_poet_document.svg)
    - [![twitter：ドキュメントのシリアライズ](benchmark/images/write_twitter_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_twitter_document.svg)
    - [![twitterescaped：ドキュメントのシリアライズ](benchmark/images/write_twitterescaped_document.svg){ loading=lazy width=840 height=884 }](benchmark/images/write_twitterescaped_document.svg)

    </div>

=== "新しい出力バッファ"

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

=== "メモリの再利用"

    cpp-yyjson と yyjson はアロケータを再利用し、RapidJSON は `StringBuffer` を再利用します。他のライブラリは書き出し時に新しい文字列を返します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.882 | 2.534 | 6.520 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1831 | 0.2125 | 0.8351 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 19.79 | 25.54 | 103.4 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006961 | 0.01115 | 0.06826 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4129 | 1.041 | 2.615 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2870 | 0.3343 | 0.9015 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 41.08 | 51.80 | 148.6 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2943 | 0.4012 | 2.741 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09582 | 0.1259 | 0.7848 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1366 | 0.1625 | 0.7885 |

### ドキュメントの構築 { #document-building }

これらのテストでは、**構築とシリアライズの両方**にかかる時間を、cpp-yyjson の C++ API と上流の yyjson の C API で比較します。大半のケースでは 100 万個の要素を構築します。長い文字列のケースでは、64 文字の文字列を 92,013 個使い、合計文字数を短い文字列 100 万個の場合とほぼ同じにしています。挿入回数と個々の文字列の長さがどちらも変わります。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![array_double：ドキュメントの構築とシリアライズ](benchmark/images/write_array_double.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_double.svg)
    - [![array_double_append：ドキュメントの構築とシリアライズ](benchmark/images/write_array_double_append.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_double_append.svg)
    - [![array_int64：ドキュメントの構築とシリアライズ](benchmark/images/write_array_int64.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_int64.svg)
    - [![array_long_string：ドキュメントの構築とシリアライズ](benchmark/images/write_array_long_string.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_long_string.svg)
    - [![array_long_string_copy：ドキュメントの構築とシリアライズ](benchmark/images/write_array_long_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_long_string_copy.svg)
    - [![array_object：ドキュメントの構築とシリアライズ](benchmark/images/write_array_object.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_object.svg)
    - [![array_string：ドキュメントの構築とシリアライズ](benchmark/images/write_array_string.svg){ loading=lazy width=840 height=376 }](benchmark/images/write_array_string.svg)
    - [![array_string_copy：ドキュメントの構築とシリアライズ](benchmark/images/write_array_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_string_copy.svg)
    - [![array_tuple：ドキュメントの構築とシリアライズ](benchmark/images/write_array_tuple.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_array_tuple.svg)
    - [![object_append：ドキュメントの構築とシリアライズ](benchmark/images/write_object_append.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_append.svg)
    - [![object_append_string_copy：ドキュメントの構築とシリアライズ](benchmark/images/write_object_append_string_copy.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_append_string_copy.svg)
    - [![object_range：ドキュメントの構築とシリアライズ](benchmark/images/write_object_range.svg){ loading=lazy width=840 height=300 }](benchmark/images/write_object_range.svg)

    </div>

=== "所要時間（ms）"

    | ケース | cpp-yyjson | yyjson | 別の実装（ms） |
    | --- | ---: | ---: | ---: |
    | [array_double](benchmark/images/write_array_double.svg) | 6.378 | 7.516 | 再利用：6.424 |
    | [array_double_append](benchmark/images/write_array_double_append.svg) | 14.49 | 14.37 | 範囲：12.71 |
    | [array_int64](benchmark/images/write_array_int64.svg) | 4.650 | 4.758 | 再利用：4.636 |
    | [array_long_string](benchmark/images/write_array_long_string.svg) | 0.6378 | 2.515 | — |
    | [array_long_string_copy](benchmark/images/write_array_long_string_copy.svg) | 1.476 | 2.910 | — |
    | [array_object](benchmark/images/write_array_object.svg) | 63.03 | 108.0 | マクロ：63.08 |
    | [array_string](benchmark/images/write_array_string.svg) | 7.679 | 8.957 | 再利用：7.697 |
    | [array_string_copy](benchmark/images/write_array_string_copy.svg) | 19.19 | 19.65 | — |
    | [array_tuple](benchmark/images/write_array_tuple.svg) | 45.62 | 60.47 | — |
    | [object_append](benchmark/images/write_object_append.svg) | 27.28 | 30.65 | — |
    | [object_append_string_copy](benchmark/images/write_object_append_string_copy.svg) | 32.40 | 35.79 | — |
    | [object_range](benchmark/images/write_object_range.svg) | 16.10 | 30.47 | — |

    4 列目は、cpp-yyjson で別の実装も測定した場合に、その結果を示します。「再利用」はアロケータを再利用する方法、「範囲」は 1 回の呼び出しで全要素を変換する方法です。`array_object` では、cpp-yyjson 列の実装はリフレクションを使い、別の実装は `VISITABLE_STRUCT` を使います。`_copy` のケースでは、文字列を借用せずにドキュメントにコピーします。

    `array_tuple`、`array_object`、`object_range`、`object_append`、`object_append_string_copy` の 5 ケースでは、32 MiB を超えるブロックを確保します。測定環境では[透過的ヒュージページ](benchmark-method.md#allocator)が所要時間に影響することがあります。このため、測定値の差から C++ インターフェースだけのコストを求めることはできません。

### 書き出し性能の比較結果 { #write-findings }

*   **シリアライズ：** `gsoc-2018` の書き出しには、同梱のバックエンドで 0.414 ms、yyjson で 1.04 ms かかりました。入力の大半が座標の `canada` では、それぞれ 1.88 ms と 2.53 ms でした。同梱のバックエンドは、浮動小数点数の書き出しに [xjb の C 移植版](acknowledgements.md#xjb)を使います。
*   **バッファの再利用：** cpp-yyjson で出力用アロケータを再利用すると、`fgo` の書き出し時間の中央値が 22.4 ms から 19.8 ms に短縮されました。`otfcc` では 45.1 ms から 41.1 ms に短縮されました。どちらも入力が大きいため、[ヒュージページの動作](benchmark-method.md#allocator)が比較結果に影響します。
*   **構築：** double 型の値を 1 つずつ追加すると、C++ では 14.49 ms、C では 14.37 ms かかりました。範囲を渡すと、C++ の処理時間が 12.71 ms に短縮されました。短い文字列をコピーすると、借用する場合の約 2.5 倍の時間がかかりました。借用するのは、[記憶領域が引き続き有効](api-lifetimes.md#strings-that-a-mutable-document-is-built-from)な文字列に限ってください。

## 大きなドキュメントが合計時間に占める割合 { #how-much-do-the-largest-documents-matter }

次の表は、10 件のドキュメントを 1 回ずつ処理した場合の合計時間を、ドキュメントごとの所要時間の中央値を足して推定したものです。読み込みには、固定長の読み取り専用入力と、新しいパーサまたはアロケータを使います。書き出しでは、既存のツリーを新しいバッファにシリアライズします。比率は、同じ処理について各ライブラリの合計時間を cpp-yyjson の合計時間で割った値です。計算には丸める前の合計時間を使います。

| ライブラリ | 読み込みと走査（ms） | 比率 | シリアライズ（ms） | 比率 |
| --- | ---: | ---: | ---: | ---: |
| cpp-yyjson | 183.38 | 1.00× | 70.87 | 1.00× |
| yyjson | 308.82 | 1.68× | 113.02 | 1.59× |
| RapidJSON | 419.84 | 2.29× | 282.10 | 3.98× |
| simdjson DOM | 393.52 | 2.15× | 324.44 | 4.58× |
| simdjson On Demand | 271.31 | 1.48× | — | — |
| nlohmann-json | 1749.60 | 9.54× | 509.64 | 7.19× |

`fgo`（48.8 MB）と `otfcc`（66.4 MB）だけで、**cpp-yyjson の読み込み時間全体の 96.6%** を占めます。短いメッセージを扱う場合は、合計時間よりも、入力別の結果や[メッセージ 1 件の測定結果](benchmark-typed.md#data-binding-findings)が参考になります。
