#include "test_schema_common.hpp"

// NOLINTBEGIN

TEST(Schema, ExtraKeys)
{
    check<ExtraKeyed>({R"({"name":"x","ab":1,"t_y":2.5})",
                       R"({"ab":1})",
                       R"({"name":"x","ab":-1})",
                       R"({"name":"x","abcd":1})",
                       R"({"name":"x","t_long":1})",
                       R"({"name":"x","t_y":-60})",
                       R"({"name":"x","t_x":-60})",
                       R"({"name":"x","t_x":3})",
                       {R"({"name":"x","t_x":null})", lenient_null},
                       R"({"name":"x","ab":null})",
                       R"({"name":"x","ab":"s"})",
                       R"({"name":1})",
                       R"({"name":"x","t_":null})"});
}

TEST(Schema, PatternKeys)
{
    const std::initializer_list<doc> docs = {R"({"l_b":3})",
                                             R"({"l_b":6})",
                                             R"({"l_bcd":1})",
                                             R"({"l_b":null})",
                                             R"({"l_a":null})",
                                             R"({"l_a":7})",
                                             R"({"l_a":3})",
                                             R"({"ab":null})",
                                             R"({"ab":[1]})",
                                             R"({"h_a":5})",
                                             R"({"h_a":null})",
                                             R"({"h_a":6})",
                                             R"({"x":1})",
                                             R"({"x":"s"})",
                                             R"({"X":"s"})",
                                             R"({"l_b":1,"ab":2,"x":"y"})",
                                             "{}"};
    check<Patterned>(docs);
    check<PatternedClosed>(docs);
    check<PatternedExtra>(docs);
    check<PatternedField>({R"({"p":[["a",1]]})", R"({"p":{"a":1}})", R"({"p":[["a","b"]]})", R"({"p":1})"});
    check<PatternedStruct>({R"({"p":{"n":1}})", R"({"p":{}})", R"({"p":{"n":null}})", R"({"p":1})"});
    check<PatternedOverlap>({R"({"pq":{"n":1}})", R"({"pq":{}})", R"({"pq":{"n":null}})", R"({"pr":{}})", "{}"});
    EXPECT_THROW((void)yyjson::read<PatternedStruct>(R"({"p":{}})"), yyjson::bad_cast);
    EXPECT_THROW((void)yyjson::read<PatternedOverlap>(R"({"pq":{"n":null}})"), yyjson::bad_cast);
}

TEST(Schema, KeyCounts)
{
    check<KeyCounted>({R"({"a":1,"b":2})", R"({"a":1,"c":2})", R"({"a":1,"p_x":2})", R"({"a":1,"b":2,"c":3})",
                       R"({"a":1,"b":2,"p_x":3})", R"({"a":1})", R"({"a":1,"b":2,"c":3,"d":4})",
                       R"({"a":1,"bcde":1,"c":1})", R"({"a":1,"B":1,"c":1})", R"({"a":1,"p_xy":1,"c":1})", "{}"});
    check<KeyCountedExtra>({R"({"a":1})", R"({"a":1,"b":null})", R"({"a":1,"p_x":2})", R"({"a":1,"b":1,"p_x":2})",
                            R"({"a":1,"b":1,"c":2,"p_x":3})", R"({"a":1,"bcde":1})", R"({"a":1,"p_xyz":1})", "{}"});
    EXPECT_EQ(definition<KeyCounted>(true)["minProperties"].as<int>(), 2);
}

TEST(Schema, KeyMapForm)
{
    EXPECT_EQ(schema<ExtraKeyed>(),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"schema_test.ExtraKeyed":)"
              R"({"type":"object","properties":{"name":{"type":"string","default":""},)"
              R"("t_x":{"type":"integer","minimum":-2147483648,"maximum":2147483647}},"required":["name"],)"
              R"("patternProperties":{"^t_":{"type":"number","minimum":-50,"maximum":1.7976931348623157e308}},)"
              R"("additionalProperties":{"type":"integer","minimum":0,"maximum":2147483647},)"
              R"("propertyNames":{"anyOf":[{"enum":["name","t_x"]},{"pattern":"^t_"},{"maxLength":3}]}}},)"
              R"("$ref":"#/$defs/schema_test.ExtraKeyed"})");
}

TEST(Schema, TransparentStructs)
{
    check<UserId>({"42", "-1", "9223372036854775808", "null", R"("42")", R"({"value":42})"});
    check<Order>({R"({"buyer":42,"watchers":[7],"roles":{"admin":1},"ranks":[[3,4]]})", R"({"buyer":"42"})",
                  R"({"watchers":[null]})", R"({"roles":{"admin":"x"}})", R"({"ranks":{"3":4}})",
                  R"({"ranks":[[3,"x"]]})", "{}"});
    check<OptionalId>({"null", "1", R"("1")"});
    check<OptionalIds>({"{}",
                        R"({"id":1})",
                        {R"({"id":null,"ids":[],"named":{},"sealed":[0]})", lenient_null},
                        R"({"id":"x"})",
                        R"({"ids":[null,1]})",
                        R"({"named":{"a":null,"b":2}})",
                        R"({"sealed":[1,2]})",
                        R"({"sealed":[1,null]})"});
    check<Count>({"0", "5", "-1", "null"});
    check<OptionalOne>({"null", "1", "2", R"("1")"});
    check<std::vector<OptionalOne>>({"[null,1]", "[2]", "[]"});
    check<std::vector<Count>>({"[0,5]", "[-1]", "[]"});
    check<Expr>({"[]", "[[],[[]]]", "[1]", "null", "{}"});
    EXPECT_EQ(schema<UserId>(),
              R"({"$schema":"https://json-schema.org/draft/2020-12/schema","$defs":{"schema_test.UserId":)"
              R"({"type":"integer","minimum":-9223372036854775808,"maximum":9223372036854775807}},)"
              R"("$ref":"#/$defs/schema_test.UserId"})");
    // a field of a transparent struct over a `std::optional` may be left out, and is no null
    const auto ids = definition<OptionalIds>(false);
    EXPECT_FALSE(required_keys(ids).contains("id"));
    EXPECT_EQ(ids["properties"]["id"]["not"]["type"].as<std::string>(), "null");
    EXPECT_FALSE(required_keys(definition<OptionalIds>(true)).contains("id"));
}

// NOLINTEND
