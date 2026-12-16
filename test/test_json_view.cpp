#include "test_common.hpp"

// NOLINTBEGIN

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
// What a caster that takes a `json_view` reads of a value through each part of its interface, which is the same
// whether the view is of a document or of the text that `yyjson::read<T>` reads
template <int Depth>
struct DescribedFrom
{
    std::string text;
    bool operator==(const DescribedFrom&) const = default;
};
using Described = DescribedFrom<0>;

namespace
{
    // the strings that a caster borrows are valid until it returns, through the casters that it calls
    void describe(yyjson::json_view v, std::string& out, std::vector<std::string_view>& strings, int depth)
    {
        using yyjson::json_view;
        const auto number = [&](json_view n) {
            const auto opt = [](const auto& o) { return o ? std::format("{}", *o) : std::string("-"); };
            out += std::format("n({}{}{}{} {} {} {} {} {})", n.is_uint(), n.is_sint(), n.is_int(), n.is_real(),
                               opt(n.as_uint()), opt(n.as_sint()), opt(n.as_int()), opt(n.as_real()),
                               opt(n.as_num()));
        };
        out += std::format("<{}{}{}{}{}{}{}>", v.is_null(), v.is_true(), v.is_false(), v.is_bool(), v.is_num(),
                           v.is_string(), v.is_container());
        if (v.as_null())
            out += "null";
        else if (const auto b = v.as_bool())
            out += *b ? "true" : "false";
        else if (v.is_num())
            number(v);
        else if (const auto s = v.as_string())
        {
            strings.push_back(*s);
            strings.push_back(v.cast<std::string_view>());
            out += std::format("s({})", v.cast<std::string>());
        }
        else if (const auto a = v.as_array())
        {
            out += std::format("[{}{}:", a->size(), a->empty());
            for (auto i = std::size_t{0}; i < a->size() && i < 3; ++i) describe((*a)[i], out, strings, depth + 1);
            out += "|";
            for (auto e : *a) describe(e, out, strings, depth + 1);
            if (depth == 1) out += std::format("c{}", a->cast<DescribedFrom<3>>().text);
            out += "]";
        }
        else
        {
            const auto o = *v.as_object();
            auto keys = std::vector<std::string>();
            for (const auto& [key, value] : o) keys.emplace_back(key);
            out += std::format("{{{}{}:", o.size(), o.empty());
            // from the last member, which reads the members before it, then each again as found and as iterated
            for (auto i = keys.size(); i-- != 0;)
            {
                out += std::format("{}{}=", keys[i], o.contains(keys[i]));
                if (keys[i].starts_with("d"))
                    for (const auto e : o[keys[i]].cast<DocumentOf<std::vector<int>>>().value)
                        out += std::format("{},", e);
                else if (depth < 3)
                    describe(o[keys[i]], out, strings, depth + 1);
            }
            out += "|";
            for (const auto& key : keys)
                if (const auto it = o.find(key); it != o.end() && it->first == key)
                    describe(it->second, out, strings, depth + 1);
                else
                    out += "missing";
            for (auto it = o.begin(); it != o.end(); ++it)
            {
                strings.push_back(it->first);
                if (!it->first.starts_with("d")) describe(it->second, out, strings, depth + 1);
                if (it->first.starts_with("n")) out += it->second.cast<DescribedFrom<3>>().text;
            }
            // a default-constructed std::string_view, which has no data, is the empty key
            out += std::format("{}{}{}}}", o.contains("absent"), o.find("absent") == o.end(),
                               o.contains(std::string_view()));
        }
    }
}  // namespace

template <int Depth>
struct yyjson::caster<DescribedFrom<Depth>>
{
    static DescribedFrom<Depth> from_json(yyjson::json_view v)
    {
        auto result = DescribedFrom<Depth>();
        auto strings = std::vector<std::string_view>();
        describe(v, result.text, strings, Depth);
        for (const auto s : strings) result.text += s;
        return result;
    }
};

// a value of a caster that writes into the value that it reads
struct ViewedInPlace
{
    std::vector<int> values;
    bool operator==(const ViewedInPlace&) const = default;
};

template <>
struct yyjson::caster<ViewedInPlace>
{
    static void from_json(ViewedInPlace& t, yyjson::json_view v)
    {
        const auto a = *v.as_array();
        for (const auto e : a) t.values.push_back(e.cast<int>());
    }
};

// an event whose payload the caster reads as its type says, from a member before or after it
template <bool TypeFirst>
struct ViewedEvent
{
    std::string type;
    std::variant<std::vector<int>, std::map<std::string, std::string>> payload;
    bool operator==(const ViewedEvent&) const = default;
};

template <bool TypeFirst>
struct yyjson::caster<ViewedEvent<TypeFirst>>
{
    static ViewedEvent<TypeFirst> from_json(yyjson::json_view v)
    {
        const auto o = *v.as_object();
        const auto read_payload = [&](std::string_view type) -> decltype(ViewedEvent<TypeFirst>::payload) {
            if (type == "list") return o["payload"].cast<std::vector<int>>();
            return o["payload"].cast<std::map<std::string, std::string>>();
        };
        auto result = ViewedEvent<TypeFirst>();
        if constexpr (TypeFirst)
        {
            result.type = *o["type"].as_string();
            result.payload = read_payload(result.type);
        }
        else
        {
            const auto payload = o["payload"];
            result.type = *o["type"].as_string();
            result.payload = payload.is_array() ? decltype(result.payload)(payload.cast<std::vector<int>>())
                                                : read_payload(result.type);
        }
        return result;
    }
};

// a caster that reads only what it is given, if anything, lets an exception of a lookup go, or iterates
template <int Reads>
struct ViewedPart
{
    int value = 0;
    bool operator==(const ViewedPart&) const = default;
};

template <int Reads>
struct yyjson::caster<ViewedPart<Reads>>
{
    static ViewedPart<Reads> from_json(yyjson::json_view v)
    {
        if constexpr (Reads == 1) return {(*v.as_object())["a"].cast<int>()};
        if constexpr (Reads == 2)
        {
            try
            {
                (void)(*v.as_object())["zz"];
            }
            catch (...)
            {
            }
        }
        if constexpr (Reads == 3)
        {
            const auto o = *v.as_object();
            for (const auto& [key, value] : o) (void)key;
        }
        return {};
    }
};

// a caster that recovers from a cast that fails, which throws `yyjson::bad_cast` whichever reader reads the value
struct ViewedLimited
{
    int x = 0;
    bool operator==(const ViewedLimited&) const = default;
};

template <typename T>
struct ViewedRecovered
{
    int result = 0;
    bool operator==(const ViewedRecovered&) const = default;
};

template <typename T>
struct yyjson::caster<ViewedRecovered<T>>
{
    static ViewedRecovered<T> from_json(yyjson::json_view v)
    {
        try
        {
            (void)v.cast<T>();
            return {1};
        }
        catch (const yyjson::bad_cast&)
        {
            return {2};
        }
        catch (...)
        {
            return {3};
        }
    }
};

// casters that keep the views that they cast from their view or take as a source, and read them after the casts:
// each element from the last, each from the first, then the first again, which a caster casts as often as it needs
struct ViewedElements
{
    std::string text;
    bool operator==(const ViewedElements&) const = default;
};

namespace
{
    std::string describe_views(const std::vector<std::optional<yyjson::json_view>>& views)
    {
        auto out = std::string();
        auto strings = std::vector<std::string_view>();
        for (const auto& view : views)
        {
            if (view)
                describe(*view, out, strings, 2);
            else
                out += "-";
            out += ";";
        }
        for (const auto s : strings) out += s;
        return out;
    }
}  // namespace

template <>
struct yyjson::caster<ViewedElements>
{
    static ViewedElements from_json(yyjson::json_view v)
    {
        const auto a = *v.as_array();
        auto views = std::vector<std::optional<yyjson::json_view>>();
        for (auto i = a.size(); i-- != 0;) views.push_back(a[i].cast<std::optional<yyjson::json_view>>());
        for (auto i = std::size_t{0}; i < a.size(); ++i) views.push_back(a[i].cast<std::optional<yyjson::json_view>>());
        for (auto i = 0; i < 100 && !a.empty(); ++i) views.push_back(a[0].cast<std::optional<yyjson::json_view>>());
        return {describe_views(views)};
    }
};

struct ViewedPair
{
    std::string text;
    bool operator==(const ViewedPair&) const = default;
};

template <>
struct yyjson::caster<ViewedPair>
{
    static ViewedPair from_json(std::pair<std::optional<yyjson::json_view>, std::optional<yyjson::json_view>> p)
    {
        return {describe_views({p.first, p.second})};
    }
};

using ViewedMembersSource = std::tuple<std::pair<std::string, std::optional<yyjson::json_view>>,
                                       std::pair<std::string, std::optional<yyjson::json_view>>>;
struct ViewedMembers
{
    std::string text;
    bool operator==(const ViewedMembers&) const = default;
};

template <>
struct yyjson::caster<ViewedMembers>
{
    static ViewedMembers from_json(ViewedMembersSource s)
    {
        return {std::get<0>(s).first + std::get<1>(s).first +
                describe_views({std::get<0>(s).second, std::get<1>(s).second})};
    }
};

// views in a class derived from a container
struct DerivedViews : std::vector<std::optional<yyjson::json_view>>
{
};
struct ViewedDerived
{
    std::string text;
    bool operator==(const ViewedDerived&) const = default;
};

template <>
struct yyjson::caster<ViewedDerived>
{
    static ViewedDerived from_json(const DerivedViews& v) { return {describe_views(v)}; }
};

// a view in a field tagged by an adjacent tag, and a value before its tag that the document of its object keeps
// while a caster after it reads the text before the views that it cast
struct TaggedViewSource
{
    std::variant<int, yyjson::json_view> v;
    std::string t;
    std::optional<yyjson::json_view> w;
};
template <>
inline constexpr auto yyjson::annotations<TaggedViewSource> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "v"})));
struct ViewedTagged
{
    std::string text;
    bool operator==(const ViewedTagged&) const = default;
};

template <>
struct yyjson::caster<ViewedTagged>
{
    static ViewedTagged from_json(TaggedViewSource s)
    {
        if (s.v.index() == 0) return {std::format("{}", std::get<0>(s.v)) + describe_views({s.w})};
        return {describe_views({std::get<1>(s.v), s.w})};
    }
};

struct TaggedBeforeViews
{
    std::variant<int, std::string> v;
    ViewedElements x;
    std::string t;
    bool operator==(const TaggedBeforeViews&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<TaggedBeforeViews> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "s"})));

// the views of a value before its tag that an alternative cast before it failed
struct TaggedStrictSource
{
    std::variant<int, yyjson::json_view> v;
    std::string t;
    int n;
};
template <>
inline constexpr auto yyjson::annotations<TaggedStrictSource> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "v"})));
struct ViewedRetried
{
    std::string text;
    bool operator==(const ViewedRetried&) const = default;
};

template <>
struct yyjson::caster<ViewedRetried>
{
    static ViewedRetried from_json(std::variant<TaggedStrictSource, TaggedViewSource> s)
    {
        if (s.index() == 0) return {"strict"};
        return {yyjson::caster<ViewedTagged>::from_json(std::get<1>(s)).text};
    }
};

// a caster that keeps a view of its source in a type that does not show it, and a caster that casts two of them
// out of order
template <typename S>
struct ViewedLater
{
    std::function<std::string()> text;
};
struct ViewedLaterSource
{
    std::string_view prefix;
    std::optional<yyjson::json_view> body;
};
template <>
inline constexpr auto yyjson::annotations<ViewedLater<std::optional<yyjson::json_view>>> =
    yyjson::annotate(yyjson::min_properties(1));

template <typename S>
struct yyjson::caster<ViewedLater<S>>
{
    static ViewedLater<S> from_json(S s)
    {
        if constexpr (std::same_as<S, ViewedLaterSource>)
            return {[p = std::string(s.prefix), v = *s.body] { return p + describe_views({v}); }};
        else
            return {[v = *s] { return describe_views({v}); }};
    }
};
template <typename S>
struct ViewedLaterPair
{
    std::string text;
    bool operator==(const ViewedLaterPair&) const = default;
};

template <typename S>
struct yyjson::caster<ViewedLaterPair<S>>
{
    static ViewedLaterPair<S> from_json(yyjson::json_view v)
    {
        const auto a = *v.as_array();
        const auto second = a[1].cast<ViewedLater<S>>();
        const auto first = a[0].cast<ViewedLater<S>>();
        return {first.text() + "|" + second.text()};
    }
};

// a caster that casts its view to a container of the views of the members or of the elements
struct ViewedContainers
{
    std::string text;
    bool operator==(const ViewedContainers&) const = default;
};
template <>
struct yyjson::caster<ViewedContainers>
{
    static ViewedContainers from_json(yyjson::json_view v)
    {
        auto text = std::string();
        if (v.as_object())
        {
            for (const auto& [key, member] : v.cast<std::map<std::string, yyjson::json_view>>())
                text += key + "=" + std::to_string(member.cast<int>()) + ";";
        }
        else
        {
            for (const auto& element : v.cast<std::vector<yyjson::json_view>>())
                text += std::to_string(element.cast<int>()) + ",";
        }
        return {text};
    }
};

// a translator whose source holds views in the map of its extra keys, which a mutable document copies first
struct ViewedExtraSource
{
    std::map<std::string, std::vector<yyjson::json_view>> extra;
};
template <>
inline constexpr auto yyjson::annotations<ViewedExtraSource> =
    yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));
struct ViewedExtra
{
    std::string text;
    bool operator==(const ViewedExtra&) const = default;
};
template <>
struct yyjson::caster<ViewedExtra>
{
    static ViewedExtra from_json(const ViewedExtraSource& s)
    {
        auto text = std::string();
        for (const auto& [key, views] : s.extra)
            for (const auto& v : views) text += key + "=" + std::to_string(v.cast<int>()) + ";";
        return {text};
    }
};

// a caster whose source holds a view of the object of an internal tag, and casts it to a closed struct
struct ViewedClosed
{
    int x = 0;
    bool operator==(const ViewedClosed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ViewedClosed> = yyjson::annotate(yyjson::additional_properties(false));
template <typename S>
struct ViewedOfTag
{
    int x = 0;
    bool operator==(const ViewedOfTag&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ViewedOfTag<std::optional<yyjson::json_view>>> =
    yyjson::annotate(yyjson::min_properties(1));

template <typename S>
struct yyjson::caster<ViewedOfTag<S>>
{
    static ViewedOfTag<S> from_json(S s)
    {
        if constexpr (std::same_as<S, std::optional<yyjson::json_view>>)
            return {s->template cast<ViewedClosed>().x};
        else
            return {std::get<1>(s).template cast<ViewedClosed>().x};
    }
};
template <typename S>
using ViewedTagOf = std::variant<int, ViewedOfTag<S>>;
template <>
inline constexpr auto yyjson::annotations<ViewedTagOf<std::optional<yyjson::json_view>>> =
    yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));
template <>
inline constexpr auto yyjson::annotations<ViewedTagOf<std::variant<std::string_view, yyjson::json_view>>> =
    yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));
// casters of the alternative of an internal tag that read the object from a document of their own: through a source
// that borrows a string, through a value of the DOM API, and with keywords on the type that they read
struct ClosedText
{
    std::string_view x;
};
template <>
inline constexpr auto yyjson::annotations<ClosedText> = yyjson::annotate(yyjson::additional_properties(false));
template <int N>
struct ClosedOfTag
{
    int x = 0;
    bool operator==(const ClosedOfTag&) const = default;
};
template <>
struct yyjson::caster<ClosedOfTag<0>>
{
    static ClosedOfTag<0> from_json(const ClosedText& s) { return {static_cast<int>(s.x.size())}; }
};
template <>
struct yyjson::caster<ClosedOfTag<1>>
{
    static ClosedOfTag<1> from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<ViewedClosed>().x}; }
};
template <>
inline constexpr auto yyjson::annotations<ClosedOfTag<2>> = yyjson::annotate(yyjson::min_properties(1));
template <>
struct yyjson::caster<ClosedOfTag<2>>
{
    static ClosedOfTag<2> from_json(const ViewedClosed& s) { return {s.x}; }
};
template <int N>
using ClosedTagOf = std::variant<int, ClosedOfTag<N>>;
template <int N>
inline constexpr auto yyjson::annotations<ClosedTagOf<N>> = yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));
// a variant tagged in the object of the alternative of another, whose caster takes neither key
using InnerTagOf = std::variant<std::string, ClosedOfTag<1>>;
template <>
inline constexpr auto yyjson::annotations<InnerTagOf> = yyjson::annotate(yyjson::internal_tag("u", {"s", "o"}));
using TwoTagsOf = std::variant<int, InnerTagOf>;
template <>
inline constexpr auto yyjson::annotations<TwoTagsOf> = yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));

// a view of the object of an internal tag that a function keeps, which the caster of that object calls after the
// cast that took the view returns
struct ViewedClosedLater
{
    std::function<int()> x;
};
template <>
inline constexpr auto yyjson::annotations<ViewedClosedLater> = yyjson::annotate(yyjson::min_properties(1));
template <>
struct yyjson::caster<ViewedClosedLater>
{
    static ViewedClosedLater from_json(std::optional<yyjson::json_view> s)
    {
        return {[v = *s] { return v.cast<ViewedClosed>().x; }};
    }
};
struct OuterOfTag
{
    int x = 0;
    bool operator==(const OuterOfTag&) const = default;
};
template <>
struct yyjson::caster<OuterOfTag>
{
    static OuterOfTag from_json(yyjson::json_view v) { return {v.cast<ViewedClosedLater>().x()}; }
};
using TagOfOuter = std::variant<int, OuterOfTag>;
template <>
inline constexpr auto yyjson::annotations<TagOfOuter> = yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));

// a caster of the object of an internal tag that takes a view of it, and catches every exception of a cast of it
struct CatchingOfTag
{
    int x = 0;
    bool operator==(const CatchingOfTag&) const = default;
};
template <>
struct yyjson::caster<CatchingOfTag>
{
    static CatchingOfTag from_json(yyjson::json_view v)
    {
        try
        {
            return {v.cast<std::optional<yyjson::json_view>>()->cast<ViewedClosed>().x};
        }
        catch (...)
        {
            return {-1};
        }
    }
};
using TagOfCatching = std::variant<int, CatchingOfTag>;
template <>
inline constexpr auto yyjson::annotations<TagOfCatching> = yyjson::annotate(yyjson::internal_tag("t", {"i", "o"}));

// types that hide a view of a value that is read from a document of its own, and a caster that casts two of them
// out of order
using HiddenView = ViewedLater<std::optional<yyjson::json_view>>;
struct AdjacentLater
{
    std::variant<int, HiddenView> v;
    std::string t;
};
template <>
inline constexpr auto yyjson::annotations<AdjacentLater> =
    yyjson::annotate(yyjson::field("v", yyjson::adjacent_tag("t", {"i", "v"})));
struct MidSource
{
    std::string_view prefix;
    HiddenView body;
};
struct MidLater
{
    std::function<std::string()> text;
};
template <>
struct yyjson::caster<MidLater>
{
    static MidLater from_json(MidSource s)
    {
        return {[p = std::string(s.prefix), f = s.body.text] { return p + f(); }};
    }
};
using TupleLater = std::tuple<std::pair<std::string_view, HiddenView>>;
struct DomLater
{
    std::function<std::string()> text;
};
template <>
struct yyjson::caster<DomLater>
{
    static DomLater from_json(const yyjson::reader::const_value_ref& v)
    {
        return {[w = v.cast<yyjson::json_view>()] { return describe_views({w}); }};
    }
};

namespace
{
    std::string hidden_text(const AdjacentLater& t)
    {
        return t.v.index() == 0 ? std::format("{}", std::get<0>(t.v)) : std::get<1>(t.v).text();
    }
    std::string hidden_text(const MidLater& t) { return t.text(); }
    std::string hidden_text(const TupleLater& t)
    {
        return std::string(std::get<0>(t).first) + std::get<0>(t).second.text();
    }
    std::string hidden_text(const DomLater& t) { return t.text(); }
}  // namespace

template <typename H>
struct ViewedHidden
{
    std::string text;
    bool operator==(const ViewedHidden&) const = default;
};

template <typename H>
struct yyjson::caster<ViewedHidden<H>>
{
    static ViewedHidden<H> from_json(yyjson::json_view v)
    {
        const auto a = *v.as_array();
        const auto second = a[1].cast<H>();
        const auto first = a[0].cast<H>();
        return {hidden_text(first) + "|" + hidden_text(second)};
    }
};

// a translator whose source hides two views, which it uses after it read both
struct PairSource
{
    HiddenView a;
    HiddenView b;
};
struct PairLater
{
    std::string text;
    bool operator==(const PairLater&) const = default;
};
template <>
struct yyjson::caster<PairLater>
{
    static PairLater from_json(PairSource s) { return {s.a.text() + "|" + s.b.text()}; }
};

struct SelectedRecord
{
    int id;
};
struct SelectedPosition
{
    int id;
};
template <>
inline constexpr auto yyjson::annotations<SelectedPosition> = yyjson::annotate(yyjson::as_array);

struct SelectedSink
{
    using value_type = int;
    static inline int deliveries = 0;
    void push_back(int) { ++deliveries; }
};
template <>
struct yyjson::array_sink<SelectedSink>
{
    using value_type = int;
    static void append(SelectedSink& out, value_type v) { out.push_back(v); }
};

struct SelectedMember
{
    int id;
};
template <>
struct yyjson::caster<SelectedMember>
{
    static SelectedMember from_json(yyjson::json_view v)
    {
        const auto obj = *v.as_object();
        for (const auto& [key, child] : obj)
        {
            if (key == "record") return {child.cast<SelectedRecord>().id};
            if (key == "position") return {child.as_array()->cast<SelectedPosition>().id};
            if (key == "list")
            {
                const auto list = *child.as_array();
                for (auto item : list) (void)item.cast<std::string>();
            }
            if (key == "cached")
            {
                (void)obj.find("last");
                return {(*obj.find(key)->second.as_array())[1].as_object()->find("a/b~")->second.cast<int>()};
            }
            if (key == "sink") (void)child.cast<SelectedSink>();
            if (key == "child") return child.cast<SelectedMember>();
            if (key == "id") return {obj[key].cast<int>()};
        }
        return {};
    }
};

template <typename T>
struct ViewedFailureReport
{
    static inline int catches = 0;
    std::string report;
};
template <typename T>
struct yyjson::caster<ViewedFailureReport<T>>
{
    static ViewedFailureReport<T> from_json(yyjson::json_view v)
    {
        try
        {
            (void)(*v.as_object())["item"].cast<T>();
            return {};
        }
        catch (const yyjson::bad_cast& e)
        {
            ++ViewedFailureReport<T>::catches;
            return {e.what()};
        }
    }
};

template <typename T>
struct ViewInteger
{
    static T from_json(yyjson::json_view v) { return v.cast<T>(); }
};

TEST(JsonView, IntegerTokenBoundaries)
{
    const auto compare = []<typename T>(std::type_identity<T>, std::string_view json) {
        using Value = yyjson::with_caster<T, ViewInteger<T>>;
        const auto doc = yyjson::read(json);
        const auto expected = doc.cast<T>();
        EXPECT_EQ(*yyjson::read<Value>(json), expected) << json;
        const auto array = std::format("[0,{},1,0,1,0]", json);
        const auto values = yyjson::read<std::vector<Value>>(array);
        ASSERT_EQ(values.size(), 6u);
        EXPECT_EQ(*values[1], expected) << array;
    };
    for (const auto* json : {"0", "1 \r\n\t", "-0", "-1 ", "10", "1e2", "-1e2", "1.0", "-1.0", "127", "-128"})
        compare(std::type_identity<std::int8_t>{}, json);
    compare(std::type_identity<std::int16_t>{}, "1e3");
    compare(std::type_identity<std::uint8_t>{}, "255");
    for (const auto* json :
         {"12345", "123456", "12345678", "-12345678", "123456789", "-123456789", "12345.0", "12345e2"})
        compare(std::type_identity<int>{}, json);

    const auto overflow = []<typename T>(std::type_identity<T>, std::string_view json) {
        using Value = yyjson::with_caster<T, ViewInteger<T>>;
        EXPECT_THROW((void)yyjson::read<Value>(json), yyjson::bad_cast) << json;
        const auto array = std::format("[0,{},1,0,1,0]", json);
        EXPECT_THROW((void)yyjson::read<std::vector<Value>>(array), yyjson::bad_cast) << array;
    };
    overflow(std::type_identity<std::int8_t>{}, "128");
    overflow(std::type_identity<std::int8_t>{}, "-129");
    overflow(std::type_identity<std::uint8_t>{}, "256");
    overflow(std::type_identity<std::int16_t>{}, "32768");
    overflow(std::type_identity<std::uint16_t>{}, "65536");
    overflow(std::type_identity<std::int32_t>{}, "2147483648");
    overflow(std::type_identity<std::uint32_t>{}, "4294967296");
    overflow(std::type_identity<std::int64_t>{}, "9223372036854775808");
    overflow(std::type_identity<std::uint64_t>{}, "-1");
    overflow(std::type_identity<std::int8_t>{}, "1e3");
    using I = yyjson::with_caster<int, ViewInteger<int>>;
    EXPECT_THROW((void)yyjson::read<I>("1.5"), yyjson::bad_cast);
    for (const auto* json :
         {"[01]", "[1x]", "[1,0", "[0 [1]]", "[1e]", "[1.]", "[-01,0,1,0,1]", "[-]", "[- 1]", "[-1 2]", "[-1,]", "[-1"})
        EXPECT_THROW((void)yyjson::read<std::vector<I>>(json), yyjson::read_error) << json;
}

struct ViewFirstPair
{
    static std::array<int, 4> from_json(yyjson::json_view v)
    {
        const auto array = v.as_array().value();
        auto first = array.begin();
        const auto saved = *first;
        auto second = first;
        ++second;
        const auto a = saved.cast<int>();
        const auto b = (*second).cast<yyjson::with_caster<int, ViewInteger<int>>>();
        ++first;
        return {a, *b, saved.cast<int>(), (*first).cast<int>()};
    }
};

TEST(JsonView, IndependentIntegerIterators)
{
    using Pair = yyjson::with_caster<std::array<int, 4>, ViewFirstPair>;
    const auto json = R"([1,0,{"tail":[true,false,null]}])";
    EXPECT_EQ(*yyjson::read<Pair>(json), (std::array{1, 0, 1, 0}));
    EXPECT_EQ(*yyjson::read<Pair>("[0,1]"), (std::array{0, 1, 0, 1}));
    EXPECT_EQ(*yyjson::read<Pair>("[-12345678,-1,0]"), (std::array{-12345678, -1, -12345678, -1}));
    EXPECT_THROW((void)yyjson::read<Pair>(R"([1,0,{"tail":[tru]}])"), yyjson::read_error);
}

struct NestedEmpty
{
    static inline int observed = 0;
    static bool from_json(yyjson::json_view v)
    {
        const auto empty = v.is_array() ? (*v.as_array()->begin()).as_array()->empty()
                                        : v.as_object()->begin()->second.as_object()->empty();
        ++observed;
        return empty;
    }
};

TEST(JsonView, EmptyContainerBoundaries)
{
    using Empty = yyjson::with_caster<bool, NestedEmpty>;
    for (const auto* json : {"[[]]", R"({"a":{}})"})
    {
        const auto text = std::string_view(json);
        EXPECT_TRUE(*yyjson::read<Empty>(text));
        NestedEmpty::observed = 0;
        EXPECT_THROW((void)yyjson::read<Empty>(text.substr(0, text.size() - 1)), yyjson::read_error);
        EXPECT_EQ(NestedEmpty::observed, 0);
    }
}

TEST(JsonView, CaughtSelectionFailure)
{
    const auto compare = []<typename T>(std::type_identity<T>, std::string_view input,
                                        yyjson::ReadFlag flag = yyjson::ReadFlag::NoFlag) {
        using R = ViewedFailureReport<T>;
        const auto doc = yyjson::read(input, flag);
        const auto expected = doc.template cast<R>().report;
        EXPECT_EQ(yyjson::value(doc).template cast<R>().report, expected);
        EXPECT_EQ(yyjson::read<R>(input, flag).report, expected);
    };
    compare(std::type_identity<SelectedMember>{}, R"({"item":{"child":{"id":false}}})");
    compare(std::type_identity<yyjson::json_object_view>{}, R"({"item":[]})");
    compare(std::type_identity<yyjson::json_array_view>{}, R"({"item":1.5})");
    compare(std::type_identity<std::tuple<int>>{}, R"({"item":18446744073709551616})");
#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
    compare(std::type_identity<std::tuple<int>>{}, R"({"item":/* comment */[1]})", yyjson::ReadFlag::AllowComments);
#endif
    ViewedFailureReport<int>::catches = 0;
    EXPECT_THROW((void)yyjson::read<ViewedFailureReport<int>>(R"({"item":{"x":tru}})"), yyjson::read_error);
    EXPECT_EQ(ViewedFailureReport<int>::catches, 0);
}

struct CheckedViews
{
    static int from_json(yyjson::json_view v)
    {
        const auto object = v.cast<yyjson::json_object_view>(yyjson::strict);
        const auto items = object["items"].cast<yyjson::json_array_view>();
        if (items.empty()) return 0;
        try
        {
            (void)items.cast<yyjson::json_object_view>();
            throw std::logic_error("an array cast to an object");
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), yyjson::error_kind::type);
            EXPECT_EQ(e.message(), "expected an object, got an array");
        }
        return items[0].cast<yyjson::json_object_view>()["n"].cast<int>();
    }
};

TEST(JsonView, CheckedContainerCasts)
{
    using Value = yyjson::with_caster<int, CheckedViews>;
    const auto success = [](std::string_view text, int expected) {
        const auto doc = yyjson::read(text);
        EXPECT_EQ(*yyjson::read<Value>(text), expected);
        EXPECT_EQ(*doc.cast<Value>(), expected);
        EXPECT_EQ(*yyjson::value(doc).cast<Value>(), expected);
    };
    success(R"({"items":[]})", 0);
    success(R"({"items":[{"n":42}]})", 42);
    const auto check = [](std::string_view text, std::string_view path, std::string_view message, std::size_t pos) {
        const auto doc = yyjson::read(text);
        for (int reader = 0; reader < 3; ++reader)
        {
            try
            {
                if (reader == 0) (void)yyjson::read<Value>(text);
                if (reader == 1) (void)doc.cast<Value>();
                if (reader == 2) (void)yyjson::value(doc).cast<Value>();
                FAIL();
            }
            catch (const yyjson::bad_cast& e)
            {
                EXPECT_EQ(e.kind(), yyjson::error_kind::type);
                EXPECT_EQ(e.message(), message);
                EXPECT_EQ(e.path(), path);
                if (reader == 0)
                    EXPECT_EQ(e.position(), (yyjson::text_position{1, pos + 1, pos}));
                else
                    EXPECT_FALSE(e.position());
            }
        }
    };
    check("[]", "", "expected an object, got an array", 0);
    check(R"({"items":{}})", "/items", "expected an array, got an object", 9);
    check(R"({"items":[false]})", "/items/0", "expected an object, got a boolean", 10);
    EXPECT_THROW((void)yyjson::read<Value>(R"({"items":[})"), yyjson::read_error);
}

TEST(JsonView, SelectedValueFailure)
{
    const auto check = [](std::string_view text, std::string_view path, std::string_view marker, int deliveries = 0) {
        SCOPED_TRACE(text);
        const auto pos = text.find(marker);
        ASSERT_NE(pos, text.npos);
        const auto doc = yyjson::read(text);
        const auto writer = yyjson::value(doc);
        for (int reader = 0; reader < 3; ++reader)
        {
            SelectedSink::deliveries = 0;
            try
            {
                if (reader == 0) (void)yyjson::read<SelectedMember>(text);
                if (reader == 1) (void)doc.cast<SelectedMember>();
                if (reader == 2) (void)writer.cast<SelectedMember>();
                FAIL() << "expected a conversion error";
            }
            catch (const yyjson::bad_cast& e)
            {
                EXPECT_EQ(e.path(), path);
                if (reader == 0)
                {
                    EXPECT_EQ(e.position(), (yyjson::text_position{1, pos + 1, pos}));
                }
            }
            EXPECT_EQ(SelectedSink::deliveries, deliveries);
        }
    };
    check(R"({"id":"old"})", "/id", "\"old\"");
    check(R"({"child":{"id":"x"}})", "/child/id", "\"x\"");
    check(R"({"record":{"id":"x"}})", "/record/id", "\"x\"");
    check(R"({"position":["x"]})", "/position/0", "\"x\"");
    check(R"({"list":["ok",false]})", "/list/1", "false");
    check(R"({"cached":[{},{"a/b~":false}],"last":0})", "/cached/1/a~1b~0", "false");
    check(R"({"child":{"sink":[1,"bad"]}})", "/child/sink/1", "\"bad\"", 1);
    check(R"({"child":{"child":{"sink":[1,"bad"]}}})", "/child/child/sink/1", "\"bad\"", 1);
}

TEST(JsonView, TextAndDocument)
{
    using namespace yyjson;
    using reader::detail::direct_reader;

    // from a buffer that ends with the text, for the address sanitizer to see a read beyond it
    const auto direct = []<typename T>(std::type_identity<T>, const std::string& json) {
        const auto text = std::make_unique_for_overwrite<char[]>(json.size());
        std::memcpy(text.get(), json.data(), json.size());
        const char* first;
        const char* last;
        const auto root = direct_reader::find_root({text.get(), json.size()}, ReadFlag::NoFlag, first, last);
        return direct_reader(root, first, last, ReadFlag::NoFlag).read_root<T>();
    };
    const auto check = [&]<typename T>(std::type_identity<T> type, const std::string& json) {
        const auto expected = read(json).cast<T>();
        EXPECT_EQ(direct(type, json), expected) << json.substr(0, 200);
        EXPECT_EQ(read<T>(json), expected) << json.substr(0, 200);
        // a caster is given a view of a copy of a value of a mutable document
        EXPECT_EQ(writer::value(read(json)).cast<T>(), expected) << json.substr(0, 200);
    };

    // every kind of value, numbers of every subtype, escaped keys and strings, members with the same key
    for (const auto* json :
         {R"(null)", R"(true)", R"(false)", R"(0)", R"(-0)", R"(18446744073709551615)", R"(-9223372036854775808)",
          R"(9223372036854775808)", R"(1.5e300)", R"(-2.5E-3)", R"("")", R"("a\"b\\c\u00e9\ud83d\ude00\n")", R"([])",
          R"({})", R"([ 1 , -2 , 3.5 , "x" , null , true , false , [ ] , { } ])",
          R"({"a":1,"b":[1,2,{"c":"d"}],"e\n\u00e9":{"f":null},"a":2,"n1":{"x":[1,2]},"d1":[3,4],"g":"h"})",
          R"( { "z" : { "y" : { "x" : [ [ [ ] ] , { } ] } } , "w" : "v" } )", R"({"":1,"a":{"":[]}})",
          R"([-0.0,1.0,0.25,-1234567.890123,12345678.1234567890123,100000000.5,0.1234567890123456,1.5e3,7,-8,2.5,
              0.000001,99999999.9999999999,9007199254740993.5,"x",0.5])"})
        check(std::type_identity<Described>{}, json);

    // texts longer than the chunk of the documents that lookups read
    auto random = std::mt19937(42);
    const auto value = [&](auto& self, int depth) -> std::string {
        const auto kind = random() % (depth < 4 ? 9 : 5);
        switch (kind)
        {
        case 0: return "null";
        case 1: return random() % 2 ? "true" : "false";
        case 2: return std::format("{}", static_cast<std::int64_t>(random()) - 2'000'000'000LL);
        case 3: return std::format("{}e{}", random() % 1000, static_cast<int>(random() % 40) - 20);
        case 4:
            return random() % 4 == 0 ? std::format(R"("e\"{}\u00e9")", random()) : std::format(R"("s{}")", random());
        case 5:
        case 6:
        {
            auto s = std::string("[");
            const auto n = random() % (depth == 1 ? 400 : 6);
            for (auto i = 0u; i < n; ++i) s += (i == 0 ? "" : ",") + self(self, depth + 1);
            return s + "]";
        }
        default:
        {
            auto s = std::string("{");
            const auto n = random() % 7;
            for (auto i = 0u; i < n; ++i)
            {
                const auto key = random() % 10 == 0 ? std::string("d") : std::format("k{}", random() % 5);
                s += std::format(R"({}"{}":)", i == 0 ? "" : ",", key);
                s += key == "d" ? std::format("[{},{}]", random() % 100, random() % 100) : self(self, depth + 1);
            }
            return s + "}";
        }
        }
    };
    for (auto i = 0; i < 40; ++i)
    {
        auto json = std::string("[");
        for (auto j = 0; j < 30; ++j) json += (j == 0 ? "" : ",") + value(value, 1);
        json += "]";
        check(std::type_identity<std::vector<Described>>{}, json);
        check(std::type_identity<Described>{}, json);
    }

    // a caster that writes into the value, and events of either type with the payload before or after the type
    check(std::type_identity<std::vector<ViewedInPlace>>{}, "[[1,2],[],[3]]");
    // a document casts a view to a container of views as the text does
    check(std::type_identity<ViewedContainers>{}, R"({"a":1,"b":2})");
    check(std::type_identity<ViewedContainers>{}, "[1,2]");
    EXPECT_EQ(read<ViewedContainers>(R"({"a":1,"b":2})").text, "a=1;b=2;");
    EXPECT_EQ(read<ViewedContainers>("[1,2]").text, "1,2,");
    check(std::type_identity<ViewedExtra>{}, R"({"a":[1,2]})");
    EXPECT_EQ(read<ViewedExtra>(R"({"a":[1,2]})").text, "a=1;a=2;");
    const auto elements = read("[3,4]");
    EXPECT_EQ(elements.cast<std::vector<json_view>>().at(1).cast<int>(), 4);

    // a variant whose alternative a caster of the program reads is left to the document
    using in_place_or_int = std::vector<std::variant<int, ViewedInPlace>>;
    EXPECT_THROW((void)direct(std::type_identity<in_place_or_int>{}, "[[1,2],3,[]]"),
                 reader::detail::direct_read_unsupported);
    EXPECT_EQ(read<in_place_or_int>("[[1,2],3,[]]"), read("[[1,2],3,[]]").cast<in_place_or_int>());
    for (auto i = 0; i < 2; ++i)
    {
        auto json = std::string("[");
        for (auto j = 0; j < 300; ++j)
        {
            const auto payload = j % 3 == 0 ? std::format("[{},{},{}]", j, j + 1, j + 2)
                                            : std::format(R"({{"a{}":"b\n{}","c":"{}"}})", j, j, std::string(j, 'x'));
            const auto type = j % 3 == 0 ? "list" : "map";
            json += j == 0 ? "" : ",";
            json += i == 0 ? std::format(R"({{"type":"{}","payload":{}}})", type, payload)
                           : std::format(R"({{"payload":{},"type":"{}"}})", payload, type);
        }
        json += "]";
        check(std::type_identity<std::vector<ViewedEvent<true>>>{}, json);
        check(std::type_identity<std::vector<ViewedEvent<false>>>{}, json);
    }

    // the parts of a value that the caster does not read are checked after it returns, and a lookup that
    // fails, as the document does
    for (const auto* json : {R"([{"a":1,"b":[1,}])", R"([{"a":1,"b":[1,2]])", R"([{"a":1,"b":tru}])",
                             R"([{"a":1,"b":[1,2]}x])", R"([{"a":1,"b":"\x"}])"})
    {
        const auto text = std::string(json);
        EXPECT_THROW(direct(std::type_identity<std::vector<ViewedPart<0>>>{}, text),
                     reader::detail::direct_read_failure)
            << json;
        EXPECT_THROW((void)read<std::vector<ViewedPart<0>>>(text), read_error) << json;
        EXPECT_THROW((void)read<std::vector<ViewedPart<1>>>(text), read_error) << json;
        EXPECT_THROW((void)read<std::vector<ViewedPart<2>>>(text), read_error) << json;
    }
    for (const auto* json :
         {R"([{"a":}])", R"([{"a" 1}])", R"([{1:1}])", R"([{"a":1,}])", R"([{"a":1 "b":2}])", R"([{"a":1,x":3}])"})
    {
        const auto text = std::string(json);
        EXPECT_THROW(direct(std::type_identity<std::vector<ViewedPart<2>>>{}, text),
                     reader::detail::direct_read_failure)
            << json;
        EXPECT_THROW(direct(std::type_identity<std::vector<ViewedPart<3>>>{}, text),
                     reader::detail::direct_read_failure)
            << json;
        EXPECT_THROW((void)read<std::vector<ViewedPart<2>>>(text), read_error) << json;
        EXPECT_THROW((void)read<std::vector<ViewedPart<3>>>(text), read_error) << json;
    }
    EXPECT_THROW((void)read<std::vector<ViewedPart<1>>>(R"([{"b":1}])"), std::out_of_range);
    EXPECT_THROW((void)read(R"([{"b":1}])").cast<std::vector<ViewedPart<1>>>(), std::out_of_range);
    EXPECT_EQ(read<ViewedPart<1>>(R"({"b":[1,{"a":2}],"a":3})").value, 3);

    // a cast that the direct reader fails throws `yyjson::bad_cast` to the caster, as the cast from a document does
    const auto recovered = [&]<typename T>(std::type_identity<T>, const std::string& json) {
        check(std::type_identity<ViewedRecovered<T>>{}, json);
        EXPECT_EQ((read<ViewedRecovered<T>>(json).result), 2) << json;
    };
    recovered(std::type_identity<ViewedLimited>{}, R"({"x":"a"})");
    recovered(std::type_identity<ViewedLimited>{}, R"([0])");
    recovered(std::type_identity<std::vector<int>>{}, R"({"a":1})");
    recovered(std::type_identity<std::array<int, 2>>{}, R"([1])");
    recovered(std::type_identity<std::variant<int, std::string>>{}, R"(true)");
    EXPECT_EQ((read<ViewedRecovered<ViewedLimited>>(R"({"x":0})").result), 1);
    EXPECT_THROW(((void)read<ViewedRecovered<ViewedLimited>>(R"({"x":tru})")), read_error);

    // the views that a caster casts or takes live until it returns, also beyond the chunk of a document
    auto zeros = std::string("0");
    for (auto i = 1; i < 6000; ++i) zeros += ",0";
    const auto padded = R"([{"a":"s\n1","b":[1,2]},"q\n2",{"pad":[)" + zeros + R"(]},"t"])";
    for (const auto& json : {std::string(R"([{"a":"s\n1","b":[1,2]},null,[3,"x\n"]])"), padded})
    {
        check(std::type_identity<ViewedElements>{}, json);
        check(std::type_identity<std::vector<ViewedElements>>{}, "[" + json + "," + json + "]");
        check(std::type_identity<ViewedDerived>{}, json);
        check(std::type_identity<std::vector<ViewedDerived>>{}, "[" + json + "," + json + "]");
    }
    for (const auto* json : {R"([{"a":"s\n1"},[1,"x"]])", R"([null,"y"])", R"([{"a":1},null])"})
    {
        check(std::type_identity<ViewedPair>{}, json);
        check(std::type_identity<std::vector<ViewedPair>>{}, std::format("[{},{}]", json, json));
    }
    check(std::type_identity<ViewedPair>{}, R"([{"pad":[)" + zeros + R"(]},{"a":"s\n2"}])");
    for (const auto& json : {std::string(R"({"k\n1":{"a":"s\n1"},"k2":[1,"x"]})"), std::string(R"({"a":null,"b":"y"})"),
                             R"({"p":{"pad":[)" + zeros + R"(]},"q":{"a":"s\n2"}})"})
    {
        check(std::type_identity<ViewedMembers>{}, json);
        check(std::type_identity<std::vector<ViewedMembers>>{}, "[" + json + "," + json + "]");
    }
    for (const auto& json : {std::string(R"({"t":"v","v":{"a":"s\n1"},"w":[5,"y\n"]})"),
                             std::string(R"({"v":{"a":"s\n1"},"t":"v","w":[5,"y\n"]})"),
                             std::string(R"({"v":[1,"x\n"],"t":"v"})"), std::string(R"({"v":2,"t":"i","w":{"b":6}})"),
                             R"({"v":{"pad":[)" + zeros + R"(],"a":"s\n2"},"t":"v","w":{"b":"z\n"}})"})
    {
        check(std::type_identity<ViewedTagged>{}, json);
        check(std::type_identity<std::vector<ViewedTagged>>{}, "[" + json + "," + json + "]");
    }
    for (const auto& json : {R"({"v":"s\n0 a string longer than the short ones","x":)" + padded + R"(,"t":"s"})",
                             std::string(R"({"v":"s\n0","x":[{"a":"s\n1"},"q\n2","r\n3"],"t":"s"})"),
                             std::string(R"({"t":"s","v":"s\n0","x":["q\n2","r\n3"]})")})
    {
        check(std::type_identity<TaggedBeforeViews>{}, json);
        check(std::type_identity<std::vector<TaggedBeforeViews>>{}, "[" + json + "," + json + "]");
    }

    for (const auto& json : {std::string(R"({"v":[1,"x\n"],"t":"v","n":"no","w":{"a":"s\n1"}})"),
                             R"({"v":{"pad":[)" + zeros + R"(],"a":"s\n2"},"t":"v","w":["y\n"],"n":null})"})
    {
        check(std::type_identity<ViewedRetried>{}, json);
        check(std::type_identity<std::vector<ViewedRetried>>{}, "[" + json + "," + json + "]");
    }
    for (const auto* json : {R"({"v":"s\n0","x":["q\n2"],"t":"s"})", R"({"t":"i","v":3,"x":[]})"})
    {
        auto merged = TaggedBeforeViews();
        merge_into(json, merged);
        EXPECT_EQ(merged, read(json).cast<TaggedBeforeViews>()) << json;
    }
    // an invalid value before its tag fails the read, as the document does
    for (const auto* json : {R"({"v":[1,tru],"t":"v"})", R"({"v":{"a":1}x,"t":"v"})"})
    {
        EXPECT_THROW((void)read(json), read_error) << json;
        EXPECT_THROW((void)read<ViewedTagged>(json), read_error) << json;
        EXPECT_THROW((void)read<std::vector<ViewedTagged>>(std::format("[{}]", json)), read_error) << json;
    }
    EXPECT_THROW((void)read<TaggedBeforeViews>(R"({"v":[1,tru],"x":[],"t":"s"})"), read_error);

    // the views that a caster keeps in a type that does not show them live until the outer caster returns
    for (const auto& json : {std::string(R"([{"prefix":"p\n0","body":"s\n1"},{"prefix":"p\n1","body":[1,"x\n"]}])"),
                             R"([{"prefix":"p\n0","body":{"a":"s\n2"}},{"pad":[)" + zeros + R"(],"body":"y\n"}])"})
    {
        check(std::type_identity<ViewedLaterPair<ViewedLaterSource>>{}, json);
        check(std::type_identity<std::vector<ViewedLaterPair<ViewedLaterSource>>>{}, "[" + json + "," + json + "]");
    }
    for (const auto& json : {std::string(R"([{"a":"s\n1"},{"b":[1,"x\n"]}])"),
                             R"([{"a":"s\n2"},{"pad":[)" + zeros + R"(],"b":"y\n"}])"})
    {
        using S = std::optional<json_view>;
        check(std::type_identity<ViewedLaterPair<S>>{}, json);
        check(std::type_identity<std::vector<ViewedLaterPair<S>>>{}, "[" + json + "," + json + "]");
    }
    const auto hidden = [&]<typename H>(std::type_identity<H>, const std::string& first, const std::string& second) {
        const auto at = second.rfind(R"({"b":)");
        const auto padded_second = second.substr(0, at + 1) + R"("pad":[)" + zeros + "]," + second.substr(at + 1);
        for (const auto& json : {"[" + first + "," + second + "]", "[" + first + "," + padded_second + "]"})
        {
            check(std::type_identity<ViewedHidden<H>>{}, json);
            check(std::type_identity<std::vector<ViewedHidden<H>>>{}, "[" + json + "," + json + "]");
        }
    };
    hidden(std::type_identity<AdjacentLater>{}, R"({"v":{"a":"s\n1"},"t":"v"})", R"({"v":{"b":[1,"x\n"]},"t":"v"})");
    hidden(std::type_identity<MidLater>{}, R"({"prefix":"p\n0","body":{"a":"s\n1"}})",
           R"({"prefix":"p\n1","body":{"b":[1,"x\n"]}})");
    hidden(std::type_identity<TupleLater>{}, R"({"k\n0":{"a":"s\n1"}})", R"({"k\n1":{"b":[1,"x\n"]}})");
    hidden(std::type_identity<DomLater>{}, R"({"a":"s\n1"})", R"({"b":[1,"x\n"]})");
    for (const auto& json : {std::string(R"({"a":{"x":"s\n1"},"b":{"y":[1,"x\n"]}})"),
                             R"({"a":{"x":"s\n2"},"b":{"pad":[)" + zeros + R"(],"y":"y\n"}})"})
    {
        // a mutable document gives each field a copy that lives only while the caster of the field runs
        const auto expected = read(json).cast<PairLater>();
        EXPECT_EQ(direct(std::type_identity<PairLater>{}, json), expected) << json.substr(0, 200);
        EXPECT_EQ(read<PairLater>(json), expected) << json.substr(0, 200);
        const auto twice = "[" + json + "," + json + "]";
        EXPECT_EQ(read<std::vector<PairLater>>(twice), (std::vector{expected, expected})) << json.substr(0, 200);
    }
    // a view of the object of an internal tag is left to the document, which casts it without the tag
    const auto tagged = [&]<typename T>(std::type_identity<T>, const std::string& json) {
        EXPECT_FALSE(expect_direct_read<T>(json)) << json;
        EXPECT_EQ(writer::value(read(json)).cast<T>(), read(json).cast<T>()) << json;
    };
    for (const auto* json : {R"({"t":"o","x":7})", R"({"x":7,"t":"o"})"})
    {
        tagged(std::type_identity<ViewedTagOf<std::optional<json_view>>>{}, json);
        tagged(std::type_identity<ViewedTagOf<std::variant<std::string_view, json_view>>>{}, json);
        // the view is left to the document before the caster runs, which a view that it keeps or an exception that
        // it catches would otherwise see
        tagged(std::type_identity<TagOfOuter>{}, json);
        tagged(std::type_identity<TagOfCatching>{}, json);
        EXPECT_EQ(read<TagOfOuter>(json), (TagOfOuter(OuterOfTag{7}))) << json;
        EXPECT_EQ(read<TagOfCatching>(json), (TagOfCatching(CatchingOfTag{7}))) << json;
        // so is a value that a caster reads from a document of its own
        tagged(std::type_identity<ClosedTagOf<1>>{}, json);
        tagged(std::type_identity<ClosedTagOf<2>>{}, json);
        EXPECT_EQ(read<ClosedTagOf<1>>(json), (ClosedTagOf<1>(ClosedOfTag<1>{7}))) << json;
        EXPECT_EQ(read<ClosedTagOf<2>>(json), (ClosedTagOf<2>(ClosedOfTag<2>{7}))) << json;
        // a merge reads the alternative as a read does, whether it keeps the alternative or changes it
        auto same = ClosedTagOf<1>(ClosedOfTag<1>{1});
        auto other = ClosedTagOf<1>(5);
        EXPECT_NO_THROW(merge_into(json, same)) << json;
        EXPECT_NO_THROW(merge_into(json, other)) << json;
        EXPECT_EQ(same, (ClosedTagOf<1>(ClosedOfTag<1>{7}))) << json;
        EXPECT_EQ(other, (ClosedTagOf<1>(ClosedOfTag<1>{7}))) << json;
    }
    for (const auto* json : {R"({"t":"o","u":"o","x":7})", R"({"x":7,"u":"o","t":"o"})"})
    {
        tagged(std::type_identity<TwoTagsOf>{}, json);
        EXPECT_EQ(read<TwoTagsOf>(json), (TwoTagsOf(InnerTagOf(ClosedOfTag<1>{7})))) << json;
    }
    for (const auto* json : {R"({"t":"o","x":"abc"})", R"({"x":"abc","t":"o"})"})
    {
        tagged(std::type_identity<ClosedTagOf<0>>{}, json);
        EXPECT_EQ(read<ClosedTagOf<0>>(json), (ClosedTagOf<0>(ClosedOfTag<0>{3}))) << json;
    }

    // a view is cast from a document as from any value of it
    const auto doc = read(R"({"a":[1,2]})");
    const auto view = cast<json_view>(doc);
    EXPECT_EQ((*view.as_object())["a"].cast<std::vector<int>>(), (std::vector<int>{1, 2}));
    EXPECT_THROW((void)(*view.as_object())["b"], std::out_of_range);
    EXPECT_THROW((void)(*(*view.as_object())["a"].as_array())[2], std::out_of_range);
}

// members that keep a part of the document as a value of the DOM API
struct DomMembers
{
    int a = 0;
    yyjson::value v;
    yyjson::object o;
    yyjson::array arr;
    std::optional<yyjson::value> opt;
    std::vector<yyjson::value> vs;
    std::map<std::string, yyjson::value> m;
    std::variant<int, yyjson::object, yyjson::array> var;
};

// a visitable struct with such members, which holds itself
struct DomMembersVisitable
{
    int a = 0;
    yyjson::value v;
    yyjson::object o;
    yyjson::array arr;
    std::vector<DomMembersVisitable> children;
};
VISITABLE_STRUCT(DomMembersVisitable, a, v, o, arr, children);

// a caster that translates from and to a value of the DOM API
struct DomRaw
{
    yyjson::value v;
};

template <>
struct yyjson::caster<DomRaw>
{
    static DomRaw from_json(yyjson::value v) { return {std::move(v)}; }
    static yyjson::value to_json(const DomRaw& t) { return t.v; }
};

struct DomRawObject
{
    yyjson::object o;
};

template <>
struct yyjson::caster<DomRawObject>
{
    static DomRawObject from_json(const yyjson::object& o) { return {o}; }
    static yyjson::object to_json(const DomRawObject& t) { return t.o; }
};

struct DomRaws
{
    DomRaw r;
    std::vector<DomRaw> rs;
    std::map<std::string, DomRaw> m;
    std::optional<DomRawObject> o;
    std::variant<int, DomRaw> var;
};

// a caster that takes a member of a view as a value of the DOM API
struct DomViewed
{
    yyjson::value v;
};

template <>
struct yyjson::caster<DomViewed>
{
    static DomViewed from_json(yyjson::json_view v) { return {(*v.as_object())["x"].cast<yyjson::value>()}; }
};

TEST(DomValue, Members)
{
    using namespace yyjson;

    const auto json = std::string(
        R"({"a":1,"v":{"big":18446744073709551615,"s":"e\"\\\n"},"o":{"x":1},"arr":[1,"s"],"opt":{"q":[]},)"
        R"("vs":[1,"two",{"three":3},[4]],"m":{"k":{"z":null}},"var":{"w":true}})");
    const auto check = [&](const DomMembers& t, const std::string& expected) {
        EXPECT_EQ(write(t), expected);
        EXPECT_EQ(writer::value(t).write(), expected);
        EXPECT_EQ(write(t, WriteFlag::Pretty), writer::value(t).write(WriteFlag::Pretty));
    };
    check(read(json).cast<DomMembers>(), json);
    check(read<DomMembers>(json), json);
    check(writer::value(read(json)).cast<DomMembers>(), json);
    auto into = DomMembers();
    read_into(json, into);
    check(into, json);
    read_into(json, into);
    check(into, json);
    // a new key of a map reads its value without the null members of its objects
    auto merged = DomMembers();
    merge_into(json, merged);
    auto merged_json = json;
    const auto with_null = std::string_view(R"({"z":null})");
    merged_json.replace(merged_json.find(with_null), with_null.size(), "{}");
    check(merged, merged_json);
    for (const auto& t : read<std::vector<DomMembers>>("[" + json + "," + json + "]")) check(t, json);

    // a member owns its document
    auto t = read<DomMembers>(json);
    t.o["y"] = 2;
    EXPECT_EQ(t.o.write(), R"({"x":1,"y":2})");
    auto values = read<std::vector<value>>(R"([1,{"a":2}])");
    (*values[1].as_object())["b"] = 3;
    EXPECT_EQ(write(values), R"([1,{"a":2,"b":3}])");

    // an object or an array requires the kind, and a variant takes the alternative of the kind
    for (const auto* wrong : {R"({"o":[1]})", R"({"arr":{}})"})
    {
        EXPECT_THROW((void)read<DomMembers>(wrong), bad_cast) << wrong;
        EXPECT_THROW((void)read(wrong).cast<DomMembers>(), bad_cast) << wrong;
    }
    const auto variants = read<std::vector<std::variant<int, object, array>>>(R"([1,{"a":[]},[{}]])");
    ASSERT_EQ(variants.size(), 3u);
    EXPECT_EQ(variants[0].index(), 0u);
    EXPECT_EQ(variants[1].index(), 1u);
    EXPECT_EQ(variants[2].index(), 2u);
    EXPECT_EQ(write(variants), R"([1,{"a":[]},[{}]])");

    // a view gives its members as values
    EXPECT_EQ(read<DomViewed>(R"({"y":0,"x":{"n":[1,2,3]}})").v.write(), R"({"n":[1,2,3]})");
    EXPECT_EQ(read(R"({"x":[5]})").cast<DomViewed>().v.write(), "[5]");
}

TEST(DomValue, VisitableMembers)
{
    using namespace yyjson;

    static_assert(writable<DomMembersVisitable>);
    const auto json = std::string(R"({"a":1,"v":[true],"o":{"x":1},"arr":[],"children":[)"
                                  R"({"a":2,"v":null,"o":{},"arr":["s"],"children":[]}]})");
    const auto t = read<DomMembersVisitable>(json);
    EXPECT_EQ(write(t), json);
    EXPECT_EQ(writer::value(t).write(), json);
    EXPECT_EQ(write(std::vector{t, t}), "[" + json + "," + json + "]");
    EXPECT_EQ(writer::value(std::vector{t, t}).write(), "[" + json + "," + json + "]");
}

TEST(DomValue, Translators)
{
    using namespace yyjson;
    using reader::detail::direct_reader;

    // a translator from a value is not the form of a caster of the DOM API, so a loop reads without the document
    static_assert(detail::from_json_translator<DomRaw>::castable);
    static_assert(detail::from_json_translator<DomRawObject>::castable);
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<DomRaw>>);

    const auto json = std::string(
        R"({"r":{"k":[1,2]},"rs":[1,"x",[null]],"m":{"q":{"z":1.5}},"o":{"p":1},"var":"s"})");
    const auto check = [&](const DomRaws& t) {
        EXPECT_EQ(write(t), json);
        EXPECT_EQ(writer::value(t).write(), json);
        EXPECT_EQ(write(t, WriteFlag::Pretty), writer::value(t).write(WriteFlag::Pretty));
    };
    check(read(json).cast<DomRaws>());
    check(read<DomRaws>(json));
    check(writer::value(read(json)).cast<DomRaws>());
    EXPECT_THROW((void)read<DomRaws>(R"({"o":[]})"), bad_cast);

    // the value that `to_json` returns is written wherever the type is
    const auto t = read<DomRaws>(json);
    EXPECT_EQ(writer::array(t.rs).write(), R"([1,"x",[null]])");
    EXPECT_EQ(writer::value(t.r).write(), R"({"k":[1,2]})");
    auto o = writer::object();
    o["x"] = t.r;
    o.emplace("y", *t.o);
    EXPECT_EQ(o.write(), R"({"x":{"k":[1,2]},"y":{"p":1}})");
}

#endif

TEST(DirectReader, Overloads)
{
    using namespace yyjson;

    // `read<T>` reads into a T, and `read` without a type gives a document as before
    const auto str = std::string("[1,2]");
    EXPECT_EQ(read<std::vector<int>>(str), (std::vector<int>{1, 2}));
    EXPECT_EQ(read<std::vector<int>>("[1,2]"), (std::vector<int>{1, 2}));
    EXPECT_EQ(read<std::vector<int>>(std::string_view(str), ReadFlag::AllowComments), (std::vector<int>{1, 2}));
    EXPECT_EQ(read<const std::vector<int>>(str), (std::vector<int>{1, 2}));
    EXPECT_EQ(read(str).cast<std::vector<int>>(), (std::vector<int>{1, 2}));
    EXPECT_EQ(read("[1,]x", 4, ReadFlag::AllowTrailingCommas).as_array()->size(), 1U);
    auto alloc = pool_allocator(str);
    EXPECT_EQ(read(str, alloc).as_array()->size(), 2U);
    EXPECT_THROW((void)read<std::vector<int>>("[1,"), read_error);
    EXPECT_THROW((void)read<std::vector<int>>(R"(["a"])"), bad_cast);
}

// NOLINTEND
