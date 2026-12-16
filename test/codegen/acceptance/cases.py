import json
from dataclasses import dataclass, field
from pathlib import Path


DIALECT = "https://json-schema.org/draft/2020-12/schema"
DRAFT7 = "http://json-schema.org/draft-07/schema"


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
    presence_defaults: tuple = ()
    source_bytes: bytes | None = None
    resources: dict = field(default_factory=dict)
    fields: list = field(default_factory=list)  # (JSON input, probe output) for the read model
    no_pattern: bool = False
    neutral: bool = False  # Generate again without $comment and compare every operation except the schemas.
    # Samples and writes where Python's re and ECMA-262 disagree. Only the probe judges them, by hand.
    ecma_samples: list = field(default_factory=list)  # (Raw JSON input, valid)
    ecma_writes: list = field(default_factory=list)  # (C++ setup, expected JSON or REJECT)
    # The (schema operation, source pointer) of each pattern value that the write schema wraps in [written, read].
    pattern_wrappers: frozenset = frozenset()
    normalized_schema: dict | None = None


REJECT = object()


@dataclass(frozen=True)
class Raw:
    """A sample that the probe reads as this JSON text, which a Python value cannot keep: a key order or an escape."""
    text: str

    @property
    def value(self):
        return json.loads(self.text)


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


def cases(*, legacy=False):
    integer = {"type": "integer"}
    presence = obj({"n": {**integer, "default": 5}, "quota": integer,
                    "patch": {"type": ["integer", "null"]}}, "n")
    samples = [({}, False), ({"n": 5, "quota": None}, False), ({"n": 5}, True),
               ({"n": 5, "patch": None}, True), ({"n": 5, "patch": 2}, True)]
    if not legacy:
        samples += [({"n": 5, "quota": 0}, True), ({"n": 5, "quota": "x"}, False), ({"n": 5, "extra": 1}, False)]
    writes = [("", {"n": 5}), ("null", {"n": 5, "patch": None}), ("value", {"n": 5, "patch": 2})]
    if not legacy:
        writes.append(("zero", {"n": 5, "quota": 0}))
    yield schema_case("presence", presence, samples, probe="PRESENCE",
                      writes=writes)
    yield schema_case("nested", obj({"inner": presence}, "inner"),
                      [({"inner": value}, valid) for value, valid in samples] +
                      ([] if legacy else [({}, False), ({"inner": None}, False), ({"inner": {"n": 5}, "extra": 1}, False)]),
                      probe="NESTED", writes=[(setup, {"inner": output}) for setup, output in writes])

    limit = {**integer, "minimum": 0, "default": -1}
    yield schema_case("limit", obj({"limit": limit}),
                      [({}, True), ({"limit": -1}, False), ({"limit": 3}, True)],
                      probe="LIMIT", writes=[("", {}), ("negative", REJECT), ("three", {"limit": 3})])
    yield schema_case("valid-default", obj({"limit": {**limit, "default": 3}}),
                      [({}, True), ({"limit": 3}, True), ({"limit": -1}, False)],
                      probe="LIMIT", writes=[("", {}), ("three", {"limit": 3}), ("negative", REJECT)])
    yield schema_case("required-limit", obj({"limit": limit}, "limit"),
                      [({}, False), ({"limit": -1}, False), ({"limit": 3}, True)],
                      probe="" if legacy else "REQUIRED_LIMIT",
                      writes=[] if legacy else [("negative", REJECT), ("three", {"limit": 3})])

    # Both alternatives accept tag "base" with a nonnegative n. Only Base accepts a negative n.
    base = obj({"tag": {"type": "string"}, "n": integer}, "tag", "n")
    sub = obj({"tag": {"type": "string"}, "n": {**integer, "minimum": 0}}, "tag", "n")
    for keyword in ("anyOf", "oneOf"):
        samples = [({"tag": "base", "n": 1}, keyword == "anyOf"),
                   ({"tag": "sub", "n": -1}, True), ({"tag": "base"}, False)]
        oracle = {keyword: [base, sub]}
        options = {} if legacy else dict(probe="TAG_UNION", writes=[
            ("overlap", {"tag": "base", "n": 1} if keyword == "anyOf" else REJECT),
            ("unique", {"tag": "sub", "n": -1})])
        yield schema_case(keyword, oracle, samples, **options)
        refs = {tag: f"#/components/schemas/{tag.title()}" for tag in ("base", "sub")}
        union = {keyword: [{"$ref": ref} for ref in refs.values()],
                 "discriminator": {"propertyName": "tag", "mapping": refs}}
        doc = openapi("3.1.0", {"Base": base, "Sub": sub, "Root": union})
        warnings = () if legacy else tuple(("/components/schemas/Root/discriminator", "metadata-loss", op)
                                           for op in ("schema-read", "schema-write"))
        yield Case(keyword + "-discriminator", doc, oracle, samples, warnings=warnings, **options)

    for annotation, role in (("readOnly", "response"), ("writeOnly", "request")):
        schema = obj({"id": {**integer, annotation: True}}, "id")
        common = obj(schema["properties"])
        pointer = "/components/schemas/Root/properties/id/" + annotation
        yield Case(annotation, openapi("3.0.3", {"Root": schema}), common,
                   [({}, True), ({"id": 8}, True), ({"id": None}, False)],
                   writes=[("", {})] if legacy else [("", {}), ("id", {"id": 8})], role=role,
                   probe="" if legacy else "ROLE",
                   warnings=((pointer, "accepts-invalid", "read:" + role),
                             (pointer, "output-unchecked", "write:" + role)))


def generator_cases():
    for dialect in (DIALECT, DRAFT7):
        for keyword in ("anyOf", "oneOf"):
            second = {"minLength": 4, "pattern": "^[a-z]"}
            branches = [{"enum": ["red", "rose"]}, {"type": "string", **second}]
            body = {keyword: branches, "default": "red"}
            normalized = {"type": "string", keyword: [branches[0], second], "default": "red"}
            schema = {"$schema": dialect, **obj({"text": body})}
            yield Case(("draft7-" if dialect == DRAFT7 else "") + "strings-" + keyword, schema, schema,
                       [({}, True), ({"text": None}, False), ({"text": "red"}, True), ({"text": "blue"}, True),
                        ({"text": "rose"}, keyword == "anyOf"), ({"text": "x"}, False), ({"text": "1234"}, False)],
                       writes=[("", {}), ("red", {"text": "red"}), ("blue", {"text": "blue"}), ("x", REJECT),
                               ("rose", {"text": "rose"} if keyword == "anyOf" else REJECT)],
                       probe="STRING_GROUP", normalized_schema={"$schema": dialect, **obj({"text": normalized})})
    for dialect in (DIALECT, DRAFT7):
        for keyword in ("anyOf", "oneOf"):
            groups = [{"required": ["a"]}, {"required": ["b", "unit"]}]
            both = keyword == "anyOf"
            schema = {"$schema": dialect, **obj({"a": {"type": ["string", "null"], "default": "v"},
                                                  "b": {"type": "boolean"}, "unit": {"type": "string"}}),
                      keyword: groups}
            document = {**schema, keyword: [{**groups[0], "properties": {"a": {}}}, groups[1]]}
            yield Case(("draft7-" if dialect == DRAFT7 else "") + "presence-" + keyword, document, document,
                       [({}, False), ({"b": False}, False), ({"a": None}, True), ({"a": "v"}, True),
                        ({"b": False, "unit": "kg"}, True), ({"a": None, "unit": "kg", "b": False}, both)],
                       writes=[("", REJECT), ("a", {"a": "v"}), ("null", {"a": None}),
                               ("both", {"a": None, "b": False, "unit": "kg"} if both else REJECT)],
                       probe="GROUP_PRESENCE", preserve=True, normalized_schema=schema,
                       presence_defaults=("/properties/a/default",))
            repeated = {**schema, keyword: [groups[0], groups[0]]}
            yield Case(("draft7-" if dialect == DRAFT7 else "") + "duplicate-groups-" + keyword,
                       repeated, repeated, [({}, False), ({"a": None}, both), ({"a": "v"}, both)],
                       writes=[("", REJECT), ("a", {"a": "v"} if both else REJECT),
                               ("null", {"a": None} if both else REJECT)],
                       probe="GROUP_PRESENCE", preserve=True, normalized_schema=repeated,
                       presence_defaults=("/properties/a/default",))
    integer = {"type": "integer", "minimum": 0, "maximum": 10}
    base = {"type": "object", "properties": {"n": integer}, "required": ["n"]}
    fields = {"patch": {**integer, "type": ["integer", "null"]}, "quota": integer}
    for dialect, defs in ((DIALECT, "$defs"), (DRAFT7, "definitions")):
        product = {"$schema": dialect, defs: {"Base": base},
                   "allOf": [{"$ref": f"#/{defs}/Base"}, {"type": "object", "properties": fields}]}
        yield Case("open-product-" + defs.lstrip("$"), product, product,
                   [({}, False), ({"n": None}, False), ({"n": 5}, True), ({"n": 5, "patch": None}, True),
                    ({"n": 5, "quota": None}, False), ({"n": 5, "other": ["x"]}, True)],
                   writes=[("", {"n": 5}), ("null", {"n": 5, "patch": None}), ("zero", {"n": 5, "quota": 0})],
                   probe="PRESENCE", preserve=True,
                   normalized_schema={"$schema": dialect, **base, "properties": {**fields, **base["properties"]}})
        closed = {"$schema": dialect, **obj({**fields, "n": integer}, "n")}
        for site in ("outer", "operand"):
            if site == "outer":
                document = {**product, **obj({"n": True, "patch": {}, "quota": True})}
            else:
                operand = obj({"n": {}, **fields})
                document = {**product, "additionalProperties": True,
                            "allOf": [{"$ref": f"#/{defs}/Base"}, operand]}
            yield Case("closed-product-" + site + "-" + defs.lstrip("$"), document, document,
                       [({}, False), ({"n": 5}, True), ({"n": -1}, False), ({"n": 5, "patch": None}, True),
                        ({"n": 5, "quota": None}, False), ({"n": 5, "other": 1}, False)],
                       writes=[("", {"n": 5}), ("null", {"n": 5, "patch": None}), ("zero", {"n": 5, "quota": 0})],
                       probe="PRESENCE", preserve=True, normalized_schema=closed)
    for version, constraint in (("3.0.3", lambda tag: {"enum": [tag]}), ("3.1.0", lambda tag: {"const": tag})):
        members = {f"f{i}": {"type": "integer"} for i in range(16)}
        schemas = {tag: obj({**members, "tag": {"type": "string", **constraint(tag)}}, *members, "tag")
                   for tag in ("A", "B")}
        oracle = {"oneOf": list(schemas.values())}
        refs = {tag: "#/components/schemas/" + tag for tag in schemas}
        schemas["Root"] = {"oneOf": [{"$ref": ref} for ref in refs.values()],
                           "discriminator": {"propertyName": "tag", "mapping": refs}}
        fields = dict.fromkeys(members, 0)
        samples = [({**fields, "tag": tag}, tag != "Z") for tag in ("A", "B", "Z")] + [(fields, False)]
        yield Case("wide-discriminator-" + version, openapi(version, schemas), oracle, samples,
                   probe="WIDE_DISCRIMINATOR", preserve=True,
                   writes=[("A", {**fields, "tag": "A"}), ("B", {**fields, "tag": "B"}), ("Z", REJECT)],
                   warnings=tuple(("/components/schemas/Root/discriminator", "metadata-loss", op)
                                  for op in ("schema-read", "schema-write")))
    bounded = {"$schema": DRAFT7, "definitions": {"Names": {
        "type": "array", "items": {"type": "string"}, "minItems": 1.0, "maxItems": 2}},
        **obj({"textures": {"$ref": "#/definitions/Names", "maxItems": 0}}, "textures")}
    yield Case("draft7-string-array-bounds", bounded, bounded,
               [({}, False), ({"textures": []}, False), ({"textures": ["oak", "oak"]}, True),
                ({"textures": ["oak", "oak", "pine"]}, False), ({"textures": [1]}, False)],
               writes=[("", REJECT), ("one", {"textures": ["oak"]}), ("three", REJECT)],
               probe="TEXTURES", preserve=True)
    retrieval = "https://example.test/retrieval/"
    canonical = "https://example.test/canonical/"
    pointer = "#/definitions/Count"
    source = {"$schema": DRAFT7, **obj({"limit": {
        "$ref": retrieval + "alias.json" + pointer, "type": "boolean", "default": False}})}
    for label, declared in (("retrieval", {}), ("id", {"$id": canonical + "alias.json"})):
        alias = {"$schema": DRAFT7, **declared, "definitions": {"Count": {
            "$ref": "leaf.json" + pointer, "enum": [0], "default": 0}}}
        resources = {retrieval + "alias.json": ("alias-resource.json", alias)}
        for uri, name, value in ((retrieval, "retrieved.json", 3), (canonical, "declared.json", -1)):
            resources[uri + "leaf.json"] = (name, {"$schema": DRAFT7, "definitions": {"Count": {
                "type": "integer", "minimum": value, "maximum": value, "default": value}}})
        valid = -1 if declared else 3
        yield Case("draft7-external-" + label, source, source,
                   [({}, True), ({"limit": 3}, valid == 3), ({"limit": -1}, valid == -1),
                    ({"limit": 0}, False), ({"limit": False}, False), ({"limit": None}, False)],
                   writes=[("", {}), ("three", {"limit": 3} if valid == 3 else REJECT),
                           ("negative", {"limit": -1} if valid == -1 else REJECT)],
                   probe="LIMIT", resources=resources)
    base = "https://example.test/contracts/service"
    ref = {"$ref": base + "#/definitions/alias", "type": "boolean", "default": True}
    schema = {"$schema": DRAFT7, "$id": base, "definitions": {
        "alias": {"$ref": "#/definitions/a~1b~0%2520", "$id": "ignored", "enum": [False]},
        "a/b~%20": {"type": "string", "enum": ["service"], "examples": ["service"]},
        "unused": {"$ref": "absent.json"}}, **obj({"entrypoint": ref})}
    yield Case("draft7-local-ref", schema, schema,
               [({}, True), ({"entrypoint": "service"}, True), ({"entrypoint": False}, False),
                ({"entrypoint": "bad"}, False), ({"entrypoint": None}, False)], probe="ENTRYPOINT", preserve=True,
               writes=[("", {}), ("service", {"entrypoint": "service"}), ("bad", REJECT)])
    bound = {"type": "integer", "minimum": 0, "maximum": 3, "default": 3}
    schema = {"$schema": DRAFT7, "definitions": {"Count": bound},
              **obj({"limit": {"$ref": "#/definitions/Count", "default": 0}})}
    yield Case("draft7-ref-default", schema, schema,
               [({}, True), ({"limit": 3}, True), ({"limit": 0}, True), ({"limit": -1}, False),
                ({"limit": None}, False)], probe="LIMIT",
               writes=[("", {}), ("three", {"limit": 3}), ("negative", REJECT)])
    schema = {"$schema": DRAFT7, "$id": "urn:test:service", **obj({
        "entrypoint": {"type": "string", "enum": ["service"], "examples": ["service", "not in enum"]}})}
    yield Case("draft7-annotations", schema, schema,
               [({}, True), ({"entrypoint": "service"}, True), ({"entrypoint": "not in enum"}, False),
                ({"entrypoint": None}, False), ({"extra": 1}, False)],
               writes=[("", {}), ("service", {"entrypoint": "service"}), ("bad", REJECT)],
               probe="ENTRYPOINT", preserve=True)
    yield from draft7_object_cases()
    yield from draft7_recursive_cases()
    yield from draft7_nullable_cases()
    yield from container_default_cases()
    yield from scalar_array_default_cases()
    yield from array_cases()
    yield from map_cases()
    yield from string_cases()
    yield from pattern_cases()
    yield from long_text_cases()
    yield from number_cases()
    yield from comment_cases()
    yield from any_cases()
    yield from unique_cases()
    yield from kind_union_cases()
    yield from tagged_union_cases()
    yield from examples_cases()
    yield from count_cases()
    enum = {"enum": ["on", "off"]}
    yield schema_case("inferred-enum", obj({"mode": enum, "tags": {"type": "array", "items": enum},
                                           "labels": pattern_map(enum), "maybe": {"oneOf": [enum, {"type": "null"}]}}, "mode"),
                      [({"mode": x}, x in ("on", "off")) for x in ("on", "off", "other", None, 1)] +
                      [({"mode": "on", "tags": ["other"]}, False), ({"mode": "off", "labels": {"x": "on"}}, True),
                       ({"mode": "on", "maybe": None}, True), ({"mode": "on", "maybe": "other"}, False)],
                      probe="INFERRED_ENUM", writes=[("good", {"mode": "on"}), ("bad", REJECT),
                                                     ("bad-tag", REJECT), ("bad-label", REJECT)])
    yield from const_cases()
    large = 9007199254740993
    fields = {"version": {"const": "v1", "examples": [{"const": True}]}, "flag": {"const": False},
              "n": {"const": large}, "x": {"anyOf": [{"$ref": "#/definitions/U"}, {"type": "null"}]}}
    schema = {"$schema": DRAFT7, "definitions": {"U": {"oneOf": [{"const": False}, {"const": 1}]}},
              **obj(fields, "version", "flag", "n")}
    valid = {"version": "v1", "flag": False, "n": large}
    yield Case("inferred-const", schema, schema,
               [(valid, True), ({**valid, "n": large-1}, False), ({**valid, "flag": 0}, False),
                ({**valid, "version": "v2"}, False)] + [({**valid, "x": x}, ok) for x, ok in
                [(None, True), (False, True), (1, True), (True, False), (2, False)]],
               source_bytes=json.dumps(schema).replace(str(large), str(large) + ".0").encode(),
               probe="INFERRED_CONST", writes=[("good", valid), ("near", REJECT), ("flag", REJECT),
                                               ("version", REJECT), ("null", {**valid, "x": None})])
    yield from number_const_cases()
    yield from pattern_map_cases()
    yield from pattern_object_cases()
    yield from pattern_combo_cases()
    yield from ref_sibling_cases()
    yield from root_id_cases()
    yield from const_union_cases()
    yield from unknown_keyword_cases()
    yield from string_key_cases()
    yield from deprecated_cases()
    yield from union_default_cases()
    mode = {"type": ["string", "null"], "enum": ["on", "off"]}
    bounds = {"type": "integer", "exclusiveMinimum": -2, "exclusiveMaximum": 2}
    oracle = obj({"mode": mode, "n": bounds}, "n")
    for version in ("3.0.3", "3.1.1"):
        source = (obj({"mode": {"type": "string", "nullable": True, "enum": ["on", "off"]},
                       "n": {"type": "integer", "minimum": -2, "maximum": 2,
                             "exclusiveMinimum": True, "exclusiveMaximum": True}}, "n")
                  if version == "3.0.3" else oracle)
        yield Case("bounds-" + version, openapi(version, {"Root": source}), oracle,
                   [({"n": n}, -2 < n < 2) for n in range(-2, 3)] +
                   [({"n": 0, "mode": x}, x in ("on", "off")) for x in (None, "on", "off", "no")],
                   probe="DIALECT_BOUNDS", preserve=True,
                   writes=[("zero", {"n": 0}), ("low", REJECT), ("high", REJECT), ("null", REJECT),
                           ("on", {"n": 0, "mode": "on"})])
    null = obj({"nothing": {"type": "null"}, "flag": {"type": ["boolean", "null"]}})
    yield Case("openapi-null", openapi("3.1.1", {"Root": null}), null,
               [({}, True), ({"nothing": None}, True), ({"nothing": False}, False),
                ({"flag": None}, True), ({"flag": True}, True)], preserve=True,
               probe="NULL_ONLY", writes=[("", {}), ("null", {"nothing": None})])
    scalar = {"type": "string", "enum": ["on", "off"]}
    ref = {"$ref": "#/components/schemas/Mode"}
    for version in ("3.0.3", "3.1.1"):
        field = {**ref, "nullable": True, "enum": ["off"]} if version == "3.0.3" else ref
        schemas = {"Root": obj({"mode": field}, "mode"), "Mode": {"$ref": "#/components/schemas/State"},
                   "State": scalar, "Unused": obj({})}
        yield Case("scalar-ref-" + version, openapi(version, schemas), obj({"mode": scalar}, "mode"),
                   [({}, False), ({"mode": None}, False), ({"mode": "on"}, True), ({"mode": "bad"}, False)],
                   probe="SCALAR_REF", writes=[("on", {"mode": "on"}), ("bad", REJECT)])
    ref = {"$ref": "#/components/schemas/Alias"}
    pointer = "/components/schemas/Limit/default"
    standalone = tuple((pointer, "metadata-loss", op) for op in ("schema-read", "schema-write"))
    for label, default in (("valid", 3), ("sentinel", -1), ("unrepresentable", "bad"), ("presence", 3),
                           ("nullable", None)):
        limit = {"type": "integer", "minimum": 0, "maximum": 10, "default": default}
        oracle = obj({"limit": limit})
        root = obj({"limit": ref})
        writes = [("", {}), ("negative", REJECT), ("three", {"limit": 3})]
        presence = label == "presence"
        if presence:
            root, oracle = ({"oneOf": [s, obj({})]} for s in (root, oracle))
            writes[0] = ("", REJECT)
        samples = [({}, not presence), ({"limit": 3}, True), ({"limit": -1}, False)]
        if label == "nullable":
            limit["type"] = ["integer", "null"]
            samples.append(({"limit": None}, True))
            writes.append(("null", {"limit": None}))
        schemas = {"Root": root, "Alias": {"$ref": "#/components/schemas/Limit"}, "Limit": limit}
        probe = {"presence": "REF_UNION", "unrepresentable": "REF_ABSENT", "nullable": "REF_NULLABLE"}.get(label, "REF_DEFAULT")
        yield Case("openapi-default-" + label, openapi("3.1.1", schemas), oracle, samples,
                   probe=probe, writes=writes, warnings=standalone, presence_defaults=(pointer,) if presence else ())
    directional = obj({"id": {"type": "boolean", "readOnly": True}}, "id")
    yield Case("openapi31-readOnly", openapi("3.1.1", {"Root": directional}), directional,
               [({}, False), ({"id": False}, True)], probe="ROLE", writes=[("", {"id": False})])
    a = obj({"a": {"type": "boolean", "default": False}})
    b = obj({"b": {"type": "boolean"}})
    alternatives = [{"$ref": "#/components/schemas/A"}, {"$ref": "#/components/schemas/B"}]
    schemas = {"A": a, "B": b, "Root": {"oneOf": alternatives}}
    yield Case("openapi-shared-default", openapi("3.1.1", schemas), {"oneOf": [a, b]},
               [({}, False), ({"a": False}, True), ({"b": False}, True)], probe="UNION_DEFAULT", preserve=True,
               presence_defaults=("/components/schemas/A/properties/a/default",),
               writes=[("", REJECT), ("false", {"a": False})])
    yield schema_case("oneOf-default", {"oneOf": [a, b]},
                      [({}, False), ({"a": False}, True), ({"a": True}, True), ({"b": False}, True)],
                      probe="UNION_DEFAULT", preserve=True, presence_defaults=("/oneOf/0/properties/a/default",),
                      writes=[("", REJECT), ("false", {"a": False})])
    inner = {"$ref": "#/$defs/Inner"}
    schema = {"$defs": {"Inner": a, "Outer": obj({"child": inner}, "child")},
              "oneOf": [{"$ref": "#/$defs/Outer"}, obj({"child": b}, "child")]}
    yield schema_case("oneOf-nested-ref-default", schema,
                      [({"child": {}}, False), ({"child": {"a": False}}, True), ({"child": {"b": True}}, True)],
                      probe="NESTED_UNION_DEFAULT", preserve=True,
                      presence_defaults=("/$defs/Inner/properties/a/default",),
                      writes=[("", REJECT), ("false", {"child": {"a": False}})])
    bound = 9007199254740993
    yield schema_case("integer-bound", obj({"n": {"type": "integer", "minimum": bound, "maximum": bound}}, "n"),
                      [({"n": n}, n == bound) for n in (bound - 1, bound, bound + 1)], probe="BOUND",
                      writes=[("bound", {"n": bound}), ("below", REJECT)])
    for keyword in ("anyOf", "oneOf"):
        broad = obj({"n": {"type": "integer"}}, "n")
        narrow = obj({"n": {"type": "integer", "minimum": 0}}, "n")
        schema = {"$defs": {"Broad": broad, "Narrow": narrow},
                  keyword: [{"$ref": "#/$defs/Broad"}, {"$ref": "#/$defs/Narrow"}]}
        yield schema_case(keyword + "-refs", schema, [({"n": 1}, keyword == "anyOf"), ({"n": -1}, True)],
                          probe="UNION_ASSIGN", writes=[("overlap", {"n": 1} if keyword == "anyOf" else REJECT),
                                                        ("unique", {"n": -1})])
    # Closed reads n as std::int64_t and Open keeps any n, so a large n matches one C++ type and both sources.
    integer = {"type": "integer"}
    schema = {"$defs": {"Closed": obj({"n": integer}, "n"),
                        "Open": {"type": "object", "properties": {"s": {"type": "string"}}}},
              "oneOf": [{"$ref": "#/$defs/Closed"}, {"$ref": "#/$defs/Open"}]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("oneOf-int64-overlap", schema,
                      [({"n": 1}, False), ({"s": "x"}, True), ({"n": 1, "s": "x"}, True),
                       ({"n": 2**63}, False, read), ({"n": -10**19}, False, read)],
                      probe="ONEOF_WIDE", writes=[("small", REJECT), ("text", {"s": "x"}),
                                                  ("big", {"n": 2**63}, write)])
    # The kind keys exclude each other, so only the rejection of a large n by Cat remains.
    animal = lambda kind, **more: {"type": "object", "required": ["kind"], "properties": {
        "kind": {"type": "string", "enum": [kind]}, **more}}
    schema = {"$defs": {"Cat": animal("cat", n=integer), "Dog": animal("dog")},
              "oneOf": [{"$ref": "#/$defs/Cat"}, {"$ref": "#/$defs/Dog"}]}
    yield schema_case("oneOf-int64-separated", schema,
                      [({"kind": "cat", "n": 1}, True), ({"kind": "dog", "n": 2**63}, True), ({"kind": "bird"}, False),
                       ({"kind": "cat", "n": 2**63}, True, ("/$defs/Cat/properties/n/type", "rejects-valid", "read"))],
                      probe="ONEOF_SEPARATED", writes=[("big", {"kind": "dog", "n": 2**63})])
    present = obj({"enabled": {"type": "boolean", "default": False}, "x-y": {"type": "integer"}})
    present["dependentRequired"] = {"enabled": ["x-y"]}
    yield schema_case("dependent-default", present, [({}, True), ({"enabled": False}, False),
                                                      ({"enabled": False, "x-y": 3}, True)], preserve=True,
                      presence_defaults=("/properties/enabled/default",),
                      probe="DEPENDENT", writes=[("", {}), ("missing", REJECT), ("both", {"enabled": False, "x-y": 3})])
    ref = {"$ref": "#/$defs/a~1b"}
    node = obj({"class": {"type": "boolean"}, "class-": {"type": "string"}, "next": ref}, "class")
    yield schema_case("recursive-ref", {"$defs": {"a/b": node}, **ref},
                      [({"class": False, "class-": "x", "next": {"class": True}}, True),
                       ({"class": True, "next": {}}, False), ({"class": True, "next": None}, False)], preserve=True,
                      probe="RECURSIVE", writes=[("", {"class": False}), ("child", {"class": False, "next": {"class": True}})])
    yield schema_case("open", {"type": "object", "properties": {"extra": {"type": "boolean"}}},
                      [({"extra": True, "other": [None, 42]}, True), ({"extra": None}, False)], preserve=True,
                      probe="OPEN_OBJECT", writes=[("known", {"extra": False})])
    for assertion in (False, True):
        yield schema_case("ipv4-assertion" if assertion else "ipv4-annotation",
                          obj({"ip": {"type": "string", "format": "ipv4"}}, "ip"),
                          [({"ip": "192.0.2.1"}, True), ({"ip": "not an address"}, not assertion)],
                          assert_formats=assertion, probe="ADDRESS",
                          writes=[("valid", {"ip": "192.0.2.1"}), ("invalid", REJECT if assertion else {"ip": "bad"})])
    yield schema_case("draft7-ipv4-assertion", {"$schema": DRAFT7, **obj({"ip": {"type": "string", "format": "ipv4"}}, "ip")},
                      [({"ip": "192.0.2.1"}, True), ({"ip": "bad"}, False)], assert_formats=True, probe="ADDRESS",
                      writes=[("valid", {"ip": "192.0.2.1"}), ("invalid", REJECT)])


def array_cases():
    array = {"type": "array", "minItems": 1, "maxItems": 7, "uniqueItems": True}
    mixed = [None, False, "s", 2, [], {"x": 1}]
    yield schema_case("implicit-items", obj({"x": array}, "x"),
                      [({}, False), ({"x": None}, False), ({"x": []}, False), ({"x": mixed}, True),
                       ({"x": list(range(8))}, False), ({"x": [1, 1.0]}, False), ({"x": [1, True]}, True),
                       ({"x": [{"a": 1}, {"a": 1}]}, False)], probe="IMPLICIT_ITEMS", preserve=True,
                      writes=[("", REJECT), ("mixed", {"x": mixed}), ("long", REJECT), ("numbers", REJECT),
                              ("boolean", {"x": [1, True]}), ("objects", REJECT)])

    union = {"oneOf": [obj({"x": {"type": "array", "items": {"type": "integer"}}}, "x"),
                       obj({"x": {"type": "array"}}, "x")]}
    yield schema_case("implicit-items-oneof", union,
                      [({"x": [1]}, False), ({"x": ["s"]}, True),
                       ({"x": [2**63]}, False, ("/oneOf", "accepts-invalid", "read"))],
                      probe="IMPLICIT_ITEMS_ONEOF",
                      writes=[("integer", REJECT), ("string", {"x": ["s"]}),
                              ("big", {"x": [2**63]}, ("/oneOf", "output-unchecked", "write"))])

    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    schema = obj({"counts": {"type": "array", "minItems": 1, "items": digit},
                  "tags": {"type": ["array", "null"], "items": {"type": "string", "enum": ["a", "b"]}}}, "counts")
    one = {"counts": [1]}
    yield schema_case("array-scalars", schema,
                      [({}, False), ({"counts": []}, False), ({"counts": [0, 9]}, True), ({"counts": [10]}, False),
                       ({"counts": ["1"]}, False), ({"counts": [None]}, False), ({"counts": None}, False),
                       ({**one, "tags": None}, True), ({**one, "tags": []}, True), ({**one, "tags": ["a", "b"]}, True),
                       ({**one, "tags": ["c"]}, False), ({**one, "tags": [None]}, False)],
                      probe="ARRAY_SCALARS", preserve=True,
                      writes=[("", REJECT), ("three", {"counts": [3]}), ("negative", REJECT), ("c", REJECT),
                              ("null", {**one, "tags": None}), ("empty", {**one, "tags": []})])

    row = obj({"id": digit, "label": {"type": "string"}}, "id")
    leaf = obj({"n": digit}, "n")
    schema = {"$defs": {"Leaf": leaf}, **obj({
        "children": {"type": "array", "items": {"$ref": "#"}},
        "leaves": {"type": "array", "items": {"$ref": "#/$defs/Leaf"}},
        "open": {"type": "array", "items": {"type": "object", "properties": {"k": {"type": "boolean"}}}},
        "rows": {"type": "array", "items": row}}, "children")}
    empty = {"children": []}
    yield schema_case("array-objects", schema,
                      [({}, False), (empty, True), ({"children": [{"children": [{"children": []}]}]}, True),
                       ({"children": [{}]}, False), ({"children": [None]}, False),
                       ({**empty, "rows": [{"id": 1}]}, True), ({**empty, "rows": [{"label": "x"}]}, False),
                       ({**empty, "rows": [{"id": 1, "x": 1}]}, False), ({**empty, "rows": [None]}, False),
                       ({**empty, "open": [{"k": True, "z": [1]}]}, True), ({**empty, "open": [{"k": 1}]}, False),
                       ({**empty, "leaves": [{"n": 3}]}, True), ({**empty, "leaves": [{"n": 10}]}, False)],
                      probe="ARRAY_OBJECTS", preserve=True,
                      writes=[("", empty), ("tree", {"children": [{"children": [{"children": []}]}]}),
                              ("row", {**empty, "rows": [{"id": 1}]}), ("bad-row", REJECT),
                              ("leaf", {**empty, "leaves": [{"n": 3}]}), ("bad-leaf", REJECT)])

    grid = {"type": "array", "items": {"type": "array", "items": digit, "maxItems": 2}}
    yield schema_case("array-nested", obj({"grid": grid}, "grid"),
                      [({"grid": []}, True), ({"grid": [[1, 2]]}, True), ({"grid": [[]]}, True),
                       ({"grid": [[1, 2, 3]]}, False), ({"grid": [[10]]}, False), ({"grid": [None]}, False)],
                      probe="ARRAY_NESTED", preserve=True,
                      writes=[("", {"grid": []}), ("pair", {"grid": [[1, 2]]}), ("three", REJECT), ("ten", REJECT)])

    box = obj({"k": {"type": "boolean"}}, "k")
    maybe = {"type": "object", "properties": {"k": {"type": "boolean"}}, "additionalProperties": False}
    source = obj({"list": {"type": "array", "nullable": True, "minItems": 1,
                           "items": {**digit, "nullable": True}},
                  "boxes": {"type": "array", "items": {"$ref": "#/components/schemas/Box"}},
                  "maybe": {"type": "array", "items": {**maybe, "nullable": True}}}, "list")
    oracle = obj({"list": {"type": ["array", "null"], "minItems": 1, "items": {**digit, "type": ["integer", "null"]}},
                  "boxes": {"type": "array", "items": box},
                  "maybe": {"type": "array", "items": {**maybe, "type": ["object", "null"]}}}, "list")
    null = {"list": None}
    yield Case("openapi30-nullable-arrays", openapi("3.0.3", {"Root": source, "Box": box}), oracle,
               [({}, False), (null, True), ({"list": []}, False), ({"list": [None, 0]}, True), ({"list": [10]}, False),
                ({**null, "boxes": [{"k": True}]}, True), ({**null, "boxes": [None]}, False),
                ({**null, "boxes": [{}]}, False), ({**null, "maybe": [None, {"k": False}]}, True),
                ({**null, "maybe": [{"k": 1}]}, False)],
               probe="NULLABLE_ARRAYS", preserve=True,
               writes=[("", null), ("items", {"list": [None, 0]}), ("ten", REJECT), ("empty", REJECT),
                       ("box", {**null, "boxes": [{"k": True}]}), ("maybe", {**null, "maybe": [None]})])

    schema = obj({"id": {"type": "array", "readOnly": True, "items": digit}}, "id")
    pointer = "/components/schemas/Root/properties/id/readOnly"
    yield Case("openapi30-array-role", openapi("3.0.3", {"Root": schema}), obj(schema["properties"]),
               [({}, True), ({"id": [8]}, True), ({"id": None}, False), ({"id": [10]}, False)],
               role="response", probe="ARRAY_ROLE", writes=[("", {}), ("id", {"id": [8]})],
               warnings=((pointer, "accepts-invalid", "read:response"),
                         (pointer, "output-unchecked", "write:response")))

    tags = {"type": "array", "items": {"type": "string", "enum": ["a", "b"]}, "maxItems": 2}
    yield Case("openapi31-array-component",
               openapi("3.1.1", {"Tags": tags, "Root": obj({"tags": {"$ref": "#/components/schemas/Tags"}}, "tags")}),
               obj({"tags": tags}, "tags"),
               [({}, False), ({"tags": []}, True), ({"tags": ["a", "b"]}, True), ({"tags": ["a", "b", "a"]}, False),
                ({"tags": ["c"]}, False), ({"tags": None}, False)],
               probe="ARRAY_COMPONENT", preserve=True,
               writes=[("", {"tags": []}), ("ab", {"tags": ["a", "b"]}), ("c", REJECT)])

    schema = {"$schema": DRAFT7, "definitions": {"Box": box, "Digit": digit}, **obj({
        "boxes": {"type": "array", "items": {"$ref": "#/definitions/Box"}},
        "other": {"type": "array", "items": {"$ref": "#/definitions/Box"}},
        "digits": {"type": "array", "items": {"$ref": "#/definitions/Digit"}},
        "grid": grid, "ips": {"type": "array", "items": {"type": "string", "format": "ipv4"}}})}
    yield Case("draft7-arrays", schema, schema,
               [({}, True), ({"boxes": [{"k": True}]}, True), ({"boxes": [None]}, False), ({"boxes": [{}]}, False),
                ({"digits": [9]}, True), ({"digits": [10]}, False), ({"grid": [[1, 2, 3]]}, False),
                ({"ips": ["192.0.2.1"]}, True), ({"ips": ["bad"]}, False)],
               probe="DRAFT7_ARRAYS", preserve=True, assert_formats=True,
               writes=[("", {}), ("box", {"boxes": [{"k": True}]}), ("digit", REJECT), ("ip", REJECT)])

    # An element object that a oneOf reaches keeps its keys, whether its own component comes before Root or after.
    item = obj({"a": {"type": "boolean", "default": False}})
    other = obj({"list": {"type": "array", "items": obj({"b": {"type": "boolean"}})}}, "list")
    for name in ("Item", "Zitem"):
        root = {"oneOf": [obj({"list": {"type": "array", "items": {"$ref": "#/components/schemas/" + name}}}, "list"),
                          other]}
        yield Case("openapi-array-keep-" + name.lower(), openapi("3.1.1", {name: item, "Root": root}),
                   {"oneOf": [obj({"list": {"type": "array", "items": item}}, "list"), other]},
                   [({"list": [{"a": False}]}, True), ({"list": [{}]}, False), ({"list": [{"b": True}]}, True)],
                   probe="ARRAY_KEEP", preserve=True,
                   presence_defaults=("/components/schemas/" + name + "/properties/a/default",),
                   writes=[("unset", REJECT), ("explicit", {"list": [{"a": False}]})])
    plain = obj({"plain": {"type": "array", "items": obj({"c": {"type": "boolean", "default": False}})}})
    yield schema_case("array-element-default", plain,
                      [({}, True), ({"plain": [{}]}, True), ({"plain": [{"c": True}]}, True),
                       ({"plain": [{"c": 1}]}, False)],
                      probe="ARRAY_DEFAULT", preserve=True, fields=[({"plain": [{}]}, False)],
                      writes=[("", {}), ("c", {"plain": [{"c": False}]})])

    element = {"type": "string", "title": "Tag", "description": "One tag", "examples": ["a"], "default": "a"}
    schema = obj({"tags": {"type": "array", "title": "Tags", "items": element}})
    yield schema_case("array-element-metadata", schema,
                      [({}, True), ({"tags": ["x"]}, True), ({"tags": [1]}, False)],
                      probe="ARRAY_META", preserve=True, writes=[("", {}), ("x", {"tags": ["x"]})],
                      warnings=tuple(("/properties/tags/items/" + key, "metadata-loss", op)
                                     for key in ("title", "description", "examples", "default")
                                     for op in ("schema-read", "schema-write")))


def dictionary(value=None, **keys):
    schema = {"type": "object", **keys}
    if value is not None:
        schema["additionalProperties"] = value
    return schema


def map_cases():
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    string = {"type": "string"}
    schema = obj({"counts": dictionary(digit),
                  "tags": {"type": ["object", "null"], "additionalProperties": {"type": "string", "enum": ["a", "b"]}},
                  "any": dictionary()}, "counts")
    one = {"counts": {}}
    yield schema_case("map-scalars", schema,
                      [({}, False), (one, True), ({"counts": {"a": 0, "b": 9}}, True), ({"counts": {"a": 10}}, False),
                       ({"counts": {"a": "1"}}, False), ({"counts": {"a": None}}, False), ({"counts": None}, False),
                       ({"counts": []}, False), ({**one, "tags": None}, True), ({**one, "tags": {"x": "a"}}, True),
                       ({**one, "tags": {"x": "c"}}, False), ({**one, "tags": {"x": None}}, False),
                       ({**one, "any": {"x": [1, {"y": None}]}}, True), ({**one, "any": 1}, False)],
                      probe="MAP_SCALARS", preserve=True,
                      writes=[("", one), ("three", {"counts": {"a": 3}}), ("negative", REJECT), ("c", REJECT),
                              ("null", {**one, "tags": None}), ("any", {**one, "any": {"x": [1]}})])

    open_object = {"type": "object", "properties": {"name": string}, "required": ["name"],
                   "additionalProperties": {"type": "integer", "minimum": 0}}
    dependent = {"type": "object", "dependentRequired": {"x": ["y"]}, "additionalProperties": string}
    named = {"open": {"name": "a"}}
    yield schema_case("map-extra", obj({"open": open_object, "dep": dependent}, "open"),
                      [(named, True), ({"open": {"name": "a", "n": 1}}, True), ({"open": {"name": "a", "n": -1}}, False),
                       ({"open": {"name": "a", "n": "x"}}, False), ({"open": {"name": 1}}, False), ({"open": {}}, False),
                       ({**named, "dep": {}}, True), ({**named, "dep": {"x": "a", "y": "b"}}, True),
                       ({**named, "dep": {"x": "a"}}, False), ({**named, "dep": {"y": 1}}, False),
                       ({**named, "dep": {"z": "q"}}, True), ({**named, "dep": None}, False)],
                      probe="MAP_EXTRA", preserve=True,
                      writes=[("", {"open": {"name": ""}}), ("extra", {"open": {"name": "", "n": 1}}),
                              ("negative", REJECT), ("collision", REJECT),
                              ("dep", {"open": {"name": ""}, "dep": {"x": "a", "y": "b"}}), ("dep-missing", REJECT)])

    flag = {"type": "boolean"}
    flags = {"flags": {}}
    open_flags = {"type": "object", "properties": {"k": string}, "additionalProperties": flag}
    yield schema_case("map-booleans", obj({"flags": dictionary(flag), "open": open_flags}, "flags"),
                      [({}, False), (flags, True), ({"flags": {"a": True, "b": False}}, True), ({"flags": {"a": 1}}, False),
                       ({"flags": {"a": None}}, False), ({"flags": {"a": "true"}}, False),
                       ({**flags, "open": {"k": "s", "x": True}}, True), ({**flags, "open": {"x": False}}, True),
                       ({**flags, "open": {"x": 0}}, False), ({**flags, "open": {"k": True}}, False)],
                      probe="MAP_BOOLEANS", preserve=True,
                      writes=[("", flags), ("flags", {"flags": {"a": True, "b": False}}),
                              ("open", {**flags, "open": {"k": "s", "x": False}})])

    leaf = obj({"n": digit}, "n")
    schema = {"$defs": {"Leaf": leaf, "Node": dictionary({"$ref": "#/$defs/Node"})}, **obj({
        "rows": dictionary(obj({"id": digit, "label": string}, "id")),
        "leaves": dictionary({"$ref": "#/$defs/Leaf"}),
        "node": {"$ref": "#/$defs/Node"},
        "children": dictionary({"$ref": "#"})}, "children")}
    empty = {"children": {}}
    yield schema_case("map-objects", schema,
                      [({}, False), (empty, True), ({"children": {"a": {"children": {}}}}, True),
                       ({"children": {"a": {}}}, False), ({"children": {"a": None}}, False),
                       ({**empty, "rows": {"r": {"id": 1}}}, True), ({**empty, "rows": {"r": {"label": "x"}}}, False),
                       ({**empty, "rows": {"r": {"id": 1, "x": 1}}}, False), ({**empty, "rows": {"r": None}}, False),
                       ({**empty, "leaves": {"l": {"n": 3}}}, True), ({**empty, "leaves": {"l": {"n": 10}}}, False),
                       ({**empty, "node": {}}, True), ({**empty, "node": {"a": {"b": {}}}}, True),
                       ({**empty, "node": {"a": 1}}, False), ({**empty, "node": None}, False)],
                      probe="MAP_OBJECTS", preserve=True,
                      writes=[("", empty), ("tree", {"children": {"a": {"children": {}}}}),
                              ("row", {**empty, "rows": {"r": {"id": 1}}}), ("bad-row", REJECT),
                              ("node", {**empty, "node": {"a": {"b": {}}}})])

    lists = {"type": "array", "items": digit, "maxItems": 2}
    schema = obj({"grid": dictionary(dictionary(digit)), "lists": dictionary(lists),
                  "rows": {"type": "array", "items": dictionary(digit)}}, "grid")
    grid = {"grid": {}}
    yield schema_case("map-nested", schema,
                      [(grid, True), ({"grid": {"a": {"b": 1}}}, True), ({"grid": {"a": {"b": 10}}}, False),
                       ({"grid": {"a": None}}, False), ({"grid": {"a": []}}, False),
                       ({**grid, "lists": {"a": [1, 2]}}, True), ({**grid, "lists": {"a": [1, 2, 3]}}, False),
                       ({**grid, "rows": [{"a": 1}]}, True), ({**grid, "rows": [{"a": 10}]}, False),
                       ({**grid, "rows": [None]}, False)],
                      probe="MAP_NESTED", preserve=True,
                      writes=[("", grid), ("pair", {"grid": {"a": {"b": 1}}}), ("ten", REJECT), ("list", REJECT),
                              ("row", {**grid, "rows": [{"a": 1}]})])

    yield schema_case("map-root", dictionary(digit),
                      [({}, True), ({"a": 9}, True), ({"a": 10}, False), (None, False), ([], False)],
                      probe="MAP_ROOT", preserve=True, writes=[("", {}), ("a", {"a": 1}), ("ten", REJECT)])

    box = obj({"k": {"type": "boolean"}}, "k")
    source = obj({"labels": {"type": "object", "nullable": True,
                             "additionalProperties": {"type": "string", "nullable": True}},
                  "boxes": dictionary({"$ref": "#/components/schemas/Box"})}, "labels")
    oracle = obj({"labels": {"type": ["object", "null"],
                             "additionalProperties": {"type": ["string", "null"]}},
                  "boxes": dictionary(box)}, "labels")
    null = {"labels": None}
    yield Case("openapi30-nullable-maps", openapi("3.0.3", {"Root": source, "Box": box}), oracle,
               [({}, False), (null, True), ({"labels": {}}, True), ({"labels": {"a": None, "b": "xyz"}}, True),
                ({"labels": {"a": 1}}, False),
                ({**null, "boxes": {"x": {"k": True}}}, True), ({**null, "boxes": {"x": None}}, False),
                ({**null, "boxes": {"x": {}}}, False)],
               probe="NULLABLE_MAPS", preserve=True,
               writes=[("", null), ("items", {"labels": {"a": None, "b": "xyz"}}),
                       ("box", {**null, "boxes": {"x": {"k": True}}})])

    schema = obj({"id": {"type": "object", "readOnly": True, "additionalProperties": digit}}, "id")
    pointer = "/components/schemas/Root/properties/id/readOnly"
    yield Case("openapi30-map-role", openapi("3.0.3", {"Root": schema}), obj(schema["properties"]),
               [({}, True), ({"id": {"a": 8}}, True), ({"id": None}, False), ({"id": {"a": 10}}, False)],
               role="response", probe="MAP_ROLE", writes=[("", {}), ("id", {"id": {"a": 8}})],
               warnings=((pointer, "accepts-invalid", "read:response"),
                         (pointer, "output-unchecked", "write:response")))

    counts = dictionary(digit)
    names = {"type": ["object", "null"], "additionalProperties": string}
    union = {"oneOf": [{"$ref": "#/components/schemas/Counts"}, dictionary(string)]}
    source = obj({"d": {"$ref": "#/components/schemas/Counts"}, "n": {"$ref": "#/components/schemas/Names"},
                  "u": {"$ref": "#/components/schemas/U"}}, "d", "n")
    oracle = obj({"d": counts, "n": names, "u": {"oneOf": [counts, dictionary(string)]}}, "d", "n")
    base = {"d": {}, "n": None}
    yield Case("openapi31-map-component", openapi("3.1.1", {"Counts": counts, "Names": names, "Root": source, "U": union}), oracle,
               [(base, True), ({"d": {"a": 9}, "n": {"x": "y"}}, True), ({"d": {"a": 10}, "n": None}, False),
                ({"d": None, "n": None}, False), ({"d": {}}, False), ({"d": {}, "n": {"x": 1}}, False),
                ({**base, "u": {"a": 1}}, True), ({**base, "u": {"a": "x"}}, True), ({**base, "u": {}}, False),
                ({**base, "u": {"a": 10}}, False), ({**base, "u": {"a": None}}, False)],
               probe="MAP_COMPONENT", preserve=True,
               writes=[("", base), ("ten", REJECT), ("n", {"d": {}, "n": {"x": "y"}}),
                       ("u-int", {**base, "u": {"a": 1}}), ("u-string", {**base, "u": {"a": "x"}}),
                       ("u-empty", REJECT)])
    yield Case("openapi31-map-null-root", openapi("3.1.1", {"Root": names}), names,
               [(None, True), ({}, True), ({"a": "b"}, True), ({"a": 1}, False), ([], False)],
               probe="MAP_NULL_ROOT", preserve=True, writes=[("", None), ("a", {"a": "b"})])

    schema = {"$schema": DRAFT7, "definitions": {"Box": box, "Digit": digit,
                                                  "Digits": dictionary({"$ref": "#/definitions/Digit"})}, **obj({
        "boxes": dictionary({"$ref": "#/definitions/Box"}),
        "other": dictionary({"$ref": "#/definitions/Box"}),
        "digits": {"$ref": "#/definitions/Digits"},
        "ips": dictionary({"type": "string", "format": "ipv4"}),
        "any": dictionary({}),
        "grid": dictionary(dictionary(digit))})}
    yield Case("draft7-maps", schema, schema,
               [({}, True), ({"boxes": {"a": {"k": True}}}, True), ({"boxes": {"a": None}}, False),
                ({"boxes": {"a": {}}}, False), ({"digits": {"a": 9}}, True), ({"digits": {"a": 10}}, False),
                ({"ips": {"a": "192.0.2.1"}}, True), ({"ips": {"a": "bad"}}, False), ({"any": {"a": [None]}}, True),
                ({"grid": {"a": {"b": 10}}}, False), ({"grid": {"a": {"b": 1}}}, True)],
               probe="DRAFT7_MAPS", preserve=True, assert_formats=True,
               writes=[("", {}), ("box", {"boxes": {"a": {"k": True}}}), ("digit", REJECT), ("ip", REJECT),
                       ("any", {"any": {"a": [None]}})])
    schema = {"$schema": DRAFT7, "definitions": {"Box": box}, **dictionary({"$ref": "#/definitions/Box"})}
    yield Case("draft7-map-root", schema, schema,
               [({}, True), ({"a": {"k": True}}, True), ({"a": {}}, False), (None, False), ([], False)],
               probe="DRAFT7_MAP_ROOT", preserve=True, writes=[("", {}), ("box", {"a": {"k": True}})])

    # Draft-07 ignores each sibling of a root $ref, so the map definition alone decides the root type.
    counts = {**dictionary({"type": "integer", "minimum": 0}), "default": {}}
    schema = {"$schema": DRAFT7, "$ref": "#/definitions/Counts", "type": "array", "default": [],
              "properties": {"ghost": {"type": "string"}}, "definitions": {"Counts": counts}}
    yield Case("draft7-root-ref-map", schema, schema,
               [({}, True), ({"a": 1}, True), ({"a": -1}, False), ({"a": "s"}, False), ([], False),
                ({"ghost": 1}, True), ({"ghost": "s"}, False)],
               probe="DRAFT7_ROOT_REF_MAP", preserve=True, writes=[("", {}), ("one", {"a": 1})],
               warnings=tuple(("/definitions/Counts/default", "metadata-loss", op)
                              for op in ("schema-read", "schema-write")))

    # A map value in another document refers to that document, and not to the same name in the entry document.
    location = "https://example.test/maps/values.json"
    values = {"$schema": DRAFT7, "definitions": {"V": string, "M": dictionary({"$ref": "#/definitions/V"})}}
    schema = {"$schema": DRAFT7, "definitions": {"V": {"type": "integer"}},
              **obj({"m": {"$ref": location + "#/definitions/M"}, "n": dictionary({"$ref": "#/definitions/V"})})}
    yield Case("draft7-map-external", schema, schema,
               [({}, True), ({"m": {"a": "s"}}, True), ({"m": {"a": 1}}, False), ({"n": {"a": 1}}, True),
                ({"n": {"a": "s"}}, False)],
               probe="DRAFT7_MAP_EXTERNAL", preserve=True, resources={location: ("values.json", values)},
               writes=[("", {}), ("m", {"m": {"a": "s"}}), ("n", {"n": {"a": 1}})])

    # A map value that a oneOf reaches keeps its keys, whether its own component comes before Root or after.
    item = obj({"a": {"type": "boolean", "default": False}})
    for name in ("Item", "Zitem"):
        ref = {"$ref": "#/components/schemas/" + name}
        firsts = (("map", lambda v: obj({"map": dictionary(v)}, "map")),
                  ("extra", lambda v: {"type": "object", "properties": {"k": {"type": "boolean"}},
                                       "additionalProperties": v}))
        seconds = {"map": obj({"map": dictionary(obj({"b": {"type": "boolean"}}))}, "map"),
                   "extra": obj({"x": obj({"b": {"type": "boolean"}})})}
        for label, first in firsts:
            wrap = (lambda v: {"map": v}) if label == "map" else (lambda v: v)
            explicit, unset, other = wrap({"x": {"a": False}}), wrap({"x": {}}), wrap({"x": {"b": True}})
            second = seconds[label]
            yield Case(f"openapi-map-keep-{label}-{name.lower()}",
                       openapi("3.1.1", {name: item, "Root": {"oneOf": [first(ref), second]}}),
                       {"oneOf": [first(item), second]}, [(explicit, True), (unset, False), (other, True)],
                       probe="MAP_KEEP_" + label.upper(), preserve=True,
                       presence_defaults=("/components/schemas/" + name + "/properties/a/default",),
                       writes=[("unset", REJECT), ("explicit", explicit)])

    value = {"type": "string", "title": "Tag", "description": "One tag", "examples": ["a"], "default": "a"}
    schema = obj({"tags": dictionary(value, title="Tags"),
                  "rows": {"type": "array", "items": dictionary(string, title="Row", description="One row")}})
    yield schema_case("map-value-metadata", schema,
                      [({}, True), ({"tags": {"a": "x"}}, True), ({"tags": {"a": 1}}, False),
                       ({"rows": [{"a": "b"}]}, True), ({"rows": [{"a": 1}]}, False)],
                      probe="MAP_META", preserve=True, writes=[("", {}), ("x", {"tags": {"a": "x"}})],
                      warnings=tuple((path + key, "metadata-loss", op)
                                     for path, keys in (("/properties/tags/additionalProperties/",
                                                         ("title", "description", "examples", "default")),
                                                        ("/properties/rows/items/", ("title", "description")))
                                     for key in keys for op in ("schema-read", "schema-write")))


def draft7_recursive_cases():
    ref = {"$ref": "#/definitions/Node"}
    for label, child, empty, branch in [
            ("property", {**ref, "default": None}, {}, lambda x: {"next": x}),
            ("array", {"type": "array", "items": ref}, {"next": []}, lambda x: {"next": [x]}),
            ("map", {"type": "object", "additionalProperties": ref}, {"next": {}}, lambda x: {"next": {"k": x}})]:
        node = obj({"next": child, "ok": {"type": "boolean"}}, *empty)
        schema = {"$schema": DRAFT7, "definitions": {"Node": node}, **ref}
        tree = branch(branch({**empty, "ok": True}))
        yield Case("draft7-recursive-" + label, schema, schema,
                   [(empty, True), (tree, True), (branch(None), False), (branch(branch({**empty, "ok": 1})), False)],
                   writes=[("", empty), ("tree", tree)], preserve=True, probe="D7_REC_" + label.upper())

    node = {**obj({"ok": {"type": "boolean"}}), "patternProperties": {"^x": ref}, "additionalProperties": ref}
    schema = {"$schema": DRAFT7, "definitions": {"Node": node}, **ref}
    yield Case("draft7-recursive-extra-keys", schema, schema,
               [({}, True), ({"x": {"k": {"ok": True}}}, True), ({"k": {"x": None}}, False)],
               writes=[("", {}), ("tree", {"x": {"k": {"ok": True}}})], preserve=True, probe="D7_REC_EXTRA")

    uri = "https://example.test/trees"
    local = obj({"next": {"$ref": uri + "#/definitions/Node"}, "local": {"type": "boolean"}}, "local")
    other = obj({"next": ref, "n": {"type": "integer", "minimum": 1}}, "n")
    schema = {"$schema": DRAFT7, "definitions": {"Node": local}, "$defs": {"Node": obj({"s": {"type": "string"}})},
              **obj({"entry": ref, "alias": {"$ref": "urn:trees#/definitions/Node"}, "third": {"$ref": "#/$defs/Node"}})}
    resources = {uri: ("trees.json", {"$schema": DRAFT7, "$id": "urn:trees", "definitions": {"Node": other}})}
    yield Case("draft7-recursive-resources", schema, schema,
               [({}, True), ({"entry": {"local": True, "next": {"n": 1, "next": {"n": 2}}}}, True),
                ({"entry": {"local": True, "next": {"local": True}}}, False),
                ({"alias": {"n": 1, "next": {"n": 0}}}, False), ({"third": {"s": ""}}, True)],
               resources=resources, preserve=True, writes=[("", {})])

    node = obj({"next": ref, "flag": {"type": "boolean", "default": False}})
    schema = {"$schema": DRAFT7, "definitions": {"Node": node},
              **obj({"entry": ref, "nodes": {"type": "array", "items": ref, "uniqueItems": True}})}
    yield Case("draft7-recursive-unique", schema, schema,
               [({"nodes": [{"next": {}}, {"next": {"flag": False}}]}, True),
                ({"nodes": [{"next": {}}, {"next": {}}]}, False)],
               preserve=True, presence_defaults=("/definitions/Node/properties/flag/default",), writes=[("", {})])

    fields = obj({"items": {"type": ["array", "null"], "items": ref, "default": []},
                  "values": {"type": ["object", "null"], "additionalProperties": ref, "default": {}},
                  "choice": {"anyOf": [{"type": "array", "items": ref}, {"type": "string"}], "default": []}})
    schema = {"$schema": DRAFT7, "definitions": {"Node": obj({"branch": fields})}, **ref}
    yield Case("draft7-recursive-container-defaults", schema, schema,
               [({}, True), ({"branch": {}}, True), ({"branch": {"items": None, "values": {}}}, True),
                ({"branch": {"items": [{}], "values": {"a": {}}}}, True), ({"branch": {"items": [None]}}, False)],
               writes=[("", {})])


def draft7_object_cases():
    # Inline objects at three levels: an open root, a closed child, and an open grandchild.
    grand = {"type": "object", "properties": {"s": {"type": "string"}}, "required": ["s"]}
    child = {"type": "object", "additionalProperties": False, "required": ["grand"],
             "properties": {"grand": grand, "n": {"type": "integer"}}}
    same_name = obj({"leaf": {"type": "boolean"}})
    schema = {"$schema": DRAFT7, "type": "object", "definitions": {"Root_child": obj({"q": {"type": "boolean"}})},
              "properties": {"child": child, "child_grand": same_name,
                             "other": {"$ref": "#/definitions/Root_child"}}, "required": ["child"]}
    minimal = {"child": {"grand": {"s": ""}}}
    unknown = {"x": [1, {"y": None}]}
    yield Case("draft7-object-inline", schema, schema,
               [({}, False), ({"child": None}, False), ({"child": 1}, False), ({"child": {}}, False),
                ({"child": {"grand": {}}}, False), (minimal, True), ({"child": {"grand": None}}, False),
                ({"child": {"grand": {"s": ""}, "x": 1}}, False),
                ({"child": {"grand": {"s": "", **unknown}, "n": 2}}, True),
                ({**minimal, "other": {"q": True}}, True), ({**minimal, "other": {"leaf": True}}, False),
                ({**minimal, "child_grand": {"leaf": False}}, True), ({**minimal, "child_grand": {"q": True}}, False),
                ({**minimal, "z": {"k": [None]}}, True)],
               writes=[("", minimal), ("n", {"child": {"grand": {"s": ""}, "n": 1}}),
                       ("extra", {"child": {"grand": {"s": "a", **unknown}}, "z": {"k": [None]}})],
               probe="OBJECT_INLINE", preserve=True)

    # A shared definition: aliases, encoded pointers, and ignored siblings of $ref reach one struct.
    box = {"type": "object", "title": "Boxed value", "description": "A box", "additionalProperties": False,
           "properties": {"size": {"type": "integer", "minimum": 1}, "tag": {"type": "string", "default": "t"}},
           "required": ["size"]}
    ignored = {"default": {"size": 2}, "required": ["zzz"], "additionalProperties": True,
               "description": "ignored", "type": "string"}
    schema = {"$schema": DRAFT7, "definitions": {
        "Box": box, "Alias": {"$ref": "#/definitions/Box", "description": "ignored"},
        "a b": {"$ref": "#/definitions/Box"},
        "Left": obj({"box": {"$ref": "#/definitions/Box"}}, "box"),
        "Right": obj({"box": {"$ref": "#/definitions/Alias"}})},
        **obj({"must": {"$ref": "#/definitions/Box"}, "may": {"$ref": "#/definitions/Alias", **ignored},
               "enc": {"$ref": "#/definitions/a%20b"}, "left": {"$ref": "#/definitions/Left"},
               "right": {"$ref": "#/definitions/Right"}}, "must")}
    one = {"must": {"size": 1}}
    yield Case("draft7-object-ref", schema, schema,
               [({}, False), (one, True), ({"must": {"size": 0}}, False), ({"must": {}}, False),
                ({"must": {"size": 1, "x": 1}}, False), ({**one, "may": None}, False),
                ({**one, "may": {"size": 2, "tag": "u"}}, True), ({**one, "may": {"size": 1}}, True),
                ({**one, "may": "s"}, False), ({**one, "enc": {}}, False), ({**one, "zzz": 1}, False),
                ({**one, "left": {"box": {"size": 3}}, "right": {}}, True), ({**one, "left": {}}, False),
                ({**one, "right": {"box": {"size": 0}}}, False)],
               writes=[("", REJECT), ("valid", one), ("may", {**one, "may": {"size": 2}}),
                       ("tag", {"must": {"size": 1, "tag": "t"}}),
                       ("left", {**one, "left": {"box": {"size": 3}}})],
               fields=[(one, [False, "-", "t"]), ({**one, "may": {"size": 3}}, [True, "t", "t"]),
                       ({**one, "may": {"size": 3, "tag": "u"}}, [True, "u", "t"])],
               probe="OBJECT_REF")

    # One file under two retrieval URIs gives two types. A canonical $id and its alias give one type.
    shapes = {"$schema": DRAFT7, "definitions": {
        "Point": {"type": "object", "additionalProperties": False, "required": ["x"], "properties": {
            "x": {"$ref": "leaf.json#/definitions/V"}, "y": {"$ref": "#/definitions/Y"}}},
        "Y": {"type": "boolean"}}}
    a, b = "https://example.test/a/", "https://example.test/b/"
    canonical = "https://example.test/canon/thing.json"
    alias = "https://example.test/c/alias.json"
    resources = {
        a + "shapes.json": ("shapes.json", shapes), b + "shapes.json": ("shapes.json", shapes),
        a + "leaf.json": ("leaf-a.json", {"$schema": DRAFT7, "definitions": {"V": {"type": "string"}}}),
        b + "leaf.json": ("leaf-b.json", {"$schema": DRAFT7, "definitions": {"V": {"type": "integer"}}}),
        alias: ("thing.json", {"$schema": DRAFT7, "$id": canonical,
                               "definitions": {"Thing": obj({"z": {"type": "string"}})}})}
    point = "shapes.json#/definitions/Point"
    schema = {"$schema": DRAFT7, "definitions": {"Y": {"type": "integer"}},
              **obj({"pa": {"$ref": a + point}, "pb": {"$ref": b + point},
                     "t1": {"$ref": alias + "#/definitions/Thing"},
                     "t2": {"$ref": canonical + "#/definitions/Thing"}}, "pa")}
    pa = {"pa": {"x": "s"}}
    yield Case("draft7-object-external", schema, schema,
               [(pa, True), ({"pa": {"x": 1}}, False), ({**pa, "pb": {"x": 1}}, True),
                ({**pa, "pb": {"x": "s"}}, False), ({"pa": {"x": "s", "y": True}}, True),
                ({"pa": {"x": "s", "y": 1}}, False), ({**pa, "t1": {"z": "a"}, "t2": {"z": "b"}}, True),
                ({**pa, "t1": {"z": 1}}, False), ({**pa, "t2": {"q": "a"}}, False)],
               writes=[("", {"pa": {"x": ""}}), ("b", {"pa": {"x": ""}, "pb": {"x": 5}}),
                       ("y", {"pa": {"x": "", "y": True}}), ("thing", {"pa": {"x": ""}, "t2": {"z": "a"}})],
               probe="OBJECT_EXTERNAL", preserve=True, resources=resources)

    # Draft-07 ignores each sibling of a root $ref, the $id and the title too, so the root is the definition.
    target = {**obj({"name": {"type": "string"}, "size": {"type": "integer", "minimum": 1, "default": 3}}, "name"),
              "title": "Target title", "description": "The referenced object"}
    schema = {"$schema": DRAFT7, "$id": "https://example.test/entry.json", "$ref": "#/definitions/Target",
              "title": "Entry title", "type": "array", "properties": {"ghost": {"type": "string"}},
              "required": ["ghost"], "default": 5, "definitions": {"Target": target}}
    yield Case("draft7-root-ref", schema, schema,
               [({"name": "a"}, True), ({}, False), ({"name": "a", "size": 2}, True),
                ({"name": "a", "size": 0}, False), ({"name": "a", "ghost": "g"}, False), ([], False)],
               writes=[("", {"name": ""}), ("size", {"name": "", "size": 4}), ("default", {"name": "", "size": 3})],
               fields=[({"name": "a"}, ["a", 3]), ({"name": "b", "size": 5}, ["b", 5])],
               probe="DRAFT7_ROOT_REF", preserve=True)

    # A pointer can select an entry of the root $defs, which draft-07 does not know. The same key in definitions and
    # in $defs gives two types, and a chain can cross from one container to the other.
    alias, canonical = "https://example.test/d/alias.json", "https://example.test/canon/defs.json"
    resources = {alias: ("defs.json", {"$schema": DRAFT7, "$id": canonical,
                                       "$defs": {"N": {"type": "integer", "minimum": 0}},
                                       "definitions": {"N": {"type": "string"}}})}
    schema = {"$schema": DRAFT7, "$defs": {"Box": obj({"x": {"type": "integer"}}, "x"),
                                           "Alias": {"$ref": "#/definitions/Box"}, "unused": 7},
              "definitions": {"Box": obj({"y": {"type": "string"}}, "y"), "Back": {"$ref": "#/$defs/Box"}},
              **obj({"a": {"$ref": "#/$defs/Box"}, "b": {"$ref": "#/definitions/Box"},
                     "c": {"$ref": "#/$defs/Alias"}, "d": {"$ref": "#/definitions/Back"},
                     "n1": {"$ref": alias + "#/$defs/N"}, "n2": {"$ref": canonical + "#/definitions/N"}})}
    full = {"a": {"x": 1}, "b": {"y": "s"}, "c": {"y": "t"}, "d": {"x": 2}, "n1": 0, "n2": "u"}
    yield Case("draft7-defs", schema, schema,
               [({}, True), (full, True), ({"a": {"y": "s"}}, False), ({"b": {"x": 1}}, False),
                ({"c": {"x": 1}}, False), ({"d": {"y": "s"}}, False), ({"n1": -1}, False), ({"n1": "s"}, False),
                ({"n2": 1}, False)],
               writes=[("", {}), ("full", full), ("n1-low", REJECT)], probe="DEFS7", preserve=True, resources=resources)


def draft7_nullable_cases():
    # Each kind beside null, in either order, as a property, an element, a map value and a shared definition.
    box = {"type": ["object", "null"], "additionalProperties": False, "required": ["k"],
           "properties": {"k": {"type": "boolean"}}}
    nums = {"type": ["null", "array"], "items": {"type": "number"}, "maxItems": 2}
    schema = {"$schema": DRAFT7, "definitions": {"Box": box, "Nums": nums}, **obj({
        "s": {"type": ["string", "null"], "maxLength": 1, "default": None},
        "n": {"type": ["null", "integer"], "minimum": 0, "maximum": 9},
        "b": {"type": ["boolean", "null"]}, "f": {"type": ["null", "number"], "maximum": 2.5},
        "list": {"type": ["array", "null"], "items": {"type": ["string", "null"]}},
        "inner": {"type": ["object", "null"], "additionalProperties": False, "properties": {"q": {"type": "string"}}},
        "map": {"type": ["null", "object"], "additionalProperties": {"type": ["integer", "null"], "minimum": 0,
                                                                     "maximum": 9}},
        "ref1": {"$ref": "#/definitions/Box"}, "ref2": {"$ref": "#/definitions/Box"},
        "refs": {"type": "array", "items": {"$ref": "#/definitions/Box"}},
        "boxes": {"type": "object", "additionalProperties": {"$ref": "#/definitions/Box"}},
        "nums": {"$ref": "#/definitions/Nums"}}, "b", "ref1")}
    base = {"b": None, "ref1": None}
    values = {"s": "a", "n": 9, "b": True, "f": 2.5, "list": [None, "x"], "inner": {"q": "y"},
              "map": {"a": None, "b": 2}, "ref1": {"k": False}, "ref2": None, "refs": [None, {"k": True}],
              "boxes": {"x": None, "y": {"k": True}}, "nums": [1.5]}
    nulls = {**base, "n": None, "f": None, "list": None, "inner": None, "map": None, "ref2": None, "nums": None}
    yield Case("draft7-nullable", schema, schema,
               [({}, False), ({"b": None}, False), ({"ref1": None}, False), (base, True), (values, True),
                (nulls, True), ({**base, "s": "a"}, True), ({**base, "s": "bc"}, False), ({**base, "n": 10}, False),
                ({**base, "n": "1"}, False), ({**base, "b": "x"}, False), ({**base, "f": 3}, False),
                ({**base, "f": "1"}, False), ({**base, "list": [1]}, False),
                ({**base, "inner": {"z": 1}}, False), ({**base, "map": {"a": "x"}}, False),
                ({**base, "map": {"a": 10}}, False), ({**base, "ref1": {}}, False),
                ({**base, "refs": None}, False), ({**base, "refs": [{}]}, False), ({**base, "boxes": None}, False),
                ({**base, "boxes": {"x": {"k": 1}}}, False), ({**base, "nums": [1, 2, 3]}, False),
                ({**base, "nums": [None]}, False)],
               writes=[("", base), ("values", values), ("nulls", nulls), ("s-null", {**base, "s": None}),
                       ("s-bad", REJECT), ("n-high", REJECT), ("f-high", REJECT), ("map-high", REJECT)],
               probe="DRAFT7_NULLABLE", preserve=True)
    yield from nullable_union_cases()


def lost_metadata(*pointers):
    return tuple((pointer, "metadata-loss", op) for pointer in pointers for op in ("schema-read", "schema-write"))


def nullable_union_cases():
    # Each kind beside {"type": "null"} in anyOf or oneOf, in either order.
    null = {"type": "null"}
    box = obj({"k": {"type": "boolean"}}, "k")
    schema = {"$schema": DIALECT, "$defs": {"Box": box}, **obj({
        "s": {"anyOf": [{"type": "string", "maxLength": 1}, null], "title": "S", "default": None},
        "n": {"oneOf": [null, {"type": "integer", "minimum": 0, "maximum": 9}]},
        "d": {"anyOf": [{"type": "string", "enum": ["x", "y"]}, null], "default": "x"},
        "box": {"anyOf": [{"$ref": "#/$defs/Box"}, null], "default": None},
        "req": {"oneOf": [{"$ref": "#/$defs/Box"}, null]},
        "inner": {"anyOf": [obj({"q": {"type": "string"}}), null]},
        "list": {"anyOf": [{"type": "array", "items": {"anyOf": [{"type": "string"}, null]}, "maxItems": 2}, null]},
        "map": {"oneOf": [null, {"type": "object", "additionalProperties": {
            "anyOf": [{"type": "integer", "minimum": 0, "maximum": 9}, null]}}], "default": {}}}, "n", "req")}
    base = {"n": None, "req": None}
    values = {"s": "a", "n": 9, "d": "y", "box": {"k": True}, "req": {"k": False}, "inner": {"q": "z"},
              "list": [None, "x"], "map": {"a": None, "b": 9}}
    nulls = {**base, "s": None, "d": None, "box": None, "inner": None, "list": None, "map": None}
    yield Case("nullable-union", schema, schema,
               [({}, False), ({"n": None}, False), ({"req": None}, False), (base, True), (values, True),
                (nulls, True), ({**base, "s": "ab"}, False), ({**base, "n": 10}, False), ({**base, "n": "1"}, False),
                ({**base, "d": "z"}, False), ({**base, "box": {}}, False), ({**base, "req": {"k": 1}}, False),
                ({**base, "inner": {"z": 1}}, False), ({**base, "list": [1]}, False),
                ({**base, "list": ["a", "b", "c"]}, False), ({**base, "map": {"a": 10}}, False),
                ({**base, "map": {"a": "x"}}, False)],
               writes=[("", base), ("values", values), ("nulls", nulls), ("s-long", REJECT), ("n-high", REJECT),
                       ("d-bad", REJECT), ("map-high", REJECT), ("list-long", REJECT)],
               fields=[(base, [None, "x", None, {}]), (values, ["a", "y", {"k": True}, {"a": None, "b": 9}])],
               probe="NULLABLE_UNION")

    def ref(name):
        return {"$ref": "#/definitions/" + name}
    definitions = {"Box": box, "Mode": {"type": "string", "enum": ["on", "off"], "title": "Mode", "default": "on"},
                   "Maybe": {"anyOf": [{"type": "integer", "minimum": 0, "maximum": 9}, null]},
                   "Row": {"oneOf": [null, obj({"q": {"type": "string"}})]}}
    schema = {"$schema": DRAFT7, "definitions": definitions, **obj({
        "box": {"anyOf": [ref("Box"), null], "title": "B"}, "req": {"oneOf": [null, ref("Box")]},
        "mode": {"anyOf": [ref("Mode"), null], "title": "Outer"}, "maybe": ref("Maybe"), "maybe2": ref("Maybe"),
        "row": ref("Row"), "rows": {"type": "array", "items": ref("Row")},
        "boxes": {"type": "array", "items": {"anyOf": [ref("Box"), null]}},
        "dict": {"type": "object", "additionalProperties": {"anyOf": [{"type": "string", "maxLength": 1}, null]}},
        "list": {"anyOf": [{"type": "array", "items": {"type": "string"}, "maxItems": 2}, null]},
        "labels": {"oneOf": [null, {"type": "object", "additionalProperties": {"type": "string"}}]}}, "req")}
    base = {"req": None}
    values = {"box": {"k": True}, "req": {"k": False}, "mode": "off", "maybe": 9, "maybe2": 0, "row": {"q": "a"},
              "rows": [None, {"q": "b"}], "boxes": [None, {"k": True}], "dict": {"a": None, "b": "x"}}
    nulls = {**base, "box": None, "mode": None, "maybe": None, "maybe2": None, "row": None}
    yield Case("draft7-nullable-union", schema, schema,
               [({}, False), (base, True), (values, True), (nulls, True), ({**base, "box": {}}, False),
                ({**base, "mode": "x"}, False), ({**base, "maybe": 10}, False), ({**base, "maybe2": -1}, False),
                ({**base, "row": {"z": 1}}, False), ({**base, "rows": [1]}, False), ({**base, "rows": None}, False),
                ({**base, "boxes": [{}]}, False), ({**base, "boxes": None}, False),
                ({**base, "dict": {"a": "xy"}}, False), ({**base, "dict": {"a": 1}}, False),
                ({**base, "dict": None}, False), ({**base, "list": None, "labels": None}, True),
                ({**base, "list": ["a", "b"], "labels": {"a": "b"}}, True), ({**base, "list": ["a", "b", "c"]}, False),
                ({**base, "list": [1]}, False), ({**base, "labels": {"a": 1}}, False)],
               writes=[("", base), ("values", values), ("nulls", nulls), ("mode-bad", REJECT),
                       ("maybe-high", REJECT), ("dict-long", REJECT)],
               warnings=lost_metadata("/definitions/Mode/default", "/definitions/Mode/title"),
               probe="DRAFT7_NULLABLE_UNION", preserve=True)

    # T names each component, as the $ref of JSON Schema does. The oracle holds the component schemas inline.
    components = {"S": {"type": "string", "maxLength": 2, "title": "Short"},
                  "A": {"type": "array", "items": {"type": "string"}, "description": "Names"},
                  "M": {**dictionary({"type": "integer", "minimum": 0, "maximum": 9}), "title": "Counts"}, "Box": box}
    union = lambda name, keyword="anyOf": {keyword: [{"$ref": "#/components/schemas/" + name}, null], "title": name}
    source = obj({"s": union("S"), "a": union("A"), "m": union("M", "oneOf"), "b": union("Box")})
    oracle = obj({key: {keyword: [components[name], null], "title": name}
                  for key, keyword, name in (("s", "anyOf", "S"), ("a", "anyOf", "A"), ("m", "oneOf", "M"),
                                             ("b", "anyOf", "Box"))})
    values = {"s": "ab", "a": ["x"], "m": {"a": 9}, "b": {"k": True}}
    nulls = {"s": None, "a": None, "m": None, "b": None}
    yield Case("openapi31-nullable-union", openapi("3.1.1", {**components, "Root": source}), oracle,
               [({}, True), (values, True), (nulls, True), ({"s": "abc"}, False), ({"a": [1]}, False),
                ({"m": {"a": 10}}, False), ({"b": {}}, False)],
               writes=[("", {}), ("values", values), ("nulls", nulls), ("s-long", REJECT), ("m-high", REJECT)],
               probe="OPENAPI31_NULLABLE_UNION")

    # A struct beside null takes a null default in both forms.
    inner = obj({"q": {"type": "string"}})
    for language, name in ((DIALECT, "nullable-struct-default"), (DRAFT7, "draft7-nullable-struct-default")):
        schema = {"$schema": language, **obj({
            "a": {**inner, "type": ["object", "null"], "default": None},
            "b": {"anyOf": [inner, null], "default": None}, "c": {"type": "string", "default": "z"}})}
        values = {"a": {"q": "x"}, "b": {"q": "y"}}
        yield Case(name, schema, schema,
                   [({}, True), ({"a": None, "b": None}, True), (values, True), ({"a": {"z": 1}}, False),
                    ({"b": {"q": 1}}, False), ({"b": {"z": 1}}, False)],
                   writes=[("", {}), ("values", values), ("nulls", {"a": None, "b": None})],
                   fields=[({}, [None, None, "z"]), (values, [{"q": "x"}, {"q": "y"}, "z"])],
                   probe="NULLABLE_STRUCT_DEFAULT")


def container_properties(nullable, ref):
    """Array and map properties with defaults. nullable(schema) adds null to the type in the input language."""
    string = {"type": "string"}
    strings = {"type": "array", "items": string}
    return {
        "tags": {**strings, "default": []},
        "limits": {**dictionary({"type": "integer", "minimum": 0, "maximum": 9}), "default": {}},
        "boxes": {"type": "array", "items": obj({"k": {"type": "boolean"}}, "k"), "default": []},
        "maybe": {**nullable(strings), "default": []},
        "nothing": {**nullable(strings), "default": None},
        "maybe_map": {**nullable(dictionary(string)), "default": {}},
        "no_map": {**nullable(dictionary(string)), "default": None},
        "needed": {**strings, "default": []},
        # minItems makes [] a sentinel, but not null.
        "few": {**strings, "minItems": 1, "default": []},
        "few_empty": {**nullable(strings), "minItems": 1, "default": []},
        "few_null": {**nullable(strings), "minItems": 1, "default": None},
        "grid": {"type": "array", "items": {**strings, "default": []}},
        "values": dictionary({**strings, "default": []}),
        "odd": {**strings, "default": "[]"},
        "bare": {**strings, "default": None},
        "labels": {"$ref": ref + "Labels"},
        "label_map": dictionary({"$ref": ref + "Labels"}),
    }


def scalar_array_default_cases():
    strings = {"type": "array", "items": {"type": "string", "minLength": 1, "pattern": "^[^.]+$"}}
    repeated = 9007199254740993
    fields = {"tags": {**strings, "default": ["a", "b"]}, "control": {"type": "string", "default": "s"},
              "bad": {"type": "array", "items": {"type": "integer"}, "uniqueItems": True,
                      "default": [repeated, repeated]}}
    schema = {"$schema": DIALECT, **obj(fields)}
    original = json.dumps(schema).replace(f"[{repeated}, {repeated}]", f"[{repeated}, {repeated}.0]")
    snapshot = [["a", "b"], "s"]
    old = [["old"], "old"]
    shown = {"tags": ["a", "b"], "control": "s"}
    yield schema_case("scalar-array-default", schema, [({}, True), ({"tags": [".js"]}, False),
                      ({"bad": [repeated, repeated]}, False), ({"tags": []}, True)],
                      probe="SCALAR_ARRAY_DEFAULT", source_bytes=original.encode(),
                      fields=[(data, [[tags, "s"], [repeated, repeated], plain, {**shown, "tags": tags}, plain,
                                      old, snapshot, snapshot, [["new"], "old"], [repeated, repeated - 1]])
                              for data, tags, plain in [({}, ["a", "b"], {}), ({"tags": ["a", "b"]}, ["a", "b"], {}),
                                                        ({"tags": ["b", "a"]}, ["b", "a"], {"tags": ["b", "a"]}),
                                                        ({"tags": []}, [], {"tags": []})]],
                      writes=[("", {}), ("same", {"tags": ["a", "b"]}), ("reversed", {"tags": ["b", "a"]}),
                              ("bad-pattern", REJECT), ("duplicate", REJECT)])

    text = 'é\x00"\\?\nend'
    long = "x" * 17000 + "\0end"
    many = [str(i % 11) for i in range(1024)]
    def array(item, default):
        return {"type": "array", "items": item, "default": default}
    schema = obj({"many": array({"type": ["null", "string"]}, [None, *many]), "wide": array({"type": "string"}, [long]),
                  "escaped": array({"type": "string"}, [text, ""]), "flags": array({"type": "boolean"}, [True, False]),
                  "maybe": {**array({"type": "integer"}, [2]), "type": ["null", "array"]},
                  "numeric": array({"type": "number"}, [0.5]), "kind": array({"enum": ["on", "off"]}, ["off"])})
    expected = [[None, *many], [long], [text, ""], [True, False], [2], [0.5], ["off"]]
    yield schema_case("scalar-array-literals", schema, [({}, True), ({"maybe": None}, True), ({"kind": ["?"]}, False)],
                      probe="SCALAR_ARRAY_LITERALS",
                      fields=[({}, expected), ({"maybe": None}, [*expected[:4], None, *expected[5:]])],
                      writes=[("", {})])


def container_default_cases():
    labels = {"type": "object", "additionalProperties": {"type": "string"}, "default": {}}
    with_null = lambda s: {**s, "type": [s["type"], "null"]}
    n = {"needed": []}
    full = {**n, "tags": ["a"], "limits": {"a": 9}, "boxes": [{"k": True}], "maybe": None, "nothing": ["x"],
            "maybe_map": None, "no_map": {"a": "b"}, "few": ["x"], "few_empty": None, "few_null": ["y"],
            "grid": [[]], "values": {"a": []}, "odd": [], "labels": {"a": "b"}, "label_map": {"x": {}}}
    samples = [({}, False), (n, True), (full, True), ({**n, "tags": None}, False), ({**n, "limits": None}, False),
               ({**n, "limits": {"a": 10}}, False), ({**n, "few": []}, False), ({**n, "few_empty": []}, False),
               ({**n, "bare": None}, False), ({**n, "labels": None}, False), ({**n, "boxes": [{}]}, False),
               ({**n, "values": {"a": None}}, False)]
    # The first value of each field after a read: tags, limits, boxes, maybe, nothing, maybe_map, no_map, few,
    # few_empty, few_null and labels.
    empty = [[], {}, [], [], None, {}, None, [], [], None, {}]
    swapped = {**n, "maybe": None, "nothing": [], "maybe_map": None, "no_map": {}, "few_empty": None, "few_null": ["y"]}
    writes = [("", n), ("empty", {**n, "tags": [], "limits": {}, "maybe": []}),
              ("null", {**n, "maybe": None, "maybe_map": None}), ("few", REJECT), ("high", REJECT)]
    lost = lambda pointer: tuple((pointer, "metadata-loss", op) for op in ("schema-read", "schema-write"))

    # A map that refers back to itself through an optional property of its values keeps its default there too.
    tree = {"type": "object", "additionalProperties": {
        "type": "object", "properties": {"back": {"$ref": "#/$defs/Tree", "description": "back site"}},
        "additionalProperties": False},
        "default": {}}
    schema = {"$defs": {"Labels": labels, "Tree": tree},
              **obj({**container_properties(with_null, "#/$defs/"), "tree": {"$ref": "#/$defs/Tree"}}, "needed")}
    yield schema_case("container-defaults", schema,
                      samples + [({**n, "tree": {"a": {"back": {"b": {}}}}}, True), ({**n, "tree": {"a": 1}}, False)],
                      probe="CONTAINER_DEFAULTS", preserve=True, writes=writes,
                      fields=[(n, [*empty, {}]),
                              ({**swapped, "tree": {"a": {"back": {"b": {}}}}},
                               [[], {}, [], None, [], None, {}, [], None, ["y"], {}, {"a": {"back": {"b": {}}}}])],
                      warnings=lost("/$defs/Labels/default") + lost("/$defs/Tree/default"))

    # A definition that a property and a map value both use gives its default to the property only.
    tags = {"type": "array", "items": {"type": "string"}, "default": []}
    schema = {"$schema": DRAFT7, "definitions": {"Labels": labels, "Tags": tags}, **obj({
        **container_properties(with_null, "#/definitions/"), "lists": {"$ref": "#/definitions/Tags"},
        "tag_map": dictionary({"$ref": "#/definitions/Tags"})}, "needed")}
    yield Case("draft7-container-defaults", schema, schema,
               samples + [({**n, "lists": ["a"], "tag_map": {"a": []}}, True), ({**n, "lists": None}, False)],
               probe="DRAFT7_CONTAINER_DEFAULTS", preserve=True, writes=writes,
               fields=[(n, [*empty, []]), ({**swapped, "lists": ["a"]}, [[], {}, [], None, [], None, {}, [], None,
                                                                         ["y"], {}, ["a"]])])

    # OpenAPI 3.0 marks a nullable schema with nullable: true, and ignores a default beside $ref.
    nullable = lambda s: {**s, "nullable": True}
    properties = container_properties(nullable, "#/components/schemas/")
    properties["lists"] = {"$ref": "#/components/schemas/Tags", "default": ["x"]}
    oracle = {**container_properties(with_null, "#/$defs/"), "lists": tags}
    for key in ("labels", "label_map"):
        oracle[key] = {"labels": labels, "label_map": dictionary(labels)}[key]
    yield Case("openapi30-container-defaults",
               openapi("3.0.3", {"Root": obj(properties, "needed"), "Labels": labels, "Tags": tags}),
               obj(oracle, "needed"), samples + [({**n, "lists": ["a"]}, True), ({**n, "lists": None}, False)],
               probe="OPENAPI30_CONTAINER_DEFAULTS", preserve=True, writes=writes,
               fields=[(n, [*empty, []])],
               warnings=lost("/components/schemas/Labels/default") + lost("/components/schemas/Tags/default"))

    # An explicit [] of a property that another key depends on stays in the written JSON.
    schema = {"type": "object", "properties": {"list": {"type": "array", "items": {"type": "string"}, "default": []},
                                               "other": {"type": "string"}},
              "dependentRequired": {"list": ["other"]}, "additionalProperties": False}
    yield schema_case("container-default-presence", schema,
                      [({}, True), ({"list": []}, False), ({"list": [], "other": "x"}, True), ({"other": "x"}, True)],
                      writes=[("", {})], preserve=True, presence_defaults=("/properties/list/default",))

    # A property that refers to a named nullable container starts with the default of the definition.
    # The writer omits a field that holds its default, so no sample gives a field its default.
    strings = {"type": "array", "items": {"type": "string"}}
    names = {"maybe": ("MaybeTags", strings, ["seed"]), "none": ("NoTags", strings, None),
             "maybe_map": ("MaybeMap", dictionary({"type": "string"}), {}),
             "no_map": ("NoMap", dictionary({"type": "string"}), None)}
    named = lambda null, keys: {names[k][0]: {**null(names[k][1]), "default": names[k][2]} for k in keys}
    refs = lambda prefix, keys: {k: {"$ref": prefix + names[k][0]} for k in keys}
    samples = [({}, True), ({"maybe_map": None, "no_map": {}}, True),
               ({"maybe_map": {"a": "b"}, "no_map": {"c": "d"}}, True),
               ({"maybe_map": {"a": 1}}, False), ({"no_map": []}, False)]
    lists = [({"maybe": None, "none": []}, True), ({"maybe": ["a"], "none": []}, True), ({"none": [1]}, False),
             ({"maybe": {}}, False)]
    # A 2020-12 $defs entry must be an object, so only the maps are named there.
    maps = ("maybe_map", "no_map")
    schema = {"$defs": named(with_null, maps), **obj({**refs("#/$defs/", maps), "map_values": dictionary(
        {"$ref": "#/$defs/MaybeMap"})})}
    yield schema_case("named-container-defaults", schema,
                      samples + [({"map_values": {"a": None, "b": {}}}, True), ({"map_values": {"a": 1}}, False)],
                      probe="NAMED_CONTAINER_DEFAULTS", preserve=True, writes=[("", {})],
                      fields=[({}, [{}, None]), ({"maybe_map": None, "no_map": {}}, [None, {}])],
                      warnings=lost("/$defs/MaybeMap/default") + lost("/$defs/NoMap/default"))
    schema = {"$schema": DRAFT7, "definitions": named(with_null, names), **obj(refs("#/definitions/", names))}
    yield Case("draft7-named-container-defaults", schema, schema, samples + lists,
               probe="DRAFT7_NAMED_CONTAINER_DEFAULTS", preserve=True, writes=[("", {})],
               fields=[({}, [["seed"], None, {}, None]), ({"maybe": None, "none": ["x"], "maybe_map": None, "no_map": {}},
                                                     [None, ["x"], None, {}])])
    yield Case("openapi30-named-container-defaults",
               openapi("3.0.3", {"Root": obj(refs("#/components/schemas/", names)), **named(nullable, names)}),
               obj({k: {**with_null(names[k][1]), "default": names[k][2]} for k in names}), samples + lists,
               probe="OPENAPI30_NAMED_CONTAINER_DEFAULTS", preserve=True, writes=[("", {})],
               fields=[({}, [["seed"], None, {}, None])],
               warnings=sum((lost(f"/components/schemas/{names[k][0]}/default") for k in names), ()))


def number_cases():
    # Each sample compares with the bounds as its double does, so Python's comparisons agree with the reader.
    number = {"type": "number"}
    # OpenAPI 3.0 writes an exclusive bound as the inclusive keyword and a boolean.
    exclusive = lambda key, v: {key: v}
    exclusive30 = lambda key, v: {key[9].lower() + key[10:]: v, key: True}
    properties = lambda maybe, bound=exclusive: {
        "price": {**number, "minimum": 0, **bound("exclusiveMaximum", 1000)},
        "ratio": {**number, "maximum": 1.5, "default": 0.5}, "big": number, "maybe": maybe,
        "list": {"type": "array", "items": {**number, "minimum": -1.5}},
        "map": dictionary({**number, **bound("exclusiveMinimum", 0)}),
        "count": {**number, "minimum": -1e19, "maximum": 1e19},
        # 2**64 is the double of 18446744073709552000, and its shortest text is not 18446744073709551616.
        "far": {**number, "minimum": 18446744073709552000, "maximum": 18446744073709552000,
                "default": 18446744073709552000},
        "lost": {**number, "default": 2**64}, "huge": {**number, "maximum": 1e23}}
    nullable = {"type": ["number", "null"], "exclusiveMinimum": -1}
    oracle = obj(properties(nullable), "price")
    draft7 = {"$schema": DRAFT7, **obj(properties({**number, "exclusiveMinimum": -1}), "price")}
    sources = {"2020-12": {"$schema": DIALECT, **oracle},
               "3.0.3": openapi("3.0.3", {"Root": obj(properties({**number, "nullable": True,
                                                                   **exclusive30("exclusiveMinimum", -1)},
                                                                  exclusive30), "price")}),
               "3.1.1": openapi("3.1.1", {"Root": oracle}), "draft7": draft7}
    one = {"price": 1}
    samples = [({}, False), ({"price": 0}, True), ({"price": 0.0}, True), ({"price": -0.5}, False),
               ({"price": 999.5}, True), ({"price": 1000}, False), ({"price": 1000.0}, False), ({"price": "1"}, False),
               ({"price": True}, False), ({"price": None}, False), ({**one, "ratio": 1.5}, True),
               ({**one, "ratio": 1.75}, False), ({**one, "ratio": 2}, False), ({**one, "big": 1e300}, True),
               ({**one, "big": -1e300}, True), ({**one, "big": 2**64}, True), ({**one, "big": -(2**63) - 1}, True),
               ({**one, "maybe": -1}, False), ({**one, "maybe": -0.5}, True), ({**one, "maybe": "x"}, False),
               ({**one, "list": [-1.5, 0, 2]}, True), ({**one, "list": [-2]}, False),
               ({**one, "list": [1, "a"]}, False), ({**one, "map": {"a": 0}}, False),
               ({**one, "map": {"a": 0.25}}, True), ({**one, "count": 10**19}, True),
               ({**one, "count": 10**19 + 1}, False), ({**one, "count": -2e19}, False),
               ({**one, "count": -(10**19)}, True), ({**one, "far": 18446744073709552000}, True),
               ({**one, "far": 2e19}, False), ({**one, "far": 1e19}, False), ({**one, "lost": 2**64}, True),
               ({**one, "huge": 10**23}, True), ({**one, "huge": 1e24}, False), ({**one, "zzz": 1}, False)]
    writes = [("", {"price": 0.0}), ("half", {"price": 0.5}), ("top", REJECT), ("ratio", {"price": 0.0, "ratio": 1.5}),
              ("ratio-high", REJECT), ("maybe-low", REJECT), ("list", {"price": 0.0, "list": [-1.5]}),
              ("list-low", REJECT), ("map-zero", REJECT), ("count", {"price": 0.0, "count": 1e19}),
              ("count-high", REJECT), ("big", {"price": 0.0, "big": 1e300})]
    for name, document in sources.items():
        extra = [({**one, "maybe": None}, name != "draft7")]
        null = [("maybe-null", {"price": 0.0, "maybe": None})] if name != "draft7" else []
        yield Case("numbers-" + name, document, draft7 if name == "draft7" else oracle, samples + extra,
                   probe="NUMBERS" if name != "draft7" else "DRAFT7_NUMBERS", writes=writes + null,
                   fields=[({"price": 5}, [5.0, 0.5, 2.0**64]), ({"price": 0.1, "ratio": -3}, [0.1, -3.0, 2.0**64])])

    # An integer token outside std::int64_t still matches the number of Open, so the two disagree only there.
    schema = {"$defs": {"Closed": obj({"n": {"type": "integer"}}, "n"), "Open": obj({"n": number}, "n")},
              "oneOf": [{"$ref": "#/$defs/Closed"}, {"$ref": "#/$defs/Open"}]}
    read = ("/oneOf", "accepts-invalid", "read")
    yield schema_case("oneOf-number-overlap", schema,
                      [({"n": 1}, False), ({"n": 1.5}, True), ({"n": 2**63}, False, read),
                       ({"n": -(10**19)}, False, read), ({"n": "x"}, False)],
                      probe="ONEOF_NUMBER", writes=[("whole", REJECT), ("half", {"n": 1.5}),
                                                    ("big", {"n": 1e19}, ("/oneOf", "output-unchecked", "write"))])


def string_cases():
    # Python counts code points, as JSON Schema does. Write a supplementary character as "😀", not as a surrogate pair.
    ok = {"code": "ab"}
    schema = obj({
        "code": {"type": "string", "minLength": 2, "maxLength": 3},
        "note": {"type": ["string", "null"], "maxLength": 2},
        "tags": {"type": "array", "items": {"type": "string", "minLength": 1}},
        "labels": dictionary({"type": "string", "maxLength": 1}),
        "level": {"type": "string", "enum": ["a", "bb", "ccc", "dddd"], "minLength": 2, "maxLength": 3},
        "maybe": {"type": ["string", "null"], "enum": [None, "a"], "minLength": 2},
        "blank": {"type": "string", "minLength": 0, "maxLength": 0}}, "code")
    yield schema_case("string-lengths", schema,
                      [({}, False), ({"code": ""}, False), ({"code": "a"}, False), (ok, True), ({"code": "abc"}, True),
                       ({"code": "abcd"}, False), ({"code": "日本語"}, True), ({"code": "日本語x"}, False),
                       ({"code": "😀"}, False), ({"code": "😀😀"}, True), ({"code": "e\u0301"}, True),
                       ({"code": "a\u0000b"}, True), ({"code": "a\u0000bc"}, False), ({"code": None}, False),
                       ({"code": 12}, False), ({**ok, "note": None}, True), ({**ok, "note": "xy"}, True),
                       ({**ok, "note": "xyz"}, False), ({**ok, "tags": ["a", "😀"]}, True), ({**ok, "tags": [""]}, False),
                       ({**ok, "labels": {"k": "x"}}, True), ({**ok, "labels": {"k": ""}}, True),
                       ({**ok, "labels": {"k": "xy"}}, False), ({**ok, "level": "bb"}, True),
                       ({**ok, "level": "ccc"}, True), ({**ok, "level": "a"}, False), ({**ok, "level": "dddd"}, False),
                       ({**ok, "level": "ee"}, False), ({**ok, "maybe": None}, True), ({**ok, "maybe": "a"}, False),
                       ({**ok, "blank": ""}, True), ({**ok, "blank": "x"}, False)],
                      probe="STRINGS", preserve=True,
                      writes=[("", REJECT), ("ab", ok), ("abcd", REJECT), ("kanji", {"code": "日本語"}),
                              ("emoji", REJECT), ("emoji2", {"code": "😀😀"}), ("note-null", {**ok, "note": None}),
                              ("note-long", REJECT), ("tag", {**ok, "tags": ["a"]}), ("tag-empty", REJECT),
                              ("label-long", REJECT), ("level-a", REJECT), ("level-bb", {**ok, "level": "bb"}),
                              ("maybe-a", REJECT), ("maybe-null", {**ok, "maybe": None}), ("blank-x", REJECT)])

    # A default outside the bounds stays as the sentinel of an optional read field. Length and format both decide.
    schema = obj({
        "brief": {"type": "string", "minLength": 2, "default": "x"},
        "ip": {"type": "string", "format": "ipv4", "maxLength": 9, "default": "192.0.2.10"},
        "word": {"type": "string", "format": "ipv4", "maxLength": 20, "default": "bad"},
        "fit": {"type": "string", "maxLength": 3, "default": "abc"},
        "edge": {"type": "string", "minLength": 2, "default": "ab"},
        "wide": {"type": "string", "maxLength": 3, "default": "日本語"},
        "none": {"type": ["string", "null"], "minLength": 2, "default": None}})
    yield schema_case("string-length-defaults", schema,
                      [({}, True), ({"brief": "x"}, False), ({"brief": "xy"}, True), ({"ip": "192.0.2.10"}, False),
                       ({"ip": "192.0.2.1"}, True), ({"ip": "bad"}, False), ({"word": "bad"}, False),
                       ({"word": "192.0.2.1"}, True), ({"fit": "ab"}, True), ({"fit": "abcd"}, False),
                       ({"none": "x"}, False), ({"none": "xy"}, True), ({"edge": "a"}, False),
                       ({"wide": "日本語x"}, False), ({"wide": "日本"}, True)],
                      probe="STRING_DEFAULTS", preserve=True, assert_formats=True,
                      fields=[({}, ["x", "192.0.2.10", "bad", "abc", None, "ab", "日本語"])],
                      writes=[("", {}), ("brief", REJECT), ("brief-ok", {"brief": "xy"}), ("ip", REJECT),
                              ("ip-ok", {"ip": "192.0.2.1"}), ("none", REJECT), ("none-null", {"none": None})])

    code = {"type": "string", "minLength": 2, "maxLength": 3}
    common = obj({"code": code, "note": {"type": ["string", "null"], "maxLength": 2},
                  "list": {"type": "array", "items": code}}, "code")
    for version in ("3.0.3", "3.1.1"):
        note = {"type": "string", "nullable": True} if version == "3.0.3" else {"type": ["string", "null"]}
        source = obj({"code": {"$ref": "#/components/schemas/Code"}, "note": {**note, "maxLength": 2},
                      "list": {"type": "array", "items": {"$ref": "#/components/schemas/Code"}}}, "code")
        yield Case("openapi-string-lengths-" + version, openapi(version, {"Code": code, "Root": source}), common,
                   [({}, False), (ok, True), ({"code": "a"}, False), ({"code": "abcd"}, False),
                    ({**ok, "note": None}, True), ({**ok, "note": "abc"}, False), ({**ok, "list": ["abc"]}, True),
                    ({**ok, "list": ["a"]}, False)],
                   probe="OPENAPI_STRINGS", preserve=True,
                   writes=[("", REJECT), ("ab", ok), ("abcd", REJECT), ("note", REJECT),
                           ("list", {**ok, "list": ["abc"]}), ("list-short", REJECT)])
        root = {"type": "string", "minLength": 1, "maxLength": 2}
        yield Case("openapi-string-root-" + version, openapi(version, {"Root": root}), root,
                   [("", False), ("a", True), ("ab", True), ("abc", False), (None, False)],
                   probe="STRING_ROOT", preserve=True, writes=[("", REJECT), ("a", "a"), ("abc", REJECT)])

    # draft-07 ignores the siblings of $ref, so "sibling" takes no length.
    schema = {"$schema": DRAFT7, "definitions": {
        "Code": {"type": "string", "minLength": 2, "maxLength": 3.0, "default": "x"}, "Word": {"type": "string"}},
        **obj({"code": {"$ref": "#/definitions/Code"}, "plain": {"type": "string", "maxLength": 1},
               "list": {"type": "array", "items": {"$ref": "#/definitions/Code"}},
               "sibling": {"$ref": "#/definitions/Word", "minLength": 2}})}
    yield Case("draft7-string-lengths", schema, schema,
               [({}, True), ({"code": "x"}, False), ({"code": "xy"}, True), ({"code": "xyzw"}, False),
                ({"plain": "a"}, True), ({"plain": "ab"}, False), ({"list": ["ab"]}, True), ({"list": ["a"]}, False),
                ({"sibling": "a"}, True), ({"sibling": 1}, False)],
               probe="DRAFT7_STRINGS", preserve=True, fields=[({}, "x")],
               writes=[("", {}), ("code", {"code": "xy"}), ("short", REJECT), ("plain", REJECT), ("list", REJECT),
                       ("sibling", {"sibling": "a"})])

    # Both alternatives accept a string of length 2, so oneOf rejects it. The first alternative cannot hold "abc",
    # but only the second one reads its JSON, so the validated write accepts it.
    def alternative(low, high):
        return obj({"s": {"type": "string", "minLength": low, "maxLength": high}}, "s")
    yield schema_case("string-length-oneof", {"oneOf": [alternative(1, 2), alternative(2, 3)]},
                      [({"s": ""}, False), ({"s": "a"}, True), ({"s": "ab"}, False), ({"s": "abc"}, True),
                       ({"s": "abcd"}, False)],
                      probe="STRING_ONEOF",
                      writes=[("one", {"s": "a"}), ("two", REJECT), ("three", {"s": "abc"}),
                              ("first-three", {"s": "abc"})])


def pattern_cases():
    # Python's re and ECMA-262 differ on line terminators, so run.py keeps the strings of these cases printable ASCII.
    ok = {"code": "AB"}
    schema = obj({
        "code": {"type": "string", "pattern": "^[A-Z]{2,3}$"},
        "note": {"type": ["string", "null"], "pattern": "^n"},
        "tags": {"type": "array", "items": {"type": "string", "pattern": "^[a-z]+$"}},
        "labels": dictionary({"type": "string", "pattern": "^[0-9]*$"}),
        "quoted": {"type": "string", "pattern": '^"[^"\\\\]*\\\\?"$'},
        "brief": {"type": "string", "minLength": 2, "pattern": "b"}}, "code")
    yield schema_case("string-patterns", schema,
                      [({}, False), (ok, True), ({"code": "ABC"}, True), ({"code": "A"}, False),
                       ({"code": "ABCD"}, False), ({"code": "ab"}, False), ({"code": "xAB"}, False),
                       ({"code": None}, False), ({**ok, "note": None}, True), ({**ok, "note": "nice"}, True),
                       ({**ok, "note": "bad"}, False), ({**ok, "tags": ["a", "bc"]}, True),
                       ({**ok, "tags": ["a", "B"]}, False), ({**ok, "tags": [""]}, False),
                       ({**ok, "labels": {"k": "12"}}, True), ({**ok, "labels": {"k": ""}}, True),
                       ({**ok, "labels": {"k": "1a"}}, False), ({**ok, "quoted": '"x"'}, True),
                       ({**ok, "quoted": '"x\\"'}, True), ({**ok, "quoted": '"a\\b"'}, False),
                       ({**ok, "quoted": '"x"y'}, False), ({**ok, "brief": "ab"}, True), ({**ok, "brief": "cab"}, True),
                       ({**ok, "brief": "b"}, False), ({**ok, "brief": "ac"}, False)],
                      probe="STRING_PATTERNS", preserve=True,
                      writes=[("", REJECT), ("code", ok), ("lower", REJECT), ("note", {**ok, "note": "nope"}),
                              ("note-bad", REJECT), ("note-null", {**ok, "note": None}), ("tag", {**ok, "tags": ["a"]}),
                              ("tag-bad", REJECT), ("label", {**ok, "labels": {"k": "7"}}), ("label-bad", REJECT),
                              ("quoted", {**ok, "quoted": '"a\\"'}), ("quoted-bad", REJECT),
                              ("brief", {**ok, "brief": "abc"}), ("brief-bad", REJECT)])

    # A default that the pattern rejects stays as the sentinel of an optional read field, as a length violation does.
    # An element default never reaches the model, so the regenerated schema loses it either way.
    schema = obj({
        "must": {"type": "string", "pattern": "^[0-9]+$", "default": "x"},
        "fit": {"type": "string", "pattern": "^[a-z]+$", "default": "abc"},
        "miss": {"type": "string", "pattern": "^[a-z]+$", "default": "ABC"},
        "both": {"type": "string", "minLength": 4, "pattern": "^[a-z]+$", "default": "AB"},
        "ip": {"type": "string", "format": "ipv4", "pattern": "^192\\.", "default": "10.0.0.1"},
        "near": {"type": "string", "format": "ipv4", "pattern": "^192\\.", "default": "192.0.2.1"},
        "none": {"type": ["string", "null"], "pattern": "^n", "default": None},
        "list": {"type": "array", "items": {"type": "string", "pattern": "^[a-z]$", "default": "Z"}},
        "map": dictionary({"type": "string", "pattern": "^[a-z]$", "default": "y"})}, "must")
    must = {"must": "1"}
    yield schema_case("string-pattern-defaults", schema,
                      [({}, False), (must, True), ({"must": "x"}, False), ({**must, "fit": "xyz"}, True),
                       ({**must, "fit": "X"}, False), ({**must, "miss": "abc"}, True), ({**must, "miss": "ABC"}, False),
                       ({**must, "both": "abcd"}, True), ({**must, "both": "abc"}, False),
                       ({**must, "ip": "192.0.2.1"}, True), ({**must, "ip": "10.0.0.1"}, False),
                       ({**must, "ip": "192.0.2"}, False), ({**must, "none": "no"}, True),
                       ({**must, "none": "x"}, False), ({**must, "list": ["a"]}, True), ({**must, "list": ["Z"]}, False),
                       ({**must, "map": {"k": "y"}}, True), ({**must, "map": {"k": "yy"}}, False)],
                      probe="STRING_PATTERN_DEFAULTS", preserve=True, assert_formats=True,
                      fields=[(must, ["abc", "ABC", "AB", "10.0.0.1", "192.0.2.1", None])],
                      writes=[("", REJECT), ("must", must), ("miss", REJECT), ("miss-ok", {**must, "miss": "abc"}),
                              ("ip", REJECT), ("none-null", {**must, "none": None}), ("list", REJECT)])

    code = {"type": "string", "pattern": "^[A-Z]{2}$"}
    for version in ("3.0.3", "3.1.1"):
        note = {"type": "string", "nullable": True} if version == "3.0.3" else {"type": ["string", "null"]}
        ref = {"$ref": "#/components/schemas/Code"}
        source = obj({"code": ref, "alt": ref, "note": {**note, "pattern": "^n"},
                      "list": {"type": "array", "items": ref}}, "code")
        common = obj({"code": code, "alt": code, "note": {"type": ["string", "null"], "pattern": "^n"},
                      "list": {"type": "array", "items": code}}, "code")
        yield Case("openapi-string-patterns-" + version, openapi(version, {"Code": code, "Root": source}), common,
                   [({}, False), (ok, True), ({"code": "ab"}, False), ({"code": "ABC"}, False),
                    ({**ok, "alt": "CD"}, True), ({**ok, "alt": "c"}, False), ({**ok, "note": None}, True),
                    ({**ok, "note": "no"}, True), ({**ok, "note": "x"}, False), ({**ok, "list": ["XY"]}, True),
                    ({**ok, "list": ["X"]}, False)],
                   probe="OPENAPI_PATTERNS", preserve=True,
                   writes=[("", REJECT), ("code", ok), ("lower", REJECT), ("alt", {**ok, "alt": "CD"}),
                           ("alt-bad", REJECT), ("note-bad", REJECT), ("list", {**ok, "list": ["XY"]}),
                           ("list-bad", REJECT)])

    # draft-07 ignores the siblings of $ref, so "sibling" takes no pattern.
    schema = {"$schema": DRAFT7, "definitions": {
        "Code": {"type": "string", "pattern": "^[a-z]+$", "default": "Q"}, "Word": {"type": "string"}},
        **obj({"code": {"$ref": "#/definitions/Code"},
               "list": {"type": "array", "items": {"$ref": "#/definitions/Code"}},
               "sibling": {"$ref": "#/definitions/Word", "pattern": "^x"}})}
    yield Case("draft7-string-patterns", schema, schema,
               [({}, True), ({"code": "Q"}, False), ({"code": "ab"}, True), ({"list": ["ab"]}, True),
                ({"list": ["A"]}, False), ({"sibling": "y"}, True), ({"sibling": 1}, False)],
               probe="DRAFT7_PATTERNS", preserve=True, fields=[({}, "Q")],
               writes=[("", {}), ("code", {"code": "ab"}), ("bad", REJECT), ("list", REJECT),
                       ("sibling", {"sibling": "y"})])

    # Both alternatives accept "ab", so oneOf rejects it. Only the second alternative reads {"s": "cb"}.
    def alternative(regex):
        return obj({"s": {"type": "string", "pattern": regex}}, "s")
    yield schema_case("string-pattern-oneof", {"oneOf": [alternative("^a"), alternative("b$")]},
                      [({"s": "ab"}, False), ({"s": "ac"}, True), ({"s": "cb"}, True), ({"s": "cc"}, False)],
                      probe="PATTERN_ONEOF",
                      writes=[("first", {"s": "ac"}), ("both", REJECT), ("second", {"s": "cb"}),
                              ("first-second", {"s": "cb"})])

    # Without the patterns, the model accepts what only a pattern rejects. A default that only the pattern rejects
    # becomes an ordinary default.
    def witness(pointer):
        return (pointer + "/pattern", "accepts-invalid", "read")

    def unchecked(pointer):
        return (pointer + "/pattern", "output-unchecked", "write")
    schema = obj({
        "code": {"type": "string", "pattern": "^[A-Z]+$"},
        "tags": {"type": "array", "items": {"type": "string", "pattern": "^[a-z]+$"}},
        "labels": dictionary({"type": "string", "pattern": "^[0-9]+$"}),
        "miss": {"type": "string", "pattern": "^[a-z]+$", "default": "ABC"},
        "fit": {"type": "string", "maxLength": 2, "pattern": "^x", "default": "xyz"}}, "code")
    yield schema_case("string-pattern-dropped", schema,
                      [(ok, True), ({"code": "ab"}, False, witness("/properties/code")), ({"code": 1}, False),
                       ({**ok, "tags": ["a"]}, True), ({**ok, "tags": ["A"]}, False, witness("/properties/tags/items")),
                       ({**ok, "labels": {"k": "x"}}, False, witness("/properties/labels/additionalProperties")),
                       ({**ok, "miss": "abc"}, True), ({**ok, "miss": "ABC"}, False, witness("/properties/miss")),
                       ({**ok, "fit": "xy"}, True), ({**ok, "fit": "xyz"}, False),
                       ({**ok, "fit": "ab"}, False, witness("/properties/fit"))],
                      probe="STRING_NO_PATTERN", preserve=True, no_pattern=True,
                      fields=[(ok, ["ABC", "xyz"])],
                      writes=[("", {"code": ""}, unchecked("/properties/code")), ("code", ok),
                              ("lower", {"code": "ab"}, unchecked("/properties/code")),
                              ("tag", {**ok, "tags": ["A"]}, unchecked("/properties/tags/items")),
                              ("miss", {**ok, "miss": "XYZ"}, unchecked("/properties/miss")), ("fit", REJECT)])

    # The singleton enums still tell the alternatives apart, so the generator keeps the oneOf.
    schema = {"oneOf": [obj({"kind": {"type": "string", "enum": [kind]}, "v": {"type": "string", "pattern": regex}},
                            "kind", "v") for kind, regex in (("x", "^a"), ("y", "^b"))]}
    yield schema_case("string-pattern-dropped-oneof", schema,
                      [({"kind": "x", "v": "a1"}, True), ({"kind": "y", "v": "b"}, True),
                       ({"kind": "x", "v": "b1"}, False, witness("/oneOf/0/properties/v")),
                       ({"kind": "y", "v": "a"}, False, witness("/oneOf/1/properties/v")),
                       ({"kind": "z", "v": "a"}, False)],
                      probe="PATTERN_ONEOF_DROPPED", no_pattern=True,
                      writes=[("x", {"kind": "x", "v": "a"}),
                              ("x-b", {"kind": "x", "v": "b"}, unchecked("/oneOf/0/properties/v"))])


def long_text_cases():
    # A text over 1024 characters reaches the header as a split literal. A 300000-character description passes
    # the constant evaluation of GCC only when the literal does not become an array of characters.
    key = "-" * 1100 + "k"
    word = "v" * 2000
    fill = 'f"\\?' * 400
    schema = obj({
        "note": {"type": "string", "description": ('\u00e9"\\?\n7' + "a" * 20) * 12000},
        "code": {"type": "string", "title": "T" * 2000, "pattern": "^(?:" + "|".join(f"w{i}" for i in range(400)) + ")$"},
        "level": {"type": "string", "enum": ["s", word]},
        "fill": {"type": "string", "default": fill, "examples": ["e" * 1500]},
        "mate": {"type": "string"},
        key: {"type": "string"}})
    schema["dependentRequired"] = {key: ["mate"]}
    yield schema_case("long-texts", schema,
                      [({}, True), ({"code": "w399"}, True), ({"code": "w400"}, False), ({"level": word}, True),
                       ({"level": word[1:]}, False), ({"level": "s"}, True), ({key: "a"}, False),
                       ({key: "a", "mate": "x"}, True), ({"k": "a"}, False)],
                      probe="LONG_TEXTS", preserve=True, fields=[({}, [fill, None])],
                      writes=[("", {}), ("level", {"level": word}), ("level-bad", REJECT), ("key", REJECT),
                              ("key-mate", {key: "a", "mate": "x"})])

    # A text with NUL is wrapped with its size at any length, so that the header keeps the bytes after NUL.
    long = "p" * 1100 + "\0q"
    schema = obj({
        "note": {"type": "string", "description": "a\0b", "title": long},
        "fill": {"type": "string", "default": "x\0y"},
        "wide": {"type": "string", "default": long, "maxLength": 1102}})
    yield schema_case("long-nul-texts", schema,
                      [({}, True), ({"fill": "a\0"}, True), ({"wide": long[:-1] + "r"}, True), ({"wide": long + "r"}, False),
                       ({"fill": 1}, False)],
                      probe="LONG_NUL_TEXTS", preserve=True, fields=[({}, ["x\0y", long])],
                      writes=[("", {}), ("wide", {"wide": long}), ("wide-bad", REJECT)])


def comment_cases():
    # A field and a type keep $comment. An element, a union, an alias, and a site that is not a field lose it.
    both = ("schema-read", "schema-write")
    lost = lambda *paths: tuple((path + "/$comment", "metadata-loss", op) for path in paths for op in both)
    text = 'end */ "q" \\ line\nnext \0 \u00e9 ' + "c" * 1100
    box = {**obj({"k": {"type": "boolean", "$comment": "k field"}}), "$comment": "box own"}
    schema = obj({
        "n": {"type": "integer", "minimum": 0, "maximum": 9, "$comment": "n field"},
        "s": {"type": "string", "examples": ["a"], "$comment": "s field"},
        "t": {"type": "string", "$comment": text},
        "list": {"type": "array", "$comment": "list field", "items": {"type": "integer", "$comment": "item"}},
        "boxes": {"type": "array", "items": {"$ref": "#/$defs/Box", "$comment": "element site"}},
        "rows": {"type": "array", "items": {**obj({"r": {"type": "integer"}}), "$comment": "row own"}},
        "map": dictionary({"type": "string", "$comment": "value"}, **{"$comment": "map field"}),
        "any": dictionary({"$comment": "only"}),
        "maybe": {"type": ["integer", "null"], "$comment": "maybe field"},
        "ns": {**obj({"x": {"type": "integer"}}), "type": ["object", "null"], "$comment": "ns own"},
        "nb": {"type": ["array", "null"], "items": {"type": "integer"}, "$comment": "nb field"},
        "a": {"$ref": "#/$defs/Box", "$comment": "a site"},
        "b": {"$ref": "#/$defs/Box", "$comment": "b site"},
        "c": {"$ref": "#/$defs/Box"},
        "bag": {"$ref": "#/$defs/Bag", "$comment": "bag site"},
        "$comment": {"type": "string", "$comment": "named field"},
        "open": {**obj({"o": {"type": "integer"}}), "additionalProperties": {"$comment": "open extra"}}})
    schema.update({"$comment": text, "$defs": {
        "Box": box, "Bag": dictionary({"type": "integer"}, **{"$comment": "bag own"}),
        "Unused": {"type": "object", "title": "Unused", "$comment": "unused"}}})
    full = {"n": 3, "s": "x", "t": "y", "list": [1], "boxes": [{"k": True}], "rows": [{"r": 1}], "map": {"a": "b"},
            "any": {"z": [1]}, "maybe": None, "ns": {"x": 1}, "nb": None, "a": {"k": False}, "b": {}, "c": {},
            "bag": {"x": 1}, "$comment": "named", "open": {"o": 1, "extra": True}}
    yield schema_case("comment-json-schema", schema,
                      [({}, True), (full, True), ({"n": 10}, False), ({"$comment": 1}, False), ({"a": {"k": 1}}, False),
                       ({"bag": {"x": "y"}}, False), ({"ns": None}, True), ({"extra": 1}, False)],
                      probe="COMMENTS", preserve=True, neutral=True,
                      writes=[("", {}), ('{"n":3}', {"n": 3}), ("n-high", REJECT),
                              ('{"$comment":"named","a":{"k":true}}', {"$comment": "named", "a": {"k": True}})],
                      warnings=lost("/properties/list/items", "/properties/boxes/items",
                                    "/properties/map/additionalProperties", "/properties/any/additionalProperties",
                                    "/properties/open/additionalProperties"))

    main = {**obj({"v": {"type": "integer"}}), "$comment": "main own"}
    yield schema_case("comment-root-ref", {"$ref": "#/$defs/Main", "$comment": "root site", "$defs": {"Main": main}},
                      [({}, True), ({"v": 1}, True), ({"v": "x"}, False), ({"w": 1}, False)],
                      probe="COMMENTS", preserve=True, neutral=True, writes=[("", {}), ('{"v":1}', {"v": 1})],
                      warnings=lost(""))

    kind = lambda name: {"type": "string", "enum": [name]}
    first = {**obj({"kind": kind("a"), "x": {"type": "integer"}}, "kind"), "$comment": "first own"}
    second = {**obj({"kind": kind("b"), "y": {"type": "string"}}, "kind"), "$comment": "second own"}
    union = {"$comment": "union own", "oneOf": [{"$ref": "#/$defs/First", "$comment": "alternative site"}, second],
             "$defs": {"First": first}}
    yield schema_case("comment-union", union,
                      [({"kind": "a"}, True), ({"kind": "b", "y": "z"}, True), ({"kind": "a", "y": "z"}, False),
                       ({}, False)],
                      probe="COMMENTS", preserve=True, neutral=True,
                      writes=[('{"kind":"a","x":1}', {"kind": "a", "x": 1}), ('{"kind":"b"}', {"kind": "b"})],
                      warnings=lost("", "/oneOf/0"))

    code = {"type": "string", "maxLength": 3, "$comment": "code own"}
    schema = {"$schema": DRAFT7, "$comment": "root own", "definitions": {
        "Code": code, "Box": box, "Unused": {"type": "string", "$comment": "unused"}}, **obj({
            "code": {"$ref": "#/definitions/Code"},
            "codes": {"type": "array", "items": {"$ref": "#/definitions/Code"}},
            "box": {"$ref": "#/definitions/Box", "$comment": "ignored beside a draft-07 reference"},
            "map": dictionary({"type": "integer", "$comment": "value"}, **{"$comment": "map field"}),
            "any": dictionary({"$comment": "only"}),
            "open": {**obj({"o": {"type": "boolean"}}), "additionalProperties": {"$comment": "open extra"}}})}
    yield Case("comment-draft7", schema, schema,
               [({}, True), ({"code": "abc", "codes": ["a"], "box": {"k": True}, "map": {"a": 1}}, True),
                ({"code": "abcd"}, False), ({"codes": ["abcd"]}, False), ({"map": {"a": "x"}}, False),
                ({"any": {"z": [1]}, "open": {"o": True, "extra": 1}}, True), ({"open": {"o": 1}}, False)],
               probe="COMMENTS", preserve=True, neutral=True, writes=[("", {}), ('{"code":"ab"}', {"code": "ab"})],
               warnings=lost("/definitions/Code", "/properties/map/additionalProperties",
                             "/properties/any/additionalProperties", "/properties/open/additionalProperties"))

    ref = lambda name, comment=None: {"$ref": "#/components/schemas/" + name,
                                      **({"$comment": comment} if comment else {})}
    other = {**obj({"kind": kind("b")}, "kind"), "$comment": "other own"}
    components = {
        "Box": box, "Other": other, "Code": code, "Al": ref("Code", "alias"),
        "U": {"oneOf": [ref("Box", "alternative site"), ref("Other")], "$comment": "union own"},
        "Root": obj({"al": ref("Al", "al site"), "u": ref("U", "u site"), "code": ref("Code", "code site"),
                     "codes": {"type": "array", "items": ref("Code", "element site")}, "box": ref("Box")})}
    oracle = {"$schema": DIALECT, **obj({
        "al": code, "u": {"oneOf": [box, other], "$comment": "union own"}, "code": code,
        "codes": {"type": "array", "items": code}, "box": box})}
    root = "/components/schemas/"
    yield Case("comment-openapi31", openapi("3.1.1", components), oracle,
               [({}, True), ({"al": "abc", "u": {"k": True}, "code": "a", "codes": ["b"], "box": {}}, True),
                ({"al": "abcd"}, False), ({"u": {"kind": "b"}}, True), ({"u": {"kind": "c"}}, False),
                ({"codes": ["abcd"]}, False)],
               probe="COMMENTS", preserve=True, neutral=True, writes=[("", {}), ('{"code":"ab"}', {"code": "ab"})],
               warnings=lost(root + "Al", root + "U", root + "U/oneOf/0", root + "Root/properties/codes/items"))

    components = {"Box": box, "Other": other,
                  "Root": {"oneOf": [ref("Box", "alternative site"), ref("Other")], "$comment": "union own"}}
    yield Case("comment-openapi31-union", openapi("3.1.1", components),
               {"$schema": DIALECT, "oneOf": [box, other], "$comment": "union own"},
               [({}, True), ({"k": True}, True), ({"kind": "b"}, True), ({"kind": "c"}, False)],
               probe="COMMENTS", preserve=True, neutral=True,
               writes=[('{"k":true}', {"k": True}), ('{"kind":"b"}', {"kind": "b"})],
               warnings=lost(root + "Root", root + "Root/oneOf/0"))


def any_cases():
    # A schema without a type holds any JSON value. An element and a map value lose their annotations.
    both = ("schema-read", "schema-write")
    lost = lambda *paths: tuple((path, "metadata-loss", op) for path in paths for op in both)
    doc = {"k": [1, "x\0y", None, True], "r": 2.5}
    schema = obj({
        "need": {}, "any": {"title": "Any", "description": "Any JSON value", "$comment": "free"}, "yes": True,
        "none": {"default": None}, "big": {"default": 2**64 - 1}, "low": {"default": -(2**63)},
        "doc": {"default": doc}, "lost": {"default": 2**64},
        "list": {"type": "array", "items": {}}, "trues": {"type": "array", "items": True},
        "notes": {"type": "array", "items": {"description": "note", "default": 1}},
        "map": dictionary(True),
        "open": {**obj({"o": {"type": "integer"}}), "additionalProperties": {"title": "Extra"}}}, "need")
    full = {"need": {"a": [1, None]}, "any": 1.5, "yes": False, "none": "z", "big": 2**63, "low": [], "doc": None,
            "lost": "s", "list": [1, "a", None, {}], "trues": [[]], "notes": [True], "map": {"a": None},
            "open": {"o": 1, "x": [2]}}
    yield schema_case("any-2020-12", schema,
                      [({}, False), ({"need": None}, True), ({"need": 2**64 - 1}, True), ({"need": -(2**63)}, True),
                       (full, True), ({"need": 1, "list": 5}, False), ({"need": 1, "map": []}, False),
                       ({"need": 1, "open": {"o": "x"}}, False), ({"need": 1, "zz": 1}, False)],
                      probe="ANY", preserve=True,
                      fields=[({"need": 1}, [True, None, 2**64 - 1, -(2**63), doc, '{"need":1}']),
                              ({"need": 1, "none": "z", "big": 3},
                               [True, "z", 3, -(2**63), doc, '{"big":3,"need":1,"none":"z"}'])],
                      writes=[("", {"need": None}),
                              ('{"need":[1],"any":null,"big":2}', {"need": [1], "any": None, "big": 2})],
                      warnings=lost("/properties/notes/items/description", "/properties/notes/items/default",
                                    "/properties/open/additionalProperties/title"))

    schema = {"$schema": DRAFT7, "definitions": {"Free": {"description": "Free"}, "Yes": True},
              **obj({"a": {}, "b": True, "free": {"$ref": "#/definitions/Free"}, "yes": {"$ref": "#/definitions/Yes"},
                     "list": {"type": "array", "items": {}}, "d": {"default": "x"}}, "a")}
    yield Case("any-draft7", schema, schema,
               [({}, False), ({"a": None}, True),
                ({"a": 1, "b": [], "free": {}, "yes": "s", "list": [1, "x"], "d": 2}, True),
                ({"a": 1, "list": {}}, False), ({"a": 1, "c": 1}, False)],
               probe="ANY_DRAFT7", preserve=True, fields=[({"a": 1}, [True, "x", '{"a":1}'])],
               writes=[("", {"a": None}), ('{"a":2,"d":"x"}', {"a": 2, "d": "x"})])

    ref = lambda name: {"$ref": "#/components/schemas/" + name}
    root = "/components/schemas/"
    samples = [({}, False), ({"a": None}, True), ({"a": 1, "n": "x", "free": [], "list": [None, 1]}, True),
               ({"a": 1, "list": 1}, False), ({"a": 1, "c": 1}, False)]
    components = {"Free": {"description": "Free"}, "Empty": {},
                  "Root": obj({"a": {}, "n": {"nullable": False, "default": None}, "free": ref("Free"),
                               "list": {"type": "array", "items": {"title": "Item"}},
                               "map": {"type": "object", "additionalProperties": ref("Free")},
                               "open": {"type": "object", "additionalProperties": ref("Empty")}}, "a")}
    oracle = {"$schema": DIALECT, **obj({"a": {}, "n": {"default": None}, "free": {"description": "Free"},
                                         "list": {"type": "array", "items": {"title": "Item"}},
                                         "map": {"type": "object", "additionalProperties": {"description": "Free"}},
                                         "open": {"type": "object", "additionalProperties": {}}}, "a")}
    yield Case("any-openapi30", openapi("3.0.3", components), oracle, samples,
               probe="ANY_OPENAPI30", preserve=True, fields=[({"a": 1}, [True, None, '{"a":1}'])],
               writes=[("", {"a": None}), ('{"a":true,"n":null}', {"a": True, "n": None})],
               warnings=lost(root + "Root/properties/list/items/title"))

    components = {"Yes": True, "Dflt": {"description": "Dflt", "default": {"k": 1}},
                  "Root": obj({"y": ref("Yes"), "d": ref("Dflt"), "t": True,
                               "list": {"type": "array", "items": True},
                               "map": {"type": "object", "additionalProperties": {**ref("Yes"), "$comment": "C"}}},
                              "y")}
    oracle = {"$schema": DIALECT, **obj({"y": {}, "d": {"description": "Dflt", "default": {"k": 1}}, "t": True,
                                         "list": {"type": "array", "items": {}},
                                         "map": {"type": "object", "additionalProperties": True}}, "y")}
    yield Case("any-openapi31", openapi("3.1.1", components), oracle,
               [({}, False), ({"y": None}, True), ({"y": [1], "d": {"k": 2}, "t": "x", "list": [{}, None]}, True),
                ({"y": 1, "list": {}}, False), ({"y": 1, "c": 1}, False)],
               probe="ANY_OPENAPI31", preserve=True, fields=[({"y": 1}, [{"k": 1}, '{"y":1}'])],
               writes=[("", {"y": None}), ('{"y":1,"t":[]}', {"y": 1, "t": []})],
               warnings=lost(root + "Dflt/default", root + "Root/properties/map/additionalProperties/$comment"))

    # Loose keeps an integer outside std::int64_t, so only Loose reads it while the source matches both.
    schema = {"$defs": {"Closed": obj({"n": {"type": "integer"}}, "n"), "Loose": obj({"n": {}}, "n")},
              "oneOf": [{"$ref": "#/$defs/Closed"}, {"$ref": "#/$defs/Loose"}]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("any-oneOf-overlap", schema,
                      [({"n": 1}, False), ({"n": "x"}, True), ({"n": None}, True), ({}, False),
                       ({"n": 2**63}, False, read), ({"n": -(10**19)}, False, read)],
                      probe="ANY_ONEOF", writes=[("small", REJECT), ("text", {"n": "x"}),
                                                 ("big", {"n": 2**63}, write)])


def unique_cases():
    unique = lambda items, **keys: {"type": "array", "items": items, "uniqueItems": True, **keys}
    digit = {"type": "integer", "minimum": -9, "maximum": 9}
    string = {"type": "string"}
    schema = obj({"ints": unique(digit, minItems=1), "reals": unique({"type": "number"}), "names": unique(string),
                  "loose": {"type": "array", "items": string, "uniqueItems": False}}, "ints")
    one = {"ints": [1]}
    yield schema_case("unique-scalars", schema,
                      [(one, True), ({"ints": [1, 1]}, False), ({"ints": [1, 2]}, True),
                       ({**one, "reals": [1, 1.0]}, False), ({**one, "reals": [0, -0.0]}, False),
                       ({**one, "reals": [0.5, 1.5]}, True), ({**one, "names": ["a", "b"]}, True),
                       (Raw('{"ints":[1],"names":["a","\\u0061"]}'), False), ({**one, "loose": ["a", "a"]}, True)],
                      probe="UNIQUE_SCALARS", preserve=True,
                      writes=[("", one), ("ints", REJECT), ("reals", REJECT), ("names", REJECT),
                              ("loose", {**one, "loose": ["a", "a"]}), ("pair", {"ints": [1, 2], "names": ["a", "b"]})])

    open_box = {"type": "object", "properties": {"k": {"type": "boolean"}}}
    box = obj({"a": {"type": "boolean", "default": False}})
    schema = obj({"open": unique(open_box), "boxes": unique(box), "values": unique({})})
    yield schema_case("unique-objects", schema,
                      [({}, True), (Raw('{"open":[{"k":true,"z":1},{"z":1,"k":true}]}'), False),
                       ({"open": [{"k": True, "z": 1}, {"k": True, "z": 2}]}, True),
                       ({"open": [{"k": True}, {"k": True, "z": None}]}, True),
                       ({"boxes": [{}, {"a": False}]}, True), ({"boxes": [{}, {}]}, False),
                       ({"values": [1, 1.0]}, False), ({"values": [1, True]}, True),
                       (Raw('{"values":[{"a":1,"b":2},{"b":2,"a":1}]}'), False)],
                      probe="UNIQUE_OBJECTS", preserve=True,
                      presence_defaults=("/properties/boxes/items/properties/a/default",),
                      writes=[("", {}), ("boxes", {"boxes": [{}, {"a": False}]}), ("boxes-dup", REJECT),
                              ("near", REJECT), ("values", {"values": [1, True]})])

    grid = unique(unique(digit))
    schema = obj({"grid": grid, "map": {"type": "object", "additionalProperties": unique(string)},
                  "maybe": unique(digit, type=["array", "null"]), "nulls": unique({**digit, "type": ["integer", "null"]})})
    yield schema_case("unique-nested", schema,
                      [({}, True), ({"grid": [[1, 2], [2, 1]]}, True), ({"grid": [[1], [1]]}, False),
                       ({"grid": [[1, 1]]}, False), ({"map": {"a": ["x", "y"], "b": ["x"]}}, True),
                       ({"map": {"a": ["x", "x"]}}, False), ({"maybe": None}, True), ({"maybe": [1, 1]}, False),
                       ({"nulls": [None, 1]}, True), ({"nulls": [None, None]}, False)],
                      probe="UNIQUE_NESTED", preserve=True,
                      writes=[("", {}), ("grid", {"grid": [[1, 2], [2, 1]]}), ("grid-dup", REJECT),
                              ("inner-dup", REJECT), ("map-dup", REJECT), ("nulls-dup", REJECT)])

    # Box comes before Root, so the generator first visits it outside an array with uniqueItems.
    tags = unique(string)
    boxes = {"boxes": unique({"$ref": "#/components/schemas/Box"})}
    root = obj({"tags": {"$ref": "#/components/schemas/Tags"},
                "list": unique({**digit, "nullable": True}, nullable=True), **boxes})
    oracle = obj({"tags": tags, "list": unique({**digit, "type": ["integer", "null"]}, type=["array", "null"]),
                  "boxes": unique(box)})
    samples = [({}, True), ({"tags": ["a", "b"]}, True), ({"tags": ["a", "a"]}, False), ({"list": None}, True),
               ({"list": [None, 1]}, True), ({"list": [None, None]}, False), ({"list": [2, 2]}, False),
               ({"boxes": [{}, {"a": False}]}, True), ({"boxes": [{}, {}]}, False)]
    writes = [("", {}), ("tags", {"tags": ["a", "b"]}), ("tags-dup", REJECT), ("list-dup", REJECT)]
    presence = ("/components/schemas/Box/properties/a/default",)
    yield Case("openapi30-unique", openapi("3.0.3", {"Box": box, "Tags": tags, "Root": root}), oracle, samples,
               probe="UNIQUE_OPENAPI", preserve=True, writes=writes, presence_defaults=presence)
    root = obj({"tags": {"$ref": "#/components/schemas/Tags"},
                "list": unique({**digit, "type": ["integer", "null"]}, type=["array", "null"]), **boxes})
    yield Case("openapi31-unique", openapi("3.1.1", {"Box": box, "Tags": tags, "Root": root}), oracle, samples,
               probe="UNIQUE_OPENAPI", preserve=True, writes=writes, presence_defaults=presence)

    # Each definition below Box is reached through one keyword only, so each one tests one branch of the walk.
    ref = lambda name: {"$ref": "#/definitions/" + name}
    reached = ("Box", "Child", "Leaf", "Inner", "Choice")
    schema = {"$schema": DRAFT7, "definitions": {"Tags": tags, **{name: box for name in reached}}, **obj({
        "tags": ref("Tags"), "digits": unique(digit), "boxes": unique(ref("Box")),
        "holders": unique({"type": "object", "properties": {"child": ref("Child")}}),
        "maps": unique({"type": "object", "additionalProperties": ref("Leaf")}),
        "rows": unique({"type": "array", "items": ref("Inner")}),
        "choices": unique({"anyOf": [ref("Choice"), {"type": "null"}]})})}
    yield Case("draft7-unique", schema, schema,
               [({}, True), ({"tags": ["a", "a"]}, False), ({"digits": [3, 3]}, False), ({"digits": [3, 4]}, True),
                ({"boxes": [{}, {"a": False}]}, True), ({"boxes": [{"a": True}, {"a": True}]}, False),
                ({"holders": [{"child": {}}, {"child": {"a": False}}]}, True),
                ({"holders": [{"child": {}}, {"child": {}}]}, False),
                ({"maps": [{"x": {}}, {"x": {"a": False}}]}, True), ({"maps": [{"x": {}}, {"x": {}}]}, False),
                ({"rows": [[{}], [{"a": False}]]}, True), ({"rows": [[{}], [{}]]}, False),
                ({"choices": [{}, {"a": False}, None]}, True), ({"choices": [None, None]}, False)],
               probe="UNIQUE_DRAFT7", preserve=True,
               presence_defaults=tuple(f"/definitions/{name}/properties/a/default" for name in reached),
               writes=[("", {}), ("tags-dup", REJECT), ("boxes", {"boxes": [{}, {"a": False}]}),
                       ("boxes-dup", REJECT)])


def examples_cases():
    # Examples of any JSON value stay where title stays. An element, and a list with a value that a yyjson::value
    # cannot keep, lose them.
    both = ("schema-read", "schema-write")
    lost = lambda *paths: tuple((path + "/examples", "metadata-loss", op) for path in paths for op in both)
    box = {**obj({"k": {"type": "boolean"}}), "examples": [{"k": True}, "not a box"]}
    null = {"type": "null"}
    schema = obj({
        "i": {"type": "integer", "examples": [1, "x"]},
        "n": {"type": "number", "examples": [1.0, 100.0, 0.5, -1e-300]},
        "b": {"type": "boolean", "examples": [True]},
        "z": {"type": "null", "examples": [None]},
        "a": {"type": "array", "items": {"type": "integer", "examples": [3]}, "examples": [[1, 2], []]},
        "m": {**dictionary({"type": "string"}), "examples": [{"k": "v"}]},
        "v": {"examples": [1, "a", None, {"x": [1]}]},
        "s": box,
        "ns": {"anyOf": [box, null], "examples": [None]},
        "ts": {**obj({"k": {"type": "boolean"}}), "type": ["object", "null"], "examples": [None, {"k": False}]},
        "r": {"anyOf": [{"$ref": "#/$defs/Box"}, null], "examples": [None]},
        "ref": {"$ref": "#/$defs/Box"},
        "big": {"type": "integer", "examples": [2**70]}})
    schema.update({"examples": [{}, {"i": 1}], "$defs": {"Box": box}})
    full = {"i": 2, "n": 0.5, "b": False, "z": None, "a": [1], "m": {"k": "v"}, "v": [None], "s": {"k": True},
            "ns": None, "ts": {"k": True}, "r": {"k": False}, "ref": {}, "big": 1}
    yield schema_case("examples-json-schema", schema,
                      [({}, True), (full, True), ({"i": "x"}, False), ({"s": "not a box"}, False),
                       ({"ns": {"k": 1}}, False), ({"ts": None}, True), ({"extra": 1}, False)],
                      probe="EXAMPLES", preserve=True, writes=[("", {}), (json.dumps(full), full)],
                      warnings=lost("/properties/a/items", "/properties/big"))

    def ref(name):
        return {"$ref": "#/definitions/" + name}
    schema = {"$schema": DRAFT7, "definitions": {"Box": box}, "examples": [{"m": {}}], **obj({
        "i": {"type": "integer", "minimum": 0, "examples": [0, -1]},
        "m": {**dictionary({"type": "integer"}), "examples": [{"a": 1}]},
        "ns": {"anyOf": [ref("Box"), null], "examples": [None, {"k": True}]},
        "list": {"type": "array", "items": ref("Box"), "examples": [[{"k": False}]]}})}
    full = {"i": 1, "m": {"a": 2}, "ns": None, "list": [{"k": True}]}
    yield Case("draft7-examples", schema, schema,
               [({}, True), (full, True), ({"i": -1}, False), ({"ns": {"k": "x"}}, False)],
               probe="EXAMPLES", preserve=True, writes=[("", {}), (json.dumps(full), full)])


def tagged_union_cases():
    emitted = (Path(__file__).parent / "fixtures" / "explicit-tag.schema.json").read_bytes()
    document = json.loads(emitted)
    circle_value = {"shape": {"kind": "circle", "r": 1}}
    square_value = {"shape": {"kind": "square", "side": 2}}
    yield Case("tagged-library", document, document,
               [(circle_value, True), (square_value, True), ({"shape": {"kind": "circle", "side": 1}}, False),
                ({"shape": {"kind": "square", "side": 2**31}}, False)], source_bytes=emitted,
               probe="LIBRARY_TAG", writes=[("circle", circle_value), ("square", square_value),
                                             ("bad-tag", REJECT), ("bad-body", REJECT)])
    circle = obj({"kind": {"type": "string", "const": "circle"},
                  "r": {"type": "integer", "minimum": 1},
                  "children": {"type": "array", "items": {"$ref": "#/$defs/Circle"}}}, "kind", "r")
    square = obj({"kind": {"enum": ["square"]}, "side": {"type": "integer"}}, "kind", "side")
    c, s = {"kind": "circle", "r": 1}, {"kind": "square", "side": 2}
    for keyword in ("oneOf", "anyOf"):
        union = {keyword: [{"$ref": "#/$defs/Circle"}, square]}
        schema = {"$defs": {"Circle": circle}, **obj({"shape": union}, "shape")}
        yield schema_case("tagged-" + keyword, schema,
                          [({"shape": x}, True) for x in (c, s, {**c, "children": [c]})] +
                          [({"shape": x}, False) for x in ({"r": 1}, {**c, "kind": 1}, {**c, "kind": "other"},
                                                            {**s, "kind": "circle"}, {**c, "r": 0}, {**s, "r": 1})],
                          probe="TAGGED_UNION", writes=[("circle", {"shape": c}), ("square", {"shape": s}),
                                                       ("bad-body", REJECT), ("bad-tag", REJECT)])

    def tagged(tag):
        return obj({"event-type": {"type": "string", "enum": [tag]}}, "event-type")

    union = {"oneOf": [tagged("a"), tagged("b")]}
    sample = {"event-type": "a"}
    for dialect in (DIALECT, DRAFT7):
        nullable = {"anyOf": [union, {"type": "null"}], "examples": [None, sample], "$comment": "field"}
        root = {"$schema": dialect, **obj({"maybe": nullable, "list": {"type": "array", "items": union},
                                          "map": {"type": "object", "additionalProperties": union},
                                          "nested": {"anyOf": [{"type": "boolean"}, union]}})}
        yield Case("tagged-nullable-" + ("draft7" if dialect == DRAFT7 else "2020"), root, root,
                   [({}, True), ({"maybe": None}, True), ({"maybe": sample, "nested": True}, True),
                    ({"list": [sample], "map": {"x": sample}, "nested": sample}, True),
                    ({"maybe": {"event-type": "other"}}, False), ({"list": [None]}, False)], preserve=True,
                   probe="TAGGED_CONTAINERS", writes=[("", {}), ('{"maybe":null}', {"maybe": None}),
                                                       (json.dumps({"maybe": sample}), {"maybe": sample})])
    for version in ("3.0.3", "3.1.1"):
        hint = {"propertyName": "event-type", "mapping": {"a": "not-a-branch"}}
        root = obj({"s": {**union, "discriminator": hint}}, "s")
        yield Case("tagged-openapi-" + version, openapi(version, {"Root": root}), obj({"s": union}, "s"),
                   [({"s": sample}, True), ({"s": {"event-type": "b"}}, True), ({"s": {}}, False)],
                   probe="TAGGED_CONTAINERS", writes=[("", REJECT), (json.dumps({"s": sample}), {"s": sample})],
                   warnings=tuple(("/components/schemas/Root/properties/s/discriminator", "metadata-loss", op)
                                  for op in ("schema-read", "schema-write")))


def kind_union_cases():
    # Alternatives of distinct JSON kinds give a variant. Integer and number count as one kind.
    null, string, boolean = {"type": "null"}, {"type": "string"}, {"type": "boolean"}
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    item = obj({"k": {"type": "boolean", "default": False}})
    schema = obj({
        "a": {"anyOf": [{"type": "string", "minLength": 1}, digit], "title": "A", "description": "Either",
              "$comment": "C"},
        "b": {"oneOf": [boolean, {"type": "array", "items": {"type": "string", "maxLength": 1}}, null]},
        "p": {"anyOf": [boolean, {"type": "integer"}]},
        "c": {"type": "array", "items": {"oneOf": [string, item]}},
        "m": {"type": "object", "additionalProperties": {
            "oneOf": [{"type": "number", "maximum": 5}, {"type": "string", "enum": ["x", "y"]}]}}}, "a")
    base = {"a": "x"}
    values = {"a": 3, "b": ["q"], "p": True, "c": ["s", {"k": True}], "m": {"u": 2.5, "v": "y"}}
    yield schema_case("kind-union", schema,
                      [({}, False), (base, True), (values, True), ({"a": ""}, False), ({"a": 10}, False),
                       ({"a": 1.5}, False), ({"a": None}, False), ({"a": True}, False), ({**base, "b": None}, True),
                       ({**base, "b": []}, True), ({**base, "b": ["ab"]}, False), ({**base, "b": 1}, False),
                       ({**base, "p": 2}, True), ({**base, "p": 1.5}, False), ({**base, "p": "x"}, False),
                       ({**base, "p": None}, False), ({**base, "c": [{}]}, True), ({**base, "c": [1]}, False),
                       ({**base, "c": [{"k": 1}]}, False), ({**base, "m": {"u": 6}}, False),
                       ({**base, "m": {"u": "z"}}, False), ({**base, "m": {"u": None}}, False)],
                      probe="KIND_UNION", preserve=True,
                      writes=[("", base), ("values", values), ("b-null", {**base, "b": None}), ("a-empty", REJECT),
                              ("a-high", REJECT), ("b-long", REJECT), ("m-high", REJECT), ("m-bad", REJECT)],
                      # The index of a, b, and p, and k of the first item of c, which takes its default.
                      fields=[(base, [0, -1, -1, None]), ({"a": 3, "b": None, "p": True, "c": [{}]}, [1, 2, 0, False]),
                              ({**base, "b": [], "p": 1}, [0, 1, 1, None]), ({**base, "p": 1.0}, [0, -1, 1, None])])

    def ref(name):
        return {"$ref": "#/definitions/" + name}
    byte = {"type": "integer", "minimum": 0, "maximum": 255}
    definitions = {"Color": {"anyOf": [{"type": "string", "enum": ["red", "blue"]}, byte, obj({"r": byte}, "r")]},
                   "Box": obj({"k": boolean}, "k")}
    schema = {"$schema": DRAFT7, "definitions": definitions, **obj({
        "fg": ref("Color"), "bg": ref("Color"),
        "list": {"type": "array", "items": {"oneOf": [ref("Box"), {"type": "string", "maxLength": 2}]}},
        "nested": {"anyOf": [null, boolean, {"anyOf": [string, {"type": "number"}]}]},
        "map": {"type": "object", "additionalProperties": {
            "anyOf": [{"type": ["string", "null"]}, {"type": "integer", "minimum": 0}]}}}, "fg")}
    base = {"fg": "red"}
    values = {"fg": {"r": 1}, "bg": 255, "list": [{"k": True}, "ab"], "nested": "s",
              "map": {"a": None, "b": "x", "c": 3}}
    yield Case("draft7-kind-union", schema, schema,
               [({}, False), (base, True), (values, True), ({"fg": "green"}, False), ({"fg": 256}, False),
                ({"fg": {}}, False), ({"fg": None}, False), ({**base, "list": [1]}, False),
                ({**base, "list": ["abc"]}, False), ({**base, "list": [{"k": 1}]}, False),
                ({**base, "nested": 1.5}, True), ({**base, "nested": None}, True), ({**base, "nested": False}, True),
                ({**base, "nested": []}, False), ({**base, "map": {"a": -1}}, False),
                ({**base, "map": {"a": True}}, False)],
               probe="DRAFT7_KIND_UNION", preserve=True,
               writes=[("", base), ("values", values), ("fg-bad", REJECT), ("map-neg", REJECT), ("list-long", REJECT)])

    # A component of mixed kinds is a struct that holds the variant, so it keeps its title.
    components = {"Color": {"anyOf": [{"type": "string", "enum": ["red", "blue"]}, byte], "title": "Color"},
                  "Maybe": {"oneOf": [string, null]}, "Box": obj({"k": boolean}, "k")}
    either = {"anyOf": [string, {"type": "integer"}]}
    source = obj({"color": {"$ref": "#/components/schemas/Color"}, "maybe": {"$ref": "#/components/schemas/Maybe"},
                  "id": {**either, "readOnly": True},
                  "boxes": {"type": "array", "items": {"oneOf": [{"$ref": "#/components/schemas/Box"}, boolean]}}})
    oracle = obj({"color": components["Color"], "maybe": components["Maybe"], "id": source["properties"]["id"],
                  "boxes": {"type": "array", "items": {"oneOf": [components["Box"], boolean]}}})
    values = {"color": 7, "maybe": None, "id": "i", "boxes": [{"k": True}, False]}
    yield Case("openapi31-kind-union", openapi("3.1.1", {**components, "Root": source}), oracle,
               [({}, True), (values, True), ({"color": "green"}, False), ({"color": 256}, False),
                ({"maybe": 1}, False), ({"id": None}, False), ({"boxes": [{}]}, False), ({"boxes": [None]}, False)],
               writes=[("", {}), ("values", values), ("color-bad", REJECT)],
               probe="OPENAPI31_KIND_UNION", preserve=True,
               warnings=(("/components/schemas/Root/properties/id/anyOf/1/type", "rejects-valid", "read"),))

    # In OpenAPI 3.0, an alternative admits null with nullable.
    source = obj({"v": {"anyOf": [{"type": "string", "nullable": True, "maxLength": 2}, {"type": "integer",
                                                                                       "minimum": 0}]}})
    oracle = obj({"v": {"anyOf": [{"type": ["string", "null"], "maxLength": 2}, {"type": "integer", "minimum": 0}]}})
    yield Case("openapi30-kind-union", openapi("3.0.3", {"Root": source}), oracle,
               [({}, True), ({"v": None}, True), ({"v": "ab"}, True), ({"v": 3}, True), ({"v": "abc"}, False),
                ({"v": -1}, False), ({"v": True}, False)],
               writes=[("", {}), ("null", {"v": None}), ("three", {"v": 3}), ("long", REJECT)],
               probe="OPENAPI30_KIND_UNION", preserve=True)


def count_cases():
    string = {"type": "string"}
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    # The root, each struct and each map hold different bounds, so a bound in the wrong place changes a sample.
    # A struct with minProperties writes every field, so its optional fields keep their presence.
    box = {**obj({"a": {"type": "boolean", "default": False}, "b": string}), "minProperties": 1, "maxProperties": 1}
    capped = {"type": "object", "properties": {"c": {"type": "integer", "default": 0}}, "maxProperties": 1}
    schema = {**obj({
        "flag": {"type": "boolean", "default": True}, "box": box,
        "open": {"type": "object", "properties": {"k": string}, "minProperties": 2, "maxProperties": 3},
        "capped": capped, "tags": dictionary(string, minProperties=1, maxProperties=2),
        "maybe": {"type": ["object", "null"], "additionalProperties": digit, "minProperties": 1},
        "rows": {"type": "array", "items": dictionary(digit, maxProperties=1)},
        "nest": {"type": "object", "properties": {"k": string},
                 "additionalProperties": dictionary(digit, minProperties=1)},
        "zero": dictionary(string, maxProperties=0),
        "choice": {"oneOf": [string, dictionary(string, minProperties=1)]},
        "either": {"anyOf": [{"type": "object", "properties": {"a": {"type": "boolean", "default": True}},
                              "additionalProperties": False, "minProperties": 1}, {"type": "null"}]}}),
        "minProperties": 1, "maxProperties": 5}
    five = {"flag": True, "box": {"a": False}, "tags": {"a": "x"}, "rows": [], "zero": {}}
    yield schema_case("count-json-schema", schema,
                      [({}, False), ({"flag": False}, True), ({"maybe": None}, True), ({"box": {}}, False),
                       ({"box": {"a": False}}, True), ({"box": {"b": "x"}}, True), ({"box": {"a": True, "b": "x"}}, False),
                       ({"open": {"k": "x"}}, False), ({"open": {"k": "x", "z": 1}}, True),
                       ({"open": {"y": 1, "z": 2, "w": 3, "v": 4}}, False), ({"capped": {}}, True),
                       ({"capped": {"d": None}}, True), ({"capped": {"c": 1, "d": 2}}, False), ({"tags": {}}, False),
                       ({"tags": {"a": "x"}}, True), ({"tags": {"a": "x", "b": "y", "c": "z"}}, False),
                       ({"maybe": {}}, False), ({"maybe": {"a": 1}}, True), ({"rows": [{}, {"a": 1}]}, True),
                       ({"rows": [{"a": 1, "b": 2}]}, False), ({"nest": {"q": {}}}, False),
                       ({"nest": {"k": "x", "q": {"a": 1}}}, True), ({"zero": {}}, True), ({"zero": {"a": "x"}}, False),
                       ({"choice": "s"}, True), ({"choice": {}}, False), ({"choice": {"a": "b"}}, True),
                       ({"either": None}, True), ({"either": {}}, False), ({"either": {"a": True}}, True),
                       (five, True), ({**five, "maybe": None}, False)],
                      probe="COUNT_JSON_SCHEMA", preserve=True,
                      presence_defaults=("/properties/flag/default", "/properties/box/properties/a/default",
                                         "/properties/either/anyOf/0/properties/a/default"),
                      writes=[("", REJECT), ("flag", {"flag": True}), ("box-empty", REJECT), ("box", {"box": {"a": False}}),
                              ("box-both", REJECT), ("open", {"open": {"k": "x", "z": 1}}), ("open-one", REJECT),
                              ("tags", {"tags": {"a": "x"}}), ("tags-many", REJECT), ("maybe-null", {"maybe": None}),
                              ("maybe-empty", REJECT), ("row", REJECT), ("nest", REJECT), ("zero", REJECT),
                              ("choice", REJECT), ("six", REJECT)])

    # The empty default of a map with minProperties breaks its bound.
    schema = obj({"tags": {**dictionary(string, minProperties=1), "default": {}},
                  "few": {**dictionary(string, maxProperties=1), "default": {}}})
    yield schema_case("count-map-default", schema,
                      [({}, True), ({"tags": {}}, False), ({"tags": {"a": "b"}}, True),
                       ({"few": {"a": "b", "c": "d"}}, False)],
                      preserve=True, writes=[("", {})])
    yield schema_case("count-root-map", dictionary(digit, minProperties=1, maxProperties=2),
                      [({}, False), ({"a": 1}, True), ({"a": 1, "b": 2, "c": 3}, False), ({"a": 10}, False)],
                      probe="MAP_ROOT", preserve=True, writes=[("", REJECT), ("a", {"a": 1}), ("ten", REJECT)])

    # Draft-07 ignores each sibling of $ref.
    ref = {"$ref": "#/definitions/Box"}
    single = {"type": "object", "properties": {"n": {"type": "integer", "default": 1}, "m": string},
              "additionalProperties": False, "minProperties": 1}
    properties = {"box": ref, "loose": {**ref, "maxProperties": 0}, "single": single,
                  "counts": {**dictionary(digit, maxProperties=1), "default": {}},
                  "need": {**dictionary(digit, minProperties=1), "default": {}},
                  "rows": {"type": "array", "items": dictionary(digit, minProperties=1)}}
    definitions = {"Box": {"type": "object", "properties": {"k": string}, "minProperties": 1, "maxProperties": 2}}
    schema = {"$schema": DRAFT7, "definitions": definitions, **obj(properties)}
    yield Case("draft7-count", schema, {**schema, **obj({**properties, "loose": ref})},
               [({}, True), ({"box": {}}, False), ({"box": {"k": "x"}}, True), ({"box": {"z": 1}}, True),
                ({"box": {"k": "x", "y": 1, "z": 2}}, False), ({"loose": {"k": "x"}}, True), ({"single": {}}, False),
                ({"single": {"m": "x"}}, True), ({"single": {"n": 2}}, True), ({"counts": {"a": 1, "b": 2}}, False),
                ({"counts": {"a": 1}}, True), ({"need": {}}, False), ({"need": {"a": 1}}, True),
                ({"rows": [{}]}, False), ({"rows": [{"a": 1}]}, True)],
               probe="DRAFT7_COUNT", preserve=True, presence_defaults=("/properties/single/properties/n/default",),
               writes=[("", {}), ("box", {"box": {"k": "x"}}), ("box-empty", REJECT), ("single-empty", REJECT),
                       ("counts", REJECT), ("need", REJECT), ("row", REJECT)])
    schema = {"$schema": DRAFT7, **dictionary(digit, minProperties=1, maxProperties=2), "default": {}}
    yield Case("draft7-count-root-map", schema, schema,
               [({}, False), ({"a": 1}, True), ({"a": 1, "b": 2, "c": 3}, False), ({"a": 10}, False)],
               probe="MAP_ROOT", preserve=True, writes=[("", REJECT), ("a", {"a": 1}), ("ten", REJECT)])
    schema = {"$schema": DRAFT7, "$ref": "#/definitions/Box", "minProperties": 5, "definitions": {
        "Box": {"type": "object", "properties": {"k": string}, "maxProperties": 1}}}
    yield Case("draft7-count-root-ref", schema, schema,
               [({}, True), ({"k": "x"}, True), ({"z": 1}, True), ({"k": "x", "z": 1}, False)],
               preserve=True, writes=[("", {})])

    # OpenAPI 3.0 ignores each sibling of $ref, and OpenAPI 3.1 rejects one that the generator would drop.
    box = {**obj({"k": string}), "minProperties": 1}
    labels = {"type": ["object", "null"], "additionalProperties": string, "minProperties": 1}
    maybe = {**obj({"k": string}), "type": ["object", "null"], "maxProperties": 0}
    oracle = obj({"labels": labels, "box": box, "maybe": maybe})
    samples = [({}, True), ({"labels": None}, True), ({"labels": {}}, False), ({"labels": {"a": "b"}}, True),
               ({"box": {}}, False), ({"box": {"k": "x"}}, True), ({"maybe": None}, True), ({"maybe": {}}, True),
               ({"maybe": {"k": "x"}}, False)]
    writes = [("", {}), ("labels-null", {"labels": None}), ("labels-empty", REJECT), ("box-empty", REJECT)]
    for version in ("3.0.3", "3.1.1"):
        nullable = (lambda s: {**s, "type": "object", "nullable": True}) if version == "3.0.3" else (lambda s: s)
        source = obj({"labels": nullable(labels), "maybe": nullable(maybe),
                      "box": {"$ref": "#/components/schemas/Box", **({"maxProperties": 0} if version == "3.0.3" else {})}})
        yield Case(f"openapi{version[0]}{version[2]}-count", openapi(version, {"Box": box, "Root": source}), oracle,
                   samples, probe="COUNT_OPENAPI", preserve=True, writes=writes)


def const_cases():
    const = lambda value, **more: {"type": "string", "const": value, **more}
    null = {"type": "null"}
    # The constant of a type list rejects null, and the string branch of a union with null does not.
    schema = {"$defs": {"Box": obj({"kind": const("box")}, "kind")}, **obj({
        "kind": const("box"), "mode": const("on", default="on"), "bad": const("on", default="off"),
        "maybe": {"type": ["string", "null"], "const": "x"}, "either": {"anyOf": [const("x"), null]},
        "blank": const(""), "tags": {"type": "array", "items": const("a")}, "labels": dictionary(const("v")),
        "pair": const("日本", minLength=2, maxLength=2), "edge": {"anyOf": [const("abc", maxLength=2), null]},
        "box": {"$ref": "#/$defs/Box"}}, "kind")}
    k = {"kind": "box"}
    # The writer omits a mode equal to its default, so the read of mode "on" stays out of the preserved samples.
    yield schema_case("const-json-schema", schema,
                      [({}, False), (k, True), ({"kind": "boxx"}, False), ({"kind": "Box"}, False),
                       ({"kind": "box\u0000"}, False), ({"kind": "box\u0000x"}, False), ({"kind": None}, False),
                       ({"kind": 1}, False), ({**k, "mode": "off"}, False),
                       ({**k, "bad": "on"}, True), ({**k, "bad": "off"}, False), ({**k, "maybe": "x"}, True),
                       ({**k, "maybe": None}, False), ({**k, "maybe": "y"}, False), ({**k, "either": None}, True),
                       ({**k, "either": "x"}, True), ({**k, "either": "y"}, False), ({**k, "blank": ""}, True),
                       ({**k, "blank": "a"}, False), ({**k, "tags": ["a", "a"]}, True), ({**k, "tags": ["b"]}, False),
                       ({**k, "labels": {"p": "v"}}, True), ({**k, "labels": {"p": "w"}}, False),
                       ({**k, "pair": "日本"}, True), ({**k, "pair": "日本語"}, False), ({**k, "edge": None}, True),
                       ({**k, "edge": "abc"}, False), ({**k, "box": k}, True), ({**k, "box": {"kind": "bo"}}, False),
                       ({**k, "box": {}}, False)],
                      probe="CONST_JSON_SCHEMA", preserve=True, fields=[({**k}, ["on", "off"])],
                      writes=[("", REJECT), ("kind", k), ("kind-bad", REJECT), ("mode", {**k, "mode": "on"}),
                              ("bad", REJECT), ("maybe", {**k, "maybe": "x"}), ("maybe-null", REJECT),
                              ("either-null", {**k, "either": None}), ("either-y", REJECT), ("blank-x", REJECT),
                              ("tag-b", REJECT), ("label-w", REJECT), ("pair", {**k, "pair": "日本"}),
                              ("edge-null", {**k, "edge": None}), ("edge", REJECT), ("box-bad", REJECT)])

    # The constant tags separate the alternatives, so only the rejection of a large n by Cat remains.
    integer = {"type": "integer"}
    animal = lambda kind, **more: {"type": "object", "required": ["kind"], "properties": {"kind": kind, **more}}
    schema = {"$defs": {"Cat": animal(const("cat"), n=integer), "Dog": animal(const("dog"))},
              "oneOf": [{"$ref": "#/$defs/Cat"}, {"$ref": "#/$defs/Dog"}]}
    yield schema_case("oneOf-int64-const", schema,
                      [({"kind": "cat", "n": 1}, True), ({"kind": "dog", "n": 2**63}, True), ({"kind": "bird"}, False),
                       ({"kind": "cat", "n": 2**63}, True, ("/$defs/Cat/properties/n/type", "rejects-valid", "read"))],
                      probe="ONEOF_SEPARATED", writes=[("big", {"kind": "dog", "n": 2**63})])
    # Both tags accept null, so they do not separate the alternatives.
    schema = {"$defs": {"Cat": animal({"anyOf": [const("cat"), null]}, n=integer),
                        "Dog": animal({"anyOf": [const("dog"), null]})},
              "oneOf": [{"$ref": "#/$defs/Cat"}, {"$ref": "#/$defs/Dog"}]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("oneOf-int64-const-null", schema,
                      [({"kind": "cat", "n": 1}, True), ({"kind": "dog", "n": 2**63}, True), ({"kind": None}, False),
                       ({"kind": None, "n": 1}, False), ({"kind": None, "n": 2**63}, False, read),
                       ({"kind": "cat", "n": 2**63}, True, ("/$defs/Cat/properties/n/type", "rejects-valid", "read"))],
                      probe="CONST_NULL_TAGS", writes=[("big", {"kind": "dog", "n": 2**63}),
                                                       ("null-big", {"kind": None, "n": 2**63}, write)])

    # Draft-07 ignores each sibling of $ref.
    properties = {"kind": {"$ref": "#/definitions/Kind"}, "loose": {"$ref": "#/definitions/Word", "const": "z"},
                  "list": {"type": "array", "items": {"$ref": "#/definitions/Kind"}}}
    schema = {"$schema": DRAFT7, "definitions": {"Kind": const("box"), "Word": {"type": "string"}}, **obj(properties)}
    yield Case("draft7-const", schema, {**schema, **obj({**properties, "loose": {"$ref": "#/definitions/Word"}})},
               [({}, True), (k, True), ({"kind": "bo"}, False), ({"loose": "a"}, True), ({"list": ["box"]}, True),
                ({"list": ["x"]}, False)],
               probe="DRAFT7_CONST", preserve=True,
               writes=[("", {}), ("kind", k), ("kind-bad", REJECT), ("loose", {"loose": "a"})])

    ref = {"$ref": "#/components/schemas/Kind"}
    maybe = {"type": ["string", "null"], "const": "x"}
    source = obj({"kind": ref, "maybe": maybe, "either": {"anyOf": [ref, null]}}, "kind")
    oracle = obj({"kind": const("box"), "maybe": maybe, "either": {"anyOf": [const("box"), null]}}, "kind")
    yield Case("openapi31-const", openapi("3.1.1", {"Kind": const("box"), "Root": source}), oracle,
               [({}, False), (k, True), ({"kind": "x"}, False), ({**k, "maybe": None}, False),
                ({**k, "maybe": "x"}, True), ({**k, "either": None}, True), ({**k, "either": "box"}, True),
                ({**k, "either": "x"}, False)],
               probe="OPENAPI_CONST", preserve=True,
               writes=[("", REJECT), ("kind", k), ("maybe-null", REJECT), ("either-null", {**k, "either": None})])


def number_const_cases():
    integer = lambda **more: {"type": "integer", **more}
    number = lambda **more: {"type": "number", **more}
    boolean = lambda **more: {"type": "boolean", **more}
    null = {"type": "null"}
    low, high = -(2**63), 2**63 - 1
    # JSON compares numbers by value: 2.0 is the integer 2, and true is not 1.
    schema = obj({
        "n": integer(const=2), "e": integer(enum=[1, 2, low, high]), "f": boolean(const=True),
        "b": boolean(enum=[False]), "r": number(const=2.5), "w": number(enum=[0.5, 1e20, -3]), "two": number(const=2),
        "lo": integer(minimum=5, enum=[1, 7], default=1), "d": integer(enum=[1, 2], default=2),
        "bad": integer(const=3, default=4), "real": number(const=1e23, default=1e23),
        "maybe": {"type": ["integer", "null"], "const": 1}, "either": {"anyOf": [integer(const=1), null]},
        "tags": {"type": "array", "items": integer(enum=[1, 2])}, "labels": dictionary(boolean(const=False)),
        "extra": {"type": "object", "properties": {"a": {"type": "string"}},
                  "additionalProperties": number(enum=[1, 2.5])},
        "pick": {"anyOf": [integer(enum=[1, 2]), {"type": "string", "const": "x"}]}}, "n")
    k = {"n": 2}
    yield schema_case("number-const-json-schema", schema,
                      [({}, False), (k, True), ({"n": 2.0}, True), ({"n": 3}, False), ({"n": True}, False),
                       ({"n": "2"}, False), ({"n": None}, False), ({**k, "e": low}, True), ({**k, "e": high}, True),
                       ({**k, "e": 1.0}, True), ({**k, "e": 3}, False), ({**k, "e": 2**63}, False),
                       ({**k, "f": True}, True), ({**k, "f": False}, False), ({**k, "f": 1}, False),
                       ({**k, "b": False}, True), ({**k, "b": 0}, False), ({**k, "r": 2.5}, True),
                       ({**k, "r": 2.6}, False), ({**k, "w": 0.5}, True), ({**k, "w": 1e20}, True),
                       ({**k, "w": 10**20}, True), ({**k, "w": -3}, True), ({**k, "w": -3.0}, True),
                       ({**k, "w": 1}, False), ({**k, "two": 2}, True), ({**k, "two": 2.0}, True),
                       ({**k, "two": 2.5}, False), ({**k, "lo": 7}, True), ({**k, "lo": 1}, False),
                       ({**k, "lo": 5}, False), ({**k, "d": 1}, True), ({**k, "d": 3}, False),
                       ({**k, "bad": 3}, True), ({**k, "bad": 4}, False), ({**k, "real": 1e23}, True),
                       ({**k, "real": 1e22}, False), ({**k, "maybe": 1}, True), ({**k, "maybe": None}, False),
                       ({**k, "either": None}, True), ({**k, "either": 1}, True), ({**k, "either": 2}, False),
                       ({**k, "tags": [1, 2, 1]}, True), ({**k, "tags": [3]}, False),
                       ({**k, "labels": {"a": False}}, True), ({**k, "labels": {"a": True}}, False),
                       ({**k, "extra": {"a": "s", "p": 2.5, "q": 1}}, True), ({**k, "extra": {"p": 2}}, False),
                       ({**k, "pick": 2}, True), ({**k, "pick": 3}, False), ({**k, "pick": "x"}, True),
                       ({**k, "pick": "y"}, False), ({**k, "pick": True}, False)],
                      probe="NUMBER_CONST", fields=[(k, [2, 1, 1e23, 4])],
                      writes=[("", REJECT), ("n", k), ("n-bad", REJECT), ("e-low", {**k, "e": low}), ("e-bad", REJECT),
                              ("f", {**k, "f": True}), ("f-false", REJECT), ("r", {**k, "r": 2.5}), ("r-bad", REJECT),
                              ("w-big", {**k, "w": 1e20}), ("w-bad", REJECT), ("lo-1", REJECT), ("bad", REJECT),
                              ("maybe-null", REJECT), ("either-null", {**k, "either": None}), ("tag-3", REJECT),
                              ("label-true", REJECT), ("pick-3", REJECT),
                              ("pick-1", {**k, "pick": 1})])

    # The integer tags share the value 1, so they do not separate the alternatives.
    animal = lambda kind, **more: {"type": "object", "required": ["kind"], "properties": {"kind": kind, **more}}
    schema = {"$defs": {"Cat": animal(integer(const=1), n=integer()), "Dog": animal(integer(enum=[1, 2]))},
              "oneOf": [{"$ref": "#/$defs/Cat"}, {"$ref": "#/$defs/Dog"}]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("oneOf-int64-number-const", schema,
                      [({"kind": 2, "n": 2**63}, True), ({"kind": 3}, False), ({"kind": 1}, False),
                       ({"kind": 1, "n": 2**63}, False, read),
                       ({"kind": 2, "n": 1}, True)],
                      probe="NUMBER_CONST_TAGS", writes=[("big", {"kind": 2, "n": 2**63}),
                                                         ("one-big", {"kind": 1, "n": 2**63}, write)])

    # Distinct values of kind separate Cat from Dog. The bound of Fish rejects its value outside std::int64_t.
    fish = {"type": "object", "additionalProperties": False,
            "properties": {"kind": integer(), "n": number(maximum=10, enum=[5, 10**19])}}
    schema = {"$defs": {"Cat": animal(integer(const=1), n=integer()), "Dog": animal(number(enum=[2, 2.5])),
                        "Fish": fish},
              "oneOf": [{"$ref": "#/$defs/Cat"}, {"$ref": "#/$defs/Dog"}, {"$ref": "#/$defs/Fish"}]}
    yield schema_case("oneOf-int64-number-values", schema,
                      [({"kind": 2, "n": 2**63}, True), ({"kind": 2.5}, True), ({"kind": 1}, False),
                       ({"kind": 3, "n": 5}, True), ({"kind": 3, "n": 10**19}, False), ({"kind": True}, False)],
                      probe="NUMBER_VALUES", writes=[("dog", {"kind": 2.5}), ("fish", {"n": 5.0}), ("fish-big", REJECT)])

    properties = {"n": integer(enum=[1, 2]), "f": boolean(const=True), "r": number(const=0.5),
                  "list": {"type": "array", "items": integer(const=3)}}
    schema = {"$schema": DRAFT7, **obj(properties)}
    yield Case("draft7-number-const", schema, schema,
               [({}, True), ({"n": 2}, True), ({"n": 3}, False), ({"f": True}, True), ({"f": False}, False),
                ({"r": 0.5}, True), ({"r": 1}, False), ({"list": [3, 3]}, True), ({"list": [2]}, False)],
               probe="DRAFT7_NUMBER_CONST", writes=[("", {}), ("n", {"n": 2}), ("n-bad", REJECT)])

    # OpenAPI 3.0 has enum but no const. A nullable enum admits null only as a listed value.
    for version in ("3.0.3", "3.1.1"):
        if version == "3.0.3":
            nullable = lambda values: {"type": "integer", "nullable": True, "enum": values}
        else:
            nullable = lambda values: {"type": ["integer", "null"], "enum": values}
        source = obj({"lvl": nullable([1, 2, None]), "one": nullable([1]), "on": boolean(enum=[True])})
        oracle = obj({"lvl": {"type": ["integer", "null"], "enum": [1, 2, None]},
                      "one": {"type": ["integer", "null"], "enum": [1]}, "on": boolean(enum=[True])})
        yield Case(f"openapi{version[0]}{version[2]}-number-enum", openapi(version, {"Root": source}), oracle,
                   [({}, True), ({"lvl": None}, True), ({"lvl": 2}, True), ({"lvl": 3}, False), ({"one": 1}, True),
                    ({"one": None}, False), ({"on": True}, True), ({"on": False}, False)],
                   probe="OPENAPI_NUMBER_ENUM", writes=[("", {}), ("lvl-null", {"lvl": None}), ("one-null", REJECT)])


def pattern_map(value, regex="^[a-z]+$", **keys):
    return {"type": "object", "patternProperties": {regex: value}, "additionalProperties": False, **keys}


def pattern_map_cases():
    # run.py keeps the keys of these cases printable ASCII, because each regex here is a key pattern.
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    string = {"type": "string"}
    keyed = lambda value=None: dictionary(value, propertyNames={"pattern": "^k"})
    schema = {"$defs": {"Named": pattern_map(string)}, **obj({
        "counts": pattern_map(digit),
        "maybe": {**pattern_map(string), "type": ["object", "null"]},
        "either": {"oneOf": [pattern_map(string), {"type": "null"}]},
        "named": {"$ref": "#/$defs/Named"},
        "any": pattern_map(True),
        "keys": keyed(),
        "typed": keyed(digit),
        "sized": pattern_map(digit, minProperties=1, maxProperties=2),
        "fallback": pattern_map(digit, default={}),
        "slash": pattern_map(digit, "^[a/~]+$")}, "counts")}
    ok = {"counts": {}}
    yield schema_case("pattern-maps", schema,
                      [({}, False), (ok, True), ({"counts": {"a": 1, "bc": 9}}, True), ({"counts": {"A": 1}}, False),
                       ({"counts": {"a1": 1}}, False), ({"counts": {"": 1}}, False), ({"counts": {"a": 10}}, False),
                       ({"counts": {"a": "1"}}, False), ({"counts": None}, False), ({"counts": []}, False),
                       ({**ok, "maybe": None}, True), ({**ok, "maybe": {"x": "s"}}, True),
                       ({**ok, "maybe": {"X": "s"}}, False), ({**ok, "maybe": {"x": 1}}, False),
                       ({**ok, "either": None}, True), ({**ok, "either": {"x": "s"}}, True),
                       ({**ok, "either": {"X": "s"}}, False), ({**ok, "named": {"x": "s"}}, True),
                       ({**ok, "named": {"1": "s"}}, False), ({**ok, "named": None}, False),
                       ({**ok, "any": {"a": [1, None]}}, True), ({**ok, "any": {"A": 1}}, False),
                       ({**ok, "keys": {"k1": [1]}}, True), ({**ok, "keys": {"x": 1}}, False),
                       ({**ok, "typed": {"ka": 3}}, True), ({**ok, "typed": {"ka": 10}}, False),
                       ({**ok, "typed": {"a": 3}}, False), ({**ok, "sized": {}}, False),
                       ({**ok, "sized": {"a": 1}}, True), ({**ok, "sized": {"a": 1, "b": 2, "c": 3}}, False),
                       ({**ok, "sized": {"a": 1, "B": 2}}, False), ({**ok, "fallback": {"a": 1}}, True),
                       ({**ok, "fallback": {"A": 1}}, False), ({**ok, "slash": {"a/~": 1}}, True),
                       ({**ok, "slash": {"b": 1}}, False)],
                      probe="PATTERN_MAPS", preserve=True,
                      writes=[("", ok), ("a", {"counts": {"a": 1}}), ("key-bad", REJECT), ("ten", REJECT),
                              ("maybe-null", {**ok, "maybe": None}), ("maybe-bad", REJECT),
                              ("either-bad", REJECT), ("named-bad", REJECT), ("keys-bad", REJECT),
                              ("typed", {**ok, "typed": {"ka": 3}}), ("sized-big", REJECT),
                              ("slash", {**ok, "slash": {"a/~": 1}})])

    yield schema_case("pattern-map-root", pattern_map(digit),
                      [({}, True), ({"a": 9}, True), ({"A": 1}, False), ({"a": 10}, False), (None, False),
                       ([], False)],
                      probe="PATTERN_MAP_ROOT", preserve=True,
                      writes=[("", {}), ("a", {"a": 1}), ("key-bad", REJECT)])

    # Only the key patterns tell the two maps apart, and {} matches both.
    yield schema_case("pattern-map-oneof", {"oneOf": [pattern_map(digit, "^a"), pattern_map(string, "^b")]},
                      [({"a1": 1}, True), ({"b": "s"}, True), ({"ab": 1}, True), ({}, False), ({"c": 1}, False),
                       ({"a": "s"}, False), ({"a": 1, "b": "s"}, False)],
                      probe="PATTERN_MAP_ONEOF",
                      writes=[("a", {"a": 1}), ("b", {"b": "s"}), ("empty", REJECT), ("a-bad", REJECT)])

    # The map reads x as std::int64_t, and the object keeps it in a double, so a large x matches only the object.
    schema = {"oneOf": [pattern_map({"type": "integer"}, "^x$"), obj({"x": {"type": "number"}}, "x")]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("pattern-map-oneof-int64", schema,
                      [({"x": 1}, False), ({"x": 1.5}, True), ({}, True), ({"y": 1}, False),
                       ({"x": 2**63}, False, read)],
                      probe="PATTERN_MAP_INT64",
                      writes=[("empty", {}), ("whole", REJECT), ("half", {"x": 1.5}), ("big", {"x": 1e19}, write)])

    schema = {"$schema": DRAFT7, "definitions": {"Names": pattern_map(string)}, **obj({
        "counts": pattern_map(digit), "names": {"$ref": "#/definitions/Names"},
        "maybe": {**pattern_map(string), "type": ["object", "null"]}, "typed": keyed(digit)})}
    yield Case("draft7-pattern-maps", schema, schema,
               [({}, True), ({"counts": {"a": 1}}, True), ({"counts": {"A": 1}}, False),
                ({"counts": {"a": 10}}, False), ({"names": {"x": "s"}}, True), ({"names": {"X": "s"}}, False),
                ({"maybe": None}, True), ({"maybe": {"x": "s"}}, True), ({"maybe": {"X": "s"}}, False),
                ({"typed": {"k": 1}}, True), ({"typed": {"x": 1}}, False)],
               probe="DRAFT7_PATTERN_MAPS", preserve=True,
               writes=[("", {}), ("counts", {"counts": {"a": 1}}), ("key-bad", REJECT), ("names-bad", REJECT),
                       ("maybe-null", {"maybe": None})])
    schema = {"$schema": DRAFT7, **pattern_map(digit)}
    yield Case("draft7-pattern-map-root", schema, schema,
               [({}, True), ({"a": 1}, True), ({"A": 1}, False), ({"a": 10}, False), (None, False)],
               probe="DRAFT7_PATTERN_MAP_ROOT", preserve=True, writes=[("", {}), ("a", {"a": 1}), ("key-bad", REJECT)])

    counts = pattern_map(digit)
    source = obj({"c": {"$ref": "#/components/schemas/Counts"}, "k": keyed(string)}, "c")
    oracle = obj({"c": counts, "k": keyed(string)}, "c")
    yield Case("openapi31-pattern-maps", openapi("3.1.1", {"Counts": counts, "Root": source}), oracle,
               [({}, False), ({"c": {}}, True), ({"c": {"a": 1}}, True), ({"c": {"A": 1}}, False),
                ({"c": {}, "k": {"k": "s"}}, True), ({"c": {}, "k": {"x": "s"}}, False)],
               probe="OPENAPI_PATTERN_MAPS", preserve=True,
               writes=[("", {"c": {}}), ("c", {"c": {"a": 1}}), ("c-bad", REJECT), ("k-bad", REJECT)])

    # Without the patterns, a map takes every key, and its values keep their constraints.
    key = "^[a/~]+$"
    at = "/properties/counts/patternProperties/" + key.replace("~", "~0").replace("/", "~1")
    keys = "/properties/keys/propertyNames/pattern"
    schema = obj({"counts": pattern_map(digit, key), "keys": keyed(digit)})
    yield schema_case("pattern-map-dropped", schema,
                      [({}, True), ({"counts": {"a/": 1}}, True), ({"counts": {"b": 1}}, False, (at, "accepts-invalid", "read")),
                       ({"counts": {"b": 10}}, False), ({"keys": {"k": 1}}, True),
                       ({"keys": {"x": 1}}, False, (keys, "accepts-invalid", "read")), ({"keys": {"x": 10}}, False)],
                      probe="PATTERN_MAP_DROPPED", no_pattern=True,
                      writes=[("", {}), ("counts", {"counts": {"b": 1}}, (at, "output-unchecked", "write")),
                              ("ten", REJECT), ("keys", {"keys": {"x": 1}}, (keys, "output-unchecked", "write"))])


def pattern_object(patterns, **keys):
    return {"type": "object", "patternProperties": patterns, **keys}


def pattern_object_cases():
    # One pattern beside additionalProperties false is a key-pattern map, so each closed object here has two patterns.
    po = pattern_object
    integer, string = {"type": "integer"}, {"type": "string"}
    overlap = po({"^x-": string, "name$": string})
    yield schema_case("pattern-object-open-overlap", overlap,
                      [({"x-name": "abc", "other": 1}, True), ({"x-name": 1}, False),
                       ({"x-id": 1}, False), ({"name": 1}, False)],
                      probe="PATTERN_OBJECT_OPEN_OVERLAP", preserve=True,
                      writes=[("valid", {"x-name": "abc", "other": 1}), ("wrong", REJECT)])

    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    schema = {"$defs": {"Pat": po({"^x": digit, "^y": string}, additionalProperties=False)}, **obj({
        "open": po({"^x": integer, "y$": {"type": "integer", "maximum": 5}}),
        "yes": po({"^x": string}, additionalProperties=True),
        "empty": po({"^x": string}, additionalProperties={}),
        "closed": po({"^x": string, "^y": digit}, additionalProperties=False),
        "typed": po({"^x": string}, additionalProperties={"type": "boolean"}),
        "maybe": {**po({"^x": string}), "type": ["object", "null"]},
        "named": {"$ref": "#/$defs/Pat"},
        "alt": {"oneOf": [po({"^x": string}), {"type": "null"}]},
        "nested": po({"^n": obj({"v": integer}, "v")}),
        "sized": po({"^x": digit}, minProperties=1, maxProperties=2),
        "dot": po({".": digit}, additionalProperties=string),
        "uni": po({".*": string}),
        "uni_true": po({".*": string}, additionalProperties=True),
        "uni_w": po({".*": string}, additionalProperties=integer),
        "uni_all": po({".*": string}, additionalProperties={"allOf": [{"title": "t"}]}),
        "uni_enum": po({".*": string}, additionalProperties={"type": "string",
                                                              "oneOf": [{"const": "a", "title": "A"}, {"const": "b"}]}),
        "anyv": po({"^x": True, "^y": string}, additionalProperties=False),
        "two": po({".*": string, "^.*": {"type": "string", "maxLength": 2}})})}
    yield schema_case("pattern-objects", schema,
                      [({}, True), ({"open": {"x1": 3, "zy": 4, "z": "any"}}, True), ({"open": {"xy": 3}}, True),
                       ({"open": {"xy": 7}}, False), ({"open": {"x": "s"}}, False), ({"open": []}, False),
                       ({"yes": {"x": "s", "z": [1]}}, True), ({"yes": {"x": 1}}, False),
                       ({"empty": {"z": None}}, True), ({"empty": {"x": 1}}, False),
                       ({"closed": {"x": "s", "y": 3}}, True), ({"closed": {"z": 1}}, False),
                       ({"closed": {"y": 10}}, False), ({"typed": {"x": "s", "z": True}}, True),
                       ({"typed": {"z": 1}}, False), ({"typed": {"x": True}}, False), ({"maybe": None}, True),
                       ({"maybe": {"x": "s", "z": 1}}, True), ({"maybe": {"x": 1}}, False),
                       ({"named": {"x": 1, "y": "s"}}, True), ({"named": {"x": 10}}, False),
                       ({"named": None}, False), ({"named": {"q": 1}}, False), ({"alt": None}, True),
                       ({"alt": {"x": "s", "q": 1}}, True), ({"alt": {"x": 1}}, False),
                       ({"nested": {"n1": {"v": 1}, "q": 1}}, True), ({"nested": {"n1": {}}}, False),
                       ({"sized": {}}, False), ({"sized": {"x": 1}}, True), ({"sized": {"x": 1, "z": "s"}}, True),
                       ({"sized": {"x": 1, "y": 2, "z": 3}}, False), ({"sized": {"x": 10}}, False),
                       ({"dot": {"a": 1, "": "s"}}, True), ({"dot": {"": 1}}, False), ({"dot": {"a": "s"}}, False),
                       ({"uni": {"a": "s", "": "t"}}, True), ({"uni": {"a": 1}}, False),
                       ({"uni_true": {"a": "s"}}, True), ({"uni_true": {"a": 1}}, False),
                       ({"uni_w": {"a": "s"}}, True), ({"uni_w": {"a": 1}}, False),
                       ({"uni_all": {"a": "s"}}, True), ({"uni_enum": {"a": 1}}, False),
                       ({"anyv": {"x": [1, None], "y": "s"}}, True), ({"anyv": {"q": 1}}, False),
                       ({"anyv": {"y": 1}}, False), ({"two": {"ab": "s"}}, True), ({"two": {"a": "sss"}}, False)],
                      probe="PATTERN_OBJECTS", preserve=True,
                      writes=[("", {}), ("open", {"open": {"x1": 3, "zy": 4, "z": "any"}}),
                              ("open-wrong-map", REJECT), ("open-extra-taken", REJECT), ("open-dup", REJECT),
                              ("open-y-big", REJECT), ("closed-other", REJECT),
                              ("typed", {"typed": {"x": "s", "z": True}}), ("typed-bad", REJECT),
                              ("sized-small", REJECT), ("sized-big", REJECT), ("uni", {"uni": {"a": "s"}}),
                              ("maybe-null", {"maybe": None}), ("named", {"named": {"x": 1}}),
                              ("nested", {"nested": {"n1": {"v": 1}}})],
                      fields=[({"open": {"xy": 3, "zy": 4, "q": True}}, [{"xy": 3}, {"zy": 4}, {"q": True}])])

    root = po({"^x": digit}, additionalProperties=string)
    root_samples = [({}, True), ({"x": 1, "z": "s"}, True), ({"x": 10}, False), ({"z": 1}, False), (None, False),
                    ([], False)]
    root_writes = [("", {}), ("x", {"x": 1}), ("wrong", REJECT)]
    yield schema_case("pattern-object-root", root, root_samples, probe="PATTERN_OBJECT_ROOT", preserve=True,
                      writes=root_writes)
    document = {"$schema": DRAFT7, **root}
    yield Case("draft7-pattern-object-root", document, document, root_samples, probe="PATTERN_OBJECT_ROOT",
               preserve=True, writes=root_writes)

    # The pattern map reads x as std::int64_t, and the object keeps it in a double, so a large x matches the object.
    schema = {"oneOf": [po({"^x$": integer, "^y$": string}, additionalProperties=False),
                        obj({"x": {"type": "number"}}, "x")]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("pattern-object-oneof-int64", schema,
                      [({"x": 1}, False), ({"x": 1.5}, True), ({}, True), ({"y": 1}, False),
                       ({"x": 2**63}, False, read)],
                      probe="PATTERN_OBJECT_INT64",
                      writes=[("empty", {}), ("whole", REJECT), ("half", {"x": 1.5}), ("big", {"x": 1e19}, write)])

    # Every key matches .*, so no key reaches the open fallback, and no integer can hide in a yyjson::value.
    schema = {"oneOf": [po({".*": string, "^b": {"type": "boolean"}}), obj({"n": integer}, "n")]}
    yield schema_case("pattern-object-oneof-universal", schema,
                      [({"n": 5}, True), ({"a": "s"}, True), ({"b": "s"}, False), ({"n": "s"}, True), ({}, True),
                       ({"n": 5, "a": "s"}, False)],
                      probe="PATTERN_OBJECT_UNIVERSAL", writes=[("a", {"a": "s"}), ("n", {"n": 5})])

    # The write schema of a later pattern of another type takes the written and the read form of V.
    schema = {"$defs": {"V": obj({"x": {"type": "number", "enum": [1, 1.5]}})},
              **po({"^a": string, "^b": {"$ref": "#/$defs/V"},
                    "^c": {"anyOf": [{"$ref": "#/$defs/V"}, {"type": "boolean"}]}}, additionalProperties=False)}
    yield schema_case("pattern-object-write-split", schema,
                      [({"a1": "s", "b1": {"x": 1}, "c1": True}, True), ({"b1": {"x": 2}}, False),
                       ({"c1": {"x": 1.5}}, True), ({"q": 1}, False), ({"b1": True}, False)],
                      probe="PATTERN_OBJECT_SPLIT", writes=[("", {}), ("b", {"b1": {"x": 1.5}})],
                      pattern_wrappers=frozenset({("schema-write", "/patternProperties/^b"),
                                                  ("schema-write", "/patternProperties/^c")}))

    # The key xy goes to the first map, and the second pattern needs n, so an explicit n must stay.
    schema = po({"^x": obj({"n": {"type": "integer", "default": 0}}), "y$": obj({"n": integer}, "n")},
                additionalProperties=False)
    yield schema_case("pattern-object-presence", schema,
                      [({"xy": {"n": 0}}, True), ({"xy": {}}, False), ({"x": {}}, True), ({"y": {}}, False),
                       ({"x": {"n": 0}}, True)],
                      probe="PATTERN_OBJECT_PRESENCE", preserve=True,
                      presence_defaults=("/patternProperties/^x/properties/n/default",),
                      writes=[('{"xy":{"n":0}}', {"xy": {"n": 0}}), ('{"x":{}}', {"x": {}})])

    # Sorted keys would put ^a first. Both patterns match az, which the first pattern of the document keeps.
    document = {"$schema": DIALECT, **po({"z$": string, "^a": {"type": "string", "maxLength": 3}},
                                         additionalProperties=False)}
    yield Case("pattern-object-order", document, document,
               [({"az": "s"}, True), ({"az": "long"}, False), ({"bz": "long"}, True), ({"a": "long"}, False)],
               probe="PATTERN_OBJECT_ORDER", source_bytes=json.dumps(document, separators=(",", ":")).encode(),
               fields=[({"az": "s"}, [{"az": "s"}, {}])],
               writes=[("az", {"az": "s"}), ("az-long", REJECT), ("bz-long", {"bz": "long"})])

    schema = {"$schema": DRAFT7, "definitions": {
        "P": po({"^x": digit}), "NP": {**po({"^x": digit}, additionalProperties=string), "type": ["object", "null"]}},
        **obj({"p": {"$ref": "#/definitions/P"}, "np": {"$ref": "#/definitions/NP"},
               "inline": po({"^y": string}, additionalProperties=integer)})}
    yield Case("draft7-pattern-objects", schema, schema,
               [({}, True), ({"p": {"x": 1, "z": [1]}}, True), ({"p": {"x": 10}}, False), ({"np": None}, True),
                ({"np": {"x": 1, "q": "s"}}, True), ({"np": {"q": 1}}, False),
                ({"inline": {"y": "s", "z": 1}}, True), ({"inline": {"z": "s"}}, False)],
               probe="DRAFT7_PATTERN_OBJECTS", preserve=True,
               writes=[("", {}), ("np-null", {"np": None}), ("p-bad", REJECT)])

    # One file under two retrieval URIs gives two types, and an explicit n must stay in each of them.
    pm = {"$schema": DRAFT7, "definitions": {"PM": po({"^x": {"$ref": "leaf.json#/definitions/D"},
                                                       "y$": {"$ref": "leaf.json#/definitions/R"}},
                                                      additionalProperties=False)}}
    leaf = lambda d: {"$schema": DRAFT7, "definitions": {"D": obj({"n": d}), "R": obj({"n": integer}, "n")}}
    a, b = "https://example.test/a/", "https://example.test/b/"
    resources = {a + "shapes.json": ("shapes.json", pm), b + "shapes.json": ("shapes.json", pm),
                 a + "leaf.json": ("leaf-a.json", leaf({"type": "integer", "default": 0})),
                 b + "leaf.json": ("leaf-b.json", leaf({"type": "integer", "default": 0, "maximum": 9}))}
    schema = {"$schema": DRAFT7, **obj({"pa": {"$ref": a + "shapes.json#/definitions/PM"},
                                        "pb": {"$ref": b + "shapes.json#/definitions/PM"}})}
    both = {"pa": {"xy": {"n": 0}}, "pb": {"xy": {"n": 0}}}
    yield Case("draft7-pattern-presence-bases", schema, schema,
               [(both, True), ({"pa": both["pa"]}, True), ({"pb": both["pb"]}, True), ({"pa": {"xy": {}}}, False),
                ({"pb": {"x": {"n": 10}}}, False), ({"pa": {"x": {"n": 10}}}, True)],
               probe="PATTERN_OBJECT_PRESENCE", preserve=True, resources=resources,
               presence_defaults=("leaf-a.json#/definitions/D/properties/n/default",
                                  "leaf-b.json#/definitions/D/properties/n/default"),
               writes=[('{"pa":{"xy":{"n":0}},"pb":{"xy":{"n":0}}}', both), ('{"pb":{"xy":{"n":0}}}', {"pb": both["pb"]})])

    p = po({"^x": digit})
    q = po({"^y": string, "^z": integer}, additionalProperties=False)
    source = obj({"p": {"$ref": "#/components/schemas/P"}, "q": q}, "p")
    yield Case("openapi31-pattern-objects", openapi("3.1.1", {"P": p, "Root": source}), obj({"p": p, "q": q}, "p"),
               [({"p": {}}, True), ({}, False), ({"p": {"x": 1, "w": 1}}, True), ({"p": {"x": 10}}, False),
                ({"p": {}, "q": {"y": "s", "z": 1}}, True), ({"p": {}, "q": {"w": "s"}}, False)],
               probe="OPENAPI_PATTERN_OBJECTS", preserve=True, writes=[("", {"p": {}}), ("p-bad", REJECT)])

    # Without the patterns, the object takes any value for any key. A universal map has no pattern to drop.
    at_x, at_ap = "/properties/o/patternProperties/^x", "/properties/o/additionalProperties"
    schema = obj({"o": po({"^x": digit, "^y": string}, additionalProperties={"type": "boolean"}),
                  "u": po({".*": digit})})
    yield schema_case("pattern-object-dropped", schema,
                      [({}, True), ({"o": {"x": 1, "y": "s", "z": True}}, True),
                       ({"o": {"x": "s"}}, False, (at_x, "accepts-invalid", "read")),
                       ({"o": {"z": 1}}, False, (at_ap, "accepts-invalid", "read")), ({"u": {"a": 1}}, True),
                       ({"u": {"a": "s"}}, False), ({"u": {"a": 10}}, False)],
                      probe="PATTERN_OBJECT_DROPPED", no_pattern=True,
                      writes=[("", {}), ("o", {"o": {"x": "s"}}, (at_x, "output-unchecked", "write")),
                              ("u-ten", REJECT)])

    # ECMA-262 does not let $ match before a final newline, and a dot never matches a newline.
    schema = obj({"e": po({"^.*$": string}), "d": po({".": digit}, additionalProperties=string),
                  "u": po({".*": string})})
    yield schema_case("pattern-object-ecma", schema,
                      [({"e": {"a": "s", "": "t"}}, True), ({"e": {"a": 1}}, False), ({"d": {"a": 1}}, True),
                       ({"d": {"": 1}}, False), ({"u": {"": "s"}}, True)],
                      probe="PATTERN_OBJECT_ECMA", writes=[("", {}), ("d", {"d": {"a": 1}})],
                      ecma_samples=[(Raw('{"e":{"a\\n":1}}'), True), (Raw('{"d":{"\\n":1}}'), False),
                                    (Raw('{"d":{"\\n":"s"}}'), True), (Raw('{"u":{"a\\n":1}}'), False),
                                    (Raw('{"u":{"a\\n":"s"}}'), True)],
                      ecma_writes=[("e-nl", {"e": {"a\n": 1}}), ("e-nl-taken", REJECT), ("u-nl", {"u": {"a\n": "s"}})])


def pattern_combo_cases():
    # A pattern can also match a named key. That field then keeps its presence, since the pattern checks its value.
    integer, string = {"type": "integer"}, {"type": "string"}
    combo = {"type": "object", "properties": {
        "name": string, "x-a": {"type": "integer", "default": 7},
        "x-o": obj({"n": {"type": "integer", "default": 0}}), "plain": {"type": "integer", "default": 3}},
        "required": ["name"], "additionalProperties": False, "patternProperties": {
            "^x-a$": {"type": "integer", "maximum": 5},
            "^x-o$": {"type": "object", "properties": {"n": integer}, "required": ["n"]}, "^y": string}}
    named = {"name": "n"}
    yield schema_case("pattern-combo", combo,
                      [(named, True), ({**named, "plain": 4}, True), ({**named, "x-a": 3}, True),
                       ({**named, "x-a": 6}, False), ({**named, "x-a": None}, False),
                       ({**named, "x-o": {"n": 0}}, True), ({**named, "x-o": {}}, False),
                       ({**named, "x-o": {"n": 0, "q": 1}}, False), ({**named, "ya": "s"}, True),
                       ({**named, "ya": 1}, False), ({**named, "z": 1}, False), ({}, False), ({"plain": 4}, False)],
                      probe="PATTERN_COMBO", preserve=True,
                      presence_defaults=("/properties/x-a/default", "/properties/x-o/properties/n/default"),
                      writes=[("named", named), ("x-a-3", {**named, "x-a": 3}), ("x-a-9", REJECT),
                              ("map-x-a", REJECT), ("ya-wrong-map", REJECT), ("ya", {**named, "ya": "s"}),
                              ("x-o", {**named, "x-o": {"n": 0}})],
                      # The plain write checks no pattern, and a pattern map must not hold a named key.
                      fields=[("x-a-9", [{**named, "x-a": 9}, "bad_cast"]),
                              ("map-x-a", ["invalid_argument", "invalid_argument"]),
                              ("ya-wrong-map", [{**named, "ya": 1}, "bad_cast"]),
                              ({**named, "x-o": {"n": 0}}, [{**named, "x-o": {"n": 0}}] * 2)])

    # A default stays only where no pattern can match the key in any engine. Keys é and A differ between engines.
    inner = obj({"n": {"type": "integer", "default": 0}})
    need = {"type": "object", "properties": {"n": integer}, "required": ["n"]}
    beside = lambda patterns, **keys: {"type": "object", "patternProperties": patterns, **keys}
    nullable = {"type": ["integer", "null"]}
    combos = obj({
        "u8": beside({"^..$": need}, properties={"é": inner, "k": inner}),
        "esc": beside({"^\\u0141$": need}, properties={"A": inner}),
        "dig": beside({"^\\d+$": need}, properties={"abc": inner, "12": inner}),
        "tab": beside({"^\tB$": need}, properties={"B": inner}),
        "uni": beside({".*": string}, properties={"v": {"type": "string", "default": "d"}}),
        "look": beside({"^(?!v$).+$": string}, properties={"v": {"type": "integer", "default": 1}}),
        "names": beside({"^q": integer}, properties={"pattern1": string, "extra": string}),
        "dep": beside({"^x": integer}, properties={"a": integer}, dependentRequired={"a": ["x1"]}),
        "shut": beside({"^x": integer, "^y": string}, properties={"a": integer}, additionalProperties=False,
                       dependentRequired={"x1": ["y1"]}),
        "free": beside({"^x": integer, "^y": integer}, additionalProperties=False, dependentRequired={"x1": ["y1"]}),
        "maybe": {**beside({"^x": integer}, properties={"n": integer}), "type": ["object", "null"]},
        "two": beside({"^x": integer, "z$": {"type": "integer", "maximum": 5}}, properties={"xz": integer}),
        "nul": beside({"^xn$": integer}, properties={"xn": nullable}),
        "nul2": beside({"^xm$": nullable}, properties={"xm": nullable})})
    samples = [
        ({"u8": {"k": {}}}, True), ({"u8": {"k": {"n": "s"}}}, False), ({"u8": {"k": {"n": 1}}}, True),
        ({"u8": {"ab": {"n": 1}}}, True), ({"u8": {"ab": {}}}, False), ({"u8": {"abc": 1}}, True),
        ({"esc": {"A": {"n": 1}}}, True), ({"esc": {"B": {}}}, True),
        ({"dig": {"abc": {}}}, True), ({"dig": {"12": {}}}, False), ({"dig": {"12": {"n": 1}}}, True),
        ({"dig": {"7": {}}}, False), ({"tab": {"B": {}}}, True), ({"tab": {"B": {"n": "s"}}}, False),
        ({"uni": {"v": "x"}}, True), ({"uni": {"v": 1}}, False), ({"uni": {"w": "s"}}, True),
        ({"uni": {"w": 1}}, False),
        ({"look": {"v": 2}}, True), ({"look": {"v": "s"}}, False), ({"look": {"w": "s"}}, True),
        ({"look": {"w": 1}}, False),
        ({"names": {"pattern1": "a", "extra": "b", "q1": 1}}, True), ({"names": {"q1": "s"}}, False),
        ({"names": {"other": True}}, True),
        ({"dep": {"a": 1, "x1": 2}}, True), ({"dep": {"a": 1}}, False), ({"dep": {"x1": "s"}}, False),
        ({"dep": {"x2": 3}}, True),
        ({"shut": {"x1": 1, "y1": "s"}}, True), ({"shut": {"x1": 1}}, False), ({"shut": {"a": 1}}, True),
        ({"shut": {"z": 1}}, False), ({"shut": {"y1": 2}}, False),
        ({"free": {"x1": 1, "y1": 2}}, True), ({"free": {"x1": 1}}, False), ({"free": {"z": 1}}, False),
        ({"free": {"y1": "s"}}, False),
        ({"maybe": None}, True), ({"maybe": {"n": 1, "x1": 2}}, True), ({"maybe": {"x1": "s"}}, False),
        ({"two": {"xz": 3}}, True), ({"two": {"xz": 9}}, False), ({"two": {"az": 9}}, False),
        ({"two": {"xz": "s"}}, False),
        ({"nul": {"xn": 1}}, True), ({"nul": {"xn": None}}, False),
        ({"nul2": {"xm": None}}, True), ({"nul2": {"xm": "s"}}, False)]
    zero = lambda key, n: {"u8" if key in ("é", "k") else "esc": {key: {"n": 0} if n else {}}}
    yield schema_case("pattern-combos", combos, samples, probe="PATTERN_COMBOS", preserve=True,
                      presence_defaults=("/properties/u8/properties/é/properties/n/default",
                                         "/properties/esc/properties/A/properties/n/default",
                                         "/properties/dig/properties/12/properties/n/default",
                                         "/properties/tab/properties/B/properties/n/default",
                                         "/properties/uni/properties/v/default",
                                         "/properties/look/properties/v/default"),
                      writes=[("", {}), ("two-3", {"two": {"xz": 3}}), ("two-9", REJECT), ("nul-null", REJECT),
                              ("nul2-null", {"nul2": {"xm": None}}), ("dep-missing", REJECT),
                              ("dep", {"dep": {"a": 1, "x1": 2}}), ("shut-x", REJECT),
                              ("shut", {"shut": {"x1": 1, "y1": "s"}}), ("uni-v", {"uni": {"v": "d"}}),
                              ("look-v", {"look": {"v": 1}})],
                      # libstdc++ matches ^..$ on the two bytes of é and ^\u0141$ on A, and Python matches neither.
                      fields=[(zero("é", True), [zero("é", True)] * 2), (zero("A", True), [zero("A", True)] * 2),
                              (zero("k", True), [zero("k", False)] * 2)])

    # The pattern ^x$ narrows the named x of the first alternative, so a large integer x matches only the second.
    number = {"type": "number"}
    reach = {"oneOf": [{**obj({"x": number}, "x"), "patternProperties": {"^x$": integer}}, obj({"x": number}, "x")]}
    read, write = (("/oneOf", category, op) for category, op in (("accepts-invalid", "read"),
                                                                 ("output-unchecked", "write")))
    yield schema_case("pattern-combo-reach", reach,
                      [({"x": 1}, False), ({"x": 1.5}, True), ({"x": 2**63}, False, read), ({"x": "s"}, False)],
                      probe="PATTERN_COMBO_REACH",
                      writes=[("whole", REJECT), ("half", {"x": 1.5}), ("big", {"x": 1e19}, write)])

    # The pattern checks the token of x, and the named double rounds it, so the read value fails the validated write.
    exact = 9007199254740993
    rounded = {"type": "object", "properties": {"x": number},
               "patternProperties": {"^x$": {"type": "integer", "const": exact}}}
    yield schema_case("pattern-combo-round", rounded,
                      [({}, True), ({"x": exact - 1}, False), ({"x": 1.5}, False), ({"x": "s"}, False)],
                      probe="PATTERN_COMBO_ROUND", writes=[("", {}), ("x", REJECT)],
                      fields=[({"x": exact}, [{"x": float(exact - 1)}, "bad_cast"])])

    # The named x writes V, and the only pattern checks that output, so its write schema takes both forms of V.
    split = {"type": "number", "enum": [1, 1.5]}
    schema = {"$defs": {"V": obj({"x": split})}, **obj({"x": {"$ref": "#/$defs/V"}, "y": {"$ref": "#/$defs/V"}}),
              "patternProperties": {"^x$": {"$ref": "#/$defs/V"}}}
    yield schema_case("pattern-combo-split", schema,
                      [({"x": {"x": 1}}, True), ({"x": {"x": 2}}, False), ({"y": {"x": 1.5}}, True), ({"z": 1}, False),
                       ({"x": True}, False)],
                      probe="PATTERN_COMBO_SPLIT",
                      writes=[("", {}), ("x", {"x": {"x": 1.5}}), ("y", {"y": {"x": 1.0}})],
                      pattern_wrappers=frozenset({("schema-write", "/patternProperties/^x$")}))

    # list reads Inner before x does, and the pattern on x needs n, so the one struct Inner keeps n present.
    schema = {"$defs": {"Inner": obj({"n": {"type": "integer", "default": 0}})},
              **obj({"list": {"type": "array", "items": {"$ref": "#/$defs/Inner"}}, "x": {"$ref": "#/$defs/Inner"}}),
              "patternProperties": {"^x$": need}}
    both = {"list": [{"n": 0}], "x": {"n": 0}}
    yield schema_case("pattern-combo-shared", schema,
                      [({}, True), ({"list": [{}]}, True), ({"x": {}}, False), ({"x": {"n": 0}}, True),
                       ({"x": {"n": 0, "q": 1}}, False), ({"list": [{"n": "s"}]}, False), ({"y": 1}, False)],
                      probe="PATTERN_COMBO_SHARED", preserve=True,
                      presence_defaults=("/$defs/Inner/properties/n/default",),
                      writes=[("", {}), ("x", {"x": {"n": 0}}), ("x-empty", REJECT), ("list", {"list": [{}]})],
                      fields=[(both, [both] * 2)])

    # D keeps its default at a and loses it at x, which the pattern ^x$ can also check.
    schema = {"$schema": DRAFT7, "definitions": {
        "D": {"type": "integer", "default": 0}, "Inner": obj({"n": {"type": "integer", "default": 0}})},
        **obj({"a": {"$ref": "#/definitions/D"}, "x": {"$ref": "#/definitions/D"},
               "o": {"$ref": "#/definitions/Inner"}}),
        "patternProperties": {"^o$": need, "^x$": {"type": "integer", "maximum": 5}}}
    both = {"x": 0, "o": {"n": 0}}
    yield Case("draft7-pattern-combo", schema, schema,
               [({}, True), ({"a": 6}, True), ({"x": 0}, True), ({"x": 6}, False), ({"o": {}}, False),
                ({"o": {"n": 0}}, True), ({"z": 1}, False)],
               probe="PATTERN_COMBO_DRAFT7", preserve=True,
               presence_defaults=(("/properties/x", "/definitions/D/default"),
                                  "/definitions/Inner/properties/n/default"),
               writes=[("", {}), ("x-0", {"x": 0}), ("x-6", REJECT), ("o", {"o": {"n": 0}})],
               fields=[(both, [both] * 2)])

    # OpenAPI 3.1 keeps a required readOnly key, beside patterns as without them.
    directional = {**obj({"id": {"type": "boolean", "readOnly": True}}, "id"), "patternProperties": {"^x-": string}}
    yield Case("openapi31-pattern-combo", openapi("3.1.1", {"Root": directional}), directional,
               [({}, False), ({"id": False}, True), ({"id": False, "x-a": "s"}, True), ({"id": False, "x-a": 1}, False),
                ({"id": False, "z": 1}, False)], probe="ROLE", writes=[("", {"id": False})])

    # Without the patterns and the closed fallback, x-a keeps its default and extra holds the other keys.
    dropped = {"type": "object", "properties": {"name": string, "x-a": {"type": "integer", "default": 7}},
               "required": ["name"], "additionalProperties": False,
               "patternProperties": {"^x-a$": {"type": "integer", "maximum": 5}, "^y": string}}
    at_x, at_y, at_ap = "/patternProperties/^x-a$", "/patternProperties/^y", "/additionalProperties"
    yield schema_case("pattern-combo-dropped", dropped,
                      [(named, True), ({**named, "x-a": 3}, True), ({**named, "x-a": "s"}, False), ({}, False),
                       ({**named, "x-a": 6}, False, (at_x, "accepts-invalid", "read")), ({**named, "ya": "s"}, True),
                       ({**named, "ya": 1}, False, (at_y, "accepts-invalid", "read")),
                       ({**named, "z": 1}, False, (at_ap, "accepts-invalid", "read"))],
                      probe="PATTERN_COMBO_DROPPED", no_pattern=True,
                      writes=[("", named), ("x-a-9", {**named, "x-a": 9}, (at_x, "output-unchecked", "write")),
                              ("z", {**named, "z": 1}, (at_ap, "output-unchecked", "write"))])


def ref_sibling_cases():
    # A field keeps title, description, examples, and $comment beside its $ref. The definition keeps its own.
    lost = lambda *paths: tuple((path + "/examples", "metadata-loss", op) for path in paths
                                for op in ("schema-read", "schema-write"))
    box = {**obj({"n": {"type": "integer", "maximum": 9}}), "title": "Box", "description": "box own",
           "examples": [{"n": 1}], "$comment": "box comment"}
    node = obj({"v": {"type": "integer"}, "next": {"$ref": "#/$defs/Node", "description": "next site"}})
    ref = lambda name, **notes: {"$ref": "#/$defs/" + name, **notes}
    schema = obj({
        "o": ref("Box", title="O", description="o site", examples=[{"n": 2}, {"$ref": "#/$defs/Box"}],
                 **{"$comment": "o comment"}),
        "r": ref("Box", description="r site"),
        "m": ref("Bag", title="M"),
        "node": ref("Node", description="node site"),
        "lossy": ref("Box", description="lossy site", examples=[2**70]),
        "empty": ref("Box", examples=[]),
        "plain": ref("Box"),
        "description": ref("Box", description="named")}, "r")
    schema["$defs"] = {"Box": box, "Bag": dictionary({"type": "integer"}, description="bag own"), "Node": node}
    full = {"o": {"n": 2}, "r": {}, "m": {"a": 1}, "node": {"v": 1, "next": {"next": {}}}, "lossy": {}, "empty": {},
            "plain": {"n": 9}, "description": {"n": 0}}
    yield schema_case("ref-siblings-json-schema", schema,
                      [({"r": {}}, True), (full, True), ({}, False), ({"r": {"n": 10}}, False),
                       ({"r": {}, "o": {"n": 10}}, False), ({"r": {}, "m": {"a": "x"}}, False),
                       ({"r": {}, "node": {"next": {"v": "x"}}}, False), ({"r": {}, "description": {"n": 10}}, False)],
                      probe="REF_SIBLINGS", preserve=True, neutral=True,
                      writes=[('{"r":{}}', {"r": {}}), (json.dumps(full), full), ("r-high", REJECT),
                              ("o-high", REJECT)],
                      warnings=lost("/properties/lossy"))

    kind = lambda name: {"type": "string", "enum": [name]}
    code = {"type": "string", "maxLength": 3, "description": "code own"}
    other = obj({"kind": kind("b")}, "kind")
    component = lambda name, **notes: {"$ref": "#/components/schemas/" + name, **notes}
    components = {
        "Code": code, "Box": box, "Other": other, "Al": component("Code"),
        "U": {"oneOf": [component("Box"), component("Other")]},
        "M": {"anyOf": [component("Box"), {"type": "null"}]},
        "Root": obj({"code": component("Code", description="code site", examples=["ab"]),
                     "u": component("U", title="U", description="u site", **{"$comment": "u comment"}),
                     "m": component("M", description="m site"),
                     "ro": component("Box", readOnly=True, description="ro site"),
                     "al": component("Al", title="Al"),
                     "box": component("Box")})}
    oracle = {"$schema": DIALECT, **obj({
        "code": code, "u": {"oneOf": [box, other]}, "m": {"anyOf": [box, {"type": "null"}]},
        "ro": {**box, "readOnly": True}, "al": code, "box": box})}
    yield Case("ref-siblings-openapi31", openapi("3.1.1", components), oracle,
               [({}, True), ({"code": "ab", "u": {"n": 1}, "m": None, "ro": {}, "al": "abc", "box": {}}, True),
                ({"code": "abcd"}, False), ({"u": {"kind": "b"}}, True), ({"u": {"kind": "c"}}, False),
                ({"m": {"n": 10}}, False), ({"al": "abcd"}, False)],
               probe="REF_SIBLINGS", preserve=True, neutral=True,
               writes=[("", {}), ('{"code":"ab"}', {"code": "ab"}), ("code-long", REJECT), ("al-long", REJECT),
                       ("m-high", REJECT)])


def root_id_cases():
    # The generated schemas omit the root $id, and the oracle reports its loss for both directions.
    small = {"type": "integer", "maximum": 5}
    schema = {"$id": "https://example.test/schemas/root.json#", "$defs": {"Box": obj({"n": small})},
              **obj({"n": small, "box": {"$ref": "#/$defs/Box"}, "self": {"$ref": "#"}})}
    full = {"n": 5, "box": {"n": 0}, "self": {"self": {"n": 1}}}
    yield schema_case("root-id", schema,
                      [({}, True), (full, True), ({"n": 6}, False), ({"box": {"n": 6}}, False),
                       ({"self": {"n": 6}}, False), ({"self": {"box": {"n": "x"}}}, False), ({"x": 1}, False)],
                      probe="ROOT_ID", preserve=True,
                      writes=[("", {}), (json.dumps(full), full), ("n-high", REJECT), ("self-high", REJECT)])
    # A root $ref keeps the $id beside it in 2020-12.
    schema = {"$id": "urn:example:root", "$ref": "#/$defs/T", "$defs": {"T": obj({"n": small}, "n")}}
    yield schema_case("root-id-ref", schema,
                      [({"n": 1}, True), ({}, False), ({"n": 6}, False), ({"n": 1, "x": 1}, False)],
                      probe="ROOT_ID", writes=[('{"n":1}', {"n": 1}), ("n-high", REJECT)])


def const_union_cases():
    c = lambda value, **more: {"const": value, **more}
    enum = lambda *values, **more: {"type": "string", "enum": list(values), **more}
    group = lambda key, *values, **more: {"type": "string", key: [c(v) for v in values], **more}
    null = {"type": "null"}
    level = {"description": "Log level", "default": "info",
             "oneOf": [c("debug", description="Debug logs."), c("info", title="Info"),
                       {"type": "string", **c("warn", **{"$comment": "c", "examples": ["warn"]})}]}
    properties = {
        "level": level, "mode": {"anyOf": [c("a"), c("b"), c("a", description="again")]},
        "typed": {"type": "string", "maxLength": 3, "oneOf": [c("abc"), c("x")]},
        "tags": {"type": "array", "items": {"oneOf": [c("p"), c("q")]}},
        "labels": dictionary({"anyOf": [c("v")]}),
        "maybe": {"anyOf": [{"anyOf": [c("on"), c("off")]}, null]},
        "pick": {"oneOf": [{"type": "integer"}, {"oneOf": [c("x"), c("y")]}]}}
    oracle = {
        "level": group("oneOf", "debug", "info", "warn", description="Log level", default="info"),
        "mode": group("anyOf", "a", "b", "a"),
        "typed": enum("abc", "x", maxLength=3), "tags": {"type": "array", "items": group("oneOf", "p", "q")},
        "labels": dictionary(enum("v")), "maybe": {"anyOf": [enum("on", "off"), null]},
        "pick": {"oneOf": [{"type": "integer"}, group("oneOf", "x", "y")]}}
    m = {"mode": "a"}
    document = {"$schema": DIALECT, **obj(properties, "mode")}
    yield Case("const-union", document, {"$schema": DIALECT, **obj(oracle, "mode")},
               [({}, False), (m, True), ({"mode": "b"}, True), ({"mode": "c"}, False), ({"mode": None}, False),
                ({**m, "level": "debug"}, True), ({**m, "level": "trace"}, False), ({**m, "typed": "abc"}, True),
                ({**m, "typed": "x"}, True), ({**m, "typed": "y"}, False), ({**m, "tags": ["p", "q"]}, True),
                ({**m, "tags": ["r"]}, False), ({**m, "labels": {"k": "v"}}, True), ({**m, "labels": {"k": "w"}}, False),
                ({**m, "maybe": None}, True), ({**m, "maybe": "on"}, True), ({**m, "maybe": "x"}, False),
                ({**m, "pick": 3}, True), ({**m, "pick": "x"}, True), ({**m, "pick": "z"}, False),
                ({**m, "pick": 2.5}, False)],
               probe="CONST_UNION", preserve=True,
               warnings=lost_metadata("/properties/level/oneOf/0/description", "/properties/level/oneOf/1/title",
                                      "/properties/level/oneOf/2/$comment", "/properties/level/oneOf/2/examples",
                                      "/properties/mode/anyOf/2/description"),
               writes=[("", REJECT), ("mode", m), ("mode-c", REJECT), ("level-trace", REJECT),
                       ("level-debug", {**m, "level": "debug"}), ("typed-y", REJECT), ("tag-r", REJECT),
                       ("label-w", REJECT), ("maybe-x", REJECT), ("maybe-null", {**m, "maybe": None}),
                       ("pick-z", REJECT), ("pick-x", {**m, "pick": "x"})])

    # Draft-07 copies a scalar definition into each use, and the generator reports a lost annotation once.
    ref = {"$ref": "#/definitions/Level"}
    properties = {"a": ref, "b": ref, "list": {"type": "array", "items": ref}}
    definition = {"oneOf": [c("lo", description="Low."), c("hi")]}
    yield Case("draft7-const-union", {"$schema": DRAFT7, "definitions": {"Level": definition}, **obj(properties)},
               {"$schema": DRAFT7, "definitions": {"Level": group("oneOf", "lo", "hi")}, **obj(properties)},
               [({}, True), ({"a": "lo", "b": "hi"}, True), ({"a": "mid"}, False), ({"list": ["hi"]}, True),
                ({"list": ["x"]}, False)],
               probe="DRAFT7_CONST_UNION", preserve=True, warnings=lost_metadata("/definitions/Level/oneOf/0/description"),
               writes=[("", {}), ("a", {"a": "lo"}), ("a-bad", REJECT), ("list-bad", REJECT)])

    # An OpenAPI 3.1 component of constants becomes a named type that keeps its own description.
    component = {"description": "Level", "anyOf": [c("lo", title="Low"), c("hi")]}
    source = obj({"level": {"$ref": "#/components/schemas/Level"}}, "level")
    yield Case("openapi31-const-union", openapi("3.1.1", {"Level": component, "Root": source}),
               obj({"level": enum("lo", "hi", description="Level")}, "level"),
               [({}, False), ({"level": "lo"}, True), ({"level": "x"}, False)],
               probe="OPENAPI_CONST_UNION", preserve=True,
               warnings=lost_metadata("/components/schemas/Level/anyOf/0/title"),
               writes=[("", REJECT), ("level", {"level": "hi"}), ("level-bad", REJECT)])


def unknown_keyword_cases():
    # The generator ignores a keyword that no dialect defines. Each oracle is the document without it.
    unknown = lambda *paths: tuple((path, "unknown-keyword", "schema") for path in paths)
    hidden = {"$ref": "#/$defs/Missing", "$id": "urn:example:hidden", "$anchor": "a"}
    small = {"type": "integer", "maximum": 9}
    code = {"type": "string", "maxLength": 3}
    key = "^[a-z]+$"
    properties = {
        "n": {**small, "abcIsInteger": True},
        "tags": {"type": "array", "items": {**code, "x-intellij-html-description": "<b>tag</b>"}},
        "counts": dictionary({"type": "integer", "minimum": 0, "x-tombi-key-order": "ascending"}),
        "pick": {"oneOf": [{"type": "integer", "x-a": 1}, {"type": "string", "x-b": hidden}]},
        "box": {"$ref": "#/$defs/Box", "markdownDescription": "box site"},
        "x-name": {"type": "string", "markdownDescription": "a property name stays"},
        "markdownDescription": {"type": "boolean"},
        "any": {"markdownDescription": "only an unknown keyword"},
        "keys": {"type": "object", "propertyNames": {"pattern": "^k", "x-q": 1}, "additionalProperties": code},
        "codes": {"type": "object", "patternProperties": {key: {**small, "x-p": 1}}, "additionalProperties": False},
        "level": {"oneOf": [{"const": "lo", "title": "Low", "x-c": 1}, {"const": "hi"}]},
        "odd": {"type": "string", "a/b~c": [1, {"$ref": 7}]},
        "inner": {**obj({"k": code}), "allowComments": True}}
    oracle = {
        "n": small, "tags": {"type": "array", "items": code}, "counts": dictionary({"type": "integer", "minimum": 0}),
        "pick": {"oneOf": [{"type": "integer"}, {"type": "string"}]}, "box": {"$ref": "#/$defs/Box"},
        "x-name": {"type": "string"}, "markdownDescription": {"type": "boolean"}, "any": {},
        "keys": {"type": "object", "propertyNames": {"pattern": "^k"}, "additionalProperties": code},
        "codes": {"type": "object", "patternProperties": {key: small}, "additionalProperties": False},
        "level": {"type": "string", "oneOf": [{"const": "lo"}, {"const": "hi"}]},
        "odd": {"type": "string"}, "inner": obj({"k": code})}
    box = obj({"v": {"type": "integer"}})
    document = {"$schema": DIALECT, "markdownDescription": "root", "x-defs": {"A": hidden}, **obj(properties),
                "$defs": {"Box": {**box, "x-taplo": {"links": hidden}, "defaultSnippets": [{"body": {}}]},
                          "Unused": {"type": "string", "x-u": 1}}}
    full = {"n": 9, "tags": ["abc"], "counts": {"a": 0}, "pick": "s", "box": {"v": 1}, "x-name": "s",
            "markdownDescription": True, "any": [1, {"a": None}], "keys": {"ka": "s"}, "codes": {"ab": 1},
            "level": "hi", "odd": "s", "inner": {"k": "s"}}
    yield Case("unknown-keyword", document,
               {"$schema": DIALECT, **obj(oracle), "$defs": {"Box": box, "Unused": {"type": "string"}}},
               [({}, True), (full, True), ({"n": 10}, False), ({"tags": ["abcd"]}, False), ({"counts": {"a": -1}}, False),
                ({"pick": 1.5}, False), ({"box": {"v": "x"}}, False), ({"x-name": 1}, False),
                ({"markdownDescription": "s"}, False), ({"keys": {"j": "s"}}, False), ({"codes": {"A": 1}}, False),
                ({"codes": {"ab": 10}}, False), ({"level": "mid"}, False), ({"odd": 1}, False),
                ({"inner": {"k": 1}}, False), ({"zz": 1}, False)],
               probe="UNKNOWN_KEYWORD", preserve=True,
               writes=[("{}", {}), (json.dumps(full), full), ("n-high", REJECT)],
               warnings=lost_metadata("/properties/level/oneOf/0/title") + unknown(
                   "/markdownDescription", "/x-defs", "/properties/n/abcIsInteger",
                   "/properties/tags/items/x-intellij-html-description",
                   "/properties/counts/additionalProperties/x-tombi-key-order", "/properties/pick/oneOf/0/x-a",
                   "/properties/pick/oneOf/1/x-b", "/properties/box/markdownDescription",
                   "/properties/x-name/markdownDescription", "/properties/any/markdownDescription",
                   "/properties/keys/propertyNames/x-q", "/properties/codes/patternProperties/" + key + "/x-p",
                   "/properties/level/oneOf/0/x-c", "/properties/odd/a~1b~0c", "/properties/inner/allowComments",
                   "/$defs/Box/x-taplo", "/$defs/Box/defaultSnippets", "/$defs/Unused/x-u"))

    # Draft-07 copies a definition into each use, and reports its unknown keyword once. It skips an unused one.
    ref = {"$ref": "#/definitions/Code"}
    properties = {"a": ref, "b": {**ref, "x-site": 1}, "list": {"type": "array", "items": ref},
                  "o": {**obj({"k": {"type": "integer", "x-k": 1}}), "x-o": 1}}
    oracle = {"a": ref, "b": ref, "list": {"type": "array", "items": ref}, "o": obj({"k": {"type": "integer"}})}
    full = {"a": "ab", "b": "cd", "list": ["x"], "o": {"k": 1}}
    yield Case("draft7-unknown-keyword",
               {"$schema": DRAFT7, "x-root": hidden, **obj(properties),
                "definitions": {"Code": {"type": "string", "maxLength": 2, "x-c": 1}, "Unused": {"x-u": 1}}},
               {"$schema": DRAFT7, **obj(oracle), "definitions": {"Code": {"type": "string", "maxLength": 2}}},
               [({}, True), (full, True), ({"a": "abc"}, False), ({"b": "abc"}, False), ({"list": ["abc"]}, False),
                ({"o": {"k": "s"}}, False)],
               probe="UNKNOWN_KEYWORD", preserve=True, writes=[("{}", {}), (json.dumps(full), full)],
               warnings=unknown("/x-root", "/definitions/Code/x-c", "/properties/b/x-site", "/properties/o/x-o",
                                "/properties/o/properties/k/x-k"))

    # OpenAPI 3.0 ignores only an x- name. OpenAPI 3.1 ignores each name that no dialect defines.
    component = {"$ref": "#/components/schemas/Code"}
    for version, name in (("3.0.3", "x-note"), ("3.1.1", "markdownDescription")):
        n = {"type": "integer", "nullable": True} if version == "3.0.3" else {"type": ["integer", "null"]}
        schemas = {"Code": {"type": "string", "maxLength": 2, name: "c"},
                   "Root": {**obj({"code": {**component, name: "site"}, "n": {**n, name: "n"}}),
                            "x-root": {"$ref": "#/components/schemas/Missing"}}}
        yield Case(f"openapi{version[0]}{version[2]}-unknown-keyword", openapi(version, schemas),
                   obj({"code": {"type": "string", "maxLength": 2}, "n": {"type": ["integer", "null"]}}),
                   [({}, True), ({"code": "ab", "n": None}, True), ({"code": "abc"}, False), ({"n": "s"}, False)],
                   probe="UNKNOWN_KEYWORD", preserve=True,
                   writes=[("{}", {}), ('{"code":"ab","n":null}', {"code": "ab", "n": None})],
                   warnings=unknown("/components/schemas/Code/" + name, "/components/schemas/Root/properties/code/" + name,
                                    "/components/schemas/Root/properties/n/" + name, "/components/schemas/Root/x-root"))


def string_key_cases():
    # Every key is a string, so propertyNames {"type": "string"} changes nothing. Each oracle is the document without it.
    code = {"type": "string", "maxLength": 3}
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    names = {"propertyNames": {"type": "string"}}
    properties = {"m": dictionary(code), "s": obj({"a": code}), "p": pattern_map(digit), "u": {}}
    document = {key: {**value, **names} for key, value in properties.items()}
    full = {"m": {"k": "abc"}, "s": {"a": "x"}, "p": {"ab": 1}, "u": [1, {"a": None}]}
    samples = [({}, True), (full, True), ({"m": {"k": "abcd"}}, False), ({"m": {"k": 1}}, False),
               ({"s": {"b": "x"}}, False), ({"p": {"A": 1}}, False), ({"p": {"a": 10}}, False), ({"u": "x"}, True),
               ({"m": []}, False), ({"s": None}, False)]
    writes = [("{}", {}), (json.dumps(full), full)]
    for name, dialect in (("string-property-names", DIALECT), ("draft7-string-property-names", DRAFT7)):
        yield Case(name, {"$schema": dialect, **obj(document)}, {"$schema": dialect, **obj(properties)}, samples,
                   probe="STRING_PROPERTY_NAMES", preserve=True, writes=writes)


def deprecated_cases():
    # A direct property keeps a true deprecated on its field and drops false. Each oracle keeps both as the source.
    code = {"type": "string", "maxLength": 3}
    shapes = {"s": code, "u": {}, "o": obj({"a": {"type": "integer"}}), "e": {"type": "string", "enum": ["a", "b"]},
              "k": {"anyOf": [{"type": "integer"}, {"type": "boolean"}]}}
    nullable = {"type": ["string", "null"], "maxLength": 3}
    full = {"s": "abc", "u": [1, {"a": None}], "o": {"a": 1}, "q": None, "e": "b", "k": True, "r": {"v": 9}, "f": 1}
    samples = [({}, True), (full, True), ({"q": "abc"}, True), ({"s": "abcd"}, False), ({"o": {"a": "x"}}, False),
               ({"q": 1}, False), ({"e": "c"}, False), ({"k": "x"}, False), ({"r": {"v": 10}}, False),
               ({"f": "x"}, False)]
    writes = [("{}", {}), (json.dumps(full), full)]
    target = obj({"v": {"type": "integer", "maximum": 9}})
    flagged = lambda schemas: {key: {**schema, "deprecated": True} for key, schema in schemas.items()}
    unused = {"f": {"type": "integer", "deprecated": False}}
    # Draft-07 ignores deprecated beside a $ref, so its field takes no annotation.
    q = {"anyOf": [code, {"type": "null"}]}
    for name, dialect, defs in (("deprecated", DIALECT, "$defs"), ("draft7-deprecated", DRAFT7, "definitions")):
        properties = {**flagged({**shapes, "q": q}), "r": {"$ref": f"#/{defs}/Box", "deprecated": True}, **unused}
        document = {"$schema": dialect, **obj(properties), defs: {"Box": target}}
        yield Case(name, document, document, samples, probe="DEPRECATED", preserve=True, writes=writes)
    # OpenAPI 3.0 ignores each sibling of a Reference Object. The oracle holds the component inline.
    component = {"$ref": "#/components/schemas/Box", "deprecated": True}
    for version, q in (("3.0.3", {**code, "nullable": True}), ("3.1.1", nullable)):
        properties = {**flagged({**shapes, "q": q}), "r": component, **unused}
        r = target if version == "3.0.3" else {**target, "deprecated": True}
        oracle = obj({**flagged({**shapes, "q": nullable}), "r": r, **unused})
        yield Case(f"openapi{version[0]}{version[2]}-deprecated",
                   openapi(version, {"Box": target, "Root": obj(properties)}), oracle, samples, probe="DEPRECATED",
                   preserve=True, writes=writes)


def union_default_cases():
    # The JSON kind of a default picks the alternative that holds it.
    null, boolean, string, integer = {"type": "null"}, {"type": "boolean"}, {"type": "string"}, {"type": "integer"}
    digit = {"type": "integer", "minimum": 0, "maximum": 9}
    nonempty = {"type": "string", "minLength": 1}
    integers = {"type": "array", "items": integer}
    maybe = {"type": ["array", "null"], "items": integer}
    schema = obj({
        "a": {"anyOf": [nonempty, digit], "default": 3},
        "s": {"anyOf": [nonempty, digit], "default": "x"},
        "c": {"oneOf": [boolean, integers], "default": []},
        "n": {"anyOf": [boolean, maybe], "default": []},
        "z": {"anyOf": [boolean, maybe], "default": None},
        "r": {"anyOf": [string, {"type": "number"}], "default": 2.5},
        "nest": {"anyOf": [boolean, {"anyOf": [string, integer]}], "default": 7},
        "own": {"anyOf": [{**string, "default": "q"}, {**integer, "default": 5}], "default": 5},
        # A default that breaks its alternative stays a sentinel of the read model.
        "t": {"anyOf": [{"type": "boolean", "enum": [False]}, string], "default": True},
        "e": {"anyOf": [boolean, {**integers, "minItems": 1}], "default": []},
        # The null alternative makes the enum reachable, so the default 0 is a sentinel and no error.
        "nu": {"anyOf": [boolean, {"anyOf": [null, {"type": "integer", "minimum": 1, "enum": [0]}]}], "default": 0},
        "big": {"anyOf": [string, integer], "default": 2**63},
        # The kind number picks the integer alternative, which rejects 2.5. A double cannot hold 2**53 + 1.
        "ri": {"anyOf": [string, integer], "default": 2.5},
        "rn": {"anyOf": [string, {"type": "number"}], "default": 2**53 + 1},
        "xs": {"type": "array", "items": {"anyOf": [nonempty, digit], "default": 10}}})
    values = {"a": "y", "n": None, "z": [1], "nest": "s"}
    written = {"a": 3, "z": None, "n": [], "t": False, "big": "b"}
    yield schema_case("union-default", schema,
                      [({}, True), (values, True), ({"a": ""}, False), ({"a": 10}, False), ({"t": True}, False),
                       ({"t": False}, True), ({"e": []}, False), ({"e": [1]}, True), ({"nu": 0}, False),
                       ({"nu": None}, True), ({"c": ["x"]}, False), ({"r": "x"}, True), ({"ri": 2}, True),
                       ({"ri": 2.5}, False), ({"xs": [1, "a"]}, True), ({"xs": [10]}, False)],
                      probe="ALT_DEFAULT", preserve=True,
                      writes=[("{}", {}), (json.dumps(written), written)],
                      fields=[({}, [3, "x", [], [], None, 2.5, 7, 5, True, [], 0, None]),
                              (values, ["y", "x", [], None, [1], 2.5, "s", 5, True, [], 0, None])])

    # A required field, an element, and a field that keeps its presence hold no default.
    either = {"anyOf": [string, integer], "default": 1}
    schema = obj({"a": {"anyOf": [nonempty, digit], "default": 3},
                  "x": {"type": "array", "items": {**either, "default": "d"}},
                  "box": {**obj({"u": either}), "minProperties": 1}}, "a")
    yield schema_case("union-default-presence", schema,
                      [({}, False), ({"a": 3}, True), ({"a": 3, "x": ["d", 1]}, True), ({"a": 3, "box": {}}, False),
                       ({"a": 3, "box": {"u": 1}}, True)],
                      probe="ALT_DEFAULT_PRESENCE", preserve=True,
                      presence_defaults=("/properties/box/properties/u/default",),
                      writes=[('{"a":3}', {"a": 3}), ('{"a":"y","box":{"u":1}}', {"a": "y", "box": {"u": 1}})])

    # Draft-07 follows each reference to the definition, which also holds a default of its own.
    definitions = {"Small": digit, "Either": {"anyOf": [string, integer], "default": "e", "title": "Either",
                                              "description": "E", "examples": ["x", 1], "$comment": "c"},
                   "Word": {"anyOf": [string, integer], "default": "e", "title": "Word", "description": "W",
                            "examples": ["w"], "$comment": "w"}}
    # Each path of a reference to a union takes its own definition, so that no path hides the losses of another.
    for name in ("Pair", "Item", "Alt"):
        definitions[name] = {"anyOf": [string, integer], "title": name, "description": name, "examples": ["y"],
                             "$comment": name}
    definitions["MaybeStr"] = {"anyOf": [string, null], "title": "MaybeStr", "description": "M", "examples": ["m"],
                               "$comment": "m"}
    either, pair = {"$ref": "#/definitions/Either"}, {"$ref": "#/definitions/Pair"}
    schema = {"$schema": DRAFT7, "definitions": definitions, **obj({
        "a": {"anyOf": [boolean, {"$ref": "#/definitions/Small"}], "default": 4},
        "b": {"anyOf": [null, either], "default": None, "title": "B", "$comment": "b"},
        "c": {"oneOf": [boolean, {"type": "array", "items": string}], "default": []},
        "d": {"type": "array", "items": {"anyOf": [string, integer], "default": 1}},
        "u": {"anyOf": [boolean, {"anyOf": [null, either]}], "default": 2},
        "e": {"$ref": "#/definitions/Word"},
        "s": {"anyOf": [{"type": "string", "enum": ["x"]}, {"$ref": "#/definitions/Small"}], "default": 12},
        "l": {"type": "array", "items": {"anyOf": [null, pair], "$comment": "l"}},
        "le": {"type": "array", "items": {"$ref": "#/definitions/Item"}},
        "alt": {"anyOf": [boolean, {"$ref": "#/definitions/Alt"}]},
        "ms": {"$ref": "#/definitions/MaybeStr"},
        "di": {"type": "array", "items": {"anyOf": [string, {"$ref": "#/definitions/Small"}], "default": 12}}})}
    values = {"a": True, "b": "v", "u": None, "e": 1, "s": "x"}
    yield Case("draft7-union-default", schema, schema,
               [({}, True), (values, True), ({"a": 10}, False), ({"b": 1.5}, False), ({"d": [None]}, False),
                ({"s": 12}, False), ({"u": []}, False), ({"l": [None, "x", 2]}, True), ({"l": [1.5]}, False),
                ({"di": ["x", 9]}, True), ({"di": [12]}, False), ({"le": ["x", 1]}, True), ({"le": [None]}, False),
                ({"alt": 1}, True), ({"alt": None}, False), ({"ms": None}, True), ({"ms": 1}, False)],
               probe="DRAFT7_ALT_DEFAULT", preserve=True,
               writes=[("{}", {}), (json.dumps(values), values)],
               fields=[({}, [4, None, [], 2, "e", 12]), (values, [True, "v", [], None, 1, "x"])])

    # --no-pattern drops the pattern, so the field keeps a default that breaks it.
    pattern = {"type": "string", "pattern": "^a"}
    yield schema_case("union-default-no-pattern", obj({"p": {"anyOf": [pattern, integer], "default": "b"}}),
                      [({}, True), ({"p": "a"}, True), ({"p": 1}, True),
                       ({"p": "b"}, False, ("/properties/p/anyOf/0/pattern", "accepts-invalid", "read"))],
                      probe="ALT_DEFAULT_NO_PATTERN", preserve=True, no_pattern=True,
                      writes=[('{"p":1}', {"p": 1}),
                              ('{"p":"b"}', {"p": "b"}, ("/properties/p/anyOf/0/pattern", "output-unchecked", "write"))],
                      fields=[({}, ["b"]), ({"p": 1}, [1])])

    # A named union, a named union with null, and a named scalar or map hold the default in their struct.
    def ref(name):
        return {"$ref": "#/components/schemas/" + name}
    components = {"Code": {"anyOf": [string, {"type": "integer", "minimum": 0}], "title": "Code", "default": 1},
                  "Opt": {"oneOf": [string, null], "default": "d"},
                  "Flag": boolean, "Tags": dictionary(string), "Level": {"type": "string", "enum": ["lo", "hi"]}}
    named = {**components, "Opt": {**components["Opt"], "discriminator": {"propertyName": "kind"}}}
    def root(alias):
        return obj({"k": {"anyOf": [boolean, alias("Code")], "default": 5},
                    "o": {"anyOf": [integer, alias("Opt")], "default": None},
                    "w": {"anyOf": [integer, alias("Opt")], "default": "w"},
                    "f": {"anyOf": [alias("Flag"), string], "default": False},
                    "g": {"anyOf": [alias("Tags"), boolean], "default": {}},
                    "q": {"anyOf": [boolean, {"anyOf": [null, alias("Code")]}], "default": "s"},
                    "l": {"anyOf": [alias("Level"), integer], "default": "mid"}})
    values = {"k": True, "o": 1, "w": None, "q": None, "l": "lo"}
    yield Case("openapi31-union-default", openapi("3.1.1", {**named, "Root": root(ref)}),
               root(lambda name: components[name]),
               [({}, True), (values, True), ({"k": -1}, False), ({"o": 1.5}, False), ({"g": {"a": 1}}, False),
                ({"l": "mid"}, False), ({"f": "x"}, True)],
               probe="OPENAPI31_ALT_DEFAULT", preserve=True,
               writes=[("{}", {}), (json.dumps(values), values)],
               warnings=tuple(("/components/schemas/Opt/discriminator", "metadata-loss", op)
                              for op in ("schema-read", "schema-write")),
               fields=[({}, [5, None, "w", False, {}, "s", "mid"]), (values, [True, 1, None, False, {}, None, "lo"])])

    # In OpenAPI 3.0, nullable adds null to the kinds of an alternative.
    source = obj({"v": {"anyOf": [{**string, "nullable": True, "maxLength": 2}, {"type": "integer", "minimum": 0}],
                        "default": None},
                  "w": {"anyOf": [{**string, "nullable": True}, {"type": "integer", "minimum": 0}], "default": 7},
                  "y": {"anyOf": [{**string, "nullable": True}, integer], "default": "abc"}})
    oracle = obj({"v": {"anyOf": [{"type": ["string", "null"], "maxLength": 2}, {"type": "integer", "minimum": 0}],
                        "default": None},
                  "w": {"anyOf": [{"type": ["string", "null"]}, {"type": "integer", "minimum": 0}], "default": 7},
                  "y": {"anyOf": [{"type": ["string", "null"]}, integer], "default": "abc"}})
    values = {"v": "ab", "w": None, "y": 1}
    yield Case("openapi30-union-default", openapi("3.0.3", {"Root": source}), oracle,
               [({}, True), (values, True), ({"v": "abc"}, False), ({"w": -1}, False)],
               probe="OPENAPI30_ALT_DEFAULT", preserve=True,
               writes=[("{}", {}), (json.dumps(values), values)],
               fields=[({}, [None, 7, "abc"]), (values, ["ab", None, 1])])
