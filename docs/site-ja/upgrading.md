# 2.5 から 2.6 への移行 { #upgrading-from-25-to-26 }

`cpp-yyjson-codegen` を使っている場合は、2.5 で使ったものと同じオプションでヘッダを再生成してください。2.5 でチェックに通ったスキーマでも、ネストの深さのチェックに失敗することがあります。C++ ライブラリだけを使っている場合は、[caster と直接読み込み](#casters-and-direct-reads)を参照してください。

## 複数のリリースをまたぐ移行 { #upgrading-across-releases }

現在のバージョンに対応する行から、表の順に 2.6 までの変更を確認します。ドキュメントサイトでは、ページ下部の「**次**」で同じ順に進めます。2.4.0 を飛ばして移行する場合も、2.4.1 の移行ガイドで、範囲の扱いに関する一時的な変更を確認してください。

| 現在のバージョン | 最初に読むページ | 確認事項 |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | 例外処理、バリアントのタグ、パッチ内の `null` |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | 保存済みの JSON、借用した文字列、バリアントの候補型の選択、独自の caster |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | 診断のテスト、DOM 操作、配列シンク |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | `push_back` の副作用 |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | 数値の診断と生成された文字列の選択肢 |
| 2.5.0 | [2.5 → 2.6](#schema-generation) | 共有定義、共用体のデフォルト値、`allOf` |

## スキーマからの C++ コード生成 { #schema-generation }

### `schema nesting exceeds 100 levels`

ネストの上限は引き続き 100 階層です。2.5 では、共有定義を最初に浅い位置で使うと、後で同じ定義を深い位置で使って上限を超えても、検出できないことがありました。2.6 では、CLI が**使用箇所ごとに**チェックする定義の範囲が広がりました。

1.  **エラー箇所を特定する：** 標準エラー出力に示されたファイルを開き、JSON Pointer をたどります。パスが `/$ref` で終わる場合は、その参照をたどって定義を確認します。パスが共有定義の内部を指す場合は、ルートからその位置に至るすべての経路を確認します。ポインタ内のスラッシュを数えるのではなく、使用箇所までの深さと参照先の定義内での深さの**両方**を数えます。
2.  **最も深い分岐を確認する：** [draft-07](schema-input.md#recursive-draft-07-definitions) では、共有する構造体の文字列の選択肢と、[必須キーのグループ](schema-input.md#alternatives-of-required-keys)内の `properties` も数えます。draft-07 と [2020-12](schema-input.md#nesting-depth) のどちらでも、CLI が `patternProperties` や `additionalProperties` の下でチェックするスキーマは、ヘッダに出力されなくても数えます。例えば `--no-pattern` を指定しても、このチェックは省略されません。
3.  **ネストを浅くしてヘッダを再生成する：** 例えば、互いに異なる文字列定数から選ぶ場合、選択肢に他の制約がなければ、[同等の `enum`](upgrade-25.md#string-alternatives) に置き換えます。2020-12 では、再帰しない `$ref` 自体が 1 階層分に相当するため、部分木を `$defs` に移してもカウントはリセットされません。単純な参照をインライン化すると 1 階層減らせる場合があります。生成される型名に変更がないか確認します。

例えば、draft-07 の 99 階層目にあるプロパティが共有オブジェクトを参照するとします。そのオブジェクトの文字列プロパティは 100 階層目にあります。CLI がそのプロパティの文字列定数の `oneOf` を保持すると、各分岐は 101 階層目に達します。文字列プロパティに同等の `enum` を指定すれば、深さは 100 階層に収まります。

### null を許可する選択肢と文字列のデフォルト値 { #string-defaults-for-a-nullable-alternative }

draft-07 と 2020-12 では、[異なる JSON 型の共用体](schema-input.md#distinct-json-types)の選択肢の 1 つが[文字列定数と `null` の組み合わせ](schema-input.md#two-branch-unions-with-null)でも、文字列をデフォルト値に指定できるようになりました。`null` と並べてインラインで記述した定数は、[文字列の `enum` に変換できる](schema-input.md#unions-of-string-constants)必要があります。`anyOf` または `oneOf` と同じ位置で、[**外側の共用体**に `default` を指定してください](schema-input.md#union-defaults-and-annotations)。選択肢の内部で指定したデフォルト値ではフィールドは初期化されません。

次の例ではプロパティを省略できます。指定する場合は `"a"`、`"b"`、`null`、または真偽値を使えます。

```json
{
  "type": "object",
  "properties": {
    "x": {
      "anyOf": [
        {"anyOf": [{"oneOf": [{"const": "a"}, {"const": "b"}]}, {"type": "null"}]},
        {"type": "boolean"}
      ],
      "default": "a"
    }
  }
}
```

[読み込みモデル](schema-codegen.md#choose-a-read-or-write-model)では、`{}` を読み込むと `x` の値は `"a"` になり、`{"x":null}` を読み込むと `null` が保持されます。書き出しモデルでは、値を設定するまで `x` は存在しません。必須キーのグループなど、キーの有無に依存する規則がある場合は、読み込みモデルでも[キーの欠落をそのまま保持します](schema-input.md#missing-keys-and-defaults)。デフォルト値に `"other"` を指定すると文字列の選択肢が選ばれますが、その制約に違反するため、CLI は [`schema-quality`](schema-diagnostics.md#read-a-warning) を報告します。

### `allOf` 内の閉じたオブジェクト { #closed-objects-in-allof }

CLI は [`allOf` 内の閉じたオブジェクト](schema-input.md#object-products-in-json-schema)を組み合わせられるようになりました。閉じたオブジェクトごとに、組み合わせた結果に含まれるすべてのプロパティを列挙する必要があります。`closed object excludes an allOf property` が表示された場合は、別のオペランドですでに制約を定義しているプロパティについて、`{}` または `true` を使って[欠けている名前を追加してください](schema-diagnostics.md#fix-a-closed-object-in-allof)。

## caster と直接読み込み { #casters-and-direct-reads }

caster がオブジェクトまたは配列を必要とする場合は、その `json_view` に対して `cast<yyjson::json_object_view>()` または `cast<yyjson::json_array_view>()` を呼び出してください。これらの[チェック付きビュー](rules-casters.md#reading-a-json-value-in-a-caster)は、JSON の種類が異なる場合に `yyjson::bad_cast` を送出します。代わりに `std::nullopt` を受け取りたい場合は、引き続き `as_object()` または `as_array()` を使ってください。

ルートが特定の構造体の場合、`read<T>` と `read_into` は、入力全体ではなく [1 つのフィールドだけを対象にドキュメントを構築](api-functions.md#direct-reads-and-the-fallback-to-a-document)できるようになりました。`merge_into` はこの最適化を使いません。読み込み時には、[数値に関する `items` の制約違反](rules-checks.md#the-cost-of-constraints)の一部も、ドキュメントを構築せずに報告できます。
