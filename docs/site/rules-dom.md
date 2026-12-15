# JSON values as fields

A field of type `yyjson::value`, `yyjson::object` or `yyjson::array` keeps a part of the JSON as a value of the DOM API, for a member whose shape the program does not know in advance or passes on as it is:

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

*   Each field owns a document of its own, into which the JSON value is copied. The field stays valid after the string or the document that it was read from is gone, and can be modified as any mutable value.
*   `yyjson::object` and `yyjson::array` accept only a JSON object and a JSON array, and throw `yyjson::bad_cast` for any other value. A `std::variant` can therefore choose them by the kind of the value.
*   Writing writes the value as it is.
*   These types convert in every place and with every function that reads or writes a type: as an element of a range or a value of a map, in a `std::optional`, with `cast`, `read<T>`, `read_into` and `merge_into`, and with `cast<yyjson::value>()` of a [`json_view`](rules-casters.md#reading-a-json-value-in-a-caster).
*   `merge_into` replaces such a field as a whole. It does not merge the JSON into the value that the field has.
*   `yyjson::read<T>` reads such a value into a temporary document of that value alone and copies it, and reads the rest of the string directly.

A [translator](rules-casters.md#translator) can take one of these types as its parameter and return one from `to_json`, to convert a type that holds a JSON value.
