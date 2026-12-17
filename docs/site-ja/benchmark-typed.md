# データバインディングのベンチマーク { #data-binding-benchmarks }

読み込み時間には、JSON のパースと **C++ オブジェクト**への変換を含めます。書き出しでは、C++ オブジェクトから **JSON 文字列**を生成する時間を測ります。[DOM のベンチマーク](benchmark-dom.md)では、C++ モデルを使わずに JSON をパースして全要素を走査する時間を別に測定しています。

[モデル](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/test/bench_typed.hpp)は、`@context` や `public` といった名前も含め、すべてのキーに対応しています。7 つのドキュメントと 2 つの短いメッセージのそれぞれで、どのライブラリでも同じフィールドを使います。最後の 3 行は、[座標の型を変えて](#other-number-types) `canada` を再測定した結果です。

入力ごとに **1 回あたりの所要時間の中央値（マイクロ秒）** を比較します。棒が短いほど高速です。グラフごとに縮尺が異なります。グラフを選択すると拡大でき、タブを切り替えると表で数値を確認できます。ダッシュは比較できる測定結果がないことを示し、所要時間がゼロという意味ではありません。

## C++ の型への読み込み { #reading-into-c-types }

[サーバ設定の例](quick-start.md)では、`read<T>` で新しいオブジェクトを作ります。[連続して読み込む例](quick-start.md#try-with-server)では、`read_into` で既存のオブジェクトを再利用します。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![canada：C++ オブジェクトへの読み込み](benchmark/images/typed_read_canada.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada.svg)
    - [![citm_catalog：C++ オブジェクトへの読み込み](benchmark/images/typed_read_citm_catalog.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_citm_catalog.svg)
    - [![twitter：C++ オブジェクトへの読み込み](benchmark/images/typed_read_twitter.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitter.svg)
    - [![twitterescaped：C++ オブジェクトへの読み込み](benchmark/images/typed_read_twitterescaped.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitterescaped.svg)
    - [![poet：C++ オブジェクトへの読み込み](benchmark/images/typed_read_poet.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_poet.svg)
    - [![github_events：C++ オブジェクトへの読み込み](benchmark/images/typed_read_github_events.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_github_events.svg)
    - [![gsoc-2018：C++ オブジェクトへの読み込み](benchmark/images/typed_read_gsoc-2018.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_gsoc-2018.svg)
    - [![github_event：C++ オブジェクトへの読み込み](benchmark/images/typed_read_github_event.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_github_event.svg)
    - [![twitter_status：C++ オブジェクトへの読み込み](benchmark/images/typed_read_twitter_status.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_twitter_status.svg)
    - [![canada（float）：C++ オブジェクトへの読み込み](benchmark/images/typed_read_canada_float.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada_float.svg)
    - [![canada（バリアント）：C++ オブジェクトへの読み込み](benchmark/images/typed_read_canada_variant.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_read_canada_variant.svg)
    - [![canada（整数）：C++ オブジェクトへの読み込み](benchmark/images/typed_read_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_read_canada_integral_reals.svg)

    </div>

=== "新しいオブジェクト"

    `read<T>` は新しいオブジェクトを返します。DOM 経由では、まずドキュメントをパースし、次に `cast<T>()` を呼び出します。Glaze と reflect-cpp も読み込みごとに新しいオブジェクトを生成します。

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
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1692 | 2376 | 2032 | 3279 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2295 | 3103 | 2606 | 8191 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 967.6 | 1378 | — | — |

=== "オブジェクトの再利用"

    `read_into` は省略されたフィールドをリセットします。`merge_into` と Glaze はその値を保持するため、部分更新の性能はこの 2 列で比較できます。毎回同じ入力を読み込みます。reflect-cpp には、同じようにオブジェクトを再利用した場合の測定結果はありません。

    | 入力 | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1786 | 1783 | 2008 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 477.8 | 480.2 | 636.2 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 227.1 | 227.5 | 310.6 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 323.4 | 323.2 | 484.3 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1005 | 1004 | 1263 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 26.04 | 26.11 | 33.08 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 820.6 | 794.3 | 1306 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5302 | 0.4723 | 0.5669 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.093 | 1.143 | 1.415 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1635 | 1643 | 1912 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2144 | 2145 | 2433 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 881.5 | 881.6 | — |

=== "DOM の処理段階"

    グラフでは、`read<T>` による直接読み込みと、パース後に `cast<T>()` を呼び出す 2 通りの方法を比較します。いずれも新しい C++ オブジェクトを生成します。パーサのメモリプールを再利用するのは**プール再利用＋キャスト**だけです。

    **パースのみ**では、`read(json)` の実行から一時ドキュメントの破棄までを別に測定しています。C++ オブジェクトへの変換は含みません。

    <div class="benchmark-gallery" markdown="1">

    - [![canada：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_canada.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada.svg)
    - [![citm_catalog：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_citm_catalog.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_citm_catalog.svg)
    - [![twitter：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_twitter.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitter.svg)
    - [![twitterescaped：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_twitterescaped.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitterescaped.svg)
    - [![poet：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_poet.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_poet.svg)
    - [![github_events：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_github_events.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_github_events.svg)
    - [![gsoc-2018：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_gsoc-2018.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_gsoc-2018.svg)
    - [![github_event：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_github_event.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_github_event.svg)
    - [![twitter_status：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_twitter_status.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_twitter_status.svg)
    - [![canada（float）：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_canada_float.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_float.svg)
    - [![canada（バリアント）：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_canada_variant.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_variant.svg)
    - [![canada（整数）：直接読み込み、DOM 経由、パースのみ](benchmark/images/typed_stages_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_stages_canada_integral_reals.svg)

    </div>

    | 入力 | パースのみ | パース＋キャスト | プール再利用＋キャスト |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_stages_canada.svg) | 2210 | 2357 | 2357 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 489.8 | 691.4 | 685.0 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 194.3 | 404.2 | 402.3 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 265.1 | 476.1 | 472.9 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1104 | 1729 | 1718 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 15.03 | 47.46 | 47.58 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 874.6 | 1757 | 1739 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3627 | 0.8960 | 0.8721 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8755 | 1.860 | 1.809 |
    | [canada（float）](benchmark/images/typed_stages_canada_float.svg) | 2212 | 2376 | 2378 |
    | [canada（バリアント）](benchmark/images/typed_stages_canada_variant.svg) | 2211 | 3103 | 3111 |
    | [canada（整数）](benchmark/images/typed_stages_canada_integral_reals.svg) | 1046 | 1378 | 1378 |

### キーが欠落した場合の扱い { #what-the-reader-does-with-missing-fields }

Glaze は `error_on_unknown_keys = false` で読み込みます。GitHub イベントのペイロードでは、reflect-cpp は `rfl::DefaultIfMissing` を使い、`ref` がなくても受け付けます。モデルでは、キーがない場合（`std::optional`）と JSON の `null`（`std::variant<std::monostate, T>`）を区別します。reflect-cpp のパーサは `std::monostate` を `{}` ではなく `null` に対応付けます。

メッセージが互いに独立している場合は、[前のオブジェクトを置き換えてください](updates-and-memory-reuse.md#replace-or-patch)。そうしないと、キーがないときに前のレコードの値が次のレコードに残ることがあります。部分更新でオブジェクトを再利用すると、`merge_into` も Glaze も省略されたフィールドの値を保持します。このベンチマークでは、すべての JSON Merge Patch で 2 つの処理の結果が一致するかどうかはテストしていません。

## C++ の型からの書き出し { #writing-from-c-types }

`write(t)` は新しい文字列を返します。繰り返し書き出す場合は、[`write(t, out)` で `out` の確保済み領域を再利用できます](updates-and-memory-reuse.md#reuse-the-output-string)。

=== "グラフ"

    <div class="benchmark-gallery" markdown="1">

    - [![canada：C++ オブジェクトの書き出し](benchmark/images/typed_write_canada.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada.svg)
    - [![citm_catalog：C++ オブジェクトの書き出し](benchmark/images/typed_write_citm_catalog.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_citm_catalog.svg)
    - [![twitter：C++ オブジェクトの書き出し](benchmark/images/typed_write_twitter.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitter.svg)
    - [![twitterescaped：C++ オブジェクトの書き出し](benchmark/images/typed_write_twitterescaped.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitterescaped.svg)
    - [![poet：C++ オブジェクトの書き出し](benchmark/images/typed_write_poet.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_poet.svg)
    - [![github_events：C++ オブジェクトの書き出し](benchmark/images/typed_write_github_events.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_github_events.svg)
    - [![gsoc-2018：C++ オブジェクトの書き出し](benchmark/images/typed_write_gsoc-2018.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_gsoc-2018.svg)
    - [![github_event：C++ オブジェクトの書き出し](benchmark/images/typed_write_github_event.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_github_event.svg)
    - [![twitter_status：C++ オブジェクトの書き出し](benchmark/images/typed_write_twitter_status.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_twitter_status.svg)
    - [![canada（float）：C++ オブジェクトの書き出し](benchmark/images/typed_write_canada_float.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada_float.svg)
    - [![canada（バリアント）：C++ オブジェクトの書き出し](benchmark/images/typed_write_canada_variant.svg){ loading=lazy width=840 height=808 }](benchmark/images/typed_write_canada_variant.svg)
    - [![canada（整数）：C++ オブジェクトの書き出し](benchmark/images/typed_write_canada_integral_reals.svg){ loading=lazy width=840 height=580 }](benchmark/images/typed_write_canada_integral_reals.svg)

    </div>

=== "新しい文字列"

    `write(t)` は C++ オブジェクトを新しい文字列に書き出します。DOM 経由では、ルートの型に応じて `object(t).write()` または `array(t).write()` の実行時間を測ります。呼び出しごとにドキュメントを 1 つ作成し、文字列に書き出すまでが測定範囲です。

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
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1746 | 2066 | 2598 | 3768 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2030 | 2571 | 2375 | 3426 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 181.6 | 721.6 | — | — |

=== "メモリの再利用"

    直接書き出しと Glaze は、既存の文字列を上書きします。DOM 経由の書き出しでは、ドキュメントを新たに構築しますが、出力用のアロケータは再利用します。このベンチマークには、reflect-cpp で文字列を再利用した場合の結果はありません。

    | 入力 | `write(t, out)` | DOM 経由 | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1978 | 2324 | 2092 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 117.3 | 338.7 | 134.2 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.76 | 191.6 | 102.8 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 72.50 | 191.4 | 103.5 |
    | [poet](benchmark/images/typed_write_poet.svg) | 346.1 | 789.8 | 546.0 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.099 | 15.94 | 10.58 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 359.0 | 589.9 | 550.1 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1275 | 0.4589 | 0.1999 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3838 | 1.144 | 0.5161 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1694 | 2066 | 2407 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2010 | 2591 | 2174 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 175.7 | 718.1 | — |

Glaze は、制御文字を含む場合にも正しい JSON を生成するため、`escape_control_characters` を有効にしています。ベンチマークでは、書き出し処理ごとに出力を読み戻し、基準のオブジェクトと一致することを確認します。値が等しくても、JSON テキストが同一とは限りません。

## 座標の数値型による違い { #other-number-types }

`canada` には座標のペアが含まれます。通常のモデルでは、各座標を `double` で格納します。追加の 3 つの測定では、座標の型を次のように変えています。

*   **float** では同じ入力を使い、座標を `float` で格納します。
*   **バリアント** では `std::variant<std::int64_t, double>` を使います。読み込み時には、座標ごとに候補の中から型を選ぶ必要があります。
*   **整数**では入力も変えます。座標を丸め、入力には `-65.0` のように実数として記述します。cpp-yyjson はこうした値を整数として受け付けますが、Glaze と reflect-cpp は受け付けません。整数として書き出すと、出力は `-65` になります。この方法で処理時間を短縮すると、丸めによって元の座標の情報が失われます。

## 入力別の比較結果 { #data-binding-findings }

*   **短いメッセージ：** `github_event` は 1.1 KB のイベント、`twitter_status` は 2.5 KB のステータスです。どちらもトークン間の空白を取り除いています。読み込みでは 100 回の呼び出しをまとめて測定し、1 回あたりの時間を示します。[2.6.0](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/cpp_yyjson_bench_typed.log) と比べて、`github_event` を新しい文字列に書き出す時間は 1.4% 増えました（0.1808 µs から 0.1833 µs）。文字列を再利用した場合は 7.5% 短縮されました（0.1379 µs から 0.1275 µs）。
*   **文字列の多い入力：** 2.7.0 で出力文字列を再利用すると、書き出し時間が `github_events` で 16%、`twitterescaped` で 17% 短縮されました。ほかの 5 つのドキュメントでは、いずれも差は 3% 未満でした。
*   **UTF-8 の 3 バイト文字：** AVX2 を使うと、書き出し時に 3 バイト文字を 10 文字ずつ検証してコピーできます。`poet` を新しい文字列に直接書き出す時間は、2.6.0 の 499.4 µs から 356.2 µs に短縮されました。
*   **座標：** `canada` の直接読み込みには 1,874 µs、DOM の読み込みとキャストには 2,357 µs かかりました。座標を整数に丸めた入力では、`write(t)` の所要時間が 2.5.0 の 376 µs から 182 µs に短縮されました。

小さな差の解釈には注意してください。別のビルドでは、ライブラリを変更せずに `twitter_status` のケースを追加しただけで、`twitter` と `twitterescaped` の DOM 読み込み時間が 3.5% 変化しました。ビルド、測定精度、検証の詳細は、[測定方法と元データ](benchmark-method.md)を参照してください。
