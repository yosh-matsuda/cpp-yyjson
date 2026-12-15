# 2.2 から 2.3 への移行 { #upgrading-from-22-to-23 }

2.3 では、JSON Schema と OpenAPI に対応する [C++ コードジェネレータ](schema-codegen.md)が加わりました。既存のプログラムでは、まず保存済みの JSON を引き続き読み込めるか確認してください。2.3 では `yyjson::readable` と `yyjson::writable` がチェックする変換が増えたため、次に `yyjson::read<T>` と `yyjson::write` を呼び出すコードを再コンパイルしてください。

| プログラムで使っているもの | 最初に確認する項目 |
| --- | --- |
| 独自の型をキーとするマップ、上限のある範囲、位置でフィールドを対応付ける構造体 | [保存済みの JSON と配列の上限](#stored-json-and-array-limits) |
| 文字列ビュー、派生コンテナ、再利用する読み込み先 | [読み込みで得られる値](#values-returned-by-a-read) |
| 受け付ける入力が重複する候補型、副作用を伴う caster | [バリアントの候補型の選択](#variant-selection) |
| 独自の変換、特に `final` を指定した caster | [caster、アノテーション、読み込みのチェック](#casters-annotations-and-read-checks) |
| 再帰コンテナ、`writable<T>` に基づく処理の切り替え | [再帰型と書き出しのチェック](#recursive-types-and-write-checks) |

## 保存済みの JSON と配列の上限 { #stored-json-and-array-limits }

### キーの caster に `final` を指定したマップ { #maps-with-a-final-caster-for-the-key }

マップのキーが文字列に変換可能なクラスで、キー用のユーザ定義の caster に `final` を指定している場合は、**2.3 で読み込む前に保存済みのオブジェクトをペアの配列に変換してください**。例えば、caster が文字列を書き出す場合でも、`{"a":1}` を `[["a",1]]` に変換します。キーが数値の場合、2.2 では `{42:7}` のような不正な JSON を書き出すことがありました。その場合は元データから JSON を再生成してください。2.3 では `[[42,7]]` と書き出します。

読み込み側はこの配列を想定し、キーごとに `from_json` を呼び出すようになりました。2.2 ではメンバ名からキーを構築していました。読み込み用と書き出し用のスキーマは、どちらもペアの配列を表すようになりました。

キーが `std::string` または `std::string_view` のマップは、引き続きオブジェクト形式です。外部のフォーマットでオブジェクトが必要な場合は、`std::string` をキーとするマップに[変換してください](conversions.md#conversions-that-may-surprise)。

### 範囲の容量と上限 { #fixed-capacity-ranges }

`boost::container::small_vector` はインライン容量を超えて拡張できるようになりました。`boost::container::static_vector` の上限は引き続き固定です。拡張可能なコンテナに上限を設けるには、制約を明示的に宣言してください。

読み込み側は `capacity()` が静的な場合に限り、範囲に[上限がある](conversions.md#values-that-do-not-convert)と見なします。上限は `T::static_capacity` または定数式 `T::capacity()` から取得します。上限がある範囲には `maxItems` または `maxProperties` が付くようになったため、保存済みのスキーマを更新してください。より厳しい上限を明示している場合は、引き続きその上限を適用します。

次のサイズエラーに関するテストを確認してください。

| 入力 | 診断 |
| --- | --- |
| 上限を超えた配列 | `expected an array of at most N elements` |
| 上限を超えたオブジェクト | `expected an object of at most N members` |

読み込み側は、名前が重複するものも含めて JSON の要素やメンバを数えます。位置でフィールドを対応付ける構造体に上限付きの `extra_items` がある場合、`N` にはそれより前の位置がすべて含まれ、エラーには構造体名が示されます。ペアを要素とする固定長の範囲では、メンバ数の不一致がメンバの変換エラーより優先されます。

### 範囲の要素が配列形式の構造体の場合 { #reading-positional-structs-inside-ranges }

範囲の要素に `yyjson::as_array` を指定した構造体を使う場合、ドキュメントを構築せずに読み込めるようになりました。`max_items` をテストするときは、末尾の範囲が破棄する要素も含め、入力の**すべての**要素を数えてください。以前は要素を破棄すれば上限に収まった配列でも、読み込みに失敗することがあります。caster のあるフィールドでは、フィールドと caster の対象型の両方の[制約](validation.md)を確認してください。どちらの制約でも入力が拒否されることがあります。

### 配列の末尾で値の欠落を示す番兵値 { #trailing-sentinels-in-positional-arrays }

フィールドの制約に違反するデフォルト値を使って、その位置に値がないことを示す場合は、受け取り側が短い配列を受け付けることを確認してください。[`as_array` を指定した構造体](rules-fields.md#a-struct-as-a-json-array)では、`emit_defaults` を指定しても、書き出し時にこのような番兵値と等しい末尾のフィールドを省略するようになりました。番兵値が `-1` なら、`[1,-1]` が `[1]` になることがあります。後ろに別の要素がある場合、書き出し側は番兵値を元のインデックスに残します。書き出し用スキーマの `minItems` は以前より小さくなることがあります。

フォーマット上その位置が必須の場合は、その制約を満たす値を使ってください。デフォルトコンストラクタのない書き出し専用の構造体で、`as_array` と `default_` を指定するとコンパイルできなくなった場合は、`default_from<f>` を使ってください。

### 配列を書き出すときの `should_omit` の呼び出し順序 { #order-of-should_omit-calls-in-positional-arrays }

配列の位置でフィールドを対応付ける場合、書き出し側は末尾の省略可能な部分を右から左にチェックします。省略可能なフィールド `a` と `b` の 2 つがある場合、2.2 では `a` に対して先に `should_omit` を呼び出していましたが、2.3 では `b` が先です。フィールドの caster が状態を共有したり、呼び出し順序を記録したりする場合は、省略するかどうかを各フィールドの値だけで判断するようにしてください。

### 省略した位置の検証 { #validation-of-omitted-positions }

`validate` と、`with_validation` を指定した `write` は、省略した末尾の番兵値に対する制約のチェックをスキップします。一方、次の 2 通りの省略は拒否します。

*   **必須の位置に値がない場合：** 要素を指定し、その caster が要素を省略しないことを確認してください。
*   **空の optional を読み戻すと空でないデフォルト値が入る場合：** そのデフォルト値を格納するか、宣言したデフォルト値を変更してください。

[書き出し前の値のチェック](rules-checks.md#checking-a-value-before-writing)を参照してください。

### 書き出し後に等しいと判定される数値 { #numbers-that-compare-equal-after-writing }

配列内に整数と浮動小数点数が混在すると、C++ では異なる値でも、書き出すと同じ JSON 数値を表すことがあります。このバージョンからは、`unique_items` がこうした重複を拒否することがあります。DOM 値や `as_array` を指定した構造体のフィールドも対象です。

| C++ の値 | 書き出した JSON |
| --- | --- |
| 整数 `1000000000000000100` | `1000000000000000100` |
| `double` `1000000000000000128.0` | `1000000000000000100.0` |

このような重複を含むデフォルト値を宣言しても、読み込み用と書き出し用のどちらのスキーマにも、そのデフォルト値が含まれないことがあります。オブジェクトの書き出し時には、`emit_defaults` を指定しても、そのフィールドが省略されることがあります。正確に表す必要がある大きな整数は整数のまま保持し、`yyjson::validate` でデフォルト値と構築した配列をテストしてください。[要素の制約](rules-constraints.md#constraints-of-elements)を参照してください。

## 読み込みで得られる値 { #values-returned-by-a-read }

### 派生した範囲型とアノテーション付きマップでの文字列の借用 { #borrowed-strings-in-derived-ranges-and-annotated-maps }

`extra_keys` や `pattern_properties` のマップのキーと値も含め、結果に保持する必要があるテキストにはすべて `std::string` を使ってください。代わりに文字列を借用するには、すべてのビューよりも寿命の長い [`yyjson::reader::value` からキャストしてください](api-functions.md#yyjsonreadt)。元の JSON テキストを保持しても、一時ドキュメントの寿命は延びません。

例えば、`struct Views : std::vector<std::string_view> {};` に対する `read<Views>` はコンパイルできなくなりました。2.2 では読み込み側がすでに解放した領域を指すビューを返すことがありました。所有権チェックでは、リフレクションで値を格納するアノテーション付きマップのキーと値も調べるようになりました。これは `readable`、`read<T>`、`read_into`、`merge_into` に影響します。

**`readable<T>` は所有権を保証しません。** `std::string_view` や `const char*` など、借用したキーや値を所有権チェックで検出できないことは今もあります。ライブラリは独自の範囲型が使う記憶領域のすべてを調べることはできません。範囲が要素を所有する場合は、挿入時に各文字列をコピーしてください。[所有権チェックの限界](api-concepts.md#limits-of-the-ownership-check)を参照してください。

### caster 内のビュー { #views-inside-a-caster }

caster が所有権を持つ結果を構築する際に複数のビューを調べる場合は、コピーする値を確認してください。

*   `extra_keys` や `pattern_properties` のマップからエスケープ付きの文字列をコピーする translator は、2.2 で `B,B` を受け取っていた場合に `A,B` を受け取ることがあります。
*   `json_view` のベクタを介して `[1,2]` を読み込む caster は、両方の要素を参照できるようになりました。ビューを格納するベクタやマップへの DOM キャストは、2.2 で `bad_cast` を送出していた場合でも成功することがあります。

[ビュー](rules-casters.md#reading-a-json-value-in-a-caster)は caster の呼び出し中に使い、結果に保持する必要があるデータはすべてコピーしてください。

### テキスト読み込み時のフィールドの値とエラー { #field-values-and-errors-when-reading-text }

型を指定したテキストの読み込みとドキュメントからのキャストで結果が一致するケースが増えました。`read_into` で読み込み先を再利用する場合は、読み込みが成功したかどうかだけでなく、読み込み後の**値**も確認してください。

| ケース | 2.3 での動作 |
| --- | --- |
| `default_from<f>` を指定した `std::optional` 型のフィールド | `null` をキーの省略と見なすたびに `f()` を呼び出します。デフォルト値が `77` の場合、`{"t":null,"t":5,"t":null}` の結果は `77` になります。2.2 では `5` を保持していました。 |
| optional に格納した集合を含む `indirect` フィールド | 最初に現れた値が `null` なら、`T()` の初期化子による値を保持することがあります。2.2 では、代わりに `read_into` が読み込み先の以前の値を保持することがありました。 |
| 比較関数が `"z"` と `"a"` を同値と見なすマップ | `{"a":1}` に対し、`read_into` は古いキー `"z"` を `"a"` に置き換えます。2.2 では `"z"` を保持することがありました。`merge_into` によるパッチは、引き続き既存のキーに対応する値を更新します。 |

[`std::optional` での `null` の扱い](validation.md#null-in-a-stdoptional)を参照してください。型に[独自の変換や制約](rules-constraints.md#values-that-a-caster-reads)がある場合は、次のケースも確認してください。

*   **caster のオーバーロード：** `as_array` を指定した構造体のフィールドをテキストから読み込むとき、2.2 で呼び出していた値を返すオーバーロードの代わりに、インプレース版の `from_json` を呼び出すことがあります。また、2.2 ではフィールドに直接値を格納していた場合でも、配列要素の caster が変換した値を使うことがあります。
*   **コピー：** ベクタのフィールドへの読み込みでは、変換済みの要素のコピーを省けることがあります。コピーコンストラクタが例外を送出する場合、2.2 では例外が伝播していた読み込みが成功することがあります。
*   **数値の制約：** 読み込み側は、caster で変換した値ではなく元の JSON 数値をチェックできます。書き出し専用の caster が `1` を `101` として書き出しても、入力 `1` は `minimum(50)` を満たさなくなりました。`from_json` が `1` を返す場合でも、入力が `3` なら `minimum(2)` という条件によって別のフィールドが必須になることがあります。
*   **エラーの順序：** 制約のある固定長の範囲や上限付きの範囲では、読み込み側が要素の caster を呼び出す前に、サイズが不正なため `bad_cast` を送出することがあります。2.2 では caster の例外が先に伝播することがありました。サイズエラーと変換エラーは別々にテストしてください。

### 派生した範囲型の要素に対する制約 { #constraints-inside-derived-ranges }

制約のある要素を読み込むときや、派生したマップにパッチをマージするときに `yyjson::bad_cast` が送出されるようになった場合は、入力を規則全体と比較してください。

*   一致する [`pattern_properties` の規則](validation.md#keys-that-a-pattern-matches)を**すべて**確認してください。複数のパターンが重なる場合、必須メンバがないために、そのうちの 1 つが要素を拒否することがあります。
*   `const_` にオブジェクトを指定した場合は、その値を **JSON オブジェクト全体**と比較してください。C++ の要素に変換するときに破棄される追加のメンバも比較の対象です。
*   `merge_into` については、[マージ後の値に対する条件](rules-conditions.md#conditions-between-fields)を確認してください。マージ後の要素が `one_of` の 2 つの分岐を満たすことがあります。パッチが同じ階層の別のフィールドだけを変更した場合にも、保持した要素の検証が失敗することがあります。

## バリアントの候補型の選択 { #variant-selection }

### テキスト読み込み時の候補型の選択 { #alternative-selection-when-reading-text }

[タグなしのバリアント](rules-variants.md#untagged-variants) では、入力を受け付けるかどうかだけでなく、選択された候補型のインデックスもテストしてください。テキストからの読み込みでは、隣接タグを持つフィールドが繰り返し現れた後や、optional の値が `null` だった後に、従来よりインデックスの小さい候補型を選択することがあります。インプレースの caster が 2.2 では拒否された候補型を読み込める場合もあります。2.2 では、隣接タグを使うバリアントフィールドや、ポインタ用の caster を介して `null` を読み込むバリアントフィールドをチェックする際に、クラッシュすることがありました。

[`one_of_variant`](rules-variants.md#exactly-one-alternative) には、候補型をちょうど 1 つに特定できるフィールドを指定してください。このバージョンからは、2 つの候補型が一致する場合や、どの候補型も一致しない場合に、読み込み時に `bad_cast` が送出されることがあります。名前付きフィールドにも一致するパターンによって、2 つ目の一致が見つかる場合があります。`reject_duplicates` を指定していても、フィールドの欠落によって一致数を数える際に候補型が除外されることがあります。

| 入力または型 | 選択が変わる可能性がある理由 |
| --- | --- |
| `{"s":null}` | 構造体は、optional に格納した集合を含む `indirect` フィールドのデフォルト値を保持することがあります。マップもこのオブジェクトを受け付ける場合、2.2 ではマップを選択することがありましたが、`one_of_variant` はこの曖昧さを理由に入力を拒否します。 |
| ペアの配列または文字列 | ペアの列を格納する制約付きのフィールドは、ペアの配列を受け付けることがあります。文字列を受け取るコンストラクタがある範囲型は、JSON 文字列を受け付けることがあります。このバージョンからは、どちらも後で一致した候補型より優先される場合があります。 |
| 範囲の固定容量を超える配列 | 2.2 では `push_back` を呼び出して `std::length_error` が伝播することがありましたが、読み込み側は次の候補型を試せるようになりました。 |
| `reject_duplicates` を指定したマップのフィールド | C++ の比較関数が長さしか調べない場合でも、`"a"` と `"b"` は JSON では異なる名前です。2.2 ではこの候補型をスキップすることがありましたが、読み込み側はマップを受け付けられるようになりました。 |

### 範囲とアノテーション付きマップでの候補型の選択 { #alternative-selection-in-ranges-and-annotated-maps }

`one_of_variant` は独自のポリシーで、一致する候補型を数えます。候補型を選んだ後、その型に呼び出し側のポリシーを適用するコンテナの種類が増えました。候補型にクラス型の範囲、`extra_keys` のマップ、または `pattern_properties` のマップがあり、その中にバリアントが含まれている場合は、**内側の**バリアントを確認してください。

例えば、`variant<set<int>, vector<int>>` を要素とするベクタから派生した型では、`[[1,1]]` に対して内側のインデックス 0 の集合が選ばれることがあります。2.2 ではインデックス 1 のベクタが選ばれていました。選択結果が読み込みポリシーに依存してはならない場合は、候補型ごとに異なる JSON 形式を使ってください。

### 候補型を選ぶときの caster の呼び出しと例外 { #caster-calls-and-exceptions-during-variant-selection }

バリアントの候補型を試す際に使う caster、述語、パターンマッチャ、フォーマットチェッカー、フィールドの初期化子には、副作用を伴う処理を含めないでください。読み込み後に、選択された候補型に対して処理を実行してください。

タグなしの候補型がアプリケーションのコードを呼び出す可能性がある場合、テキストの読み込み側は[ドキュメントを使って候補型を選択します](api-functions.md#direct-reads-and-the-fallback-to-a-document)。2.2 で例外を送出していた caster や述語をスキップしたり、2.2 のテキスト読み込みでは一度も発生しなかった例外を呼び出し側に伝播させたりすることがあります。

*   `one_of_variant` の候補型を試すとき、2.2 で選んでいた候補型に達する前に、別の候補型のフィールド初期化子が例外を送出することがあります。逆に、候補型が一致すると、2.2 では初期化子が例外を送出していた後続の候補型をスキップすることがあります。
*   フィールド数が多い 2 つの構造体が、同じメンバに対してそれぞれ異なる文字列定数を必須とする場合があります。それぞれがそのメンバを 1 回ずつ列挙していれば、一致した後でもう一方の構造体の構築を省略できるようになりました。これはドキュメントからのキャストと `validate` にも当てはまります。

## caster、アノテーション、読み込みのチェック { #casters-annotations-and-read-checks }

### `final` 指定の caster が読み込む型のポリシー { #read-policies-on-a-type-that-a-final-caster-reads }

`final` を指定した caster が `T` を読み込む場合は、`yyjson::annotations<T>` から `reject_unknown_keys`、`reject_missing_keys`、`reject_duplicates`、`reject_null_as_missing`、`strict` を削除してください。2.2 ではこれらのポリシーを受け付けていましたが、2.3 ではコンパイル時に拒否します。読み込み専用の caster や整数を読み込む caster も対象です。

代わりに、読み込み関数の呼び出し時に[ポリシー](rules-policies.md#read-policies)を渡してください。`from_json` が引数として受け取る構造体だけに適用するには、その引数の型にアノテーションを付けてください。

### `final` を指定した caster の制約とスキーマ { #constraints-and-schemas-for-final-casters }

`final` を指定した caster が JSON の種類、メンバ名、要素数を変更する場合は、**読み込みと書き出しのそれぞれ**で JSON に対する制約を確認し、両方のスキーマを再生成してください。

*   **読み込み：** `min_items` などの境界値は、caster に入力する JSON に対してチェックされるようになりました。2.2 では代わりに変換後の C++ の範囲に含まれる要素を数えることがありました。
*   **検証付きの書き出し：** `to_json` が生成する JSON に対してチェックを行い、書き出さないフィールドはスキップします。
*   **コンパイル：** caster が読み込みも書き出しもしない種類の JSON に対するキーワードを指定すると、コンパイルエラーになるようになりました。

例えば、`int` と相互変換する構造体では、オブジェクトのスキーマから整数のスキーマに変わることがあります。2.2 では、その構造体や、その型のフィールドに対する `min_properties(1)` を受け付けていました。2.3 ではどちらも拒否します。キーワードを削除するか、caster が読み込むか書き出す JSON の種類に合った制約に置き換えてください。`yyjson::annotations<T>` では、数値や文字列の制約は `yyjson::all_of(yyjson::minimum(0))` のようなコンビネータの中に指定してください。

[caster が読み込む値](rules-constraints.md#values-that-a-caster-reads)と [JSON Schema での caster](schema-customization.md#casters) を参照してください。

### 閉じたオブジェクトと `final` を指定した caster { #closed-objects-and-final-casters }

`final` を指定した caster が `from_json` と `to_json` の両方を定義する場合は、`additional_properties(false)` と併せて `property` で許可する JSON の名前を宣言してください。ライブラリはリフレクションで得たフィールドから名前を推論しなくなりました。`property` の宣言が 1 つもない場合は、空のオブジェクトだけがチェックに通ります。読み込みや検証付きの書き出しで、2.2 では受け付けていた名前に対して `bad_cast` が送出されることがあります。

読み込み専用の caster では、`property` の宣言がなくても、`additional_properties(false)` は引き続きリフレクションで得たフィールド名を受け付けます。

### caster が読み込む閉じた構造体の内部タグ { #internal-tags-in-closed-structs-that-a-caster-reads }

caster で[内部タグ付きのオブジェクト](rules-tags.md#internal-tag)を構造体にキャストする場合、構造体に `additional_properties(false)` を指定していても、`read<T>` と `merge_into` はタグを受け付けられるようになりました。2.2 では、ドキュメントからのキャストに成功しても、タグの位置で `bad_cast` が送出されることがありました。caster 内でペイロードのフィールドを確認してください。オブジェクト全体を読み込むマップは、引き続きタグをメンバとして受け取ります。

### `final` を指定した caster で `from_json` が使えない場合 { #an-unusable-from_json-in-a-final-caster }

`final` を指定した caster に `static T from_json(int, int)` のような使用できないシグネチャが 1 つだけある場合、`readable<T>` が偽になることがあります。2.2 でリフレクションによりフィールドを読み込んでいたコードが、コンパイルできなくなることがあります。[対応する `from_json` のオーバーロード](rules-casters.md#user-defined-casters)を宣言するか、使用できない関数を削除してリフレクションでその型を読み込めるようにしてください。

### マップの値の caster が使えない場合の `readable` { #readable-for-a-mapped-value-with-an-unusable-caster }

`extra_keys` または `pattern_properties` のマップを持つ構造体について、[`readable`](api-concepts.md#yyjsonreadablet-yyjsonwritablet) でオーバーロードを選んでいる場合は、マップの値の caster を確認してください。その `from_json` は、値を構築するか、既存の値にデータを格納できる必要があります。どちらもできない場合、2.2 では読み込みのコードがコンパイルできなくても `readable` が真になっていたケースで、偽になることがあります。

### 範囲の要素に対する読み込み専用の caster { #read-only-casters-for-range-elements }

範囲を要素とする制約付きのコンテナを読み込む場合は、各要素の `from_json` が返す値を確認してください。読み込み専用の caster に `final` を指定していなくても、2.2 でコンテナに直接値を格納していた場合に、テキストの読み込み時にその caster を呼び出すことがあります。例えば、2.2 では両方の要素を保持していた `[0,1]` を、caster が空の範囲に変換することがあります。

## 再帰型と書き出しのチェック { #recursive-types-and-write-checks }

### 再帰コンテナの書き出し可否の判定と実際の出力 { #writes-and-queries-for-recursive-containers }

`if constexpr (yyjson::writable<T>)` で処理を切り替える場合は、選択される分岐をそれぞれコンパイルして出力を確認してください。この[コンセプト](api-concepts.md#yyjsonreadablet-yyjsonwritablet)は `write` の本体をコンパイルしません。再帰コンテナとそれを保持する構造体では、判定結果が真から偽にも、偽から真にも変わる可能性があります。

| ケース | 2.3 で起こり得る変化 |
| --- | --- |
| 書き出せないキーを持つ再帰マップ | `true` → `false` |
| 整数キーを持つマップのエントリ用の caster | `false` → `true` |
| 書き出せない再帰フィールドと、使用可能な `to_json` が 1 つある `final` 指定の caster を持つ構造体 | 構造体を書き出せるようになる場合があります。 |

### `writable` が真でも書き出しがコンパイルできない場合 { #a-writable-check-that-selects-a-write-that-cannot-compile }

GCC では、`yyjson::write(t)` がコンパイルできなくても `writable<T>` が偽から真に変わることがあります。Clang では、制約が自分自身に依存するため、2.2 では判定そのものが拒否されていました。2.2 でも、書き出せない再帰構造体を返す caster が判定に通り、書き出しに失敗することがありました。

caster の**戻り値の型**を調べて、再帰的な派生範囲型の中に書き出せないフィールドがないか確認してください。これは、`to_json` がオーバーロードされている場合やテンプレートの場合、または戻り値の別のフィールドに caster がある場合に起こり得ます。書き出し側が要素を変換できる型を返してください。

### `final` 指定時の `to_json` のオーバーロードとテンプレート { #overloaded-or-templated-writers-in-a-final-caster }

2.2 では、書き出せない再帰フィールドがあっても、オーバーロードまたはテンプレート化した `to_json` を介して構造体を書き出せることがありました。例えば、フィールドの型が生ポインタと、自身の子要素を格納する派生ベクタを含む場合です。

caster に `final` を指定すると、DOM コンストラクタが引き続きその caster を呼び出せても、`writable<T>` が偽になり、`yyjson::write(t)` がコンパイルできなくなることがあります。[`to_json(const T&)` を 1 つだけ宣言する](rules-casters.md#user-defined-casters)か、caster から `final` を削除してください。

### 書き出せない再帰フィールドと文字列変換がある場合 { #a-string-conversion-beside-an-unwritable-recursive-field }

`Sack` が派生ベクタを保持し、そのベクタの再帰的な要素に書き出せないフィールドがあるとします。GCC で 2.2 を使うと、`std::string_view` への変換により、`Sack` を `"ok"` として、それを含む構造体を `{"sack":"ok"}` として書き出せることがありました。Clang で 2.2 を使うと、制約が自分自身に依存するため、どちらの書き出しも拒否されていました。2.3 ではどちらの構造体も `writable` のチェックに通りません。

どちらの構造体でも従来の文字列を出力するには、その変換を呼び出す [caster を定義してください](rules-casters.md#user-defined-casters)。

```cpp
template <>
struct yyjson::caster<Sack>
{
    static std::string_view to_json(const Sack& sack) { return static_cast<std::string_view>(sack); }
};
```

### caster が配列を返す再帰マップ { #a-recursive-map-whose-caster-returns-an-array }

マップの値がコンテナを介してそのマップ自身を参照している場合は、コンテナに書き出せない要素やバリアントの候補型が含まれていないか確認してください。例えば、`Berries` の値となる構造体が `std::vector<std::variant<int*, Berries>>` を保持しているとします。GCC で 2.2 を使うと、マップの caster を呼び出して `[7]` を書き出していました。Clang で 2.2 を使うと、制約が自分自身に依存するため、書き出しが拒否されていました。2.3 では、caster が `std::vector<int>` を返すと `writable<Berries>` は偽になります。

同じ配列を書き出すには、[インプレースの caster](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container) を使ってください。

```cpp
template <>
struct yyjson::caster<Berries>
{
    static void to_json(yyjson::writer::value_ref v, const Berries&) { v = std::vector<int>{7}; }
};
```

### caster の戻り値に含まれる再帰的な範囲 { #writes-through-a-caster-result-that-contains-a-recursive-range }

GCC で 2.2 を使うと、caster の戻り値を書き出せない場合でも、範囲を要素ごとに書き出せることがありました。その戻り値に[再帰的な派生範囲型](rules-recursive.md#a-type-that-holds-itself-through-a-derived-container)が含まれ、その型に生ポインタなどの書き出せないフィールドがあると、書き出しのコードがコンパイルできなくなることがあります。そのような要素を持つマップでは、マップの caster へのフォールバックもできなくなることがあります。caster の戻り値に含まれる入れ子の値に、文字列変換が適用されなくなることもあります。

書き出し側が要素を変換できる表現を返してください。外側のコンテナに対して実際に `write` を呼び出してテストしてください。

### caster 自身が定義する変換に依存する制約 { #caster-constraints-that-depend-on-the-same-conversion }

2.2 で真を返していた `writable<T>` の判定を GCC が拒否する場合は、再帰的な派生コンテナ内の `to_json` の制約を調べてください。2.2 では内側の caster をチェックせずに外側の判定結果を返すことがありました。2.3 ではコンパイラが、caster 自身の引数に `writable` を要求する制約に到達することがあります。

caster の引数には `const T&` などの具体的な型を指定してください。caster 自身が定義する変換を制約として要求しないでください。

**次へ：** [2.3 から 2.4 への移行](upgrade-24.md)
