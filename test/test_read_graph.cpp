#include "test_common.hpp"
#include "test_pattern_matcher.hpp"

// NOLINTBEGIN

// The parts of a type that the read graphs reach although its fields do not name them: the keys and the values of
// the maps of `yyjson::extra_keys` and `yyjson::pattern_properties`, and the elements of a class that is a range.

namespace read_graph_cases
{
    template <typename K, typename V>
    struct Extra
    {
        std::map<K, V> entries;
    };
    template <typename K, typename V>
    struct Pattern
    {
        std::map<K, V> entries;
    };
    struct Copied
    {
        std::string words;
    };
    struct Key : std::string_view
    {
        explicit Key(std::string_view text) : std::string_view(text) {}
    };
    struct Bad
    {
        int x;
    };
    struct Defaulted
    {
        int x = 42;
    };
    using Choice = std::variant<Defaulted, std::map<std::string, int>>;

    template <typename V>
    class Storage
    {
        std::vector<V> data;

    public:
        using value_type = V;
        auto begin() const { return data.begin(); }
        auto end() const { return data.end(); }
        void push_back(V v) { data.push_back(std::move(v)); }
    };
    struct Rows : Storage<Choice>
    {
    };
    struct Strings : Storage<const char*>
    {
    };
    struct Constant
    {
        Defaulted v;
    };
    struct Constants : Storage<Constant>
    {
    };
    struct Conditional
    {
        std::optional<int> a, b;
    };
    struct Conditionals : Storage<Conditional>
    {
    };
    struct Siblings
    {
        Conditionals cs;
        int n = 0;
    };
    template <typename V>
    class ObjectStore
    {
        std::map<std::string, V> data;

    public:
        auto begin() const { return data.begin(); }
        auto end() const { return data.end(); }
        auto size() const { return data.size(); }
        template <typename... A>
        auto emplace(A&&... args)
        {
            return data.emplace(std::forward<A>(args)...);
        }
    };
    enum class Alternative
    {
        first,
        second
    };
    struct ObjectViews : ObjectStore<std::string_view>
    {
    };
    struct ObjectCopy
    {
        std::string words;
    };
    struct PatternCopy
    {
        std::string words;
    };
}  // namespace read_graph_cases

template <typename K, typename V>
inline constexpr auto yyjson::annotations<read_graph_cases::Extra<K, V>> =
    yyjson::annotate(yyjson::field("entries", yyjson::extra_keys));
template <typename K, typename V>
inline constexpr auto yyjson::annotations<read_graph_cases::Pattern<K, V>> =
    yyjson::annotate(yyjson::field("entries", yyjson::pattern_properties("^[ab]$")));
template <>
inline constexpr auto yyjson::annotations<read_graph_cases::Constant> =
    yyjson::annotate(yyjson::field("v", yyjson::const_(yyjson::json_text(R"({"x":1})"))));
template <>
inline constexpr auto yyjson::annotations<read_graph_cases::Conditional> =
    yyjson::annotate(yyjson::one_of(yyjson::required("a"), yyjson::required("b")));
template <>
struct yyjson::caster<read_graph_cases::Key>
{
    static read_graph_cases::Key from_json(int) { return read_graph_cases::Key("permanent"); }
};
template <>
struct yyjson::caster<read_graph_cases::Bad>
{
    static read_graph_cases::Bad from_json(int, int);
};
template <>
struct yyjson::caster<read_graph_cases::Copied>
{
    static read_graph_cases::Copied from_json(const read_graph_cases::Extra<std::string, std::string_view>& src)
    {
        return {std::string(src.entries.at("a")) + "," + std::string(src.entries.at("b"))};
    }
};
template <>
struct yyjson::caster<read_graph_cases::ObjectCopy>
{
    static read_graph_cases::ObjectCopy from_json(const read_graph_cases::ObjectViews& src)
    {
        auto it = src.begin();
        const auto first = std::string(it->second);
        return {first + "," + std::string((++it)->second)};
    }
};
template <>
struct yyjson::caster<read_graph_cases::PatternCopy>
{
    static read_graph_cases::PatternCopy from_json(const read_graph_cases::Pattern<std::string, std::string_view>& src)
    {
        return {std::string(src.entries.at("a")) + "," + std::string(src.entries.at("b"))};
    }
};
template <>
struct yyjson::caster<std::pair<int, read_graph_cases::Alternative>>
{
    static std::pair<int, read_graph_cases::Alternative> from_json(read_graph_cases::Choice c)
    {
        return {7, static_cast<read_graph_cases::Alternative>(c.index())};
    }
};

TEST(ReadGraph, ResultAndSource)
{
    using namespace read_graph_cases;
    EXPECT_FALSE((yyjson::readable<Extra<std::string_view, int>>));
    EXPECT_FALSE((yyjson::readable<Pattern<std::string_view, int>>));
    EXPECT_FALSE((yyjson::readable<Pattern<std::string, const char*>>));
    EXPECT_FALSE((yyjson::readable<Extra<Key, int>>));
    EXPECT_TRUE((yyjson::readable<Extra<std::string, Key>>));
    EXPECT_TRUE(yyjson::readable<Copied>);
    EXPECT_TRUE(yyjson::detail::borrows_strings<Strings>);
    const auto text = R"({"a":"\u0041","b":"\u0042"})";
    EXPECT_EQ(yyjson::read(text).cast<Copied>().words, "A,B");
    EXPECT_EQ(yyjson::read<Copied>(text).words, "A,B");
}

TEST(ReadGraph, OneOfUsesCallerPolicies)
{
    using namespace read_graph_cases;
    using Objects = Pattern<std::string, Choice>;
    using NestedObjects = yyjson::one_of_variant<Objects, int>;
    const auto object = yyjson::read(R"({"a":{}})");
    EXPECT_EQ(object.cast<Objects>().entries.at("a").index(), 0u);
    EXPECT_EQ(std::get<0>(object.cast<NestedObjects>()).entries.at("a").index(), 0u);
    using NestedRows = yyjson::one_of_variant<Rows, int>;
    const auto array = yyjson::read("[{}]");
    EXPECT_EQ(array.cast<Rows>().begin()->index(), 0u);
    EXPECT_EQ(std::get<0>(array.cast<NestedRows>()).begin()->index(), 0u);
    EXPECT_TRUE(yyjson::detail::absence_sensitive<Rows>);
}

TEST(ReadGraph, RejectsUnusableAnnotatedValueCaster)
{
    using namespace read_graph_cases;
    EXPECT_FALSE((yyjson::detail::reads_with_usable_from_json<Extra<std::string, Bad>>));
}

TEST(ReadGraph, ElementNeedsOriginalJson)
{
    using namespace read_graph_cases;
    EXPECT_TRUE(yyjson::detail::compares_json_values<Constants>);
    EXPECT_THROW((void)yyjson::read<Constants>(R"([{"v":{"x":1,"z":2}}])"), yyjson::bad_cast);
    EXPECT_TRUE(yyjson::detail::checks_merged_json<Conditionals>);
}

TEST(ReadGraph, ObjectBuildsPairAndArrayCastsMutablePair)
{
    using namespace read_graph_cases;
    const auto text = R"({"a":"\u0041","b":"\u0042"})";
    EXPECT_EQ(yyjson::read(text).cast<ObjectCopy>().words, "A,B");
    EXPECT_EQ(yyjson::read<ObjectCopy>(text).words, "A,B");
    using Map = std::map<int, Alternative>;
    using V = yyjson::one_of_variant<Map, int>;
    const auto doc = yyjson::read("[{}]");
    EXPECT_EQ(doc.cast<Map>().at(7), Alternative::first);
    EXPECT_EQ(std::get<0>(doc.cast<V>()).at(7), Alternative::first);
}

TEST(ReadGraph, PatternTranslatorCopiesEachValue)
{
    using namespace read_graph_cases;
    const auto check = [](const char* json, yyjson::ReadFlag flag) {
        EXPECT_EQ(yyjson::read<PatternCopy>(json, flag).words, "A,B");
        PatternCopy result{"old"};
        yyjson::read_into(json, result, flag);
        EXPECT_EQ(result.words, "A,B");
        result.words = "old";
        yyjson::merge_into(json, result, flag);
        EXPECT_EQ(result.words, "A,B");
    };
    check(R"({"a":"\u0041","b":"\u0042"})", yyjson::ReadFlag::NoFlag);
    check(R"(/* use DOM */ {"a":"\u0041","b":"\u0042"})", yyjson::ReadFlag::AllowComments);
}

TEST(ReadGraph, MergeChecksRetainedSibling)
{
    using namespace read_graph_cases;
    Siblings value;
    value.cs.push_back({1, 2});
    try
    {
        yyjson::merge_into(R"({"n":1})", value);
        FAIL() << "merge accepted an element that matches two alternatives";
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/cs/0");
    }
}

namespace read_graph_cases
{
    struct AssignedMap
    {
        std::map<Key, int> entries;
    };
    struct HasAssignedMap
    {
        AssignedMap inner;
    };
}

template <>
inline constexpr auto yyjson::annotations<read_graph_cases::AssignedMap> =
    yyjson::annotate(yyjson::field("entries", yyjson::extra_keys));

template <>
struct yyjson::caster<read_graph_cases::AssignedMap> final
{
    static void from_json(read_graph_cases::AssignedMap& t, const yyjson::reader::const_value_ref& value)
    {
        t.entries.emplace(read_graph_cases::Key("static"), value.cast<int>());
    }
};

TEST(ReadGraph, AssignedMapFieldUsesItsCaster)
{
    using namespace read_graph_cases;
    static_assert(yyjson::readable<HasAssignedMap>);
    const auto doc = yyjson::read(R"({"document key":42})");
    const auto whole = doc.cast<AssignedMap>();
    ASSERT_EQ(whole.entries.size(), 1u);
    EXPECT_EQ(whole.entries.begin()->first.data(), doc.as_object()->begin()->first.data());
    constexpr auto text = R"({"inner":123})";
    const auto key = Key("static");
    EXPECT_EQ(yyjson::read<HasAssignedMap>(text).inner.entries.at(key), 123);
    EXPECT_EQ(yyjson::read(text).cast<HasAssignedMap>().inner.entries.at(key), 123);
    HasAssignedMap updated;
    yyjson::read_into(text, updated);
    EXPECT_EQ(updated.inner.entries.at(key), 123);
    updated = {};
    yyjson::merge_into(text, updated);
    EXPECT_EQ(updated.inner.entries.at(key), 123);
}

// NOLINTEND
