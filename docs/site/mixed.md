# Mix C++ and JSON values

Each server plugin has a name and settings. The name is always a string, but each plugin defines its own settings. Keep the name as a `std::string` and the settings as a `yyjson::value` until you know which plugin will use them.

## Convert just the part you recognize

Use this as `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run):

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Plugin
{
    std::string name;
    yyjson::value settings;
};

struct Cache
{
    int capacity;
};

int main()
{
    auto plugin = yyjson::read<Plugin>(
        R"({"name":"cache","settings":{"capacity":64,"unit":"MB"}})");

    if (plugin.name == "cache")
    {
        auto cache = plugin.settings.cast<Cache>();
        std::cout << cache.capacity << '\n';
    }
    std::cout << yyjson::write(plugin) << '\n';
}
```

```text
64
{"name":"cache","settings":{"capacity":64,"unit":"MB"}}
```

`cast<Cache>()` reads only `capacity` into a separate C++ object. It does not replace `plugin.settings`, so `unit` remains in the output. A plugin with a different name skips the cast and keeps its settings, even if they are an array or a string.

## Field contents and lifetime { #what-does-the-field-keep }

`yyjson::value` owns a copy of the JSON value. You can use it after the input text is gone. If the field must always be an object or an array, declare it as `yyjson::object` or `yyjson::array` instead. A different JSON kind then causes `read<Plugin>` to throw `yyjson::bad_cast`.

The field keeps only the contents of `settings`. To preserve unknown keys alongside `name` and `settings`, use [`extra_keys`](unknown-keys-and-values.md#keep-unknown-keys) or [edit the whole document](dom.md).
