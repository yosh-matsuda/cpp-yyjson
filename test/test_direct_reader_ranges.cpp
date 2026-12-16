#include "test_common.hpp"

// NOLINTBEGIN

#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000C00
TEST(DirectReader, CompactIntegerRuns)
{
    const auto check = []<typename E>(std::type_identity<E>, const std::string& json) {
        using V = std::vector<E>;
        const auto expected = yyjson::read(json).cast<V>();
        const auto text = std::make_unique_for_overwrite<char[]>(json.size());
        std::memcpy(text.get(), json.data(), json.size());
        using Reader = yyjson::reader::detail::direct_reader;
        EXPECT_EQ(Reader(text.get(), text.get() + json.size() - 1, yyjson::ReadFlag::NoFlag).read_root<V>(), expected);
        EXPECT_EQ(yyjson::read<std::vector<V>>("[" + json + ",[]]"), (std::vector<V>{expected, {}}));
    };
    for (const auto count : {1, 2, 3, 15, 16, 17, 511, 512, 513, 1024})
    {
        SCOPED_TRACE(count);
        std::string ones = "[", pairs = "[", positive = "[";
        for (int i = 0; i < count; ++i)
        {
            ones += i % 2 ? "-1," : "0,";
            pairs += i % 2 ? "-99," : "10,";
            positive += i % 2 ? "1," : "0,";
        }
        check(std::type_identity<std::int8_t>{}, ones + " -0,12,1.0,-128]");
        check(std::type_identity<int>{}, pairs + "\n1e2,-3,2147483647]");
        check(std::type_identity<std::uint8_t>{}, positive + "255]");
    }
    check(std::type_identity<std::uint64_t>{}, "[10,99,11,18446744073709551615]");
    check(std::type_identity<std::int8_t>{}, "[-9, 0, 7, -1,  2,3]");
    check(std::type_identity<std::int16_t>{}, "[-99, 12, -34, -56,\n78]");
    check(std::type_identity<std::int16_t>{}, "[123,-9999,10000,-32768,32767]");
    check(std::type_identity<std::uint16_t>{}, "[9999,1000,65535,1]");
    check(std::type_identity<std::int32_t>{}, "[123456,0,-1,999999999,-2147483648,2147483647]");
    check(std::type_identity<std::uint32_t>{}, "[100000000,4294967295,0]");
    check(std::type_identity<std::int64_t>{}, "[-9999999999999999,123456789,-9223372036854775808]");
    check(std::type_identity<std::uint64_t>{}, "[1234567890123456,18446744073709551615]");
    for (int n = 0; n <= 18; ++n)
        check(std::type_identity<std::int64_t>{}, "[12345678,-123456789,0" + std::string(n, ' ') + "]");
    for (const auto* invalid : {"[1,2,]", "[1,2,,3]", "[10,20,01]", "[-1,-2,-]", "[0,1,1e]", "[123456,001,123456789]",
                                "[123456,-01,123456789]", "[12345678,-,123456789]", "[1, 2,x3]", "[11, 22,-, 33]",
                                "[12345678,1234567890123456,]"})
        EXPECT_THROW((void)yyjson::read<std::vector<int>>(invalid), yyjson::read_error) << invalid;
    const auto overflow = []<typename E>(std::type_identity<E>, std::string_view text) {
        try
        {
            (void)yyjson::read<std::vector<E>>(text);
            FAIL();
        }
        catch (const yyjson::bad_cast& e)
        {
            EXPECT_EQ(e.kind(), yyjson::error_kind::out_of_range);
            EXPECT_EQ(e.path(), "/2");
            ASSERT_TRUE(e.position());
            EXPECT_EQ(e.position()->pos, text.rfind(',') + 1);
        }
    };
    overflow(std::type_identity<std::uint8_t>{}, "[0,1,-1]");
    overflow(std::type_identity<std::uint8_t>{}, "[10,99,256]");
    overflow(std::type_identity<std::uint16_t>{}, "[1000,2000,70000]");
    overflow(std::type_identity<std::int16_t>{}, "[123,9999,-32769]");
    overflow(std::type_identity<std::int32_t>{}, "[123456789,123456,2147483648]");
    overflow(std::type_identity<std::uint32_t>{}, "[123456789,123456,-1]");
    overflow(std::type_identity<std::uint64_t>{}, "[1234567890123456,123456789,18446744073709551616]");
#if !CPPYYJSON_CONST(DISABLE_NON_STANDARD)
    EXPECT_EQ(yyjson::read<std::vector<int>>("[10,20,]", yyjson::ReadFlag::AllowTrailingCommas), (std::vector{10, 20}));
#endif
}

TEST(DirectReader, LocalDocuments)
{
    using namespace yyjson;
    using reader::detail::direct_reader;

    // the reader reads each value that a caster takes on a document from a copy of the text that it makes a chunk
    // at a time, and the values that end beyond the chunk again from a longer one
    // from a buffer that ends at the closing bracket, for the address sanitizer to see a read beyond it
    const auto direct = []<typename T>(std::type_identity<T>, const std::string& json) {
        const auto text = std::make_unique_for_overwrite<char[]>(json.size());
        std::memcpy(text.get(), json.data(), json.size());
        return direct_reader(text.get(), text.get() + json.size() - 1, ReadFlag::NoFlag).read_root<T>();
    };
    const auto check = [&]<typename T>(std::type_identity<T> type, const std::string& json) {
        const auto expected = read(json).cast<T>();
        EXPECT_EQ(direct(type, json), expected) << json.substr(0, 80);
        EXPECT_EQ(read<T>(json), expected) << json.substr(0, 80);
    };
    using alternatives = std::variant<yyjson::array, std::vector<yyjson::value>>;
    EXPECT_THROW((void)read<alternatives>("[[1]"), yyjson::read_error);

    // numbers that a chunk may cut short, from every offset in the text, and a number longer than a chunk
    check(std::type_identity<std::vector<DocumentOf<double>>>{}, std::format("[1,1.{}e-5,2]", std::string(10000, '0')));
    for (auto pad = 0; pad < 24; ++pad)
    {
        auto json = std::string("[") + std::string(static_cast<std::size_t>(pad), ' ');
        for (auto i = 0; i < 2000; ++i) json += std::format("{}{},", i % 7 == 0 ? "-" : "", 1234567890123LL + i);
        json += "-1.5e300]";
        check(std::type_identity<std::vector<DocumentOf<double>>>{}, json);
        check(std::type_identity<std::vector<DocumentOf<std::int64_t>>>{}, json.substr(0, json.size() - 9) + "0]");
    }

    // strings with escapes, which yyjson unescapes in its copy, before and after values longer than the chunk
    {
        auto json = std::string("[");
        for (auto i = 0; i < 300; ++i)
        {
            json += i % 50 == 25 ? std::format(R"("{}\u00e9\n",)", std::string(static_cast<std::size_t>(i) * 300, 'x'))
                                 : std::format(R"("a\"b\\{}\u3042",)", i);
        }
        json += R"("end")"
                "]";
        check(std::type_identity<std::vector<DocumentOf<std::string>>>{}, json);
    }
    // and in the part of a value longer than the chunk that yyjson reads before it finds the chunk too short
    {
        auto json = std::string("[");
        for (auto i = 0; i < 40; ++i)
        {
            json += "[";
            for (auto j = 0; j < (i % 8 + 1) * 150; ++j) json += std::format(R"("a\"b\\{}\u3042",)", j);
            json += R"("end"],)";
        }
        json += "[]]";
        check(std::type_identity<std::vector<DocumentOf<std::vector<std::string>>>>{}, json);
    }

    // containers, in a map, the last of which ends at the closing bracket of the root
    {
        auto json = std::string("{");
        for (auto i = 0; i < 200; ++i)
            json +=
                std::format(R"("k{}":[{},{}{}] ,)", i, i, std::string(static_cast<std::size_t>(i % 9) * 40, ' '), i);
        json += R"("last":[1,2]})";
        check(std::type_identity<std::map<std::string, DocumentOf<std::vector<int>>>>{}, json);
    }

    // values whose document grows past 1 MiB, which grows at once to the size for the rest of the text, and a
    // short value between them in the block that the first one leaves
    {
        auto json = std::string("[[");
        for (auto i = 0; i < 300000; ++i) json += std::format("{},", i % 10);
        json += "0],[1],[";
        for (auto i = 0; i < 200000; ++i) json += std::format("{},", i % 7);
        json += "0]]";
        check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, json);
    }

    // the root itself, and a value that is the whole of the root
    check(std::type_identity<DocumentOf<std::vector<int>>>{}, "[1,2]");
    check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, "[[1,2]]");
    check(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, "[]");

    // a value that yyjson rejects fails the reader, and `read<T>` throws as reading a document does
    for (const auto* json : {R"([[1,2],[1,2})", R"([[1,2],[1,2])", R"([[1,2],[1,)", R"([[1,2],tru])", R"([[1,2],"a])",
                             R"([[1,2],[1,2]x])", R"([[1,2],01])"})
    {
        const auto text = std::string(json);
        EXPECT_THROW(direct(std::type_identity<std::vector<DocumentOf<std::vector<int>>>>{}, text),
                     reader::detail::direct_read_failure)
            << json;
        EXPECT_THROW((void)read<std::vector<DocumentOf<std::vector<int>>>>(text), read_error) << json;
    }
}

// an element that a constructor for any type would take in place of the value that its caster reads
struct TakesAny
{
    int value = 0;
    TakesAny() = default;
    explicit TakesAny(int v) : value(v) {}
    template <typename U>
    requires (!std::same_as<std::remove_cvref_t<U>, TakesAny> && !std::same_as<std::remove_cvref_t<U>, int>)
    TakesAny(U&&) : value(-1)
    {
    }
    bool operator==(const TakesAny&) const = default;
};

template <>
struct yyjson::caster<TakesAny>
{
    template <typename Json>
    static TakesAny from_json(const Json& json)
    {
        return TakesAny(cast<int>(json));
    }
};

TEST(DirectReader, ElementsInPlace)
{
    // the elements that casters read are constructed in place, but not by a constructor that takes any type
    const auto direct = []<typename T>(std::type_identity<T>, std::string_view json) {
        return yyjson::reader::detail::direct_reader(json.data(), json.data() + json.size() - 1,
                                                     yyjson::ReadFlag::NoFlag)
            .read_root<T>();
    };
    EXPECT_EQ(direct(std::type_identity<std::vector<TakesAny>>{}, "[1,2,3]"),
              (std::vector<TakesAny>{TakesAny(1), TakesAny(2), TakesAny(3)}));
    EXPECT_EQ(direct(std::type_identity<std::vector<std::vector<TakesAny>>>{}, "[[1],[2,3]]"),
              (std::vector<std::vector<TakesAny>>{{TakesAny(1)}, {TakesAny(2), TakesAny(3)}}));
    EXPECT_EQ(yyjson::read<std::vector<TakesAny>>("[1,2,3]"),
              (std::vector<TakesAny>{TakesAny(1), TakesAny(2), TakesAny(3)}));
}

// The capacity of `BoundedVector`, given as `boost::container::static_vector` gives it, or as
// `std::inplace_vector` does
template <std::size_t N, bool Boost>
struct BoundedCapacity
{
    static constexpr std::size_t static_capacity = N;
    static std::size_t capacity() noexcept { return N; }
};
template <std::size_t N>
struct BoundedCapacity<N, false>
{
    static constexpr std::size_t capacity() noexcept { return N; }
};

// A range that throws, as those two do, when it would grow past N
template <typename T, std::size_t N, bool Boost>
class BoundedVector : public BoundedCapacity<N, Boost>
{
    std::array<T, N> data_{};
    std::size_t size_ = 0;

    void grow(std::size_t n) const
    {
        if (n <= N) return;
        if constexpr (Boost)
            throw std::length_error("full");
        else
            throw std::bad_alloc();
    }

public:
    using value_type = T;

    T* begin() noexcept { return data_.data(); }
    T* end() noexcept { return data_.data() + size_; }
    const T* begin() const noexcept { return data_.data(); }
    const T* end() const noexcept { return data_.data() + size_; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
    T& operator[](std::size_t i) noexcept { return data_[i]; }
    void reserve(std::size_t n) const { grow(n); }
    void push_back(const T& v)
    {
        grow(size_ + 1);
        data_[size_++] = v;
    }
    template <typename... Args>
    T& emplace_back(Args&&... args)
    {
        grow(size_ + 1);
        return data_[size_++] = T(std::forward<Args>(args)...);
    }
    T* erase(T* first, T* last) noexcept
    {
        size_ = static_cast<std::size_t>(std::move(last, end(), first) - begin());
        return first;
    }
};

// A range that grows past its `static_capacity`, as `boost::container::small_vector` does
class GrowingVector
{
    std::vector<int> data_;

public:
    static constexpr std::size_t static_capacity = 2;
    using value_type = int;
    std::size_t capacity() const noexcept { return data_.capacity(); }
    auto begin() const noexcept { return data_.begin(); }
    auto end() const noexcept { return data_.end(); }
    std::size_t size() const noexcept { return data_.size(); }
    void clear() noexcept { data_.clear(); }
    void push_back(int v) { data_.push_back(v); }
};

// A map of two members at most, whose `emplace` keeps the first value of a key
class BoundedMap
{
    std::array<std::pair<std::string, int>, 2> data_{};
    std::size_t size_ = 0;

public:
    using value_type = std::pair<std::string, int>;
    static constexpr std::size_t capacity() noexcept { return 2; }
    const value_type* begin() const noexcept { return data_.data(); }
    const value_type* end() const noexcept { return data_.data() + size_; }
    value_type* begin() noexcept { return data_.data(); }
    value_type* end() noexcept { return data_.data() + size_; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
    void push_back(const value_type& kv) { emplace(kv.first, kv.second); }
    template <typename K>
    void emplace(K&& key, int value)
    {
        if (std::ranges::any_of(*this, [&](const value_type& kv) { return kv.first == key; })) return;
        if (size_ == 2) throw std::length_error("full");
        data_[size_++] = {std::string(std::forward<K>(key)), value};
    }
};

// bounded ranges whose elements the read keeps for a keyword that needs the text of each one
struct HalvesHolder
{
    BoundedVector<std::tuple<std::string, double>, 2, true> m;
};
template <>
inline constexpr auto yyjson::annotations<HalvesHolder> =
    yyjson::annotate(yyjson::field("m", yyjson::additional_properties(yyjson::multiple_of(0.5))));
struct HalfRest
{
    double a = 0;
    BoundedVector<double, 2, true> rest;
};
template <>
inline constexpr auto yyjson::annotations<HalfRest> = yyjson::annotate(
    yyjson::as_array, yyjson::field("rest", yyjson::extra_items, yyjson::items(yyjson::multiple_of(0.5))));

// elements after the positions kept in a bounded range
template <bool Boost>
struct BoundedRest
{
    int a = 0;
    BoundedVector<int, 2, Boost> rest;
};
template <bool Boost>
inline constexpr auto yyjson::annotations<BoundedRest<Boost>> =
    yyjson::annotate(yyjson::as_array, yyjson::field("rest", yyjson::extra_items));
template <bool Boost>
struct HoldsBoundedRest
{
    BoundedRest<Boost> r;
};

template <bool Boost>
void expect_bounded_reads()
{
    using ints = BoundedVector<int, 2, Boost>;
    const auto exceeds = [](const std::string& error) {
        return error.starts_with("bad cast: expected an array of at most 2 elements");
    };
    EXPECT_TRUE(expect_direct_read<ints>("[]"));
    EXPECT_TRUE(expect_direct_read<ints>("[1,2]"));
    EXPECT_TRUE(expect_direct_read<std::vector<ints>>("[[1],[2,3]]"));
    EXPECT_TRUE(expect_read_into(ints(), "[1,2]"));

    // the direct reader fails before the range throws, and `read<T>` throws the `bad_cast` that the cast gives
    EXPECT_FALSE(expect_direct_read<ints>("[1,2,3]"));
    EXPECT_FALSE(expect_direct_read<std::vector<ints>>("[[1],[2,3,4]]"));
    EXPECT_TRUE(exceeds(read_or_error([] { return yyjson::read<ints>("[1,2,3]"); })));
    EXPECT_TRUE(exceeds(read_or_error([] { return yyjson::read<std::vector<ints>>("[[1],[2,3,4]]"); })));
    auto full = ints();
    full.push_back(1);
    full.push_back(2);
    EXPECT_FALSE(expect_read_into(full, "[3,4,5]"));
    EXPECT_TRUE(exceeds(read_or_error([&] {
        yyjson::read_into("[3,4,5]", full);
        return full;
    })));

    // a variant passes over the range for an array beyond its capacity
    EXPECT_TRUE((expect_direct_read<std::vector<std::variant<ints, std::vector<int>>>>("[[1],[1,2,3],[]]")));

    // the elements after the positions of a struct read as an array, which fail at the array
    EXPECT_EQ(yyjson::read<BoundedRest<Boost>>("[0,1,2]").rest.size(), 2);
    EXPECT_FALSE(expect_direct_read<BoundedRest<Boost>>("[0,1,2,3]"));
    constexpr auto json = std::string_view(R"({"r":[0,1,2,3]})");
    const auto bad_cast_of = [](const auto& f) {
        try
        {
            f();
        }
        catch (const yyjson::bad_cast& e)
        {
            return e;
        }
        ADD_FAILURE() << "no exception";
        return yyjson::bad_cast("no exception");
    };
    const auto head = std::string("expected an array of at most 3 elements at /r");
    const auto note = std::format("; reading {}", yyjson::detail::type_name<BoundedRest<Boost>>());
    const auto read = bad_cast_of([&] { (void)yyjson::read<HoldsBoundedRest<Boost>>(json); });
    const auto into = bad_cast_of([&] {
        auto t = HoldsBoundedRest<Boost>();
        yyjson::read_into(json, t);
    });
    for (const auto& e : {read, into})
    {
        EXPECT_EQ(e.what(), head + " (line 1, column 6, pos 5)" + note);
        EXPECT_EQ(e.path(), "/r");
        EXPECT_EQ(e.position(), (yyjson::text_position{1, 6, 5}));
    }
    const auto cast = bad_cast_of([&] { (void)yyjson::read(json).cast<HoldsBoundedRest<Boost>>(); });
    EXPECT_EQ(cast.what(), head + note);
    EXPECT_EQ(cast.path(), "/r");
    const auto filled = yyjson::read<HoldsBoundedRest<Boost>>(R"({"r":[0,1,2]})");
    EXPECT_EQ(filled.r.rest.size(), 2);
    EXPECT_EQ(yyjson::read(R"({"r":[0,1,2]})").template cast<HoldsBoundedRest<Boost>>().r.rest.size(), 2);

    // an object of more members than the capacity fails before its members, as the cast of a document checks
    using members = BoundedVector<std::tuple<std::string, int>, 2, Boost>;
    const auto members_note = std::format("; reading {}", yyjson::detail::type_name<members>());
    for (const auto* object : {R"({"a":1,"b":2,"c":3})", R"({"a":"x","b":2,"c":3})"})
    {
        const auto direct = bad_cast_of([&] { (void)yyjson::read<members>(object); });
        EXPECT_EQ(direct.what(), "expected an object of at most 2 members (line 1, column 1, pos 0)" + members_note);
        const auto document = bad_cast_of([&] { (void)yyjson::read(object).template cast<members>(); });
        EXPECT_EQ(document.what(), "expected an object of at most 2 members" + members_note);
    }
    const auto two = yyjson::read<members>(R"({"a":1,"b":2})");
    ASSERT_EQ(two.size(), 2);
    EXPECT_EQ(*two.begin(), std::tuple(std::string("a"), 1));
    EXPECT_EQ(yyjson::read(R"({"a":1,"b":2})").template cast<members>().size(), 2);
    // a variant passes over the range to the next alternative
    using either = std::variant<members, std::map<std::string, int>>;
    EXPECT_EQ(yyjson::read<either>(R"({"a":1,"b":2,"c":3})").index(), 1);
    EXPECT_EQ(yyjson::read(R"({"a":1,"b":2,"c":3})").template cast<either>().index(), 1);
}

TEST(DirectReader, VariantsBySize)
{
    // a variant passes over a tuple or a `std::array` of another size
    using term = std::variant<std::tuple<double, std::uint32_t>, std::tuple<double, std::uint32_t, std::uint32_t>,
                              std::array<std::string, 3>, std::vector<double>>;
    EXPECT_TRUE(expect_direct_read<std::vector<term>>(R"([[1.5,0],[1.5,0,3],["a","b","c"],[1.5,0,3,4],[]])"));
    expect_direct_read<std::vector<term>>(R"([[1.5,"0"],[1.5,0,"3"]])");

    // an array that holds a container is not counted before the alternative is tried
    using nested = std::variant<std::tuple<std::vector<int>, int>, std::vector<std::vector<int>>>;
    EXPECT_TRUE(expect_direct_read<std::vector<nested>>("[[[1,2],3],[[1],[2],[3]],[[1],[2]]]"));
}

TEST(DirectReader, BoundedRanges)
{
    expect_bounded_reads<true>();
    expect_bounded_reads<false>();

    // the error of `yyjson::read<T>` and of the cast of a document, which must be the same
    const auto errors = [](auto type, std::string_view json, const auto&... policies) {
        using T = typename decltype(type)::type;
        auto messages = std::array<std::string, 2>();
        try
        {
            (void)yyjson::read<T>(json, policies...);
        }
        catch (const yyjson::bad_cast& e)
        {
            messages[0] = what_without_position(e);
        }
        try
        {
            (void)yyjson::read(json).template cast<T>(policies...);
        }
        catch (const yyjson::bad_cast& e)
        {
            messages[1] = what_without_position(e);
        }
        EXPECT_EQ(messages[0], messages[1]) << json;
        return messages[0];
    };

    // the capacity counts each member of the object, also one of a key given before
    const auto map_note = std::format("; reading {}", yyjson::detail::type_name<BoundedMap>());
    EXPECT_EQ(errors(std::type_identity<BoundedMap>{}, R"([["a",1],["a",2],["b",3]])"),
              "expected an array of at most 2 elements" + map_note);
    for (const auto* json : {R"({"a":1,"a":2,"b":3})", R"({"a":1,"b":3,"a":2})"})
        EXPECT_EQ(errors(std::type_identity<BoundedMap>{}, json), "expected an object of at most 2 members" + map_note);
    for (const auto& map :
         {yyjson::read<BoundedMap>(R"({"a":1,"a":2})"), yyjson::read(R"({"a":1,"a":2})").cast<BoundedMap>()})
    {
        ASSERT_EQ(map.size(), 1);
        EXPECT_EQ(map.begin()->second, 1);
    }
    // a duplicate key within the capacity is a duplicate, and an object over the capacity is too large first
    using members = BoundedVector<std::tuple<std::string, int>, 2, true>;
    const auto members_note = std::format("; reading {}", yyjson::detail::type_name<members>());
    EXPECT_EQ(errors(std::type_identity<members>{}, R"({"a":1,"a":2})", yyjson::reject_duplicates),
              "the object has a duplicate key at /a" + members_note);
    EXPECT_EQ(errors(std::type_identity<members>{}, R"({"a":1,"a":2,"b":3})", yyjson::reject_duplicates),
              "expected an object of at most 2 members" + members_note);

    // the read that keeps each element for a keyword checks the capacity as the read without the keyword
    const auto halves_note = std::format("; reading {}", yyjson::detail::type_name<decltype(HalvesHolder::m)>());
    EXPECT_EQ(yyjson::read<HalvesHolder>(R"({"m":{"a":0.5,"b":1}})").m.size(), 2);
    if constexpr (reads_directly)
    {
        EXPECT_TRUE(read_directly<HalvesHolder>(R"({"m":{"a":0.5,"b":1}})", yyjson::ReadFlag::NoFlag));
        EXPECT_TRUE(read_directly<HalfRest>("[1,0.5,1]", yyjson::ReadFlag::NoFlag));
    }
    EXPECT_EQ(errors(std::type_identity<HalvesHolder>{}, R"({"m":{"a":0.3}})"),
              "the number is not a multiple of 0.5 at /m/a; reading an element of the value at the key \"m\" of "
              "HalvesHolder");
    for (const auto* json : {R"({"m":{"a":0.5,"b":1,"c":1.5}})", R"({"m":{"a":"x","b":1,"c":1.5}})"})
        EXPECT_EQ(errors(std::type_identity<HalvesHolder>{}, json),
                  "expected an object of at most 2 members at /m" + halves_note);
    const auto half_note = std::format("; reading {}", yyjson::detail::type_name<HalfRest>());
    EXPECT_EQ(yyjson::read<HalfRest>("[1,0.5,1]").rest.size(), 2);
    for (const auto* json : {"[1,0.5,1,1.5]", R"([1,0.5,1,"x"])"})
        EXPECT_EQ(errors(std::type_identity<HalfRest>{}, json), "expected an array of at most 3 elements" + half_note);
    EXPECT_EQ(errors(std::type_identity<HalfRest>{}, "[1,0.3]"),
              "the number is not a multiple of 0.5 at /1; reading an element of HalfRest");

    // a `static_capacity` alone does not bound a range whose `capacity()` is not static
    static_assert(!yyjson::detail::bounded_range<GrowingVector>);
    for (const auto& v : {yyjson::read<GrowingVector>("[1,2,3]"), yyjson::read("[1,2,3]").cast<GrowingVector>()})
        EXPECT_TRUE(std::ranges::equal(v, std::vector{1, 2, 3}));
}

#endif

// NOLINTEND
