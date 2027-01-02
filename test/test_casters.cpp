#include "test_common.hpp"

// NOLINTBEGIN

// Types with a translator `from_json`, which takes a C++ value.  Each of them is also an aggregate that the
// default caster would read from an object.
struct Rgb
{
    int r = 0, g = 0, b = 0;
    bool operator==(const Rgb&) const = default;
};
struct Polyline
{
    std::vector<ReadPoint> points;
};
struct Meters
{
    double value = 0;
};
struct BothForms
{
    int value = 0;
    int via = 0;
};
struct TakesLvalue
{
    std::string name;
};
struct SameFormTwice
{
    int a = 0;
};
struct ConstrainedTemplate
{
    int a = 0;
};
struct TakesTwoParameters
{
    int a = 0;
};
struct TemplateJsonForm
{
    int a = 0;
};
struct WithJsonForm
{
    int a = 0;
};
struct WithMutableJsonForm
{
    int a = 0;
};
// strings read by the casters that take the value of one DOM API, as alternatives of variants
struct ReaderString
{
    std::string s;
    bool operator==(const ReaderString&) const = default;
};
struct MutableString
{
    std::string s;
    bool operator==(const MutableString&) const = default;
};
// a range and a map that such a caster reads in place of their elements and values
struct MutableRange : std::vector<int>
{
};
struct MutableMap : std::map<std::string, int>
{
};
// read by the casters that take the value of one DOM API, which return the value or fill it in place
struct FromReaderValue
{
    int x = 0;
    bool operator==(const FromReaderValue&) const = default;
};
struct FromMutableValue
{
    int x = 0;
    bool operator==(const FromMutableValue&) const = default;
};
struct IntoReaderValue
{
    int x = 0;
    bool operator==(const IntoReaderValue&) const = default;
};
struct IntoMutableValue
{
    int x = 0;
    bool operator==(const IntoMutableValue&) const = default;
};
struct BothDomApis
{
    FromReaderValue a;
    FromMutableValue b;
    IntoReaderValue c;
    IntoMutableValue d;
    bool operator==(const BothDomApis&) const = default;
};
struct Theme
{
    Rgb accent;
};
struct Painted
{
    Rgb color;
    std::optional<Rgb> border;
    Meters width;
    BothForms both;
    std::vector<Rgb> palette;
};

template <>
struct yyjson::caster<Rgb>
{
    // "#rrggbb"
    static Rgb from_json(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#') throw std::invalid_argument("not a color");
        const auto byte = [&](std::size_t i) { return std::stoi(std::string(hex.substr(i, 2)), nullptr, 16); };
        return {byte(1), byte(3), byte(5)};
    }
    template <typename... Ts>
    static std::string to_json(const Rgb& c, Ts...)
    {
        return std::format("#{:02x}{:02x}{:02x}", c.r, c.g, c.b);
    }
};
template <>
struct yyjson::caster<Polyline>
{
    static Polyline from_json(std::vector<std::array<double, 2>>&& points)
    {
        auto result = Polyline();
        for (const auto& [x, y] : points) result.points.push_back({static_cast<int>(x), static_cast<int>(y)});
        return result;
    }
    template <typename... Ts>
    static auto to_json(const Polyline& p, Ts...)
    {
        auto result = std::vector<std::array<double, 2>>();
        for (const auto& [x, y] : p.points) result.push_back({static_cast<double>(x), static_cast<double>(y)});
        return result;
    }
};
template <>
struct yyjson::caster<Meters>
{
    static void from_json(Meters& m, double v) noexcept { m.value = v; }
    template <typename... Ts>
    static double to_json(const Meters& m, Ts...)
    {
        return m.value;
    }
};
template <>
struct yyjson::caster<BothForms>
{
    static BothForms from_json(int v) noexcept { return {v, 1}; }
    static void from_json(BothForms& b, const int& v) { b = {v, 2}; }
    template <typename... Ts>
    static int to_json(const BothForms& b, Ts...)
    {
        return b.value * 10 + b.via;
    }
};
template <>
struct yyjson::caster<TakesLvalue>
{
    static TakesLvalue from_json(std::string& s) { return {std::move(s)}; }
    template <typename... Ts>
    static const std::string& to_json(const TakesLvalue& t, Ts...)
    {
        return t.name;
    }
};
template <>
struct yyjson::caster<SameFormTwice>
{
    // two functions of the same form leave the caster without a translator, which cannot be read then
    static SameFormTwice from_json(int) { return {-1}; }
    static SameFormTwice from_json(double) { return {-2}; }
};
template <>
struct yyjson::caster<ConstrainedTemplate>
{
    template <std::integral U>
    static ConstrainedTemplate from_json(U u)
    {
        return {static_cast<int>(u)};
    }
};
template <>
struct yyjson::caster<TakesTwoParameters>
{
    static TakesTwoParameters from_json(int a, int b) { return {a + b}; }
};
template <>
struct yyjson::caster<TemplateJsonForm>
{
    // a template that accepts a JSON value is the form that takes one
    template <typename Json>
    static TemplateJsonForm from_json(const Json& json)
    {
        return {json.template cast<int>() + 200};
    }
};
template <>
struct yyjson::caster<WithJsonForm>
{
    static WithJsonForm from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<int>() + 100}; }
    static WithJsonForm from_json(int) { return {-1}; }
    template <typename... Ts>
    static int to_json(const WithJsonForm& w, Ts...)
    {
        return w.a;
    }
};
template <>
struct yyjson::caster<WithMutableJsonForm>
{
    static WithMutableJsonForm from_json(const yyjson::writer::const_value_ref& v) { return {v.cast<int>() + 300}; }
};
template <>
struct yyjson::caster<ReaderString>
{
    static ReaderString from_json(const yyjson::reader::const_value_ref& v) { return {v.cast<std::string>()}; }
};
template <>
struct yyjson::caster<MutableString>
{
    static MutableString from_json(const yyjson::writer::const_value_ref& v) { return {v.cast<std::string>()}; }
};
template <>
struct yyjson::caster<MutableRange>
{
    static MutableRange from_json(const yyjson::writer::const_value_ref& v)
    {
        if (!v.is_array()) throw yyjson::bad_cast("not an array");
        auto result = MutableRange();
        result.push_back(7);
        return result;
    }
};
template <>
struct yyjson::caster<MutableMap>
{
    static MutableMap from_json(const yyjson::writer::const_value_ref& v)
    {
        if (!v.is_object()) throw yyjson::bad_cast("not an object");
        auto result = MutableMap();
        result.emplace("k", 7);
        return result;
    }
};
template <>
struct yyjson::caster<FromReaderValue>
{
    static FromReaderValue from_json(const yyjson::reader::const_value_ref& v)
    {
        return {(*v.as_object())["x"].cast<int>() + 100};
    }
};
template <>
struct yyjson::caster<FromMutableValue>
{
    static FromMutableValue from_json(const yyjson::writer::const_value_ref& v)
    {
        return {(*v.as_object())["x"].cast<int>() + 300};
    }
};
template <>
struct yyjson::caster<IntoReaderValue>
{
    static void from_json(IntoReaderValue& t, const yyjson::reader::const_value_ref& v)
    {
        t.x = (*v.as_object())["x"].cast<int>() + 100;
    }
};
template <>
struct yyjson::caster<IntoMutableValue>
{
    static void from_json(IntoMutableValue& t, const yyjson::writer::const_value_ref& v)
    {
        t.x = (*v.as_object())["x"].cast<int>() + 300;
    }
};
template <>
struct yyjson::caster<Theme>
{
    static Theme from_json(const Rgb& accent) { return {accent}; }
    template <typename... Ts>
    static const Rgb& to_json(const Theme& t, Ts...)
    {
        return t.accent;
    }
};

static_assert(yyjson::detail::from_json_translator<Rgb>::castable);
static_assert(yyjson::detail::from_json_translator<Meters>::castable);
static_assert(yyjson::detail::from_json_translator<Meters>::in_place);
static_assert(!yyjson::detail::from_json_translator<Rgb>::in_place);
static_assert(yyjson::detail::from_json_translator<BothForms>::returns &&
              yyjson::detail::from_json_translator<BothForms>::in_place);
static_assert(!yyjson::detail::from_json_translator<SameFormTwice>::returns);
static_assert(!yyjson::detail::from_json_translator<WithJsonForm>::castable);
static_assert(std::same_as<yyjson::detail::from_json_source<Polyline>, std::vector<std::array<double, 2>>>);
static_assert(std::same_as<yyjson::detail::from_json_in_place_source<BothForms>, int>);
static_assert(!yyjson::detail::from_json_translator<std::optional<int>>::castable);
static_assert(!yyjson::detail::from_json_translator<std::tuple<int>>::castable);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
static_assert(!yyjson::castable<yyjson::writer::const_value_ref, yyjson::json_view>);
#endif

TEST(Reader, TranslatorFromJson)
{
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    using yyjson::reader::detail::direct_reader;

    // read directly, without a document for each element
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<Rgb>>);
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<Polyline>>);
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<Painted>>);
#endif

    EXPECT_EQ(yyjson::read(R"("#10a0ff")").cast<Rgb>(), (Rgb{16, 160, 255}));
    EXPECT_EQ(yyjson::read<std::vector<Rgb>>(R"(["#10a0ff", "#\u0030\u00301122"])"),
              (std::vector<Rgb>{{16, 160, 255}, {0, 17, 34}}));
    // the default caster of the aggregate is no longer used
    EXPECT_THROW(yyjson::read(R"({"r":1,"g":2,"b":3})").cast<Rgb>(), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<std::vector<Rgb>>(R"([{"r":1,"g":2,"b":3}])"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<std::vector<Rgb>>(R"(["#1"])"), std::invalid_argument);

    const auto polyline = yyjson::read<std::vector<Polyline>>("[[[1,2],[3,4]],[]]");
    ASSERT_EQ(polyline.size(), 2);
    ASSERT_EQ(polyline[0].points.size(), 2);
    EXPECT_EQ(polyline[0].points[1].y, 4);

    EXPECT_EQ(yyjson::read("2.5").cast<Meters>().value, 2.5);
    EXPECT_EQ(yyjson::read<std::vector<Meters>>("[1, 2.5]")[1].value, 2.5);

    // a value takes the form that returns, and a field the form in place
    EXPECT_EQ(yyjson::read("[3]").cast<std::vector<BothForms>>()[0].via, 1);
    EXPECT_EQ(yyjson::read<std::vector<BothForms>>("[3]")[0].via, 1);
    const auto painted_json = R"({"color":"#000001","border":"#000002","width":3,"both":4,"palette":["#000005"]})";
    for (const auto& painted : {yyjson::read(painted_json).cast<Painted>(), yyjson::read<Painted>(painted_json)})
    {
        EXPECT_EQ(painted.color, (Rgb{0, 0, 1}));
        EXPECT_EQ(painted.border, (Rgb{0, 0, 2}));
        EXPECT_EQ(painted.width.value, 3);
        EXPECT_EQ(painted.both.value, 4);
        EXPECT_EQ(painted.both.via, 2);
        EXPECT_EQ(painted.palette, (std::vector<Rgb>{{0, 0, 5}}));
    }

    EXPECT_EQ(yyjson::read<std::vector<TakesLvalue>>(R"(["a string longer than the small string buffer"])")[0].name,
              "a string longer than the small string buffer");
    EXPECT_EQ(yyjson::read("1").cast<WithJsonForm>().a, 101);
    // a caster that takes the value of one DOM API is given a copy of the value of the other
    EXPECT_EQ(yyjson::value(yyjson::read("1")).cast<WithJsonForm>().a, 101);
    EXPECT_EQ(yyjson::read("1").cast<WithMutableJsonForm>().a, 301);
    EXPECT_EQ(yyjson::value(yyjson::read("1")).cast<WithMutableJsonForm>().a, 301);
    EXPECT_EQ(yyjson::read<WithMutableJsonForm>("1").a, 301);
    {
        const auto* json = R"({"a":{"x":1},"b":{"x":2},"c":{"x":3},"d":{"x":4}})";
        const auto expected = BothDomApis{{101}, {302}, {103}, {304}};
        EXPECT_EQ(yyjson::read(json).cast<BothDomApis>(), expected);
        EXPECT_EQ(yyjson::value(yyjson::read(json)).cast<BothDomApis>(), expected);
        EXPECT_EQ(yyjson::read<BothDomApis>(json), expected);
        auto into = BothDomApis();
        yyjson::read_into(json, into);
        EXPECT_EQ(into, expected);
    }
    {
        // a variant takes such a caster as an alternative that reads any value
        using mutable_or_int = std::variant<int, MutableString>;
        using reader_or_int = std::variant<int, ReaderString>;
        const auto* json = R"("a")";
        EXPECT_EQ(yyjson::read(json).cast<mutable_or_int>(), mutable_or_int(MutableString{"a"}));
        EXPECT_EQ(yyjson::value(yyjson::read(json)).cast<mutable_or_int>(), mutable_or_int(MutableString{"a"}));
        EXPECT_EQ(yyjson::read<mutable_or_int>(json), mutable_or_int(MutableString{"a"}));
        EXPECT_EQ(yyjson::read(json).cast<reader_or_int>(), reader_or_int(ReaderString{"a"}));
        EXPECT_EQ(yyjson::value(yyjson::read(json)).cast<reader_or_int>(), reader_or_int(ReaderString{"a"}));
        EXPECT_EQ(yyjson::read<reader_or_int>(json), reader_or_int(ReaderString{"a"}));
        EXPECT_EQ(yyjson::read<std::variant<MutableString>>(json), std::variant<MutableString>(MutableString{"a"}));
        EXPECT_EQ(yyjson::read<std::vector<mutable_or_int>>(R"([1,"b"])"),
                  (std::vector<mutable_or_int>{1, MutableString{"b"}}));
        EXPECT_EQ(yyjson::read(R"([1,"b"])").cast<std::vector<mutable_or_int>>(),
                  (std::vector<mutable_or_int>{1, MutableString{"b"}}));
        EXPECT_EQ(yyjson::value(yyjson::read(R"([1,"b"])")).cast<std::vector<reader_or_int>>(),
                  (std::vector<reader_or_int>{1, ReaderString{"b"}}));
        // such a caster of a range or a map reads values that the elements or the values cannot
        using range_or_strings = std::variant<MutableRange, std::vector<std::string>>;
        using map_or_strings = std::variant<MutableMap, std::map<std::string, std::string>>;
        EXPECT_EQ(yyjson::read<range_or_strings>(R"(["x"])").index(), 0);
        EXPECT_EQ(yyjson::read(R"(["x"])").cast<range_or_strings>().index(), 0);
        EXPECT_EQ(yyjson::read<map_or_strings>(R"({"a":"x"})").index(), 0);
        EXPECT_EQ(yyjson::read(R"({"a":"x"})").cast<map_or_strings>().index(), 0);
    }
    EXPECT_EQ(yyjson::read("1").cast<TemplateJsonForm>().a, 201);
    EXPECT_EQ(yyjson::read<std::vector<TemplateJsonForm>>("[1]")[0].a, 201);
    EXPECT_EQ(yyjson::read<std::vector<WithJsonForm>>("[1]")[0].a, 101);
    EXPECT_EQ(yyjson::read<std::vector<Theme>>(R"(["#000102"])")[0].accent, (Rgb{0, 1, 2}));

    using rgb_or_int = std::variant<int, Rgb>;
    EXPECT_EQ(yyjson::read<std::vector<rgb_or_int>>(R"([1, "#000003"])"), (std::vector<rgb_or_int>{1, Rgb{0, 0, 3}}));

    // texts that fail are left to the document by the reader without one, which has to give the same error
    for (const auto* json : {R"(["#10a0ff", "#\u0030\u00301122"])", "[]"})
    {
        EXPECT_TRUE(expect_direct_read<std::vector<Rgb>>(json)) << json;
        EXPECT_TRUE(expect_direct_read<std::vector<Theme>>(json)) << json;
    }
    // the caster of an alternative leaves the variant to the document, which an empty array does not read
    EXPECT_EQ(expect_direct_read<std::vector<rgb_or_int>>(R"(["#10a0ff", "#\u0030\u00301122"])"), !reads_directly);
    EXPECT_EQ(expect_direct_read<std::vector<rgb_or_int>>("[1]"), !reads_directly);
    EXPECT_TRUE(expect_direct_read<std::vector<rgb_or_int>>("[]"));
    for (const auto* json : {R"([{"r":1}])", "[1]"})
    {
        expect_direct_read<std::vector<Rgb>>(json);
        expect_direct_read<std::vector<Theme>>(json);
    }
    expect_direct_read<std::vector<rgb_or_int>>(R"([{"r":1}])");
    EXPECT_TRUE(expect_direct_read<std::vector<Polyline>>("[[[1,2],[3,4]],[]]"));
    expect_direct_read<std::vector<Polyline>>("[[[1,2,3]]]");
    expect_direct_read<std::vector<Polyline>>("[1]");
    EXPECT_TRUE(expect_direct_read<std::vector<Meters>>("[1, 2.5]"));
    EXPECT_TRUE(expect_direct_read<std::vector<BothForms>>("[1, 2.0]"));
    EXPECT_TRUE(expect_direct_read<std::vector<WithJsonForm>>("[1, 2.0]"));
    expect_direct_read<std::vector<BothForms>>("[1, 2.5]");
    expect_direct_read<std::vector<WithJsonForm>>("[1, 2.5]");
    expect_direct_read<std::vector<Meters>>(R"(["1"])");
    expect_direct_read<std::vector<BothForms>>(R"(["1"])");
    expect_direct_read<std::vector<WithJsonForm>>(R"(["1"])");
    for (const auto* json : {painted_json, R"({"border":null,"both":1.0})", "{}"})
    {
        EXPECT_TRUE(expect_direct_read<Painted>(json)) << json;
    }
    expect_direct_read<Painted>(R"({"width":"1"})");
    expect_direct_read<Painted>(R"({"both":1.5})");
}

// a translator of a C string, and a type that only a C string constructs
struct CName
{
    std::string s;
    bool operator==(const CName&) const = default;
};
struct CStringOnly
{
    std::string s;
    CStringOnly() = default;
    explicit CStringOnly(const char* p) : s(p) {}
    bool operator==(const CStringOnly&) const = default;
};
// translators whose sources hold more than one borrowed string
struct ViewPair
{
    std::string first;
    std::string second;
    bool operator==(const ViewPair&) const = default;
};
struct ViewList
{
    std::vector<std::string> items;
    bool operator==(const ViewList&) const = default;
};
struct ViewListInPlace
{
    std::vector<std::string> items;
    bool operator==(const ViewListInPlace&) const = default;
};
struct BorrowingFields
{
    CName name;
    CStringOnly only;
    ViewPair pair;
    ViewListInPlace in_place;
    bool operator==(const BorrowingFields&) const = default;
};
template <>
struct yyjson::caster<CName>
{
    static CName from_json(const char* p) { return {p}; }
};
template <>
struct yyjson::caster<ViewPair>
{
    static ViewPair from_json(std::pair<std::string_view, std::string_view> p)
    {
        return {std::string(p.first), std::string(p.second)};
    }
};
template <>
struct yyjson::caster<ViewList>
{
    static ViewList from_json(const std::vector<std::string_view>& v) { return {{v.begin(), v.end()}}; }
};
template <>
struct yyjson::caster<ViewListInPlace>
{
    static void from_json(ViewListInPlace& t, const std::vector<std::string_view>& v)
    {
        t.items.assign(v.begin(), v.end());
    }
};

static_assert(yyjson::detail::borrows_strings<std::vector<std::string_view>>);
static_assert(yyjson::detail::borrows_strings<std::pair<std::string_view, int>>);
static_assert(yyjson::detail::borrows_strings<std::vector<const char*>>);
static_assert(!yyjson::detail::borrows_strings<std::string_view>);
static_assert(!yyjson::detail::borrows_strings<const char*>);
static_assert(!yyjson::detail::borrows_strings<std::vector<std::string>>);

// what `yyjson::read<T>` cannot give: a view in the map of the extra keys, in a range that hides its container, and
// in a struct whose `final` caster only reads into a field
template <typename V>
struct ExtraBorrowed
{
    std::map<std::string, V> extra;
};
template <typename V>
inline constexpr auto yyjson::annotations<ExtraBorrowed<V>> = yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
class HiddenViews
{
    std::vector<yyjson::json_view> v_;

public:
    using value_type = yyjson::json_view;
    HiddenViews() = default;
    explicit HiddenViews(std::string) {}
    auto begin() const { return v_.begin(); }
    auto end() const { return v_.end(); }
    void push_back(yyjson::json_view v) { v_.push_back(v); }
};
class HiddenViewMap
{
    std::map<std::string, yyjson::json_view> m_;

public:
    using value_type = std::pair<const std::string, yyjson::json_view>;
    auto begin() const { return m_.begin(); }
    auto end() const { return m_.end(); }
    auto size() const { return m_.size(); }
    template <typename... Args>
    auto emplace(Args&&... args)
    {
        return m_.emplace(std::forward<Args>(args)...);
    }
};
struct FinalIntoViews
{
    std::map<std::string, std::vector<yyjson::json_view>> extra;
};
template <>
inline constexpr auto yyjson::annotations<FinalIntoViews> = yyjson::annotate(yyjson::field("extra", yyjson::extra_keys));
template <>
struct yyjson::caster<FinalIntoViews> final
{
    static void from_json(FinalIntoViews&, yyjson::reader::const_value_ref) {}
};
#endif
struct HoldsView
{
    std::string_view s;
};
struct HoldsCString
{
    std::vector<std::optional<const char*>> v;
};
// a caster that reads into the view, which it takes from a string that lives on
struct InternedView
{
    std::string_view s;
};
template <>
struct yyjson::caster<InternedView>
{
    static InternedView from_json(const std::string& s) { return {*interned().insert(s).first}; }
    static std::set<std::string>& interned()
    {
        static auto set = std::set<std::string>();
        return set;
    }
};
// a caster that only writes
struct WrittenView
{
    std::string_view s;
};
template <>
struct yyjson::caster<WrittenView>
{
    template <typename... Ts>
    static std::string_view to_json(const WrittenView& w, Ts...)
    {
        return w.s;
    }
};
static_assert(yyjson::detail::reads_borrowed_strings<std::string_view>);
static_assert(yyjson::detail::reads_borrowed_strings<const char*>);
static_assert(yyjson::detail::reads_borrowed_strings<std::map<std::string_view, int>>);
static_assert(yyjson::detail::reads_borrowed_strings<HoldsView>);
static_assert(yyjson::detail::reads_borrowed_strings<HoldsCString>);
static_assert(yyjson::detail::reads_borrowed_strings<std::vector<WrittenView>>);
static_assert(!yyjson::detail::reads_borrowed_strings<std::vector<InternedView>>);
static_assert(!yyjson::detail::reads_borrowed_strings<BorrowingFields>);
static_assert(!yyjson::detail::reads_borrowed_strings<std::map<std::string, std::vector<std::string>>>);
static_assert(yyjson::detail::caster_names_from_json<Rgb>);
static_assert(yyjson::detail::caster_names_from_json<SameFormTwice>);
// `read<T>` and `cast<T>` of these are compile errors
static_assert(yyjson::detail::from_json_unusable<SameFormTwice>);
static_assert(yyjson::detail::from_json_unusable<ConstrainedTemplate>);
static_assert(yyjson::detail::from_json_unusable<TakesTwoParameters>);
static_assert(!yyjson::detail::from_json_unusable<Rgb>);
static_assert(!yyjson::detail::from_json_unusable<Meters>);
static_assert(!yyjson::detail::from_json_unusable<BothForms>);
static_assert(!yyjson::detail::from_json_unusable<WithJsonForm>);
static_assert(!yyjson::detail::from_json_unusable<TemplateJsonForm>);
static_assert(!yyjson::detail::from_json_unusable<HoldsView>);
static_assert(!yyjson::detail::from_json_unusable<std::string>);
static_assert(!yyjson::detail::caster_names_from_json<WrittenView>);
static_assert(!yyjson::detail::caster_names_from_json<HoldsView>);
// `yyjson::readable` rejects what the static assertions of `read<T>` reject, which a document can still give
static_assert(yyjson::readable<std::vector<InternedView>>);
static_assert(yyjson::readable<const Rgb>);
static_assert(!yyjson::readable<Rgb&>);
static_assert(!yyjson::readable<HoldsView>);
static_assert(!yyjson::readable<HoldsCString>);
static_assert(!yyjson::readable<std::map<std::string_view, int>>);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
static_assert(!yyjson::readable<std::vector<yyjson::json_view>>);
#endif
static_assert(!yyjson::readable<std::vector<SameFormTwice>>);
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
static_assert(!yyjson::readable<ExtraBorrowed<std::vector<yyjson::json_view>>>);
static_assert(!yyjson::readable<HiddenViews>);
static_assert(!yyjson::readable<HiddenViewMap>);
static_assert(!yyjson::readable<FinalIntoViews>);
#endif
static_assert(!yyjson::readable<std::optional<TakesTwoParameters>>);
static_assert(!yyjson::readable<WrittenView>);
static_assert(yyjson::castable<yyjson::value, HoldsView>);
static_assert(yyjson::writable<HoldsView>);
static_assert(yyjson::writable<WrittenView>);

TEST(Reader, BorrowedTranslatorSources)
{
    // the strings of the text end with a quote, and the escaped ones are unescaped into one buffer
    const auto json = std::string_view(
        R"({"name":"a\"b","only":"c\u0064","pair":["e\n","f\t"],"in_place":["g\"","h\\","i"]})");
    const auto expected = BorrowingFields{{"a\"b"}, CStringOnly("cd"), {"e\n", "f\t"}, {{"g\"", "h\\", "i"}}};
    EXPECT_EQ(yyjson::read(json).cast<BorrowingFields>(), expected);
    EXPECT_EQ(yyjson::read<BorrowingFields>(json), expected);
    const auto names = std::string_view(R"(["ab","c\u0064",""])");
    EXPECT_EQ(yyjson::read<std::vector<CName>>(names), (std::vector<CName>{{"ab"}, {"cd"}, {""}}));
    EXPECT_EQ(yyjson::read<std::vector<CStringOnly>>(names),
              (std::vector<CStringOnly>{CStringOnly("ab"), CStringOnly("cd"), CStringOnly("")}));
    EXPECT_EQ(yyjson::read<std::vector<ViewList>>(R"([["a\n","b\t"],[],["c"]])"),
              (std::vector<ViewList>{{{"a\n", "b\t"}}, {}, {{"c"}}}));
    EXPECT_EQ(yyjson::read<std::vector<ViewPair>>(R"([["a\n","b\t"]])"), (std::vector<ViewPair>{{"a\n", "b\t"}}));
    const auto interned = yyjson::read<std::vector<InternedView>>(R"(["a string longer than the small buffer","b"])");
    EXPECT_EQ(interned[0].s, "a string longer than the small buffer");
    EXPECT_EQ(interned[1].s, "b");
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    using yyjson::reader::detail::direct_reader;
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<CName>>);
    static_assert(!direct_reader::reads_documents_in_loop<std::vector<CStringOnly>>);
    static_assert(direct_reader::reads_documents_in_loop<std::vector<ViewList>>);
    const auto read_directly = [](std::string_view text) {
        return direct_reader(text.data(), text.data() + text.size() - 1, yyjson::ReadFlag::NoFlag)
            .read_root<BorrowingFields>();
    };
    EXPECT_EQ(read_directly(json), expected);
#endif
}

struct RenamedRecord
{
    std::string context;
    std::string type;
    int id = 0;
    std::vector<int> list;
    bool operator==(const RenamedRecord&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<RenamedRecord> =
    yyjson::annotate(yyjson::field("context", yyjson::rename("@context")),
                     yyjson::field("type", yyjson::rename("a/b\"c, longer than 16")));

struct VisitableRenamed
{
    std::string context;
    std::string type;
    int id = 0;
    std::vector<int> list;
    bool operator==(const VisitableRenamed&) const = default;
};
VISITABLE_STRUCT(VisitableRenamed, (context, "@context"), (type, "a/b\"c, longer than 16"), id, list);

struct VisitableTraitRenamed
{
    std::string context;
    std::string type;
    int id = 0;
    std::vector<int> list;
    bool operator==(const VisitableTraitRenamed&) const = default;
};
// `yyjson::annotations` renaming a member that `VISITABLE_STRUCT` lists without a key, next to a pair
template <>
inline constexpr auto yyjson::annotations<VisitableTraitRenamed> =
    yyjson::annotate(yyjson::field("type", yyjson::rename("a/b\"c, longer than 16")));
VISITABLE_STRUCT(VisitableTraitRenamed, (context, "@context"), type, id, list);

struct SwappedKeys
{
    int a = 0;
    int b = 0;
    bool operator==(const SwappedKeys&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<SwappedKeys> =
    yyjson::annotate(yyjson::field("a", yyjson::rename("b")), yyjson::field("b", yyjson::rename("a")));

// `yyjson::annotations` listing the members in another order than they are declared
struct ReorderedRenamed
{
    int x = 0;
    int y = 0;
    bool operator==(const ReorderedRenamed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<ReorderedRenamed> =
    yyjson::annotate(yyjson::field("y", yyjson::rename("@y")), yyjson::field("x", yyjson::rename("@x")));

// A single field renamed
struct SingleRenamed
{
    int x = 0;
    int y = 0;
    bool operator==(const SingleRenamed&) const = default;
};
template <>
inline constexpr auto yyjson::annotations<SingleRenamed> = yyjson::annotate(yyjson::field("x", yyjson::rename("@x")));

struct VisitableSwappedKeys
{
    int a = 0;
    int b = 0;
    bool operator==(const VisitableSwappedKeys&) const = default;
};
VISITABLE_STRUCT(VisitableSwappedKeys, (a, "b"), (b, "a"));

struct HoldsRenamed
{
    RenamedRecord reflected;
    std::vector<VisitableRenamed> visitable;
    std::map<std::string, VisitableTraitRenamed> by_name;
    bool operator==(const HoldsRenamed&) const = default;
};

namespace
{
    using key_array = std::array<std::string_view, 2>;
    constexpr auto members_ab = key_array{"a", "b"};
    // The keys of the members `members`, which `VISITABLE_STRUCT` gives `keys` if `visitable`, after `annotations`.
    template <typename... As>
    consteval auto annotated_keys(const key_array& members, const key_array& keys, bool visitable,
                                  const As&... annotations)
    {
        auto builder = yyjson::detail::field_key_builder<2>{members, {keys}, visitable};
        for (std::size_t i = 0; i < 2; ++i) builder.renamed[i] = keys[i] != members[i];
        (builder.apply_annotation(annotations), ...);
        return builder.result();
    }
    template <typename... As>
    consteval auto annotated_keys(const As&... annotations)
    {
        return annotated_keys(members_ab, members_ab, false, annotations...);
    }
    using enum yyjson::detail::field_key_error;
    using yyjson::field, yyjson::rename, yyjson::skip;
    static_assert(annotated_keys(field("b", rename("x"))).keys == key_array{"a", "x"});
    static_assert(annotated_keys(field("c", rename("x"))).error == unknown_member);
    static_assert(annotated_keys(field("a", rename("x")), field("a", rename("y"))).error == renamed_twice);
    static_assert(annotated_keys(field("a", rename("x"), rename("y"))).error == renamed_twice);
    static_assert(annotated_keys(field("a", rename("b"))).error == duplicate_key);
    static_assert(annotated_keys(field("a", skip), field("a", skip)).error == skip_twice);
    static_assert(annotated_keys(field("a", skip, rename("x"))).error == skipped_with_setting);
    static_assert(annotated_keys(field("a", rename("x"), skip)).error == skipped_with_setting);
    static_assert(annotated_keys(field("a", yyjson::adjacent_tag("t", {"x"}), skip)).error == skipped_with_setting);
    static_assert(annotated_keys(field("a", yyjson::adjacent_tag("t", {"x"})),
                                 field("a", yyjson::adjacent_tag("u", {"x"})))
                      .error == adjacent_tag_twice);
    static_assert(annotated_keys(yyjson::internal_tag("t", {"x"})).error == not_a_struct_setting);
    // a skipped field has no key, which another field may take
    static_assert(annotated_keys(field("a", skip), field("b", rename("a"))).error == none);
    static_assert(annotated_keys(field("a", skip)).skipped == std::array{true, false});
    // `VISITABLE_STRUCT` leaves out a member instead of skipping it, and gives a key that is not given again
    static_assert(annotated_keys(members_ab, members_ab, true, field("a", skip)).error == skip_visitable);
    static_assert(annotated_keys(members_ab, key_array{"x", "b"}, true, field("a", rename("y"))).error ==
                  renamed_twice);
    static_assert(annotated_keys(members_ab, key_array{"x", "b"}, true, field("b", rename("y"))).keys ==
                  key_array{"x", "y"});
    static_assert(annotated_keys(members_ab, key_array{"b", "b"}, true).error == duplicate_key);
    // a `VISITABLE_STRUCT` listing a member twice compiles as before, unless it names keys
    static_assert(annotated_keys(key_array{"a", "a"}, key_array{"a", "a"}, true).error == none);
    static_assert(rename("k").key() == "k");

    // names found equal through a table of their hashes, among those selected
    constexpr auto all_names = [](std::size_t) { return true; };
    constexpr auto names = std::array<std::string_view, 5>{"x.y.Name1", "x.y.Name2", "", "x.y.Name10", "x.y.Name1"};
    static_assert(!yyjson::detail::distinct_names(names, all_names));
    static_assert(yyjson::detail::distinct_names(names, [](std::size_t i) { return i != 4; }));
    static_assert(!yyjson::detail::distinct_names(std::array<std::string_view, 2>{"", ""}, all_names));
    static_assert(yyjson::detail::distinct_names(std::array<std::string_view, 0>{}, all_names));
}  // namespace

TEST(Reader, FieldRename)
{
    static_assert(yyjson::detail::field_key<RenamedRecord, 0> == "@context");
    static_assert(yyjson::detail::field_key<RenamedRecord, 2> == "id");
    static_assert(yyjson::visit_struct<VisitableRenamed>::names[1] == "a/b\"c, longer than 16");
    static_assert(yyjson::visit_struct<VisitableTraitRenamed>::names[0] == "@context");

    const auto json = R"({"@context":"c","a/b\"c, longer than 16":"t","id":1,"list":[1,2],"context":"x","type":"y"})";
    const auto check = [&]<typename T>(std::type_identity<T>) {
        for (const auto& t : {yyjson::read(json).cast<T>(), yyjson::read<T>(json)})
        {
            EXPECT_EQ(t.context, "c");
            EXPECT_EQ(t.type, "t");
            EXPECT_EQ(t.id, 1);
            EXPECT_EQ(t.list, (std::vector<int>{1, 2}));
        }
        EXPECT_EQ(yyjson::read<T>(R"({"\u0040context":"c","a\/b\"c, longer than 16":"t"})").type, "t");
        EXPECT_TRUE(expect_direct_read<T>(json));
        EXPECT_TRUE(expect_direct_read<T>(R"({"\u0040context":"c","a\/b\"c, longer than 16":"t"})"));
        EXPECT_TRUE(expect_direct_read<T>(R"({"id":2,"@context":"c"})"));
        EXPECT_TRUE(expect_direct_read<std::vector<T>>(std::string("[") + json + "," + json + "]"));
        expect_direct_read<T>(R"({"@context":1})");
    };
    check(std::type_identity<RenamedRecord>{});
    check(std::type_identity<VisitableRenamed>{});
    check(std::type_identity<VisitableTraitRenamed>{});

    const auto* swapped = R"({"a":1,"b":2})";
    EXPECT_EQ(yyjson::read(swapped).cast<SwappedKeys>(), (SwappedKeys{2, 1}));
    EXPECT_EQ(yyjson::read<SwappedKeys>(swapped), (SwappedKeys{2, 1}));
    EXPECT_EQ(yyjson::read<VisitableSwappedKeys>(swapped), (VisitableSwappedKeys{2, 1}));
    EXPECT_TRUE(expect_direct_read<SwappedKeys>(swapped));
    EXPECT_TRUE(expect_direct_read<VisitableSwappedKeys>(swapped));

    const auto holds_json =
        std::string(R"({"reflected":)") + json + R"(,"visitable":[)" + json + R"(],"by_name":{"k":)" + json + "}}";
    EXPECT_TRUE(expect_direct_read<HoldsRenamed>(holds_json));
    EXPECT_EQ(yyjson::read<HoldsRenamed>(holds_json).by_name.at("k").type, "t");
}

TEST(Writer, FieldRename)
{
    const auto expected = R"({"@context":"c","a/b\"c, longer than 16":"t","id":1,"list":[1,2]})";
    const auto check = [&]<typename T>(const T& t) {
        EXPECT_EQ(std::string(yyjson::value(t).write()), expected);
        EXPECT_EQ(std::string(yyjson::object(t).write()), expected);
        EXPECT_EQ(std::string(yyjson::object(T(t)).write()), expected);
        EXPECT_EQ(std::string(yyjson::write(t)), expected);
        EXPECT_EQ(std::string(yyjson::write(t, yyjson::WriteFlag::EscapeSlashes)),
                  R"({"@context":"c","a\/b\"c, longer than 16":"t","id":1,"list":[1,2]})");
        expect_direct_write(t);
        expect_direct_write(std::vector<T>{t, t});
        EXPECT_EQ(yyjson::read<T>(std::string(yyjson::write(t))), t);
    };
    check(RenamedRecord{"c", "t", 1, {1, 2}});
    check(VisitableRenamed{"c", "t", 1, {1, 2}});
    check(VisitableTraitRenamed{"c", "t", 1, {1, 2}});

    EXPECT_EQ(std::string(yyjson::write(SwappedKeys{1, 2})), R"({"b":1,"a":2})");
    EXPECT_EQ(std::string(yyjson::value(SwappedKeys{1, 2}).write()), R"({"b":1,"a":2})");
    EXPECT_EQ(std::string(yyjson::write(VisitableSwappedKeys{1, 2})), R"({"b":1,"a":2})");
    EXPECT_EQ(std::string(yyjson::write(ReorderedRenamed{1, 2})), R"({"@x":1,"@y":2})");
    EXPECT_EQ(yyjson::read<ReorderedRenamed>(R"({"@y":2,"@x":1,"x":3})"), (ReorderedRenamed{1, 2}));
    EXPECT_EQ(yyjson::read(R"({"@y":2,"@x":1,"x":3})").cast<ReorderedRenamed>(), (ReorderedRenamed{1, 2}));
    EXPECT_EQ(std::string(yyjson::write(SingleRenamed{1, 2})), R"({"@x":1,"y":2})");
    EXPECT_EQ(std::string(yyjson::value(SingleRenamed{1, 2}).write()), R"({"@x":1,"y":2})");
    EXPECT_EQ(yyjson::read<SingleRenamed>(R"({"y":2,"@x":1,"x":3})"), (SingleRenamed{1, 2}));
    EXPECT_EQ(yyjson::read(R"({"y":2,"@x":1,"x":3})").cast<SingleRenamed>(), (SingleRenamed{1, 2}));
    EXPECT_EQ(std::string(yyjson::value(VisitableSwappedKeys{1, 2}).write()), R"({"b":1,"a":2})");

    const auto holds = HoldsRenamed{{"c", "t", 1, {1, 2}}, {{"c", "t", 1, {}}}, {{"k", {"c", "t", 1, {3}}}}};
    expect_direct_write(holds);
    EXPECT_EQ(yyjson::read<HoldsRenamed>(std::string(yyjson::write(holds))), holds);
}

// An aggregate, which its caster writes through emitters instead of reflection.
struct EmittedShape
{
    std::string kind;
    std::optional<double> radius;
    std::vector<std::string> tags;
    std::map<std::string, int> counts;
};
template <>
struct yyjson::caster<EmittedShape>
{
    template <typename... Ts>
    static void to_json(yyjson::object_emitter& out, const EmittedShape& s, Ts... ts)
    {
        out.emplace("kind", s.kind, ts...);
        if (s.radius) out.emplace("r", *s.radius, ts...);
        out.emplace_array("tags", [&](yyjson::array_emitter& tags) {
            for (const auto& t : s.tags) tags.emplace_back(t, ts...);
        });
        out.emplace_object("counts", [&](yyjson::object_emitter& counts) {
            for (const auto& [k, v] : s.counts) counts.emplace(k, v, ts...);
        });
        out.emplace("a/b\"c\u00e9", std::string_view("v/\u00e9"), ts...);
        out.emplace(std::string("runtime ") + s.kind, s.tags.size(), ts...);
        out.emplace_array("nested", [&](yyjson::array_emitter& a) {
            a.emplace_back_object([&](yyjson::object_emitter& o) { o.emplace("k", s.kind, ts...); });
            a.emplace_back_array([&](yyjson::array_emitter& b) {
                b.emplace_back(nullptr);
                b.emplace_back(s.tags, ts...);
            });
            a.emplace_back_object([](yyjson::object_emitter&) {});
            a.emplace_back_array([](yyjson::array_emitter&) {});
        });
    }
};
// The elements of an array, by a caster that takes no `copy_string`.
struct EmittedPair
{
    int first;
    double second;
    friend bool operator==(const EmittedPair&, const EmittedPair&) = default;
};
template <>
struct yyjson::caster<EmittedPair>
{
    static void to_json(yyjson::array_emitter& out, const EmittedPair& p)
    {
        out.emplace_back(p.first);
        out.emplace_back(p.second);
    }
};
// A caster that takes `copy_string` only.
struct EmittedName
{
    std::string name;
};
template <>
struct yyjson::caster<EmittedName>
{
    static void to_json(yyjson::object_emitter& out, const EmittedName& n, yyjson::copy_string_t)
    {
        out.emplace("name", n.name, yyjson::copy_string);
    }
};
// Casters that use an emitter while a nested object or array that it emplaced is open.
struct MisusedObjectEmitter
{
    int kind = 0;
};
template <>
struct yyjson::caster<MisusedObjectEmitter>
{
    static void to_json(yyjson::object_emitter& out, const MisusedObjectEmitter& m)
    {
        if (m.kind == 0)
            out.emplace_object("o", [&](yyjson::object_emitter&) { out.emplace("a", 1); });
        else
            out.emplace_array("a", [&](yyjson::array_emitter& arr) {
                arr.emplace_back_object([&](yyjson::object_emitter&) { arr.emplace_back(1); });
            });
    }
};
// A caster whose `to_json` takes any reference is given an `object_ref` as before.
struct AnyRefCaster
{
    int v;
};
template <>
struct yyjson::caster<AnyRefCaster>
{
    inline static bool given_object_ref = false;
    template <typename V>
    static void to_json(V& out, const AnyRefCaster& a)
    {
        given_object_ref = std::same_as<V, yyjson::writer::object_ref>;
        if constexpr (std::same_as<V, yyjson::writer::object_ref>) out.emplace("v", a.v);
    }
};
struct HoldsEmitted
{
    EmittedShape shape;
    std::vector<EmittedShape> shapes;
    std::map<std::string, EmittedPair> pairs;
    std::optional<EmittedPair> maybe;
    std::vector<EmittedName> names;
    AnyRefCaster any;
};

TEST(Writer, Emitter)
{
    const auto shape = EmittedShape{"circle", 1.5, {"a", "b/c"}, {{"x", 1}, {"y", 2}}};
    const auto shape_json = std::string(
        R"({"kind":"circle","r":1.5,"tags":["a","b/c"],"counts":{"x":1,"y":2},)"
        R"("a/b\"c)" "\u00e9" R"(":"v/)" "\u00e9" R"(",)"
        R"("runtime circle":2,"nested":[{"k":"circle"},[null,["a","b/c"]],{},[]]})");
    EXPECT_EQ(std::string(yyjson::value(shape).write()), shape_json);
    EXPECT_EQ(std::string(yyjson::object(shape).write()), shape_json);
    EXPECT_EQ(std::string(yyjson::write(shape)), shape_json);
    expect_direct_write(shape);
    expect_direct_write(EmittedShape{});
    expect_direct_write(std::vector<EmittedShape>{shape, {}, shape});

    EXPECT_EQ(std::string(yyjson::array(EmittedPair{1, 2.5}).write()), "[1,2.5]");
    EXPECT_EQ(std::string(yyjson::write(EmittedPair{1, 2.5})), "[1,2.5]");
    expect_direct_write(std::vector<EmittedPair>{{1, 2.5}, {3, 4}});
    EXPECT_EQ(std::string(yyjson::write(EmittedName{"n"})), R"({"name":"n"})");
    EXPECT_THROW((void)yyjson::value(MisusedObjectEmitter{0}), std::logic_error);
    EXPECT_THROW((void)yyjson::value(MisusedObjectEmitter{1}), std::logic_error);
    EXPECT_THROW((void)yyjson::write(MisusedObjectEmitter{0}), std::logic_error);
    EXPECT_THROW((void)yyjson::write(std::vector{MisusedObjectEmitter{1}}), std::logic_error);
    EXPECT_EQ(std::string(yyjson::write(AnyRefCaster{1})), R"({"v":1})");
    EXPECT_TRUE(yyjson::caster<AnyRefCaster>::given_object_ref);
    yyjson::caster<AnyRefCaster>::given_object_ref = false;
    EXPECT_EQ(std::string(yyjson::value(AnyRefCaster{1}).write()), R"({"v":1})");
    EXPECT_TRUE(yyjson::caster<AnyRefCaster>::given_object_ref);

    const auto holds = HoldsEmitted{shape, {shape, {}}, {{"p", {1, 2}}}, EmittedPair{3, 4}, {{"a"}, {"b"}}, {5}};
    expect_direct_write(holds);
    expect_direct_write(HoldsEmitted{});

    // members of a mutable document
    auto obj = yyjson::object();
    obj.emplace("shape", shape);
    obj.emplace("pair", EmittedPair{1, 2});
    EXPECT_EQ(std::string(obj.write()), std::string(R"({"shape":)") + shape_json + R"(,"pair":[1,2.0]})");

    // `copy_string` reaches a caster that takes it
    auto copied =
        yyjson::value(EmittedShape{std::string(40, 'k'), {}, {std::string(40, 't')}, {}}, yyjson::copy_string);
    const auto json = std::string(copied.write());
    EXPECT_EQ((*yyjson::read(json).as_object())["kind"].as_string(), std::string(40, 'k'));
    auto copied_name = yyjson::value(EmittedName{std::string(40, 'n')});
    EXPECT_EQ(std::string(copied_name.write()), R"({"name":")" + std::string(40, 'n') + R"("})");

    // an invalid string gives the error of the document
    expect_direct_write(EmittedShape{"\xff", {}, {"\xc3"}, {{"\x80", 1}}});
}

// A type whose fields are not a part of the JSON.
struct CasterSkipped
{
    int n = 1;
};
template <>
struct yyjson::caster<CasterSkipped>
{
    static constexpr bool skip = true;
};
struct CasterSkippedMembers
{
    CasterSkipped first;
    int a = 1;
    CasterSkipped second;
    std::optional<int> b;
    std::string c = "x";
};
struct CasterSkippedAndAnnotated
{
    CasterSkipped cache;
    int a = 1;
    int b = 2;
};
template <>
inline constexpr auto yyjson::annotations<CasterSkippedAndAnnotated> = yyjson::annotate(
    yyjson::field("cache", yyjson::skip), yyjson::field("a", yyjson::rename("A")), yyjson::field("b", yyjson::skip));

// an empty class whose assignment has an effect
struct SkippedMark
{
    static inline int assignments = 0;
    SkippedMark() = default;
    SkippedMark(const SkippedMark&) = default;
    SkippedMark& operator=(const SkippedMark&)
    {
        ++assignments;
        return *this;
    }
};
template <>
struct yyjson::caster<SkippedMark>
{
    static constexpr bool skip = true;
};
struct CasterSkippedMark
{
    SkippedMark mark;
    int a = 1;
};

TEST(Yyjson, CasterSkipsFields)
{
    auto t = CasterSkippedMembers();
    t.a = 2;
    expect_direct_write(t);
    EXPECT_EQ(std::string(yyjson::write(t)), R"({"a":2,"c":"x"})");

    const auto json = R"({"a":3,"b":4,"c":"y"})";
    const auto r = yyjson::read<CasterSkippedMembers>(json, yyjson::strict, yyjson::reject_unknown_keys);
    EXPECT_EQ(r.a, 3);
    EXPECT_EQ(r.b, 4);
    EXPECT_EQ(r.c, "y");
    EXPECT_EQ(yyjson::cast<CasterSkippedMembers>(yyjson::read(json)).a, 3);
    EXPECT_THROW((void)yyjson::read<CasterSkippedMembers>(R"({"first":1})", yyjson::reject_unknown_keys),
                 std::exception);

    // `read_into` gives the field its value in `T()`, and `merge_into` keeps it
    t.first.n = 5;
    yyjson::merge_into(R"({"b":1})", t);
    EXPECT_EQ(t.first.n, 5);
    yyjson::read_into(R"({"b":1})", t);
    EXPECT_EQ(t.first.n, CasterSkipped().n);
    EXPECT_EQ(t.a, 1);
    t.first.n = 5;
    yyjson::read_into(R"({"b":1,})", t, yyjson::ReadFlag::AllowTrailingCommas);
    EXPECT_EQ(t.first.n, CasterSkipped().n);
    auto list = std::vector<CasterSkippedMembers>(1);
    list[0].second.n = 5;
    yyjson::read_into(R"([{"b":1}])", list);
    EXPECT_EQ(list[0].second.n, CasterSkipped().n);

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    // a direct read does not assign an empty class
    auto marked = CasterSkippedMark();
    yyjson::read_into(R"({"a":3})", marked);
    EXPECT_EQ(marked.a, 3);
    EXPECT_EQ(SkippedMark::assignments, 0);
#endif

    EXPECT_EQ(std::string(yyjson::write(CasterSkippedAndAnnotated())), R"({"A":1})");
}

template <typename T>
static void expect_written(const T& t, std::string_view json)
{
    expect_direct_write(t);
    EXPECT_EQ(yyjson::write(t), json);
}

// Members named `skip` that are not a `static constexpr bool` do not skip the fields.
struct SkipFunction
{
    int n = 1;
};
template <>
struct yyjson::caster<SkipFunction>
{
    static bool skip(const SkipFunction&) { return true; }
    static int to_json(const SkipFunction& t) { return t.n; }
};
struct SkipInteger
{
    int n = 2;
};
template <>
struct yyjson::caster<SkipInteger>
{
    static constexpr int skip = 4;
    static int to_json(const SkipInteger& t) { return t.n; }
};
struct SkipEnumerator
{
    int n = 3;
};
template <>
struct yyjson::caster<SkipEnumerator>
{
    enum
    {
        skip = 1
    };
    static int to_json(const SkipEnumerator& t) { return t.n; }
};
struct SkipFalse
{
    int n = 4;
};
template <>
struct yyjson::caster<SkipFalse>
{
    static constexpr bool skip = false;
    static int to_json(const SkipFalse& t) { return t.n; }
};
struct OtherSkips
{
    SkipFunction a;
    SkipInteger b;
    SkipEnumerator c;
    SkipFalse d;
};

TEST(Yyjson, CasterSkipIsConstantBool) { expect_written(OtherSkips(), R"({"a":1,"b":2,"c":3,"d":4})"); }

// A value that counts its copies, and wrappers whose casters return it in different ways.
struct CountedText
{
    static inline int copies = 0;
    std::string text = "a string that is longer than a small buffer";
    CountedText() = default;
    CountedText(const CountedText& o) : text(o.text) { ++copies; }
    CountedText(CountedText&&) = default;
    CountedText& operator=(const CountedText&) = default;
    CountedText& operator=(CountedText&&) = default;
};
template <>
struct yyjson::caster<CountedText>
{
    static std::string_view to_json(const CountedText& t) { return t.text; }
};
template <typename T>
struct Referring
{
    T value{};
};
template <typename T>
struct yyjson::caster<Referring<T>>
{
    static auto to_json(const Referring<T>& t) { return std::cref(t.value); }
};
struct ReturnsReference
{
    CountedText value;
};
template <>
struct yyjson::caster<ReturnsReference>
{
    static const CountedText& to_json(const ReturnsReference& t) { return t.value; }
};
// Its caster creates the object that the next caster refers to.
struct ReferringLater
{
};
template <>
struct yyjson::caster<ReferringLater>
{
    static Referring<std::vector<std::string>> to_json(const ReferringLater&)
    {
        return {{"a string that is longer than a small buffer"}};
    }
};
// Its caster creates a value whose caster gives a view of it.
struct TextLater
{
};
template <>
struct yyjson::caster<TextLater>
{
    static CountedText to_json(const TextLater&) { return {}; }
};
// Gives the visible children through a buffer that every call uses.
struct BufferedTree;
struct BufferedChildren
{
    std::vector<BufferedTree> all;
};
struct BufferedTree
{
    int id = 0;
    bool hidden = false;
    BufferedChildren children;
};
template <>
struct yyjson::caster<BufferedChildren>
{
    static const std::vector<BufferedTree>& to_json(const BufferedChildren& c)
    {
        static std::vector<BufferedTree> visible;
        auto next = std::vector<BufferedTree>();
        for (const auto& t : c.all)
            if (!t.hidden) next.push_back(t);
        visible = std::move(next);
        return visible;
    }
};
// A caster of the wrapper itself keeps its meaning.
struct WrappedByCaster
{
    int n = 4;
};
template <>
struct yyjson::caster<std::reference_wrapper<const WrappedByCaster>>
{
    static int to_json(std::reference_wrapper<const WrappedByCaster> r) { return -r.get().n; }
};
struct ReferringPositive
{
    int n = 1;
};
template <>
inline constexpr auto yyjson::annotations<ReferringPositive> = yyjson::annotate(yyjson::field("n", yyjson::minimum(0)));
struct ReferringMembers
{
    Referring<std::string> s{"x"};
    Referring<int> i{2};
    Referring<std::vector<std::string>> v{{"a", "b"}};
    Referring<std::map<std::string, int>> m{{{"k", 1}}};
    Referring<ReferringPositive> p;
    Referring<Referring<double>> d{{0.5}};
    Referring<std::unique_ptr<int>> u{std::make_unique<int>(3)};
    Referring<WrappedByCaster> w;
};

TEST(Yyjson, CasterRefersToValue)
{
    expect_written(ReferringMembers(), R"({"s":"x","i":2,"v":["a","b"],"m":{"k":1},"p":{"n":1},"d":0.5,"u":3,"w":-4})");

    const auto text = R"(["a string that is longer than a small buffer"])";
    const auto refers = std::vector<Referring<CountedText>>(1);
    const auto copies = std::vector<ReturnsReference>(1);
    CountedText::copies = 0;
    EXPECT_EQ(yyjson::write(refers), text);
    EXPECT_EQ(yyjson::value(refers).write(), text);
    EXPECT_EQ(CountedText::copies, 0);
    EXPECT_EQ(yyjson::write(copies), text);
    EXPECT_EQ(CountedText::copies, 1);

    expect_written(ReferringLater(), text);
    expect_written(TextLater(), R"("a string that is longer than a small buffer")");
    static_assert(yyjson::writable<std::vector<Referring<std::vector<std::unique_ptr<int>>>>>);

    // the value is checked and described as itself
    auto invalid = Referring<ReferringPositive>{{-1}};
    try
    {
        yyjson::validate(invalid);
        FAIL();
    }
    catch (const yyjson::bad_cast& e)
    {
        EXPECT_EQ(e.path(), "/n");
    }
}

TEST(Yyjson, CasterRefersToValueInDocument)
{
    using text = Referring<std::string>;
    auto t = text{"abc"};
    const auto refers = yyjson::value(t);
    const auto copies = yyjson::value(t, yyjson::copy_string);
    t.value[0] = 'z';
    EXPECT_EQ(refers.write(), R"("zbc")");
    EXPECT_EQ(copies.write(), R"("abc")");

    // the strings of a temporary object are copied
    const auto lengthy = std::string(40, 'x');
    const auto expected = '"' + lengthy + '"';
    EXPECT_EQ(yyjson::value(text{lengthy}).write(), expected);
    const auto counted = yyjson::value(CountedText());
    EXPECT_EQ(counted.write(), R"("a string that is longer than a small buffer")");
    EXPECT_EQ(yyjson::value(std::vector<text>{{lengthy}}).write(), '[' + expected + ']');
    EXPECT_EQ(yyjson::value(std::map<std::string, text>{{"k", {lengthy}}}).write(), R"({"k":)" + expected + '}');
    auto object = yyjson::object();
    object.emplace("k", text{lengthy});
    EXPECT_EQ(object.write(), R"({"k":)" + expected + '}');
}

TEST(Yyjson, CasterReturnsReusedBuffer)
{
    const auto t = BufferedTree{1, false, {{{2, false, {{{4, false, {}}}}}, {3, false, {}}, {5, true, {}}}}};
    expect_written(t, R"({"id":1,"hidden":false,"children":[{"id":2,"hidden":false,"children":[)"
                      R"({"id":4,"hidden":false,"children":[]}]},{"id":3,"hidden":false,"children":[]}]})");
}

// Its caster stores the value in the member of the owner after it, as a property with a setter does.
class StoresBeside
{
    [[maybe_unused]] int unused = 0;
};
struct BesideSkipped
{
    StoresBeside x;
    int stored = 1;
    std::string s = "initial";
};
struct Beside
{
    StoresBeside x;
    int stored = 1;
    std::string s = "initial";
};
struct BesideArray
{
    StoresBeside x;
    int stored = 1;
    std::string s = "initial";
};
struct BesideFrom
{
    StoresBeside x;
    int stored = 1;
    std::string s = "initial";
};
struct BesideOptional
{
    StoresBeside x;
    std::optional<int> stored = 1;
};
struct BesideTransparent
{
    StoresBeside x;
};
struct BesideNested
{
    BesideTransparent x;
    int stored = 1;
    std::string s = "initial";
};
template <>
struct yyjson::caster<StoresBeside>
{
    static int to_json(const StoresBeside& x) { return *beside(const_cast<StoresBeside&>(x)); }
    static void from_json(StoresBeside& x, int v) { *beside(x) = v; }

private:
    static int* beside(StoresBeside& x)
    {
        static_assert(offsetof(Beside, stored) == sizeof(StoresBeside));
        return reinterpret_cast<int*>(reinterpret_cast<char*>(&x) + sizeof(StoresBeside));
    }
};
template <>
inline constexpr auto yyjson::annotations<BesideSkipped> = yyjson::annotate(yyjson::field("stored", yyjson::skip));
template <>
inline constexpr auto yyjson::annotations<BesideArray> = yyjson::annotate(yyjson::as_array);
template <>
inline constexpr auto yyjson::annotations<BesideFrom> =
    yyjson::annotate(yyjson::field("stored", yyjson::default_from<[] { return 9; }>));
template <>
inline constexpr auto yyjson::annotations<BesideTransparent> = yyjson::annotate(yyjson::transparent);

// `read_into` over another value gives the result of `read`, on a direct read and through a document
template <typename T>
static void expect_replaces(std::initializer_list<const char*> texts)
{
    for (const std::string text : texts)
    {
        SCOPED_TRACE(text);
        const auto expected = yyjson::read<T>(text);
        auto over = T{{}, 7, "another value"};
        yyjson::read_into(text, over);
        EXPECT_EQ(over.stored, expected.stored);
        EXPECT_EQ(over.s, expected.s);
        auto document = T{{}, 7, "another value"};
        yyjson::read_into(text + "/**/", document, yyjson::ReadFlag::AllowComments);
        EXPECT_EQ(document.stored, expected.stored);
        EXPECT_EQ(document.s, expected.s);
    }
}

TEST(Yyjson, CasterStoresBesideField)
{
    const auto texts = {R"({"x":5})", R"({"x":5,"s":"b"})", R"({"s":"b"})", R"({})", R"({"s":"b","x":5})"};
    expect_replaces<BesideSkipped>(texts);
    expect_replaces<Beside>(texts);
    expect_replaces<Beside>({R"({"x":5,"stored":3})", R"({"stored":3,"x":5})", R"({"x":5,"x":6})"});
    expect_replaces<BesideFrom>(texts);
    expect_replaces<BesideNested>(texts);
    expect_replaces<BesideArray>({"[5]", "[5,3]", "[5,3,\"b\"]", "[]"});
    EXPECT_EQ(yyjson::read<Beside>(R"({"x":5})").stored, 5);
    for (const auto text : {R"({"x":5,"stored":null})", R"({"stored":null,"x":5})", R"({"stored":null})"})
    {
        auto over = BesideOptional{{}, 7};
        yyjson::read_into(text, over);
        EXPECT_EQ(over.stored, yyjson::read<BesideOptional>(text).stored) << text;
    }

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
    // a field whose key is present reuses its memory
    auto reused = Beside{{}, 7, std::string(100, 'a')};
    const auto* data = reused.s.data();
    yyjson::read_into(R"({"x":5,"s":"b"})", reused);
    EXPECT_EQ(reused.s.data(), data);
#endif

    auto merged = Beside{{}, 7, "kept"};
    yyjson::merge_into(R"({"x":5})", merged);
    EXPECT_EQ(merged.stored, 5);
    EXPECT_EQ(merged.s, "kept");
}

// Properties over one member of their owner, whose assignment calls the setter as well
template <std::size_t Index>
class SharedProperty
{
    [[maybe_unused]] int unused = 0;

public:
    SharedProperty() = default;
    SharedProperty(const SharedProperty&) {}
    SharedProperty& operator=(const SharedProperty& p)
    {
        set(p.get());
        return *this;
    }
    int get() const { return *const_cast<SharedProperty*>(this)->stored(); }
    void set(int v) { *stored() = v; }

private:
    int* stored() { return reinterpret_cast<int*>(reinterpret_cast<char*>(this) - Index * sizeof(SharedProperty)); }
};
template <std::size_t Index>
struct yyjson::caster<SharedProperty<Index>>
{
    static int to_json(const SharedProperty<Index>& p) { return p.get(); }
    static void from_json(SharedProperty<Index>& p, int v) { p.set(v); }
};
struct SharedSkipped
{
    int stored = 1;
    SharedProperty<1> a;
    SharedProperty<2> b;
};
struct SharedPlain
{
    int stored = 1;
    SharedProperty<1> a;
    SharedProperty<2> b;
};
template <>
inline constexpr auto yyjson::annotations<SharedSkipped> = yyjson::annotate(yyjson::field("stored", yyjson::skip));
// A skipped property whose assignment copies through its owner
struct CopiesThrough
{
    CopiesThrough() = default;
    CopiesThrough(const CopiesThrough&) = default;
    CopiesThrough& operator=(const CopiesThrough& p)
    {
        *after(this) = *after(&p);
        return *this;
    }
    int unused = 0;

private:
    static int* after(const CopiesThrough* p)
    {
        return reinterpret_cast<int*>(reinterpret_cast<char*>(const_cast<CopiesThrough*>(p)) + sizeof(CopiesThrough));
    }
};
struct CopiedThrough
{
    CopiesThrough skipped;
    int n = 1;
    SharedProperty<1> property;
};
template <>
inline constexpr auto yyjson::annotations<CopiedThrough> = yyjson::annotate(yyjson::field("skipped", yyjson::skip));
// Its caster reads another member of the owner.
struct Scaled
{
    int value = 0;
};
struct ScaledOwner
{
    Scaled x;
    int scale = 2;
};
template <>
struct yyjson::caster<Scaled>
{
    static void from_json(Scaled& x, int v)
    {
        x.value = v * *reinterpret_cast<int*>(reinterpret_cast<char*>(&x) + sizeof(Scaled));
    }
};
template <>
inline constexpr auto yyjson::annotations<ScaledOwner> =
    yyjson::annotate(yyjson::field("scale", yyjson::default_from<[] { return 9; }>));

TEST(Yyjson, CasterOfSharedMember)
{
    const auto check = []<typename T>(std::type_identity<T>) {
        for (const std::string text : {R"({"a":5})", R"({"b":5})", R"({"a":5,"b":6})", R"({"b":6,"a":5})", R"({})",
                                       R"({"stored":3})", R"({"stored":3,"a":5})", R"({"a":5,"stored":3})"})
        {
            auto over = T();
            over.stored = 7;
            yyjson::read_into(text, over);
            EXPECT_EQ(over.stored, yyjson::read<T>(text).stored) << text;
        }
    };
    check(std::type_identity<SharedSkipped>());
    check(std::type_identity<SharedPlain>());

    auto copied = CopiedThrough();
    copied.n = 7;
    yyjson::read_into("{}", copied);
    EXPECT_EQ(copied.n, 1);

    auto scaled = ScaledOwner{{3}, 50};
    yyjson::read_into(R"({"x":5})", scaled);
    EXPECT_EQ(scaled.x.value, yyjson::read<ScaledOwner>(R"({"x":5})").x.value);
    EXPECT_EQ(scaled.scale, 9);
}

// A caster whose constraint is the first to ask whether a map can be read, which MSVC answered with no
struct FirstAsked
{
    int n = 0;
};
template <typename T>
struct ConstrainedBox
{
    T v;
};
template <typename T>
struct yyjson::caster<ConstrainedBox<T>>
{
    static void from_json(ConstrainedBox<T>& box, T v)
    requires yyjson::castable<yyjson::reader::const_value_ref, T>
    {
        box.v = std::move(v);
    }
};
template <typename T>
struct HoldsConstrained
{
    ConstrainedBox<T> box = {};
};

TEST(Yyjson, CasterConstrainedByCastable)
{
    using map = std::map<std::string, FirstAsked>;
    static_assert(yyjson::readable<HoldsConstrained<map>>);
    static_assert(yyjson::castable<yyjson::reader::const_value_ref, map>);
    static_assert(yyjson::readable<HoldsConstrained<std::vector<std::pair<std::string, FirstAsked>>>>);
    EXPECT_EQ(yyjson::read<HoldsConstrained<map>>(R"({"box":{"a":{"n":2}}})").box.v.at("a").n, 2);
}

// A wrapper that names its owner only as a tag, and that refuses a value that keeps a view of the JSON
template <typename Tag, typename T>
class OwnedField
{
    std::vector<T> value;  // can hold an incomplete T

public:
    OwnedField() : value(1) {}
    const T& get() const { return value.front(); }
    void set(T v) { value.front() = std::move(v); }
};
template <typename Tag, typename T>
struct yyjson::caster<OwnedField<Tag, T>>
{
    static const T& to_json(const OwnedField<Tag, T>& f) { return f.get(); }
    static void from_json(OwnedField<Tag, T>& f, T v)
    {
        static_assert(yyjson::readable<T>);
        f.set(std::move(v));
    }
};
struct TaggedOwner
{
    OwnedField<TaggedOwner*, int> id;
};
struct TaggedOwnerTree
{
    OwnedField<TaggedOwnerTree*, std::vector<TaggedOwnerTree>> children;
};

TEST(Yyjson, CasterOfTaggedField)
{
    static_assert(!yyjson::detail::recursive_type<TaggedOwner>);
    static_assert(yyjson::detail::recursive_type<TaggedOwnerTree>);
    static_assert(yyjson::readable<TaggedOwner>);
    EXPECT_EQ(yyjson::write(yyjson::read<TaggedOwner>(R"({"id":4})")), R"({"id":4})");
    const auto tree = R"({"children":[{"children":[]}]})";
    EXPECT_EQ(yyjson::write(yyjson::read<TaggedOwnerTree>(tree)), tree);
}

// The members of other values appended to an object by `object_emitter::emplace_members`.
struct MemberMaybe
{
    std::optional<int> v;
};
template <>
struct yyjson::caster<MemberMaybe>
{
    static bool should_omit(const MemberMaybe& m) { return !m.v; }
    static int to_json(const MemberMaybe& m) { return *m.v; }
};
struct MemberParams
{
    int timeout = 1000;
    std::optional<int> num_gpus;
    MemberMaybe threads;
    int internal = 0;
    std::string name;
};
template <>
inline constexpr auto yyjson::annotations<MemberParams> =
    yyjson::annotate(yyjson::field("num_gpus", yyjson::rename("gpus")));
VISITABLE_STRUCT(MemberParams, timeout, num_gpus, threads, name);
struct MemberCircle
{
    double r;
};
struct MemberRect
{
    int w;
    int h;
};
struct MemberSolver
{
    std::string solver;
    std::optional<int> version;
    std::variant<MemberCircle, MemberRect> shape;
    int internal = 0;
};
template <>
inline constexpr auto yyjson::annotations<MemberSolver> =
    yyjson::annotate(yyjson::field("shape", yyjson::adjacent_tag("kind", {"circle", "rect"})),
                     yyjson::field("internal", yyjson::skip));
struct MemberRequest
{
    MemberParams params;
    MemberSolver solver;
    EmittedShape shape;
    std::map<std::string, int> extra;
    std::vector<std::vector<double>> terms;
};
template <>
struct yyjson::caster<MemberRequest>
{
    template <typename... Ts>
    static void to_json(yyjson::object_emitter& out, const MemberRequest& r, Ts... ts)
    {
        out.emplace_members(r.params, ts...);
        out.emplace_array("terms", [&](yyjson::array_emitter& a) {
            for (const auto& t : r.terms) a.emplace_back(t);
        });
        out.emplace_object("meta", [&](yyjson::object_emitter& m) {
            m.emplace_members(r.solver, ts...);
            m.emplace_members(r.extra, ts...);
        });
        out.emplace_members(r.shape, ts...);
        out.emplace("last", r.terms.size());
    }
};
// `emplace_members` on an emitter while a nested object is open.
struct MisusedMembers
{
    MemberParams params;
};
template <>
struct yyjson::caster<MisusedMembers>
{
    static void to_json(yyjson::object_emitter& out, const MisusedMembers& m)
    {
        out.emplace_object("o", [&](yyjson::object_emitter&) { out.emplace_members(m.params); });
    }
};
enum class MemberColor
{
    red,
    blue
};
struct MemberOnlyFirst
{
    MemberCircle circle;
};
template <>
struct yyjson::caster<MemberOnlyFirst>
{
    static void to_json(yyjson::object_emitter& out, const MemberOnlyFirst& m) { out.emplace_members(m.circle); }
};

struct MemberKeys
{
    std::map<MemberColor, int> colors;
    std::vector<std::pair<std::string, double>> pairs;
    std::map<std::string, yyjson::value> values;
};
template <>
struct yyjson::caster<MemberKeys>
{
    static void to_json(yyjson::object_emitter& out, const MemberKeys& k)
    {
        out.emplace("x", 0);
        out.emplace_members(k.colors);
        out.emplace_members(k.pairs);
        out.emplace_members(k.values);
    }
};

// types written as something else than a JSON object, or only through a document
static_assert(yyjson::writer::detail::members_emplaceable<MemberParams>);
static_assert(yyjson::writer::detail::members_emplaceable<const MemberSolver&>);
static_assert(yyjson::writer::detail::members_emplaceable<EmittedShape>);
static_assert(yyjson::writer::detail::members_emplaceable<std::map<std::string, int>>);
static_assert(yyjson::writer::detail::members_emplaceable<std::vector<std::pair<std::string, int>>>);
static_assert(yyjson::writer::detail::members_emplaceable<std::unordered_map<MemberColor, int>>);
static_assert(!yyjson::writer::detail::members_emplaceable<int>);
static_assert(!yyjson::writer::detail::members_emplaceable<std::string>);
static_assert(!yyjson::writer::detail::members_emplaceable<std::vector<int>>);
static_assert(!yyjson::writer::detail::members_emplaceable<std::tuple<int, double>>);
static_assert(!yyjson::writer::detail::members_emplaceable<std::optional<MemberParams>>);
static_assert(!yyjson::writer::detail::members_emplaceable<EmittedPair>);
static_assert(!yyjson::writer::detail::members_emplaceable<AnyRefCaster>);
static_assert(!yyjson::writer::detail::members_emplaceable<yyjson::object>);
static_assert(!yyjson::writer::detail::members_emplaceable<std::variant<MemberCircle, MemberRect>>);
static_assert(!yyjson::writer::detail::members_emplaceable<yyjson::any_of_variant<MemberCircle, MemberRect>>);

TEST(Writer, EmitterMembers)
{
    const auto shape = EmittedShape{"sq", std::nullopt, {"t"}, {{"x", 1}}};
    const auto request =
        MemberRequest{{500, std::nullopt, {}, 7, "n"},  {"cbc", 2, MemberRect{1, 2}, 9}, shape, {{"a", 1}, {"b", 2}},
                      {{1.5, 2.5}, {0.5}}};
    const auto json = std::string(
        R"({"timeout":500,"name":"n","terms":[[1.5,2.5],[0.5]],)"
        R"("meta":{"solver":"cbc","version":2,"kind":"rect","shape":{"w":1,"h":2},"a":1,"b":2},)"
        R"("kind":"sq","tags":["t"],"counts":{"x":1},"a/b\"c)" "\u00e9" R"(":"v/)" "\u00e9" R"(",)"
        R"("runtime sq":1,"nested":[{"k":"sq"},[null,["t"]],{},[]],"last":2})");
    EXPECT_EQ(std::string(yyjson::write(request)), json);
    EXPECT_EQ(std::string(yyjson::value(request).write()), json);
    EXPECT_EQ(std::string(yyjson::object(request).write()), json);
    expect_direct_write(request);

    // omitted and renamed fields, members that the emitter and the document both take in any order
    const auto full = MemberRequest{{1, 4, {8}, 7, ""}, {"s", std::nullopt, MemberCircle{0.5}}, {}, {}, {}};
    const auto full_json = std::string(yyjson::write(full));
    EXPECT_EQ(full_json.substr(0, full_json.find(R"(,"meta")")),
              R"({"timeout":1,"gpus":4,"threads":8,"name":"","terms":[])");
    EXPECT_NE(full_json.find(R"("meta":{"solver":"s","kind":"circle","shape":{"r":0.5}})"), std::string::npos);
    expect_direct_write(full);
    expect_direct_write(std::vector<MemberRequest>{request, full, {}});
    expect_direct_write(std::map<std::string, MemberRequest>{{"x", request}, {"y", {}}});

    // the first members of an object, and an object with no members
    EXPECT_EQ(std::string(yyjson::write(MemberOnlyFirst{{1.5}})), R"({"r":1.5})");
    EXPECT_EQ(std::string(yyjson::value(MemberOnlyFirst{{1.5}}).write()), R"({"r":1.5})");
    auto empty = MemberRequest{};
    empty.params.timeout = 3;
    expect_direct_write(empty);

    // `copy_string` reaches the casters of the members
    auto copied = yyjson::value(
        MemberRequest{{1, {}, {}, 0, std::string(40, 'n')}, {std::string(40, 's'), {}, {}}, {}, {{std::string(40, 'k'), 1}}, {}},
        yyjson::copy_string);
    const auto copied_json = std::string(copied.write());
    EXPECT_NE(copied_json.find(R"("name":")" + std::string(40, 'n') + '"'), std::string::npos);
    EXPECT_NE(copied_json.find(R"("solver":")" + std::string(40, 's') + '"'), std::string::npos);
    EXPECT_NE(copied_json.find('"' + std::string(40, 'k') + R"(":1)"), std::string::npos);

    // keys of enums, pairs that a range holds, and values of a document
    const auto keys = MemberKeys{{{MemberColor::blue, 2}}, {{"p", 0.5}, {"p", 1.5}}, {{"k", yyjson::value(1)}}};
    const auto keys_json = std::string(R"({"x":0,"blue":2,"p":0.5,"p":1.5,"k":1})");
    EXPECT_EQ(std::string(yyjson::write(keys)), keys_json);
    EXPECT_EQ(std::string(yyjson::value(keys).write()), keys_json);
    expect_direct_write(keys);

    // a nested object open while the outer emitter writes
    EXPECT_THROW((void)yyjson::value(MisusedMembers{}), std::logic_error);
    EXPECT_THROW((void)yyjson::write(MisusedMembers{}), std::logic_error);
}

// The fields of a struct with a translator `to_json` are not checked as the default caster would write them.  The
// check of `UncheckedTree` would depend on itself.
struct UncheckedTree : std::map<std::string, UncheckedTree>
{
};
struct TranslatedTree
{
    UncheckedTree tree;
    int size = 0;
};
template <>
struct yyjson::caster<TranslatedTree>
{
    template <typename... Ts>
    static int to_json(const TranslatedTree& t, Ts...)
    {
        return t.size;
    }
};
static_assert(yyjson::writable<TranslatedTree>);
static_assert(!yyjson::writer::detail::members_emplaceable<TranslatedTree>);

// A caster that emits the strings of its object and strings that it makes, without `copy_string`.
struct EmittedStrings
{
    struct Inner
    {
        std::string s;
    };
    std::string key;
    std::string value;
    Inner inner;
};
template <>
struct yyjson::caster<EmittedStrings>
{
    static void to_json(yyjson::object_emitter& out, const EmittedStrings& e)
    {
        out.emplace(e.key, e.value);
        const auto local = e.key + "-local";
        out.emplace(local, local);
        out.emplace_object(e.key + "-object", [&](yyjson::object_emitter& o) { o.emplace(e.value, e.key); });
        out.emplace_array(e.value, [&](yyjson::array_emitter& a) {
            a.emplace_back(e.key);
            a.emplace_back(e.key + "-element");
            a.emplace_back_object([&](yyjson::object_emitter& o) { o.emplace(e.key, e.value); });
        });
        out.emplace_members(e.inner);
    }
};

TEST(Writer, EmitterCopiesStrings)
{
    // a document copies every string and key that an emitter is given, with or without `copy_string`
    auto src = EmittedStrings{std::string(40, 'k'), std::string(40, 'v'), {std::string(40, 's')}};
    const auto expected = std::string(yyjson::write(src));
    auto as_value = yyjson::value(src);
    auto as_object = yyjson::object(src);
    auto holder = yyjson::object();
    holder.emplace("e", src);
    for (auto* str : {&src.key, &src.value, &src.inner.s}) str->assign(str->size(), 'x');
    EXPECT_EQ(std::string(as_value.write()), expected);
    EXPECT_EQ(std::string(as_object.write()), expected);
    EXPECT_EQ(std::string(holder.write()), R"({"e":)" + expected + "}");
}

TEST(Writer, TranslatorOfUncheckedFields)
{
    EXPECT_EQ(std::string(yyjson::value(TranslatedTree{{}, 3}).write()), "3");
    EXPECT_EQ(std::string(yyjson::write(TranslatedTree{{}, 3})), "3");
}

// MSVC 19.44 and 19.51 looked up a parameter of a requires-expression used in a fold as the entity of the same name
// at namespace scope, so that a name `json` in the program made the casters of tuples unusable.
namespace
{
    struct json
    {
    };
    struct WithTuples
    {
        std::tuple<short, std::string, bool> values;
        std::tuple<std::pair<std::string, short>, std::pair<std::string, bool>> members;
    };
}  // namespace

TEST(Caster, TuplesBesideNameJson)
{
    static_assert(std::is_empty_v<json>);
    constexpr auto text = R"({"values":[1,"a",true],"members":{"x":2,"y":false}})";
    const auto t = yyjson::read<WithTuples>(text);
    EXPECT_EQ(t.values, std::make_tuple(short{1}, std::string("a"), true));
    EXPECT_EQ(std::get<0>(t.members), std::make_pair(std::string("x"), short{2}));
    EXPECT_EQ(std::get<1>(t.members), std::make_pair(std::string("y"), false));
    using values_type = std::tuple<short, std::string, bool>;
    EXPECT_EQ(yyjson::read(R"([1,"a",true])").cast<values_type>(), t.values);
    EXPECT_EQ(std::string(yyjson::write(t)), text);
    EXPECT_EQ(std::string(yyjson::object(t).write()), text);
}

// NOLINTEND
