# Conditional and custom validation

A field can be valid on its own but invalid in context. Check [related keys](#require-a-field-when-another-field-is-true) on the enclosing object, [count matches](#count-matching-array-elements) on the array, or [apply a predicate](#check-the-input-array-and-the-converted-value) to the converted C++ value.

## Require a field when a flag is true { #require-a-field-when-another-field-is-true }

A local backup needs no storage bucket. A remote backup needs one. If the configuration names a bucket at all, its name must not be empty.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <optional>
#include <string>

struct Backup
{
    bool remote = false;
    std::optional<std::string> bucket;
};

template <>
inline constexpr auto yyjson::annotations<Backup> = yyjson::annotate(
    yyjson::field("remote", yyjson::default_),
    yyjson::field("bucket", yyjson::min_length(1)),
    yyjson::if_then_else(
        yyjson::if_(yyjson::required("remote"),
                    yyjson::property("remote", yyjson::const_(true))),
        yyjson::then(yyjson::required("bucket"))));

int main()
{
    const char* inputs[] = {
        "{}",
        R"({"remote":true})",
        R"({"remote":false,"bucket":""})",
        R"({"remote":true,"bucket":"archive"})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto backup = yyjson::read<Backup>(input);
            std::cout << yyjson::write(backup) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            if (!e.path().empty()) std::cout << e.path() << ": ";
            std::cout << e.message() << '\n';
        }
    }
}
```

```text
{}
the required key "bucket" is missing
/bucket: the string is shorter than the minimum length 1
{"remote":true,"bucket":"archive"}
```

Why put `required("remote")` **inside** `if_`? `property` tests a key only if it exists. Without that presence check, `{}` would match the condition and require a bucket. The default `false` initializes the C++ member but does not add a key to the input.

`then` requires the key, while `min_length(1)` checks its value even for a local backup. Here `bucket` is a `std::optional`, so the reader treats [an explicit `null` as missing](validation.md#null-in-a-stdoptional) by default.

Inside a condition, use the [JSON key after any rename](rules-conditions.md#conditions-between-fields). If the trigger is just the presence of a key, regardless of its value, use [`dependent_required`](rules-conditions.md#keys-that-need-other-keys).

## Count matching array elements

Every score must be between 0 and 100, but only two scores need to reach 80. Use `items` for the rule that applies to **every** element. Use `contains` with `min_contains` to count just the qualifying scores.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <vector>

struct Batch
{
    std::vector<int> scores;
};

template <>
inline constexpr auto yyjson::annotations<Batch> = yyjson::annotate(
    yyjson::field("scores", yyjson::required,
                  yyjson::items(yyjson::minimum(0), yyjson::maximum(100)),
                  yyjson::contains(yyjson::minimum(80)), yyjson::min_contains(2)));

int main()
{
    const char* inputs[] = {
        R"({"scores":[64,80,90]})",
        R"({"scores":[64,79,90]})",
        R"({"scores":[80,90,101]})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto batch = yyjson::read<Batch>(input);
            std::cout << yyjson::write(batch) << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
{"scores":[64,80,90]}
/scores: the array has fewer than 2 items that satisfy contains
/scores/2: the number is greater than the maximum 100
```

The second input fails at `/scores` because no single value is out of range. The last error names the offending element. For **exactly** two qualifying scores, add `yyjson::max_contains(2)`. `min_items(2)` alone would accept `[10,20]`: it checks length, not scores.

## Check the input array and the converted value

A review needs at least two distinct reviewers. Repeated names are fine, but an empty name is not. A [caster](caster.md) collects the names in a set, so two entries in the JSON array need not mean two reviewers.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <set>
#include <string>
#include <vector>

struct Reviewers
{
    std::set<std::string> names;
};

template <>
struct yyjson::caster<Reviewers>
{
    static Reviewers from_json(const std::vector<std::string>& names)
    {
        return {{names.begin(), names.end()}};
    }
};

bool enough(const Reviewers& reviewers)
{
    return reviewers.names.size() >= 2;
}

struct Review
{
    Reviewers reviewers;
};

template <>
inline constexpr auto yyjson::annotations<Review> = yyjson::annotate(
    yyjson::field("reviewers", yyjson::required,
                  yyjson::items(yyjson::min_length(1)),
                  yyjson::satisfies<enough>));

int main()
{
    const char* inputs[] = {
        R"({"reviewers":["Ana",""]})",
        R"({"reviewers":["Ana","Ana"]})",
        R"({"reviewers":["Ana","Bo","Ana"]})"
    };
    for (auto input : inputs)
    {
        try
        {
            auto review = yyjson::read<Review>(input);
            std::cout << review.reviewers.names.size() << " reviewers\n";
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
/reviewers/1: the string is shorter than the minimum length 1
/reviewers: the value does not satisfy the predicate
2 reviewers
```

`items` checks the [original JSON array](rules-constraints.md#input-json-and-the-converted-value), so the error points to the empty string at index 1. `satisfies<enough>` checks the `Reviewers` returned by the caster. Keep [predicates free of side effects](rules-checks.md#strings-constants-and-predicates): the reader may call them more than once.

The [read schema](schema-export.md#check-what-another-validator-will-enforce) describes an array of strings with `minLength: 1` on each item. It has no keyword for the C++ predicate, so `{"reviewers":["Ana","Ana"]}` passes the schema but fails the read.

Replacing the predicate with `min_items(2)` would count `"Ana"` twice. Adding `unique_items` would reject `["Ana","Bo","Ana"]` too. Use [those two constraints](rules-constraints.md#constraints-of-elements) instead of the predicate if you want to forbid duplicates.

## Reject an invalid calendar date

Use `format_assertion("date")` to reject February 29 in a year that is not a leap year. The built-in date check needs no regular expression engine.

```cpp
#include "cpp_yyjson.hpp"
#include <iostream>
#include <string>

struct Booking
{
    std::string day;
};

template <>
inline constexpr auto yyjson::annotations<Booking> = yyjson::annotate(
    yyjson::field("day", yyjson::required, yyjson::format_assertion("date")));

int main()
{
    for (auto input : {R"({"day":"2024-02-29"})", R"({"day":"2025-02-29"})"})
    {
        try
        {
            auto booking = yyjson::read<Booking>(input);
            std::cout << booking.day << '\n';
        }
        catch (const yyjson::bad_cast& e)
        {
            std::cout << e.path() << ": " << e.message() << '\n';
        }
    }
}
```

```text
2024-02-29
/day: the string does not have the format "date"
```

Change `format_assertion("date")` to `format("date")` and both dates print. Both annotations [export the same `"format": "date"`](schema-options.md#formats). JSON Schema 2020-12 treats `format` as an annotation by default. If another service must reject invalid dates, enable format checking in its validator and test it with the same two inputs.

For a [built-in format](rules-formats.md#formats) such as `date` or `uuid`, you can use the assertion directly. For a custom spelling such as `BK-1234`, [set up a pattern matcher](rules-formats.md#pattern-matcher) and anchor the pattern with `^` and `$` to match the whole string. To match **key names** instead, use [`pattern_properties`](validation.md#keys-that-a-pattern-matches).
