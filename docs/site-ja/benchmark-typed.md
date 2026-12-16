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
    | [canada](benchmark/images/typed_read_canada.svg) | 1944 | 2352 | 2124 | 3310 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 522.1 | 688.5 | 823.8 | 1667 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 322.1 | 400.8 | 457.2 | 1574 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 434.9 | 475.6 | 635.2 | 1595 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1314 | 1720 | 1966 | 2797 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 37.28 | 45.74 | 60.13 | 127.1 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 1424 | 1748 | 2003 | 3401 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.7051 | 0.8965 | 0.9600 | 2.029 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.255 | 1.842 | 1.830 | 7.746 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1757 | 2372 | 2027 | 3281 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2306 | 3101 | 2609 | 8280 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 968.7 | 1388 | — | — |

=== "オブジェクトの再利用"

    `read_into` は省略されたフィールドをリセットします。`merge_into` と Glaze はその値を保持するため、部分更新の性能はこの 2 列で比較できます。毎回同じ入力を読み込みます。reflect-cpp には、同じようにオブジェクトを再利用した場合の測定結果はありません。

    | 入力 | `read_into` | `merge_into` | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_read_canada.svg) | 1860 | 1851 | 2004 |
    | [citm_catalog](benchmark/images/typed_read_citm_catalog.svg) | 474.2 | 477.6 | 637.7 |
    | [twitter](benchmark/images/typed_read_twitter.svg) | 221.6 | 221.8 | 311.4 |
    | [twitterescaped](benchmark/images/typed_read_twitterescaped.svg) | 321.0 | 321.0 | 483.5 |
    | [poet](benchmark/images/typed_read_poet.svg) | 1004 | 1007 | 1273 |
    | [github_events](benchmark/images/typed_read_github_events.svg) | 25.51 | 25.43 | 32.92 |
    | [gsoc-2018](benchmark/images/typed_read_gsoc-2018.svg) | 824.9 | 793.8 | 1368 |
    | [github_event](benchmark/images/typed_read_github_event.svg) | 0.4992 | 0.4745 | 0.5619 |
    | [twitter_status](benchmark/images/typed_read_twitter_status.svg) | 1.053 | 1.116 | 1.416 |
    | [canada（float）](benchmark/images/typed_read_canada_float.svg) | 1708 | 1715 | 1906 |
    | [canada（バリアント）](benchmark/images/typed_read_canada_variant.svg) | 2148 | 2151 | 2437 |
    | [canada（整数）](benchmark/images/typed_read_canada_integral_reals.svg) | 880.8 | 880.9 | — |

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
    | [canada](benchmark/images/typed_stages_canada.svg) | 2208 | 2352 | 2353 |
    | [citm_catalog](benchmark/images/typed_stages_citm_catalog.svg) | 491.7 | 688.5 | 684.8 |
    | [twitter](benchmark/images/typed_stages_twitter.svg) | 194.0 | 400.8 | 400.5 |
    | [twitterescaped](benchmark/images/typed_stages_twitterescaped.svg) | 267.3 | 475.6 | 475.7 |
    | [poet](benchmark/images/typed_stages_poet.svg) | 1108 | 1720 | 1719 |
    | [github_events](benchmark/images/typed_stages_github_events.svg) | 14.81 | 45.74 | 47.44 |
    | [gsoc-2018](benchmark/images/typed_stages_gsoc-2018.svg) | 876.5 | 1748 | 1737 |
    | [github_event](benchmark/images/typed_stages_github_event.svg) | 0.3640 | 0.8965 | 0.8430 |
    | [twitter_status](benchmark/images/typed_stages_twitter_status.svg) | 0.9034 | 1.842 | 1.784 |
    | [canada（float）](benchmark/images/typed_stages_canada_float.svg) | 2207 | 2372 | 2373 |
    | [canada（バリアント）](benchmark/images/typed_stages_canada_variant.svg) | 2208 | 3101 | 3109 |
    | [canada（整数）](benchmark/images/typed_stages_canada_integral_reals.svg) | 1058 | 1388 | 1386 |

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
    | [canada](benchmark/images/typed_write_canada.svg) | 1982 | 2318 | 2295 | 3399 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 122.5 | 339.2 | 174.5 | 620.9 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 71.78 | 188.5 | 143.0 | 416.3 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 86.92 | 189.3 | 143.3 | 416.9 |
    | [poet](benchmark/images/typed_write_poet.svg) | 517.1 | 880.1 | 903.3 | 2227 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 8.308 | 16.03 | 13.40 | 38.82 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 352.5 | 665.6 | 910.7 | 1913 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1805 | 0.5228 | 0.3244 | 1.039 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.5402 | 1.172 | 0.6736 | 2.338 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1756 | 2070 | 2592 | 3767 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2036 | 2584 | 2374 | 3432 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 181.6 | 720.1 | — | — |

=== "メモリの再利用"

    直接書き出しと Glaze は、既存の文字列を上書きします。DOM 経由の書き出しでは、ドキュメントを新たに構築しますが、出力用のアロケータは再利用します。このベンチマークには、reflect-cpp で文字列を再利用した場合の結果はありません。

    | 入力 | `write(t, out)` | DOM 経由 | Glaze |
    | --- | ---: | ---: | ---: |
    | [canada](benchmark/images/typed_write_canada.svg) | 1974 | 2320 | 2084 |
    | [citm_catalog](benchmark/images/typed_write_citm_catalog.svg) | 119.7 | 339.5 | 134.6 |
    | [twitter](benchmark/images/typed_write_twitter.svg) | 71.06 | 188.4 | 103.9 |
    | [twitterescaped](benchmark/images/typed_write_twitterescaped.svg) | 71.07 | 188.5 | 103.4 |
    | [poet](benchmark/images/typed_write_poet.svg) | 508.2 | 794.0 | 548.4 |
    | [github_events](benchmark/images/typed_write_github_events.svg) | 6.879 | 15.99 | 10.66 |
    | [gsoc-2018](benchmark/images/typed_write_gsoc-2018.svg) | 351.4 | 590.0 | 548.2 |
    | [github_event](benchmark/images/typed_write_github_event.svg) | 0.1355 | 0.4658 | 0.1998 |
    | [twitter_status](benchmark/images/typed_write_twitter_status.svg) | 0.3906 | 1.135 | 0.5248 |
    | [canada（float）](benchmark/images/typed_write_canada_float.svg) | 1703 | 2064 | 2410 |
    | [canada（バリアント）](benchmark/images/typed_write_canada_variant.svg) | 2018 | 2593 | 2171 |
    | [canada（整数）](benchmark/images/typed_write_canada_integral_reals.svg) | 174.9 | 717.5 | — |

Glaze は、制御文字を含む場合にも正しい JSON を生成するため、`escape_control_characters` を有効にしています。ベンチマークでは、書き出し処理ごとに出力を読み戻し、基準のオブジェクトと一致することを確認します。値が等しくても、JSON テキストが同一とは限りません。

## 座標の数値型による違い { #other-number-types }

`canada` には座標のペアが含まれます。通常のモデルでは、各座標を `double` で格納します。追加の 3 つの測定では、座標の型を次のように変えています。

*   **float** では同じ入力を使い、座標を `float` で格納します。
*   **バリアント** では `std::variant<std::int64_t, double>` を使います。読み込み時には、座標ごとに候補の中から型を選ぶ必要があります。
*   **整数**では入力も変えます。座標を丸め、入力には `-65.0` のように実数として記述します。cpp-yyjson はこうした値を整数として受け付けますが、Glaze と reflect-cpp は受け付けません。整数として書き出すと、出力は `-65` になります。この方法で処理時間を短縮すると、丸めによって元の座標の情報が失われます。

## 入力別の比較結果 { #data-binding-findings }

*   **短いメッセージ：** `github_event` は 1.1 KB のイベント、`twitter_status` は 2.5 KB のステータスです。どちらもトークン間の空白を取り除いています。読み込みでは 100 回の呼び出しをまとめて測定し、1 回あたりの時間を示します。`github_event` では、文字列を再利用すると書き出し時間が 0.181 µs から 0.135 µs に短縮されました。新しい文字列に書き出した場合の [2.5.0 の結果](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.5.0/test/cpp_yyjson_bench_typed.log)は 0.215 µs でした。
*   **文字列の多い入力：** 出力文字列の再利用により、書き出し時間は `github_events` で約 17%、`twitterescaped` で 18% 短縮されましたが、他の 5 つのドキュメントではいずれも短縮率が 3% 未満でした。入力サイズだけでは、再利用の効果を判断しにくいことが分かります。
*   **座標：** `canada` の直接読み込みには 1,944 µs、DOM の読み込みとキャストには 2,352 µs かかりました。座標を整数に丸めた入力では、`write(t)` の所要時間が 2.5.0 の 376 µs から 182 µs に短縮されました。

小さな差の解釈には注意してください。別のビルドでは、ライブラリを変更せずに `twitter_status` のケースを追加しただけで、`twitter` と `twitterescaped` の DOM 読み込み時間が 3.5% 変化しました。ビルド、測定精度、検証の詳細は、[測定方法と元データ](benchmark-method.md)を参照してください。
