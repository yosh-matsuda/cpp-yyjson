# Tagged variants

JSON often tells the kind of an object by a member that names it, such as `"type": "circle"`, rather than by its shape. That member is called the tag. A `std::variant` can read and write its alternatives by a tag in one of two places:

*   `yyjson::internal_tag(key, ids)` puts the tag in the object of the alternative itself. It is a setting of the variant type, given in `yyjson::annotations<V>`.
*   `yyjson::adjacent_tag(key, ids)` puts the tag in the object of the struct that holds the variant, next to the field of the variant. It is a setting of that field, given by `yyjson::field` or by a [C++26 annotation](rules-fields.md#c26-annotations) of the member.

`ids` lists the names in template argument order. Omit `std::monostate` for `internal_tag`. With `adjacent_tag`, either omit `std::monostate` or name every alternative. For example:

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

auto shapes = yyjson::read<std::vector<Shape>>(R"([{"type":"circle","r":1.5},{"w":2,"h":3,"type":"rect"}])");
// -> {Circle{1.5}, Rect{2, 3}}
auto json = yyjson::write(shapes);
// -> [{"type":"circle","r":1.5},{"type":"rect","w":2,"h":3}]

using Payload = std::variant<Circle, Rect, int>;

struct Event
{
    int id;
    Payload data;
};
template <>
inline constexpr auto yyjson::annotations<Event> =
    yyjson::annotate(yyjson::field("data", yyjson::adjacent_tag("kind", {"circle", "rect", "count"})));

auto event = yyjson::read<Event>(R"({"id":1,"data":5,"kind":"count"})");
// -> Event{1, 5}
auto json2 = yyjson::write(Event{2, Rect{1, 2}});
// -> {"id":2,"kind":"rect","data":{"w":1,"h":2}}
```

These are the internally and the adjacently tagged representations of [serde](https://serde.rs/enum-representations.html). A variant without a tag tries its alternatives in turn, as [Untagged variants](rules-variants.md#untagged-variants) describes.

Both kinds of tag follow these rules:

*   The tag may be anywhere in its object, before or after the other members.
*   A tag that is not a string or that names no alternative throws `yyjson::bad_cast`. So does a missing tag, also in a variant that has `std::monostate`, except in the cases of [missing members](#adjacent-tag) of `adjacent_tag`.
*   When the object has the key of the tag more than once, the rules of [repeated keys](validation.md#repeated-keys) apply.
*   Only JSON `null` reads as `std::monostate`. The write omits the tag for an unnamed `std::monostate`.
*   Each named alternative is written with its tag first: as the first member of its object for `internal_tag`, and as the member right before the field of the variant for `adjacent_tag`. A tag that is a [field of a struct](#a-field-that-holds-the-tag) is written where the field is declared instead.
*   `cast`, `value` and `object` of the DOM API read and write a tagged variant the same way as `yyjson::read<T>` and `yyjson::write`.
*   Write the specialization `inline`, as for [the other annotations](rules-fields.md#annotations).
*   The following fail to compile with a `static_assert`:
    *   a variant that has `std::monostate` more than once;
    *   `ids` that omit any alternative other than `std::monostate`, too many names, or empty or repeated names;
    *   `internal_tag` that names `std::monostate`;
    *   an empty key;
    *   `yyjson::annotations<V>` with more than one `internal_tag`, or with a `yyjson::field`;
    *   `internal_tag` given to a struct.

The cost of finding the tag in the text is described in [Key lookup](performance.md#key-lookup).

## Internal tag

With `internal_tag`, each alternative other than `std::monostate` is written as a JSON object: a struct, a map, or a type whose caster writes an object. Writing an alternative that is another kind of value throws `std::invalid_argument`. `yyjson::validate` and `write` with `yyjson::with_validation` throw the same exception.

The alternative reads the whole object, its tag included:

*   A struct treats the tag as a known key. Without a corresponding field, the struct does not store the tag. If you [declare a field with that key](#a-field-that-holds-the-tag), the reader fills it like any other field.
*   A map holds the tag as an element. The type of its values must therefore read the tag, which is a JSON string. `std::map<std::string, int>` throws `yyjson::bad_cast` for the tag, while `std::map<std::string, std::string>` or `std::map<std::string, yyjson::value>` reads it.

## Adjacent tag

With `adjacent_tag`, the tag belongs to the field rather than to the variant type. The struct that holds the field may be one that the compile-time reflection converts or one that `VISITABLE_STRUCT` registers. The same variant type is untagged elsewhere, such as at the root, as an element of a range or as another field, where it tries its alternatives in turn. Another field may tag it with another key.

Two variants with the same key of the tag in one struct need a [field that holds the tag](#a-field-that-holds-the-tag). Without one, they fail to compile with a `static_assert`.

For `{"kind":"circle","data":{"r":1.5}}`, the tag is `kind` and the variant field is `data`. The reader handles a missing tag differently from a missing payload:

| Tag | Payload present | Payload missing |
| --- | --- | --- |
| Present | Read the alternative named by the tag. | Keep the field's value in `T()`. Throw `yyjson::bad_cast` if it holds a different alternative. |
| Missing | Throw `yyjson::bad_cast` unless the payload is `null` and the variant has an unnamed `std::monostate`. | Keep the field's value in `T()`. |

For example, with the name `none`, a `std::monostate` writes as `{"kind":"none","d":null}`. A present `d` needs `kind` even for `null`. The tag `none` accepts no other value.

## A field that holds the tag

A struct may have a field whose key is the key of the tag:

*   With `internal_tag`, a field of the struct of the alternative. A map that holds the key works the same way.
*   With `adjacent_tag`, a field of the struct that holds the variant.

If the variant holds an unnamed `std::monostate`, the write must omit the adjacent tag field. Even a field that writes `""` makes `write` and `yyjson::validate` throw `std::invalid_argument`. For example, reading `{"d":null}` can leave an empty `kind` that the write rejects. To omit the empty tag, declare a sentinel with `yyjson::field("kind", yyjson::default_, yyjson::min_length(1))`. Alternatively, name `std::monostate` in `ids` and set `kind` to that name.

The field is a string or an [enumeration](rules-enums.md#enumerations) whose names, renamed ones included, are the `ids`. An enumeration of `yyjson::enum_format::integer` there fails to compile. The field is read and written as any other field, and the library does not write the tag again. When the struct is written, the field has to name the alternative that the variant holds, or `std::invalid_argument` is thrown:

```cpp
enum class Kind { circle, rect, count };

struct TypedEvent
{
    Kind kind;
    Payload data;
};
template <>
inline constexpr auto yyjson::annotations<TypedEvent> =
    yyjson::annotate(yyjson::field("data", yyjson::adjacent_tag("kind", {"circle", "rect", "count"})));

auto typed = yyjson::read<TypedEvent>(R"({"kind":"rect","data":{"w":1,"h":2}})");
// -> TypedEvent{Kind::rect, Rect{1, 2}}
```

## Tagged variants with `read_into` and `merge_into`

`read_into` reads a tagged variant as `read<T>` does. `merge_into` chooses what to merge by the tag:

*   When the JSON has no tag, or the tag names the alternative that the variant holds, the JSON is merged into that alternative. A variant that holds `std::monostate` has nothing to merge into, so JSON without a tag throws `yyjson::bad_cast` there.
*   When the tag names another alternative, the JSON is read as that alternative. The read removes each member whose value is null from the objects of the JSON, as for an empty `std::optional`. The members of the old alternative do not carry over, also when the new alternative has a member of the same name.
*   With `internal_tag`, the JSON is an object that holds the tag. With `adjacent_tag`, the JSON is the member of the variant, of any kind, and the tag is its sibling.
*   A tag without the member of the variant has to name the alternative that the variant holds, as for `read<T>`.
*   JSON null gives the field its value in `T()`, as for any field. The tag stays in the object unless the JSON gives null to the tag too. A tag without the member of the variant then has to name the alternative of the field in `T()`, as [Adjacent tag](#adjacent-tag) gives.

A variant that is not tagged is replaced as a whole, as any other value is.
