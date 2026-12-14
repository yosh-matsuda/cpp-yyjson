[Documentation](README.md) › Guide

# Guide

This guide shows how to do common tasks with cpp-yyjson, one task per section, with the shortest code that does it. It uses both APIs of the library: the *data binding API* (`yyjson::read<T>` and `yyjson::write`) converts JSON to and from C++ types, and the *DOM API* (`yyjson::read(json)`) reads JSON of any shape into a document. If you have not used the library yet, start with the [Quick start](quick-start.md).

Each example assumes `#include "cpp_yyjson.hpp"` and the standard headers that it uses. The rules behind the examples are in [Converting C++ types](conversions.md), [Validation and errors](validation.md) and the [API reference](reference.md). Questions about behavior that are not tasks, such as whether a document can be shared between threads, are answered in the [FAQ](faq.md).

## Contents

*   [Combine object schemas into one struct with `allOf`](json-schema.md#object-products-in-json-schema)
*   [Select alternatives by the keys in an object](json-schema.md#alternatives-of-required-keys)
*   [Count matching constraints on a string](json-schema.md#alternatives-on-one-string)
*   [Files, output and errors](#files-output-and-errors)
    *   [Read a JSON file](#read-a-json-file)
    *   [Write JSON to a file](#write-json-to-a-file)
    *   [Print a JSON value](#print-a-json-value)
    *   [Handle errors](#handle-errors)
*   [Keys and fields](#keys-and-fields)
    *   [Use a JSON key other than the member name](#use-a-json-key-other-than-the-member-name)
    *   [Leave a member out of the JSON](#leave-a-member-out-of-the-json)
    *   [Give a field a default value](#give-a-field-a-default-value)
    *   [Write a field only when it has a value](#write-a-field-only-when-it-has-a-value)
    *   [Keep null as a value](#keep-null-as-a-value)
    *   [Map every key to another naming convention](#map-every-key-to-another-naming-convention)
    *   [Keep the keys that the struct does not have](#keep-the-keys-that-the-struct-does-not-have)
    *   [Reject unknown, missing or repeated keys](#reject-unknown-missing-or-repeated-keys)
    *   [Restrict the values of a field](#restrict-the-values-of-a-field)
*   [Types](#types)
    *   [Read and write an enumeration](#read-and-write-an-enumeration)
    *   [Read an object whose keys are not known in advance](#read-an-object-whose-keys-are-not-known-in-advance)
    *   [Choose a variant alternative by a `"type"` member](#choose-a-variant-alternative-by-a-type-member)
    *   [Read a struct from an array or a string](#read-a-struct-from-an-array-or-a-string)
    *   [Convert a class with private members](#convert-a-class-with-private-members)
    *   [Convert dates and times](#convert-dates-and-times)
    *   [Keep a member of unknown shape](#keep-a-member-of-unknown-shape)
*   [Diagnosing errors](#diagnosing-errors)
    *   [Find the value that failed](#find-the-value-that-failed)
    *   [Check at compile time that a type converts](#check-at-compile-time-that-a-type-converts)
*   [JSON of any shape](#json-of-any-shape)
    *   [Look up values in JSON of unknown shape](#look-up-values-in-json-of-unknown-shape)
    *   [Read only a few members of a large document](#read-only-a-few-members-of-a-large-document)
    *   [Walk every value of a document](#walk-every-value-of-a-document)
    *   [Modify a document](#modify-a-document)
    *   [Build JSON without a C++ type](#build-json-without-a-c-type)
    *   [Compare two JSON values](#compare-two-json-values)
*   [Input formats](#input-formats)
    *   [Read JSON with comments, trailing commas or JSON5](#read-json-with-comments-trailing-commas-or-json5)
    *   [Read numbers that do not fit in 64 bits](#read-numbers-that-do-not-fit-in-64-bits)
    *   [Read and write NaN and infinity](#read-and-write-nan-and-infinity)
    *   [Read JSON Lines](#read-json-lines)
*   [Repeated work](#repeated-work)
    *   [Read many documents of the same shape](#read-many-documents-of-the-same-shape)
    *   [Apply a partial update](#apply-a-partial-update)
    *   [Reuse the output string when writing many objects](#reuse-the-output-string-when-writing-many-objects)
*   [What cpp-yyjson does not do](#what-cpp-yyjson-does-not-do)

## Files, output and errors

### Read a JSON file

The library reads strings, not files. Read the file into a `std::string` and pass it on:

```cpp
struct Config
{
    std::string name;
    int retries = 3;
};

Config load_config(const std::filesystem::path& path)
{
    auto file = std::ifstream(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open " + path.string());
    const auto text = std::string(std::istreambuf_iterator<char>(file), {});
    return yyjson::read<Config>(text);
}
```

### Write JSON to a file

`write` returns a `yyjson::json_string`, a `std::string_view` that owns its buffer. Any output stream takes it:

```cpp
struct Config
{
    std::string name;
    int retries = 3;
};

void save_config(const std::filesystem::path& path, const Config& config)
{
    auto file = std::ofstream(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open " + path.string());
    file << yyjson::write(config, yyjson::WriteFlag::Pretty | yyjson::WriteFlag::NewlineAtEnd);
    file.close();
    if (!file) throw std::runtime_error("cannot write " + path.string());
}
```

### Print a JSON value

The values of the DOM API have no `operator<<`. Write them with `write()`, or format them, since they are formattable with `std::format`:

```cpp
auto doc = yyjson::read(R"({"a":[1,2]})");
std::cout << doc.write() << '\n';
// -> {"a":[1,2]}
std::cout << std::format("{}", doc) << '\n';
// -> {"a":[1,2]}
```

### Handle errors

Text that is not JSON throws `yyjson::read_error`, and JSON that does not fit the type throws `yyjson::bad_cast`. Both derive from `std::runtime_error`, and `bad_cast` tells where the value is:

```cpp
struct User
{
    std::string name;
    int age = 0;
};

try
{
    auto user = yyjson::read<User>(R"({"name":"Ann","age":"thirty"})");
}
catch (const yyjson::read_error& e)
{
    std::cerr << "not JSON: " << e.what() << '\n';
}
catch (const yyjson::bad_cast& e)
{
    std::cerr << e.what() << '\n';
    // -> expected an integer, got a string at /age (line 1, column 21, pos 20); reading int
}
```

The library reports every failure with an exception; [Errors](validation.md#errors) lists them. To return the error instead, wrap the call in a function that catches it, for example one that returns `std::expected`.

## Keys and fields

### Use a JSON key other than the member name

Give the field another key with `yyjson::rename` in `yyjson::annotations<T>`, or, with C++26 reflection, on the member as `[[=yyjson::rename("@id")]]`:

```cpp
struct Item
{
    std::string id;
    std::string display_name;
};

template <>
inline constexpr auto yyjson::annotations<Item> =
    yyjson::annotate(yyjson::field("id", yyjson::rename("@id")),
                     yyjson::field("display_name", yyjson::rename("displayName")));

auto item = yyjson::read<Item>(R"({"@id":"x1","displayName":"First"})");
// -> Item{"x1", "First"}
```

Details: [JSON keys](conversions.md#json-keys).

### Leave a member out of the JSON

`yyjson::skip` leaves a member out of reading and writing, so its type need not convert:

```cpp
struct Job
{
    std::string name;
    std::function<void()> on_done;
};

template <>
inline constexpr auto yyjson::annotations<Job> = yyjson::annotate(yyjson::field("on_done", yyjson::skip));

auto json = yyjson::write(Job{"build", [] {}});
// -> {"name":"build"}
```

Details: [Skipped fields](conversions.md#skipped-fields).

### Give a field a default value

Without a [read policy](#reject-unknown-missing-or-repeated-keys), a field whose key is missing keeps the value it has in a default-constructed `T`. A default member initializer thus gives the value of a missing key:

```cpp
struct Options
{
    int retries = 3;
    bool verbose = false;
};

auto options = yyjson::read<Options>(R"({"verbose":true})");
// -> Options{3, true}
```

A member initializer is not a declared default. `yyjson::strict` and `yyjson::reject_missing_keys` reject a missing key of such a field, and the [JSON Schema](json-schema.md#required-keys-and-defaults) of the struct requires the key. Declare the default in `yyjson::annotations<T>`:

*   `yyjson::default_` on a field declares its value in `T()` as its default. On the struct, it declares the default of each field that has no setting of its own and is not a `std::optional`.
*   `yyjson::default_from<f>` on a field declares `f()` as its default.
*   `yyjson::required` on a field makes every read reject an object without its key, also without a read policy.

```cpp
struct Settings
{
    int retries = 3;
    bool verbose = false;
};

template <>
inline constexpr auto yyjson::annotations<Settings> = yyjson::annotate(yyjson::default_);

auto settings = yyjson::read<Settings>(R"({"verbose":true})", yyjson::strict);
// -> Settings{3, true}
auto json = yyjson::write(settings);
// -> {"verbose":true}
```

`write` leaves out a field that is equal to its declared default, and `yyjson::emit_defaults` writes it. The schema does not require the key of a field with a declared default. Details: [Default values and required keys](conversions.md#default-values-and-required-keys).

A `null` does not give the default. For `null` in a field that is not optional, such as `retries`, `yyjson::read<T>` throws `yyjson::bad_cast`.

### Write a field only when it has a value

A `std::optional` field without a value is left out of the object. When `yyjson::read<T>` finds no key, the field gets `f()` of its `yyjson::default_from<f>`. Without that setting, it gets its value in `T()`, which is `std::nullopt` unless a default member initializer gives another value. A `null` does the same, unless the type in the optional reads `null` itself. `yyjson::strict` rejects such a `null`. [Keep null as a value](#keep-null-as-a-value) gives the details. Only a field is left out. An empty `std::optional` in an array, in a map or at the root is written as `null`:

```cpp
struct Profile
{
    std::string name;
    std::optional<std::string> email;
};

auto json = yyjson::write(Profile{"Ann", std::nullopt});
// -> {"name":"Ann"}
```

To leave out a value of your own type, give its caster a [`should_omit`](conversions.md#omitting-a-field-with-no-value) function.

### Keep null as a value

By default, an empty optional or smart pointer field does not distinguish `null` from a missing member. The same holds for an untagged variant whose default alternative is `std::monostate`. If an [adjacent tag](conversions.md#adjacent-tag) names `std::monostate`, reading `null` requires its tag. To distinguish `null` from a missing member, put a type that reads `null` in a `std::optional`, such as `std::optional<yyjson::nullable<T>>`. A missing key then gives `std::nullopt`, and `null` gives an optional that holds an empty `yyjson::nullable<T>`:

```cpp
struct Patch
{
    std::optional<yyjson::nullable<std::string>> nickname;
};

auto missing = yyjson::read<Patch>("{}");
// -> nickname is std::nullopt
auto cleared = yyjson::read<Patch>(R"({"nickname":null})");
// -> nickname holds an empty yyjson::nullable<std::string>
auto json = yyjson::write(cleared);
// -> {"nickname":null}
```

`std::optional<std::variant<std::monostate, T>>` and `std::optional<std::shared_ptr<T>>` work in the same way. `write` leaves out the field when it is `std::nullopt`. [`yyjson::merge_into`](#apply-a-partial-update) reads `null` as a reset, and gives the field its default: `f()` of its `yyjson::default_from<f>`, or else its value in `T()`. Details: [`null` in a `std::optional`](validation.md#null-in-a-stdoptional).

### Map every key to another naming convention

There is no setting that renames all the keys of a struct, such as from `snake_case` to `camelCase`. Rename each field that differs, in `yyjson::annotations<T>` or with C++26 annotations on the members, as in [Use a JSON key other than the member name](#use-a-json-key-other-than-the-member-name).

### Keep the keys that the struct does not have

By default, a struct ignores the keys that it has no field for. A field of [`yyjson::extra_keys`](validation.md#keys-that-no-field-names) receives them, and a write writes them again:

```cpp
struct Profile
{
    std::string name;
    std::map<std::string, yyjson::value> rest;
};

template <>
inline constexpr auto yyjson::annotations<Profile> = yyjson::annotate(yyjson::field("rest", yyjson::extra_keys));

auto profile = yyjson::read<Profile>(R"({"name":"Ann","theme":"dark"})");
for (const auto& [key, value] : profile.rest) std::cout << key << " = " << value.write() << '\n';
// -> theme = "dark"
auto json = yyjson::write(profile);
// -> {"name":"Ann","theme":"dark"}
```

A field of [`yyjson::pattern_properties("regex")`](validation.md#keys-that-a-pattern-matches) receives only the keys that its pattern matches. The program gives the regular expression engine as a [`yyjson::pattern_matcher<>`](validation.md#pattern-matcher).

A document also keeps the keys. Read a document, cast it, and look at the keys of the document:

```cpp
struct User
{
    std::string name;
};

auto doc = yyjson::read(R"({"name":"Ann","theme":"dark"})");
auto user = doc.cast<User>();
for (const auto obj = *doc.as_object(); const auto& [key, value] : obj)
{
    if (key != "name") std::cout << key << " = " << value.write() << '\n';
}
// -> theme = "dark"
```

### Reject unknown, missing or repeated keys

By default, a read ignores an unknown key, accepts a missing key, and accepts a key twice. Give a [read policy](validation.md#read-policies) to reject such JSON:

```cpp
struct Config
{
    std::string host;
    int port;
};

auto c = yyjson::read<Config>(R"({"host":"a","port":80})", yyjson::strict, yyjson::reject_unknown_keys);
yyjson::read<Config>(R"({"host":"a"})", yyjson::strict);
// throws yyjson::bad_cast: the required key "port" is missing (line 1, column 1, pos 0); reading the key "port" of Config
```

`yyjson::strict` rejects missing keys of fields without a [declared default](#give-a-field-a-default-value), `null` in a `std::optional` field whose value type does not read `null`, and repeated keys. It accepts unknown keys, so that a reader of an older version accepts the keys that a newer writer adds. To make every read of a struct use a policy, declare it in `yyjson::annotations<T>`:

```cpp
template <>
inline constexpr auto yyjson::annotations<Config> = yyjson::annotate(yyjson::strict);
```

`yyjson::additional_properties(false)` in `yyjson::annotations<T>` closes a struct: every read of it rejects an unknown key. See [Closed structs](validation.md#closed-structs).

### Restrict the values of a field

Give a field constraints in `yyjson::annotations<T>`. The names of the constraints are the keywords of JSON Schema. A read of a value that does not satisfy them throws `yyjson::bad_cast`:

```cpp
struct Account
{
    std::string name;
    int age = 0;
};

template <>
inline constexpr auto yyjson::annotations<Account> =
    yyjson::annotate(yyjson::field("name", yyjson::min_length(1), yyjson::max_length(32)),
                     yyjson::field("age", yyjson::minimum(0), yyjson::maximum(150)));

yyjson::read<Account>(R"({"name":"Ann","age":200})");
// throws yyjson::bad_cast: the number is greater than the maximum 150 at /age (line 1, column 21, pos 20); reading the key "age" of Account
```

`yyjson::pattern` needs a regular expression engine that the program gives as a [`yyjson::pattern_matcher<>`](validation.md#pattern-matcher). `yyjson::validate(t)` checks the JSON that `write` gives for `t` against the same constraints. Details: [Constraints](validation.md#constraints).

## Types

### Read and write an enumeration

An enumeration converts to the name of its enumerator. Choose integers with `yyjson::enum_format::integer`, or rename an enumerator with `yyjson::enumerator`:

```cpp
enum class Level { debug, info, warning };
enum class Status { todo, in_progress, done };

template <>
inline constexpr auto yyjson::annotations<Status> =
    yyjson::annotate(yyjson::enumerator("in_progress", yyjson::rename("in-progress")));

auto json = yyjson::write(std::tuple{Level::warning, Status::in_progress});
// -> ["warning","in-progress"]
```

Details: [Enumerations](conversions.md#enumerations).

### Read an object whose keys are not known in advance

A map with string keys converts to and from a JSON object, with any value type:

```cpp
auto scores = yyjson::read<std::map<std::string, int>>(R"({"alice":3,"bob":5})");
// -> {{"alice", 3}, {"bob", 5}}
```

`std::unordered_map` works as well. A map whose keys are enumerations reads the names of the enumerators as keys, or the integers in strings, such as `"1"`, for `yyjson::enum_format::integer`. A map whose keys are integers or classes that a caster converts is an array of `[key, value]` pairs ([details](conversions.md#conversion-rules)).

### Choose a variant alternative by a `"type"` member

When each object says what it is in a member such as `"type": "circle"`, read it into a `std::variant` annotated with `yyjson::internal_tag`:

```cpp
struct Circle
{
    double r;
};
struct Rect
{
    int w;
    int h;
};

using Shape = std::variant<Circle, Rect>;
template <>
inline constexpr auto yyjson::annotations<Shape> = yyjson::annotate(yyjson::internal_tag("type", {"circle", "rect"}));

auto shapes = yyjson::read<std::vector<Shape>>(R"([{"type":"circle","r":1.5},{"type":"rect","w":2,"h":3}])");
// -> {Circle{1.5}, Rect{2, 3}}
```

When the tag is a sibling of the variant field, as in `{"kind":"circle","data":{"r":1.5}}`, annotate the field with `yyjson::adjacent_tag`. Without a tag, a variant takes the first alternative that accepts the value, after the structs whose keys a JSON object has. Details: [Tagged variants](conversions.md#tagged-variants) and [Untagged variants](conversions.md#untagged-variants).

### Read a struct from an array or a string

A struct converts to an object. [`yyjson::as_array`](conversions.md#a-struct-as-a-json-array) in `yyjson::annotations<T>` converts it to an array of its fields, and [`yyjson::transparent`](conversions.md#a-struct-as-the-value-of-its-field) converts a struct of one field to the value of that field. For another form, write a *translator*: a caster that converts the type to and from a type that the library already handles:

```cpp
struct Point
{
    double x;
    double y;
};

template <>
struct yyjson::caster<Point>
{
    static Point from_json(const std::array<double, 2>& a) { return {a[0], a[1]}; }
    static std::array<double, 2> to_json(const Point& p) { return {p.x, p.y}; }
};

auto line = yyjson::read<std::vector<Point>>("[[0,0],[1.5,2]]");
// -> {Point{0, 0}, Point{1.5, 2}}
auto json = yyjson::write(line);
// -> [[0.0,0.0],[1.5,2.0]]
```

A `from_json` that takes a `std::string_view` reads the type from a JSON string in the same way. Details: [Translator](conversions.md#translator).

### Convert a class with private members

The reflection converts aggregates, whose members are public. A class with private members converts through a translator to a type that mirrors the JSON:

```cpp
class Account
{
public:
    Account(std::string owner, long balance) : owner_(std::move(owner)), balance_(balance) {}
    const std::string& owner() const { return owner_; }
    long balance() const { return balance_; }

private:
    std::string owner_;
    long balance_;
};

struct AccountJson
{
    std::string owner;
    long balance;
};

template <>
struct yyjson::caster<Account>
{
    static Account from_json(AccountJson a) { return {std::move(a.owner), a.balance}; }
    static AccountJson to_json(const Account& a) { return {a.owner(), a.balance()}; }
};

auto account = yyjson::read<Account>(R"({"owner":"Ann","balance":100})");
auto json = yyjson::write(account);
// -> {"owner":"Ann","balance":100}
```

A class with public members and a constructor of its own can be registered with [`VISITABLE_STRUCT`](conversions.md#visitable_struct) instead. The macro needs a default constructor, also when the program only writes the class.

### Convert dates and times

`std::chrono` time points have no conversion of their own, and a duration only reads an integer. A translator chooses the representation, such as seconds since the epoch:

```cpp
template <>
struct yyjson::caster<std::chrono::sys_seconds>
{
    static std::chrono::sys_seconds from_json(std::int64_t s) { return std::chrono::sys_seconds(std::chrono::seconds(s)); }
    static std::int64_t to_json(const std::chrono::sys_seconds& t) { return t.time_since_epoch().count(); }
};

struct Event
{
    std::string name;
    std::chrono::sys_seconds at;
};

auto event = yyjson::read<Event>(R"({"name":"release","at":1700000000})");
auto json = yyjson::write(event);
// -> {"name":"release","at":1700000000}
```

### Keep a member of unknown shape

A field of type `yyjson::value` keeps any JSON value as a document of its own, which the program can inspect, modify and write back:

```cpp
struct Request
{
    std::string method;
    yyjson::value params;
};

auto request = yyjson::read<Request>(R"({"method":"add","params":[1,2]})");
auto numbers = request.params.cast<std::vector<int>>();
// -> {1, 2}
auto json = yyjson::write(request);
// -> {"method":"add","params":[1,2]}
```

Details: [JSON values as fields](conversions.md#json-values-as-fields).

## Diagnosing errors

### Find the value that failed

`bad_cast` names the value by a [JSON Pointer](https://www.rfc-editor.org/rfc/rfc6901) and, for a read from text, by its line and column:

```cpp
struct Item
{
    int x;
};

try
{
    auto items = yyjson::read<std::vector<Item>>(R"([{"x":1},{"x":"a"}])");
}
catch (const yyjson::bad_cast& e)
{
    e.path();      // -> "/1/x"
    e.position();  // -> yyjson::text_position{.line = 1, .column = 15, .pos = 14}
}
```

Details: [Errors of conversion](validation.md#conversion-errors).

### Check at compile time that a type converts

`yyjson::readable<T>` and `yyjson::writable<T>` tell whether `read<T>` and `write` accept a type:

```cpp
struct Point
{
    int x;
    int y;
};
struct Event
{
    std::string name;
    std::chrono::sys_seconds at;
};

static_assert(yyjson::readable<Point> && yyjson::writable<Point>);
static_assert(!yyjson::readable<Event> && !yyjson::writable<Event>);  // sys_seconds needs a caster
```

A call with a type that does not convert fails to compile with a message that names the first field that does not; see [Compile errors](validation.md#compile-errors).

## JSON of any shape

### Look up values in JSON of unknown shape

`yyjson::read` without a type returns a document. The `as_*` member functions return a `std::optional` that is empty when the value has another type. `as_int()` does not check the range, so it reads `18446744073709551615` as `-1`. `as_sint()` and `as_uint()` return an empty optional for a value out of their range:

```cpp
auto doc = yyjson::read(R"({"name":"Ann","tags":["a","b"],"age":30})");
auto obj = *doc.as_object();

if (obj.contains("name")) std::cout << *obj["name"].as_string() << '\n';
if (auto age = obj["age"].as_int()) std::cout << *age << '\n';
for (const auto tags = *obj["tags"].as_array(); const auto& tag : tags) std::cout << *tag.as_string() << '\n';
```

`operator[]` of an immutable object throws `std::out_of_range` for a missing key, and `find` returns `end()` instead. Both take time linear in the number of members. `operator[]` of a mutable `yyjson::object` adds the missing key. The DOM classes are listed in the [Reference](reference.md#dom-classes).

### Read only a few members of a large document

There is no lookup by JSON Pointer. A struct that has only the members that the program needs reads them and ignores the rest, at any depth:

```cpp
struct Owner
{
    std::string login;
};
struct Repo
{
    std::string name;
    Owner owner;
};

auto repo = yyjson::read<Repo>(R"({"id":1,"name":"cpp-yyjson","owner":{"login":"yosh-matsuda","id":2},"forks":3})");
// -> Repo{"cpp-yyjson", Owner{"yosh-matsuda"}}
```

### Walk every value of a document

`inspect` gives the value as a `std::variant` of its type, so that a visitor handles each kind once:

```cpp
void walk(const yyjson::reader::const_value_ref& v, int depth = 0)
{
    std::visit(yyjson::overloaded{
                   [&](const yyjson::reader::const_array_ref& a) {
                       for (const auto& e : a) walk(e, depth + 1);
                   },
                   [&](const yyjson::reader::const_object_ref& o) {
                       for (const auto& [k, e] : o) walk(e, depth + 1);
                   },
                   [&](const auto&) { std::cout << std::string(depth * 2, ' ') << v.write() << '\n'; },
               },
               v.inspect());
}

auto doc = yyjson::read(R"({"a":[1,"x"],"b":{"c":null}})");
walk(doc);
```

### Modify a document

A document that was read is immutable. Construct a mutable `yyjson::object` or `yyjson::value` from it, which copies it:

```cpp
auto doc = yyjson::object(yyjson::read(R"({"name":"Ann","age":30})"));
doc["age"] = 31;
doc.emplace("city", "Kyoto");
doc.erase("name");
auto json = doc.write();
// -> {"age":31,"city":"Kyoto"}
```

Details: [`yyjson::value`](reference.md#yyjsonvalue).

### Build JSON without a C++ type

`yyjson::object`, `yyjson::array` and `yyjson::value` are built from initializer lists, ranges and C++ values:

```cpp
auto ids = std::vector{1, 2, 3};
auto doc = yyjson::object{{"ok", true}, {"ids", yyjson::array(ids)}, {"meta", {{"page", 1}}}};
auto json = doc.write();
// -> {"ok":true,"ids":[1,2,3],"meta":{"page":1}}
```

A mutable value copies the strings of a temporary `std::string`, container or struct. It refers to the other strings that it is built from, which must outlive it. Give `yyjson::copy_string` to copy them too. [Lifetimes](reference.md#lifetimes) gives the rules.

### Compare two JSON values

`==` compares two JSON values as JSON. Numbers compare by their value, so `1` and `1.0` are equal, and objects compare regardless of the order of their members; see [Comparison](reference.md#comparison). An immutable value compares with a mutable one:

```cpp
auto a = yyjson::read(R"({"x":1,"y":[1,2]})");
auto b = yyjson::object{{"y", yyjson::array{1.0, 2}}, {"x", 1}};
auto same = a == b;
// -> true
```

A struct with a member of a JSON value, such as `yyjson::object`, can therefore have a defaulted `operator==`.

## Input formats

### Read JSON with comments, trailing commas or JSON5

`yyjson::ReadFlag` relaxes the syntax. The flags apply to both APIs:

```cpp
struct Config
{
    int port = 0;
};

auto config = yyjson::read<Config>(R"({
    // the port to listen on
    "port": 8080,
})",
                                   yyjson::ReadFlag::AllowComments | yyjson::ReadFlag::AllowTrailingCommas);
// -> Config{8080}
```

`yyjson::ReadFlag::Json5` accepts JSON5. The flags are listed in the [Reference](reference.md#yyjsonread); [Performance](performance.md#read-and-write-c-types-with-the-data-binding-api) tells what they cost.

### Read numbers that do not fit in 64 bits

A number that fits in neither `std::int64_t` nor `std::uint64_t` is read as a `double` and loses digits. `ReadFlag::BignumAsRaw` keeps such numbers as their text, which `as_raw()` returns and `write()` writes unchanged:

```cpp
auto doc = yyjson::read(R"({"id":123456789012345678901234567890})", yyjson::ReadFlag::BignumAsRaw);
auto id = (*doc.as_object())["id"];
id.is_raw();  // -> true
id.as_raw();  // -> "123456789012345678901234567890"
```

`ReadFlag::NumberAsRaw` keeps every number as text. A raw number does not convert to a C++ number or string; in a struct, keep it in a field of type [`yyjson::value`](#keep-a-member-of-unknown-shape).

### Read and write NaN and infinity

JSON has no NaN and no infinity. `ReadFlag::AllowInfAndNan` reads `NaN`, `Infinity` and `-Infinity`, and `WriteFlag::AllowInfAndNan` writes them, or `WriteFlag::InfAndNanAsNull` writes them as `null`. Without a flag, writing them throws `yyjson::write_error`:

```cpp
auto values = yyjson::read<std::vector<double>>("[1.5,NaN,-Infinity]", yyjson::ReadFlag::AllowInfAndNan);
auto json = yyjson::write(values, yyjson::WriteFlag::InfAndNanAsNull);
// -> [1.5,null,null]
```

### Read JSON Lines

The library reads one JSON value per string. Split the text at its newlines and read each line, into the same object to reuse its memory. Skip a line that holds only white space, such as the `\r` of an empty line that ends in CRLF, because it is not JSON:

```cpp
struct Event
{
    std::string type;
    int id = 0;
};

auto text = std::string_view("{\"type\":\"a\",\"id\":1}\n{\"type\":\"b\",\"id\":2}\n");
auto event = Event();
for (const auto line : text | std::views::split('\n'))
{
    const auto json = std::string_view(line.begin(), line.end());
    if (json.find_first_not_of(" \t\r") == std::string_view::npos) continue;
    yyjson::read_into(json, event);
    std::cout << event.type << ' ' << event.id << '\n';
}
```

## Repeated work

### Read many documents of the same shape

`yyjson::read_into` gives an existing object the value that `read<T>` would return, and reuses the memory of its strings and containers, so that a loop allocates almost nothing after the first document:

```cpp
struct Message
{
    std::string topic;
    std::vector<int> values;
};

auto messages = std::vector<std::string>{R"({"topic":"a","values":[1]})", R"({"topic":"b","values":[2,3]})"};
auto message = Message();
for (const auto& text : messages)
{
    yyjson::read_into(text, message);
    std::cout << message.topic << '\n';
}
```

### Apply a partial update

`yyjson::merge_into` applies the JSON as a [JSON Merge Patch](https://www.rfc-editor.org/rfc/rfc7396): it changes what the JSON names, resets a field given `null`, and keeps the rest:

```cpp
struct Config
{
    std::string name;
    int retries = 3;
    std::map<std::string, int> limits;
};

auto config = Config{"app", 5, {{"cpu", 2}, {"memory", 4}}};
yyjson::merge_into(R"({"retries":null,"limits":{"cpu":8,"memory":null}})", config);
// -> Config{"app", 3, {{"cpu", 8}}}
```

Details: [`yyjson::read_into`, `yyjson::merge_into`](reference.md#yyjsonread_into-yyjsonmerge_into).

### Reuse the output string when writing many objects

`yyjson::write(t, out)` overwrites a `std::string` and keeps its capacity:

```cpp
struct Point
{
    int x;
    int y;
};

auto points = std::vector<Point>{{1, 2}, {3, 4}};
auto out = std::string();
for (const auto& p : points)
{
    yyjson::write(p, out);
    std::cout << out << '\n';
}
```

[Performance best practices](performance.md) lists the other ways to save time.

## What cpp-yyjson does not do

| Feature | Instead |
| --- | --- |
| Reading and writing files | [read the file into a string](#read-a-json-file); [write the string to a stream](#write-json-to-a-file) |
| Error codes instead of exceptions | catch the [exceptions](#handle-errors) in a function that returns what you need |
| `operator<<` for JSON values | [`write()` or `std::format`](#print-a-json-value) |
| JSON Pointer lookup | [a struct of the members needed](#read-only-a-few-members-of-a-large-document), or `operator[]` and `find` level by level |
| A rule that renames every key | [rename each field](#map-every-key-to-another-naming-convention) |
| Reporting every invalid value of one read | None. A read or `yyjson::validate` reports one failure. Its [path](#find-the-value-that-failed) identifies the reported value. Another failure can occur earlier in the input. |
| Checking JSON against a schema at run time | [Generate C++ types from a supported schema](json-schema.md#generating-types-from-json-schema) before you compile, or give the [constraints](#restrict-the-values-of-a-field) in `yyjson::annotations<T>`. |
| A regular expression engine for `yyjson::pattern` | give one, such as `std::regex`, as a [`yyjson::pattern_matcher<>`](validation.md#pattern-matcher) |
| JSON Lines and streams of values | [read line by line](#read-json-lines) |
| `std::chrono` time points, writing `std::chrono` durations, raw pointers, classes with private members | [a translator](#convert-dates-and-times), as listed in [Conversion rules](conversions.md#conversion-rules) |
