# Map and validate fields with annotations

A configuration file uses `hostName`, but your C++ member is named `host`. You also want to reject a missing port or a port outside the range 1–65535. Describe those rules once in `yyjson::annotations<Server>`.

## Read a valid configuration and an invalid one

Use this as `main.cpp` in the [Quick start project](quick-start.md#2-build-and-run):

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Server
{
    std::string host;
    int port;
};

template <>
inline constexpr auto yyjson::annotations<Server> = yyjson::annotate(
    yyjson::field("host", yyjson::rename("hostName")),
    yyjson::field("port", yyjson::required,
                  yyjson::minimum(1), yyjson::maximum(65535)));

int main()
{
    auto server = yyjson::read<Server>(
        R"({"hostName":"localhost","port":443})");
    std::cout << server.host << '\n';
    std::cout << yyjson::write(server) << '\n';

    try
    {
        auto other = yyjson::read<Server>(
            R"({"hostName":"localhost","port":0})");
        std::cout << other.port << '\n';
    }
    catch (const yyjson::bad_cast& e)
    {
        if (!e.path().empty()) std::cout << e.path() << ": ";
        std::cout << e.message() << '\n';
    }
}
```

```text
localhost
{"hostName":"localhost","port":443}
/port: the number is less than the minimum 1
```

`field` takes the C++ member name. `rename` sets the JSON key for both reading and writing. The second read fails because `0` is below the inclusive minimum. The JSON Pointer `/port` tells you which value failed.

In the first input, change `"hostName"` to `"host"` and run the program. The reader ignores the unknown key, so `server.host` stays empty.

To see the error, replace the declaration of `other` inside `try` with the following code. It reads the same input with [`yyjson::reject_unknown_keys`](unknown-keys-and-values.md#reject-unknown-keys), so the existing `catch` block prints the error at `/host`.

```cpp
auto other = yyjson::read<Server>(
    R"({"host":"localhost","port":443})", yyjson::reject_unknown_keys);
```

Build and run again. The last line now reads:

```text
/host: the object has a key that is not allowed
```

## Try leaving out the port

Restore the original program. Replace only the second input with `{"hostName":"localhost"}`. The last line changes to:

```text
the required key "port" is missing
```

For a missing key, the error points to the object that should contain it. Here that is the root object, whose JSON Pointer is empty. `required` makes this read fail. The range checks alone do not require the key. You can also [require it based on another field](validation-recipes.md#require-a-field-when-another-field-is-true).

The constraints apply when you read. If your program changes `server.port`, use `yyjson::write(server, yyjson::with_validation)` to [check the value before writing](validation-and-errors.md#validate-before-writing).

You can also [export the rules as JSON Schema](schema-export.md). If JSON and C++ represent a value differently, a [caster](caster.md) can convert between them. For example, a logging setting can use `"on"` in JSON and `true` in C++. You can [check the input or the converted value](validation-recipes.md#check-the-input-array-and-the-converted-value).
