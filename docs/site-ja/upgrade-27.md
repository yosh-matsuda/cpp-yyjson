# 2.6 から 2.7 への移行 { #upgrading-from-26-to-27 }

`cpp-yyjson-codegen` を使っている場合は、[ヘッダを再生成してください](#regenerate-headers)。再ビルドする前に、[同梱の C API の変更点](#backend)を確認してください。

## ヘッダを再生成する { #regenerate-headers }

2.6.0 の Release 版 CLI では、`--warnings-as-errors` を指定しても、警告なしで `patternProperties` の制約が欠落することがありました。**ライブラリを更新するだけでは、生成済みのヘッダは修正されません。**

1.  [2.7.0 の CLI をビルドしてインストールします](schema-codegen.md#build-the-cli)。
2.  使用するモデルごとに CLI を再実行します。スキーマ、モデル、その他のオプションは元のままにします。次の例では、両方のヘッダを一緒にインクルードできるように、名前空間を分けています。

    ```sh
    cpp-yyjson-codegen schema.json --namespace incoming --model=read --warnings-as-errors -o read.hpp
    cpp-yyjson-codegen schema.json --namespace outgoing --model=write --warnings-as-errors -o write.hpp
    ```

3.  新しいヘッダに `yyjson::pattern_properties` がある場合は、モデルを使う前に [`yyjson::pattern_matcher<>` の特殊化](rules-formats.md#pattern-matcher)を用意します。生成したヘッダをインクルードするすべてのプログラムとライブラリを再ビルドします。
4.  有効な値と、拒否する必要がある値でテストします。[2 つのパターンを指定した例](schema-input.md#routing-keys-to-pattern-fields)では、読み込みと検証付きの書き出しのどちらも `{"x-name":"ok"}` を受け付け、`{"x-name":1}` を拒否する必要があります。

## 同梱の C API { #backend }

同梱のバックエンドは `yyjson_simd.h`、`src/yyjson_simd.c` と接頭辞 `yyjson_simd_` を使うようになりました。C++ の名前空間は `yyjson` のままです。以前の同梱版の `yyjson.h` をインクルードパスから外してください。上流の yyjson をインストールしている場合はそのまま残してください。

[移行用の対応表](api-build.md#backend-migration)を参照し、バックエンドに固有の名前を置き換えてください。例えば、アロケータの型には `yyjson::allocator`、コンセプトには `yyjson::allocator_like` を使ってください。従来のコンセプト `yyjson::yyjson_allocator` も引き続き使えます。

cpp-yyjson を使うすべてのプログラムとライブラリを同じバックエンドで再ビルドしてください。外部の yyjson を使う場合は、cpp-yyjson の構成時に `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF` を指定してください。
