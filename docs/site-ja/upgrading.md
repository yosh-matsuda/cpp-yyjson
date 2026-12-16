# 2.6 から 2.7 への移行 { #upgrading-from-26-to-27 }

`cpp-yyjson-codegen` を使っている場合は、[ヘッダを再生成してください](#regenerate-headers)。再ビルドする前に、[同梱の C API の変更点](#backend)を確認してください。

## 複数のリリースをまたぐ移行 { #upgrading-across-releases }

現在のバージョンに対応する行から、表の順に 2.7 までの変更を確認します。ドキュメントサイトでは、各ページ下部の「**次**」で同じ順に進めます。2.4.0 を飛ばして移行する場合も、2.4.1 の移行ガイドで、範囲の扱いに関する一時的な変更を確認してください。

| 現在のバージョン | 最初に読むページ | 確認事項 |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | 例外処理、バリアントのタグ、パッチ内の `null` |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | 保存済みの JSON、借用した文字列、バリアントの候補型の選択、独自の caster |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | 診断のテスト、DOM 操作、配列シンク |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | `push_back` の副作用 |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | 数値の診断と生成された文字列の選択肢 |
| 2.5.0 | [2.5 → 2.6](upgrade-26.md) | 共有定義、共用体のデフォルト値、`allOf` |
| 2.6.0 | [2.6 → 2.7](#regenerate-headers) | 生成済みのヘッダと同梱の C API の名前 |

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
