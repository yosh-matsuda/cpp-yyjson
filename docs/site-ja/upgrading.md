# 2.7 から 2.8 への移行 { #upgrading-from-27-to-28 }

ヘッダを手動でコピーしている場合や、`<field_reflection.hpp>` をインクルードしている場合は、[ヘッダのパスを変更してください](#field-reflection-header)。制約を使っている場合は、[検証のテストを再実行してください](#validation)。2.7 で受け入れていた不正な値の一部を、2.8 では拒否します。[エミッタのコールバック](#emitters)を書いている場合は、外側のエミッタへの追加と、例外の捕捉がないか確認してください。[caster](#casters) を書いている場合は、メンバの名前と、`yyjson::copy_string` を受け取る `to_json` を確認してください。

## 複数のリリースをまたぐ移行 { #upgrading-across-releases }

現在のバージョンに対応する行から、表の順に 2.8 までの変更を確認します。ドキュメントサイトでは、各ページ下部の「**次**」で同じ順に進めます。2.4.0 を飛ばして移行する場合も、2.4.1 の移行ガイドで、範囲の扱いに関する一時的な変更を確認してください。

| 現在のバージョン | 最初に読むページ | 確認事項 |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | 例外処理、バリアントのタグ、パッチ内の `null` |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | 保存済みの JSON、借用した文字列、バリアントの候補型の選択、独自の caster |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | 診断のテスト、DOM 操作、配列シンク |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | `push_back` の副作用 |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | 数値の診断と生成された文字列の選択肢 |
| 2.5.0 | [2.5 → 2.6](upgrade-26.md) | 共有定義、共用体のデフォルト値、`allOf` |
| 2.6.0 | [2.6 → 2.7](upgrade-27.md) | 生成済みのヘッダと同梱の C API の名前 |
| 2.7.0 | [2.7 → 2.8](#field-reflection-header) | ヘッダの配置、検証結果、エミッタ、caster |
| 2.8.0 | [2.8.0 → 2.8.1](#upgrading-from-280-to-281) | `read_into` の間に呼ばれるセッター |

## 同梱の `field_reflection.hpp` { #field-reflection-header }

同梱のヘッダは `field_reflection.hpp` から `cpp_yyjson/field_reflection.hpp` に移動しました。`cpp_yyjson::cpp_yyjson` をリンクし、`cpp_yyjson.hpp` をインクルードするだけなら、コードの変更は不要です。

*   **ヘッダを手動でコピーしている場合：** `cpp_yyjson` ディレクトリを `cpp_yyjson.hpp` と同じ場所にコピーし、以前の `field_reflection.hpp` を削除してください。
*   **同じ場所に上書きインストールする場合：** 2.7 がインストールした `field_reflection.hpp` を削除してください。削除すると、独立した field-reflection パッケージのヘッダをその場所にインストールできます。
*   **コードから `<field_reflection.hpp>` をインクルードしている場合：** [field-reflection](https://github.com/yosh-matsuda/field-reflection) 1.2.0 以降をインストールし、cpp-yyjson の構成時に `-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF` を指定してください。同梱のパスは直接インクルードしないでください。

サブプロジェクト、インストール済みパッケージ、CMake を使わないビルドについては、[外部の field-reflection](api-build.md#external-field-reflection)を参照してください。

## 検証と `merge_into` { #validation }

次の修正により、`yyjson::bad_cast` を送出するかどうかや、例外の `path()` と `keyword()` が変わることがあります。2.7 の結果に依存するテストや保存済みのデータがあれば、更新してください。

| 対象のコード | 2.7 | 2.8 |
| --- | --- | --- |
| 列挙型のキーを持つマップに `merge_into` を使い、パッチが `"admin"` の代わりに `"1"` を使うなど、キーを別の表記で指定する | マージ後の値が制約に違反しても検出できないことや、有効なパッチを拒否することがありました。 | マージ後の要素を制約で検査します。 |
| `merge_into` で、マップの値を `yyjson::satisfies` と、`yyjson::min_properties` など JSON に対する制約の両方で検査する | パッチが追加したキーが、マップの順序で既存のキーより前に来ると、別々の要素を組み合わせて検査することがありました。`std::set` や、同じキーを繰り返すパッチでも、同じ問題が起きることがありました。 | 各要素を、その要素の JSON と組み合わせて検査します。 |
| `validate`、`with_validation`、`merge_into` で、`yyjson::property` の内側にあるマップや配列の要素をこの組み合わせで検査し、述語が `yyjson::skip` のフィールドを参照する | 述語に、フィールドの値ではなくデフォルト値が渡されることがありました。 | 述語にフィールドの値が渡されます。 |
| `std::views::transform` など、キーと値のペアを値で返す範囲を `validate` で検査する | 破棄済みの文字列を参照し、異なるキーを重複として拒否することがありました。 | 重複したキーだけを拒否します。 |
| 独自のキー型が null の `const char*` に変換される値を `validate` で検査する | プログラムが異常終了しました。 | `validate` はそのキーを検査しません。直接書き出しは 2.7 と同様に `yyjson::write_error` を送出します。 |

例えば、次のパッチを適用すると、`admin` の要素が `low <= high` という条件に違反します。2.7 の `merge_into` はこのパッチを受け入れましたが、2.8 では `/roles/1` の位置で `yyjson::bad_cast` を送出します。

```cpp
enum class Role { admin = 1, guest = 2 };

template <>
inline constexpr auto yyjson::annotations<Role> =
    yyjson::annotate(yyjson::enum_format::name_or_integer);

struct Quota
{
    int low = 0;
    int high = 0;
};
inline constexpr auto ordered = [](const Quota& q) { return q.low <= q.high; };

struct Limits
{
    std::map<Role, Quota> roles;
};

template <>
inline constexpr auto yyjson::annotations<Limits> = yyjson::annotate(
    yyjson::field("roles", yyjson::additional_properties(yyjson::satisfies<ordered>)));

Limits limits{{{Role::admin, {1, 5}}}};
yyjson::merge_into(R"({"roles":{"1":{"high":0}}})", limits);
```

MSVC では、同梱の field-reflection 1.2.0 により、2.7 で取得できないことがあった負の列挙子の名前も取得できます。このような値も、名前で読み書きできるようになりました。

## エミッタ { #emitters }

2.7 で受け入れることがあった次の 2 つの誤りに対し、2.8 では直接書き出しと DOM の構築の両方で `std::logic_error` を送出します。

**入れ子の値を書き出している間に、コールバックが外側のエミッタに追加する場合：** 2.7 の `yyjson::value(t)` は、外側のオブジェクトにメンバを追加していました。入れ子の値の caster が追加すると、`write(t)` ではメンバが入れ子のオブジェクトに入ることがありました。このような追加は、入れ子の値の外に移してください。

**コールバックが追加処理の例外を捕捉し、そのまま戻るか代わりの値を追加する場合：** 2.7 の `yyjson::value(t)` はこの処理を受け入れ、`write(t)` は `{"t":,"t":"fallback"}` のような不正な JSON を返すことがありました。例外を再送出するか、追加する前に値を変換してください。

外部の yyjson 0.12.0 より前のバージョンを使う場合、2.7 の `write(t)` の動作は `yyjson::value(t)` と同じでした。詳細は[エミッタによるメンバの書き出し](rules-casters.md#writing-members-with-an-emitter)を参照してください。

## caster { #casters }

ほとんどの caster は変更不要です。次に該当するものがないか確認してください。

| 対象の caster | 2.7 | 2.8 |
| --- | --- | --- |
| `to_json` が値を値渡しで返し、その値の caster が `std::string_view` などのビューを返す | 解放済みのメモリを読み取ることがありました。 | 書き出し処理が読み終えるまで、値が保持されます。 |
| 値を返す `to_json` が `yyjson::copy_string` またはパラメータパックも受け取り、`yyjson::value` に一時オブジェクトを渡す | 呼び出し時に指定した場合だけ、`to_json` に `yyjson::copy_string` が渡されました。 | 常に渡されます。一時オブジェクトの文字列はドキュメントにコピーする必要があるためです。[JSON 値に書き込む](rules-casters.md#writing-into-a-json-value-in-a-caster) `to_json` には、これまでどおり呼び出し時に指定した場合だけ渡されます。 |
| caster に `static constexpr bool skip = true` というメンバがある | 意味を持ちませんでした。 | 構造体が、この型の[フィールドをすべて除外](rules-casters.md#skipping-every-field-of-a-type)します。 |
| caster に `presence_type` というメンバ型がある | 意味を持ちませんでした。 | この型のフィールドを [JSON で省略できるか](rules-casters.md#presence-type)が決まります。 |

caster で `std::optional` を包んでいる場合は、`presence_type` を宣言すると、キーのない JSON も `yyjson::strict` で読み込めます。大きなメンバのコピーを避けるには、`to_json` から [`std::cref`](rules-casters.md#what-to_json-returns) を返してください。`const T&` を返す `to_json` は、これまでどおりオブジェクトをコピーします。

## 2.8.0 から 2.8.1 への移行 { #upgrading-from-280-to-281 }

ほとんどのプログラムは変更不要です。セッターを持つプロパティのように、[インプレース形式の `from_json`](rules-casters.md#reading-into-an-existing-field) が同じ構造体の別のメンバに値を保存する場合は、次の点を確認してください。

*   **`read_into` の結果：** 保存した値が、`read<T>` と同じく残るようになりました。2.8.0 以前では、直接読み込みで caster を呼び出した後に、保存先のメンバが初期値に戻ることがありました。
*   **セッターの呼び出し：** インプレース形式の `from_json` で読み込むフィールドが構造体にある場合、`read_into` は最初に `T()` の各フィールドを代入します。プロパティへの代入でセッターが呼ばれる場合は、JSON の値で呼ばれる前に、初期値でも呼ばれます。2.8.0 では、一部のフィールドだけがこの動作でした。
