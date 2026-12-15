# フィールドに JSON 値を保持する { #json-values-as-fields }

メンバの構造が事前に分からない場合や、メンバをそのまま引き渡す場合は、`yyjson::value`、`yyjson::object`、`yyjson::array` 型のフィールドに JSON の一部を DOM API の値として保持できます。

```cpp
using namespace yyjson;

struct Request
{
    std::string method;
    yyjson::value params;
    int id;
};

auto request = read<Request>(R"({"method":"add","params":[1,2],"id":3})");
auto numbers = request.params.cast<std::vector<int>>();
// -> {1, 2}
(*request.params.as_array()).emplace_back(3);
auto json = write(request);
// -> {"method":"add","params":[1,2,3],"id":3}
```

*   各フィールドはそれぞれ専用のドキュメントを所有し、そこに JSON 値がコピーされます。読み込み元の文字列やドキュメントが破棄された後もフィールドは有効で、ほかの変更可能な値と同様に変更できます。
*   `yyjson::object` は JSON オブジェクトだけを、`yyjson::array` は JSON 配列だけを受け付け、それ以外の値では `yyjson::bad_cast` 例外が発生します。このため、`std::variant` は値の種類に応じてこれらの型を選べます。
*   フィールドが保持する JSON 値をそのまま書き出します。
*   これらの型は、C++ の値を読み書きできるどの位置でも、どの関数でも使えます。範囲の要素やマップの値、`std::optional` の中だけでなく、`cast`、`read<T>`、`read_into`、`merge_into`、[`json_view`](rules-casters.md#reading-a-json-value-in-a-caster) の `cast<yyjson::value>()` でも使えます。
*   `merge_into` はこうしたフィールドを丸ごと置き換えます。フィールドが保持する値に JSON をマージすることはありません。
*   `yyjson::read<T>` は、フィールドに対応する JSON 値だけを一時ドキュメントに読み込んでコピーし、入力文字列の残りは直接読み込みます。

JSON 値を保持する型を変換するには、[translator](rules-casters.md#translator) の引数と `to_json` の戻り値にこれらの型を使えます。
