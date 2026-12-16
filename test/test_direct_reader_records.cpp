#include "test_direct_reader_deferred.hpp"

// NOLINTBEGIN

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
// a set that a caster of its own makes from null too
struct NullSetLess : std::less<int>
{
};
using null_set_pointer = std::shared_ptr<std::set<int, NullSetLess>>;
template <>
struct yyjson::caster<null_set_pointer>
{
    static null_set_pointer from_json(const std::optional<std::vector<int>>& v)
    {
        using set = std::set<int, NullSetLess>;
        return std::make_shared<set>(v ? set(v->begin(), v->end()) : set{1, 2});
    }
    static std::vector<int> to_json(const null_set_pointer& v)
    {
        return v ? std::vector<int>(v->begin(), v->end()) : std::vector<int>();
    }
};
struct RecordedNullVariant
{
    std::variant<null_set_pointer, int> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedNullVariant> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedNullCondition
{
    null_set_pointer s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedNullCondition> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct RecordedAdjacent
{
    std::variant<std::set<int>, int> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedAdjacent> =
    yyjson::annotate(yyjson::field("s", yyjson::adjacent_tag("t", {"set", "int"})),
                     yyjson::if_then_else(yyjson::if_(yyjson::property("s", yyjson::min_items(2))),
                                          yyjson::then(yyjson::required("k"))));
struct RecordedIndirect
{
    yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set<int>{1, 2}};
};
template <>
inline constexpr auto yyjson::annotations<RecordedIndirect> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedPointer
{
    std::shared_ptr<std::set<int>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedPointer> = yyjson::annotate(yyjson::field("s", yyjson::min_items(2)));
struct RecordedDuplicate
{
    std::optional<std::set<int>> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedDuplicate> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct RecordedDuplicateVariant
{
    std::optional<std::variant<std::set<int>, int>> s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedDuplicateVariant> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
struct NullOptionalLess : std::less<int>
{
};
using null_optional = std::optional<std::variant<std::set<int, NullOptionalLess>, int>>;
template <>
struct yyjson::caster<null_optional>
{
    static null_optional from_json(const std::optional<std::vector<int>>& v)
    {
        using set = std::set<int, NullOptionalLess>;
        return null_optional(std::in_place, v ? set(v->begin(), v->end()) : set{1, 2});
    }
    static std::vector<int> to_json(const null_optional&) { return {}; }
};
struct RecordedUserOptional
{
    null_optional s;
    std::optional<int> k;
};
template <>
inline constexpr auto yyjson::annotations<RecordedUserOptional> = yyjson::annotate(yyjson::if_then_else(
    yyjson::if_(yyjson::property("s", yyjson::min_items(2))), yyjson::then(yyjson::required("k"))));
using null_set_variant = yyjson::indirect<std::variant<null_set_pointer, int>>;
struct RecordedElements
{
    std::vector<null_set_variant> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedElements> =
    yyjson::annotate(yyjson::field("s", yyjson::items(yyjson::min_items(2))));
struct RecordedValues
{
    std::map<std::string, null_set_variant> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedValues> =
    yyjson::annotate(yyjson::field("s", yyjson::additional_properties(yyjson::min_items(2))));
struct RecordedOptionalElements
{
    std::vector<std::optional<null_set_pointer>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedOptionalElements> =
    yyjson::annotate(yyjson::field("s", yyjson::items(yyjson::min_items(2))));
struct RecordedPosition
{
    std::variant<null_set_pointer, int> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
struct RecordedIndirectPosition
{
    yyjson::indirect<std::optional<std::set<int>>> s{std::in_place, std::set<int>{1, 2}};
};
template <>
inline constexpr auto yyjson::annotations<RecordedIndirectPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));
struct RecordedEmptyVariant
{
    std::variant<std::monostate, std::set<int>> s;
    std::variant<std::shared_ptr<std::set<int>>, int> p;
};
template <>
inline constexpr auto yyjson::annotations<RecordedEmptyVariant> =
    yyjson::annotate(yyjson::field("s", yyjson::min_items(2)), yyjson::field("p", yyjson::min_items(2)));
struct RecordedEmptyPosition
{
    std::variant<std::monostate, std::set<int>> s;
};
template <>
inline constexpr auto yyjson::annotations<RecordedEmptyPosition> =
    yyjson::annotate(yyjson::as_array, yyjson::field("s", yyjson::min_items(2)));

TEST(DirectReader, RecordsLeftToDocuments)
{
    // a value made from null has no record of an array, and a value with an adjacent tag has none either
    expect_deferred_alternative<RecordedNullVariant>(R"({"s":null})", 0);
    expect_deferred_alternative<RecordedNullCondition>(R"({"s":null})", 1);
    // `yyjson::one_of_variant` reads it with the policies of counting, which a later test checks
    EXPECT_EQ(expect_direct_read<RecordedIndirect>(R"({"s":null})"), !reads_directly);
    EXPECT_EQ((expect_direct_read<std::variant<RecordedIndirect, DeferredOpen>>(R"({"s":null})")), !reads_directly);
    EXPECT_EQ((yyjson::read<std::variant<RecordedIndirect, DeferredOpen>>(R"({"s":null})").index()), 0);
    expect_deferred_alternative<RecordedAdjacent>(R"({"t":"set","s":[1,2]})", 1);
    expect_deferred_alternative<RecordedAdjacent>(R"({"s":[1,2],"t":"set"})", 1);
    expect_deferred_alternative<RecordedAdjacent>(R"({"t":"set","s":[1,2],"k":1})", 0);
    expect_deferred_alternative<RecordedAdjacent>(R"({"s":[1],"t":"set"})", 0);
    EXPECT_EQ(*std::get<0>(yyjson::read<RecordedNullVariant>(R"({"s":null})").s), (std::set<int, NullSetLess>{1, 2}));
    EXPECT_EQ(**yyjson::read<RecordedIndirect>(R"({"s":null})").s, (std::set<int>{1, 2}));
    expect_deferred_alternative<RecordedUserOptional>(R"({"s":null})", 1);
    expect_deferred_alternative<RecordedElements>(R"({"s":[null]})", 0);
    expect_deferred_alternative<RecordedValues>(R"({"s":{"a":null}})", 0);
    expect_deferred_alternative<RecordedPosition>("[null]", 0);
    expect_deferred_alternative<RecordedIndirectPosition>("[null]", 0);
    EXPECT_EQ((yyjson::read<std::variant<RecordedOptionalElements, DeferredOpen>>(R"({"s":[null]})").index()), 0);

    // the document checks the conditions against the first member of a key
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1],"s":[1,2]})", 0);
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1,2],"s":[1]})", 1);
    expect_deferred_alternative<RecordedDuplicate>(R"({"s":[1,2],"s":null})", 1);
    expect_deferred_alternative<RecordedDuplicateVariant>(R"({"s":[1],"s":[1,2]})", 0);
    expect_deferred_alternative<RecordedDuplicateVariant>(R"({"s":[1,2],"s":null})", 1);

    // the reader still reads a null that leaves the field without a value, and the values that are not null
    EXPECT_TRUE(expect_direct_read<RecordedPointer>(R"({"s":null})"));
    EXPECT_TRUE(expect_direct_read<RecordedPointer>(R"({"s":[1,2]})"));
    EXPECT_TRUE((expect_direct_read<std::variant<RecordedPointer, DeferredOpen>>(R"({"s":[1]})")));
    EXPECT_FALSE(expect_direct_read<RecordedNullVariant>(R"({"s":[1,2]})"));
    EXPECT_TRUE(expect_direct_read<RecordedIndirect>(R"({"s":[3,4]})"));
    EXPECT_TRUE(expect_direct_read<RecordedDuplicate>(R"({"s":null,"k":1})"));
    EXPECT_TRUE((expect_direct_read<std::variant<RecordedDuplicate, DeferredOpen>>(R"({"s":[1,2]})")));
    EXPECT_TRUE(expect_direct_read<RecordedDuplicate>(R"({"s":[1,2],"k":1})"));
    // the caster of `null_set_pointer` leaves its variants to the document
    EXPECT_FALSE(expect_direct_read<RecordedElements>(R"({"s":[[1,2],3]})"));
    EXPECT_FALSE(expect_direct_read<RecordedPosition>("[[1,2]]"));
    EXPECT_TRUE(expect_direct_read<RecordedEmptyVariant>(R"({"s":null,"p":null})"));
    EXPECT_TRUE(expect_direct_read<RecordedEmptyPosition>("[null]"));
}

// an exception of the program, which a variant would throw from an alternative that the document does not try
struct ProgramThrows
{
    int v = 0;
    bool operator==(const ProgramThrows&) const = default;
};
template <>
struct yyjson::caster<ProgramThrows>
{
    static ProgramThrows from_json(int) { throw std::runtime_error("thrown by the caster"); }
    static int to_json(const ProgramThrows& t) { return t.v; }
};
inline bool program_check(int) { throw std::runtime_error("thrown by the check"); }
struct ProgramInt
{
    int x = 0;
};
struct ProgramText
{
    std::string x;
};
// a caster reads a value of the map of extra keys, and a predicate the first field
struct ProgramExtra
{
    int x = 0;
    std::map<std::string, ProgramThrows> extra;
};
template <>
inline constexpr auto yyjson::annotations<ProgramExtra> = yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));
struct ProgramChecked
{
    int y = 0;
    int x = 0;
};
template <>
inline constexpr auto yyjson::annotations<ProgramChecked> =
    yyjson::annotate(yyjson::field("y", yyjson::satisfies<program_check>));
struct ProgramFirst
{
    ProgramThrows y;
    int x = 0;
};
// a predicate of the values of the extra keys, a type that a field must match, and a range that hides its elements
struct ProgramExtraChecked
{
    int x = 0;
    std::map<std::string, int> extra;
};
template <>
inline constexpr auto yyjson::annotations<ProgramExtraChecked> = yyjson::annotate(
    yyjson::field("extra", yyjson::extra_keys, yyjson::additional_properties(yyjson::satisfies<program_check>)));
struct ProgramMatched
{
    yyjson::value y;
    int x = 0;
};
template <>
inline constexpr auto yyjson::annotations<ProgramMatched> =
    yyjson::annotate(yyjson::field("y", yyjson::matches<ProgramThrows>));
class ProgramBag
{
    std::vector<ProgramThrows> v_;

public:
    using value_type = ProgramThrows;
    auto begin() const { return v_.begin(); }
    auto end() const { return v_.end(); }
    void push_back(ProgramThrows t) { v_.push_back(t); }
};
struct ProgramBagged
{
    ProgramBag y;
    int x = 0;
};
struct ProgramWider
{
    int y = 0;
    int x = 0;
    int z = 0;
};

namespace
{
    // the index that a read gives, or what it throws
    template <typename F>
    std::string program_outcome(F&& read)
    {
        try
        {
            const auto v = read();
            if constexpr (requires { v.index(); })
                return std::to_string(v.index());
            else
                return std::to_string(v.size()) + ":" + std::to_string(v[0].index());
        }
        catch (const std::exception& e)
        {
            return e.what();
        }
    }
    template <typename T>
    void expect_program_outcome(std::string_view json, std::string_view expected)
    {
        EXPECT_EQ(program_outcome([&] { return yyjson::read(json).template cast<T>(); }), expected) << json;
        EXPECT_EQ(program_outcome([&] { return yyjson::read<T>(json); }), expected) << json;
    }
}  // namespace

TEST(DirectReader, VariantsThatCallTheProgram)
{
    // the document sees that "x" is not a number before it calls the caster or the predicate
    const auto text = R"({"y":0,"x":"ok"})";
    expect_program_outcome<std::variant<ProgramInt, ProgramExtra, ProgramText>>(text, "2");
    expect_program_outcome<std::variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramChecked, ProgramText>>(text, "1");
    expect_program_outcome<yyjson::one_of_variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<yyjson::any_of_variant<ProgramExtra, ProgramText>>(text, "1");
    expect_program_outcome<std::vector<std::variant<ProgramExtra, ProgramText>>>(R"([{"y":0,"x":"ok"}])", "1:1");
    expect_program_outcome<std::variant<std::vector<ProgramExtra>, std::vector<ProgramText>>>(R"([{"y":0,"x":"ok"}])",
                                                                                              "1");
    expect_program_outcome<std::variant<ProgramExtraChecked, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramMatched, ProgramText>>(text, "1");
    expect_program_outcome<std::variant<ProgramBagged, ProgramText>>(R"({"y":[0],"x":"ok"})", "1");
    EXPECT_FALSE((expect_direct_read<std::variant<ProgramExtra, ProgramText>>(text)));
    // the document ranks the alternative with more keys first
    const auto wider = R"({"y":0,"x":1,"z":2})";
    expect_program_outcome<std::variant<ProgramFirst, ProgramWider>>(wider, "1");
    expect_program_outcome<yyjson::any_of_variant<ProgramFirst, ProgramWider>>(wider, "1");
    // an alternative that the document tries throws on both paths
    expect_program_outcome<std::variant<ProgramExtra, ProgramText>>(R"({"y":0,"x":1})", "thrown by the caster");
    expect_program_outcome<std::variant<ProgramFirst, ProgramWider>>(R"({"y":0,"x":1})", "thrown by the caster");
    struct Holder
    {
        int id;
        std::variant<ProgramFirst, ProgramWider> choice;
    };
    const auto ranked = R"({"id":1,"choice":{"y":0,"x":1,"z":2}})";
    EXPECT_EQ(yyjson::read<Holder>(ranked).choice.index(), 1u);
    EXPECT_THROW((void)yyjson::read<Holder>(R"({"id":1,"choice":{"y":0,"x":1}})"), std::runtime_error);
    EXPECT_THROW((void)yyjson::read<Holder>(R"({"id":1,"choice":{"y":0,"x":1},"bad":})"), yyjson::read_error);
    EXPECT_THROW(
        (void)yyjson::read<Holder>(R"({"id":1,"other":0,"choice":{"y":0,"x":1}})", yyjson::reject_unknown_keys),
        yyjson::bad_cast);
    // a variant that calls no code of the program is still read without a document
    EXPECT_TRUE((expect_direct_read<std::variant<ProgramInt, ProgramText>>(text)));
    EXPECT_TRUE((expect_direct_read<std::variant<ProgramInt, ProgramWider>>(wider)));
}

#endif

// NOLINTEND
