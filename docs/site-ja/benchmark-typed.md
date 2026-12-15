# データバインディングのベンチマーク { #data-binding-benchmarks }

読み込み時間には、JSON のパースと **C++ オブジェクト**への変換を含めます。書き出しでは、C++ オブジェクトから **JSON 文字列**を生成する時間を測ります。[DOM のベンチマーク](benchmark-dom.md)では、C++ モデルを使わずに JSON をパースして全要素を走査する時間を別に測定しています。

[モデル](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.6.0/test/bench_typed.hpp)は、`@context` や `public` といった名前も含め、すべてのキーに対応しています。7 つのドキュメントと 2 つの短いメッセージのそれぞれで、どのライブラリでも同じフィールドを使います。最後の 3 行は、[座標の型を変えて](#other-number-types) `canada` を再測定した結果です。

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
    | [canada](benchmark/images/typed_read_canada.svg) | 1906 | 2355 | 2148 | 3342 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 520.1 | 689.9 | 821.2 | 1636 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 322.1 | 404.3 | 461.6 | 1557 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 433.9 | 476.3 | 635.8 | 1583 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1319 | 1741 | 1948 | 2787 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.06 | 46.29 | 59.97 | 128.6 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1407 | 1749 | 1980 | 3395 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.7002 | 0.8897 | 0.9366 | 2.041 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.274 | 1.840 | 1.844 | 7.622 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1759 | 2376 | 2039 | 3293 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2310 | 3095 | 2634 | 7928 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 968.3 | 1390 | — | — |

=== "オブジェクトの再利用"

    `read_into` は省略されたフィールドをリセットします。`merge_into` と Glaze はその値を保持するため、部分更新の性能はこの 2 列で比較できます。毎回同じ入力を読み込みます。reflect-cpp には、同じようにオブジェクトを再利用した場合の測定結果はありません。

    | 入力 | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1809 | 1809 | 2028 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 475.3 | 477.5 | 637.9 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 221.9 | 221.7 | 312.4 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 321.6 | 321.6 | 488.4 |
    | [poet](benchmark/images/typed_read_poet.svg) | 999.1 | 999.5 | 1252 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 25.76 | 25.85 | 33.00 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 811.0 | 782.9 | 1296 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.5200 | 0.4726 | 0.5476 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.063 | 1.109 | 1.431 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1699 | 1700 | 1923 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2157 | 2156 | 2450 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 882.6 | 882.6 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2212 | 2355 | 2353 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 496.6 | 689.9 | 681.2 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 196.1 | 404.3 | 402.1 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 264.7 | 476.3 | 475.0 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1105 | 1741 | 1725 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.52 | 46.29 | 46.01 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 884.6 | 1749 | 1730 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3643 | 0.8897 | 0.8513 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.8945 | 1.840 | 1.786 |
    | [canada（float）](benchmark/images/typed_stages_canada_float.svg) | 2212 | 2376 | 2378 |
    | [canada（バリアント）](benchmark/images/typed_stages_canada_variant.svg) | 2211 | 3095 | 3116 |
    | [canada（整数）](benchmark/images/typed_stages_canada_integral_reals.svg) | 1057 | 1390 | 1380 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1984 | 2312 | 2292 | 3406 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 123.5 | 339.7 | 166.7 | 624.9 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.84 | 187.8 | 144.1 | 420.2 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 87.86 | 188.1 | 143.7 | 417.6 |
    | [poet](benchmark/images/typed_write_poet.svg) | 499.4 | 872.2 | 904.0 | 2233 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.727 | 16.01 | 13.35 | 38.66 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 360.5 | 662.9 | 910.0 | 1905 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1808 | 0.5263 | 0.3158 | 1.031 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5303 | 1.173 | 0.6639 | 2.331 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1750 | 2060 | 2595 | 3763 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2031 | 2569 | 2369 | 3422 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 180.7 | 718.2 | — | — |

=== "メモリの再利用"

    直接書き出しと Glaze は、既存の文字列を上書きします。DOM 経由の書き出しでは、ドキュメントを新たに構築しますが、出力用のアロケータは再利用します。このベンチマークには、reflect-cpp で文字列を再利用した場合の結果はありません。

    | 入力 | `write(t, out)` | DOM 経由 | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1979 | 2321 | 2087 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 120.4 | 339.5 | 131.3 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 72.06 | 187.8 | 102.5 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 71.83 | 187.7 | 102.8 |
    | [poet](benchmark/images/typed_write_poet.svg) | 489.6 | 788.8 | 548.1 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 7.427 | 15.96 | 10.69 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 357.4 | 588.3 | 546.0 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1379 | 0.4706 | 0.2001 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3974 | 1.136 | 0.5365 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1692 | 2063 | 2416 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2019 | 2584 | 2166 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 175.2 | 722.2 | — |

Glaze は、制御文字を含む場合にも正しい JSON を生成するため、`escape_control_characters` を有効にしています。ベンチマークでは、書き出し処理ごとに出力を読み戻し、基準のオブジェクトと一致することを確認します。値が等しくても、JSON テキストが同一とは限りません。

## 座標の数値型による違い { #other-number-types }

`canada` には座標のペアが含まれます。通常のモデルでは、各座標を `double` で格納します。追加の 3 つの測定では、座標の型を次のように変えています。

*   **float** では同じ入力を使い、座標を `float` で格納します。
*   **バリアント** では `std::variant<std::int64_t, double>` を使います。読み込み時には、座標ごとに候補の中から型を選ぶ必要があります。
*   **整数**では入力も変えます。座標を丸め、入力には `-65.0` のように実数として記述します。cpp-yyjson はこうした値を整数として受け付けますが、Glaze と reflect-cpp は受け付けません。整数として書き出すと、出力は `-65` になります。この方法で処理時間を短縮すると、丸めによって元の座標の情報が失われます。

## 入力別の比較結果 { #data-binding-findings }

*   **短いメッセージ：** `github_event` は 1.1 KB のイベント、`twitter_status` は 2.5 KB のステータスです。どちらもトークン間の空白を取り除いています。読み込みでは 100 回の呼び出しをまとめて測定し、1 回あたりの時間を示します。`github_event` では、文字列を再利用すると書き出し時間が 0.181 µs から 0.138 µs に短縮されました。新しい文字列に書き出した場合の [2.5.0 の結果](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.5.0/test/cpp_yyjson_bench_typed.log)は 0.215 µs でした。
*   **文字列の多い入力：** 出力文字列の再利用により、書き出し時間は `github_events` で約 15%、`twitterescaped` で 18% 短縮されましたが、他の 5 つのドキュメントではいずれも短縮率が 3% 未満でした。入力サイズだけでは、再利用の効果を判断しにくいことが分かります。
*   **座標：** `canada` の直接読み込みには 1,906 µs、DOM の読み込みとキャストには 2,355 µs かかりました。座標を整数に丸めた入力では、`write(t)` の所要時間が 2.5.0 の 376 µs から 181 µs に短縮されました。

小さな差の解釈には注意してください。別のビルドでは、ライブラリを変更せずに `twitter_status` のケースを追加しただけで、`twitter` と `twitterescaped` の DOM 読み込み時間が 3.5% 変化しました。ビルド、測定精度、検証の詳細は、[測定方法と元データ](benchmark-method.md)を参照してください。
