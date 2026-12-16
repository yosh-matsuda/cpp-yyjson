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
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.447 | 2.785 | 3.390 | 3.079 | 29.88 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5970 | 0.8217 | 1.324 | 0.7444 | 8.533 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 54.96 | 98.28 | 133.1 | 126.0 | 603.5 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01924 | 0.02887 | 0.08958 | 0.02398 | 0.4544 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9322 | 1.687 | 3.838 | 1.056 | 14.89 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5016 | 0.5345 | 0.9516 | 0.6340 | 6.163 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 122.1 | 203.1 | 277.0 | 260.8 | 1062 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.295 | 4.251 | 1.375 | 15.82 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2405 | 0.3079 | 0.8385 | 0.2778 | 4.887 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3109 | 0.3711 | 1.004 | 0.4915 | 4.818 |

=== "再利用"

    cpp-yyjson と yyjson は、入力の長さに合わせて確保したメモリプールを再利用します。RapidJSON は値の格納用とパース用のアロケータを再利用し、パースのたびに両方の `Clear()` を呼び出します。simdjson はパーサを再利用します。この比較では、nlohmann-json に再利用できるパーサはありません。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM |
    | --- | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.457 | 2.795 | 3.399 | 3.084 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5951 | 0.8224 | 1.283 | 0.7411 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 44.93 | 49.81 | 100.8 | 65.37 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01939 | 0.02889 | 0.08495 | 0.02385 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9285 | 1.683 | 3.555 | 1.064 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5023 | 0.5326 | 0.9676 | 0.6321 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.1 | 103.7 | 196.1 | 173.7 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.200 | 1.294 | 3.952 | 1.383 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2377 | 0.3087 | 0.8086 | 0.2838 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3096 | 0.3689 | 0.9928 | 0.4911 |

=== "コピーあり・新規作成"

    cpp-yyjson、yyjson、RapidJSON は入力のコピーを in-situ パースします。simdjson の 2 つの API には、どちらにもパディング付きのコピーを渡します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.448 | 2.784 | 3.565 | 3.082 | 3.266 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.5944 | 0.8143 | 1.277 | 0.7463 | 0.6450 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 69.29 | 96.90 | 127.0 | 126.5 | 90.08 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01921 | 0.02890 | 0.06127 | 0.02390 | 0.02357 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9348 | 1.686 | 2.561 | 1.059 | 1.012 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5018 | 0.5354 | 0.8113 | 0.6376 | 0.5612 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 142.0 | 201.7 | 262.5 | 261.6 | 174.2 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.199 | 1.294 | 2.841 | 1.375 | 1.306 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2365 | 0.3067 | 0.5733 | 0.2796 | 0.2570 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3092 | 0.3735 | 0.6870 | 0.4899 | 0.4549 |

=== "コピーあり・再利用"

    **コピーあり・新規作成**と同じ条件ですが、パーサまたはアロケータと、コピー先のバッファを再利用します。バイト列は引き続き読み込みごとにコピーします。

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_fixed_input.svg) | 2.454 | 2.795 | 3.545 | 3.076 | 3.260 |
    | [citm_catalog](benchmark/images/read_citm_catalog_fixed_input.svg) | 0.6011 | 0.8142 | 1.278 | 0.7426 | 0.6410 |
    | [fgo](benchmark/images/read_fgo_fixed_input.svg) | 45.04 | 49.70 | 78.40 | 63.33 | 52.48 |
    | [github_events](benchmark/images/read_github_events_fixed_input.svg) | 0.01928 | 0.02913 | 0.06080 | 0.02346 | 0.02268 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_fixed_input.svg) | 0.9284 | 1.684 | 2.546 | 1.056 | 1.012 |
    | [lottie](benchmark/images/read_lottie_fixed_input.svg) | 0.5017 | 0.5330 | 0.8171 | 0.6342 | 0.5591 |
    | [otfcc](benchmark/images/read_otfcc_fixed_input.svg) | 100.0 | 103.9 | 162.2 | 159.2 | 118.9 |
    | [poet](benchmark/images/read_poet_fixed_input.svg) | 1.207 | 1.283 | 2.841 | 1.377 | 1.311 |
    | [twitter](benchmark/images/read_twitter_fixed_input.svg) | 0.2393 | 0.3096 | 0.5631 | 0.2778 | 0.2551 |
    | [twitterescaped](benchmark/images/read_twitterescaped_fixed_input.svg) | 0.3095 | 0.3754 | 0.6819 | 0.4888 | 0.4555 |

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
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.344 | 2.681 | 3.465 | 2.974 | 3.158 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5131 | 0.7341 | 1.194 | 0.6665 | 0.5661 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 48.69 | 77.23 | 106.7 | 106.2 | 70.16 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01788 | 0.02754 | 0.06034 | 0.02314 | 0.02127 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7721 | 1.519 | 2.390 | 0.9077 | 0.8540 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4905 | 0.5230 | 0.8005 | 0.6261 | 0.5526 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 114.0 | 174.2 | 236.6 | 233.6 | 147.2 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.038 | 1.122 | 2.676 | 1.211 | 1.137 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2140 | 0.2857 | 0.5507 | 0.2510 | 0.2322 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2886 | 0.3520 | 0.6698 | 0.4649 | 0.4348 |

=== "再利用"

    | 入力 | cpp-yyjson | yyjson | RapidJSON | simdjson DOM | On Demand |
    | --- | ---: | ---: | ---: | ---: | ---: |
    | [canada](benchmark/images/read_canada_prepared_input.svg) | 2.346 | 2.685 | 3.448 | 2.981 | 3.160 |
    | [citm_catalog](benchmark/images/read_citm_catalog_prepared_input.svg) | 0.5121 | 0.7394 | 1.206 | 0.6633 | 0.5627 |
    | [fgo](benchmark/images/read_fgo_prepared_input.svg) | 42.36 | 47.15 | 75.98 | 60.51 | 49.19 |
    | [github_events](benchmark/images/read_github_events_prepared_input.svg) | 0.01793 | 0.02763 | 0.05963 | 0.02268 | 0.02128 |
    | [gsoc-2018](benchmark/images/read_gsoc-2018_prepared_input.svg) | 0.7652 | 1.521 | 2.387 | 0.9056 | 0.8573 |
    | [lottie](benchmark/images/read_lottie_prepared_input.svg) | 0.4917 | 0.5250 | 0.8064 | 0.6231 | 0.5521 |
    | [otfcc](benchmark/images/read_otfcc_prepared_input.svg) | 96.51 | 100.4 | 158.3 | 155.4 | 115.4 |
    | [poet](benchmark/images/read_poet_prepared_input.svg) | 1.029 | 1.118 | 2.665 | 1.214 | 1.147 |
    | [twitter](benchmark/images/read_twitter_prepared_input.svg) | 0.2140 | 0.2855 | 0.5383 | 0.2500 | 0.2312 |
    | [twitterescaped](benchmark/images/read_twitterescaped_prepared_input.svg) | 0.2898 | 0.3547 | 0.6656 | 0.4642 | 0.4362 |

### 読み込み時間とメモリの再利用 { #read-findings }

サイズが最も大きい 2 件のドキュメント、`fgo`（48.8 MB）と `otfcc`（66.4 MB）が合計時間の大半を占めます。読み取り専用の入力では、アロケータの再利用により、cpp-yyjson での `fgo` の読み込み時間が 55.0 ms から 44.9 ms に短縮されました。新たにメモリを確保する条件で、in-situ パースのためだけに入力をコピーすると 69.3 ms かかりましたが、準備済みのバッファを使うと 48.7 ms でした。

**準備済みの入力 10 件すべてを 1 回ずつ走査**したときの所要時間を比較します。新たにメモリを確保した場合、中央値の合計は cpp-yyjson で 168.34 ms、simdjson On Demand で 224.35 ms でした。メモリを再利用した場合の合計は、それぞれ 144.54 ms と 171.54 ms でした。On Demand の所要時間は cpp-yyjson と比べて、新規確保では 1.33×、再利用では 1.19× でした。これらの比率は合計時間を比較したもので、ドキュメントごとの比率 10 件の平均ではありません。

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

=== "メモリの再利用"

    cpp-yyjson と yyjson はアロケータを再利用し、RapidJSON は `StringBuffer` を再利用します。他のライブラリは書き出し時に新しい文字列を返します。

    | 入力 | cpp-yyjson | yyjson | RapidJSON |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/write_canada_document.svg) | 1.884 | 2.535 | 6.522 |
    | [citm_catalog](benchmark/images/write_citm_catalog_document.svg) | 0.1829 | 0.2127 | 0.8359 |
    | [fgo](benchmark/images/write_fgo_document.svg) | 19.77 | 25.54 | 105.0 |
    | [github_events](benchmark/images/write_github_events_document.svg) | 0.006968 | 0.01115 | 0.06824 |
    | [gsoc-2018](benchmark/images/write_gsoc-2018_document.svg) | 0.4133 | 1.040 | 2.667 |
    | [lottie](benchmark/images/write_lottie_document.svg) | 0.2867 | 0.3346 | 0.9059 |
    | [otfcc](benchmark/images/write_otfcc_document.svg) | 41.02 | 51.79 | 142.0 |
    | [poet](benchmark/images/write_poet_document.svg) | 0.2946 | 0.4009 | 2.734 |
    | [twitter](benchmark/images/write_twitter_document.svg) | 0.09569 | 0.1260 | 0.7964 |
    | [twitterescaped](benchmark/images/write_twitterescaped_document.svg) | 0.1363 | 0.1621 | 0.8133 |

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
    | [array_double](benchmark/images/write_array_double.svg) | 6.362 | 7.523 | 再利用：6.406 |
    | [array_double_append](benchmark/images/write_array_double_append.svg) | 14.47 | 14.38 | 範囲：12.69 |
    | [array_int64](benchmark/images/write_array_int64.svg) | 4.636 | 4.765 | 再利用：4.622 |
    | [array_long_string](benchmark/images/write_array_long_string.svg) | 0.6399 | 2.515 | — |
    | [array_long_string_copy](benchmark/images/write_array_long_string_copy.svg) | 1.466 | 2.911 | — |
    | [array_object](benchmark/images/write_array_object.svg) | 62.96 | 108.1 | マクロ：63.03 |
    | [array_string](benchmark/images/write_array_string.svg) | 7.639 | 8.967 | 再利用：7.701 |
    | [array_string_copy](benchmark/images/write_array_string_copy.svg) | 19.16 | 19.56 | — |
    | [array_tuple](benchmark/images/write_array_tuple.svg) | 45.50 | 60.52 | — |
    | [object_append](benchmark/images/write_object_append.svg) | 27.18 | 30.78 | — |
    | [object_append_string_copy](benchmark/images/write_object_append_string_copy.svg) | 32.52 | 36.01 | — |
    | [object_range](benchmark/images/write_object_range.svg) | 16.05 | 30.45 | — |

    4 列目は、cpp-yyjson で別の実装も測定した場合に、その結果を示します。「再利用」はアロケータを再利用する方法、「範囲」は 1 回の呼び出しで全要素を変換する方法です。`array_object` では、cpp-yyjson 列の実装はリフレクションを使い、別の実装は `VISITABLE_STRUCT` を使います。`_copy` のケースでは、文字列を借用せずにドキュメントにコピーします。

    `array_tuple`、`array_object`、`object_range`、`object_append`、`object_append_string_copy` の 5 ケースでは、32 MiB を超えるブロックを確保します。測定環境では[透過的ヒュージページ](benchmark-method.md#allocator)が所要時間に影響することがあります。このため、測定値の差から C++ インターフェースだけのコストを求めることはできません。

### 書き出し性能の比較結果 { #write-findings }

*   **シリアライズ：** `gsoc-2018` の書き出しには、同梱のバックエンドで 0.413 ms、yyjson で 1.04 ms かかりました。入力の大半が座標の `canada` では、それぞれ 1.88 ms と 2.53 ms でした。同梱のバックエンドは、浮動小数点数の書き出しに [xjb の C 移植版](acknowledgements.md#xjb)を使います。
*   **バッファの再利用：** cpp-yyjson で出力用アロケータを再利用すると、`fgo` の書き出し時間の中央値が 22.4 ms から 19.8 ms に短縮されました。`otfcc` では 45.2 ms から 41.0 ms に短縮されました。どちらも入力が大きいため、[ヒュージページの動作](benchmark-method.md#allocator)が比較結果に影響します。
*   **構築：** double 型の値を 1 つずつ追加すると、C++ では 14.47 ms、C では 14.38 ms かかりました。範囲を渡すと、C++ の処理時間が 12.69 ms に短縮されました。短い文字列をコピーすると、借用する場合の約 2.5 倍の時間がかかりました。借用するのは、[記憶領域が引き続き有効](api-lifetimes.md#strings-that-a-mutable-document-is-built-from)な文字列に限ってください。

## 大きなドキュメントが合計時間に占める割合 { #how-much-do-the-largest-documents-matter }

次の表は、10 件のドキュメントを 1 回ずつ処理した場合の合計時間を、ドキュメントごとの所要時間の中央値を足して推定したものです。読み込みには、固定長の読み取り専用入力と、新しいパーサまたはアロケータを使います。書き出しでは、既存のツリーを新しいバッファにシリアライズします。比率は、同じ処理について各ライブラリの合計時間を cpp-yyjson の合計時間で割った値です。計算には丸める前の合計時間を使います。

| ライブラリ | 読み込みと走査（ms） | 比率 | シリアライズ（ms） | 比率 |
| --- | ---: | ---: | ---: | ---: |
| cpp-yyjson | 183.32 | 1.00× | 70.88 | 1.00× |
| yyjson | 309.20 | 1.69× | 113.19 | 1.60× |
| RapidJSON | 425.83 | 2.32× | 289.13 | 4.08× |
| simdjson DOM | 394.48 | 2.15× | 324.24 | 4.57× |
| simdjson On Demand | 271.81 | 1.48× | — | — |
| nlohmann-json | 1750.44 | 9.55× | 512.68 | 7.23× |

`fgo`（48.8 MB）と `otfcc`（66.4 MB）だけで、**cpp-yyjson の読み込み時間全体の 96.6%** を占めます。短いメッセージを扱う場合は、合計時間よりも、入力別の結果や[メッセージ 1 件の測定結果](benchmark-typed.md#data-binding-findings)が参考になります。
