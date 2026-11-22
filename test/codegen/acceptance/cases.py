from dataclasses import dataclass, field


DIALECT = "https://json-schema.org/draft/2020-12/schema"


@dataclass
class Case:
    name: str
    document: dict
    oracle: dict
    samples: list  # (JSON input, valid for the common model)
    writes: list = field(default_factory=list)  # (C++ setup, expected JSON or REJECT)
    probe: str = ""
    role: str = ""
    warnings: tuple = ()
    assert_formats: bool = False
    preserve: bool = False


REJECT = object()


def obj(properties, *required):
    schema = {"type": "object", "properties": properties, "additionalProperties": False}
    if required:
        schema["required"] = list(required)
    return schema


def schema_case(name, schema, samples, **kwargs):
    document = {"$schema": DIALECT, **schema}
    return Case(name, document, document, samples, **kwargs)


def openapi(version, schemas):
    return {"openapi": version, "info": {"title": "Acceptance", "version": "1"},
            "paths": {}, "components": {"schemas": schemas}}


def cases():
    integer = {"type": "integer"}
    presence = obj({"n": {**integer, "default": 5}, "quota": integer,
                    "patch": {"type": ["integer", "null"]}}, "n")
    samples = [({}, False), ({"n": 5, "quota": None}, False), ({"n": 5}, True),
               ({"n": 5, "patch": None}, True), ({"n": 5, "patch": 2}, True)]
    yield schema_case("presence", presence, samples, probe="PRESENCE",
                      writes=[("", {"n": 5}), ("null", {"n": 5, "patch": None}),
                              ("value", {"n": 5, "patch": 2})])
    yield schema_case("nested", obj({"inner": presence}, "inner"),
                      [({"inner": value}, valid) for value, valid in samples], probe="NESTED",
                      writes=[("", {"inner": {"n": 5}}), ("null", {"inner": {"n": 5, "patch": None}}),
                              ("value", {"inner": {"n": 5, "patch": 2}})])

    limit = {**integer, "minimum": 0, "default": -1}
    yield schema_case("limit", obj({"limit": limit}),
                      [({}, True), ({"limit": -1}, False), ({"limit": 3}, True)],
                      probe="LIMIT", writes=[("", {}), ("negative", REJECT), ("three", {"limit": 3})])
    yield schema_case("valid-default", obj({"limit": {**limit, "default": 3}}),
                      [({}, True), ({"limit": 3}, True), ({"limit": -1}, False)],
                      probe="LIMIT", writes=[("", {}), ("three", {"limit": 3}), ("negative", REJECT)])
    yield schema_case("required-limit", obj({"limit": limit}, "limit"),
                      [({}, False), ({"limit": -1}, False), ({"limit": 3}, True)])

    # Both alternatives accept tag "base" with a nonnegative n. Only Base accepts a negative n.
    base = obj({"tag": {"type": "string"}, "n": integer}, "tag", "n")
    sub = obj({"tag": {"type": "string"}, "n": {**integer, "minimum": 0}}, "tag", "n")
    for keyword in ("anyOf", "oneOf"):
        samples = [({"tag": "base", "n": 1}, keyword == "anyOf"),
                   ({"tag": "sub", "n": -1}, True), ({"tag": "base"}, False)]
        oracle = {keyword: [base, sub]}
        yield schema_case(keyword, oracle, samples)
        refs = {tag: f"#/components/schemas/{tag.title()}" for tag in ("base", "sub")}
        union = {keyword: [{"$ref": ref} for ref in refs.values()],
                 "discriminator": {"propertyName": "tag", "mapping": refs}}
        doc = openapi("3.1.0", {"Base": base, "Sub": sub, "Root": union})
        yield Case(keyword + "-discriminator", doc, oracle, samples)

    for annotation, role in (("readOnly", "response"), ("writeOnly", "request")):
        common = obj({"id": integer})
        schema = obj({"id": {**integer, annotation: True}}, "id")
        pointer = "/components/schemas/Root/properties/id/" + annotation
        yield Case(annotation, openapi("3.0.3", {"Root": schema}), common,
                   [({}, True), ({"id": 8}, True), ({"id": None}, False)],
                   writes=[("", {})], role=role,
                   warnings=((pointer, "accepts-invalid", "read:" + role),
                             (pointer, "output-unchecked", "write:" + role)))


def generator_cases():
    bound = 9007199254740993
    yield schema_case("integer-bound", obj({"n": {"type": "integer", "minimum": bound, "maximum": bound}}, "n"),
                      [({"n": n}, n == bound) for n in (bound - 1, bound, bound + 1)])
    for keyword in ("anyOf", "oneOf"):
        broad = obj({"n": {"type": "integer"}}, "n")
        narrow = obj({"n": {"type": "integer", "minimum": 0}}, "n")
        schema = {"$defs": {"Broad": broad, "Narrow": narrow},
                  keyword: [{"$ref": "#/$defs/Broad"}, {"$ref": "#/$defs/Narrow"}]}
        yield schema_case(keyword + "-refs", schema, [({"n": 1}, keyword == "anyOf"), ({"n": -1}, True)],
                          probe="UNION_ASSIGN", writes=[("overlap", {"n": 1} if keyword == "anyOf" else REJECT),
                                                        ("unique", {"n": -1})])
    present = obj({"enabled": {"type": "boolean", "default": False}, "x-y": {"type": "integer"}})
    present["dependentRequired"] = {"enabled": ["x-y"]}
    yield schema_case("dependent-default", present, [({}, True), ({"enabled": False}, False),
                                                      ({"enabled": False, "x-y": 3}, True)], preserve=True,
                      probe="DEPENDENT", writes=[("", {}), ("missing", REJECT), ("both", {"enabled": False, "x-y": 3})])
    ref = {"$ref": "#/$defs/a~1b"}
    node = obj({"class": {"type": "boolean"}, "class-": {"type": "string"}, "next": ref}, "class")
    yield schema_case("recursive-ref", {"$defs": {"a/b": node}, **ref},
                      [({"class": False, "class-": "x", "next": {"class": True}}, True),
                       ({"class": True, "next": {}}, False), ({"class": True, "next": None}, False)], preserve=True)
    yield schema_case("open", {"type": "object", "properties": {"extra": {"type": "boolean"}}},
                      [({"extra": True, "other": [None, 42]}, True), ({"extra": None}, False)], preserve=True)
    for assertion in (False, True):
        yield schema_case("ipv4-assertion" if assertion else "ipv4-annotation",
                          obj({"ip": {"type": "string", "format": "ipv4"}}, "ip"),
                          [({"ip": "192.0.2.1"}, True), ({"ip": "not an address"}, not assertion)],
                          assert_formats=assertion)
