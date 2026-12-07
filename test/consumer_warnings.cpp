#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include <cpp_yyjson_schema.hpp>

namespace consumer
{
    enum class status
    {
        open,
        closed
    };

    struct payload
    {
        std::vector<int> values;
    };

    struct record
    {
        int count;
        status state;
        std::optional<std::string> note;
        std::map<std::string, std::variant<int, std::tuple<int, int>>> groups;
        payload data;
    };
}  // namespace consumer

template <>
struct yyjson::caster<consumer::payload>
{
    static consumer::payload from_json(yyjson::json_view json)
    {
        return {(*json.as_object())["values"].cast<std::vector<int>>()};
    }

    static void to_json(yyjson::object_emitter& object, const consumer::payload& data)
    {
        object.emplace_array("values", [&](yyjson::array_emitter& array) {
            for (int value : data.values) array.emplace_back(value);
        });
    }
};

template <>
inline constexpr auto yyjson::annotations<consumer::record> =
    yyjson::annotate(yyjson::field("count", yyjson::minimum(0)));

namespace consumer
{
    using wrapped = yyjson::with_caster<int, yyjson::caster<int>>;
    static_assert(wrapped{1} == 1 && wrapped{1} < wrapped{2});
    template <typename T>
    concept comparable_to_wrapped = requires(T other) { wrapped{1} == other; };
    static_assert(!comparable_to_wrapped<yyjson::with_caster<int, void>>);

    std::string round_trip(std::string_view text) { return yyjson::write(yyjson::read<record>(text)); }

    std::string schema_with_example(std::string_view text)
    {
        auto schema = yyjson::json_schema<record>();
        schema.emplace("example", yyjson::read(text));
        return std::string(schema.write());
    }
}  // namespace consumer
