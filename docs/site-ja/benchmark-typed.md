# データバインディングのベンチマーク { #data-binding-benchmarks }

読み込み時間には、JSON のパースと **C++ オブジェクト**への変換を含めます。書き出しでは、C++ オブジェクトから **JSON 文字列**を生成する時間を測ります。[DOM のベンチマーク](benchmark-dom.md)では、C++ モデルを使わずに JSON をパースして全要素を走査する時間を別に測定しています。

[モデル](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.8.0/test/bench_typed.hpp)は、`@context` や `public` といった名前も含め、すべてのキーに対応しています。7 つのドキュメントと 2 つの短いメッセージのそれぞれで、どのライブラリでも同じフィールドを使います。最後の 3 行は、[座標の型を変えて](#other-number-types) `canada` を再測定した結果です。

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
    | [canada](benchmark/images/typed_read_canada.svg) | 1873 | 2340 | 2130 | 3309 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 518.5 | 690.8 | 827.2 | 1673 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 321.4 | 403.3 | 457.7 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 432.5 | 473.6 | 635.8 | 1602 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1328 | 1706 | 1943 | 2821 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 36.62 | 46.80 | 59.88 | 126.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1413 | 1763 | 2002 | 3410 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.6871 | 0.9005 | 0.9669 | 2.044 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.246 | 1.857 | 1.829 | 7.794 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1691 | 2363 | 2032 | 3279 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2301 | 3082 | 2606 | 8191 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 970.9 | 1379 | — | — |

=== "オブジェクトの再利用"

    `read_into` は省略されたフィールドをリセットします。`merge_into` と Glaze はその値を保持するため、部分更新の性能はこの 2 列で比較できます。毎回同じ入力を読み込みます。reflect-cpp には、同じようにオブジェクトを再利用した場合の測定結果はありません。

    | 入力 | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1782 | 1776 | 2008 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 477.0 | 478.1 | 636.2 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 224.5 | 224.9 | 310.6 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 319.1 | 318.6 | 484.3 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1005 | 1002 | 1263 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 26.00 | 25.98 | 33.08 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 813.1 | 794.3 | 1306 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5345 | 0.4697 | 0.5669 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.078 | 1.138 | 1.415 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1634 | 1642 | 1912 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2148 | 2146 | 2433 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 883.9 | 883.0 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2193 | 2340 | 2340 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 490.2 | 690.8 | 686.7 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 193.9 | 403.3 | 404.1 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 264.2 | 473.6 | 475.6 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1100 | 1706 | 1717 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.72 | 46.80 | 46.68 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 880.3 | 1763 | 1745 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3632 | 0.9005 | 0.8649 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8850 | 1.857 | 1.802 |
    | [canada（float）](benchmark/images/typed_stages_canada_float.svg) | 2190 | 2363 | 2362 |
    | [canada（バリアント）](benchmark/images/typed_stages_canada_variant.svg) | 2192 | 3082 | 3105 |
    | [canada（整数）](benchmark/images/typed_stages_canada_integral_reals.svg) | 1042 | 1379 | 1377 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1987 | 2314 | 2299 | 3394 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 121.8 | 339.3 | 167.9 | 619.1 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 73.54 | 190.2 | 143.2 | 416.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.81 | 189.3 | 144.0 | 416.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 354.9 | 874.5 | 898.0 | 2229 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.471 | 15.92 | 13.43 | 38.63 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 357.7 | 668.4 | 914.6 | 1918 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1810 | 0.5384 | 0.3300 | 1.045 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5392 | 1.169 | 0.6568 | 2.319 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1749 | 2067 | 2598 | 3768 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2028 | 2564 | 2375 | 3426 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 181.5 | 717.6 | — | — |

=== "メモリの再利用"

    直接書き出しと Glaze は、既存の文字列を上書きします。DOM 経由の書き出しでは、ドキュメントを新たに構築しますが、出力用のアロケータは再利用します。このベンチマークには、reflect-cpp で文字列を再利用した場合の結果はありません。

    | 入力 | `write(t, out)` | DOM 経由 | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1976 | 2320 | 2092 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 118.3 | 338.8 | 134.2 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.83 | 189.1 | 102.8 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 72.53 | 188.6 | 103.5 |
    | [poet](benchmark/images/typed_write_poet.svg) | 345.5 | 787.5 | 546.0 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.047 | 15.89 | 10.58 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 355.4 | 593.2 | 550.1 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1299 | 0.4733 | 0.1999 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3845 | 1.143 | 0.5161 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1685 | 2063 | 2407 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2009 | 2578 | 2174 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 175.4 | 719.1 | — |

Glaze は、制御文字を含む場合にも正しい JSON を生成するため、`escape_control_characters` を有効にしています。ベンチマークでは、書き出し処理ごとに出力を読み戻し、基準のオブジェクトと一致することを確認します。値が等しくても、JSON テキストが同一とは限りません。

## 座標の数値型による違い { #other-number-types }

`canada` には座標のペアが含まれます。通常のモデルでは、各座標を `double` で格納します。追加の 3 つの測定では、座標の型を次のように変えています。

*   **float** では同じ入力を使い、座標を `float` で格納します。
*   **バリアント** では `std::variant<std::int64_t, double>` を使います。読み込み時には、座標ごとに候補の中から型を選ぶ必要があります。
*   **整数**では入力も変えます。座標を丸め、入力には `-65.0` のように実数として記述します。cpp-yyjson はこうした値を整数として受け付けますが、Glaze と reflect-cpp は受け付けません。整数として書き出すと、出力は `-65` になります。この方法で処理時間を短縮すると、丸めによって元の座標の情報が失われます。

## 入力別の比較結果 { #data-binding-findings }

*   **短いメッセージ：** `github_event` は 1.1 KB のイベント、`twitter_status` は 2.5 KB のステータスです。どちらもトークン間の空白を取り除いています。読み込みでは 100 回の呼び出しをまとめて測定し、1 回あたりの時間を示します。`github_event` の書き出しにかかった時間は、新しい文字列で 0.1810 µs、再利用した文字列で 0.1299 µs でした。
*   **文字列の多い入力：** 出力文字列を再利用すると、書き出し時間が `github_events` で 17%、`twitterescaped` で 17% 短縮されました。ほかの 5 つのドキュメントでは、いずれも差は 3% 未満でした。
*   **UTF-8 の 3 バイト文字：** AVX2 を使うと、書き出し時に 3 バイト文字を 10 文字ずつ検証してコピーできます。`poet` を新しい文字列に直接書き出すと、354.9 µs かかりました。
*   **座標：** `canada` の直接読み込みには 1,873 µs、DOM の読み込みとキャストには 2,340 µs かかりました。座標を整数に丸めた入力では、`write(t)` の所要時間は 181 µs でした。

小さな差の解釈には注意してください。別のビルドでは、ライブラリを変更せずに `twitter_status` のケースを追加しただけで、`twitter` と `twitterescaped` の DOM 読み込み時間が 3.5% 変化しました。ビルド、測定精度、検証の詳細は、[測定方法と元データ](benchmark-method.md)を参照してください。
