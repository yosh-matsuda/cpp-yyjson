#include "test_schema_common.hpp"

// NOLINTBEGIN

TEST(Schema, NumberKeywords)
{
    check<Numbers>({R"({"i":-2,"f":0.1,"d":-0.0,"u":7,"l":0})", R"({"i":8})", R"({"i":-4})", R"({"i":10})",
                    R"({"i":3})", R"({"f":1.4999999})", R"({"f":1.5})", R"({"f":0.09})", R"({"d":-0.5})",
                    R"({"d":2.5})", R"({"d":2.6})", R"({"d":0.25})", R"({"u":8})", R"({"l":-1})", R"({"l":1})"});
    // the type range of a float stays beside an exclusive bound
    EXPECT_NE(schema<Numbers>().find(R"("f":{"type":"number","minimum":0.1,"maximum":3.4028235e38,)"
                                     R"("exclusiveMaximum":1.5})"),
              std::string::npos);
    EXPECT_NE(schema<Numbers>().find(R"("i":{"type":"integer","minimum":-2,"maximum":2147483647,"exclusiveMaximum":10,)"
                                     R"("multipleOf":2,"default":0})"),
              std::string::npos);
}

// the read compares the JSON number with the bound of a float, as the validator does
TEST(Schema, FloatNumberKeywords)
{
    check<FloatAbove>({R"({"f":0.099999999})", R"({"f":0.0999999})", R"({"f":0.1})"});
    // `0.099999999` reads as the float of `0.1`, which `write` gives as `0.1`
    check<FloatNotAbove>({{R"({"f":0.099999999})", rounded}, R"({"f":0.0999999})", R"({"f":0.1})"});
    check<FloatUnder>({R"({"f":0.1})", R"({"f":0.09999999})", {R"({"f":0.099999999})", rounded}});
    EXPECT_NE(schema<FloatAbove>().find(R"("f":{"type":"number","minimum":0.1,)"), std::string::npos);
    EXPECT_NE(schema<FloatUnder>().find(R"("maximum":3.4028235e38,"exclusiveMaximum":0.1,)"), std::string::npos);
}

// the read compares the JSON number with the bound of a double, and takes a decimal multiple exactly
TEST(Schema, RealNumberKeywords)
{
    // each case gives the other properties, which the schema requires, a value that they accept
    check<RealNumbers>({R"({"top":9007199254740992,"tenth":0,"three":0})",
                        R"({"top":9007199254740993,"tenth":0,"three":0})",
                        R"({"top":0,"tenth":0.3,"three":0})",
                        R"({"top":0,"tenth":-0.3,"three":0})",
                        {R"({"top":0,"tenth":0.30000000000000004,"three":0})", inexact_multiple},
                        R"({"top":0,"tenth":0.35,"three":0})",
                        {R"({"top":0,"tenth":0,"three":9007199254740993})", exact_multiple},
                        R"({"top":0,"tenth":0,"three":9007199254740992})"});
    const auto emitted = schema<RealNumbers>();
    EXPECT_NE(emitted.find(R"("top":{"type":"number","minimum":-1.7976931348623157e308,"maximum":9007199254740992,)"),
              std::string::npos)
        << emitted;
    EXPECT_NE(emitted.find(R"("maximum":1.7976931348623157e308,"multipleOf":0.1,"default":0.0},"three")"),
              std::string::npos)
        << emitted;
    EXPECT_NE(emitted.find(R"("multipleOf":3,"default":0.0}},"required")"), std::string::npos) << emitted;
}

TEST(Schema, TextKeywords)
{
    check<Texts>({R"({"s":"ab","mail":"a@example.com","day":"2024-01-31","odd":1})",
                  R"({"s":"a"})",
                  R"({"s":"abcab"})",
                  R"({"s":"bab"})",
                  R"({"s":"aba"})",
                  R"({"s":"axb"})",
                  {R"({"s":"ab","mail":"none","day":"2024-01-31","odd":1})", format},
                  R"({"day":"2024-13-01"})",
                  R"({"day":"x"})",
                  {R"({"s":"ab","mail":"a@example.com","day":"2024-01-31","odd":2})", unchecked}});
    EXPECT_NE(schema<Texts>().find(R"("s":{"type":"string","minLength":2,"maxLength":4,"pattern":"^a",)"
                                   R"("allOf":[{"pattern":"b$"}]})"),
              std::string::npos);
    EXPECT_EQ(definition<Texts>(false)["properties"]["mail"]["format"].as<std::string>(), "email");
    EXPECT_NE(schema<Texts>().find(R"("odd":{"type":"integer","minimum":-2147483648,"maximum":2147483647})"),
              std::string::npos);
}

TEST(Schema, ListedValues)
{
    check<Listed>({R"({"c":3,"e":"x","h":"green","j":[1,2],"p":{"x":1,"y":1},"f":2})", R"({"c":4})", R"({"e":"z"})",
                   R"({"h":"red"})", R"({"j":[2,1]})", R"({"p":{"x":0,"y":0}})", R"({"p":{"x":0,"y":1}})",
                   R"({"f":0.1})", R"({"f":0.2})", R"({"f":2.0})"});
    EXPECT_NE(schema<Listed>().find(R"("enum":[0.1000000001,2]})"), std::string::npos);
    // `write` writes the float that the read keeps, and the keys of a struct in their order
#if CPPYYJSON_BACKEND_VERSION_HEX >= 0x000B00
    EXPECT_NE(schema<Listed>(yyjson::write_direction).find(R"("enum":[0.1,2.0]})"), std::string::npos);
#endif
    EXPECT_NE(schema<Listed>(yyjson::write_direction).find(R"("enum":[{"x":0,"y":0},{"x":1,"y":1}])"),
              std::string::npos);
    EXPECT_EQ(definition<Listed>(false)["properties"]["c"]["const"].as<int>(), 3);
}

TEST(Schema, NullableKeywords)
{
    check<NullKeys>({R"({"o":null,"n":null,"p":null,"v":[null,1]})", R"({"o":1,"n":1,"p":3})", R"({"o":0})",
                     R"({"o":3})", R"({"n":2})", R"({"p":2})", R"({"v":[2]})", R"({"v":[null]})"});
}

TEST(Schema, ElementKeywords)
{
    check<Elements>({R"({"v":[3],"t":[1,1,5],"a":[1,0,9],"s":["a","b"]})", R"({"v":[]})", R"({"v":[1]})",
                     R"({"v":[3,3,3]})", R"({"v":[3,3]})", R"({"v":[3,-1]})", R"({"v":[3,1,2,4,5]})",
                     R"({"t":[0,1,5]})", R"({"t":[1,6,5]})", R"({"t":[1,1,6]})", R"({"a":[0,0,0]})", R"({"a":[1,1,0]})",
                     R"({"s":["a","a"]})", R"({"s":["abc"]})"});
    const auto elements = definition<Elements>(false);
    EXPECT_EQ(elements["properties"]["t"]["prefixItems"][0]["minimum"].as<int>(), 1);
    EXPECT_EQ(elements["properties"]["t"]["prefixItems"][2]["maximum"].as<int>(), 5);
}

TEST(Schema, KeyKeywords)
{
    check<Keyed>({R"({"m":{"k":0},"h":{"red":5}})", R"({"m":{}})", R"({"m":{"k":1,"ka":2,"kb":3}})", R"({"m":{"x":1}})",
                  R"({"m":{"k":-1}})", R"({"h":{"green":1}})", R"({"h":{"red":6}})", R"({"m":[["k",1]]})",
                  R"({"m":[["x",1]]})", R"({"h":[["blue",1]]})", R"({"h":[["green",1]]})"});
}

TEST(Schema, Combinators)
{
    check<Combined>({R"({"n":4,"m":12,"s":"ab","v":[1,2],"deep":10})", R"({"n":5})", R"({"n":8})", R"({"m":11})",
                     R"({"m":3})", R"({"m":4})", R"({"s":"a"})", R"({"s":"ab"})", R"({"s":"b"})", R"({"v":[]})",
                     R"({"v":[1]})", R"({"v":[1,-1]})", R"({"v":[1,2,3,4]})", R"({"deep":20})", R"({"deep":0})",
                     R"({"deep":-10})"});
    const auto combined = definition<Combined>(false);
    EXPECT_TRUE(combined["properties"]["n"].contains("not"));
    EXPECT_TRUE(combined["properties"]["m"].contains("else"));
    EXPECT_EQ(combined["properties"]["s"]["oneOf"].size(), 2U);
}

TEST(Schema, StructConditions)
{
    check<Conditional>({R"({"a":1,"c":1,"p":{"x":0,"y":1}})", R"({"a":1,"d":1})", R"({"a":1,"c":1,"d":1})",
                        R"({"a":1})", R"({"a":2,"b":1,"c":1})", R"({"a":2,"c":1})", R"({"a":1,"b":1,"d":1})",
                        R"({"a":5,"c":1})", R"({"a":7,"c":1})", R"({"a":7,"d":1})", R"({"a":10,"c":1})",
                        R"({"a":-1,"c":1})", R"({"a":1,"c":1,"p":{"x":-1,"y":1}})",
                        R"({"a":1,"c":1,"p":{"x":0,"y":0}})"});
    const auto conditional = definition<Conditional>(false);
    EXPECT_NE(schema<Conditional>().find(R"("dependentRequired":{"b":["c"]},"oneOf":[{"required":["c"]},)"
                                         R"({"required":["d"]}])"),
              std::string::npos);
    EXPECT_EQ(conditional["properties"]["a"]["maximum"].as<int>(), 9);
}

TEST(Schema, Matches)
{
    check<Matching>({R"({"j":{"x":1,"y":2},"w":[0,255]})", R"({"j":1})", R"({"j":{"x":1}})", R"({"w":[256]})",
                     R"({"w":[-1]})", R"({"w":["a"]})"});
}

// NOLINTEND
