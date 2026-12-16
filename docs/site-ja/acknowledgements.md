# 使用ライブラリとライセンス { #acknowledgements }

## yyjson

cpp-yyjson は、JSON のパース、データ表現、書き出しに [yyjson](https://github.com/ibireme/yyjson) を使用しています。

デフォルトでは、同梱の [yyjson 0.13.0 のフォーク](https://github.com/yosh-matsuda/yyjson/tree/simd)を使用します。このフォークは SIMD で文字列処理を高速化しています。2.7 以降は、ほかのライブラリが上流の yyjson をリンクできるように、同梱の C API に別の名前を使います。[上流の yyjson を使う](installation.md#use-an-existing-yyjson)こともできます。

## xjb

同梱の yyjson は、`float` と `double` の値を 10 進表記の文字列に変換する際に、[xjb](https://github.com/xjb714/xjb) の `xjb32` と `xjb64` の C 移植版を使用します。

## ライセンス { #licenses }

*   cpp-yyjson：[MIT ライセンス](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/LICENSE)
*   yyjson：[MIT ライセンスと著作権表示](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/include/yyjson_simd.h#L1-L23)
*   xjb：[Apache License 2.0](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/LICENSE-xjb) および[移植に関する注記](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/src/yyjson_simd.c#L8681-L8690)
