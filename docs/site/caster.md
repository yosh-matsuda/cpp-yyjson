# Write your first caster

Your server uses a Boolean to control logging, but its configuration file uses the strings `"on"` and `"off"`. A **caster** tells cpp-yyjson how to convert between the two representations.

If only the key name differs, [rename the field with an annotation](annotations.md). Here the value itself changes, so give the setting its own type, `Logging`. Other Boolean fields will still use JSON `true` and `false`.

## Translate a JSON string to a C++ value and back

Use this as `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run):

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>
#include <string_view>

struct Logging
{
    bool enabled;
};

template <>
struct yyjson::caster<Logging>
{
    static Logging from_json(std::string_view text)
    {
        if (text == "on") return {true};
        if (text == "off") return {false};
        throw yyjson::bad_cast("Expected 'on' or 'off'");
    }

    static std::string to_json(const Logging& logging)
    {
        return logging.enabled ? "on" : "off";
    }
};

struct Server
{
    Logging logging;
};

int main()
{
    auto server = yyjson::read<Server>(R"({"logging":"off"})");
    std::cout << std::boolalpha << server.logging.enabled << '\n';
    server.logging.enabled = true;
    std::cout << yyjson::write(server) << '\n';
}
```

```text
false
{"logging":"on"}
```

## JSON syntax and the caster's role { #who-handles-the-json-syntax }

cpp-yyjson parses the string before it calls `from_json`. The function sees `off` without the quotes. The `std::string_view` is valid only during the call. An unrecognized string throws `yyjson::bad_cast`.

`to_json` returns an ordinary C++ string. The library adds the quotes and escapes the text. The same caster works with `read<Server>` and with a [DOM](dom.md) value's `cast<Server>()`.

This form of caster is called a [translator](rules-casters.md#translator). If only one field needs a different representation, you can also [attach a caster to that field](cpp-type-conversions.md#customize-just-one-field). For a field that cannot be copied or moved, [read into it in place](rules-casters.md#reading-into-an-existing-field).

If the input can be either an array or an object, [inspect it with `json_view`](custom-conversions.md#read-a-host-list-in-two-formats). If you only need the sum of an array, [use an `array_sink`](custom-conversions.md#total-an-array-without-keeping-its-elements). When the output keys depend on the value, [write members with an emitter](custom-conversions.md#write-only-the-failed-checks).
