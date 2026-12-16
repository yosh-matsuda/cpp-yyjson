import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

from cases import DIALECT, DRAFT7, obj, openapi, pattern_map
from run import ROOT, has_diagnostic


def wrap(levels, leaf):
    for _ in range(levels):
        leaf = {"type": "object", "properties": {"x": leaf}}
    return leaf


def dictionary(value=None, **keys):
    schema = {"type": "object", **keys}
    if value is not None:
        schema["additionalProperties"] = value
    return schema


@unittest.skipUnless(os.environ.get("CPPYYJSON_TEST_GENERATOR"), "set CPPYYJSON_TEST_GENERATOR to test the CLI")
class GeneratorCLI(unittest.TestCase):
    def setUp(self):
        self.exe = Path(os.environ["CPPYYJSON_TEST_GENERATOR"]).resolve(strict=True)

    def temporary_directory(self):
        return tempfile.TemporaryDirectory(dir=os.environ.get("CPPYYJSON_TEST_WORK_DIR"))

    def invoke(self, schema, *args):
        return subprocess.run([self.exe, "-", *args], input=json.dumps(schema), capture_output=True,
                              text=True, timeout=30)

    def test_prefixed_backend_names(self):
        for name in ("yyjson_simd_doc", "YYJSON_SIMD_VERSION_HEX", "CPPYYJSON_BACKEND_VERSION_HEX"):
            with self.subTest(name=name):
                result = self.invoke(obj({"id": {"type": "integer"}}), "--root-name", name)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn("invalid C++ root name", result.stderr)

    def test_promoted_warning_preserves_header(self):
        schema = obj({"limit": {"type": "integer", "minimum": 0, "default": -1}})
        with self.temporary_directory() as directory:
            header = Path(directory) / "model.hpp"
            header.write_bytes(b"existing header\n")
            result = self.invoke(schema, "-o", header, "--warnings-as-errors=metadata-loss")
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/limit/default",
                                           "metadata-loss", "schema-read", "error"))
            self.assertEqual(header.read_bytes(), b"existing header\n")
            self.assertEqual(result.stdout, "")

    def test_tagged_union(self):
        def branch(tag, required=True):
            return obj({"kind": tag, "same": {"type": "string", "enum": ["fixed"]}},
                       *(("same", "kind") if required else ("same",)))

        a = branch({"type": "string", "const": "a"})
        b = branch({"enum": ["b"]})
        for dialect in (DIALECT, DRAFT7):
            for keyword in ("anyOf", "oneOf"):
                union = {keyword: [a, b]}
                for field in (union, {"oneOf": [union, {"type": "null"}]}):
                    result = self.invoke({"$schema": dialect, **obj({"item": field})})
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn(keyword[:3] + "_of_variant", result.stdout)
                    if field is not union:
                        self.assertIn("nullable<", result.stdout)
        for other in (a, branch({"type": "string"}), branch({"const": 1}), branch({"const": True}),
                      branch({"const": None}), branch({"type": "string", "default": "b"}),
                      branch({"enum": ["b"]}, False), branch({"enum": ["b", "c"]}), obj({})):
            result = self.invoke(obj({"item": {"oneOf": [a, other]}}))
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("/properties/item/oneOf/1: expected alternatives of distinct JSON types", result.stderr)
        result = self.invoke(obj({"item": {"oneOf": [a, b], "default": {"kind": "a", "same": "fixed"}}}))
        self.assertIn("/properties/item/default: object defaults are not supported", result.stderr)

    def test_inline_tagged_discriminator(self):
        def branch(label):
            return obj({"kind": {"type": "string", "enum": [label]}}, "kind")

        arms = [branch("x"), branch("y")]
        for version in ("3.0.3", "3.1.1"):
            for hint in ({"propertyName": "kind"}, {"propertyName": "kind", "mapping": {"x": "wrong"}}):
                root = obj({"item": {"oneOf": arms, "discriminator": hint}})
                result = self.invoke(openapi(version, {"Root": root}), "--input=openapi")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("metadata-loss", result.stderr)
            for hint, suffix in (({"propertyName": False}, "/propertyName"), ({"propertyName": "kind",
                                  "mapping": {"x": False}}, "/mapping/x")):
                root = obj({"item": {"oneOf": arms, "discriminator": hint}})
                result = self.invoke(openapi(version, {"Root": root}), "--input=openapi")
                self.assertIn("/discriminator" + suffix + ": expected a string", result.stderr)
        for mode in ("readOnly", "writeOnly"):
            arms[0]["properties"]["kind"][mode] = True
            result = self.invoke(openapi("3.0.3", {"Root": obj({"item": {"anyOf": arms}})}), "--input=openapi")
            self.assertIn("/anyOf/1: expected alternatives of distinct JSON types", result.stderr)
            del arms[0]["properties"]["kind"][mode]
        arms[0]["properties"]["kind"] = {"type": "string", "const": "x"}
        result = self.invoke(openapi("3.0.3", {"Root": obj({"item": {"oneOf": arms}})}), "--input=openapi")
        self.assertNotEqual(result.returncode, 0)

    def test_library_tag_schemas(self):
        fixtures = Path(__file__).parent / "fixtures"
        for model in ("read", "write"):
            explicit = self.invoke(json.loads((fixtures / "explicit-tag.schema.json").read_bytes()), "--model=" + model)
            self.assertEqual(explicit.returncode, 0, explicit.stderr)
            self.assertIn("one_of_variant<", explicit.stdout)
            internal = self.invoke(json.loads((fixtures / "internal-tag.schema.json").read_bytes()), "--model=" + model)
            self.assertEqual(internal.returncode, 1)
            self.assertIn("#/$defs/JustInternal/properties/shape/oneOf/1: expected alternatives of distinct JSON types",
                          internal.stderr)

    def test_open_product(self):
        x = {"type": "object", "properties": {"x": {"type": "string"}}}
        for dialect, defs in ((DIALECT, "$defs"), (DRAFT7, "definitions")):
            ref = {"$ref": f"#/{defs}/B"}
            for other in (x, {"type": "object", "required": ["missing"]},
                          {**x, "additionalProperties": False}, {**x, "additionalProperties": {}},
                          {**x, "patternProperties": {".*": {}}}, {**x, "unevaluatedProperties": True},
                          {"properties": {}}, {**x, "$id": "urn:nested"}, {"if": {}, "then": {}}):
                result = self.invoke({"$schema": dialect, defs: {"B": x}, "allOf": [ref, other]})
                self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
                self.assertIn("<stdin>#/allOf/1", result.stderr)
            cyc = self.invoke({"$schema": dialect, defs: {"B": ref}, "allOf": [ref, x]})
            self.assertEqual((cyc.returncode, cyc.stdout), (1, ""))
            bad = {**x, "properties": {"bad/key": {"type": "bogus"}}}
            result = self.invoke({"$schema": dialect, defs: {"B": bad}, "allOf": [ref, x]})
            self.assertIn(f"#/{defs}/B/properties/bad~1key", result.stderr)
            wrapper = {"allOf": [ref, {"description": "at this site"}]}
            result = self.invoke({"$schema": dialect, defs: {"B": x}, **obj({"site": wrapper, "plain": ref})})
            self.assertEqual(result.returncode, 0, result.stderr)
            for op in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/site/allOf/1/description",
                                               "metadata-loss", op))
            names = {"type": "object", "properties": {"a-b": {"type": "integer", "default": 3}}}
            result = self.invoke({"$schema": dialect, defs: {"B": names}, "allOf": [ref, {
                "type": "object", "properties": {"a_b": {"type": "boolean"}}}]})
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("a_b_2", result.stdout)
            self.assertIn('rename("a-b")', result.stdout)
            path = "#/allOf/1/properties/deep"
            for depth, success in ((99, True), (100, False)):
                nested = {"type": "object", "properties": {"deep": wrap(depth, {"type": "integer"})}}
                result = self.invoke({"$schema": dialect, defs: {"B": x}, "allOf": [ref, nested]})
                self.assertEqual(result.returncode == 0, success, result.stderr)
                if not success:
                    self.assertIn(path, result.stderr)
        api = openapi("3.0.3", {"Root": {"allOf": [x]}})
        self.assertEqual(self.invoke(api, "--input=openapi").returncode, 1)

    def test_closed_product(self):
        for dialect, defs in ((DIALECT, "$defs"), (DRAFT7, "definitions")):
            ref = {"$ref": f"#/{defs}/Base"}
            base = obj({"x": {"type": "string"}, "y": True})
            other = obj({"x": {}, "y": {"type": "boolean"}}, "x")
            schema = {"$schema": dialect, defs: {"Base": base}}
            for operands in ([ref, other], [other, ref]):
                result = self.invoke({**schema, "allOf": operands})
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("additional_properties(false)", result.stdout)
                self.assertNotIn("extra_keys", result.stdout)
            for clause in ({"type": "object", "properties": {"z": {"type": "integer"}}},
                           obj({"y": {"type": "boolean"}}), obj({"x": {"description": "x"}, "y": True}),
                           {"type": "object", "required": ["z"]}):
                result = self.invoke({**schema, "allOf": [ref, clause]})
                self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
            result = self.invoke({**schema, **obj({"x": {}}), "allOf": [ref]})
            self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
            self.assertIn("#/additionalProperties:", result.stderr)
            bad = obj({"x": {}, "y": {"type": "bogus"}})
            result = self.invoke({**schema, "allOf": [ref, bad]})
            self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
            self.assertIn("#/allOf/1/properties/y", result.stderr)

    def test_required_group_limits(self):
        for dialect in (DIALECT, DRAFT7):
            for keyword in ("oneOf", "anyOf"):
                name = "a" * 254
                branch = {"required": [name]}
                doc = {"$schema": dialect, **obj({name: {"type": "boolean"}}), keyword: [branch] * 16}
                result = self.invoke(doc)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::" + keyword[:3] + "_of(", result.stdout)
                self.assertEqual(result.stdout.count("::yyjson::required("), 16)
                for groups in ([branch] * 17, [], [{"required": []}], [{"required": [name, name]}],
                               [{"required": ["unknown"]}], [{**branch, "additionalProperties": False}],
                               [{**branch, "properties": {name: {"type": "string"}}}],
                               [{**branch, "properties": {"unknown": True}}]):
                    result = self.invoke({**doc, keyword: groups})
                    self.assertEqual((result.returncode, result.stdout), (1, ""))
                too_long = name + "a"
                result = self.invoke({**doc, "properties": {too_long: {"type": "boolean"}},
                                      keyword: [{"required": [too_long]}]})
                self.assertEqual((result.returncode, result.stdout), (1, ""))

    def test_nullable_object_group(self):
        group = {"required": ["key"], "properties": {"key": {"x-ui": True}}}
        body = {**obj({"key": {"type": "boolean"}}), "oneOf": [group]}
        for dialect in (DIALECT, DRAFT7):
            result = self.invoke({"$schema": dialect, **obj({"v": {"anyOf": [body, {"type": "null"}]}})})
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('::yyjson::one_of(::yyjson::required("key"))', result.stdout)
            self.assertIn("/properties/v/anyOf/0/oneOf/0/properties/key/x-ui: warning [unknown-keyword]", result.stderr)
            mixed = self.invoke({"$schema": dialect, **obj({"v": {**body, "type": ["object", "null"]}})})
            self.assertEqual((mixed.returncode, mixed.stdout), (1, ""))

    def test_string_group_limits(self):
        def result(group, *opts):
            return self.invoke(obj({"x": group}), *opts)
        for keyword in ("oneOf", "anyOf"):
            base = {"type": "string", keyword: [{"minLength": 1}, {"pattern": "^x"}]}
            self.assertEqual(result(base).returncode, 0)
            self.assertEqual(result(base, "--no-pattern").returncode, 1)
            self.assertEqual(result({keyword: base[keyword]}).returncode, 1)
            for n, ok in ((16, True), (17, False)):
                self.assertEqual(result({**base, keyword: [{"minLength": i} for i in range(n)]}).returncode == 0, ok)
                self.assertEqual(result({**base, keyword: [{"enum": list(map(str, range(n)))}, {}]}).returncode == 0, ok)
            for n, ok in ((128, True), (129, False)):
                self.assertEqual(result({**base, keyword: [{"const": "é" * n}, {}]}).returncode == 0, ok)
            for branches in ([{"const": "x"}, {"const": "x"}], [{"enum": ["x"]}, {"type": "string"}]):
                duplicate = result({**base, keyword: branches})
                self.assertEqual(duplicate.returncode, 0, duplicate.stderr)
                self.assertIn("::yyjson::" + keyword[:3] + "_of(", duplicate.stdout)
            bad = result({**base, keyword: [{"minLength": 3, "maxLength": 1}, {}]})
            self.assertEqual((bad.returncode, bad.stdout), (1, ""))

    def test_default_in_nullable_constant_alternative(self):
        choice = {"oneOf": [{"const": "a"}, {"const": "b"}]}
        for dialect, defs in ((DIALECT, {}), (DRAFT7, {}), (DRAFT7, {"definitions": {"C": choice}})):
            text = {"$ref": "#/definitions/C"} if defs else choice
            nullable = {"anyOf": [text, {"type": "null"}]}
            for default in ("a", "other"):
                field = {"anyOf": [nullable, {"type": "boolean"}], "default": default}
                schema = {"$schema": dialect, **defs, **obj({"x": field})}
                for model in ("read", "write"):
                    with self.subTest(dialect=dialect, ref=bool(defs), default=default, model=model):
                        result = self.invoke(schema, "--model=" + model)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn('::yyjson::enum_("a", "b", nullptr)', result.stdout)
                        self.assertEqual("warning [schema-quality]" in result.stderr, default == "other")
                        if model == "read":
                            self.assertIn('x{::std::in_place_index<0>, ::std::in_place, "' + default + '"}',
                                          result.stdout)
                        else:
                            self.assertIn("::std::optional<::yyjson::any_of_variant<", result.stdout)
                            self.assertIn(" x{};", result.stdout)

    def test_nullable_constant_reference_keeps_one_of(self):
        choice = {"oneOf": [{"const": "a"}, {"const": "a"}, {"const": "b"}]}
        nullable = {"anyOf": [{"$ref": "#/$defs/C"}, {"type": "null"}]}
        for default in ("a", "b"):
            field = {"anyOf": [nullable, {"type": "boolean"}], "default": default}
            schema = {"$schema": DIALECT, "$defs": {"C": choice}, **obj({"x": field})}
            for model in ("read", "write"):
                result = self.invoke(schema, "--model=" + model)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::nullable<::C>", result.stdout)
                self.assertEqual("warning [schema-quality]" in result.stderr, default == "a")
                if model == "read":
                    self.assertIn('::C{decltype(::C::value){"' + default + '"}}', result.stdout)
                else:
                    self.assertIn(" x{};", result.stdout)

    def test_constant_group_annotation_shared_with_nullable_field(self):
        choice = {"oneOf": [{"const": "a", "description": "First"}, {"const": "b"}]}
        ref = {"$ref": "#/definitions/Choice"}
        result = self.invoke({"$schema": DRAFT7, "definitions": {"Choice": choice},
                              **obj({"plain": ref, "nullable": {"anyOf": [ref, {"type": "null"}]}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        for op in ("schema-read", "schema-write"):
            self.assertEqual(result.stderr.count("/definitions/Choice/oneOf/0/description: warning "
                                                 f"[metadata-loss] [{op}]"), 1, result.stderr)

    def test_product_keeps_reference_defaults_local(self):
        base = {"type": "object", "properties": {"cfg": obj({"x": {"type": "integer", "default": 1}})}}
        for dialect, defs in ((DIALECT, "$defs"), (DRAFT7, "definitions")):
            ref = {"$ref": f"#/{defs}/B"}
            item = {"allOf": [ref, {"type": "object", "properties": {"y": {"type": "boolean"}}}]}
            result = self.invoke({"$schema": dialect, defs: {"B": base}, **obj({
                "plain": ref, "uniq": {"type": "array", "uniqueItems": True, "items": item}})})
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertRegex(result.stdout, r"struct B_cfg\s*\{\s*::std::int64_t x\{1")

    def test_unused_product(self):
        for unused in ({"allOf": [{"$ref": "missing.json"}]},
                       {"type": "object", "allOf": [{"description": "unused"}]}):
            result = self.invoke({"$defs": {"Unused": unused}, **obj({"x": {"type": "boolean"}})},
                                 "--warnings-as-errors")
            self.assertEqual((result.returncode, result.stderr), (0, ""))

    def test_unsupported_schema_stops_generation(self):
        for schema, pointer in [
            (obj({"node": {"$ref": "other.json"}}), "/properties/node/$ref"),
            (obj({"node": {"$ref": "#"}}, "node"), "/properties/node/$ref"),
            (obj({"a/b": {"type": "integer", "minimum": 2**63}}), "/properties/a~1b/minimum"),
        ]:
            with self.subTest(pointer=pointer):
                result = self.invoke(schema)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertEqual(result.stdout, "")

    def test_fragment_delimiter_and_duplicate_alternatives(self):
        definitions = {"A": obj({"x": {"type": "boolean"}})}
        for schema, pointer in [
            ({"$defs": definitions, "$ref": "%23/$defs/A"}, "/$ref"),
            ({"$defs": definitions, "oneOf": [{"$ref": "#/$defs/A"}, {"$ref": "#/%24defs/%41"}]}, "/oneOf/1"),
        ]:
            with self.subTest(pointer=pointer):
                result = self.invoke(schema)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#" + pointer, result.stderr)
                self.assertEqual(result.stdout, "")
        self.assertEqual(self.invoke({"$defs": definitions, "$ref": "#/%24defs/%41"}).returncode, 0)

    def test_draft7_subset_stops_before_ref_resolution(self):
        for node, pointer in [
            ({"$ref": "missing.json", "maxProperties": 0}, "/$ref"),
            ({"definitions": []}, "/definitions"), ({"$defs": []}, "/$defs"),
            ({"dependentRequired": {"x": ["y"]}}, "/dependentRequired"),
            ({"dependencies": {}}, "/dependencies"), ({"$id": "relative"}, "/$id"),
            ({"$id": "urn:id#anchor"}, "/$id"), ({"$id": 3}, "/$id"),
            (obj({"a/b": {"$ref": "missing.json", "type": "string"}}), "/properties/a~1b/$ref"),
            (obj({"x": {"type": "string", "$id": "urn:nested"}}), "/properties/x/$id"),
            (obj({"x": {"type": "string", "$schema": DRAFT7}}), "/properties/x/$schema"),
            (obj({"x": {"type": "string", "format": "uuid"}}), "/properties/x/format"),
            (obj({"x": {"type": "string", "examples": "x"}}), "/properties/x/examples"),
        ]:
            with self.subTest(node=node):
                result = self.invoke({"$schema": DRAFT7, "type": "object", **node}, "--formats=assertion")
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertNotIn("standard input", result.stderr)
                self.assertEqual(result.stdout, "")
        self.assertIn("#/jsonSchemaDialect:", self.invoke(
            {**openapi("3.1.1", {}), "jsonSchemaDialect": DRAFT7}, "--input=openapi").stderr)
        with self.temporary_directory() as directory:
            header = Path(directory) / "model.hpp"
            header.write_bytes(b"existing header\n")
            result = self.invoke({"$schema": DRAFT7, "$id": "urn:test#", **obj({})},
                                 "-o", header, "--warnings-as-errors=metadata-loss")
            self.assertEqual(result.returncode, 1)
            for op in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/$id", "metadata-loss", op, "error"))
            self.assertEqual(header.read_bytes(), b"existing header\n")

    def test_root_id(self):
        box = obj({"n": {"type": "integer"}})
        for uri in ["https://example.test/root.json", "https://example.test/root.json#", "urn:example:root"]:
            with self.subTest(uri=uri):
                result = self.invoke({"$schema": DIALECT, "$id": uri, "$defs": {"B": box},
                                      **obj({"b": {"$ref": "#/$defs/B"}, "self": {"$ref": "#"}})})
                self.assertEqual(result.returncode, 0, result.stderr)
                for op in ("schema-read", "schema-write"):
                    self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/$id", "metadata-loss", op))
        self.assertEqual(self.invoke({"$id": "urn:t", "type": "object"}).returncode, 0)
        with self.temporary_directory() as directory:
            header = Path(directory) / "model.hpp"
            header.write_bytes(b"existing header\n")
            result = self.invoke({"$id": "urn:t", **obj({})}, "-o", header, "--warnings-as-errors=metadata-loss")
            self.assertEqual(result.returncode, 1)
            for op in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/$id", "metadata-loss", op, "error"))
            self.assertEqual(header.read_bytes(), b"existing header\n")
        unused = {"$id": "urn:t", **obj({})}
        for schema, pointer in [
            ({"$id": "relative", **obj({})}, "/$id"), ({"$id": "urn:t#anchor", **obj({})}, "/$id"),
            ({"$id": 3, **obj({})}, "/$id"), ({"$id": "urn:t", "$anchor": "a", **obj({})}, "/$anchor"),
            ({"$id": "urn:t", **obj({"x": {"$id": "urn:x", "type": "string"}})}, "/properties/x/$id"),
            ({"$id": "urn:t", "$defs": {"B": {**box, "$id": "urn:b"}}, **obj({"b": {"$ref": "#/$defs/B"}})},
             "/$defs/B/$id"),
            ({**unused, "$defs": {"U": {"items": [{"$dynamicAnchor": "a"}]}}}, "/$defs/U/items"),
            ({**unused, "$defs": {"U": {"prefixItems": [{"$dynamicAnchor": "a"}]}}},
             "/$defs/U/prefixItems/0/$dynamicAnchor"),
            ({**unused, "$defs": {"U": {"not": {"$id": "urn:u"}}}}, "/$defs/U/not/$id"),
            ({**unused, "$defs": {"U": {"$ref": "missing.json"}}}, "/$defs/U/$ref"),
            ({**unused, "$defs": {"U": {"$ref": "#anchor"}}}, "/$defs/U/$ref"),
            ({**unused, "$defs": {"U": {"$ref": "urn:t#/$defs/U"}}}, "/$defs/U/$ref"),
            ({"$id": "urn:t", "$ref": "#"}, "/$ref"),
        ]:
            with self.subTest(schema=schema):
                result = self.invoke({"$schema": DIALECT, **schema})
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertEqual(result.stdout, "")
        # Keys and values that are not schemas can hold the same names.
        for schema in [obj({"$id": {"type": "string"}}), obj({"x": {"type": "string", "examples": [{"$id": "x"}]}}),
                       obj({"x": {**obj({}), "examples": [{"$ref": "other.json", "$anchor": "a"}]}})]:
            with self.subTest(schema=schema):
                result = self.invoke({"$id": "urn:t", **schema})
                self.assertEqual(result.returncode, 0, result.stderr)
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            (work / "other.json").write_text(json.dumps({"$defs": {"A": {"type": "string"}}}))
            schema = {"$defs": {"B": obj({"a": {"$ref": "other.json#/$defs/A"}})}, **obj({"b": {"$ref": "#/$defs/B"}})}
            (work / "root.json").write_text(json.dumps(schema))
            result = subprocess.run([self.exe, "root.json"], cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            (work / "root.json").write_text(json.dumps({"$id": "https://example.test/root.json", **schema}))
            result = subprocess.run([self.exe, "root.json"], cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 1)
            self.assertIn("root.json#/$defs/B/properties/a/$ref: references to other documents", result.stderr)
            result = self.invoke({"$id": "urn:t", **schema})
            self.assertIn("<stdin>#/$defs/B/properties/a/$ref: references to other documents", result.stderr)

    def test_inferred_enum(self):
        enum = {"enum": ["on", "off"]}
        for dialect in (DIALECT, DRAFT7, "3.0.3", "3.1.1"):
            api = dialect.startswith("3.")
            def doc(e):
                ref = {"$ref": "#/definitions/E" if dialect == DRAFT7 else "#/components/schemas/E"}
                if dialect in (DRAFT7, "3.0.3"):
                    ref.update(enum=["ignored"], const=False)
                schema = obj({"x": e, "items": {"type": "array", "items": e},
                              "map": dictionary(e), "bag": {**obj({"key": e}), "additionalProperties": e}}, "x")
                if dialect != "3.0.3":
                    schema["properties"]["pattern"] = {**obj({"known": e}), "patternProperties": {"^p": e}}
                if api or dialect == DRAFT7:
                    schema["properties"]["ref"] = ref
                if api:
                    return openapi(dialect, {"Root": schema, "E": e})
                return {"$schema": dialect, **({"definitions": {"E": e}} if dialect == DRAFT7 else {}), **schema}
            for model in ("read", "write"):
                flags = ["--model=" + model] + (["--input=openapi"] if api else [])
                for extra in ({}, {"default": "bad"}, {"maxLength": 2}, {"maxLength": 1}, {"format": "date"},
                              {"pattern": "^o"}, {"const": "on"}, {"enum": ["a", "a"]}):
                    e = {**enum, **extra}
                    with self.subTest(dialect=dialect, model=model, extra=extra):
                        inferred = self.invoke(doc({**e, **({"nullable": True} if dialect == "3.0.3" else {})}), *flags)
                        typed = self.invoke(doc({"type": "string", **e}), *flags)
                        self.assertEqual((inferred.returncode, inferred.stdout, inferred.stderr),
                                         (typed.returncode, typed.stdout, typed.stderr))
                        if not extra:
                            self.assertEqual(inferred.returncode, 0, inferred.stderr)
                            self.assertIn("::std::string x", inferred.stdout)
        for bad in ([], [None], ["a", None], ["a", 1], [True], ["a", {}], "a"):
            self.assertNotEqual(self.invoke(obj({"x": {"enum": bad}})).returncode, 0)

    def test_inferred_enum_separates_object_alternatives(self):
        for tag in ("a", "b"):
            def schema(type_key):
                left = obj({"tag": {**type_key, "enum": ["a"]}, "n": {"type": "integer"}}, "tag")
                right = {**obj({"tag": {**type_key, "enum": [tag]}}, "tag"), "additionalProperties": True}
                return {"oneOf": [left, right]}
            actual, typed = self.invoke(schema({})), self.invoke(schema({"type": "string"}))
            self.assertEqual(actual.returncode, 0, actual.stderr)
            self.assertEqual(actual.stderr, typed.stderr)
            for category, operation in (("accepts-invalid", "read"), ("output-unchecked", "write")):
                self.assertEqual(has_diagnostic(actual.stderr, "<stdin>", "/oneOf", category, operation), tag == "a")

    def test_inferred_const(self):
        for val, kind in (("", "string"), (True, "boolean"), (False, "boolean"),
                          (-2**63, "integer"), (2**63-1, "integer")):
            for extra in ({}, {"default": "wrong"}, {"minimum": 1}, {"maxLength": 0}):
                def schema(leaf):
                    return obj({"x": leaf, "list": {"type": "array", "items": leaf},
                                "m": dictionary(leaf), "p": pattern_map(leaf)}, "x")
                leaf = {"const": val, **extra}
                for version in (DRAFT7, DIALECT, "3.1.1"):
                    def generate(node):
                        if version == "3.1.1":
                            return self.invoke(openapi(version, {"C": node, "Root": schema(
                                {"$ref": "#/components/schemas/C"})}), "--input=openapi")
                        return self.invoke({"$schema": version, **schema(node)})
                    with self.subTest(value=val, version=version, extra=extra):
                        typed, inferred = generate({"type": kind, **leaf}), generate(leaf)
                        self.assertEqual((inferred.returncode, inferred.stdout, inferred.stderr),
                                         (typed.returncode, typed.stdout, typed.stderr))
                        if not extra:
                            self.assertEqual(inferred.returncode, 0, inferred.stderr)
        for bad in (None, {}, [], 1.5, 2**63, 2**64-1, -2**63-1):
            self.assertNotEqual(self.invoke(obj({"x": {"const": bad}})).returncode, 0)
        self.assertNotEqual(self.invoke(openapi("3.0.3", {"Root": obj({"x": {"const": True}})}),
                                        "--input=openapi").returncode, 0)

    def test_const_union(self):
        c = lambda value, **more: {"const": value, **more}
        rejected = [
            ("pattern", {"pattern": "^a", "oneOf": [c("a")]},
             "/properties/x/pattern: a union of constants with pattern is not supported"),
            ("format", {"format": "date", "anyOf": [c("a")]},
             "/properties/x/format: a union of constants with format is not supported"),
            ("nul", {"oneOf": [c("a\u0000b")]}, "/properties/x/oneOf/0/const: expected a string without a NUL"),
            ("overlap", {"oneOf": [c(1), {"type": "number"}]},
             "/properties/x/oneOf/1: expected alternatives of distinct JSON types"),
            ("annotation", {"oneOf": [c("a", title=1)]}, "/properties/x"),
            ("keyword", {"oneOf": [c("a", minLength=1)]}, "/properties/x"),
            ("both", {"oneOf": [c("a")], "anyOf": [c("a")]}, "/properties/x"),
            ("outer-type", {"type": ["string", "null"], "oneOf": [c("a")]}, "/properties/x"),
            ("outer-enum", {"enum": ["a"], "oneOf": [c("a")]}, "/properties/x"),
            ("outer-const", {"const": "a", "oneOf": [c("a")]}, "/properties/x"),
            ("outer-ref", {"$ref": "#/definitions/T", "oneOf": [c("a")]}, "/properties/x"),
            ("asserted-format", {"pattern": "^a", "format": "email", "oneOf": [c("a")]},
             "/properties/x/pattern: a union of constants with pattern is not supported"),
            ("other-keyword", {"multipleOf": 2, "oneOf": [c("a"), c("a")]}, "/properties/x/oneOf/1/const: duplicate"),
            ("null-union", {"anyOf": [{"title": 1, "oneOf": [c("a"), c("a")]}, {"type": "null"}]},
             "/properties/x/anyOf/0/oneOf/1/const: duplicate"),
        ]
        documents = {"draft7": lambda node: {"$schema": DRAFT7, "definitions": {"T": {"type": "string"}},
                                             **obj({"x": node})},
                     "2020-12": lambda node: {"$schema": DIALECT, "$defs": {"T": {"type": "string"}},
                                              **obj({"x": json.loads(json.dumps(node).replace("/definitions/", "/$defs/"))})}}
        for document in documents.values():
            typed = self.invoke(document({"oneOf": [c("a", type="string"), c(1, type="integer")]}))
            self.assertEqual(typed.returncode, 0, typed.stderr)
            for second in (c(1), c(1, type="integer")):
                inferred = self.invoke(document({"oneOf": [c("a"), second]}))
                self.assertEqual(inferred.returncode, 0, inferred.stderr)
                self.assertEqual(inferred.stdout, typed.stdout)
        for name, node, message in rejected:
            for language, document in documents.items():
                # Draft-07 ignores the siblings of $ref.
                if name == "outer-ref" and language == "draft7":
                    self.assertEqual(self.invoke(document(node)).returncode, 0)
                    continue
                for options in ([], ["--no-pattern"], ["--formats=assertion"]):
                    with self.subTest(name=name, language=language, options=options):
                        result = self.invoke(document(node), *options)
                        self.assertEqual(result.returncode, 1, result.stdout)
                        self.assertIn("<stdin>#" + message, result.stderr)
        for alternative in ('{"const":"a","const":"b"}', '{"const":"a","title":"x","title":"y"}'):
            with self.subTest(alternative=alternative):
                text = '{"type":"object","properties":{"x":{"oneOf":[' + alternative + ']}}}'
                result = subprocess.run([self.exe, "-"], input=text, capture_output=True, text=True, timeout=30)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("duplicate key", result.stderr)
        pending = {"Pattern": {"pattern": "^a", "oneOf": [c("a")]}, "Twice": {"oneOf": [c("a"), c("a")]},
                   "Nul": {"anyOf": [c("a\u0000")]}, "Note": {"oneOf": [c("a", title="t")]}}
        unused = {**pending, "Box": obj(pending)}
        for document in ({"$schema": DIALECT, "$defs": unused, **obj({})},
                         {"$schema": DRAFT7, "definitions": unused, **obj({})}):
            with self.subTest(unused=document["$schema"]):
                result = self.invoke(document)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, "")
        union = {"oneOf": [c("a", description="d"), c("b")]}
        api30 = self.invoke(openapi("3.0.3", {"Root": obj({"x": union})}), "--input=openapi")
        self.assertEqual(api30.returncode, 1)
        self.assertIn("#/components/schemas/Root/properties/x/oneOf/0/const: not an OpenAPI 3.0 keyword", api30.stderr)
        discriminator = {**union, "discriminator": {"propertyName": "k"}}
        api31 = self.invoke(openapi("3.1.1", {"Root": obj({"x": discriminator})}), "--input=openapi")
        self.assertEqual(api31.returncode, 1)
        for document in ({"$schema": DIALECT, "$defs": {"U": union}, **obj({"x": {"$ref": "#/$defs/U"}})},
                         {"$schema": DIALECT, **union}):
            with self.subTest(document=document):
                result = self.invoke(document)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::one_of(", result.stdout)
        uses = {f"p{i}": {"$ref": "#/definitions/U"} for i in range(3)}
        result = self.invoke({"$schema": DRAFT7, "definitions": {"U": union, "Unused": union}, **obj(uses)})
        self.assertEqual(result.returncode, 0, result.stderr)
        for op in ("schema-read", "schema-write"):
            self.assertEqual(result.stderr.count(f"#/definitions/U/oneOf/0/description: warning [metadata-loss] [{op}]"),
                             1, result.stderr)
        self.assertNotIn("Unused", result.stderr)
        result = self.invoke(obj({"x": {"default": "z", **union}}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("/properties/x/default: warning [schema-quality]", result.stderr)
        anyof = self.invoke(obj({"x": {"anyOf": [c("a"), c("a")]}}))
        self.assertEqual(anyof.returncode, 0, anyof.stderr)
        self.assertIn("::yyjson::any_of(", anyof.stdout)
        self.assertEqual(anyof.stdout.count('::yyjson::const_("a")'), 2)

    def test_unknown_keyword(self):
        warning = lambda pointer: f"<stdin>#{pointer}: warning [unknown-keyword] [schema]: "
        # A name that a dialect defines is never ignored, even in another dialect or at an unsupported site.
        string = {"type": "string"}
        known = [(DIALECT, "allOf", [string]), (DIALECT, "unevaluatedProperties", False), (DIALECT, "nullable", True),
                 (DIALECT, "definitions", {}), (DIALECT, "dependencies", {}), (DIALECT, "additionalItems", False),
                 (DIALECT, "$recursiveRef", "#"), (DIALECT, "$vocabulary", {}), (DIALECT, "extends", {}),
                 (DIALECT, "disallow", "integer"), (DIALECT, "divisibleBy", 2), (DIALECT, "discriminator", {}),
                 (DRAFT7, "prefixItems", [string]), (DRAFT7, "$defs", {}), (DRAFT7, "unevaluatedItems", False)]
        for dialect, keyword, value in known:
            with self.subTest(dialect=dialect, keyword=keyword):
                result = self.invoke({"$schema": dialect, **obj({"x": {**string, keyword: value}})})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/properties/x/" + keyword + ": ", result.stderr)
                self.assertNotIn("unknown-keyword", result.stderr)
                self.assertEqual(result.stdout, "")
        # OpenAPI 3.0 ignores only an x- name, but the siblings of a Reference Object stay ignored as before.
        for name, code in (("x-note", 0), ("markdownDescription", 1), ("X-note", 1)):
            with self.subTest(name=name):
                result = self.invoke(openapi("3.0.3", {"Root": obj({"x": {**string, name: 1}})}), "--input=openapi")
                self.assertEqual(result.returncode, code, result.stderr)
                if code:
                    self.assertIn("<stdin>#/components/schemas/Root/properties/x/" + name + ": unsupported keyword",
                                  result.stderr)
                    self.assertEqual(result.stdout, "")
        sibling = {"$ref": "#/components/schemas/A", "markdownDescription": 1, "description": "d"}
        result = self.invoke(openapi("3.0.3", {"A": string, "Root": obj({"x": sibling})}), "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr,
                         warning("/components/schemas/Root/properties/x/markdownDescription") +
                         "no dialect defines this keyword, so the generator ignores it\n")
        # A reference into an ignored value fails at the reference.
        a = obj({"v": {"type": "integer"}})
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()

            def run(document, *options):
                (work / "entry.json").write_text(json.dumps(document))
                return subprocess.run([self.exe, work / "entry.json", *options], capture_output=True, text=True,
                                      timeout=30)

            (work / "ext.json").write_text(json.dumps({"$schema": DIALECT, "x-defs": {"A": a}, "$defs": {"A": a}}))
            (work / "api.json").write_text(json.dumps(openapi("3.1.1", {"A": {**a, "x-inner": a}})))
            for document, target, options in [
                    ({"$schema": DIALECT, "x-defs": {"A": a}}, "#/x-defs/A", []),
                    ({"$schema": DIALECT, "$defs": {"A": {**a, "x-inner": a}}}, "#/$defs/A/x-inner", []),
                    ({"$schema": DIALECT}, "ext.json#/x-defs/A", []),
                    ({"$schema": DRAFT7, "x-defs": {"A": a}}, "#/x-defs/A", []),
                    ({"$schema": DRAFT7, "definitions": {"A": {**a, "x-inner": a}}}, "#/definitions/A/x-inner", []),
                    (openapi("3.1.1", {"A": {**a, "x-inner": a}}), "#/components/schemas/A/x-inner",
                     ["--input=openapi"]),
                    (openapi("3.1.1", {}), "api.json#/components/schemas/A/x-inner", ["--input=openapi"])]:
                with self.subTest(target=target, dialect=document.get("$schema")):
                    root = obj({"p": {"$ref": target}})
                    if options:
                        document["components"]["schemas"]["Root"] = root
                        pointer = "/components/schemas/Root/properties/p/$ref"
                    else:
                        document = {**document, **root}
                        pointer = "/properties/p/$ref"
                    result = run(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn(str(work / "entry.json") + "#" + pointer + ": ", result.stderr)
                    self.assertEqual(result.stdout, "")
            # An external root that requires an unknown vocabulary stops the generator.
            core = "https://json-schema.org/draft/2020-12/vocab/core"
            assertion = "https://json-schema.org/draft/2020-12/vocab/format-assertion"
            format19 = "https://json-schema.org/draft/2019-09/vocab/format"
            escape = lambda uri: "/$vocabulary/" + uri.replace("/", "~1")
            for vocabulary, pointer in [({"urn:example:custom": True}, escape("urn:example:custom")),
                                        ({assertion: True}, escape(assertion)), ({format19: True}, escape(format19)),
                                        ({core: "yes"}, escape(core)),
                                        ([core], "/$vocabulary"),
                                        ({"urn:example:custom": False, core: True}, None)]:
                with self.subTest(vocabulary=vocabulary):
                    (work / "vocabulary.json").write_text(json.dumps(
                        {"$schema": DIALECT, "$vocabulary": vocabulary, "$defs": {"A": a}}))
                    result = run(obj({"p": {"$ref": "vocabulary.json#/$defs/A"}}))
                    self.assertEqual(result.returncode, 1 if pointer else 0, result.stderr)
                    if pointer:
                        self.assertIn("vocabulary.json#" + pointer + ": ", result.stderr)
            # The root of a file that a reference selects whole is generated, so it rejects $vocabulary as the entry does.
            for target in ("vocabulary.json", "vocabulary.json#"):
                with self.subTest(target=target):
                    (work / "vocabulary.json").write_text(json.dumps({"$schema": DIALECT, "$vocabulary": {core: True},
                                                                      **obj({"a": string})}))
                    result = run(obj({"p": {"$ref": target}}))
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("vocabulary.json#/$vocabulary: unsupported keyword", result.stderr)
            # OpenAPI 3.0 ignores each sibling of a Reference Object, $vocabulary too.
            (work / "model.json").write_text(json.dumps({"type": "string"}))
            (work / "alias.json").write_text(json.dumps({"$ref": "model.json", "$vocabulary": {"urn:a": True}}))
            result = run(openapi("3.0.3", {"Root": obj({"p": {"$ref": "alias.json"}})}), "--input=openapi")
            self.assertEqual(result.returncode, 0, result.stderr)
            # The generator does not read the identifiers and the references in an ignored value.
            hidden = {"$id": "urn:example:nested", "$anchor": "a", "$ref": "other.json", "$dynamicAnchor": "d"}
            result = self.invoke({"$schema": DIALECT, "$id": "https://example.test/root.json",
                                  **obj({"p": {**string, "x-hidden": {"k": hidden}}}), "x-root": hidden})
            self.assertEqual(result.returncode, 0, result.stderr)
            (work / "resource.json").write_text(json.dumps(
                {"$schema": DRAFT7, "definitions": {"A": {**a, "x-hidden": hidden}}, "x-root": hidden}))
            result = self.invoke({"$schema": DRAFT7, **obj({"p": {"$ref": "https://example.test/r.json#/definitions/A"},
                                                            "q": {**string, "x-hidden": hidden}})},
                                 "--resource", "https://example.test/r.json", str(work / "resource.json"))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(warning("/properties/q/x-hidden"), result.stderr)
        # A name that a table or an example holds stays as it is.
        result = self.invoke(obj({"x-a": {"type": "object", "properties": {"x-b": {"type": "integer"}},
                                          "examples": [{"x-b": 2, "x-c": {"$ref": 1}}]}}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("unknown-keyword", result.stderr)
        self.assertIn('"x-b"', result.stdout)
        # A schema that holds only unknown keywords is the empty schema.
        message = "no dialect defines this keyword, so the generator ignores it\n"
        for document in ({"$schema": DIALECT}, obj({"p": {}}), dictionary({})):
            with self.subTest(document=document):
                empty, ignored = self.invoke(document), self.invoke({**document, "x-a": 1})
                self.assertEqual(ignored.returncode, empty.returncode)
                self.assertEqual(ignored.stdout, empty.stdout)
                self.assertEqual(ignored.stderr.replace(warning("/x-a") + message, ""), empty.stderr)
        result = self.invoke(obj({"p": {"x-a": 1}, "m": dictionary({"x-b": 1})}))
        self.assertEqual(result.stdout, self.invoke(obj({"p": {}, "m": dictionary({})})).stdout)
        # propertyNames lowers to a key pattern only when pattern is its only known keyword.
        names = lambda rule: {"type": "object", "propertyNames": rule, "additionalProperties": string}
        result = self.invoke(obj({"m": names({"pattern": "^k", "x-q": 1})}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, self.invoke(obj({"m": names({"pattern": "^k"})})).stdout)
        result = self.invoke(obj({"m": names({"pattern": "^k", "minLength": 1, "x-q": 1})}))
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/m/propertyNames: unsupported keyword", result.stderr)
        # Duplicate keys stay an error, also for an unknown name and in a union of constants.
        for text in ('{"type":"object","x-a":1,"x-a":2}', '{"type":"object","properties":{"p":{"oneOf":['
                     '{"const":"a","x-a":1,"x-a":2}]}}}', '{"type":"object","propertyNames":{"pattern":"^k",'
                     '"x-a":1,"x-a":2},"additionalProperties":{"type":"string"}}'):
            with self.subTest(text=text):
                result = subprocess.run([self.exe, "-"], input=text, capture_output=True, text=True, timeout=30)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("duplicate key", result.stderr)
        # An OpenAPI document needs --input=openapi, also with an unknown keyword beside its fields.
        api = {**openapi("3.1.1", {"A": string}), "type": "object", "properties": {"p": string}}
        result = self.invoke(api)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#: OpenAPI documents require --input=openapi", result.stderr)
        # The warnings come last, once for each site, in the order of their pointers.
        ref = {"$ref": "#/definitions/D"}
        document = {"$schema": DRAFT7, "definitions": {"D": {"type": "string", "x-d": 1}},
                    **obj({"b": {**string, "x-b": 1}, "a": ref, "c": ref, "l": {"type": "integer", "default": 2**70}})}
        result = self.invoke(document)
        self.assertEqual(result.returncode, 0, result.stderr)
        lines = result.stderr.splitlines()
        unknown = [line for line in lines if "[unknown-keyword]" in line]
        self.assertEqual(unknown, [warning("/definitions/D/x-d") + "no dialect defines this keyword, so the generator "
                                   "ignores it", warning("/properties/b/x-b") + "no dialect defines this keyword, so "
                                   "the generator ignores it"])
        self.assertEqual(lines[-2:], unknown)
        self.assertGreater(len(lines), 2)
        for options, code in ((["--warnings-as-errors=unknown-keyword"], 1), (["--warnings-as-errors"], 1),
                              (["--warnings-as-errors=metadata-loss,unknown-keyword"], 1),
                              (["--warnings-as-errors=accepts-invalid"], 0)):
            with self.subTest(options=options):
                result = self.invoke(obj({"b": {**string, "x-b": 1}}), *options)
                self.assertEqual(result.returncode, code, result.stderr)
                self.assertEqual(result.stdout == "", code == 1)
                self.assertIn(("error" if code else "warning") + " [unknown-keyword] [schema]", result.stderr)

    def test_examples_match_the_input_dialect(self):
        examples = {"type": "string", "examples": []}
        schema = obj({"x": examples})
        for doc, options in [(schema, []), (openapi("3.1.1", {"Root": schema}), ["--input=openapi"])]:
            result = self.invoke(doc, *options)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("::yyjson::schema_extend(", result.stdout)
        api30 = self.invoke(openapi("3.0.3", {"Root": schema}), "--input=openapi")
        self.assertEqual(api30.returncode, 1)
        self.assertIn("#/components/schemas/Root/properties/x/examples:", api30.stderr)
        for node in ({"type": "integer", "examples": [1]}, {"examples": [1]}, {**obj({}), "examples": [{}]}):
            with self.subTest(node=node):
                api30 = self.invoke(openapi("3.0.3", {"Root": obj({"x": node})}), "--input=openapi")
                self.assertEqual(api30.returncode, 1, api30.stdout)
                self.assertIn("#/components/schemas/Root/properties/x/examples: not an OpenAPI 3.0 keyword",
                              api30.stderr)

    def test_examples_of_each_kind(self):
        extend = lambda text: '::yyjson::schema_extend("{\\042examples\\042:' + text.replace('"', "\\042") + '}")'
        null = {"type": "null"}
        box = {**obj({"x": {"type": "string"}}), "examples": [{"x": "inner"}]}
        properties = {
            "i": {"type": "integer", "examples": [1, "not an integer"]},
            "n": {"type": "number", "examples": [1.0, 1e2, 0.5]},
            "b": {"type": "boolean", "examples": [True]},
            "z": {"type": "null", "examples": [None]},
            "a": {"type": "array", "items": {"type": "integer"}, "examples": [[1, 2]]},
            "m": {**dictionary({"type": "string"}), "examples": [{"k": "v"}]},
            "v": {"examples": [1, "a"]},
            "s": box,
            "ns": {"anyOf": [box, null], "examples": [None]}}
        for document, options in [
                ({"$schema": DIALECT, **obj(properties), "examples": [{}]}, []),
                (openapi("3.1.1", {"Root": {**obj(properties), "examples": [{}]}}), ["--input=openapi"]),
                ({"$schema": DRAFT7, **obj(properties), "examples": [{}]}, [])]:
            with self.subTest(document=document):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                for name, text in [("i", '[1,"not an integer"]'), ("n", "[1,100,0.5]"), ("b", "[true]"),
                                   ("z", "[null]"), ("a", "[[1,2]]"), ("m", '[{"k":"v"}]'), ("v", '[1,"a"]'),
                                   ("ns", "[null]")]:
                    self.assertIn('::yyjson::field("' + name + '", ' + extend(text) + ")", result.stdout)
                # A struct and the root keep their examples on the type, and a nullable struct keeps them apart.
                self.assertEqual(result.stdout.count("\n    " + extend('[{"x":"inner"}]')), 2)
                self.assertIn("\n    " + extend("[{}]"), result.stdout)
                self.assertNotIn("metadata-loss", result.stderr)
        for document, field in [
                ({"$schema": DIALECT, "$defs": {"Box": box}, **obj({"r": {"anyOf": [{"$ref": "#/$defs/Box"}, null],
                                                                          "examples": [None]}})}, "r"),
                ({"$schema": DRAFT7, "definitions": {"Box": box},
                  **obj({"r": {"anyOf": [{"$ref": "#/definitions/Box"}, null], "examples": [None]}})}, "r")]:
            with self.subTest(document=document):
                result = self.invoke(document)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn('::yyjson::field("r", ' + extend("[null]") + ")", result.stdout)
                self.assertIn("\n    " + extend('[{"x":"inner"}]'), result.stdout)

    def test_examples_that_a_value_cannot_keep(self):
        deep = lambda depth: [] if depth == 1 else [deep(depth - 1)]
        for examples in ("1, 1180591620717411303424", "[1.0], 0.1, 1e400", '{"a": 1, "a": 2}', json.dumps(deep(101))):
            text = json.dumps({"$schema": DIALECT, **obj({"x": {"type": "array", "items": {"type": "integer"}}})})
            text = text[:-1] + ', "examples": [' + examples + "]}"
            with self.subTest(examples=examples):
                result = self.invoke_text(text)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertNotIn("examples", result.stdout)
                for op in ("schema-read", "schema-write"):
                    self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/examples", "metadata-loss", op))
        result = self.invoke({**obj({"x": {"type": "array", "items": {"type": "integer", "examples": [1]}}}),
                              "examples": [deep(100)]})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("[" * 100 + "]" * 100, result.stdout)
        for op in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/items/examples", "metadata-loss",
                                           op))
        self.assertFalse(has_diagnostic(result.stderr, "<stdin>", "/examples", "metadata-loss", "schema-read"))
        unused = self.invoke({"$schema": DIALECT, "$defs": {"U": {"type": "string", "examples": "x"}}, **obj({})})
        self.assertEqual(unused.returncode, 1, unused.stdout)
        self.assertIn("<stdin>#/$defs/U/examples: expected an array", unused.stderr)

    def test_draft7_local_reference_boundaries(self):
        urn = "urn:fixture:source"
        for ref, defs, pointer in [
            ("#anchor", {}, "/properties/x/$ref"), ("#", {}, "/properties/x/$ref"),
            ("#/definitions/missing", {}, "/properties/x/$ref"),
            ("#/definitions/%zz", {}, "/properties/x/$ref"),
            ("#/definitions/d", {"d": False}, "/definitions/d"),
            ("#/definitions/d", {"d": {"$id": "urn:nested", "type": "string"}}, "/definitions/d/$id"),
            ("#/definitions/d", {"d": {"type": "string", "format": "email"}}, "/definitions/d/format"),
            ("#/definitions/d", {"d": {"$ref": "#/definitions/e"}, "e": {"$ref": "#/definitions/d"}}, "/definitions/e/$ref"),
            ("#/definitions/d", {"d": {"$ref": "other.json"}}, "/definitions/d/$ref"),
        ]:
            with self.subTest(ref=ref, defs=defs):
                result = self.invoke({"$schema": DRAFT7, "$id": urn, "definitions": defs,
                                      **obj({"x": {"$ref": ref}})}, "--formats=assertion")
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertEqual(result.stdout, "")
        defs = {"a": {"type": "string", "enum": ["yes"]}}
        legacy = {"$schema": DRAFT7, "$id": urn + "#", "definitions": defs,
                  **obj({"x": {"$ref": urn + "#/definitions/a", "enum": ["no"]}})}
        self.assertEqual(self.invoke(legacy).returncode, 0)
        modern = {**obj({"x": {"$ref": "#/$defs/a", "enum": ["no"]}}), "$defs": defs}
        self.assertIn("<stdin>#/properties/x/enum:", self.invoke(modern).stderr)

    def test_draft7_root_defs(self):
        # Draft-07 does not know $defs, but a pointer can select an entry of the root $defs.
        box = obj({"n": {"type": "integer"}})
        for defs, props, pointer in [
            ({"d": box}, {"x": {"$ref": "#/$defs/d/properties/n"}}, "/properties/x/$ref"),
            ({"d": 7}, {"x": {"$ref": "#/$defs/d"}}, "/$defs/d"),
            ({}, {"x": {"type": "object", "properties": {}, "$defs": {}}}, "/properties/x/$defs"),
        ]:
            with self.subTest(defs=defs, props=props):
                result = self.invoke({"$schema": DRAFT7, "$defs": defs, **obj(props)})
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
        self.assertEqual(self.invoke({"$schema": DRAFT7, "$defs": {"d": box, "unused": 7},
                                      **obj({"x": {"$ref": "#/$defs/d"}})}).returncode, 0)
        # Draft-07 ignores each sibling of a root $ref, so only the selected entry must be a schema.
        for ref, defs, code in [("#/definitions/T", 7, 0), ("#/$defs/T", {"T": box, "u": 7}, 0),
                                ("#/$defs/u", {"u": 7}, 1)]:
            with self.subTest(ref=ref, defs=defs):
                result = self.invoke({"$schema": DRAFT7, "$ref": ref, "definitions": {"T": box}, "$defs": defs})
                self.assertEqual(result.returncode, code, result.stderr)
        with self.temporary_directory() as directory:
            resource = Path(directory).resolve() / "defs.json"
            uri = "https://example.test/defs.json"
            for defs, entry, pointer in [
                ({"N": {"type": "string"}, "U": {"$id": "urn:nested"}}, obj({}), "/$defs/U/$id"),
                ({"N": {"type": "string"}}, {"$ref": "#/definitions/T", "definitions": {"T": box},
                                             "$defs": {"R": {"$id": "urn:r"}}}, "/$defs/R/$id"),
            ]:
                with self.subTest(defs=defs, entry=entry):
                    resource.write_text(json.dumps({"$defs": defs}))
                    result = self.invoke({"$schema": DRAFT7, **entry}, "--resource", uri, resource)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn("#" + pointer + ":", result.stderr)
            # Only the root $defs holds definitions, so a nested $defs stays an unknown keyword.
            resource.write_text(json.dumps({"$defs": {"N": {"type": "string"}},
                                            "definitions": {"U": {"$defs": {"z": {"$id": "urn:z"}}}}}))
            result = self.invoke({"$schema": DRAFT7, **obj({"x": {"$ref": uri + "#/$defs/N"}})},
                                 "--resource", uri, resource)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_draft7_refs_never_fall_back_to_neighboring_files(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            leaf = work / "live.json"
            leaf.write_text(json.dumps(obj({})))
            root = work / "download.json"
            args = [self.exe, root, "-o", "model.hpp", "--depfile", "model.d"]
            schema = {"$schema": DRAFT7, "$id": "https://example.test/other/entry", "definitions": {
                "d": {"type": "string"}, "unused": {"$ref": "live.json"}}, **obj({"x": {"$ref": "#/definitions/d"}})}
            root.write_text(json.dumps(schema))
            subprocess.run(args, cwd=work, capture_output=True, check=True, timeout=30)
            outputs = [work / "model.hpp", work / "model.d"]
            before = [p.read_bytes() for p in outputs]
            self.assertNotIn(b"live.json", before[1])
            schema["properties"]["x"]["$ref"] = "live.json"
            root.write_text(json.dumps(schema))
            result = subprocess.run(args, cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 1)
            self.assertIn(str(root) + "#/properties/x/$ref:", result.stderr)
            self.assertEqual([p.read_bytes() for p in outputs], before)

    def test_registered_resources_and_output_dependencies(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            name, unused = work / "live schema.json", work / "unused.json"
            resource = {"definitions": {"D": {"type": "integer", "minimum": 3}}}
            name.write_text(json.dumps(resource))
            unused.write_text("{}")
            alias = name
            if os.name == "posix":
                alias = work / "alias.json"
                alias.symlink_to(name)
            args = ["--resource", "urn:fixture:d", alias, "--resource", "urn:fixture:unused", unused]
            schema = {"$schema": DRAFT7, **obj({"x": {"$ref": "urn:fixture:d#/definitions/D"}})}
            header, deps = work / "model.hpp", work / "model.d"
            out = ["-o", header, "--depfile", deps]
            ok = self.invoke(schema, *args, *out)
            self.assertEqual(ok.returncode, 0, ok.stderr)
            for path in (name, alias, unused):
                self.assertIn(path.as_posix().replace(" ", "\\ "), deps.read_text())
            before = [p.read_bytes() for p in (header, deps)]
            for extra, message in [({"$id": "urn:fixture:e"}, "metadata-loss"),
                                   (obj({"x": {"$ref": "urn:unknown#/definitions/D"}}), "urn:unknown")]:
                result = self.invoke({**schema, **extra}, *args, *out, "--warnings-as-errors")
                self.assertEqual(result.returncode, 1)
                self.assertIn(message, result.stderr)
                self.assertEqual([p.read_bytes() for p in (header, deps)], before)
            for destination in (["-o", unused], ["-o", header, "--depfile", name]):
                result = self.invoke(schema, *args, *destination)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("replace an input", result.stderr)
            self.assertEqual(json.loads(name.read_text()), resource)
            self.assertEqual(unused.read_text(), "{}")
            if os.name == "posix":
                stamp = work / "model.stamp"
                os.link(name, stamp)
                result = self.invoke(schema, *args, *out, "--cmake-stamp", stamp)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("replace an input", result.stderr)
                self.assertEqual([p.read_bytes() for p in (header, deps)], before)

    def test_registered_identity_conflicts_and_dialects(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            a, b = work / "a.json", work / "b.json"
            a.write_text(json.dumps({"$id": "urn:canonical"}))
            b.write_text("{}")
            schema = {"$schema": DRAFT7, **obj({})}
            for left, right in [(("urn:a", a), ("urn:a", a)),
                                (("urn:a", a), ("urn:canonical", b))]:
                for first, second in [(left, right), (right, left)]:
                    result = self.invoke(schema, "--resource", *first, "--resource", *second)
                    self.assertEqual(result.returncode, 1, result.stderr)
                    self.assertEqual(result.stdout, "")
            for uri in ("relative", "urn:test#anchor", "urn:%zz"):
                result = self.invoke(schema, "--resource", uri, a)
                self.assertNotEqual(result.returncode, 0)
            for entry, opts, doc in [
                ({**schema, "$id": "urn:canonical"}, [], {}),
                (obj({}), [], {}),
                (openapi("3.1.1", {}), ["--input=openapi"], {}),
                (schema, [], {"$schema": "https://json-schema.org/draft/2020-12/schema"}),
                (schema, [], openapi("3.1.1", {})),
            ]:
                b.write_text(json.dumps(doc))
                result = self.invoke(entry, *opts, "--resource", "urn:canonical", b)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
            b.write_text("{")
            self.assertIn(str(b) + "#:", self.invoke(schema, "--resource", "urn:b", b).stderr)

    def test_resource_aliases_and_cycles(self):
        with self.temporary_directory() as directory:
            path = Path(directory).resolve()
            mid, leaf = path / "mid.json", path / "leaf.json"
            mid.write_text(json.dumps({"definitions": {"D": {"$ref": "leaf#/definitions/D"}}}))
            leaf.write_text(json.dumps({"definitions": {"D": {"type": "boolean"}}}))
            args = ["--resource", "https://a/base", mid, "--resource", "https://b/base", mid,
                    "--resource", "https://a/leaf", leaf]
            def invoke(uri):
                return self.invoke({"$schema": DRAFT7, **obj({"x": {"$ref": uri + "#/definitions/D"}})}, *args)
            self.assertEqual(invoke("https://a/base").returncode, 0)
            self.assertIn("unregistered draft-07 resource URI: https://b/leaf", invoke("https://b/base").stderr)
            mid.write_text(json.dumps({"$id": "https://a/base", "definitions": {"D": {"$ref": "leaf#/definitions/D"}}}))
            self.assertEqual(invoke("https://b/base").returncode, 0)
            leaf.write_text(json.dumps({"definitions": {"D": {"$ref": "https://b/base#/definitions/D"}}}))
            cycle = invoke("https://a/base")
            self.assertEqual(cycle.returncode, 1)
            self.assertIn(str(leaf) + "#/definitions/D/$ref: cyclic", cycle.stderr)

    def test_kind_union_resource_aliases(self):
        # One file under two URIs resolves its relative reference to two leaves, so each URI has its own kinds.
        with self.temporary_directory() as directory:
            path = Path(directory).resolve()
            mid, leaf_a, leaf_b = path / "mid.json", path / "leaf_a.json", path / "leaf_b.json"
            mid.write_text(json.dumps({"definitions": {"U": {"anyOf": [{"$ref": "leaf.json#/definitions/X"},
                                                                       {"type": "string"}]}}}))
            leaf_a.write_text(json.dumps({"definitions": {"X": {"type": "integer"}}}))
            leaf_b.write_text(json.dumps({"definitions": {"X": {"type": ["integer", "null"]}}}))
            args = ["--resource", "https://a/mid.json", mid, "--resource", "https://b/mid.json", mid,
                    "--resource", "https://a/leaf.json", leaf_a, "--resource", "https://b/leaf.json", leaf_b]
            x = {"anyOf": [{"$ref": "https://a/mid.json#/definitions/U"}, {"type": "null"}]}
            y = {"anyOf": [{"$ref": "https://b/mid.json#/definitions/U"}, {"type": "null"}]}
            result = self.invoke({"$schema": DRAFT7, **obj({"x": x, "y": y})}, *args)
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertIn("<stdin>#/properties/y/anyOf/0: expected an alternative that rejects null", result.stderr)

    def test_resource_ids_only_in_schema_positions(self):
        with self.temporary_directory() as directory:
            path = Path(directory).resolve() / "data.json"
            schema = {"$schema": DRAFT7, **obj({})}
            doc = {"properties": {"$id": {"default": {"$id": "urn:fixture"}}},
                   "definitions": {"D": {"$ref": "#/definitions/future", "$id": "urn:fixture"}}}
            path.write_text(json.dumps(doc))
            self.assertEqual(self.invoke(schema, "--resource", "urn:fixture", path).returncode, 0)
            doc["definitions"]["D"] = {"allOf": [{"items": [{"$id": "urn:fixture"}]}]}
            path.write_text(json.dumps(doc))
            result = self.invoke(schema, "--resource", "urn:fixture", path)
            self.assertEqual(result.returncode, 1)
            self.assertIn(str(path) + "#/definitions/D/allOf/0/items/0/$id:", result.stderr)

    def test_resource_uri_resolution(self):
        with self.temporary_directory() as directory:
            leaf = Path(directory) / "leaf.json"
            leaf.write_text(json.dumps({"definitions": {"D": {"type": "boolean"}}}))
            for ref, target in [(".././g", "http://a/b/g"), ("../../../g", "http://a/g"),
                                ("?y", "http://a/b/c/d;p?y"), ("//g/p", "http://g/p"),
                                ("/./g//h/../", "http://a/g//"), ("g?y/../x", "http://a/b/c/g?y/../x"),
                                ("%2e/g", "http://a/b/c/%2e/g"), ("g/.", "http://a/b/c/g/")]:
                with self.subTest(ref=ref):
                    schema = {"$schema": DRAFT7, "$id": "http://a/b/c/d;p?q",
                              **obj({"x": {"$ref": ref + "#/definitions/D"}})}
                    result = self.invoke(schema, "--resource", target, leaf)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    del schema["$id"]
                    self.assertEqual(self.invoke(schema, "--resource", target, leaf).returncode, 1)

    def test_draft7_dialect_specific_formats_are_annotation_only(self):
        for fmt, default in [("email", "test(comment)@example.org"), ("hostname", "3.example")]:
            with self.subTest(fmt=fmt):
                schema = {"$schema": DRAFT7, **obj({"x": {"type": "string", "format": fmt, "default": default}})}
                plain = self.invoke(schema)
                self.assertEqual(plain.returncode, 0, plain.stderr)
                self.assertEqual(plain.stderr, "")
                self.assertIn(f'::yyjson::format("{fmt}")', plain.stdout)
                asserted = self.invoke(schema, "--formats=assertion")
                self.assertEqual(asserted.returncode, 1)
                self.assertIn("<stdin>#/properties/x/format:", asserted.stderr)
                self.assertNotIn("/default:", asserted.stderr)
                self.assertEqual(asserted.stdout, "")

    def test_draft7_type_diagnostic_points_into_source(self):
        for schema, pointer in [({}, ""), (obj({"a\nb": {"minimum": 1}}), "/properties/a\nb"),
                                ({"type": "array"}, "/type")]:
            with self.subTest(schema=schema):
                result = self.invoke({"$schema": DRAFT7, **schema})
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertEqual(result.stdout, "")

    def test_draft7_object_boundaries(self):
        box = {"type": "object", "properties": {"n": {"type": "integer"}}}
        for properties, definitions, pointer in [
            ({"x": {**box, "default": {}}}, {}, "/properties/x/default"),
            ({"x": {"$ref": "#/definitions/D"}}, {"D": {**box, "default": {}}}, "/definitions/D/default"),
            ({"x": {**box, "dependentRequired": {"n": ["n"]}}}, {}, "/properties/x/dependentRequired"),
            ({"x": {**box, "dependencies": {}}}, {}, "/properties/x/dependencies"),
            ({"x": {**box, "definitions": {}}}, {}, "/properties/x/definitions"),
            ({"x": {**box, "$id": "urn:nested"}}, {}, "/properties/x/$id"),
            ({"x": {**box, "additionalProperties": 1}}, {}, "/properties/x/additionalProperties"),
            ({"x": {**box, "required": ["m"]}}, {}, "/properties/x/required"),
            ({"x": {"properties": {}}}, {}, "/properties/x"),
            ({"x": {"$ref": "#/definitions/D/properties/n"}}, {"D": box}, "/properties/x/$ref"),
            ({"x": {"$ref": "#/definitions/A"}}, {
                "A": {"type": "object", "properties": {"b": {"$ref": "#/definitions/B"}}},
                "B": {"type": "object", "properties": {"a": {"$ref": "#/definitions/A"}}, "required": ["a"]}},
             "/definitions/B/properties/a/$ref"),
            ({"x": {**box, "properties": {"y": {"type": "object", "properties": {"z": {"$ref": "#"}}}}}}, {},
             "/properties/x/properties/y/properties/z/$ref"),
        ]:
            with self.subTest(properties=properties, definitions=definitions):
                schema = {"$schema": DRAFT7, "definitions": definitions, **obj(properties)}
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ":", result.stderr)
                self.assertEqual(result.stdout, "")

        def nest(levels):
            node = {"type": "string"}
            for _ in range(levels):
                node = {"type": "object", "properties": {"x": node}}
            return {"$schema": DRAFT7, **node}
        self.assertEqual(self.invoke(nest(100)).returncode, 0)
        deep = self.invoke(nest(101))
        self.assertEqual(deep.returncode, 1)
        self.assertIn("schema nesting exceeds 100 levels", deep.stderr)
        chain = {f"D{i}": {"type": "object", "properties": {"x": {"$ref": f"#/definitions/D{i + 1}"}}}
                 for i in range(101)}
        chain["D101"] = {"type": "object"}
        result = self.invoke({"$schema": DRAFT7, "definitions": chain, **obj({"x": {"$ref": "#/definitions/D0"}})})
        self.assertEqual(result.returncode, 1)
        self.assertIn("schema nesting exceeds 100 levels", result.stderr)

        # A struct reused deeper than its first use must still fit the limit, whatever the key order.
        sub = {"type": "object", "properties": {"s": {"type": "string"}}}
        for levels, code in ((98, 0), (99, 1)):
            deep = {"$ref": "#/definitions/Sub"}
            for _ in range(levels):
                deep = {"type": "object", "properties": {"x": deep}}
            for shallow in ("a", "z"):
                with self.subTest(levels=levels, shallow=shallow):
                    result = self.invoke({"$schema": DRAFT7, "definitions": {"Sub": sub},
                                          **obj({shallow: {"$ref": "#/definitions/Sub"}, "b": deep})})
                    self.assertEqual(result.returncode, code, result.stderr)
                    if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        steps = {"D0": sub, **{f"D{i}": {"type": "object", "properties": {"x": {"$ref": f"#/definitions/D{i - 1}"}}}
                               for i in range(1, 201)}}
        result = self.invoke({"$schema": DRAFT7, "definitions": steps,
                              **obj({f"p{k}": {"$ref": f"#/definitions/D{k * 50}"} for k in range(1, 5)})})
        self.assertEqual(result.returncode, 1)
        self.assertIn("schema nesting exceeds 100 levels", result.stderr)

        # References in sibling fields do not form one chain, even past 100 of them.
        refs = {f"r{i}": {"$ref": "#/definitions/D"} for i in range(60)}
        inner = {"type": "object", "properties": {f"s{i}": {"$ref": "#/definitions/D"} for i in range(60)}}
        result = self.invoke({"$schema": DRAFT7, "definitions": {"D": box}, **obj({**refs, "inner": inner})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.count("struct D\n"), 1)

    def test_draft7_object_resource_locations(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            resource = work / "shapes.json"
            uri = "https://example.test/shapes.json"
            for definitions, pointer in [
                ({"D": {"type": "object", "properties": {"n": {"type": "integer"}}, "default": {}}},
                 "/definitions/D/default"),
                ({"D": {"type": "object", "properties": {"y": {"$ref": "#/definitions/E"}}},
                  "E": {"type": "object", "properties": {"z": {"$ref": "#/definitions/D"}}, "required": ["z"]}},
                 "/definitions/E/properties/z/$ref"),
                ({"D": {"type": "object", "properties": {"y": {"$ref": "#/definitions/missing"}}}},
                 "/definitions/D/properties/y/$ref"),
                ({"D": {"type": "array", "items": {}, "default": ["a"]}}, "/definitions/D/default"),
            ]:
                with self.subTest(definitions=definitions):
                    resource.write_text(json.dumps({"$schema": DRAFT7, "definitions": definitions}))
                    result = self.invoke({"$schema": DRAFT7, **obj({"x": {"$ref": uri + "#/definitions/D"}})},
                                         "--resource", uri, resource)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(str(resource) + "#" + pointer + ":", result.stderr)
                    self.assertEqual(result.stdout, "")

    def languages(self, properties, local):
        """Yield (document, options, prefix of a pointer, reference prefix) for each input language."""
        refs = {"draft7": "#/definitions/", "2020-12": "#/$defs/", "3.0.3": "#/components/schemas/",
                "3.1.1": "#/components/schemas/"}
        for name, prefix in refs.items():
            props = properties(prefix)
            defs = local(prefix)
            if name == "draft7":
                yield name, {"$schema": DRAFT7, "definitions": defs, **obj(props)}, [], ""
            elif name == "2020-12":
                yield name, {"$schema": DIALECT, "$defs": defs, **obj(props)}, [], ""
            else:
                yield name, openapi(name, {**defs, "Root": obj(props)}), ["--input=openapi"], \
                    "/components/schemas/Root"

    def test_array_boundaries(self):
        string = {"type": "string"}
        for array, pointer in [
            ({"type": "array", "items": [string]}, "/items"), ({"type": "array", "items": False}, "/items"),
            ({"type": "array", "items": {"type": "number", "format": "double"}}, "/items/format"),
            ({"type": "array", "items": {"minimum": 1}}, "/items"),
            ({"type": "array", "items": {"anyOf": [string]}}, "/items"),
            ({"type": "array", "items": {}, "default": ["a"]}, "/default"),
            ({"type": "array", "items": string, "enum": [["a"]]}, "/enum"),
            ({"type": "array", "items": string, "contains": string}, "/contains"),
            ({"type": "array", "items": string, "prefixItems": [string]}, "/prefixItems"),
            ({"type": "array", "items": string, "additionalItems": False}, "/additionalItems"),
            ({"type": "array", "items": string, "minItems": -1}, "/minItems"),
            ({"type": "array", "items": string, "minItems": 0.1}, "/minItems"),
            ({"type": "array", "items": string, "maxItems": 2**32}, "/maxItems"),
            ({"type": "array", "items": string, "minItems": 2, "maxItems": 1}, "/maxItems"),
            ({"type": "array", "items": {"type": "array", "items": {}, "default": ["a"]}}, "/items/default"),
            ({"type": "array", "items": string, "uniqueItems": "yes"}, "/uniqueItems"),
            ({"type": "array", "items": {"type": "array", "items": string, "uniqueItems": 1}}, "/items/uniqueItems"),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": array}, lambda _: {}):
                with self.subTest(array=array, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ":", result.stderr)
                    self.assertEqual(result.stdout, "")
        for language, document, options, base in self.languages(
                lambda ref: {"x": {"type": "array", "items": {"$ref": ref + "S"}}}, lambda _: {}):
            with self.subTest(missing=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + base + "/properties/x/items/$ref:", result.stderr)
        for language, document, options, _ in self.languages(
                lambda ref: {"i": {"type": "array", "items": {"type": "integer", "minimum": 0, "maximum": 9}},
                             "s": {"type": "array", "items": string, "minItems": 1, "maxItems": 2},
                             "r": {"type": "array", "items": {"$ref": ref + "S"}}},
                lambda _: {"S": obj({"n": {"type": "integer", "minimum": 0, "maximum": 9}})}):
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("#include <vector>", result.stdout)
                self.assertIn("::std::vector<::std::int64_t>", result.stdout)
                self.assertIn("::std::vector<::std::string>", result.stdout)

    def test_implicit_items(self):
        def documents(items):
            arr = {"type": "array", **items}
            return self.languages(lambda ref: {
                "a": arr, "inner": {"type": "array", "items": arr}, "m": dictionary(arr),
                "pat": {"type": "object", "patternProperties": {"^a": arr}, "additionalProperties": False},
                "maybe": {**arr, "type": ["array", "null"]}, "v": {"oneOf": [arr, {"type": "string"}]},
                "n": {"anyOf": [arr, {"type": "null"}]},
                **({"named": {"$ref": ref + "A"}} if ref != "#/$defs/" else {})},
                lambda ref: {"A": arr} if ref != "#/$defs/" else {})

        for (language, omitted, options, _), (_, explicit, _, _) in zip(documents({}), documents({"items": True})):
            if language == "3.0.3":
                continue
            for model in ("read", "write"):
                with self.subTest(language=language, model=model):
                    args = [*options, "--model=" + model]
                    a, b = [self.invoke(doc, *args) for doc in (omitted, explicit)]
                    self.assertEqual((a.returncode, b.returncode), (0, 0), (a.stderr, b.stderr))
                    self.assertEqual((a.stdout, a.stderr), (b.stdout, b.stderr))
                    self.assertIn("::std::vector<::yyjson::value>", a.stdout)

        for array, key in [({"contains": {}}, "contains"), ({"prefixItems": [{}]}, "prefixItems"),
                           ({"unevaluatedItems": False}, "unevaluatedItems"), ({"items": None}, "items"),
                           ({"minItems": 2, "maxItems": 1}, "maxItems"), ({"uniqueItems": 0}, "uniqueItems"),
                           ({"default": [1]}, "default"), ({"type": ["array", "object"]}, "type")]:
            result = self.invoke(obj({"x": {"type": "array", **array}}))
            self.assertEqual(result.returncode, 1)
            self.assertIn("<stdin>#/properties/x/" + key + ":", result.stderr)
            self.assertEqual(result.stdout, "")
        for doc, options, pointer in [
                (openapi("3.0.3", {"A": {"type": "array"}}), ["--input=openapi"], "/components/schemas/A/items"),
                ({"$schema": DRAFT7, **obj({"x": {"type": "array", "additionalItems": False}})}, [],
                 "/properties/x/additionalItems"),
                (obj({"x": {"allOf": [{"type": "array"}], "unevaluatedItems": False}}), [], "/properties/x"),
                *[({"$schema": uri, **obj({"x": {"type": "array"}})}, [], "/$schema") for uri in
                  ("http://json-schema.org/draft-06/schema#", "https://json-schema.org/draft/2019-09/schema")]]:
            result = self.invoke(doc, *options)
            self.assertEqual(result.returncode, 1)
            self.assertIn("<stdin>#" + pointer, result.stderr)
            self.assertEqual(result.stdout, "")

    def test_implicit_items_external_reference(self):
        with self.temporary_directory() as directory:
            entry, target = (Path(directory) / name for name in ("entry.json", "other.json"))
            entry.write_text(json.dumps(obj({"x": {"$ref": "other.json#/$defs/A"}})))
            for model in ("read", "write"):
                results = []
                for items in ({}, {"items": True}):
                    target.write_text(json.dumps({"$defs": {"A": {"type": "array", **items}}}))
                    r = subprocess.run([self.exe, entry, "--model=" + model], capture_output=True, text=True, timeout=30)
                    self.assertEqual(r.returncode, 0, r.stderr)
                    results.append((r.stdout, r.stderr))
                self.assertEqual(*results)
                self.assertIn("::std::vector<::yyjson::value>", results[0][0])

    def test_implicit_items_oneof(self):
        for api in (False, True):
            for kind in ("array", ["null", "array"]):
                narrow = obj({"x": {"type": "array", "items": {"type": "integer"}}}, "x")
                pointer = ("/components/schemas/Root" if api else "") + "/oneOf"
                for model in ("read", "write"):
                    outputs = []
                    for items, wide in [({"items": True}, True), ({}, True),
                                        ({"items": {"type": "integer", "minimum": 0, "maximum": 9}}, False)]:
                        union = {"oneOf": [narrow, obj({"x": {"type": kind, **items}}, "x")]}
                        doc = openapi("3.1.1", {"Root": union}) if api else union
                        opts = (["--input=openapi"] if api else []) + ["--model=" + model]
                        r = self.invoke(doc, *opts)
                        self.assertEqual(r.returncode, 0, r.stderr)
                        self.assertTrue(has_diagnostic(r.stderr, "<stdin>", pointer + "/0/properties/x/items/type",
                                                       "rejects-valid", "read"))
                        self.assertEqual(len(r.stderr.splitlines()), 3 if wide else 1, r.stderr)
                        for category, op in (("accepts-invalid", "read"), ("output-unchecked", "write")):
                            self.assertEqual(has_diagnostic(r.stderr, "<stdin>", pointer, category, op), wide)
                            if wide:
                                err = self.invoke(doc, *opts, "--warnings-as-errors=" + category)
                                self.assertEqual(err.returncode, 1)
                                self.assertTrue(has_diagnostic(err.stderr, "<stdin>", pointer, category, op, "error"))
                        if wide:
                            outputs.append((r.stdout, r.stderr))
                    self.assertEqual(*outputs)

    def test_unique_items(self):
        string = {"type": "string"}
        unique = lambda items, flag=True: {"type": "array", "items": items, "uniqueItems": flag}
        for language, document, options, _ in self.languages(
                lambda _: {"u": unique(string), "f": unique(string, False), "d": dictionary(unique(string)),
                           "g": unique(unique(string))}, lambda _: {}):
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, "")
                self.assertIn("::yyjson::unique_items", result.stdout)
                self.assertEqual(result.stdout.count("::yyjson::unique_items"), 4, result.stdout)
                self.assertIn("::yyjson::items(::yyjson::unique_items)", result.stdout)
                self.assertIn("::yyjson::additional_properties(::yyjson::unique_items)", result.stdout)
        for language, document, options, _ in self.languages(
                lambda _: {}, lambda _: {"U": unique(string, "yes")}):
            with self.subTest(unused=language):
                result = self.invoke(document, *options)
                if language == "draft7":
                    # draft-07 reads only the definitions that a reference reaches.
                    self.assertEqual(result.returncode, 0, result.stderr)
                    continue
                prefix = "/$defs/" if language == "2020-12" else "/components/schemas/"
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + prefix + "U/uniqueItems: expected a boolean", result.stderr)

    def test_string_length_boundaries(self):
        string = {"type": "string"}
        bound = "expected an integer from 0 to 4294967295"
        for schema, pointer, message in [
            ({**string, "minLength": -1}, "/minLength", bound),
            ({**string, "minLength": 0.5}, "/minLength", bound),
            ({**string, "minLength": "2"}, "/minLength", bound),
            ({**string, "maxLength": 2**32}, "/maxLength", bound),
            ({**string, "minLength": 2, "maxLength": 1}, "/maxLength", "empty string length interval"),
            ({"type": "integer", "minLength": 1}, "/minLength", "unsupported keyword"),
            ({**string, "enum": ["a", "b"], "minLength": 2}, "/enum", "no enum value satisfies the length bounds"),
            ({**string, "enum": ["ab"], "maxLength": 1}, "/enum", "no enum value satisfies the length bounds"),
            ({"type": "array", "items": {**string, "minLength": 3, "maxLength": 2}}, "/items/maxLength",
             "empty string length interval"),
            (dictionary({**string, "maxLength": -1}), "/additionalProperties/maxLength", bound),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        for language, document, options, _ in self.languages(
                lambda _: {}, lambda _: {"U": {**string, "minLength": "2"}}):
            with self.subTest(unused=language):
                result = self.invoke(document, *options)
                if language == "draft7":
                    # draft-07 reads only the definitions that a reference reaches.
                    self.assertEqual(result.returncode, 0, result.stderr)
                    continue
                prefix = "/$defs/" if language == "2020-12" else "/components/schemas/"
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + prefix + "U/minLength: " + bound, result.stderr)
        for language, document, options, base in self.languages(
                lambda ref: {"x": {"$ref": ref + "S", "minLength": 2}}, lambda _: {"S": obj({})}):
            with self.subTest(sibling=language):
                result = self.invoke(document, *options)
                if language in ("draft7", "3.0.3"):
                    self.assertEqual(result.returncode, 0, result.stderr)
                    continue
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + base + "/properties/x/minLength: unsupported keyword", result.stderr)
        for language, document, options, base in self.languages(
                lambda _: {"a": {"type": "array", "items": {**string, "minLength": 1}},
                           "m": dictionary({**string, "maxLength": 2.0}),
                           "s": {**string, "minLength": 2, "default": "x"},
                           "n": {**string, "enum": ["a", "bb"], "minLength": 0, "maxLength": 1}}, lambda _: {}):
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::items(::yyjson::min_length(1))", result.stdout)
                self.assertIn("::yyjson::additional_properties(::yyjson::max_length(2))", result.stdout)
                self.assertIn("::yyjson::min_length(0), ::yyjson::max_length(1)", result.stdout)
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", base + "/properties/s/default",
                                               "schema-quality", "schema"))

    def test_string_const(self):
        string = {"type": "string"}
        null = {"type": "null"}
        text = "expected a string without a NUL character"
        for schema, pointer, message in [
            ({**string, "const": "a", "enum": ["a"]}, "/const", "const with enum is not supported"),
            ({**string, "const": "a", "format": "date"}, "/const", "const with format is not supported"),
            ({**string, "const": "a", "pattern": "a"}, "/const", "const with pattern is not supported"),
            ({**string, "const": 1}, "/const", text),
            ({**string, "const": None}, "/const", text),
            ({**string, "const": "a\u0000"}, "/const", text),
            ({"type": ["string", "null"], "const": None}, "/const", text),
            ({**string, "const": "abc", "maxLength": 2}, "/const", "the constant does not satisfy the length bounds"),
            ({"type": ["string", "null"], "const": "", "minLength": 1}, "/const",
             "the constant does not satisfy the length bounds"),
            ({"anyOf": [string, null], "const": "a"}, "/const", "unsupported keyword"),
            ({"type": "array", "items": {**string, "const": "a", "enum": ["a"]}}, "/items/const",
             "const with enum is not supported"),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3" and (isinstance(schema.get("type"), list) or "anyOf" in schema):
                    continue
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    # OpenAPI 3.0 has no const.
                    expected = "unsupported keyword" if language == "3.0.3" else message
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + expected, result.stderr)
                    self.assertEqual(result.stdout, "")
        for language, document, options, base in self.languages(
                lambda ref: {"x": {"$ref": ref + "W", "const": "a"}}, lambda _: {"W": string}):
            with self.subTest(sibling=language):
                result = self.invoke(document, *options)
                if language in ("draft7", "3.0.3"):
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertNotIn("const_", result.stdout)
                    continue
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + base + "/properties/x/const: unsupported keyword", result.stderr)
        # The constant does not make a local string definition a named type.
        result = self.invoke({"$schema": DIALECT, "$defs": {"W": {**string, "const": "a"}},
                              **obj({"x": {"$ref": "#/$defs/W"}})})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/$defs/W: expected an object schema", result.stderr)
        for language, document, options, base in self.languages(
                lambda _: {"s": {**string, "const": "a"}, "n": {"type": ["string", "null"], "const": "a"},
                           "u": {"anyOf": [{**string, "const": "a"}, null]},
                           "e": {"anyOf": [null, {**string, "const": "abc", "maxLength": 2}]},
                           "i": {"type": "array", "items": {**string, "const": "a"}},
                           "m": dictionary({**string, "const": "a"}), "d": {**string, "const": "a", "default": "b"}},
                lambda _: {}):
            if language == "3.0.3":
                continue
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                for line in ('::yyjson::field("s", ::yyjson::const_("a"))',
                             '::yyjson::nullable<::std::string>> n{};', '::yyjson::field("n", ::yyjson::const_("a"))',
                             '::yyjson::field("u", ::yyjson::enum_("a", nullptr))',
                             '::yyjson::field("e", ::yyjson::max_length(2), ::yyjson::enum_("abc", nullptr))',
                             '::yyjson::field("i", ::yyjson::items(::yyjson::const_("a")))',
                             '::yyjson::field("m", ::yyjson::additional_properties(::yyjson::const_("a")))',
                             '::std::string d{"b"};', '::yyjson::field("d", ::yyjson::const_("a"), ::yyjson::default_)'):
                    self.assertIn(line, result.stdout)
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", base + "/properties/d/default",
                                               "schema-quality", "schema"))

    def test_number_const(self):
        integer, number, boolean = {"type": "integer"}, {"type": "number"}, {"type": "boolean"}
        null = {"type": "null"}
        whole = "expected a signed 64-bit integer"
        wholes = "expected signed 64-bit integers or a null allowed by the type"
        kept = "expected a number that a double keeps as written"
        kepts = "expected numbers that a double keeps as written or a null allowed by the type"
        for schema, pointer, message in [
            ({**integer, "const": 1, "enum": [1]}, "/const", "const with enum is not supported"),
            ({**integer, "enum": [1, 1.0]}, "/enum", "duplicate value"),
            ({**number, "enum": [1, 1.0]}, "/enum", "duplicate value"),
            ({**number, "enum": [0, -0.0]}, "/enum", "duplicate value"),
            ({**boolean, "enum": [True, True]}, "/enum", "duplicate value"),
            ({**integer, "enum": [1, "a"]}, "/enum", wholes),
            ({**integer, "enum": [1, True]}, "/enum", wholes),
            ({**integer, "enum": [1.5]}, "/enum", wholes),
            ({**integer, "enum": [None]}, "/enum", wholes),
            ({**integer, "const": 1.5}, "/const", whole),
            ({**integer, "const": 2**63}, "/const", whole),
            ({**integer, "const": -(2**63) - 1}, "/const", whole),
            ({**integer, "const": True}, "/const", whole),
            ({"type": ["integer", "null"], "const": None}, "/const", whole),
            ({**number, "const": 9007199254740993}, "/const", kept),
            ({**number, "const": 2**60}, "/const", kept),
            ({**number, "const": -9223372036854776000}, "/const", kept),
            ({**number, "const": -(2**63)}, "/const", kept),
            ({**number, "const": "1"}, "/const", kept),
            ({**number, "enum": [1, 9007199254740993]}, "/enum", kepts),
            ({**boolean, "enum": [0]}, "/enum", "expected booleans or a null allowed by the type"),
            ({**boolean, "const": 1}, "/const", "expected a boolean"),
            ({**integer, "const": 1, "minimum": 2}, "/const", "the constant does not satisfy the bounds"),
            ({**number, "const": 0.5, "exclusiveMaximum": 0.5}, "/const", "the constant does not satisfy the bounds"),
            ({**integer, "enum": [1, 2], "maximum": 0}, "/enum", "no enum value satisfies the bounds"),
            ({"type": "array", "items": {**number, "const": 2**60}}, "/items/const", kept),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3" and isinstance(schema.get("type"), list):
                    continue
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    # OpenAPI 3.0 has no const.
                    expected = "unsupported keyword" if language == "3.0.3" and "const" in pointer else message
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + expected, result.stderr)
                    self.assertEqual(result.stdout, "")
        for language, document, options, base in self.languages(
                lambda _: {"i": {**integer, "const": 2}, "e": {**integer, "enum": [1, -(2**63)]},
                           "r": {**number, "const": 2.5}, "w": {**number, "enum": [1, 2.5, 1e20]},
                           "f": {**boolean, "const": True}, "n": {"type": ["integer", "null"], "const": 1},
                           "u": {"anyOf": [{**integer, "const": 1}, null]},
                           "b": {**integer, "enum": [1, 7], "minimum": 5},
                           "d": {**integer, "const": 1, "default": 2}, "big": {**integer, "enum": [2**63 - 1]}},
                lambda _: {}):
            if language == "3.0.3":
                continue
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                for line in ('::yyjson::field("i", ::yyjson::const_(2))',
                             '::yyjson::field("e", ::yyjson::enum_(1, (-9223372036854775807LL - 1)))',
                             '::yyjson::field("r", ::yyjson::const_(2.5))',
                             '::yyjson::field("w", ::yyjson::enum_(1, 2.5, 1e+20))',
                             '::yyjson::field("f", ::yyjson::const_(true))',
                             '::yyjson::nullable<::std::int64_t>> n{};', '::yyjson::field("n", ::yyjson::const_(1))',
                             '::yyjson::field("u", ::yyjson::enum_(1, nullptr))',
                             '::yyjson::field("b", ::yyjson::minimum(5), ::yyjson::enum_(1, 7))',
                             '::std::int64_t d{2};', '::yyjson::field("d", ::yyjson::const_(1), ::yyjson::default_)'):
                    self.assertIn(line, result.stdout)
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", base + "/properties/d/default",
                                               "schema-quality", "schema"))
                # A value list keeps every integer inside std::int64_t, so the read rejects no valid value.
                self.assertFalse(has_diagnostic(result.stderr, "<stdin>", base + "/properties/i/type",
                                                "rejects-valid", "read"))

    def test_string_pattern_boundaries(self):
        string = {"type": "string"}
        unknown = "cannot check the default against this pattern"
        for schema, pointer, message in [
            ({**string, "pattern": 1}, "/pattern", "expected a regular expression"),
            ({**string, "pattern": "a\u0000b"}, "/pattern", "a pattern cannot hold a NUL character"),
            ({**string, "enum": ["a"], "pattern": "a"}, "/enum", "enum with pattern is not supported"),
            ({"type": "integer", "pattern": "a"}, "/pattern", "unsupported keyword"),
            ({**string, "pattern": "(?=a)", "default": "a"}, "/pattern", unknown),
            ({"type": "array", "items": {**string, "pattern": "(?=a)", "default": "a"}}, "/items/pattern", unknown),
            (dictionary({**string, "pattern": "(?=a)", "default": "a"}), "/additionalProperties/pattern", unknown),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        # An unknown match changes nothing that the generator decides, so it stops nothing.
        for prop, quality in [
            ({**string, "pattern": "(?=a)"}, False),
            ({**string, "pattern": "(?=a)", "minLength": 2, "default": "a"}, True),
            ({**string, "pattern": "(?=a)", "format": "ipv4", "default": "a"}, True),
            ({"type": ["string", "null"], "pattern": "(?=a)", "default": None}, False),
        ]:
            with self.subTest(accepted=prop):
                result = self.invoke(obj({"x": prop}), "--formats=assertion")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(r'::yyjson::pattern("(\077=a)")', result.stdout)
                self.assertEqual(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default", "schema-quality",
                                                "schema"), quality)
        for language, document, options, base in self.languages(
                lambda _: {"a": {"type": "array", "items": {**string, "pattern": "^a"}},
                           "m": dictionary({**string, "pattern": "^m"}),
                           "q": {**string, "pattern": '"\\d?', "default": '"0'}}, lambda _: {}):
            with self.subTest(accepted=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::items(::yyjson::pattern(\"^a\"))", result.stdout)
                self.assertIn("::yyjson::additional_properties(::yyjson::pattern(\"^m\"))", result.stdout)
                self.assertIn(r'::yyjson::pattern("\042\134d\077")', result.stdout)
                self.assertNotIn("schema-quality", result.stderr)

    def test_no_pattern(self):
        string = {"type": "string"}
        usage = subprocess.run([self.exe, "--help"], capture_output=True, text=True, timeout=30)
        self.assertIn("  --no-pattern ", usage.stdout)
        stop = "--no-pattern removes a pattern that can tell alternatives 0 and 1 apart"

        def alternative(regex, kind=None):
            properties = {"s": {**string, "pattern": regex}}
            if kind is not None:
                properties["kind"] = {**string, "enum": [kind]}
            return obj(properties, *properties)
        for schema, pointer in [
            ({"oneOf": [alternative("^a"), alternative("b$")]}, "/oneOf/0/properties/s/pattern"),
            ({"oneOf": [obj({"s": string}, "s"), alternative("^a")]}, "/oneOf/1/properties/s/pattern"),
            ({"$defs": {"P": alternative("^a")}, "oneOf": [{"$ref": "#/$defs/P"}, obj({"s": string}, "s")]},
             "/$defs/P/properties/s/pattern"),
            (openapi("3.1.1", {"P": {"oneOf": [alternative("^a"), obj({"t": string}, "t")]},
                               "Root": {"oneOf": [obj({"u": {"$ref": "#/components/schemas/P"}}, "u"),
                                                  obj({"u": obj({"s": string}, "s")}, "u")]}}),
             "/components/schemas/P/oneOf/0/properties/s/pattern"),
            ({"oneOf": [obj({"s": {"type": "array", "items": {**string, "pattern": "^a"}}}, "s"),
                        obj({"s": {"type": "array", "items": string}}, "s")]}, "/oneOf/0/properties/s/items/pattern"),
        ]:
            with self.subTest(schema=schema):
                options = ["--input=openapi"] if "openapi" in schema else []
                self.assertEqual(self.invoke(schema, *options).returncode, 0)
                result = self.invoke(schema, *options, "--no-pattern")
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + stop, result.stderr)
                self.assertEqual(result.stdout, "")
        separated = {"oneOf": [alternative("^a", "x"), alternative("^b", "y")]}
        result = self.invoke(separated, "--no-pattern")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("::yyjson::pattern", result.stdout)
        for operation, category in (("read", "accepts-invalid"), ("write", "output-unchecked")):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/oneOf/1/properties/s/pattern", category,
                                           operation))
        # Numbers separate the alternatives by value, and 1 is the same JSON value as 1.0.
        for other, code in [(2.0, 0), (1.0, 1), (True, 0)]:
            with self.subTest(number=other):
                tagged = obj({"s": {**string, "pattern": "^a"}, "kind": {"type": "integer", "enum": [1]}}, "kind")
                kind = {"type": "boolean" if other is True else "number", "const": other}
                result = self.invoke({"oneOf": [tagged, obj({"kind": kind}, "kind")]}, "--no-pattern")
                self.assertEqual(result.returncode, code, result.stderr)
        # Without a pattern, an unknown match decides nothing, and only a known violation is a schema-quality.
        for prop, quality in [
            ({**string, "pattern": "^a{10001}$", "default": "b"}, False),
            ({**string, "pattern": "^a{10001}$", "minLength": 2, "default": "b"}, True),
            ({**string, "pattern": "(?=a)", "default": "b"}, False),
            ({**string, "pattern": "^a", "default": "b"}, True),
        ]:
            with self.subTest(dropped=prop):
                result = self.invoke(obj({"x": prop}), "--no-pattern")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertNotIn("::yyjson::pattern", result.stdout)
                self.assertEqual(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default", "schema-quality",
                                                "schema"), quality)
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/pattern", "accepts-invalid",
                                               "read"))
        result = self.invoke(obj({"x": {"type": "array", "items": {**string, "pattern": "^a", "default": "b"}}}),
                             "--no-pattern")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/items/default", "schema-quality",
                                       "schema"))
        result = self.invoke(obj({"x": {**string, "pattern": "^a{10001}$", "default": "b"}}))
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/x/pattern: cannot check the default against this pattern", result.stderr)

    def test_external_scalar_pattern(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            (work / "leaf.json").write_text(json.dumps(
                {"$defs": {"Code": {"type": "string", "pattern": "^[A-Z]+$", "default": "ab"}}}))
            ref = {"$ref": "leaf.json#/$defs/Code"}
            (work / "root.json").write_text(json.dumps({"$schema": DIALECT, **obj({"a": ref, "b": ref}, "a")}))
            result = subprocess.run([self.exe, "root.json"], cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("::yyjson::pattern(\"^[A-Z]+$\")", result.stdout)
            self.assertTrue(has_diagnostic(result.stderr, str(work / "leaf.json"), "/$defs/Code/default",
                                           "schema-quality", "schema"))

    def test_long_literals(self):
        piece = 1024
        string = {"type": "string"}
        unit = 'é"\\?\n7'
        key = "-" * 1100 + "k"
        example = 'q"\\' * 500
        texts = {
            **{f"d{k}": "a" * k + unit * 300 for k in range(4)},
            "title": "T" * 2000 + "é",
            "pattern": "^(?:" + "|".join(f"w{i}" for i in range(400)) + ")$",
            "default": '7"' * 600,
            "enum": "é" * 300 + "z",
            "key": key,
            "bare": "b" * piece,
            "split": "b" * (piece + 1),
            "bare-escapes": "é" * (piece // 8),
            "split-escapes": "é" * (piece // 8 + 1),
            "nul": "a\0b",
            "nul-default": "x\0y",
            "long-nul": "p" * 1100 + "\0q",
        }
        schema = obj({
            **{name: {**string, "description": texts[name]} for name in ("d0", "d1", "d2", "d3")},
            "t": {**string, "title": texts["title"], "pattern": texts["pattern"]},
            "f": {**string, "default": texts["default"]},
            "g": {**string, "examples": [example]},
            "e": {**string, "enum": ["s", texts["enum"]]},
            key: string,
            **{name: {**string, "description": texts[name]}
               for name in ("bare", "split", "bare-escapes", "split-escapes", "nul", "long-nul")},
            "z": {**string, "default": texts["nul-default"]},
        })
        schema["dependentRequired"] = {key: ["g"]}
        result = self.invoke(schema, "--root-name", "Root")
        self.assertEqual(result.returncode, 0, result.stderr)
        body = r'"((?:[^"\\\n]|\\[0-7]{3})*)"'
        groups = []
        for m in re.finditer(r'(?:(::std::string(?:_view)?)\()?(' + body + r'(?:\n {8}' + body + r')*)(?:, (\d+)\))?',
                             result.stdout):
            pieces = re.findall(body, m[2])
            data = b"".join(re.sub(rb"\\([0-7]{3})", lambda o: bytes([int(o[1], 8)]), p.encode()) for p in pieces)
            groups.append((pieces, data, m[1] if m[5] else None, m[5]))
        for pieces, data, wrapper, size in groups:
            with self.subTest(text=data[:40]):
                self.assertTrue(all(len(p) <= piece for p in pieces), [len(p) for p in pieces])
                if len(pieces) > 1:
                    self.assertIsNotNone(wrapper)
        for name, text in texts.items():
            with self.subTest(name=name):
                matches = [g for g in groups if g[1] == text.encode()]
                self.assertTrue(matches)
                for pieces, data, wrapper, size in matches:
                    long = sum(map(len, pieces)) > piece
                    self.assertEqual(wrapper is not None, long or "\0" in text)
                    self.assertEqual(len(pieces) > 1, long)
                    if wrapper:
                        self.assertEqual(int(size), len(data))
                        self.assertEqual(wrapper, "::std::string" if "default" in name else "::std::string_view")
        self.assertTrue(any(data.startswith(b"{") and json.loads(data).get("examples") == [example]
                            for _, data, _, _ in groups))

    def test_draft7_array_elements_follow_draft7_rules(self):
        for items, options, message in [
            ({"type": ["string", "integer"]}, [], "/items/type: expected one draft-07 type name, or one and null"),
            ({"type": "string", "format": "email"}, ["--formats=assertion"],
             "/items/format: unsupported asserted draft-07 format"),
        ]:
            with self.subTest(items=items):
                result = self.invoke({"$schema": DRAFT7, **obj({"x": {"type": "array", "items": items}})}, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/properties/x" + message, result.stderr)

    def test_array_element_references(self):
        # A tree closes through an indirect element even when the array itself is required.
        tree = self.invoke({"$schema": DIALECT, **obj({"children": {"type": "array", "items": {"$ref": "#"}}},
                                                      "children")})
        self.assertEqual(tree.returncode, 0, tree.stderr)
        self.assertIn("::std::vector<::yyjson::indirect<", tree.stdout)
        union = {"oneOf": [obj({"list": {"type": "array", "items": {"$ref": "#"}}}, "list"), obj({})]}
        result = self.invoke({"$schema": DIALECT, **union})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/oneOf/0/properties/list/items/$ref: unsupported recursive reference",
                      result.stderr)
        # OpenAPI 3.0 ignores the siblings of $ref, also inside items.
        document = openapi("3.0.3", {"S": {"type": "string"}, "Root": obj(
            {"x": {"type": "array", "items": {"$ref": "#/components/schemas/S", "minLength": 1}}})})
        self.assertEqual(self.invoke(document, "--input=openapi").returncode, 0)

        array = {"type": "array", "items": {"$ref": "#/definitions/A"}}
        for definitions, pointer in [
            ({"A": array}, "/definitions/A/items/$ref"),
            ({"A": {"type": "array", "items": {"$ref": "#/definitions/B"}},
              "B": {"type": "array", "items": {"$ref": "#/definitions/A"}}}, "/definitions/B/items/$ref"),
        ]:
            with self.subTest(definitions=definitions):
                result = self.invoke({"$schema": DRAFT7, "definitions": definitions,
                                      **obj({"x": {"$ref": "#/definitions/A"}})})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": unsupported recursive reference", result.stderr.splitlines())
                self.assertEqual(result.stdout, "")
        with self.temporary_directory() as directory:
            resource = Path(directory) / "shapes.json"
            uri = "https://example.test/shapes.json"
            resource.write_text(json.dumps({"$schema": DRAFT7, "definitions": {
                "L": {"type": "array", "items": {"$ref": "#/definitions/V"}}, "V": {"type": "integer"}}}))
            result = self.invoke({"$schema": DRAFT7, "definitions": {"V": {"type": "string"}},
                                  **obj({"x": {"$ref": uri + "#/definitions/L"}, "v": {"$ref": "#/definitions/V"}})},
                                 "--resource", uri, resource)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("::std::vector<::std::int64_t>", result.stdout)

    def test_array_element_metadata(self):
        element = {"type": "string", "enum": ["a"], "title": "T", "description": "D", "examples": ["a"], "default": "b"}
        result = self.invoke(obj({"x": {"type": "array", "title": "X", "items": element},
                                  "y": {"type": "array", "items": {"type": "array", "title": "Inner",
                                                                   "items": {"type": "boolean"}}}}))
        self.assertEqual(result.returncode, 0, result.stderr)
        for pointer in ("/properties/x/items/" + key for key in ("title", "description", "examples", "default")):
            for operation in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", operation), pointer)
        for operation in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/y/items/title", "metadata-loss",
                                           operation))
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/items/default", "schema-quality",
                                       "schema"))
        self.assertNotIn("/properties/x/title", result.stderr)
        self.assertIn('"X"', result.stdout)

        # A draft-07 element expands the scalar definition, while OpenAPI names the component.
        for language, document, options, _ in self.languages(
                lambda ref: {"x": {"type": "array", "items": {"$ref": ref + "V"}}},
                lambda _: {"V": {"type": "string", "title": "V"}}):
            if language == "2020-12":
                continue
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                if language != "draft7":
                    self.assertNotIn("metadata-loss", result.stderr)
                    continue
                for operation in ("schema-read", "schema-write"):
                    self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/definitions/V/title", "metadata-loss",
                                                   operation))

    def test_map_boundaries(self):
        string = {"type": "string"}
        for schema, pointer, message in [
            (dictionary(1), "/additionalProperties", "expected a boolean or a schema"),
            (dictionary("x"), "/additionalProperties", "expected a boolean or a schema"),
            (dictionary({"not": string}), "/additionalProperties", ""),
            (dictionary({"anyOf": [string]}), "/additionalProperties", ""),
            (dictionary({"type": "number", "multipleOf": 2}), "/additionalProperties/multipleOf", ""),
            (dictionary(string, default={"a": "b"}), "/default", "nonempty map defaults are not supported"),
            (dictionary(default={"a": 1}), "/default", "nonempty map defaults are not supported"),
            (dictionary(string, propertyNames={"maxLength": 3}), "/propertyNames", ""),
            (dictionary(dictionary(string, default={"a": "b"})), "/additionalProperties/default",
             "nonempty map defaults are not supported"),
            (dictionary(dictionary(1)), "/additionalProperties/additionalProperties", ""),
            (dictionary({"type": "array", "items": string, "uniqueItems": 1}), "/additionalProperties/uniqueItems",
             "expected a boolean"),
            ({"type": "object", "properties": {"a": string}, "additionalProperties": 1}, "/additionalProperties",
             "expected a boolean or a schema"),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        for language, document, options, base in self.languages(
                lambda ref: {"x": dictionary({"$ref": ref + "S"})}, lambda _: {}):
            with self.subTest(missing=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + base + "/properties/x/additionalProperties/$ref:", result.stderr)

    def test_pattern_maps(self):
        string = {"type": "string"}
        unsupported = "unsupported keyword"
        keyed = {"pattern": "^k"}
        for schema, pointer, message in [
            (pattern_map(string, propertyNames=keyed), "/patternProperties", unsupported),
            (pattern_map(False), "/patternProperties", unsupported),
            (dictionary(string, propertyNames={**string, **keyed}), "/propertyNames", unsupported),
            (dictionary(False, propertyNames=keyed), "/propertyNames", unsupported),
            (dictionary(string, propertyNames=keyed, properties={"k": string}), "/propertyNames", unsupported),
            (dictionary(string, propertyNames={"pattern": 1}), "/propertyNames", unsupported),
            (pattern_map(string, "a\u0000"), "/patternProperties", "a pattern cannot hold a NUL character"),
            (dictionary(string, propertyNames={"pattern": "a\u0000"}), "/propertyNames/pattern",
             "a pattern cannot hold a NUL character"),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3" and message == unsupported:
                    continue
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        # An unused definition is checked too.
        result = self.invoke({"$schema": DIALECT, "$defs": {"D": pattern_map(string, "a\u0000")}, **obj({})})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/$defs/D/patternProperties: a pattern cannot hold a NUL character", result.stderr)
        # OpenAPI 3.0 has neither keyword.
        for schema, pointer in [(pattern_map(string), "/patternProperties"),
                                (dictionary(string, propertyNames=keyed), "/propertyNames")]:
            with self.subTest(openapi30=pointer):
                result = self.invoke(openapi("3.0.3", {"Root": obj({"x": schema})}), "--input=openapi")
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/components/schemas/Root/properties/x" + pointer +
                              ": not an OpenAPI 3.0 keyword", result.stderr)
        # The validator of the acceptance tests reads an empty key of patternProperties as no pattern.
        for regex, text in [("^(?=a)", r'"^(\077=a)"'), ("", '""')]:
            with self.subTest(regex=regex):
                result = self.invoke(obj({"x": pattern_map(string, regex)}))
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::property_names(::yyjson::pattern(" + text + "))", result.stdout)
        # Without the key patterns, only the keys can tell these maps apart.
        result = self.invoke({"oneOf": [pattern_map(string, "^a"), pattern_map(string, "^b")]}, "--no-pattern")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/oneOf/0/patternProperties/^a: --no-pattern removes a pattern that can tell "
                      "alternatives 0 and 1 apart", result.stderr)
        result = self.invoke({"$schema": DRAFT7, **pattern_map(string), "type": ["object", "null"]})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("expected a draft-07 object schema", result.stderr)
        # Only a schema position takes the map form. These tables keep their meaning.
        with self.temporary_directory() as directory:
            path = Path(directory).resolve() / "data.json"
            path.write_text(json.dumps({"dependencies": {"type": "object", "additionalProperties": False,
                                                         "patternProperties": {"^a": {"$id": "urn:other"}}}}))
            result = self.invoke({"$schema": DRAFT7, **obj({})}, "--resource", "urn:fixture", path)
            self.assertEqual(result.returncode, 0, result.stderr)
        union = {"oneOf": [{"$ref": "#/components/schemas/A"}],
                 "discriminator": {"propertyName": "t", "mapping": {"type": "object", "propertyNames": keyed}}}
        result = self.invoke(openapi("3.1.1", {"A": obj({"t": string}), "Root": union}), "--input=openapi")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/components/schemas/Root/discriminator/mapping/propertyNames: expected a string",
                      result.stderr)

    def test_pattern_objects(self):
        string = {"type": "string"}
        unsupported = "unsupported keyword"

        def patterns(table, **keys):
            return {"type": "object", "patternProperties": table, **keys}

        def many(count):
            return patterns({f"^p{i}$": string for i in range(count)})

        for schema, pointer, message in [
            (many(65), "/patternProperties",
             "more than 64 patterns need more than the 64 fields of yyjson::pattern_properties"),
            (patterns({"^a": string, "a\u0000": string}), "/patternProperties", "a pattern cannot hold a NUL character"),
            (patterns({"^a": string, "^b": False}), "/patternProperties", unsupported),
            (patterns({}), "/patternProperties", unsupported),
            (patterns({"^a": string}, propertyNames={"pattern": "^k"}), "/patternProperties", unsupported),
        ]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3":
                    continue
                with self.subTest(schema=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        result = self.invoke(openapi("3.0.3", {"Root": obj({"x": patterns({"^a": string, "^b": string})})}),
                             "--input=openapi")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/components/schemas/Root/properties/x/patternProperties: not an OpenAPI 3.0 keyword",
                      result.stderr)
        # Each shape below is neither a key-pattern map nor a universal map, so it becomes a pattern object.
        for schema in [many(64), {**pattern_map(string), "patternProperties": {"^a": string, "^b": string}},
                       {**pattern_map(string), "additionalProperties": True},
                       {k: v for k, v in pattern_map(string).items() if k != "additionalProperties"},
                       dictionary(string, patternProperties={"^a": string})]:
            for language, document, options, _ in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3":
                    continue
                with self.subTest(accepted=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("::yyjson::pattern_properties(", result.stdout)
        self.assertIn(" pattern64{};", self.invoke(obj({"x": many(64)})).stdout)

        # A key that every pattern takes makes the plain map of the pattern value.
        plain = self.invoke(obj({"x": dictionary(string)}))
        self.assertEqual(plain.returncode, 0, plain.stderr)
        for schema in [patterns({".*": string}), patterns({"": string}), patterns({".*": string}, additionalProperties=True),
                       patterns({".*": string}, additionalProperties={}),
                       patterns({".*": string}, additionalProperties={"type": "integer"}),
                       patterns({".*": string}, additionalProperties={"properties": {"title": string}})]:
            with self.subTest(universal=schema):
                result = self.invoke(obj({"x": schema}))
                self.assertEqual((result.returncode, result.stdout, result.stderr), (0, plain.stdout, ""))
        result = self.invoke(obj({"x": patterns({".*": string}, additionalProperties={"$comment": "c"})}))
        self.assertEqual((result.returncode, result.stdout), (0, plain.stdout), result.stderr)
        for operation in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/additionalProperties",
                                           "metadata-loss", operation))
        self.assertEqual(len(result.stderr.splitlines()), 2, result.stderr)

        # The nullable pattern object is a field type of draft-07, and never its root.
        nullable = patterns({"^a": string, "^b": string}, type=["object", "null"])
        result = self.invoke({"$schema": DRAFT7, **nullable})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("expected a draft-07 object schema", result.stderr)
        result = self.invoke({"$schema": DRAFT7, "definitions": {"N": nullable}, "$ref": "#/definitions/N"})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("expected a draft-07 object schema", result.stderr)
        result = self.invoke({"$schema": DRAFT7, "definitions": {"N": nullable}, **obj({"n": {"$ref": "#/definitions/N"}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("std::optional<::yyjson::nullable<::N>> n", result.stdout)

        # A definition that only a pattern value reaches is a type of the header.
        defs = {"$schema": DIALECT, "$defs": {"D": obj({"n": {"type": "integer"}})}}
        result = self.invoke({**defs, **obj({"x": patterns({"^a": {"$ref": "#/$defs/D"}})})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct D", result.stdout)

        # Every pattern value is checked, also where no type reaches it.
        bad = {"type": "integer", "minimum": "bad"}
        for document, pointer, message in [
            ({"$schema": DIALECT, "$defs": {"U": patterns({"^a": string, "^b": bad})}, **obj({})},
             "/$defs/U/patternProperties/^b/minimum", "expected a number"),
            (obj({"x": patterns({"^a": bad}, additionalProperties=False)}), "/properties/x/patternProperties/^a/minimum",
             "expected a signed 64-bit integer bound"),
            (obj({"x": patterns({".*": string}, additionalProperties=bad)}), "/properties/x/additionalProperties/minimum",
             "expected a number"),
        ]:
            for options in ([], ["--no-pattern"]):
                with self.subTest(pointer=pointer, options=options):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
        identified = {"$schema": DIALECT, "$id": "https://example.com/root.json"}
        for schema, options in [(patterns({".*": string}, additionalProperties={"$ref": "other.json"}), []),
                                (patterns({"^a": string}, additionalProperties={"$ref": "other.json"}), ["--no-pattern"])]:
            with self.subTest(identified=schema):
                result = self.invoke({**identified, **schema}, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/additionalProperties/$ref: references to other documents are not supported "
                              "beside a root $id", result.stderr)

        # Without the patterns, only the keys can tell these objects apart.
        closed = lambda key: patterns({"^" + key: string, key + "$": string}, additionalProperties=False)
        result = self.invoke({"oneOf": [closed("a"), closed("b")]}, "--no-pattern")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/oneOf/0/patternProperties/^a: --no-pattern removes a pattern that can tell "
                      "alternatives 0 and 1 apart", result.stderr)

        # The pattern values count toward the nesting limit.
        def nest(levels):
            node = string
            for _ in range(levels):
                node = patterns({"^x": node})
            return {"$schema": DIALECT, **node}
        self.expect_nesting(nest(100), 0)
        self.expect_nesting(nest(101), 1, "<stdin>#" + "/patternProperties/^x" * 101)

        # A member that the map drops sits at the level of its value, so it takes the limit of a map value.
        def array_nest(levels):
            node = string
            for _ in range(levels):
                node = {"type": "array", "items": node}
            return node
        for name, wrap in [("pattern", lambda v: patterns({"^a": v})),
                           ("additionalProperties", lambda v: patterns({".*": string}, additionalProperties=v))]:
            for levels, code in [(99, 0), (100, 1)]:
                with self.subTest(dropped=name, levels=levels):
                    self.expect_nesting({"$schema": DIALECT, **wrap(array_nest(levels))}, code,
                                        "<stdin>#/" + ("patternProperties/^a" if name == "pattern" else name)
                                        + "/items" * 100, "--no-pattern")

        # An annotation anywhere in the dropped additionalProperties is lost, also inside a union of constants.
        texts = {"type": "string", "oneOf": [{"const": "a"}, {"const": "b"}]}
        for ap, lost in [({"allOf": [{"title": "t"}]}, True),
                         ({**texts, "oneOf": [{"const": "a", "title": "A"}, {"const": "b"}]}, True),
                         ({"dependencies": {"k": {"default": 1}}}, True), (texts, False)]:
            with self.subTest(annotated=ap):
                result = self.invoke(obj({"x": patterns({".*": string}, additionalProperties=ap)}))
                self.assertEqual((result.returncode, result.stdout), (0, plain.stdout), result.stderr)
                self.assertEqual(len(result.stderr.splitlines()), 2 if lost else 0, result.stderr)

        # A definition that draft-07 copies into two uses reports each dropped member once.
        lossy = patterns({".*": string}, additionalProperties={"title": "t"})
        result = self.invoke({"$schema": DRAFT7, "definitions": {"M": lossy},
                              **obj({"a": {"$ref": "#/definitions/M"}, "b": {"$ref": "#/definitions/M"}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(result.stderr.splitlines()), 2, result.stderr)

        # A dropped member of the root is a nested schema, so it cannot hold a draft-07 $id with --resource.
        nested = {"$id": "urn:nested", "type": "string"}
        with self.temporary_directory() as directory:
            resource = Path(directory).resolve() / "r.json"
            resource.write_text("{}")
            for schema, pointer in [(patterns({".*": string}, additionalProperties=nested), "/additionalProperties"),
                                    (patterns({"^a": nested}), "/patternProperties/^a")]:
                with self.subTest(identified=pointer):
                    result = self.invoke({"$schema": DRAFT7, **schema}, "--resource", "urn:r", resource,
                                         "--no-pattern")
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + pointer + "/$id: nested draft-07 identifiers are not supported",
                                  result.stderr)

    def test_pattern_combos(self):
        string = {"type": "string"}

        def patterns(table, **keys):
            return {"type": "object", "patternProperties": table, **keys}

        # Named properties beside the patterns keep their own fields.
        combo = patterns({"^a": string, "^b": string}, properties={"a": string})
        for language, document, options, base in self.languages(lambda _: {"x": combo}, lambda _: {}):
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                if language == "3.0.3":
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x/patternProperties: not an OpenAPI 3.0 keyword",
                                  result.stderr)
                    continue
                self.assertEqual((result.returncode, result.stderr), (0, ""))
                self.assertIn("::std::optional<::std::string> a{};", result.stdout)
                self.assertIn('::yyjson::pattern_properties("^a")', result.stdout)

        # A required key needs a property schema, also where a pattern matches the key.
        for schema in [patterns({"^a": string}, required=["a"]),
                       patterns({"^a": string}, properties={"b": string}, required=["a"])]:
            for language, document, options, base in self.languages(lambda _: {"x": schema}, lambda _: {}):
                if language == "3.0.3":
                    continue
                with self.subTest(required=schema, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x/required: required key has no property schema",
                                  result.stderr)

        # In a closed object, each key of a dependency is a property or can match a pattern. A pattern outside the
        # common subset counts as a match, and an entry that requires no other key is dropped.
        closed = {"properties": {"a": string}, "additionalProperties": False}
        for pattern, dependencies, returncode in [
                ("^x", {"a": ["y"]}, 1), ("^x", {"y": ["a"]}, 1), ("^x", {"a": ["x1"]}, 0),
                ("^\\d+$", {"abc": ["a"]}, 1), ("^\\d+$", {"12": ["a"]}, 0), ("^\tx$", {"y": ["a"]}, 0),
                ("^x", {"y": []}, 0), ("^x", {"y": ["y"]}, 0), ("^[a]$", {"y": ["a"]}, 1),
                *((pattern, {"y": ["a"]}, 0) for pattern in ["^[:a]$", "^[.a]$", "^[=a]$", "^[]a]$", "^[^]x$"])]:
            with self.subTest(pattern=pattern, dependencies=dependencies):
                result = self.invoke(patterns({pattern: string}, **closed, dependentRequired=dependencies))
                self.assertEqual(result.returncode, returncode, result.stderr)
                if returncode:
                    self.assertIn("<stdin>#/dependentRequired: dependency names an undeclared key in a closed object",
                                  result.stderr)
        result = self.invoke(patterns({"^x": string}, properties={"a": string}, dependentRequired={"a": ["y"]}))
        self.assertEqual(result.returncode, 0, result.stderr)

        # Without the patterns, a dependency keeps the struct, and its keys go to the extra field.
        result = self.invoke(patterns({"^x": string}, additionalProperties=False, dependentRequired={"x1": ["x2"]}),
                             "--no-pattern")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::yyjson::dependent_required(\"x1\", {\"x2\"})", result.stdout)
        self.assertIn("::std::map<::std::string, ::yyjson::value> extra{};", result.stdout)

        # The bound of a pattern value can decide between alternatives that share a named property.
        number = {"properties": {"x": {"type": "number"}}, "required": ["x"]}
        bounded = {"type": "object", **number, "additionalProperties": {"type": "integer"}}
        other = {"type": "object", **number, "additionalProperties": False}
        result = self.invoke({"oneOf": [{**bounded, "patternProperties": {"^x$": {"type": "integer"}}}, other]})
        self.assertEqual(result.returncode, 0, result.stderr)
        for category, operation in [("accepts-invalid", "read"), ("output-unchecked", "write")]:
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/oneOf", category, operation), result.stderr)
        self.assertIn("if the integer at <stdin>#/oneOf/0/patternProperties/^x$ is outside std::int64_t",
                      result.stderr)
        result = self.invoke({"oneOf": [bounded, other]})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("<stdin>#/oneOf:", result.stderr)

        # The pattern limit counts the patterns only, and --no-pattern removes it.
        crowded = patterns({f"^p{i}$": string for i in range(65)}, properties={"a": string, "b": string})
        result = self.invoke(crowded)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/patternProperties: more than 64 patterns need more than the 64 fields of "
                      "yyjson::pattern_properties", result.stderr)
        result = self.invoke(crowded, "--no-pattern")
        self.assertEqual(result.returncode, 0, result.stderr)
        for category, operation in [("accepts-invalid", "read"), ("output-unchecked", "write")]:
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/patternProperties/^p64$", category, operation),
                            result.stderr)

        # The pattern fields and the field of the extra keys count toward the limit of C++20.
        wide = patterns({"^a": string, "^b": string}, properties={f"k{i}": string for i in range(98)})
        result = self.invoke(wide)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#: more than 100 fields require C++26 reflection", result.stderr)
        self.assertEqual(self.invoke(wide, "--cpp26").returncode, 0)
        self.assertEqual(self.invoke({**wide, "additionalProperties": False}).returncode, 0)

        # --no-pattern stops when the patterns were the only difference between alternatives.
        def alternative(key, pattern):
            return patterns({pattern: {"type": "integer"}}, properties={"k": key}, required=["k"],
                            additionalProperties=False)

        result = self.invoke({"oneOf": [alternative(string, "^x"), alternative(string, "^y")]}, "--no-pattern")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/oneOf/0/patternProperties/^x: --no-pattern removes a pattern that can tell "
                      "alternatives 0 and 1 apart", result.stderr)
        for first, second in [({"type": "string", "enum": ["a"]}, {"type": "string", "enum": ["b"]}),
                              (string, {"type": "integer"})]:
            with self.subTest(disjoint=second):
                result = self.invoke({"oneOf": [alternative(first, "^x"), alternative(second, "^y")]}, "--no-pattern")
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_string_property_names(self):
        # Every key is a string, so propertyNames {"type": "string"} adds nothing to any schema.
        string = {"type": "string"}
        names = {"propertyNames": string}
        same = [(dictionary(string, **names), dictionary(string)), ({**obj({"a": string}), **names}, obj({"a": string})),
                ({**pattern_map(string), **names}, pattern_map(string)), (names, {}),
                ({"type": "object", **names}, {"type": "object"})]
        given = self.languages(lambda _: {f"p{n}": s for n, (s, _) in enumerate(same)}, lambda _: {})
        plain = self.languages(lambda _: {f"p{n}": s for n, (_, s) in enumerate(same)}, lambda _: {})
        for (language, document, options, _), (_, oracle, _, _) in zip(given, plain):
            if language == "3.0.3":
                continue
            with self.subTest(language=language):
                result, without = self.invoke(document, *options), self.invoke(oracle, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, without.stderr)
                self.assertEqual(result.stdout, without.stdout)
        # An unknown name beside it is ignored with a warning. Any other rule stays unsupported.
        result = self.invoke(obj({"m": dictionary(string, propertyNames={**string, "x-q": 1})}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, self.invoke(obj({"m": dictionary(string)})).stdout)
        self.assertIn("<stdin>#/properties/m/propertyNames/x-q: warning [unknown-keyword] [schema]: ", result.stderr)
        for rule in [{"type": "integer"}, {"type": ["string"]}, {**string, "minLength": 1}, {**string, "pattern": "^k"},
                     {**string, "$ref": "#/$defs/S"}, {}, {"type": "string", "title": "key"}]:
            with self.subTest(rule=rule):
                result = self.invoke({"$defs": {"S": string}, **obj({"m": dictionary(string, propertyNames=rule)})})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/properties/m/propertyNames: unsupported keyword", result.stderr)
        result = subprocess.run([self.exe, "-"], input='{"type":"object","propertyNames":{"type":"string",'
                                '"type":"string"}}', capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/propertyNames/type: duplicate key", result.stderr)
        # An alternative of a union of string constants drops it too.
        union = lambda extra: obj({"p": {"oneOf": [{"const": "a", **extra}, {"const": "b"}]}})
        result = self.invoke(union({"propertyNames": {**string, "x-q": 1}}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, self.invoke(union({})).stdout)
        self.assertIn("<stdin>#/properties/p/oneOf/0/propertyNames/x-q: warning [unknown-keyword]", result.stderr)
        self.assertNotIn("metadata-loss", result.stderr)
        result = subprocess.run([self.exe, "-"], input='{"type":"object","properties":{"p":{"oneOf":[{"const":"a",'
                                '"propertyNames":{"type":"string","type":"string"}},{"const":"b"}]}}}',
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/p/oneOf/0/propertyNames/type: duplicate key", result.stderr)
        for rule in [True, {"type": "integer"}, {**string, "minLength": 1}]:
            with self.subTest(union=rule):
                result = self.invoke(union({"propertyNames": rule}))
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/properties/p/oneOf/0: expected an alternative", result.stderr)
        # Draft-07 and OpenAPI 3.0 ignore the keywords beside $ref. 2020-12 and OpenAPI 3.1 keep rejecting it.
        beside = {"propertyNames": {**string, "x-q": 1}}
        for language, document, options, base in self.languages(lambda ref: {"x": {"$ref": ref + "A", **beside}},
                                                                  lambda _: {"A": dictionary(string)}):
            with self.subTest(ref=language):
                result = self.invoke(document, *options, "--warnings-as-errors=unknown-keyword")
                if language in ("2020-12", "3.1.1"):
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn(f"<stdin>#{base}/properties/x/propertyNames: unsupported keyword", result.stderr)
                else:
                    self.assertEqual(result.returncode, 0, result.stderr)
        # A property named propertyNames keeps its name, and OpenAPI 3.0 has no propertyNames.
        result = self.invoke(obj({"propertyNames": string}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("propertyNames", result.stdout)
        result = self.invoke(openapi("3.0.3", {"Root": obj({"x": dictionary(string, **names)})}), "--input=openapi")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/components/schemas/Root/properties/x/propertyNames: not an OpenAPI 3.0 keyword",
                      result.stderr)

    def test_property_counts(self):
        string = {"type": "string"}
        box = {"type": "object", "properties": {"n": string}}
        both = lambda node: [{**node, key: n} for key, n in (("minProperties", 0), ("maxProperties", 4294967295),
                                                              ("minProperties", 1.0))]
        for language, document, options, _ in self.languages(
                lambda _: {"s": {**box, "minProperties": 1, "maxProperties": 1}, "m": dictionary(string, minProperties=0),
                           "a": {"type": "array", "items": dictionary(string, maxProperties=2)},
                           "e": {**box, "additionalProperties": dictionary(string, minProperties=1)},
                           "v": dictionary(dictionary(string, minProperties=3))},
                lambda _: {}):
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, "")
                for text in ("::yyjson::min_properties(1),\n    ::yyjson::max_properties(1)", "::yyjson::min_properties(0)",
                             "::yyjson::items(::yyjson::max_properties(2))",
                             "::yyjson::additional_properties(::yyjson::min_properties(1))",
                             "::yyjson::additional_properties(::yyjson::min_properties(3))"):
                    self.assertIn(text, result.stdout)
        result = self.invoke(obj({"u": {"type": ["object", "null"], "additionalProperties": string, "maxProperties": 3}}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::yyjson::max_properties(3)", result.stdout)
        for node, text in zip(both(box) + both(dictionary(string)), ["min_properties(0)", "max_properties(4294967295)",
                                                                     "min_properties(1)"] * 2):
            with self.subTest(root=node):
                for schema in ({"$schema": DRAFT7, **node}, {"$schema": DIALECT, **node}):
                    result = self.invoke(schema)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn(f"::yyjson::{text}", result.stdout)
        # min_properties(0) still makes the struct write each default.
        for dialect in (DRAFT7, DIALECT):
            result = self.invoke({"$schema": dialect, "type": "object", "minProperties": 0,
                                  "properties": {"n": {**string, "default": "x"}}})
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("::std::optional<::std::string> n{};", result.stdout)
            self.assertIn("/properties/n/default: warning [metadata-loss] [read]: a missing key must remain absent",
                          result.stderr)
        for value, message in ((-1, "expected an integer from 0 to 4294967295"),
                               (4294967296, "expected an integer from 0 to 4294967295"),
                               (1.5, "expected an integer from 0 to 4294967295"),
                               (True, "expected an integer from 0 to 4294967295"),
                               ("1", "expected an integer from 0 to 4294967295")):
            for key in ("minProperties", "maxProperties"):
                for node in ({**box, key: value}, dictionary(string, **{key: value})):
                    for language, document, options, base in self.languages(lambda _: {"x": node}, lambda _: {}):
                        with self.subTest(node=node, language=language):
                            result = self.invoke(document, *options)
                            self.assertEqual(result.returncode, 1, result.stdout)
                            self.assertIn(f"<stdin>#{base}/properties/x/{key}: {message}", result.stderr)
        for node in ({**box, "minProperties": 2, "maxProperties": 1}, dictionary({"type": "string"}, minProperties=2, maxProperties=1)):
            for language, document, options, base in self.languages(lambda _: {"x": node}, lambda _: {}):
                with self.subTest(interval=node, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn(f"<stdin>#{base}/properties/x/maxProperties: empty property count interval",
                                  result.stderr)
        # A bound outside a struct or a map has no field to hold it.
        for node, pointer in [({"properties": {"n": string}, "minProperties": 1}, ""),
                              ({"anyOf": [string, {"type": "integer"}], "minProperties": 1}, "/minProperties"),
                              ({"type": "string", "maxProperties": 1}, "/maxProperties")]:
            for language, document, options, base in self.languages(lambda _: {"x": node}, lambda _: {}):
                with self.subTest(outside=node, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn(f"<stdin>#{base}/properties/x{pointer}", result.stderr)
        # The alternatives of a property union need distinct JSON types, so the counts never tell two apart there.
        result = self.invoke(obj({"x": {"oneOf": [dictionary(string, maxProperties=1),
                                                  dictionary(string, minProperties=2)]}}))
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/x/oneOf/1: expected alternatives of distinct JSON types", result.stderr)
        # A root union of objects can differ only in the counts. The overlap checks ignore them and still warn.
        result = self.invoke({"$schema": DIALECT, "oneOf": [
            {**obj({"n": {"type": "integer"}}), "maxProperties": 1}, {"type": "object", "minProperties": 2}]})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::yyjson::max_properties(1)", result.stdout)
        self.assertIn("<stdin>#/oneOf: warning [accepts-invalid] [read]", result.stderr)
        result = self.invoke({"$schema": DIALECT, "oneOf": [
            {"type": "object", "properties": {"a": {"type": "string", "pattern": "^x"}}, "maxProperties": 1},
            {"type": "object", "properties": {"a": string, "b": string}, "minProperties": 2}]}, "--no-pattern")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/oneOf/0/properties/a/pattern: --no-pattern removes a pattern", result.stderr)
        result = self.invoke(obj({"x": {"anyOf": [dictionary(string), {"type": "null"}], "minProperties": 1}}))
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/x/minProperties: unsupported keyword", result.stderr)
        sibling = obj({"x": {"$ref": "#/$defs/B", "minProperties": 1}})
        result = self.invoke({**sibling, "$defs": {"B": box}})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/properties/x/minProperties: unsupported keyword", result.stderr)
        # OpenAPI 3.0 ignores each sibling of $ref.
        result = self.invoke(openapi("3.0.3", {"Root": obj({"x": {"$ref": "#/components/schemas/B", "maxProperties": 0}}),
                                               "B": box}), "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("max_properties", result.stdout)
        for bad in ({"type": "object", "minProperties": -1}, {"type": "object", "maxProperties": "1"}):
            with self.subTest(unused=bad):
                key = next(iter(set(bad) - {"type"}))
                result = self.invoke({**obj({}), "$defs": {"Bad": bad}})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn(f"<stdin>#/$defs/Bad/{key}: expected an integer from 0 to 4294967295", result.stderr)

    def test_map_types(self):
        string = {"type": "string"}
        digit = {"type": "integer", "minimum": 0, "maximum": 9}
        bounds = "::yyjson::minimum(0), ::yyjson::maximum(9)"
        for language, document, options, _ in self.languages(
                lambda ref: {"i": dictionary(digit), "u": dictionary(), "t": dictionary(True), "e": dictionary({}),
                             "r": dictionary({"$ref": ref + "S"}), "m": dictionary(dictionary(digit)),
                             "a": {"type": "array", "items": dictionary(digit)},
                             "v": dictionary({"type": "array", "items": string, "maxItems": 2}),
                             "o": {"type": "object", "properties": {"k": string}, "additionalProperties": digit},
                             "q": {"type": "object", "properties": {"k": string}, "additionalProperties": {}}},
                lambda _: {"S": obj({"n": digit}, "n")}):
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                out = result.stdout

                def field(type_name, name):
                    self.assertIn("    ::std::optional<" + type_name + "> " + name + "{};\n", out)

                field("::std::map<::std::string, ::std::int64_t>", "i")
                for name in "ute":
                    field("::std::map<::std::string, ::yyjson::value>", name)
                    self.assertNotIn('::yyjson::field("' + name + '"', out)
                field("::std::map<::std::string, ::S>", "r")
                field("::std::map<::std::string, ::std::map<::std::string, ::std::int64_t>>", "m")
                field("::std::vector<::std::map<::std::string, ::std::int64_t>>", "a")
                field("::std::map<::std::string, ::std::vector<::std::string>>", "v")
                self.assertIn('::yyjson::field("i", ::yyjson::additional_properties(' + bounds + "))", out)
                self.assertIn('::yyjson::field("m", ::yyjson::additional_properties(::yyjson::additional_properties('
                              + bounds + ")))", out)
                self.assertIn('::yyjson::field("a", ::yyjson::items(::yyjson::additional_properties(' + bounds + ")))",
                              out)
                self.assertIn('::yyjson::field("v", ::yyjson::additional_properties(::yyjson::max_items(2)))', out)
                self.assertNotIn("additional_properties()", out)
                opened = out.split("struct Root_o\n", 1)[1].split("\n};", 1)[0]
                self.assertIn("::std::map<::std::string, ::std::int64_t> extra{};", opened)
                self.assertIn('::yyjson::field("extra", ::yyjson::extra_keys, ::yyjson::additional_properties('
                              + bounds + "))", out)
                untyped = out.split("struct Root_q\n", 1)[1].split("\n};", 1)[0]
                self.assertIn("::std::map<::std::string, ::yyjson::value> extra{};", untyped)

        # A dictionary with a name becomes a transparent struct; draft-07 expands its definitions instead.
        named = dictionary(digit, title="D", description="Digits")
        for language, document, options in [
            ("2020-12", {"$schema": DIALECT, "$defs": {"D": named}, **dictionary({"$ref": "#/$defs/D"})}, []),
            ("3.0.3", openapi("3.0.3", {"D": named, "Root": dictionary({"$ref": "#/components/schemas/D"})}),
             ["--input=openapi"]),
            ("3.1.1", openapi("3.1.1", {"D": named, "Root": dictionary({"$ref": "#/components/schemas/D"})}),
             ["--input=openapi"]),
        ]:
            with self.subTest(named=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("struct D\n{\n    ::std::map<::std::string, ::std::int64_t> value{};\n};", result.stdout)
                self.assertIn("struct Root\n{\n    ::std::map<::std::string, ::D> value{};\n};", result.stdout)
                self.assertIn('::yyjson::transparent,\n    ::yyjson::field("value", ::yyjson::title("D"), '
                              '::yyjson::description("Digits"), ::yyjson::additional_properties(' + bounds + ")));",
                              result.stdout)
        result = self.invoke({"$schema": DRAFT7, "definitions": {"D": named}, **dictionary({"$ref": "#/definitions/D"})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct Root\n{\n    ::std::map<::std::string, ::std::map<::std::string, ::std::int64_t>> "
                      "value{};\n};", result.stdout)
        self.assertNotIn("struct D\n", result.stdout)

        # A nullable dictionary keeps null in its transparent member.
        nullable = "::yyjson::nullable<::std::map<::std::string, ::std::string>>"
        for language, document, options in [
            ("2020-12", {"$schema": DIALECT, "$defs": {"N": {**dictionary(string), "type": ["object", "null"]}},
                         **obj({"n": {"$ref": "#/$defs/N"}, "p": {**dictionary(string), "type": ["object", "null"]}},
                               "n")}, []),
            ("3.0.3", openapi("3.0.3", {"N": {**dictionary(string), "nullable": True}, "Root": obj(
                {"n": {"$ref": "#/components/schemas/N"}, "p": {**dictionary(string), "nullable": True}}, "n")}),
             ["--input=openapi"]),
        ]:
            with self.subTest(nullable=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("struct N\n{\n    " + nullable + " value{};\n};", result.stdout)
                self.assertIn("    ::N n{};\n", result.stdout)
                self.assertIn("    ::std::optional<" + nullable + "> p{};\n", result.stdout)

        # An inline dictionary alternative is transparent like a named one, and a nullable one stays rejected.
        for keyword in ("oneOf", "anyOf"):
            with self.subTest(union=keyword):
                result = self.invoke({"$schema": DIALECT, "$defs": {"D": dictionary(digit)},
                                      keyword: [dictionary(string), {"$ref": "#/$defs/D"}, obj({"a": string}, "a")]})
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("struct Root_0\n{\n    ::std::map<::std::string, ::std::string> value{};\n};",
                              result.stdout)
                self.assertIn("<::Root_0, ::D, ::Root_2>;", result.stdout)
                result = self.invoke({"$schema": DIALECT, keyword: [{**dictionary(string), "type": ["object", "null"]},
                                                                    obj({"a": string}, "a")]})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/" + keyword + "/0: expected an object alternative", result.stderr)

        # Dependencies without properties make an open struct, not a dictionary.
        for language, document, options in [
            ("2020-12", {"$schema": DIALECT, **dictionary(string, dependentRequired={"x": ["y"]})}, []),
            ("3.1.1", openapi("3.1.1", {"Root": dictionary(string, dependentRequired={"x": ["y"]})}),
             ["--input=openapi"]),
        ]:
            with self.subTest(dependencies=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("struct Root\n{\n    ::std::map<::std::string, ::std::string> extra{};\n};",
                              result.stdout)
                self.assertIn('::yyjson::dependent_required("x", {"y"})', result.stdout)
        result = self.invoke({"$schema": DIALECT, **dictionary(string, dependentRequired={})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct Root\n{\n    ::std::map<::std::string, ::std::string> value{};\n};", result.stdout)
        result = self.invoke({"$schema": DRAFT7, **dictionary(string)})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct Root\n{\n    ::std::map<::std::string, ::std::string> value{};\n};", result.stdout)
        for closed in (obj({}), {**dictionary(string), "required": ["a"]}):
            with self.subTest(closed=closed):
                result = self.invoke({"$schema": DIALECT, **obj({"x": closed})})
                self.assertNotIn("::std::map<::std::string, ::std::string> x", result.stdout)
        self.assertIn("required key has no property schema", result.stderr)

    def test_map_references(self):
        node = {"type": "object", "additionalProperties": {"$ref": "#/$defs/Node"}}
        result = self.invoke({"$schema": DIALECT, "$defs": {"Node": node}, "$ref": "#/$defs/Node"})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct Node\n{\n    ::std::map<::std::string, ::yyjson::indirect<::Node>> value{};\n};",
                      result.stdout)
        # A tree closes through an indirect value even when the dictionary itself is required.
        result = self.invoke({"$schema": DIALECT, **obj({"children": dictionary({"$ref": "#"})}, "children")})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("    ::std::map<::std::string, ::yyjson::indirect<::Root>> children{};\n", result.stdout)
        for document, pointer in [
            ({"oneOf": [obj({"m": dictionary({"$ref": "#"})}, "m"), obj({})]},
             "/oneOf/0/properties/m/additionalProperties/$ref"),
            ({"$defs": {"N": {**node, "type": ["object", "null"], "additionalProperties": {"$ref": "#/$defs/N"}}},
              **obj({"n": {"$ref": "#/$defs/N"}})}, "/$defs/N/additionalProperties/$ref"),
        ]:
            with self.subTest(pointer=pointer):
                result = self.invoke({"$schema": DIALECT, **document})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": unsupported recursive reference", result.stderr)

        mapped = dictionary({"$ref": "#/definitions/D"})
        for definitions, pointer in [
            ({"D": mapped}, "/definitions/D/additionalProperties/$ref"),
            ({"D": dictionary({"$ref": "#/definitions/A"}), "A": {"type": "array", "items": {"$ref": "#/definitions/D"}}},
             "/definitions/A/items/$ref"),
            ({"D": dictionary({"$ref": "#/definitions/S"}), "S": {"type": "object", "properties": {
                "d": {"$ref": "#/definitions/D"}}}}, "/definitions/S/properties/d/$ref"),
        ]:
            with self.subTest(definitions=definitions):
                first = next(iter(definitions))
                result = self.invoke({"$schema": DRAFT7, "definitions": definitions,
                                      **obj({"x": {"$ref": "#/definitions/" + first}})})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": unsupported recursive reference", result.stderr.splitlines())
                self.assertEqual(result.stdout, "")
        # Two values that use one dictionary definition are no cycle.
        result = self.invoke({"$schema": DRAFT7, "definitions": {"D": dictionary({"type": "string"})},
                              **obj({"x": dictionary({"$ref": "#/definitions/D"}),
                                     "y": {"type": "array", "items": {"$ref": "#/definitions/D"}}})})
        self.assertEqual(result.returncode, 0, result.stderr)

        # The value of an external dictionary resolves in its own document.
        with self.temporary_directory() as directory:
            resource = Path(directory) / "shapes.json"
            uri = "https://example.test/shapes.json"
            resource.write_text(json.dumps({"$schema": DRAFT7, "definitions": {
                "M": dictionary({"$ref": "#/definitions/V"}), "V": {"type": "integer"},
                "O": {"type": "object", "properties": {"k": {"type": "boolean"}},
                      "additionalProperties": {"$ref": "#/definitions/V"}}}}))
            result = self.invoke({"$schema": DRAFT7, "definitions": {"V": {"type": "string"}},
                                  **obj({"x": {"$ref": uri + "#/definitions/M"}, "o": {"$ref": uri + "#/definitions/O"},
                                         "v": {"$ref": "#/definitions/V"}})},
                                 "--resource", uri, resource)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("    ::std::optional<::std::map<::std::string, ::std::int64_t>> x{};\n", result.stdout)
            self.assertIn("::std::map<::std::string, ::std::int64_t> extra{};", result.stdout)

    def test_map_container_types(self):
        string = {"type": "string"}
        flag = {"type": "boolean"}
        digit = {"type": "integer", "minimum": 0, "maximum": 9}
        flat_bool = ("::std::flat_map<::std::string, bool, ::std::less<::std::string>, ::std::vector<::std::string>, "
                     "::std::deque<bool>>")
        for container, other in (("unordered_map", "flat_map"), ("flat_map", "unordered_map")):
            def m(value):
                if container == "flat_map" and value == "bool":
                    return flat_bool
                return "::std::" + container + "<::std::string, " + value + ">"

            for language, document, options, _ in self.languages(
                    lambda ref: {"i": dictionary(digit), "u": dictionary(), "m": dictionary(dictionary(digit)),
                                 "a": {"type": "array", "items": dictionary(digit)}, "r": dictionary({"$ref": ref + "S"}),
                                 "o": {"type": "object", "properties": {"k": string}, "additionalProperties": digit},
                                 "q": {"type": "object", "properties": {"k": string}},
                                 "b": dictionary(flag), "n": dictionary(dictionary(flag)),
                                 "x": {"type": "object", "properties": {"k": string}, "additionalProperties": flag},
                                 "l": dictionary({"type": "array", "items": flag})},
                    lambda _: {"S": obj({"n": digit}, "n")}):
                for model in ("read", "write"):
                    with self.subTest(container=container, language=language, model=model):
                        result = self.invoke(document, *options, "--model=" + model, "--map=std::" + container)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        out = result.stdout
                        for name, type_name in (("i", m("::std::int64_t")), ("u", m("::yyjson::value")),
                                                ("m", m(m("::std::int64_t"))),
                                                ("a", "::std::vector<" + m("::std::int64_t") + ">"),
                                                ("r", m("::S")), ("b", m("bool")), ("n", m(m("bool"))),
                                                ("l", m("::std::vector<bool>"))):
                            self.assertIn("    ::std::optional<" + type_name + "> " + name + "{};\n", out)
                        for struct, value in (("Root_o", "::std::int64_t"), ("Root_q", "::yyjson::value"),
                                              ("Root_x", "bool")):
                            body = out.split("struct " + struct + "\n", 1)[1].split("\n};", 1)[0]
                            self.assertIn("    " + m(value) + " extra{};", body)
                        self.assertNotIn("::std::map<", out)
                        self.assertNotIn("::std::" + other + "<", out)
                        if container == "unordered_map":
                            self.assertNotIn("::std::deque<", out)

            # Recursion, a named map, a nullable map and a map alternative are not draft-07 forms.
            node = {"type": "object", "additionalProperties": {"$ref": "#/$defs/Node"}}
            result = self.invoke({"$schema": DIALECT, "$defs": {"Node": node}, "$ref": "#/$defs/Node"},
                                 "--map=std::" + container)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("struct Node\n{\n    " + m("::yyjson::indirect<::Node>") + " value{};\n};", result.stdout)
            result = self.invoke({"$schema": DIALECT, **obj({"children": dictionary({"$ref": "#"})}, "children")},
                                 "--map=std::" + container)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("    " + m("::yyjson::indirect<::Root>") + " children{};\n", result.stdout)
            named = dictionary(flag, title="D")
            nullable = {**dictionary(string), "type": ["object", "null"]}
            components = {"D": named, "N": nullable,
                          "U": {"oneOf": [dictionary(digit), obj({"s": string}, "s")]},
                          "Root": obj({"d": {"$ref": "#/components/schemas/D"}, "n": {"$ref": "#/components/schemas/N"},
                                       "p": nullable, "u": {"$ref": "#/components/schemas/U"}}, "n")}
            for model in ("read", "write"):
                with self.subTest(container=container, components=model):
                    result = self.invoke(openapi("3.1.1", components), "--input=openapi", "--model=" + model,
                                         "--map=std::" + container)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    out = result.stdout
                    self.assertIn("struct D\n{\n    " + m("bool") + " value{};\n};", out)
                    self.assertIn("struct N\n{\n    ::yyjson::nullable<" + m("::std::string") + "> value{};\n};", out)
                    self.assertIn("    ::std::optional<::yyjson::nullable<" + m("::std::string") + ">> p{};\n", out)
                    self.assertIn("struct U_0\n{\n    " + m("::std::int64_t") + " value{};\n};", out)
                    self.assertNotIn("::std::map<", out)

        # draft-07 keeps rejecting the forms that it does not support, with each container.
        for document in ({"$schema": DRAFT7, "definitions": {"N": dictionary({"$ref": "#/definitions/N"})},
                          **obj({"n": {"$ref": "#/definitions/N"}})},):
            default = self.invoke(document)
            self.assertNotEqual(default.returncode, 0)
            for container in ("std::unordered_map", "std::flat_map"):
                with self.subTest(rejected=document, container=container):
                    result = self.invoke(document, "--map=" + container)
                    self.assertEqual((result.returncode, result.stdout, result.stderr),
                                     (default.returncode, "", default.stderr))

    def test_draft7_nullable_type_lists(self):
        string = {"type": "string"}
        box = {"type": ["null", "object"], "properties": {"n": {"type": "integer"}}}
        document = {"$schema": DRAFT7, "definitions": {"Box": box}, **obj({
            "s": {"type": ["string", "null"]}, "l": {"type": ["array", "null"], "items": {"type": ["null", "integer"]}},
            "p": {**dictionary(string), "type": ["object", "null"]}, "x": {"$ref": "#/definitions/Box"},
            "y": {"type": "array", "items": {"$ref": "#/definitions/Box"}}}, "s")}
        for container in ("map", "unordered_map", "flat_map"):
            with self.subTest(container=container):
                result = self.invoke(document, "--map=std::" + container)
                self.assertEqual(result.returncode, 0, result.stderr)
                out = result.stdout
                self.assertIn("    ::yyjson::nullable<::std::string> s{};\n", out)
                self.assertIn("    ::std::optional<::yyjson::nullable<::std::vector<::yyjson::nullable<::std::int64_t>>>> "
                              "l{};\n", out)
                self.assertIn("    ::std::optional<::yyjson::nullable<::std::" + container +
                              "<::std::string, ::std::string>>> p{};\n", out)
                self.assertIn("    ::std::optional<::yyjson::nullable<::Box>> x{};\n", out)
                self.assertIn("    ::std::optional<::std::vector<::yyjson::nullable<::Box>>> y{};\n", out)
                self.assertEqual(out.count("struct Box\n"), 1)

        box = {"type": "object", "properties": {"n": {"type": "integer"}}}
        listed = "expected one draft-07 type name, or one and null"
        for schema, pointer, message in [
                (obj({"x": {"type": ["string", "integer"]}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["null", "null"]}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["string", "string"]}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["string"]}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["string", "null", "integer"]}}), "/properties/x/type",
                 listed),
                (obj({"x": {"type": [1, "null"]}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["null", 1]}}), "/properties/x/type", listed),
                (obj({"x": {"type": [], "minItems": 1}}), "/properties/x/type", listed),
                (obj({"x": {"type": ["bogus", "null"]}}), "/properties/x/type",
                 "expected a scalar draft-07 property type"),
                ({"definitions": {"D": {"type": ["object", "string"]}}, **obj({"x": {"$ref": "#/definitions/D"}})},
                 "/definitions/D/type", listed),
                ({**box, "type": ["object", "null"]}, "/type", "expected a draft-07 object schema"),
                (obj({"x": {**box, "type": ["object", "null"], "default": {}}}), "/properties/x/default",
                 "object defaults are not supported"),
                (obj({"x": {"type": ["array", "null"], "items": {}, "default": ["a"]}}),
                 "/properties/x/default", "nonempty array defaults are not supported")]:
            with self.subTest(schema=schema):
                result = self.invoke({"$schema": DRAFT7, **schema})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")

    def nullable_union_document(self, keyword="anyOf", null_first=False):
        null = {"type": "null"}

        def union(x, **outer):
            return {keyword: [null, x] if null_first else [x, null], **outer}
        box = {"$ref": "#/$defs/Box"}
        definition = obj({"k": {"type": "boolean"}, "f": {"type": "boolean", "default": False}}, "k")
        return {"$schema": DIALECT, "$defs": {"Box": definition}, **obj({
            "s": union({"type": "string", "minLength": 1}, title="S", default=None),
            "n": union({"type": "integer", "minimum": 0}), "d": union({"type": "string"}, default="x"),
            "e": union({"type": "string", "enum": ["a", "b"]}), "box": union(box, title="B", default=None),
            "req": union(box), "inner": union(obj({"q": {"type": "string"}})),
            "list": union({"type": "array", "items": union({"type": "string"})}),
            "map": union(dictionary(union({"type": "integer"})), default={})}, "n", "req")}

    def test_nullable_unions(self):
        map_type = "::std::map<::std::string, ::yyjson::nullable<::std::int64_t>>"
        common = ["    ::std::optional<::yyjson::nullable<::std::string>> e{};\n",
                  "    ::std::optional<::yyjson::nullable<::Root_inner>> inner{};\n",
                  "    ::std::optional<::yyjson::nullable<::std::vector<::yyjson::nullable<::std::string>>>> list{};\n",
                  "    ::yyjson::nullable<::std::int64_t> n{};\n", "    ::yyjson::nullable<::Box> req{};\n"]
        read = ["    ::yyjson::nullable<::Box> box{};\n", "    ::yyjson::nullable<::std::string> d{\"x\"};\n",
                "    ::yyjson::nullable<" + map_type + "> map{" + map_type + "{}};\n",
                "    ::yyjson::nullable<::std::string> s{};\n", "    bool f{false};\n",
                '    ::yyjson::field("box", ::yyjson::title("B"), ::yyjson::default_),\n',
                '    ::yyjson::field("d", ::yyjson::default_),\n',
                '    ::yyjson::field("e", ::yyjson::enum_("a", "b", nullptr)),\n',
                '    ::yyjson::field("map", ::yyjson::default_),\n',
                '    ::yyjson::field("n", ::yyjson::minimum(0), ::yyjson::required),\n',
                '    ::yyjson::field("req", ::yyjson::required),\n',
                '    ::yyjson::field("s", ::yyjson::title("S"), ::yyjson::min_length(1), ::yyjson::default_));\n']
        write = ["    ::std::optional<::yyjson::nullable<::Box>> box{};\n",
                 "    ::std::optional<::yyjson::nullable<::std::string>> d{};\n",
                 "    ::std::optional<::yyjson::nullable<" + map_type + ">> map{};\n",
                 "    ::std::optional<::yyjson::nullable<::std::string>> s{};\n"]
        outputs = {}
        for keyword in ("anyOf", "oneOf"):
            for null_first in (False, True):
                for model, lines in (("read", read), ("write", write)):
                    with self.subTest(keyword=keyword, null_first=null_first, model=model):
                        result = self.invoke(self.nullable_union_document(keyword, null_first), "--model=" + model)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        for line in common + lines:
                            self.assertIn(line, result.stdout)
                        self.assertEqual(result.stdout.count("struct Box\n"), 1)
                        self.assertEqual(result.stdout.count("struct Root_inner\n"), 1)
                        # As with a type list, only the write model loses the default.
                        for pointer in ("/properties/s/default", "/properties/d/default"):
                            self.assertEqual(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss",
                                                            "schema-read"), model == "write", result.stderr)
                        self.assertNotIn("accepts-invalid", result.stderr)
                        outputs.setdefault(model, set()).add(result.stdout)
        self.assertEqual([len(texts) for texts in outputs.values()], [1, 1])

        # The alternatives of an outer oneOf overlap only where both accept null.
        for value, overlap in (({"type": "boolean"}, False), ({"type": "null"}, True)):
            with self.subTest(value=value):
                document = {"$schema": DIALECT, "oneOf": [
                    obj({"k": {"anyOf": [{"type": "string"}, {"type": "null"}]}, "n": {"type": "integer"}}, "k"),
                    {"type": "object", "properties": {"k": value}, "required": ["k"]}]}
                self.assertEqual(self.overlap_diagnostics(document, alone=False)[0], overlap)

        schemas = {"Box": obj({"k": {"type": "boolean"}}), "Root": obj({"x": {"anyOf": [
            {"$ref": "#/components/schemas/Box"}, {"type": "null"}], "readOnly": True}})}
        result = self.invoke(openapi("3.1.1", schemas), "--input=openapi", "--model=write")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("    ::std::optional<::yyjson::nullable<::Box>> x{};\n", result.stdout)
        self.assertIn('::yyjson::field("x", ::yyjson::read_only)', result.stdout)

    def test_nullable_union_metadata(self):
        null = {"type": "null"}
        document = {"$schema": DIALECT, "$defs": {"Box": {**obj({}), "title": "Inner"}}, **obj({
            "a": {"anyOf": [{"type": "string", "default": "in", "title": "T1", "description": "D1"},
                            {**null, "$comment": "c"}], "title": "T2", "$comment": "outer"},
            "b": {"type": "array", "items": {"anyOf": [{"type": "integer", "title": "I"}, null], "description": "O"}},
            "c": {"oneOf": [null, {"$ref": "#/$defs/Box"}], "description": "R"},
            "e": {"anyOf": [{"type": "string", "examples": ["x"]}, null], "description": "E"}})}
        result = self.invoke(document)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('::yyjson::field("a", ::yyjson::title("T2"), ::yyjson::description("D1"), '
                      '::yyjson::schema_extend("{\\042$comment\\042:\\042outer\\042}"))', result.stdout)
        self.assertIn('::yyjson::field("c", ::yyjson::description("R"))', result.stdout)
        self.assertIn('::yyjson::field("e", ::yyjson::description("E"), '
                      '::yyjson::schema_extend("{\\042examples\\042:[\\042x\\042]}"))', result.stdout)
        self.assertIn('::yyjson::title("Inner")', result.stdout)
        for pointer in ("/properties/a/anyOf/0/default", "/properties/a/anyOf/0/title",
                        "/properties/a/anyOf/1/$comment", "/properties/b/items/description",
                        "/properties/b/items/anyOf/0/title"):
            for op in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", op),
                                pointer + "\n" + result.stderr)
        self.assertEqual(result.stderr.count("metadata-loss"), 10, result.stderr)

    def test_nullable_union_rejections(self):
        null = {"type": "null"}
        string = {"type": "string"}
        rejects = "expected an alternative that rejects null"
        defs = {"M": {"type": ["string", "null"]}, "A": {"$ref": "#/$defs/M"}, "Box": obj({}),
                "Self": obj({"next": {"anyOf": [{"$ref": "#/$defs/Self"}, null]}}),
                "U": {"anyOf": [string, null]}, "O": {"oneOf": [obj({}), obj({"z": string})]}}

        def doc(x, **outer):
            return {"$schema": DIALECT, "$defs": defs, **obj({"x": {**x, **outer}})}

        def union(x, keyword="anyOf"):
            return {keyword: [x, null]}
        x0 = "/properties/x/anyOf/0"
        for schema, pointer, message in [
                (doc(union({})), x0, rejects),
                (doc(union({"$comment": "any"})), x0, rejects),
                (doc(union({"type": ["string", "null"]})), x0, rejects),
                (doc(union(null)), x0, rejects),
                (doc(union({"$ref": "#/$defs/M"})), x0, rejects),
                (doc(union({"$ref": "#/$defs/A"})), x0, rejects),
                (doc(union(union(string))), x0, rejects),
                (doc(union({"$ref": "#/$defs/U"})), x0, rejects),
                (doc(union({"description": "no type"})), x0, rejects),
                (doc(union({"minLength": 1})), x0, "expected a property with a type"),
                (doc(union(string), minLength=1), "/properties/x/minLength", "unsupported keyword"),
                (doc(union(string), type="string"), "/properties/x/type", "unsupported keyword"),
                (doc({"anyOf": [string, {**null, "title": "t"}]}), "/properties/x/anyOf/1/title",
                 "unsupported keyword"),
                (doc({"anyOf": [string, null], "oneOf": [string, null]}), "/properties/x",
                 "expected a property with a type"),
                (doc({"anyOf": [string, {**string, "minLength": 1}, null]}), "/properties/x/anyOf/1",
                 "expected alternatives of distinct JSON types"),
                (doc(union({"$ref": "#/$defs/Box"}), default={}), "/properties/x/default",
                 "expected a null default beside a nullable reference"),
                (doc(union({"$ref": "#/$defs/O"}, "oneOf"), default={}), "/properties/x/default",
                 "expected a null default beside a nullable reference"),
                (doc(union(obj({})), default={}), "/properties/x/default", "object defaults are not supported"),
                (doc(union({**obj({}), "default": None})), x0 + "/default", "object defaults are not supported"),
                (doc(union({"type": "array", "items": string}), default=["a"]), "/properties/x/default",
                 "nonempty array defaults are not supported"),
                # The outer schema replaces these keys of X, so X must still hold valid ones.
                (doc(union({**string, "title": 1}), title="t"), x0 + "/title", "expected a string"),
                (doc(union({**string, "description": 1})), x0 + "/description", "expected a string"),
                (doc(union({**string, "$comment": 1}), **{"$comment": "c"}), x0 + "/$comment", "expected a string"),
                (doc(union({**string, "examples": "a"}), examples=["b"]), x0 + "/examples", "expected an array"),
                (doc(union({"type": "array", "items": {}, "default": ["a"]})), x0 + "/default",
                 "nonempty array defaults are not supported"),
                (doc(union({**dictionary(string), "default": {"a": "b"}}), default=None), x0 + "/default",
                 "nonempty map defaults are not supported"),
                ({"$schema": DIALECT, "$defs": defs, **obj({"x": {"$ref": "#/$defs/Self"}})},
                 "/$defs/Self/properties/next/anyOf/0/$ref", "unsupported recursive reference"),
                ({"$schema": DIALECT, "anyOf": [obj({}), null]}, "/anyOf/1", "expected an object alternative"),
                ({"$schema": DIALECT, "$defs": {"D": union(string)}, **obj({"x": {"$ref": "#/$defs/D"}})},
                 "/$defs/D", "expected an object schema")]:
            with self.subTest(schema=schema, pointer=pointer):
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")

        # A default that X rejects gets the message that X alone gives.
        for x, default in (({"type": "string"}, 5), ({"type": "integer", "minimum": 0}, 1.5),
                           ({"type": "string", "enum": ["a"]}, "b")):
            with self.subTest(x=x, default=default):
                alone = self.invoke(doc(x, default=default))
                beside = self.invoke(doc(union(x), default=default))
                self.assertEqual(beside.returncode, alone.returncode, alone.stderr + beside.stderr)
                lines = [[line for line in r.stderr.splitlines() if "#/properties/x/default:" in line]
                         for r in (alone, beside)]
                self.assertTrue(lines[0])
                self.assertEqual(lines[1], lines[0])

        for version, schema, pointer, message in [
                ("3.0.3", {"R": obj({"x": union(string)})}, "/components/schemas/R/properties/x/anyOf/1/type",
                 "expected an OpenAPI 3.0 type name")]:
            with self.subTest(version=version):
                result = self.invoke(openapi(version, schema), "--input=openapi")
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)

    def test_kind_union_rejections(self):
        string, integer, null = {"type": "string"}, {"type": "integer"}, {"type": "null"}
        distinct, known = "expected alternatives of distinct JSON types", "expected an alternative of known JSON types"
        kind, objects = "expected a default of the JSON type of an alternative", "object defaults are not supported"
        struct = obj({"a": string})

        def doc(x, **outer):
            return {"$schema": DIALECT, **obj({"x": {**x, **outer}})}

        def draft7(x, definitions):
            return {"$schema": DRAFT7, "definitions": definitions, **obj({"x": x})}

        def ref(name):
            return {"$ref": "#/components/schemas/" + name}
        x1 = "/properties/x/anyOf/1"
        recursive = {"anyOf": [string, {"type": "array", "items": {"$ref": "#/definitions/U"}}]}
        root = "/components/schemas/Root/properties/x"
        for schema, pointer, message in [
                # Integer and number are one kind.
                (doc({"anyOf": [integer, {"type": "number"}]}), x1, distinct),
                (doc({"anyOf": [string, null, null]}), "/properties/x/anyOf/2", distinct),
                (doc({"anyOf": [{"type": ["string", "null"]}, integer, null]}), "/properties/x/anyOf/2", distinct),
                (doc({"anyOf": [string, {"minLength": 1}]}), x1, known),
                (doc({"anyOf": [string, {"type": []}]}), x1, known),
                # A union beside null keeps the rejection of a union with null.
                (doc({"anyOf": [{"anyOf": [string, integer]}, null]}), "/properties/x/anyOf/0",
                 "expected a property with a type"),
                (doc({"anyOf": [string, integer]}, default=True), "/properties/x/default", kind),
                (doc({"anyOf": [string, struct]}, default={}), "/properties/x/default", objects),
                (doc({"anyOf": [string, {"type": "object", "additionalProperties": integer}]}, default={"a": 1}),
                 "/properties/x/default", "nonempty map defaults are not supported"),
                ({"$schema": DIALECT, "$defs": {"P": struct},
                  **obj({"x": {"anyOf": [string, {"$ref": "#/$defs/P"}], "default": {}}})},
                 "/properties/x/default", objects),
                ({"$schema": DIALECT, "$defs": {"U": {"oneOf": [string, integer, null]}},
                  **obj({"x": {"anyOf": [{"$ref": "#/$defs/U"}, null]}})},
                 "/properties/x/anyOf/0", "expected an alternative that rejects null"),
                ({"$schema": DIALECT, "$defs": {"D": {"anyOf": [string, integer]}},
                  **obj({"x": {"$ref": "#/$defs/D"}})}, "/$defs/D", "expected an object schema"),
                (draft7({"anyOf": [string, {}]}, {}), x1, known),
                (draft7({"anyOf": [string, {"type": "array", "items": integer}], "default": [1]}, {}),
                 "/properties/x/default", "nonempty array defaults are not supported"),
                (draft7({"anyOf": [string, {"anyOf": [null, struct]}], "default": {}}, {}), "/properties/x/default",
                 objects),
                (draft7({"$ref": "#/definitions/U"}, {"U": recursive}), "/definitions/U/anyOf/1",
                 "unsupported recursive reference"),
                (draft7({"$ref": "#/definitions/U"}, {"U": {"anyOf": [string, {"$ref": "#/definitions/V"}]},
                                                      "V": {"oneOf": [integer, {"$ref": "#/definitions/U"}]}}),
                 "/definitions/U/anyOf/1", known),
                (draft7({"anyOf": [{"$ref": "#/definitions/U"}, null]}, {"U": {"anyOf": [string, integer, null]}}),
                 "/properties/x/anyOf/0", "expected an alternative that rejects null"),
                (draft7({"anyOf": [{"$ref": "#/definitions/U"}, null], "default": "a"},
                        {"U": {"anyOf": [string, integer]}}),
                 "/properties/x/default", "expected a null default beside a nullable reference")]:
            with self.subTest(schema=schema, pointer=pointer):
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")
        for version, components, pointer, message in [
                ("3.0.3", {"Root": obj({"x": {"anyOf": [string, integer], "nullable": True}})}, root,
                 "expected a property with a type"),
                # A 3.0 nullable extends only a type, so a named union of objects cannot take it.
                ("3.0.3", {"W": {"oneOf": [obj({"a": string}), obj({"b": integer})], "nullable": True},
                           "Root": obj({"x": ref("W")})}, "/components/schemas/W", "expected a property with a type"),
                ("3.0.3", {"Root": obj({"x": {"anyOf": [{**string, "nullable": True},
                                                         {**integer, "nullable": True}]}})},
                 root + "/anyOf/1", distinct),
                ("3.1.1", {"Root": obj({"x": {"anyOf": [string, obj({"a": string})], "default": {}}})},
                 root + "/default", "object defaults are not supported"),
                # A named union of objects is a variant, which a default cannot initialize.
                ("3.1.1", {"W": {"oneOf": [obj({"a": string}), obj({"b": integer})]},
                           "Root": obj({"x": {"anyOf": [string, ref("W")], "default": {}}})}, root + "/default",
                 "object defaults are not supported"),
                ("3.1.1", {"U": {"anyOf": [string, {"type": "array", "items": ref("U")}]},
                           "Root": obj({"x": ref("U")})}, "/components/schemas/U/anyOf/1/items/$ref",
                 "unsupported recursive reference"),
                # A cycle of unions leaves the kinds of an alternative unknown.
                ("3.1.1", {"U": {"anyOf": [string, ref("V")]}, "V": {"oneOf": [integer, ref("U")]},
                           "Root": obj({"x": ref("U")})}, "/components/schemas/U/anyOf/1", known),
                ("3.1.1", {"U": {"oneOf": [string, integer, null]}, "Root": obj({"x": {"anyOf": [ref("U"), null]}})},
                 root + "/anyOf/0", "expected an alternative that rejects null"),
                ("3.1.1", {"U": {"anyOf": [string, {**string, "minLength": 1}]}, "Root": obj({"x": ref("U")})},
                 "/components/schemas/U/anyOf/1", distinct)]:
            with self.subTest(version=version, pointer=pointer):
                result = self.invoke(openapi(version, components), "--input=openapi")
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")

    def test_kind_union_references(self):
        string, integer, null = {"type": "string"}, {"type": "integer"}, {"type": "null"}
        variant = "::yyjson::any_of_variant<::std::string, ::std::int64_t>"
        x = {"anyOf": [{"$ref": "#/definitions/U"}, null], "default": None}
        result = self.invoke({"$schema": DRAFT7, "definitions": {"U": {"anyOf": [string, integer]}}, **obj({"x": x})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("    ::yyjson::nullable<" + variant + "> x{};\n", result.stdout)
        self.assertIn('    ::yyjson::field("x", ::yyjson::default_));\n', result.stdout)
        # The field keeps the outer comment of a union with null, and an element reports its lost default.
        x = {"anyOf": [{"$ref": "#/definitions/U"}, null], "$comment": "O"}
        items = {"anyOf": [{"$ref": "#/definitions/U"}, null], "default": None}
        result = self.invoke({"$schema": DRAFT7, "definitions": {"U": {"anyOf": [string, integer]}},
                              **obj({"x": x, "y": {"type": "array", "items": items}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(r'::yyjson::field("x", ::yyjson::schema_extend("{\042$comment\042:\042O\042}"))', result.stdout)
        self.assertNotIn("/properties/x/$comment", result.stderr)
        for operation in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/y/items/default", "metadata-loss",
                                           operation), result.stderr)
        # A transparent component passes its default to the field, as a component with a type list does.
        components = {"M": {"oneOf": [string, null], "default": "abc"},
                      "Root": obj({"m": {"$ref": "#/components/schemas/M"}})}
        result = self.invoke(openapi("3.1.1", components), "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("    ::M m{::yyjson::nullable<::std::string>{\"abc\"}};\n", result.stdout)
        # Each union of a chain refers to the previous one twice, so a walk without a memo takes 2^59 steps.
        definitions = {"U0": {"anyOf": [string, integer]}}
        for i in range(1, 60):
            definitions[f"U{i}"] = {"anyOf": [{"$ref": f"#/definitions/U{i - 1}"}] * 2}
        x = {"anyOf": [{"$ref": "#/definitions/U59"}, {"type": "boolean"}]}
        result = self.invoke({"$schema": DRAFT7, "definitions": definitions, **obj({"x": x})})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/definitions/U59/anyOf/1: expected alternatives of distinct JSON types", result.stderr)
        for i in range(60, 105):
            definitions[f"U{i}"] = {"anyOf": [{"$ref": f"#/definitions/U{i - 1}"}] * 2}
        x = {"anyOf": [{"$ref": "#/definitions/U104"}, {"type": "boolean"}]}
        result = self.invoke({"$schema": DRAFT7, "definitions": definitions, **obj({"x": x})})
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/definitions/U5: schema nesting exceeds 100 levels", result.stderr)

    def test_kind_union_metadata(self):
        # The field drops the outer comment, and the alternative drops its default.
        x = {"anyOf": [{"type": "string", "minLength": 2, "default": "a"}, {"type": "integer"}], "$comment": "c"}
        result = self.invoke({"$schema": DIALECT, **obj({"x": x})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("$comment", result.stdout)
        lost = ("schema-read", "schema-write")
        for pointer, category, operations in (("/properties/x/$comment", "metadata-loss", lost),
                                              ("/properties/x/anyOf/0/default", "metadata-loss", lost),
                                              ("/properties/x/anyOf/0/default", "schema-quality", ("schema",))):
            for operation in operations:
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, category, operation), result.stderr)

    def test_draft7_nullable_unions(self):
        null = {"type": "null"}

        def ref(name):
            return {"$ref": "#/definitions/" + name}
        definitions = {"Box": obj({"k": {"type": "boolean"}}, "k"),
                       "Mode": {"type": "string", "enum": ["on", "off"], "title": "Mode", "default": "on"},
                       "Maybe": {"anyOf": [{"type": "integer", "minimum": 0}, null]},
                       "Row": {"oneOf": [null, obj({"q": {"type": "string"}})]}}
        document = {"$schema": DRAFT7, "definitions": definitions, **obj({
            "box": {"anyOf": [ref("Box"), null], "title": "B", "default": None}, "req": {"oneOf": [null, ref("Box")]},
            "mode": {"anyOf": [ref("Mode"), null], "title": "Outer"}, "maybe": ref("Maybe"), "maybe2": ref("Maybe"),
            "row": ref("Row"), "rows": {"type": "array", "items": ref("Row")},
            "boxes": {"type": "array", "items": {"anyOf": [ref("Box"), null]}}}, "req")}
        result = self.invoke(document)
        self.assertEqual(result.returncode, 0, result.stderr)
        out = result.stdout
        for line in ("    ::yyjson::nullable<::Box> box{};\n", "    ::yyjson::nullable<::Box> req{};\n",
                     "    ::std::optional<::yyjson::nullable<::std::string>> mode{};\n",
                     "    ::std::optional<::yyjson::nullable<::std::int64_t>> maybe{};\n",
                     "    ::std::optional<::yyjson::nullable<::std::int64_t>> maybe2{};\n",
                     "    ::std::optional<::yyjson::nullable<::Row>> row{};\n",
                     "    ::std::optional<::std::vector<::yyjson::nullable<::Row>>> rows{};\n",
                     "    ::std::optional<::std::vector<::yyjson::nullable<::Box>>> boxes{};\n",
                     '    ::yyjson::field("box", ::yyjson::title("B"), ::yyjson::default_),\n',
                     '    ::yyjson::field("mode", ::yyjson::title("Outer"), ::yyjson::enum_("on", "off", nullptr)),\n',
                     '    ::yyjson::field("maybe", ::yyjson::minimum(0)),\n'):
            self.assertIn(line, out)
        self.assertEqual(out.count("struct Box\n"), 1)
        self.assertEqual(out.count("struct Row\n"), 1)
        for pointer in ("/definitions/Mode/default", "/definitions/Mode/title"):
            for op in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", op), result.stderr)

        rejects = "expected an alternative that rejects null"
        for definition, outer, pointer, message in [
                ({}, {}, "/properties/x/anyOf/0", rejects),
                ({"type": ["string", "null"]}, {}, "/properties/x/anyOf/0", rejects),
                (null, {}, "/properties/x/anyOf/0", rejects),
                ({"anyOf": [{"type": "string"}, null]}, {}, "/properties/x/anyOf/0", rejects),
                (obj({}), {"default": {}}, "/properties/x/default", "object defaults are not supported"),
                ({**obj({}), "default": {}}, {}, "/definitions/D/default", "object defaults are not supported"),
                ({"type": "string"}, {"maxLength": 1}, "/properties/x/maxLength", "unsupported keyword")]:
            with self.subTest(definition=definition, outer=outer):
                schema = {"$schema": DRAFT7, "definitions": {"D": definition},
                          **obj({"x": {"anyOf": [ref("D"), null], **outer}})}
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
        schema = {"$schema": DRAFT7, "definitions": {"D": {"anyOf": [ref("D"), null]}}, **obj({"x": ref("D")})}
        result = self.invoke(schema)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/definitions/D/anyOf/0: " + rejects, result.stderr)
        # An inline array or map of a definition is found in a cycle, as the type list ["array", "null"] is.
        for container in ({"type": "array", "items": ref("D")}, dictionary(ref("D"))):
            with self.subTest(container=container):
                schema = {"$schema": DRAFT7, "definitions": {"D": {"anyOf": [container, null]}}, **obj({"x": ref("D")})}
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/definitions/D/anyOf/0: unsupported recursive reference", result.stderr)

    def test_map_container_includes(self):
        string = {"type": "string"}
        flat = ("#include <version>\n#if !defined(__cpp_lib_flat_map) || __cpp_lib_flat_map < 202207L\n"
                "#error \"this header requires std::flat_map\"\n#else\n#include <flat_map>\n#endif\n")
        common = "#include <optional>\n#include <string>\n#include <string_view>\n"
        mapped = {"$schema": DIALECT, **obj({"m": dictionary(string), "v": {"type": "array", "items": string}})}
        extras = {"$schema": DIALECT, "type": "object", "properties": {"s": string}}
        flags = {"$schema": DIALECT, **obj({"b": dictionary({"type": "boolean"})})}
        closed = {"$schema": DIALECT, **obj({"s": string})}
        for document, options, prologue in [
            (mapped, [], "#include <cstdint>\n#include <map>\n" + common + "#include <vector>\n"),
            (mapped, ["--map=std::map"], "#include <cstdint>\n#include <map>\n" + common + "#include <vector>\n"),
            (closed, [], "#include <cstdint>\n#include <map>\n" + common),
            (closed, ["--map=std::map"], "#include <cstdint>\n#include <map>\n" + common),
            (mapped, ["--map=std::unordered_map"],
             "#include <cstdint>\n" + common + "#include <unordered_map>\n#include <vector>\n"),
            (extras, ["--map=std::unordered_map"], "#include <cstdint>\n" + common + "#include <unordered_map>\n"),
            (closed, ["--map=std::unordered_map"], "#include <cstdint>\n" + common),
            (mapped, ["--map=std::flat_map"], "#include <cstdint>\n" + common + "#include <vector>\n" + flat),
            (extras, ["--map=std::flat_map"], "#include <cstdint>\n" + common + flat),
            (flags, ["--map=std::flat_map"],
             "#include <cstdint>\n#include <deque>\n#include <functional>\n" + common + "#include <vector>\n" + flat),
            (flags, ["--map=std::unordered_map"], "#include <cstdint>\n" + common + "#include <unordered_map>\n"),
            (closed, ["--map=std::flat_map"], "#include <cstdint>\n" + common),
        ]:
            for model in ("read", "write"):
                with self.subTest(document=document, options=options, model=model):
                    result = self.invoke(document, *options, "--model=" + model)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertTrue(result.stdout.startswith(
                        "#pragma once\n" + prologue + "#include <cpp_yyjson.hpp>\n\n"), result.stdout)
                    if options == ["--map=std::map"]:
                        self.assertEqual(result.stdout, self.invoke(document, "--model=" + model).stdout)
        result = self.invoke(mapped, "--map=std::flat_map", "--cpp26")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(flat + "#include <cpp_yyjson.hpp>\n\n#if !FIELD_RFL_ANNOTATIONS\n", result.stdout)

    def test_map_container_option_values(self):
        document = {"$schema": DIALECT, **obj({"m": dictionary({"type": "string"})})}
        usage = subprocess.run([self.exe, "--help"], capture_output=True, text=True, timeout=30)
        self.assertIn("  --map=std::map|std::unordered_map|std::flat_map\n", usage.stdout)
        for args in (["--map=map"], ["--map=unordered_map"], ["--map=std::multimap"], ["--map="], ["--map"],
                     ["--map", "std::map"], ["--map=STD::MAP"], ["--map=std::map "], ["--map=::std::map"],
                     ["--map=std::unordered_map", "--map=flat_map"]):
            with self.subTest(args=args), self.temporary_directory() as work:
                output = Path(work) / "model.hpp"
                result = self.invoke(document, *args, "-o", str(output))
                self.assertEqual((result.returncode, result.stdout), (2, ""))
                self.assertRegex(result.stderr, r"^cpp-yyjson-codegen: unknown option --map")
                self.assertFalse(output.exists())
        default = self.invoke(document).stdout
        last = self.invoke(document, "--map=std::flat_map", "--map=std::unordered_map")
        self.assertEqual(last.returncode, 0, last.stderr)
        self.assertIn("::std::unordered_map<::std::string, ::std::string>", last.stdout)
        self.assertNotIn("flat_map", last.stdout)
        self.assertEqual(self.invoke(document, "--map=std::unordered_map", "--map=std::map").stdout, default)

    def test_map_value_names_follow_generation_order(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            (work / "x.json").write_text(json.dumps({"$defs": {"Wrap": obj({"i": {"$ref": "b.json#/$defs/Item"}})}}))
            for name in ("a", "b"):
                (work / (name + ".json")).write_text(json.dumps({"$defs": {"Item": obj({"from_" + name: {"type": "string"}})}}))
            root = {"type": "object", "properties": {"p": {"$ref": "x.json#/$defs/Wrap"}},
                    "additionalProperties": {"$ref": "a.json#/$defs/Item"}}
            (work / "root.json").write_text(json.dumps({"$schema": DIALECT, **root}))
            result = subprocess.run([self.exe, "root.json"], cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("from_b", result.stdout.split("struct Item\n", 1)[1].split("\n};", 1)[0])
            self.assertIn("from_a", result.stdout.split("struct Item_2\n", 1)[1].split("\n};", 1)[0])
        value = obj({"k": {"type": "string"}})
        result = self.invoke({"$schema": DIALECT, **obj({
            "labels": dictionary(value), "a": {"type": "array", "items": dictionary(value)},
            "o": {"type": "object", "properties": {"k": {"type": "string"}}, "additionalProperties": value}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        for name in ("Root_labels_value", "Root_a_item_value", "Root_o_extra_value"):
            self.assertIn("struct " + name + "\n", result.stdout)
        result = self.invoke({"$schema": DIALECT, "$defs": {"Dict": dictionary(value)}, **obj({
            "d": {"$ref": "#/$defs/Dict"}})})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("struct Dict_value_value\n", result.stdout)

    def test_map_value_metadata(self):
        value = {"type": "string", "enum": ["a"], "title": "T", "description": "D", "examples": ["a"], "default": "b"}
        inner = {"type": "object", "title": "Inner", "description": "I", "additionalProperties": {"type": "boolean"}}
        result = self.invoke(obj({"x": {"type": "object", "title": "X", "additionalProperties": value},
                                  "y": {"type": "array", "items": inner},
                                  "z": dictionary(inner),
                                  "o": {"type": "object", "properties": {"k": {"type": "boolean"}},
                                        "additionalProperties": value},
                                  "w": dictionary({**obj({"k": {"type": "boolean"}}), "title": "W"})}))
        self.assertEqual(result.returncode, 0, result.stderr)
        expected = [("/properties/" + name + "/additionalProperties/" + key)
                    for name in ("x", "o") for key in ("title", "description", "examples", "default")]
        expected += ["/properties/y/items/title", "/properties/y/items/description",
                     "/properties/z/additionalProperties/title", "/properties/z/additionalProperties/description"]
        for pointer in expected:
            for operation in ("schema-read", "schema-write"):
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", operation), pointer)
        for name in ("x", "o"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/" + name + "/additionalProperties/default",
                                           "schema-quality", "schema"))
        self.assertNotIn("/properties/x/title", result.stderr)
        self.assertNotIn("/properties/w/", result.stderr)
        self.assertIn('"X"', result.stdout)
        self.assertIn('"W"', result.stdout)

        # A draft-07 value expands the scalar or dictionary definition, while OpenAPI names the component.
        for language, document, options, _ in self.languages(
                lambda ref: {"x": dictionary({"$ref": ref + "V"}), "y": dictionary({"$ref": ref + "M"})},
                lambda _: {"V": {"type": "string", "title": "V"},
                           "M": dictionary({"type": "boolean"}, title="M")}):
            if language == "2020-12":
                continue
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                if language != "draft7":
                    self.assertNotIn("metadata-loss", result.stderr)
                    continue
                for pointer in ("/definitions/V/title", "/definitions/M/title"):
                    for operation in ("schema-read", "schema-write"):
                        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", operation),
                                        pointer)

    def test_external_identity_and_dialect(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            root, leaf = work / "root.json", work / "leaf.json"
            leaf.write_text(json.dumps({"$defs": {"A": obj({}), "Unused": {"unsupported": True}}}))
            (work / "sub").mkdir()

            def invoke(schema, *options):
                root.write_text(json.dumps(schema))
                return subprocess.run([self.exe, "root.json", *options], cwd=work, text=True,
                                      capture_output=True, timeout=30)

            ref = {"$ref": "leaf.json#/$defs/A"}
            self.assertEqual(invoke(ref).returncode, 0)
            spellings = ["./leaf.json", "sub/../leaf.json"]
            if os.name == "posix":
                (work / "link.json").symlink_to(leaf)
                spellings.append("link.json")
            for name in spellings:
                schemas = [ref, {"$ref": name + "#/$defs/A"}]
                result = invoke({"oneOf": schemas})
                self.assertEqual(result.returncode, 1)
                self.assertIn("root.json#/oneOf/1: oneOf cannot use the same object type twice", result.stderr)
            for uri in ("https://example.invalid/x", "file:///x", "/x", "//x", "x%2fy", "a%00b", "x?y"):
                result = invoke({"$ref": uri})
                self.assertEqual(result.returncode, 1, uri)
                self.assertIn("root.json#/$ref:", result.stderr)
            for invalid in ({"$id": "https://example.invalid/"}, {"$schema": "unknown"}):
                leaf.write_text(json.dumps({**invalid, "$defs": {"A": obj({})}}))
                result = invoke(ref)
                self.assertEqual(result.returncode, 1)
                self.assertIn(str(leaf) + "#/" + next(iter(invalid)) + ":", result.stderr)
            leaf.write_text(json.dumps(openapi("3.0.3", {"A": obj({})})))
            result = invoke(openapi("3.1.1", {"Root": {"$ref": "leaf.json#/components/schemas/A"}}), "--input=openapi")
            self.assertIn(str(leaf) + "#/openapi:", result.stderr)

    def test_external_union_preserves_presence_before_emission(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            obj_default = obj({"x": {"type": "boolean", "default": False}})
            docs = {"A": {"$ref": "a.json#/$defs/Same"}, "B": {"$ref": "b.json#/$defs/Same"},
                    "Late": {"$ref": "union.json"}}
            (work / "api.json").write_text(json.dumps(openapi("3.1.1", docs)))
            for name in ("a", "b"):
                (work / (name + ".json")).write_text(json.dumps({"$defs": {"Same": obj_default}}))
            (work / "union.json").write_text(json.dumps({"oneOf": [docs["B"], obj({})]}))
            result = subprocess.run([self.exe, "api.json", "--input=openapi"], cwd=work, text=True,
                                    capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(has_diagnostic(result.stderr, str(work / "b.json"), "/$defs/Same/properties/x/default",
                                           "metadata-loss", "read"))
            self.assertNotIn(str(work / "a.json"), result.stderr)

    def test_depfile_special_characters(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            (work / "a#$ b.json").write_text(json.dumps(obj({})))
            (work / "root.json").write_text(json.dumps({"$ref": "a%23$%20b.json"}))
            args = [self.exe, "root.json", "-o", "model.hpp", "--depfile", "model.d"]
            subprocess.run(args, cwd=work, capture_output=True, check=True, timeout=30)
            self.assertIn(r"a\#$$\ b.json", (work / "model.d").read_text())
            result = subprocess.run([*args, "--cmake-stamp", "model.stamp"], cwd=work,
                                    text=True, capture_output=True, timeout=30)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("CMake cannot track", result.stderr)

    @unittest.skipUnless(os.name == "posix", "requires unprivileged symbolic links")
    def test_entry_symlink_uses_physical_schema_directory(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            schemas = work / "schemas"
            schemas.mkdir()
            (schemas / "root.json").write_text(json.dumps({"$ref": "leaf.json"}))
            (schemas / "leaf.json").write_text(json.dumps(obj({"ok": {"type": "boolean"}})))
            (work / "leaf.json").write_text("false")
            (work / "entry.json").symlink_to(schemas / "root.json")
            args = [self.exe, "entry.json", "-o", "out.hpp", "--depfile", "out.d"]
            subprocess.run(args, cwd=work, capture_output=True, check=True, timeout=30)
            depfile = (work / "out.d").read_text()
            for path in (work / "entry.json", schemas / "root.json", schemas / "leaf.json"):
                self.assertIn(path.as_posix().replace(" ", "\\ "), depfile)
            (schemas / "root.json").write_text(json.dumps({"$ref": "missing.json"}))
            failed = subprocess.run(args, cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(failed.returncode, 1)
            self.assertIn("entry.json#/$ref:", failed.stderr)

    def test_unused_definitions(self):
        valid = self.invoke({**obj({}), "$defs": {"Unused": False, "UnusedArray": {"type": "array"},
                                                  "UnusedRef": {"$ref": "no-file.json"},
                                                  "UnusedItems": {"type": "array", "items": False},
                                                  "UnusedPattern": {"type": "string", "pattern": "(?<=a)"}}})
        self.assertEqual(valid.returncode, 0, valid.stderr)
        for bad, pointer in [({"type": "integer", "minimum": "1"}, "/minimum"),
                             ({"type": "string", "pattern": 1}, "/pattern"),
                             ({"type": "string", "pattern": "a\0b"}, "/pattern"),
                             ({"type": "array", "minItems": "1"}, "/minItems"),
                             ({"type": "array", "maxItems": -1}, "/maxItems"),
                             ({"type": "array", "items": 42}, "/items"), ({"type": "array", "items": []}, "/items"),
                             ({"type": "array", "items": {"type": "integer", "minimum": "1"}}, "/items/minimum")]:
            with self.subTest(bad=bad):
                invalid = self.invoke({**obj({}), "$defs": {"Bad": bad}})
                self.assertNotEqual(invalid.returncode, 0)
                self.assertIn("<stdin>#/$defs/Bad" + pointer + ":", invalid.stderr)
                self.assertEqual(invalid.stdout, "")

    def test_comments(self):
        both = ("schema-read", "schema-write")
        element = "the settings of an array element or a map value cannot hold this"
        omitted = "the regenerated schema omits this comment"
        result = self.invoke({**obj({"n": {"type": "integer", "$comment": "field */"},
                                     "s": {"type": "string", "examples": ["e"], "$comment": "with examples"},
                                     "list": {"type": "array", "items": {"type": "integer", "$comment": "item"}},
                                     "any": dictionary({"$comment": "only"})}),
                              "$comment": "root"})
        self.assertEqual(result.returncode, 0, result.stderr)
        for pointer in ("/properties/list/items/$comment", "/properties/any/additionalProperties/$comment"):
            for operation in both:
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", operation), pointer)
        self.assertEqual(result.stderr.count(element), 4)
        self.assertNotIn("/properties/n/$comment", result.stderr)
        for text in ("field */", "with examples", "root"):
            self.assertIn(text, result.stdout)
        # One setting holds both annotations, because a setting takes one schema_extend.
        line = next(line for line in result.stdout.splitlines() if "with examples" in line)
        self.assertEqual(line.count("schema_extend"), 1)
        self.assertIn("examples", line)

        union = {"$schema": DIALECT, "$comment": "union", "$defs": {"A": obj({})},
                 "oneOf": [{"$ref": "#/$defs/A", "$comment": "site"}]}
        alias = {"$schema": DIALECT, "$ref": "#/$defs/A", "$comment": "alias", "$defs": {"A": obj({})}}
        for schema, pointers in ((union, ("/$comment", "/oneOf/0/$comment")), (alias, ("/$comment",))):
            with self.subTest(pointers=pointers):
                result = self.invoke(schema)
                self.assertEqual(result.returncode, 0, result.stderr)
                for pointer in pointers:
                    for operation in both:
                        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", pointer, "metadata-loss", operation))
                self.assertEqual(result.stderr.count(omitted), 2 * len(pointers))

        # A draft-07 reference and an OpenAPI 3.0 reference ignore their siblings.
        ignored = [({"$schema": DRAFT7, "definitions": {"A": obj({})},
                     **obj({"a": {"$ref": "#/definitions/A", "$comment": 1}})}, ()),
                   (openapi("3.0.3", {"A": obj({}), "Root": obj({"a": {"$ref": "#/components/schemas/A",
                                                                        "$comment": 1}})}), ("--input=openapi",)),
                   (openapi("3.1.1", {"Root": obj({"n": {"type": "integer", "$comment": "x"}})}),
                    ("--input=openapi",))]
        for schema, options in ignored:
            with self.subTest(schema=schema):
                result = self.invoke(schema, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertNotIn("$comment", result.stderr)

        a = {"A": obj({})}
        invalid = [({**obj({"n": {"type": "integer", "$comment": 1}})}, (), "/properties/n/$comment",
                    "expected a string"),
                   ({"$schema": DRAFT7, **obj({"n": {"type": "integer", "$comment": []}})}, (),
                    "/properties/n/$comment", "expected a string"),
                   ({**obj({}), "$defs": {"Bad": {"type": "string", "$comment": 1}}}, (), "/$defs/Bad/$comment",
                    "expected a string"),
                   ({**obj({"a": {"$ref": "#/$defs/A", "$comment": None}}), "$defs": a}, (),
                    "/properties/a/$comment", "expected a string"),
                   ({**obj({}), "$comment": False}, (), "/$comment", "expected a string"),
                   ({"$schema": DIALECT, "$defs": a, "oneOf": [{"$ref": "#/$defs/A"}], "$comment": 1}, (),
                    "/$comment", "expected a string"),
                   (openapi("3.0.3", {"Root": obj({"n": {"type": "integer", "$comment": "x"}})}), ("--input=openapi",),
                    "/components/schemas/Root/properties/n/$comment", "not an OpenAPI 3.0 keyword"),
                   (openapi("3.0.3", {"Root": dictionary({"$comment": "x"})}), ("--input=openapi",),
                    "/components/schemas/Root/additionalProperties/$comment", "not an OpenAPI 3.0 keyword"),
                   (openapi("3.0.3", {"Root": dictionary({"nullable": True})}), ("--input=openapi",),
                    "/components/schemas/Root/additionalProperties", "expected a property with a type")]
        for schema, options, pointer, message in invalid:
            with self.subTest(pointer=pointer, schema=schema):
                result = self.invoke(schema, *options)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")

    def test_reference_annotations(self):
        a = obj({"k": {"type": "integer"}})
        site = {"title": "t", "description": "d", "examples": [{"k": 1}], "$comment": "c"}
        for language, document, options, prefix in self.languages(
                lambda ref: {"a": {"$ref": ref + "A", **site}, "description": {"$ref": ref + "A", "title": "named"}},
                lambda _: {"A": a}):
            with self.subTest(language=language):
                for extra in ([], ["--cpp26"]):
                    result = self.invoke(document, *options, *extra)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    kept = language in ("2020-12", "3.1.1")
                    for text in ('"t"', '"d"', "\\042c\\042", '"named"'):
                        self.assertEqual(text in result.stdout, kept, text)
                    self.assertNotIn(prefix + "/properties/a/", result.stderr)

        # Only a direct property keeps them, and deprecated too. Each other site rejects all of them.
        ref = {"$ref": "#/$defs/A"}
        null = {"type": "null"}
        rejected = [
            (obj({"l": {"type": "array", "items": {**ref, "title": "t"}}}), "/properties/l/items/title"),
            (obj({"l": {"type": "array", "items": {**ref, "deprecated": True}}}), "/properties/l/items/deprecated"),
            (obj({"m": dictionary({**ref, "examples": [1]})}), "/properties/m/additionalProperties/examples"),
            ({"oneOf": [{**ref, "description": "d"}]}, "/oneOf/0/description"),
            (obj({"n": {"anyOf": [{**ref, "description": "d"}, null]}}), "/properties/n/anyOf/0/description"),
            ({**ref, "description": "d"}, "/description"),
            (obj({"a": {**ref, "default": {}}}), "/properties/a/default")]
        for schema, pointer in rejected:
            with self.subTest(pointer=pointer):
                result = self.invoke({"$schema": DIALECT, **schema, "$defs": {"A": a}})
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#" + pointer + ": unsupported keyword", result.stderr)
                self.assertEqual(result.stdout, "")
        # A definition that is only a reference stays unsupported in the entry document of 2020-12.
        alias = {"$schema": DIALECT, **obj({"a": {"$ref": "#/$defs/Al"}}),
                 "$defs": {"A": a, "Al": {**ref, "description": "d"}}}
        result = self.invoke(alias)
        self.assertIn("<stdin>#/$defs/Al: expected an object schema", result.stderr)
        component = lambda name, **notes: {"$ref": "#/components/schemas/" + name, **notes}
        for schemas, pointer in [({"Al": component("A", description="d"), "Root": obj({"a": component("Al")})},
                                  "/components/schemas/Al/description"),
                                 ({"U": {"oneOf": [component("A", title="t")]}, "Root": obj({"u": component("U")})},
                                  "/components/schemas/U/oneOf/0/title")]:
            with self.subTest(pointer=pointer):
                result = self.invoke(openapi("3.1.1", {"A": a, **schemas}), "--input=openapi")
                self.assertIn("<stdin>#" + pointer + ": unsupported keyword", result.stderr)
                self.assertEqual(result.stdout, "")
        # A definition in another file follows the same rules.
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            (work / "ext.json").write_text(json.dumps({"$schema": DIALECT, "$defs": {
                "A": a, "Al": {**ref, "description": "d"}}}))
            (work / "models.json").write_text(json.dumps(openapi("3.1.1", {"A": a, "Al": component("A", title="t")})))
            for document, options, target, alias, pointer in [
                    ({"$schema": DIALECT}, [], "ext.json#/$defs/A", "ext.json#/$defs/Al", "/$defs/Al/description"),
                    (openapi("3.1.1", {}), ["--input=openapi"], "models.json#/components/schemas/A",
                     "models.json#/components/schemas/Al", "/components/schemas/Al/title")]:
                with self.subTest(target=target):
                    file = work / "entry.json"
                    place = lambda schema: ({**document, **schema} if not options else
                                            openapi("3.1.1", {"Root": schema}))
                    file.write_text(json.dumps(place(obj({"a": {"$ref": target, **site}}))))
                    result = subprocess.run([self.exe, file, *options], capture_output=True, text=True, timeout=30)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    for text in ('"t"', '"d"', "\\042c\\042"):
                        self.assertIn(text, result.stdout)
                    file.write_text(json.dumps(place(obj({"a": {"$ref": alias}}))))
                    result = subprocess.run([self.exe, file, *options], capture_output=True, text=True, timeout=30)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(target.split("#")[0] + "#" + pointer + ": unsupported keyword", result.stderr)
                    self.assertEqual(result.stdout, "")

        invalid = [("title", 1, "expected a string"), ("description", [], "expected a string"),
                   ("examples", {}, "expected an array")]
        for key, value, message in invalid:
            with self.subTest(key=key):
                result = self.invoke({"$schema": DIALECT, **obj({"a": {**ref, key: value}}), "$defs": {"A": a}})
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#/properties/a/" + key + ": " + message, result.stderr)
                result = self.invoke({"$schema": DRAFT7, **obj({"a": {"$ref": "#/definitions/A", key: value}}),
                                      "definitions": {"A": a}})
                self.assertEqual(result.returncode, 0, result.stderr)
                result = self.invoke(openapi("3.0.3", {"A": a, "Root": obj({"a": {
                    "$ref": "#/components/schemas/A", key: value}})}), "--input=openapi")
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_deprecated(self):
        # A direct property keeps a boolean deprecated on its field. Draft-07 and 3.0 ignore it beside a $ref.
        a = obj({"k": {"type": "integer"}})
        shapes = {"s": {"type": "string"}, "u": {}, "o": obj({"a": {"type": "integer"}}),
                  "n": {"anyOf": [{"type": "string"}, {"type": "null"}]}, "e": {"type": "string", "enum": ["a", "b"]},
                  "k": {"anyOf": [{"type": "string"}, {"type": "boolean"}]}}

        def documents(flag):
            properties = lambda prefix: {key: {**schema, **flag} for key, schema in
                                         {**shapes, "r": {"$ref": prefix + "A"}}.items()}
            for language, document, options, prefix in self.languages(properties, lambda _: {"A": a}):
                if language == "3.0.3":
                    document["components"]["schemas"]["Root"]["properties"]["n"] = {
                        "type": "string", "nullable": True, **flag}
                yield language, document, options, prefix

        for flag in (True, False):
            for (language, document, options, prefix), (_, plain, _, _) in zip(documents({"deprecated": flag}),
                                                                               documents({})):
                kept = [*shapes, *(["r"] if language in ("2020-12", "3.1.1") else [])]
                for extra in ([], ["--cpp26"]):
                    with self.subTest(language=language, flag=flag, extra=extra):
                        result, expected = self.invoke(document, *options, *extra), self.invoke(plain, *options, *extra)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        if flag:
                            self.assertEqual(result.stderr, expected.stderr)
                            self.assertEqual(result.stdout.count("::yyjson::deprecated"), len(kept))
                            for key in kept if not extra else []:
                                self.assertRegex(result.stdout,
                                                 r'::yyjson::field\("' + key + r'",[^\n]*::yyjson::deprecated')
                            continue
                        self.assertEqual(result.stdout, expected.stdout)
                        lost = "".join(f"<stdin>#{prefix}/properties/{key}/deprecated: warning [metadata-loss] [{op}]: "
                                       "the regenerated schema omits the explicit false annotation\n"
                                       for key in sorted(kept) for op in ("schema-read", "schema-write"))
                        self.assertEqual("".join(line + "\n" for line in result.stderr.splitlines()
                                                 if "/deprecated" in line), lost)
                        self.assertEqual([line for line in result.stderr.splitlines() if "/deprecated" not in line],
                                         expected.stderr.splitlines())

        # Any other value is an error, but draft-07 and 3.0 still ignore every sibling of a $ref.
        for key in ("s", "r"):
            properties = lambda ref: {"s": {"type": "string"}, "r": {"$ref": ref + "A"}}
            for language, document, options, prefix in self.languages(
                    lambda ref: {**properties(ref), key: {**properties(ref)[key], "deprecated": "yes"}},
                    lambda _: {"A": a}):
                with self.subTest(language=language, key=key):
                    result = self.invoke(document, *options)
                    if key == "r" and language in ("draft7", "3.0.3"):
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertNotIn("deprecated", result.stdout + result.stderr)
                        continue
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn(f"<stdin>#{prefix}/properties/{key}/deprecated: expected a boolean", result.stderr)
                    self.assertEqual(result.stdout, "")

        # Every other site stays unsupported: an element, a map value, a union alternative, a definition, the root.
        def rejected(document, options, pointer):
            with self.subTest(document=document):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": unsupported keyword", result.stderr)
                self.assertEqual(result.stdout, "")

        flagged = lambda schema: {**schema, "deprecated": True}
        string = {"type": "string"}
        defs = {"draft7": "/definitions/", "2020-12": "/$defs/", "3.0.3": "/components/schemas/",
                "3.1.1": "/components/schemas/"}
        for key, schema, pointer in (
                ("l", {"type": "array", "items": flagged(string)}, "/items"),
                ("m", dictionary(flagged(string)), "/additionalProperties"),
                ("n", {"anyOf": [flagged(string), {"type": "null"}]}, "/anyOf/0"),
                ("k", {"anyOf": [flagged(string), {"type": "boolean"}]}, "/anyOf/0")):
            for language, document, options, prefix in self.languages(lambda _: {key: schema}, lambda _: {}):
                if not (key == "n" and language == "3.0.3"):
                    rejected(document, options, f"{prefix}/properties/{key}{pointer}/deprecated")
        # A transparent struct wraps a map or a scalar definition and a map root. 2020-12 keeps a scalar out of $defs.
        for name, schema in (("D", obj({"a": string})), ("M", dictionary(string)), ("S", string)):
            for language, document, options, _ in self.languages(lambda ref: {"d": {"$ref": ref + name}},
                                                                 lambda _: {name: flagged(schema)}):
                if not (name == "S" and language == "2020-12"):
                    rejected(document, options, f"{defs[language]}{name}/deprecated")
        for language, document, options, prefix in self.languages(lambda _: {}, lambda _: {}):
            (document["components"]["schemas"]["Root"] if prefix else document)["deprecated"] = True
            rejected(document, options, prefix + "/deprecated")
        for dialect in (DIALECT, DRAFT7):
            rejected({"$schema": dialect, **flagged(dictionary(string))}, [], "/deprecated")

    def test_any_values(self):
        string = {"type": "string"}
        closed = {"type": "object", "properties": {"a": string}, "additionalProperties": {"description": "d"}}
        # The entry document of 2020-12 keeps a schema without a type out of $defs.
        named = lambda ref: {} if ref == "#/$defs/" else {"r": {"$ref": ref + "F"}}
        for language, document, options, _ in self.languages(
                lambda ref: {"a": {}, "t": {"description": "d"}, "l": {"type": "array", "items": {}},
                             "m": dictionary({"description": "d"}), "o": closed, **named(ref)},
                lambda ref: {} if ref == "#/$defs/" else {"F": {"title": "F"}}):
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                for name in ("a", "t"):
                    self.assertIn("::std::optional<::yyjson::value> " + name + "{};", result.stdout)
                self.assertIn("::std::vector<::yyjson::value>", result.stdout)
        for language, document, options, base in self.languages(
                lambda _: {"y": True, "l": {"type": "array", "items": True}}, lambda _: {}):
            with self.subTest(true=language):
                result = self.invoke(document, *options)
                if language == "3.0.3":
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/y: expected an object", result.stderr)
                    continue
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::std::optional<::yyjson::value> y{};", result.stdout)
                self.assertIn("::std::vector<::yyjson::value>", result.stdout)
        result = self.invoke(openapi("3.0.3", {"Root": obj({"l": {"type": "array", "items": True}})}),
                             "--input=openapi")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("<stdin>#/components/schemas/Root/properties/l/items: expected an items schema", result.stderr)

    def test_rejected_any_values(self):
        for prop, pointer, message in [
                (False, "", "expected an object"), ({"minimum": 1}, "", ""),
                ({"type": "array", "items": False}, "/items", "")]:
            for language, document, options, base in self.languages(lambda _: {"x": prop}, lambda _: {}):
                with self.subTest(prop=prop, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x" + pointer + ": " + message, result.stderr)
                    self.assertEqual(result.stdout, "")
        root = "/components/schemas/Root/properties/x"
        defs = lambda value: {"$schema": DIALECT, "$defs": {"A": value}, **obj({"x": {"$ref": "#/$defs/A"}})}
        for schema, options, pointer, message in [
                (openapi("3.0.3", {"Root": obj({"x": {"nullable": True}})}), ("--input=openapi",), root,
                 "expected a property with a type"),
                (openapi("3.0.3", {"Root": obj({"x": {"type": "array", "items": {"nullable": True}}})}),
                 ("--input=openapi",), root + "/items", "expected a property with a type"),
                (openapi("3.0.3", {"Root": obj({"x": {"description": "d", "nullable": True}})}), ("--input=openapi",),
                 root, "expected a property with a type"),
                (obj({"x": {"minimum": 1}}), (), "/properties/x", "expected a property with a type"),
                ({"$schema": DRAFT7, **obj({"x": {"minimum": 1}})}, (), "/properties/x",
                 "expected a scalar draft-07 property type"),
                ({"$schema": DIALECT}, (), "", "expected an object schema"),
                ({"$schema": DIALECT, "title": "T"}, (), "", "expected an object schema"),
                (defs({}), (), "/$defs/A", "expected an object schema"),
                (defs(True), (), "/properties/x/$ref", "expected # or a local $defs object reference"),
                ({"$schema": DIALECT, "oneOf": [True, obj({})]}, (), "/oneOf/0", "expected an object")]:
            with self.subTest(schema=schema):
                result = self.invoke(schema, *options)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")

    def any_text(self, default, required=False, language="2020-12"):
        dialect = DRAFT7 if language == "draft7" else DIALECT
        return ('{"$schema":"' + dialect + '","type":"object","properties":{"x":{"default":' + default + '}}' +
                (',"required":["x"]' if required else '') + '}')

    def test_any_defaults(self):
        deep = "[" * 100 + "]" * 100
        for default, text in [("null", None), ("9007199254740993.0", "9007199254740993"), ("1e2", "100"),
                              ("5e0", "5"), ("2.5", "2.5"), ("1e300", "1e+300"), ("0.1", "0.1"),
                              ("18446744073709551615", "18446744073709551615"),
                              ("-9223372036854775808", "-9223372036854775808"), ("true", "true"),
                              ('"a\\u0000\\"b"', '\\042a\\134u0000\\134\\042b\\042'),
                              ('{"b":[1,true,null],"a":{}}', '{\\042b\\042:[1,true,null],\\042a\\042:{}}'),
                              ("[0.1,1E2,-3]", "[0.1,100,-3]"), (deep, deep)]:
            for language in ("2020-12", "draft7"):
                with self.subTest(default=default[:20], language=language):
                    result = self.invoke_text(self.any_text(default, language=language), "--warnings-as-errors")
                    self.assertEqual(result.returncode, 0, result.stderr)
                    line = "::yyjson::value x{};" if text is None else \
                        '::yyjson::value x = ::yyjson::read("' + text + '");'
                    self.assertIn(line, result.stdout)
        cannot = "the field cannot hold this default"
        for default in ("1e400", "18446744073709551616", "0.10000000000000000001", '{"a":1,"a":2}',
                        '[{"a":1,"a":1}]', "[1e400]", "[" * 101 + "]" * 101):
            with self.subTest(unrepresentable=default[:20]):
                result = self.invoke_text(self.any_text(default))
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(cannot, result.stderr)
                self.assertIn("::std::optional<::yyjson::value> x{};", result.stdout)
                self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default", "metadata-loss",
                                               "schema-read"))
        # The regenerated schema omits the default of a required field, as it does for a typed field.
        result = self.invoke_text(self.any_text("5", required=True))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('::yyjson::value x = ::yyjson::read("5");', result.stdout)
        self.assertIn("::yyjson::required", result.stdout)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default", "metadata-loss",
                                       "schema-read"))
        result = self.invoke_text(self.any_text("5"), "--model=write")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::std::optional<::yyjson::value> x{};", result.stdout)

    def test_container_defaults(self):
        string = {"type": "string"}
        strings = {"type": "array", "items": string}
        for language, document, options, _ in self.languages(
                lambda _: {"a": {**strings, "default": []}, "m": {**dictionary(string), "default": {}}}, lambda _: {}):
            with self.subTest(accepted=language):
                result = self.invoke(document, *options, "--warnings-as-errors")
                self.assertEqual(result.returncode, 0, result.stderr)
        cannot = "the field cannot hold this default"
        few = {**strings, "minItems": 1, "default": []}
        for prop, pointer, field in [
            ({**strings, "default": "[]"}, "/properties/x/default", True),
            ({**strings, "default": None}, "/properties/x/default", True),
            ({**strings, "type": ["array", "null"], "default": {}}, "/properties/x/default", True),
            (dictionary(string, default=[]), "/properties/x/default", True),
            ({"type": "array", "items": {**strings, "default": "[]"}}, "/properties/x/items/default", False),
            (lambda prefix: dictionary({"$ref": prefix + "Few"}), "Few/default", False),
        ]:
            for language, document, options, root in self.languages(
                    lambda prefix: {"x": prop(prefix) if callable(prop) else prop}, lambda _: {"Few": few}):
                if language == "3.0.3" and isinstance(prop, dict) and isinstance(prop["type"], list):
                    continue
                if language == "2020-12" and callable(prop):
                    continue  # A 2020-12 $defs entry must be an object.
                where = {"draft7": "/definitions/", "2020-12": "/$defs/"}.get(language, "/components/schemas/")
                at = where + pointer if callable(prop) else root + pointer
                with self.subTest(language=language, prop=prop):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertTrue(has_diagnostic(result.stderr, "<stdin>", at, "schema-quality", "schema"))
                    self.assertEqual(cannot in result.stderr, field)
                    self.assertEqual(has_diagnostic(result.stderr, "<stdin>", at, "metadata-loss", "read"), field)
                    self.assertIn(" x{};", result.stdout)
                    self.assertNotIn("default_", result.stdout)
                    result = self.invoke(document, *options, "--warnings-as-errors=schema-quality")
                    self.assertEqual(result.returncode, 1, result.stderr)

    def test_nonempty_array_defaults(self):
        x = {"type": "array", "items": {"enum": ["a", "b"]}, "default": ["a", "b"]}
        for language, doc, args, base in self.languages(lambda _: {"x": x}, lambda _: {}):
            for model in ("read", "write"):
                with self.subTest(language=language, model=model):
                    r = self.invoke(doc, *args, "--model=" + model)
                    self.assertEqual(r.returncode, 0, r.stderr)
                    self.assertIn('::yyjson::items(::yyjson::enum_("a", "b"))', r.stdout)
                    expected = ('::std::vector<::std::string> x{"a", "b"};' if model == "read"
                                else '::std::optional<::std::vector<::std::string>> x{};')
                    self.assertIn(expected, r.stdout)
                    self.assertEqual("::yyjson::default_" in r.stdout, model == "read")
                    for op in ("schema-read", "schema-write"):
                        self.assertEqual(has_diagnostic(r.stderr, "<stdin>", base + "/properties/x/default",
                                                        "metadata-loss", op), model == "write")
        for item in ({}, True, {"type": "null"}, {"type": "object"}, {"type": "array", "items": {"type": "string"}},
                     {"anyOf": [{"const": "a"}, {"const": "b"}]}, {"$ref": "#/definitions/S"}):
            doc = {"$schema": DRAFT7, "definitions": {"S": {"type": "string"}}, **obj({"x": {**x, "items": item}})}
            r = self.invoke(doc)
            self.assertEqual(r.returncode, 1)
            self.assertIn("/properties/x/default: nonempty array defaults are not supported", r.stderr)

    def test_array_default_quality(self):
        for item, settings, raw, quality, holds in [
                ({"type": "integer"}, {}, "[2e0]", False, True),
                ({"type": "integer"}, {}, "[9223372036854775808]", False, False),
                ({"type": "number"}, {}, "[9007199254740993]", False, False),
                ({"type": "number"}, {}, '[9007199254740993,"x"]', True, False),
                ({"type": "number"}, {"uniqueItems": True}, "[9007199254740992,9007199254740993]", False, False),
                ({"type": "integer"}, {"uniqueItems": True}, "[9007199254740993,9007199254740993.0]", True, True),
                ({"type": "number"}, {"uniqueItems": True}, "[-0,0e10]", True, True),
                ({"type": "number"}, {"uniqueItems": True}, "[1e99999999999999999999,10e99999999999999999998]", True, False),
                ({"type": "number"}, {"uniqueItems": True}, "[1e99999999999999999999,1e99999999999999999998]", False, False),
                ({"type": "boolean"}, {"minItems": 2}, "[false]", True, True),
                ({"const": True}, {}, "[false]", True, True),
                ({"type": "string", "enum": ["ok"]}, {}, '["bad"]', True, True),
                ({"type": "string", "minLength": 1, "pattern": "^[^.]+$"}, {}, '[".js"]', True, True),
                ({"type": "string", "minLength": 1, "pattern": "^[^.]+$"}, {}, '["js"]', False, True),
                ({"type": "string"}, {"maxItems": 1}, '["a","b"]', True, True)]:
            doc = obj({"x": {"type": "array", "items": item, "default": "RAW", **settings}})
            with self.subTest(item=item, raw=raw):
                r = self.invoke_text(json.dumps(doc).replace('"RAW"', raw))
                self.assertEqual(r.returncode, 0, r.stderr)
                self.assertEqual("::yyjson::default_" in r.stdout, holds)
                self.assertEqual(has_diagnostic(r.stderr, "<stdin>", "/properties/x/default",
                                               "schema-quality", "schema"), quality)
                self.assertEqual("the field cannot hold this default" in r.stderr, not holds)

    def test_array_pattern_decisions(self):
        for dialect in ({}, {"$schema": DRAFT7}):
            for pattern, values, drop, code, quality in [
                    (r"^\w+$", ["é"], False, 0, True), (r"^\w+$", ["é"], True, 0, True),
                    ("(?=z)z", ["a"], True, 0, False), ("(?=z)z", ["a"], False, 1, False),
                    ("(?=z)z", ["a", ""], False, 0, True), ("(?=z)z", ["", "a"], False, 0, True)]:
                item = {"type": "string", "minLength": 1, "pattern": pattern}
                r = self.invoke({**dialect, **obj({"x": {"type": "array", "items": item, "default": values}})},
                                *(["--no-pattern"] if drop else []))
                self.assertEqual(r.returncode, code, r.stderr)
                self.assertEqual("cannot check the default against this pattern" in r.stderr, bool(code))
                self.assertEqual(has_diagnostic(r.stderr, "<stdin>", "/properties/x/default",
                                               "schema-quality", "schema"), quality)

    def test_array_default_storage(self):
        strings = {"type": "array", "items": {"type": "string"}}
        many = self.invoke(obj({"x": {**strings, "default": ["a"] * 1024}}))
        self.assertEqual(many.returncode, 0, many.stderr)
        self.assertIn("static constexpr ::std::string_view", many.stdout)
        self.assertNotIn('x{"a",', many.stdout)
        wide = self.invoke(obj({"x": {**strings, "default": ["a" * 17000 + "\0"]}}))
        self.assertEqual(wide.returncode, 0, wide.stderr)
        self.assertIn(', 17001)', wide.stdout)
        self.assertNotIn("a" * 1025, wide.stdout)

    def test_array_default_element_format(self):
        doc = obj({"x": {"type": "array", "items": {"type": "string", "format": "ipv4", "default": "127.0.0.1"},
                         "default": ["bad"]}})
        for args in ([], ["--formats=assertion"]):
            r = self.invoke(doc, *args)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(has_diagnostic(r.stderr, "<stdin>", "/properties/x/default", "schema-quality", "schema"),
                             bool(args))
            self.assertIn("/properties/x/items/default: warning [metadata-loss]", r.stderr)

    def test_nullable_array_schema_errors_precede_branch_default(self):
        for keywords, error in [
            ({"items": {"type": ["string", "integer"]}}, "items/type: unsupported property type"),
            ({"items": [{"type": "string"}]}, "items: expected an items schema"),
            ({"minItems": -1, "items": {"type": "string", "pattern": "(?=z)z"}},
             "minItems: expected an integer from 0 to 4294967295"),
        ]:
            for default in ([], ["a"]):
                branch = {"type": "array", "default": default, **keywords}
                prop = {"anyOf": [branch, {"type": "null"}]}
                for name, doc, args, prefix in self.languages(lambda _: {"x": prop}, lambda _: {}):
                    if name not in ("2020-12", "3.1.1"):
                        continue
                    with self.subTest(dialect=name, keywords=keywords, default=default):
                        r = self.invoke(doc, *args)
                        self.assertEqual(r.returncode, 1, r.stderr)
                        self.assertIn(prefix + "/properties/x/anyOf/0/" + error, r.stderr)

    def test_array_default_sites(self):
        a = {"type": "array", "items": {"type": "integer"}, "default": [2]}
        for kw in ("oneOf", "anyOf"):
            r = self.invoke({kw: [obj({"x": a}), obj({"y": {"type": "boolean"}})]})
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual("::yyjson::default_" in r.stdout, kw == "anyOf")
            self.assertEqual("::std::optional<::std::vector<::std::int64_t>> x{};" in r.stdout, kw == "oneOf")
            for dialect in ({}, {"$schema": DRAFT7}):
                child = {kw: [a, {"type": "null"}]}
                r = self.invoke({**dialect, **obj({"x": child})})
                self.assertEqual(r.returncode, 0, r.stderr)
                self.assertNotIn("::yyjson::default_", r.stdout)
                self.assertIn("/" + kw + "/0/default: warning [metadata-loss]", r.stderr)
                r = self.invoke({**dialect, **obj({"x": {**child, "default": [2]}})})
                self.assertIn("/properties/x/default: nonempty array defaults are not supported", r.stderr)
        for version in ("3.0.3", "3.1.1"):
            r = self.invoke(openapi(version, {"Root": obj({"x": {**a, "readOnly": True}}, "x")}), "--input=openapi")
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual("[read:response]" in r.stderr, version == "3.0.3")
            self.assertEqual("[write:response]" in r.stderr, version == "3.0.3")
            self.assertEqual("::std::optional<::std::vector<::std::int64_t>> x{};" in r.stdout, version == "3.0.3")
            self.assertEqual("::yyjson::required" in r.stdout, version == "3.1.1")
            self.assertNotIn("::yyjson::default_", r.stdout)
        for name, doc, args, base in self.languages(lambda ref: {"x": {**a, "items": a},
                                                                   "m": dictionary(a),
                                                                   **({"r": {"$ref": ref + "A"}} if ref != "#/$defs/" else {})},
                                                    lambda ref: {"A": a} if ref != "#/$defs/" else {}):
            props = doc["components"]["schemas"]["Root"] if "openapi" in doc else doc
            del props["properties"]["x"]["default"]
            r = self.invoke(doc, *args)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn(base + "/properties/x/items/default: warning [metadata-loss]", r.stderr)
            self.assertIn(base + "/properties/m/additionalProperties/default: warning [metadata-loss]", r.stderr)

    def test_draft7_root_defaults(self):
        string = {"type": "string"}
        result = self.invoke({"$schema": DRAFT7, **dictionary(string), "default": {}},
                             "--warnings-as-errors=schema-quality")
        self.assertEqual(result.returncode, 0, result.stderr)
        for operation in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/default", "metadata-loss", operation))
        result = self.invoke({"$schema": DRAFT7, **dictionary(string), "default": []},
                             "--warnings-as-errors=schema-quality")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/default", "schema-quality", "schema", "error"))
        for schema, message in [
                ({**dictionary(string), "default": {"a": "b"}}, "nonempty map defaults are not supported"),
                ({**obj({"n": string}), "default": {}}, "")]:
            with self.subTest(schema=schema):
                result = self.invoke({"$schema": DRAFT7, **schema})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/default: " + message, result.stderr)

    def test_draft7_root_references(self):
        target = {**obj({"name": {"type": "string"}}, "name"), "title": "Target title"}
        # Draft-07 ignores every sibling of $ref, also at the root.
        entry = {"$schema": DRAFT7, "$id": "relative", "title": "Entry", "$ref": "#/definitions/Target",
                 "type": "array", "properties": {"ghost": {"type": "string"}}, "required": ["ghost"], "default": 5,
                 "$comment": 1, "definitions": {"Target": target}}
        for options, alias in [((), "using Entry = ::Target;"), (("--root-name", "Root"), "using Root = ::Target;")]:
            with self.subTest(options=options):
                result = self.invoke(entry, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, "")
                self.assertIn(alias, result.stdout)
                self.assertIn("struct Target", result.stdout)
                self.assertNotIn("ghost", result.stdout)
        chain = {"$schema": DRAFT7, "$ref": "#/definitions/A",
                 "definitions": {"A": {"$ref": "#/definitions/B", "type": "string"}, "B": obj({})}}
        self.assertIn("using Root = ::B;", self.invoke(chain).stdout)
        control = self.invoke({"$ref": "#/$defs/T", "$defs": {"T": obj({})}})
        self.assertIn("using Root = ::T;", control.stdout)

        string = {"type": "string"}
        result = self.invoke({"$schema": DRAFT7, "$ref": "#/definitions/M", "default": [],
                              "definitions": {"M": {**dictionary(string), "default": {}}}},
                             "--warnings-as-errors=schema-quality")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::yyjson::transparent", result.stdout)
        for operation in ("schema-read", "schema-write"):
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/definitions/M/default", "metadata-loss",
                                           operation))
        self.assertNotIn("<stdin>#/default:", result.stderr)

        a = obj({"b": {"$ref": "#/definitions/B"}})
        for ref, defs, pointer, message in [
                ("#/definitions/S", {"S": string}, "/definitions/S/type", "expected a draft-07 object schema"),
                ("#/definitions/L", {"L": {"type": "array", "items": string}}, "/definitions/L/type",
                 "expected a draft-07 object schema"),
                ("#/definitions/N", {"N": {**obj({}), "type": ["object", "null"]}}, "/definitions/N/type",
                 "expected a draft-07 object schema"),
                ("#/definitions/P", {"P": {"properties": {}}}, "/definitions/P", "expected a draft-07 object schema"),
                ("#/definitions/F", {"F": False}, "/definitions/F", "expected a draft-07 schema object or true"),
                ("#", {}, "/$ref", "expected a JSON Pointer to a property definition"),
                ("#/definitions/A/properties/b", {"A": a}, "/$ref", "expected a pointer to a definition"),
                ("#/definitions/missing", {}, "/$ref", "expected a pointer to a definition"),
                ("#/definitions/A", {"A": a, "B": obj({"a": {"$ref": "#/definitions/A"}}, "a")},
                 "/definitions/B/properties/a/$ref", "unsupported recursive reference")]:
            with self.subTest(ref=ref, defs=defs):
                result = self.invoke({"$schema": DRAFT7, **obj({}), "$ref": ref, "definitions": defs})
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#" + pointer + ": " + message, result.stderr)
                self.assertEqual(result.stdout, "")
        api = {"$schema": DRAFT7, "$ref": "#/definitions/T", "definitions": {"T": obj({})},
               "openapi": "3.0.3", "info": {}, "paths": {}}
        self.assertIn("OpenAPI documents require --input=openapi", self.invoke(api).stderr)

    def test_draft7_recursive_struct_sites(self):
        ref = {"$ref": "#/definitions/N"}
        for node in [obj({"next": ref}), obj({"list": {"type": "array", "items": ref}}),
                     {**obj({"k": {"type": "string"}}), "additionalProperties": ref},
                     {**obj({"k": {"type": "string"}}), "patternProperties": {"^x": ref}}]:
            with self.subTest(node=node):
                result = self.invoke({"$schema": DRAFT7, "definitions": {"N": node}, **ref})
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::yyjson::indirect<::N>", result.stdout)
                self.assertEqual(result.stdout.count("struct N;"), 1)

        for node, pointer in [
                (obj({"next": ref}, "next"), "/properties/next/$ref"),
                ({**obj({"next": ref}), "type": ["object", "null"]}, "/properties/next/$ref"),
                (obj({"next": {"anyOf": [ref, {"type": "null"}]}}), "/properties/next/anyOf/0/$ref"),
                (obj({"next": {"anyOf": [ref, {"type": "string"}]}}), "/properties/next/anyOf/0/$ref")]:
            with self.subTest(pointer=pointer, node=node):
                result = self.invoke({"$schema": DRAFT7, "definitions": {"N": node}, **obj({"entry": ref})})
                self.assertEqual(result.returncode, 1)
                self.assertIn("<stdin>#/definitions/N" + pointer + ": unsupported recursive reference",
                              result.stderr.splitlines())
                self.assertEqual(result.stdout, "")

    def test_draft7_asymmetric_cycle(self):
        a = {"$ref": "#/definitions/A"}
        b = {"$ref": "#/definitions/B"}
        resource = {"$schema": DRAFT7, "definitions": {"A": obj({"b": b}), "B": obj({"a": a}, "a")}}
        result = self.invoke({**resource, **a})
        self.assertEqual(result.returncode, 1)
        self.assertIn("<stdin>#/definitions/B/properties/a/$ref: unsupported recursive reference",
                      result.stderr.splitlines())
        self.assertEqual(result.stdout, "")
        result = self.invoke({**resource, **b})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::std::optional<::yyjson::indirect<::B>> b", result.stdout)

    def test_draft7_recursive_depth(self):
        ref = {"$ref": "#/definitions/N"}
        path = "/properties/x"
        for depth, code in ((100, 0), (101, 1)):
            self.expect_nesting({"$schema": DRAFT7, **ref, "definitions": {"N": wrap(depth, ref)}},
                                code, "<stdin>#/definitions/N" + path * depth)
        for depth, code in ((98, 0), (99, 1)):
            document = {"$schema": DRAFT7, "definitions": {"N": obj({"next": ref})},
                        **obj({"a": ref, "b": wrap(depth, ref)})}
            self.expect_nesting(document, code, "<stdin>#/properties/b" + path * depth + "/$ref")

    def test_draft7_deep_recursive_unique_items(self):
        ref = lambda name: {"$ref": "#/definitions/" + name}
        defs = {"M": obj({"k": ref("K")}), "K": obj({"flag": {"type": "boolean", "default": False}, "n": ref("N")}),
                "N": obj({"back": ref("M")})}
        document = {"$schema": DRAFT7, "definitions": defs,
                    **obj({"a": ref("M"), "b": wrap(97, {"type": "array", "uniqueItems": True, "items": ref("N")})})}
        result = self.invoke(document)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::std::optional<bool> flag", result.stdout)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/definitions/K/properties/flag/default",
                                       "metadata-loss", "read"))

    def test_draft7_root_reference_resources(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            shapes = work / "shapes.json"
            shapes.write_text(json.dumps({"definitions": {"S": obj({"v": {"$ref": "#/definitions/V"}}),
                                                          "M": dictionary({"$ref": "#/definitions/V"}),
                                                          "V": {"type": "integer"}}}))
            external = {"$schema": DRAFT7, "$ref": "urn:shapes#/definitions/S",
                        "definitions": {"V": {"type": "string"}}}
            for ref, expected in [("S", "using Root = ::S;"), ("M", "::std::map<::std::string, ::std::int64_t>")]:
                with self.subTest(ref=ref):
                    result = self.invoke({**external, "$ref": "urn:shapes#/definitions/" + ref},
                                         "--resource", "urn:shapes", shapes)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn(expected, result.stdout)
                    self.assertIn("std::int64_t", result.stdout)
                    self.assertNotIn("std::string>", result.stdout)
                    self.assertNotIn("std::string{}", result.stdout)

            # The ignored root $id gives the entry no base URI.
            other = work / "other.json"
            other.write_text(json.dumps({"definitions": {"N": {"type": "integer"}}}))
            base = "https://example.test/a/"
            def entry(ref):
                return {"$schema": DRAFT7, "$id": base + "entry.json", "$ref": "#/definitions/T",
                        "definitions": {"T": obj({"n": {"$ref": ref}}), "N": {"type": "integer"}}}
            for ref, message in [("other.json#/definitions/N", "relative draft-07 reference has no base URI"),
                                 (base + "entry.json#/definitions/N",
                                  "unregistered draft-07 resource URI: " + base + "entry.json")]:
                with self.subTest(ref=ref):
                    result = self.invoke(entry(ref), "--resource", base + "other.json", other)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#/definitions/T/properties/n/$ref: " + message, result.stderr)
            result = self.invoke(entry(base + "other.json#/definitions/N"), "--resource", base + "other.json", other)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn("$id", result.stderr)

            nested = {"$schema": DRAFT7, "$ref": "#/definitions/T", "properties": {"p": {"$id": "urn:nested"}},
                      "definitions": {"T": obj({}), "D": {"$ref": "#/definitions/T", "$id": "urn:nested"}}}
            self.assertEqual(self.invoke(nested, "--resource", "urn:other", other).returncode, 0)
            nested["definitions"]["U"] = {"type": "string", "$id": "urn:nested"}
            result = self.invoke(nested, "--resource", "urn:other", other)
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertIn("<stdin>#/definitions/U/$id:", result.stderr)

            shapes.write_text(json.dumps({"$ref": "#/definitions/S", "definitions": {"S": obj({})}}))
            result = self.invoke(external, "--resource", "urn:shapes", shapes)
            self.assertIn(str(shapes) + "#/$ref: root references are not supported", result.stderr)

    def test_invalid_and_unrepresentable_defaults(self):
        for prop, invalid in [
            ({"type": "string", "default": 123}, True),
            ({"type": "boolean", "default": None}, True),
            ({"type": ["boolean", "null"], "default": None}, False),
            ({"type": "integer", "default": 1.5}, True),
            ({"type": "integer", "default": 2**64}, False),
            ({"type": "integer", "minimum": -2, "default": -(2**64)}, True),
            ({"type": "integer", "maximum": 0, "default": 2**64}, True),
            ({"type": "integer", "minimum": 0, "default": 2**64}, False),
        ]:
            with self.subTest(prop=prop):
                result = self.invoke(obj({"x": prop}), "--warnings-as-errors=schema-quality")
                self.assertEqual(result.returncode, int(invalid), result.stderr)
                self.assertEqual(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default",
                                                "schema-quality", "schema", "error"), invalid)

    def test_integer_default_exponents(self):
        for number, invalid in [("1.20e1", False), ("1e-99999999999999999999", True),
                                ("1e99999999999999999999", False), ("-1e99999999999999999999", True),
                                ("0e-99999999999999999999", False)]:
            with self.subTest(number=number):
                text = '{"type":"object","properties":{"x":{"type":"integer","minimum":0,"default":' + number + '}}}'
                result = subprocess.run([self.exe, "-", "--warnings-as-errors=schema-quality"], input=text,
                                        text=True, capture_output=True, timeout=30)
                self.assertEqual(result.returncode, int(invalid), result.stderr)
                self.assertEqual(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default",
                                                "schema-quality", "schema", "error"), invalid)

    def invoke_text(self, text, *args):
        return subprocess.run([self.exe, "-", *args], input=text, capture_output=True, text=True, timeout=30)

    def test_number_types(self):
        number = {"type": "number"}
        for language, document, options, base in self.languages(
                lambda _: {"p": number, "q": {**number, "minimum": 0}, "a": {"type": "array", "items": number},
                           "m": dictionary(number)}, lambda _: {}):
            with self.subTest(language=language):
                result = self.invoke(document, *options)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("::std::optional<double> p{};", result.stdout)
                self.assertIn("::std::optional<::std::vector<double>> a{};", result.stdout)
                self.assertIn("::std::optional<::std::map<::std::string, double>> m{};", result.stdout)
                self.assertIn("::yyjson::field(\"q\", ::yyjson::minimum(0))", result.stdout)
                # A number outside the range of double fails the whole read, so no field warns about it.
                self.assertNotIn("rejects-valid", result.stderr)
        nullable = {"3.0.3": {**number, "nullable": True}, "3.1.1": {"type": ["number", "null"]},
                    "2020-12": {"type": ["null", "number"]}}
        for language, schema in nullable.items():
            for document, options in self.number_documents(language, {"n": schema}):
                with self.subTest(nullable=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("::std::optional<::yyjson::nullable<double>> n{};", result.stdout)
        for version in ("3.0.3", "3.1.1"):
            schemas = {"Price": {**number, "minimum": 0.5, "default": 1},
                       "Root": obj({"p": {"$ref": "#/components/schemas/Price"}})}
            with self.subTest(component=version):
                result = self.invoke(openapi(version, schemas), "--input=openapi")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("double", result.stdout)
                self.assertIn("::yyjson::minimum(0.5)", result.stdout)
        for kinds in (["integer", "number"], ["number", "string"]):
            with self.subTest(kinds=kinds):
                result = self.invoke(obj({"x": {"type": kinds}}))
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("<stdin>#/properties/x/type: unsupported property type", result.stderr)
        for keyword, value in (("format", "double"), ("multipleOf", 0.5)):
            for language, document, options, base in self.languages(lambda _: {"x": {**number, keyword: value}},
                                                                    lambda _: {}):
                with self.subTest(keyword=keyword, language=language):
                    result = self.invoke(document, *options)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn("<stdin>#" + base + "/properties/x/" + keyword + ": unsupported keyword",
                                  result.stderr)

    def number_documents(self, language, properties):
        if language == "2020-12":
            yield obj(properties), []
        else:
            yield openapi(language, {"Root": obj(properties)}), ["--input=openapi"]

    def number_text(self, keywords, language="2020-12"):
        prop = '{"type":"number",' + keywords + '}'
        if language == "draft7":
            return '{"$schema":"' + DRAFT7 + '","type":"object","properties":{"x":' + prop + '}}'
        if language == "2020-12":
            return '{"type":"object","properties":{"x":' + prop + '}}'
        return ('{"openapi":"' + language + '","info":{"title":"t","version":"1"},"paths":{},'
                '"components":{"schemas":{"Root":{"type":"object","properties":{"x":' + prop + '}}}}}')

    def test_number_bounds(self):
        kept = "expected a number bound that a double keeps as written"
        for text, literal in [("0.5", "0.5"), ("5.0", "5"), ("5e0", "5"), ("-0.0", "0"), ("1e20", "1e+20"),
                              ("-1e20", "-1e+20"), ("1e-300", "1e-300"), ("0.1", "0.1"),
                              ("18446744073709552000", "18446744073709552000.0"),
                              ("-18446744073709552000", "-18446744073709552000.0"),
                              ("18446744073709551615", "18446744073709551615ULL"),
                              ("12345678901234567000", "12345678901234567000ULL"),
                              ("9223372036854775807", "9223372036854775807"),
                              ("-9223372036854775808", "(-9223372036854775807LL - 1)"),
                              ("1.7976931348623157e308", "1.7976931348623157e+308")]:
            for key in ("minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum"):
                with self.subTest(text=text, key=key):
                    result = self.invoke_text(self.number_text('"' + key + '":' + text))
                    self.assertEqual(result.returncode, 0, result.stderr)
                    name = re.sub(r"([A-Z])", lambda m: "_" + m.group(1).lower(), key)
                    self.assertIn("::yyjson::" + name + "(" + literal + ")", result.stdout)
        for keywords, pointer, message in [
            ('"minimum":1.00000000000000001', "minimum", kept),
            ('"maximum":18446744073709551616', "maximum", kept),
            ('"maximum":-18446744073709551615', "maximum", kept),
            ('"exclusiveMinimum":-9223372036854776000', "exclusiveMinimum", kept),
            ('"maximum":-9.223372036854776e18', "maximum", kept),
            ('"minimum":1e400', "minimum", kept),
            ('"maximum":-1e400', "maximum", kept),
            ('"exclusiveMinimum":4.9e-325', "exclusiveMinimum", kept),
            ('"minimum":"1"', "minimum", "expected a number bound"),
            ('"minimum":2,"maximum":1', "maximum", "empty number interval"),
            ('"exclusiveMinimum":1,"maximum":1', "maximum", "empty number interval"),
            ('"minimum":0.5,"exclusiveMaximum":0.5', "exclusiveMaximum", "empty number interval"),
            ('"minimum":1e20,"exclusiveMaximum":100000000000000000000', "exclusiveMaximum", "empty number interval"),
            ('"minimum":18446744073709551615,"maximum":12345678901234567000', "maximum", "empty number interval"),
            ('"minimum":1,"exclusiveMinimum":0', "exclusiveMinimum", "combined bounds are not supported"),
        ]:
            for language in ("2020-12", "3.1.1", "draft7"):
                with self.subTest(keywords=keywords, language=language):
                    result = self.invoke_text(self.number_text(keywords, language),
                                              *(["--input=openapi"] if language == "3.1.1" else []))
                    self.assertEqual(result.returncode, 1, result.stdout)
                    base = "/components/schemas/Root" if language == "3.1.1" else ""
                    self.assertIn("<stdin>#" + base + "/properties/x/" + pointer + ": " + message, result.stderr)
        for keywords in ('"minimum":1,"maximum":1', '"minimum":0.5,"maximum":0.5',
                         '"exclusiveMinimum":1,"exclusiveMaximum":1.0000000000000002',
                         '"exclusiveMinimum":9007199254740995,"maximum":9007199254740996',
                         '"minimum":1e20,"maximum":100000000000000000000', '"minimum":-1,"exclusiveMaximum":-0.5'):
            with self.subTest(accepted=keywords):
                result = self.invoke_text(self.number_text(keywords))
                self.assertEqual(result.returncode, 0, result.stderr)
        result = self.invoke_text(self.number_text('"minimum":1,"exclusiveMinimum":true', "3.0.3"),
                                  "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::yyjson::exclusive_minimum(1)", result.stdout)
        for keywords in ('"exclusiveMinimum":1', '"minimum":1,"exclusiveMinimum":1'):
            with self.subTest(openapi30=keywords):
                result = self.invoke_text(self.number_text(keywords, "3.0.3"), "--input=openapi")
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("expected a boolean with a matching bound", result.stderr)

    def test_number_defaults(self):
        cannot = "the field cannot hold this default"
        for keywords, init in [('"default":0', "0.0"), ('"default":-0', "-0.0"), ('"default":1e300', "1e+300"),
                               ('"default":2.5', "2.5"), ('"default":0.1', "0.1"), ('"default":-3', "-3.0"),
                               ('"default":18446744073709552000', "18446744073709552000.0"),
                               ('"default":-9223372036854776000', "-9223372036854776000.0"),
                               ('"default":1,"maximum":1', "1.0"), ('"default":0.5,"exclusiveMinimum":0', "0.5")]:
            with self.subTest(keywords=keywords):
                result = self.invoke_text(self.number_text(keywords), "--warnings-as-errors")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("double x{" + init + "};", result.stdout)
        for keywords, invalid, held in [
            ('"default":0.10000000000000001', False, False),
            ('"default":1e400', False, False),
            ('"default":-1e400,"minimum":0', True, False),
            ('"default":4.9e-325,"exclusiveMinimum":0', False, False),
            ('"default":9007199254740993', False, False),
            ('"default":1000000000000000100,"maximum":1000000000000000100', False, False),
            ('"default":9007199254740993,"maximum":9007199254740992', True, False),
            ('"default":2,"maximum":1.5', True, True),
            ('"default":1,"exclusiveMaximum":1', True, True),
            ('"default":"1"', True, False),
            ('"default":true', True, False),
            ('"default":null', True, False),
        ]:
            with self.subTest(keywords=keywords):
                result = self.invoke_text(self.number_text(keywords))
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(has_diagnostic(result.stderr, "<stdin>", "/properties/x/default",
                                                "schema-quality", "schema"), invalid)
                self.assertEqual(cannot in result.stderr, not held)
                self.assertEqual("::std::optional<double> x{};" in result.stdout, not held)
        for document, options in self.number_documents("3.1.1", {"x": {"type": ["number", "null"], "default": None}}):
            result = self.invoke(document, *options, "--warnings-as-errors")
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("::yyjson::nullable<double> x{};", result.stdout)
        result = self.invoke(obj({"x": {"type": "number", "default": 1.5}}, "x"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("double x{1.5};", result.stdout)
        result = self.invoke(obj({"x": {"type": "number", "default": 1.5}}), "--model=write")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("::std::optional<double> x{};", result.stdout)

    def test_explicit_openapi_mode(self):
        doc = openapi("3.1.1", {"A-B": obj({}), "A_B": obj({}), "Unused": obj({})})
        self.assertIn("--input=openapi", self.invoke(doc).stderr)
        custom = self.invoke({**obj({}), "openapi": "custom keyword"})
        self.assertNotIn("--input=openapi", custom.stderr)
        for args in (("--root-name", "T", "--input=openapi"), ("--input=openapi", "--root-name", "T")):
            result = self.invoke(doc, *args)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, "")
        result = self.invoke(doc, "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        for name in ("A_B", "A_B_2", "Unused"):
            self.assertIn("struct " + name + "\n", result.stdout)
        self.assertNotIn("Root", result.stdout)
        yaml = subprocess.run([self.exe, "-", "--input=openapi"], input="openapi: 3.1.1\n",
                              text=True, capture_output=True, timeout=30)
        self.assertNotEqual(yaml.returncode, 0)
        self.assertIn("Convert YAML to JSON", yaml.stderr)
        self.assertIn("https://yosh-matsuda.github.io/cpp-yyjson/schema-input/#yaml-input", yaml.stderr)

    def expect_nesting(self, document, code, location=None, *args):
        text = document if isinstance(document, str) else json.dumps(document)
        result = subprocess.run([self.exe, "-", *args], input=text, capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, code, result.stderr)
        if code:
            self.assertIn(location + ": schema nesting exceeds 100 levels", result.stderr)

    def test_nesting_counts_every_use_of_a_definition(self):
        sub = {"type": "object", "properties": {"s": {"type": "string"}}}
        x = "/properties/x"

        def ref(name):
            return {"$ref": "#/$defs/" + name}

        def schema(definitions, root):
            return {"$schema": DIALECT, "$defs": definitions, **root}

        for levels, code in ((97, 0), (98, 1)):
            for shallow in ("a", "z"):
                with self.subTest(levels=levels, shallow=shallow):
                    root = obj({shallow: ref("Sub"), "b": wrap(levels, ref("Sub"))})
                    self.expect_nesting(schema({"Sub": sub}, root), code, "<stdin>#/properties/b" + x * levels + "/$ref")
        chain = {"D0": sub, **{f"D{i}": {"type": "object", "properties": {"x": ref(f"D{i - 1}")}} for i in range(1, 50)}}
        for last, code in ((48, 0), (49, 1)):
            with self.subTest(chain=last):
                root = obj({"a": ref("D1"), "b": ref(f"D{last}")})
                self.expect_nesting(schema(chain, root), code, "<stdin>#/properties/b/$ref")
        for pad, code in ((97, 0), (98, 1)):
            with self.subTest(pad=pad):
                back = {"type": "object", "properties": {"back": {"$ref": "#"}, "pad": wrap(pad, {"type": "string"})}}
                self.expect_nesting(schema({"M": back}, obj({"next": ref("M")})), code,
                                    "<stdin>#/properties/next/$ref")
        # A definition that is too deep by itself fails inside its body; a reuse that adds the levels fails at the use.
        for levels, location in ((101, "<stdin>#/$defs/M" + x * 101), (100, "<stdin>#/properties/p/$ref")):
            with self.subTest(body=levels):
                self.expect_nesting(schema({"M": wrap(levels, {"type": "string"})}, obj({"p": ref("M")})), 1, location)
        for height, code in ((98, 0), (99, 1)):
            with self.subTest(height=height):
                self.expect_nesting(schema({"S": wrap(height, {"type": "string"})}, {"oneOf": [ref("S")]}), code,
                                    "<stdin>#/oneOf/0/$ref")
        for levels, code in ((100, 0), (101, 1)):
            with self.subTest(self_reference=levels):
                self.expect_nesting(schema({}, wrap(levels, {"$ref": "#"})), code, "<stdin>#" + x * 101)

        long_chain = {f"D{i}": {"type": "object", "properties": {"x": ref(f"D{i + 1}")}} for i in range(19999)}
        long_chain["D19999"] = obj({})
        with self.subTest(long_chain=len(long_chain)):
            self.expect_nesting(schema(long_chain, obj({"x": ref("D0")})), 1, "<stdin>#/properties/x/$ref")
        levels = 100000
        deep = '{"type":"object","properties":{"x":' * levels + '{"type":"string"}' + "}}" * levels
        prefix = '{"$schema":"' + DIALECT + '",'
        with self.subTest(inline=levels):
            self.expect_nesting(prefix + deep[1:], 1, "<stdin>#" + x * 101)
        with self.subTest(unused=levels):
            self.expect_nesting(prefix + '"type":"object","$defs":{"U":' + deep + "}}", 1,
                                "<stdin>#/$defs/U" + x * 101)

    def test_null_union_nesting(self):
        # The other alternative of a union with null adds one level, as each alternative of a union does.
        null = {"type": "null"}
        string = {"type": "string"}
        x = "/properties/x"
        for language, defs, base in ((DIALECT, "$defs", "#/$defs/"), (DRAFT7, "definitions", "#/definitions/")):
            def doc(root, **definitions):
                return {"$schema": language, defs: definitions, **root}
            ref = {"$ref": base + "Sub"}
            for levels, code in ((99, 0), (100, 1)):
                with self.subTest(language=language, inline=levels):
                    self.expect_nesting(doc(wrap(levels, {"anyOf": [string, null]})), code,
                                        "<stdin>#" + x * levels + "/anyOf/0")
            # A reuse deeper than the first use counts the levels inside the definition. Draft-07 makes the
            # struct at its first use, so the error can point inside the definition.
            limit = 96 if language == DIALECT else 97
            for levels, code in ((limit, 0), (limit + 1, 1)):
                for shallow in ("a", "z"):
                    with self.subTest(language=language, reuse=levels, shallow=shallow):
                        root = obj({shallow: ref, "b": wrap(levels, ref)})
                        at = "<stdin>#/properties/b" + x * levels + "/$ref" if language == DIALECT else ""
                        self.expect_nesting(doc(root, Sub=obj({"u": {"oneOf": [null, string]}})), code, at)
        for levels, code in ((96, 0), (97, 1)):
            for shallow in ("a", "z"):
                with self.subTest(beside_reference=levels, shallow=shallow):
                    union = {"anyOf": [{"$ref": "#/$defs/Sub"}, null]}
                    root = obj({shallow: {"$ref": "#/$defs/Sub"}, "b": wrap(levels, union)})
                    self.expect_nesting({"$schema": DIALECT, "$defs": {"Sub": obj({"s": string})}, **root}, code,
                                        "<stdin>#/properties/b" + x * levels + "/anyOf/0/$ref")

    def test_draft7_shared_branch_depth(self):
        choice = {"type": "string", "anyOf": [{"const": "a"}, {"minLength": 2}]}
        groups = {**obj({"s": {"type": "string"}}),
                  "oneOf": [{"required": ["s"], "properties": {"s": True}}]}
        ref = {"$ref": "#/definitions/Sub"}
        for sub in (obj({"s": choice}), groups):
            for levels, code in ((97, 0), (98, 1)):
                for shallow in ("a", "z"):
                    with self.subTest(sub=sub, levels=levels, shallow=shallow):
                        schema = {"$schema": DRAFT7, "definitions": {"Sub": sub},
                                  **obj({shallow: ref, "b": wrap(levels, ref)})}
                        result = self.invoke(schema)
                        self.assertEqual(result.returncode, code, result.stderr)
                        if code:
                            self.assertIn("schema nesting exceeds 100 levels", result.stderr)

        definitions = {"Sub": obj({"s": choice}), "Outer": obj({"inner": ref})}
        outer = {"$ref": "#/definitions/Outer"}
        schema = {"$schema": DRAFT7, "definitions": definitions,
                  **obj({"a": ref, "b": outer, "c": wrap(97, outer)})}
        result = self.invoke(schema)
        self.assertEqual(result.returncode, 1)
        self.assertIn("schema nesting exceeds 100 levels", result.stderr)

    def test_shared_depth_in_omitted_schemas(self):
        string = {"type": "string"}
        array = {"type": "array", "items": string}
        universal = {"type": "object", "patternProperties": {".*": string}}
        dropped = {"type": "object", "properties": {"s": string}, "patternProperties": {"^x": array}}
        for dialect, defs in ((DIALECT, "$defs"), (DRAFT7, "definitions")):
            ref = {"$ref": f"#/{defs}/Sub"}
            for sub, height, options in (
                    (obj({"m": {**universal, "additionalProperties": array}}), 3, []),
                    (obj({"m": {**universal, "additionalProperties": {"not": string}}}), 3, []),
                    (dropped, 2, ["--no-pattern"])):
                for total in (100, 101):
                    levels = total - height - 1 - (dialect == DIALECT)
                    for shallow in ("a", "z"):
                        with self.subTest(dialect=dialect, sub=sub, total=total, shallow=shallow):
                            root = obj({shallow: ref, "b": wrap(levels, ref)})
                            result = self.invoke({"$schema": dialect, defs: {"Sub": sub}, **root}, *options)
                            self.assertEqual(result.returncode, int(total > 100), result.stderr)
                            if total > 100:
                                self.assertIn("schema nesting exceeds 100 levels", result.stderr)

    def test_array_nesting(self):
        def items(levels, leaf):
            for _ in range(levels):
                leaf = {"type": "array", "items": leaf}
            return leaf

        string = {"type": "string"}
        sub = obj({"s": string})
        at = "<stdin>#/properties/"
        for levels, code in ((99, 0), (100, 1)):
            with self.subTest(inline=levels):
                self.expect_nesting({"$schema": DIALECT, **obj({"x": items(levels, string)})}, code,
                                    at + "x" + "/items" * levels)
        for levels, code in ((98, 0), (99, 1)):
            with self.subTest(element_object=levels):
                self.expect_nesting({"$schema": DIALECT, **obj({"x": items(levels, sub)})}, code,
                                    at + "x" + "/items" * levels + "/properties/s")
        for levels, code in ((97, 0), (98, 1)):
            for shallow in ("a", "z"):
                with self.subTest(reuse=levels, shallow=shallow):
                    root = obj({shallow: {"$ref": "#/$defs/Sub"}, "b": items(levels, {"$ref": "#/$defs/Sub"})})
                    self.expect_nesting({"$schema": DIALECT, "$defs": {"Sub": sub}, **root}, code,
                                        at + "b" + "/items" * levels + "/$ref")
        for levels, code in ((99, 0), (100, 1)):
            with self.subTest(draft7_inline=levels):
                result = self.invoke({"$schema": DRAFT7, **obj({"x": items(levels, string)})})
                self.assertEqual(result.returncode, code, result.stderr)
                if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        for levels, code in ((98, 0), (99, 1)):
            for shallow in ("a", "z"):
                with self.subTest(draft7_reuse=levels, shallow=shallow):
                    root = obj({shallow: {"$ref": "#/definitions/Sub"}, "b": items(levels, {"$ref": "#/definitions/Sub"})})
                    result = self.invoke({"$schema": DRAFT7, "definitions": {"Sub": sub}, **root})
                    self.assertEqual(result.returncode, code, result.stderr)
                    if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        # A shared definition counts the levels of its array field when it is reused deeper.
        listed = obj({"l": {"type": "array", "items": string}})
        for levels, code in ((97, 0), (98, 1)):
            for shallow in ("a", "z"):
                with self.subTest(draft7_shared_array=levels, shallow=shallow):
                    root = obj({shallow: {"$ref": "#/definitions/Sub"}, "b": items(levels, {"$ref": "#/definitions/Sub"})})
                    result = self.invoke({"$schema": DRAFT7, "definitions": {"Sub": listed}, **root})
                    self.assertEqual(result.returncode, code, result.stderr)
                    if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)

    def test_map_nesting(self):
        def maps(levels, leaf):
            for _ in range(levels):
                leaf = dictionary(leaf)
            return leaf

        def extras(levels, leaf):
            for _ in range(levels):
                leaf = {"type": "object", "properties": {"k": {"type": "string"}}, "additionalProperties": leaf}
            return leaf

        string = {"type": "string"}
        sub = obj({"s": string})
        at = "<stdin>#/properties/"
        ap = "/additionalProperties"
        for levels, code in ((99, 0), (100, 1)):
            with self.subTest(inline=levels):
                self.expect_nesting({"$schema": DIALECT, **obj({"x": maps(levels, string)})}, code,
                                    at + "x" + ap * levels)
            with self.subTest(extras=levels):
                self.expect_nesting({"$schema": DIALECT, **obj({"x": extras(levels, string)})}, code,
                                    at + "x" + ap * (levels - 1) + "/properties/k")
            for dialect in (DRAFT7, DIALECT):
                with self.subTest(mixed=levels, dialect=dialect):
                    mixed = maps(levels // 2, {"type": "array", "items": maps(levels - levels // 2 - 1, string)})
                    result = self.invoke({"$schema": dialect, **obj({"x": mixed})})
                    self.assertEqual(result.returncode, code, result.stderr)
                    if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        for levels, code in ((98, 0), (99, 1)):
            with self.subTest(value_object=levels):
                self.expect_nesting({"$schema": DIALECT, **obj({"x": maps(levels, sub)})}, code,
                                    at + "x" + ap * levels + "/properties/s")
        for levels, code in ((97, 0), (98, 1)):
            for shallow in ("a", "z"):
                with self.subTest(reuse=levels, shallow=shallow):
                    root = obj({shallow: {"$ref": "#/$defs/Sub"}, "b": maps(levels, {"$ref": "#/$defs/Sub"})})
                    self.expect_nesting({"$schema": DIALECT, "$defs": {"Sub": sub}, **root}, code,
                                        at + "b" + ap * levels + "/$ref")
        # A shared struct counts the levels below its typed extra value when it is reused deeper.
        deeper = {"type": "object", "properties": {"s": string}, "additionalProperties": obj({"t": string})}
        for levels, code in ((96, 0), (97, 1)):
            for shallow in ("a", "z"):
                with self.subTest(reuse_extra=levels, shallow=shallow):
                    root = obj({shallow: {"$ref": "#/$defs/Sub"}, "b": maps(levels, {"$ref": "#/$defs/Sub"})})
                    self.expect_nesting({"$schema": DIALECT, "$defs": {"Sub": deeper}, **root}, code,
                                        at + "b" + ap * levels + "/$ref")
        for levels, code in ((99, 0), (100, 1)):
            with self.subTest(draft7_inline=levels):
                result = self.invoke({"$schema": DRAFT7, **obj({"x": maps(levels, string)})})
                self.assertEqual(result.returncode, code, result.stderr)
                if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        # A shared draft-07 struct counts the levels of its typed extra value or map property when it is reused deeper.
        listed = {"type": "object", "properties": {"s": string},
                  "additionalProperties": {"type": "array", "items": string}}
        for levels, code in ((97, 0), (98, 1)):
            for shallow in ("a", "z"):
                for kind, sub_schema in (("extra", listed), ("map", obj({"m": dictionary(string)}))):
                    with self.subTest(draft7_shared=kind, levels=levels, shallow=shallow):
                        root = obj({shallow: {"$ref": "#/definitions/Sub"},
                                    "b": maps(levels, {"$ref": "#/definitions/Sub"})})
                        result = self.invoke({"$schema": DRAFT7, "definitions": {"Sub": sub_schema}, **root})
                        self.assertEqual(result.returncode, code, result.stderr)
                        if code: self.assertIn("schema nesting exceeds 100 levels", result.stderr)
        levels = 100000
        deep = '{"type":"object","additionalProperties":' * levels + '{"type":"string"}' + "}" * levels
        with self.subTest(deep_inline=levels):
            self.expect_nesting('{"$schema":"' + DIALECT + '",' + deep[1:], 1, "<stdin>#" + ap * 101)

    def test_openapi_nesting_counts_every_use_of_a_component(self):
        sub = {"type": "object", "properties": {"s": {"type": "string"}}}
        x = "/properties/x"
        at = "<stdin>#/components/schemas/"

        def ref(name):
            return {"$ref": "#/components/schemas/" + name}

        def check(version, schemas, code, location=None):
            self.expect_nesting(openapi(version, schemas), code, location and at + location, "--input=openapi")

        for version in ("3.0.3", "3.1.0"):
            for name in ("A", "Z"):
                for levels, code in ((98, 0), (99, 1)):
                    with self.subTest(version=version, name=name, levels=levels):
                        check(version, {"Sub": sub, name: obj({"p": ref("Sub")}), "M": wrap(levels, ref("Sub"))},
                              code, "M" + x * levels + "/$ref")
                # A nullable object is one level, whether it is generated first or through an alias.
                for levels, code in ((99, 0), (100, 1)):
                    with self.subTest(version=version, alias=name, levels=levels):
                        nullable = wrap(levels, obj({}))
                        if version == "3.0.3":
                            nullable["nullable"] = True
                        else:
                            nullable["type"] = ["object", "null"]
                        check(version, {name: ref("M"), "M": nullable}, code, name + "/$ref")

        # Inside a cycle, the component that is generated first decides which reference becomes indirect.
        for levels, first, last in ((96, 0, 0), (97, 0, 1), (98, 0, 1), (99, 1, 1)):
            for name, code in (("A", first), ("Z", last)):
                with self.subTest(cycle=levels, name=name):
                    check("3.1.0", {name: ref("M"), "B": ref("N"), "D": wrap(levels, ref("N")),
                                    "M": obj({"next": ref("N")}), "N": obj({"next": ref("M")})},
                          code, "D" + x * levels + "/$ref")
        with self.subTest(keep_promotion=True):
            check("3.1.0", {"A": wrap(50, ref("U")), "U": {"oneOf": [obj({"back": ref("A")}), obj({})]}}, 0)
        for name in ("A", "S"):
            for levels, code in ((99, 0), (100, 1)):
                with self.subTest(scalar=name, levels=levels):
                    check("3.1.0", {name: {"type": "string"}, "M": wrap(levels, ref(name))},
                          code, "M" + x * levels + "/$ref")
        for inline, height, location in ((99, 98, None), (100, 98, "U/anyOf/0" + x * 100), (99, 99, "U/anyOf/1/$ref")):
            with self.subTest(inline=inline, height=height):
                check("3.1.0", {"T": wrap(height, {"type": "string"}),
                                "U": {"anyOf": [wrap(inline, {"type": "string"}), ref("T")]}},
                      int(location is not None), location)
        # The generator counts an inline alternative one level below its union, also in a referenced component.
        for name in ("A", "Z"):
            for levels, code in ((97, 0), (98, 1)):
                with self.subTest(union=name, levels=levels):
                    check("3.1.0", {name: wrap(levels, ref("U")), "U": {"anyOf": [wrap(1, {"type": "string"})]}},
                          code, name + x * levels + "/$ref")
        spokes = {f"S{i}": obj({"parent": ref("Hub")}) for i in range(60)}
        with self.subTest(hub=len(spokes)):
            check("3.1.0", {"Hub": obj({f"s{i}": ref(f"S{i}") for i in range(60)}), **spokes}, 0)
        for size, code in ((30, 0), (60, 1)):
            with self.subTest(ring=size):
                ring = {f"R{i}": obj({"next": ref(f"R{(i + 1) % size}")}) for i in range(size)}
                check("3.1.0", ring, code, "R0/properties/next/$ref")

    def test_external_names_follow_reference_order(self):
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            item = {"$ref": "b.json#/$defs/Item"}
            (work / "x.json").write_text(json.dumps({"$defs": {"Wrap": obj({"i": item})}}))
            for name in ("a", "b"):
                (work / (name + ".json")).write_text(json.dumps({"$defs": {"Item": obj({"from_" + name: {"type": "string"}})}}))
            root = obj({"p": {"$ref": "x.json#/$defs/Wrap"}, "q": {"$ref": "a.json#/$defs/Item"}})
            (work / "root.json").write_text(json.dumps({"$schema": DIALECT, **root}))
            result = subprocess.run([self.exe, "root.json"], cwd=work, text=True, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("from_b", result.stdout.split("struct Item\n", 1)[1].split("};", 1)[0])
            self.assertIn("from_a", result.stdout.split("struct Item_2\n", 1)[1].split("};", 1)[0])

    def test_external_definition_lookup(self):
        flag = {"type": "boolean"}
        with self.temporary_directory() as directory:
            work = Path(directory).resolve()
            ext = str(work / "ext.json")

            def generate(document, root, *options):
                (work / "ext.json").write_text(document if isinstance(document, str) else json.dumps(document))
                (work / "root.json").write_text(json.dumps(root))
                return subprocess.run([self.exe, "root.json", *options], cwd=work, text=True,
                                      capture_output=True, timeout=30)

            def declaration(header, field):
                type_name = re.search(r"::(\w+)>? " + field + r"\{", header).group(1)
                return type_name, header.split("struct " + type_name + "\n", 1)[1].split("};", 1)[0]

            definitions = {"a/b": obj({"slash": flag}), "a~b": obj({"tilde": flag}), "A": obj({"plain": flag}),
                           "": obj({"empty": flag})}
            expected = {"s": ("a_b", "slash"), "t": ("a_b_2", "tilde"), "u": ("A", "plain"),
                        "e": ("value_2", "empty")}
            for api, prefix in ((False, "/$defs/"), (False, "/%24defs/"), (True, "/components/schemas/")):
                with self.subTest(prefix=prefix):
                    refs = {"s": "a~1b", "t": "a~0b", "u": "%41", "e": ""}
                    root = obj({k: {"$ref": "ext.json#" + prefix + v} for k, v in refs.items()})
                    if api:
                        result = generate(openapi("3.1.1", definitions), openapi("3.1.1", {"Root": root}),
                                          "--input=openapi")
                    else:
                        result = generate({"$defs": definitions}, {"$schema": DIALECT, **root})
                    self.assertEqual(result.returncode, 0, result.stderr)
                    for field, (type_name, member) in expected.items():
                        found, body = declaration(result.stdout, field)
                        self.assertEqual(found, type_name, field)
                        self.assertIn(member, body, field)

            whole = {"$schema": DIALECT, **obj({"whole": flag}), "$defs": []}
            unresolved = "/$ref: unsupported or unresolved reference to " + ext
            failures = [
                (None, {"$defs": definitions}, {"x": "ext.json#/$defs/a/b"}, "/x" + unresolved + "#/$defs/a/b"),
                (None, {"$defs": definitions}, {"a": "ext.json#/$defs/A", "m": "ext.json#/$defs/Missing"},
                 "/m" + unresolved + "#/$defs/Missing"),
                (None, '{"$defs": {"A": ' + json.dumps(obj({})) + ', "B": {}, "B": {}}}', {"a": "ext.json#/$defs/A"},
                 ext + "#/$defs/B: duplicate key"),
                (None, whole, {"w": "ext.json", "x": "ext.json#/$defs/X"}, ext + "#/$defs: expected an object"),
                ("3.1.1", openapi("3.1.1", definitions), {"w": "ext.json"}, "/w" + unresolved + "#\n"),
                ("3.0.3", {"$defs": definitions}, {"w": "ext.json#/$defs/A"}, "/w" + unresolved + "#/$defs/A"),
            ]
            for version, document, refs, message in failures:
                with self.subTest(message=message):
                    root = obj({k: {"$ref": v} for k, v in refs.items()})
                    if version:
                        result = generate(document, openapi(version, {"Root": root}), "--input=openapi")
                    else:
                        result = generate(document, {"$schema": DIALECT, **root})
                    self.assertEqual(result.returncode, 1, result.stderr)
                    self.assertIn(message, result.stderr)
            result = generate(whole, {"$schema": DIALECT, **obj({"w": {"$ref": "ext.json"}})})
            self.assertEqual(result.returncode, 0, result.stderr)
            found, body = declaration(result.stdout, "w")
            self.assertEqual(found, "ext")
            self.assertIn("whole", body)

    def test_external_definitions_scale_linearly(self):
        count = 10000
        leaf = obj({"v": {"type": "boolean"}})
        for api, base in ((False, "#/$defs/"), (True, "#/components/schemas/")):
            with self.subTest(openapi=api), self.temporary_directory() as directory:
                work = Path(directory).resolve()
                schemas = {f"D{i}": leaf for i in range(count)}
                schemas["Root"] = obj({f"p{i}": {"$ref": f"{base}D{i}"} for i in range(count)})
                if api:
                    entry = {"Entry": {"$ref": "ext.json" + base + "Root"}}
                    ext, root = openapi("3.1.1", schemas), openapi("3.1.1", entry)
                else:
                    ext, root = {"$defs": schemas}, {"$schema": DIALECT, "$ref": "ext.json#/$defs/Root"}
                (work / "ext.json").write_text(json.dumps(ext))
                (work / "root.json").write_text(json.dumps(root))
                args = [self.exe, "root.json", "--cpp26", *(["--input=openapi"] if api else [])]
                result = subprocess.run(args, cwd=work, text=True, capture_output=True, timeout=30)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f" D{count - 1}\n{{", result.stdout)

    def test_openapi_dialects_and_references(self):
        node = {"$ref": "#/components/schemas/B"}
        for version, schema, location in [
            ("3.2.0", obj({}), "/openapi"),
            ("2.0", obj({}), "/openapi"),
            ("3.0.3", obj({"p": {"type": ["boolean", "null"]}}), "/components/schemas/A/properties/p/type"),
            ("3.0.3", {"type": "integer", "minimum": 1, "exclusiveMinimum": 1}, "/components/schemas/A/exclusiveMinimum"),
            ("3.1.1", {"type": "integer", "exclusiveMinimum": True}, "/components/schemas/A/exclusiveMinimum"),
            ("3.1.1", {**node, "maxProperties": 0}, "/components/schemas/A/maxProperties"),
            ("3.1.1", {"$ref": "external.json#/B"}, "/components/schemas/A/$ref"),
            ("3.1.1", {"$ref": "#/components/schemas/B/properties"}, "/components/schemas/A/$ref"),
            ("3.1.1", {"$ref": "#/components/schemas/A"}, "/components/schemas/A/$ref"),
            ("3.1.1", {"oneOf": [node, {"$ref": "#/components/schemas/C"}]}, "/components/schemas/A/oneOf/1"),
            ("3.1.1", {"$schema": "unknown"}, "/components/schemas/A/$schema"),
        ]:
            with self.subTest(version=version, schema=schema):
                result = self.invoke(openapi(version, {"A": schema, "B": obj({}), "C": node}), "--input=openapi")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("<stdin>#" + location + ":", result.stderr)
                self.assertEqual(result.stdout, "")
        doc = {**openapi("3.1.1", {}), "jsonSchemaDialect": "unknown"}
        self.assertIn("<stdin>#/jsonSchemaDialect:", self.invoke(doc, "--input=openapi").stderr)

    def test_documented_yaml_conversion(self):
        def example(site):
            source = (ROOT / "docs" / site / "schema-input.md").read_text(encoding="utf-8")
            section = source.split("{ #yaml-input }", 1)[1].split("\n## ", 1)[0]
            return section.split("```yaml\n", 1)[1].split("\n```", 1)[0]

        yaml = example("site")
        self.assertEqual(yaml, example("site-ja"))
        converted = subprocess.run([sys.executable, ROOT / "tools/codegen/yaml_to_json.py"], input=yaml,
                                   capture_output=True, text=True, timeout=30, check=True)
        document = json.loads(converted.stdout)
        self.assertEqual(document["components"]["schemas"]["Mode"]["enum"], ["on", "off", "2026-01-01"])
        result = self.invoke(document, "--input=openapi", "--namespace", "api")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('::yyjson::enum_("on", "off", "2026-01-01")', result.stdout)

    def test_openapi_oneof_presence_is_local(self):
        default = obj({"x": {"type": "boolean", "default": False}})
        schemas = {"A": default, "Union": {"oneOf": [{"$ref": "#/components/schemas/A"}, obj({})]}, "Z": default}
        result = self.invoke(openapi("3.1.1", schemas), "--input=openapi")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/components/schemas/A/properties/x/default",
                                       "metadata-loss", "read"))
        self.assertNotIn("/schemas/Z/", result.stderr)

    def test_openapi_oneof_presence_reaches_map_values(self):
        item = obj({"a": {"type": "boolean", "default": False}})
        other = obj({"b": {"type": "boolean"}})
        for name in ("Item", "Zitem"):
            ref = {"$ref": "#/components/schemas/" + name}
            for label, first, second in (
                    ("map", obj({"map": dictionary(ref)}, "map"), obj({"map": dictionary(other)}, "map")),
                    ("extra", {"type": "object", "properties": {"k": {"type": "boolean"}}, "additionalProperties": ref},
                     obj({"x": other}))):
                with self.subTest(name=name, value=label):
                    schemas = {name: item, "Root": {"oneOf": [first, second]}}
                    result = self.invoke(openapi("3.1.1", schemas), "--input=openapi")
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertTrue(has_diagnostic(result.stderr, "<stdin>",
                                                   "/components/schemas/" + name + "/properties/a/default",
                                                   "metadata-loss", "read"))
                    self.assertIn("std::optional<bool> a{};", result.stdout)

    def overlap_diagnostics(self, document, pointer="/oneOf", *args, alone=True):
        result = self.invoke(document, *args)
        self.assertEqual(result.returncode, 0, result.stderr)
        found = [has_diagnostic(result.stderr, "<stdin>", pointer, category, operation)
                 for category, operation in (("accepts-invalid", "read"), ("output-unchecked", "write"))]
        self.assertEqual(found[0], found[1], result.stderr)
        self.assertLessEqual(result.stderr.count(pointer + ": "), 2, result.stderr)
        if alone:
            self.assertEqual(result.stderr.count("outside std::int64_t"), 2 if found[0] else 0, result.stderr)
        return found[0], result.stderr

    def test_oneof_overlap_outside_int64(self):
        integer, string, number = {"type": "integer"}, {"type": "string"}, {"type": "number"}
        open_object = {"type": "object"}

        def union(*alternatives, **defs):
            return {"$defs": defs, "oneOf": list(alternatives)} if defs else {"oneOf": list(alternatives)}

        found = {
            "no lower bound": union(obj({"n": {**integer, "maximum": 5}}), open_object),
            "no upper bound": union(obj({"n": {**integer, "minimum": 0}}), open_object),
            "exclusive bound missing": union(obj({"n": {**integer, "exclusiveMinimum": 0}}), open_object),
            "open alternative first": union(open_object, obj({"n": integer})),
            "additionalProperties true": union(obj({"n": integer}), {"type": "object", "additionalProperties": True}),
            "additionalProperties comment": union(obj({"n": integer}),
                                                  {"type": "object", "additionalProperties": {"$comment": "c"}}),
            "reference": union(obj({"n": {"$ref": "#/$defs/Box"}}), open_object, Box=obj({"v": integer})),
            "array element": union(obj({"n": {"type": "array", "items": integer}}), open_object),
            "map value": union(obj({"n": dictionary(integer)}), open_object),
            "extra value": union({"type": "object", "additionalProperties": integer},
                                 {"type": "object", "properties": {"m": open_object}, "additionalProperties": False}),
            "extra value and unknown key": union({"type": "object", "additionalProperties": integer}, open_object),
            "open value": union(obj({"n": obj({"v": integer})}), obj({"n": dictionary({})})),
            "comment value": union(obj({"n": obj({"v": integer})}), obj({"n": dictionary({"$comment": "c"})})),
            "deep open object": union(obj({"n": {"type": "array", "items": obj({"v": integer})}}),
                                      obj({"n": {"type": "array", "items": open_object}})),
            "shared null": union(obj({"k": {"type": "null"}, "n": integer}, "k"),
                                 {"type": "object", "properties": {"k": {"type": ["string", "null"],
                                                                         "enum": ["x", None]}}, "required": ["k"]}),
            "recursion": union({"$ref": "#/$defs/List"}, open_object,
                               List=obj({"next": {"$ref": "#/$defs/List"}, "n": integer})),
            "number holds the integer": union(obj({"n": integer}, "n"),
                                              {"type": "object", "properties": {"n": number}}),
            "number above int64": union(obj({"n": integer}, "n"),
                                        {"type": "object", "properties": {"n": {**number, "minimum": 0,
                                                                                "maximum": 2**63}}}),
            "number below int64": union(obj({"n": integer}, "n"),
                                        {"type": "object", "properties": {"n": {**number, "minimum": -1e19,
                                                                                "maximum": 0}}}),
            "number in a map": union(obj({"n": dictionary(integer)}, "n"), obj({"n": dictionary(number)})),
            "number shares the integer": union(obj({"k": integer, "s": string}, "k"),
                                               {"type": "object", "properties": {"k": number}, "required": ["k"]}),
            "union shares the string": union(obj({"k": {"anyOf": [string, {"type": "boolean"}]}, "n": integer}, "k"),
                                             {"type": "object", "properties": {"k": {**string, "enum": ["x"]}},
                                              "required": ["k"]}),
        }
        quiet = {
            "both bounds": union(obj({"n": {**integer, "minimum": 0, "maximum": 5}}), open_object),
            "exclusive bounds": union(obj({"n": {**integer, "exclusiveMinimum": 0, "exclusiveMaximum": 5}}),
                                      open_object),
            "anyOf": {"anyOf": [obj({"n": integer}), open_object]},
            "one alternative": union(obj({"n": integer})),
            "closed alternatives": union(obj({"n": integer}), obj({"s": string})),
            "both declare the integer": union(obj({"n": integer}, "n"),
                                              {"type": "object", "properties": {"n": integer}}),
            "closed by a required key": union(obj({"n": integer, "t": string}, "t"), obj({"n": open_object})),
            "required key of the open side": union(obj({"n": integer}),
                                                   {"type": "object", "properties": {"k": string}, "required": ["k"]}),
            "enum": union(obj({"kind": {**string, "enum": ["a"]}, "n": integer}, "kind"),
                          {"type": "object", "properties": {"kind": {**string, "enum": ["b"]}}, "required": ["kind"]}),
            "enum required by the open side": union(
                obj({"kind": {**string, "enum": ["a"]}, "n": integer}),
                {"type": "object", "properties": {"kind": {**string, "enum": ["b"]}}, "required": ["kind"]}),
            "types": union(obj({"kind": string, "n": integer}, "kind"),
                           {"type": "object", "properties": {"kind": {"type": "boolean"}}, "required": ["kind"]}),
            "null and string": union(obj({"k": {"type": "null"}, "n": integer}, "k"),
                                     {"type": "object", "properties": {"k": {"type": ["string", "null"],
                                                                             "enum": ["x"]}}, "required": ["k"]}),
            "recursion": union({"$ref": "#/$defs/List"}, open_object,
                               List=obj({"next": {"$ref": "#/$defs/List"}, "s": string})),
            "number within int64": union(obj({"n": integer}, "n"),
                                         {"type": "object", "properties": {"n": {
                                             **number, "minimum": -(2**63), "maximum": 2**63 - 1}}}),
            "number below 2**63": union(obj({"n": integer}, "n"),
                                        {"type": "object", "properties": {"n": {
                                            **number, "minimum": 0, "exclusiveMaximum": 2**63}}}),
            "number and string": union(obj({"k": string, "n": integer}, "k"),
                                       {"type": "object", "properties": {"k": number}, "required": ["k"]}),
            "union without the string": union(obj({"k": {"anyOf": [{"type": "boolean"}, {"type": "null"}, number]},
                                                   "n": integer}, "k"),
                                              {"type": "object", "properties": {"k": string}, "required": ["k"]}),
        }
        for expected, documents in ((True, found), (False, quiet)):
            for label, document in documents.items():
                with self.subTest(label=label):
                    self.assertEqual(self.overlap_diagnostics(document)[0], expected)

        document = found["no lower bound"]
        flagged, stderr = self.overlap_diagnostics(document, "/oneOf", "--model=write")
        self.assertTrue(flagged)
        self.assertIn("alternatives 0 and 1", stderr)
        self.assertIn("<stdin>#/oneOf/0/properties/n", stderr)
        result = self.invoke(document, "--warnings-as-errors=accepts-invalid")
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/oneOf", "accepts-invalid", "read", "error"))

    def test_openapi_oneof_overlap_outside_int64(self):
        ref = {"$ref": "#/components/schemas/A"}, {"$ref": "#/components/schemas/B"}
        pointer = "/components/schemas/Root/oneOf"
        for access, version, expected in ((None, "3.0.3", False), ("readOnly", "3.0.3", True),
                                          ("writeOnly", "3.0.3", True), ("readOnly", "3.1.1", False)):
            kind = lambda value: {"type": "string", "enum": [value], **({access: True} if access else {})}
            schemas = {"A": obj({"kind": kind("a"), "n": {"type": "integer"}}, "kind"),
                       "B": {"type": "object", "properties": {"kind": kind("b")}, "required": ["kind"]},
                       "Root": {"oneOf": list(ref)}}
            with self.subTest(access=access, version=version):
                self.assertEqual(self.overlap_diagnostics(openapi(version, schemas), pointer, "--input=openapi")[0],
                                 expected)
        bounds = {"type": "integer", "minimum": 0, "exclusiveMinimum": True, "maximum": 9, "exclusiveMaximum": True}
        for version, n, expected in (("3.1.1", {"type": "integer", "exclusiveMinimum": 0}, True),
                                     ("3.0.3", bounds, False)):
            schemas = {"A": obj({"n": n}), "B": {"type": "object"}, "Root": {"oneOf": list(ref)}}
            with self.subTest(version=version):
                self.assertEqual(self.overlap_diagnostics(openapi(version, schemas), pointer, "--input=openapi")[0],
                                 expected)
        null_or_a = {"type": "string", "nullable": True, "enum": ["a", None]}
        null_or_bool = {"type": "boolean", "nullable": True}
        nullable = {"A": obj({"k": null_or_a, "n": {"type": "integer"}}, "k"),
                    "B": {"type": "object", "properties": {"k": null_or_bool}, "required": ["k"]},
                    "Root": {"oneOf": list(ref)}}
        self.assertTrue(self.overlap_diagnostics(openapi("3.0.3", nullable), pointer, "--input=openapi")[0])
        schemas = {"A": obj({"n": {"type": "integer"}}), "B": {"type": "object"}, "Root": obj({}),
                   "U": {"oneOf": list(ref)}}
        self.assertTrue(self.overlap_diagnostics(openapi("3.1.1", schemas), "/components/schemas/U/oneOf",
                                                 "--input=openapi")[0])
        nested = {"I": {"type": "integer"}, "A": obj({"m": {"$ref": "#/components/schemas/I"}}, "m"),
                  "B": obj({"s": {"type": "string"}}, "s"), "U": {"oneOf": list(ref)},
                  "C": obj({"n": {"$ref": "#/components/schemas/U"}}), "D": {"type": "object"},
                  "Root": {"oneOf": [{"$ref": "#/components/schemas/C"}, {"$ref": "#/components/schemas/D"}]}}
        document = openapi("3.1.1", nested)
        self.assertTrue(self.overlap_diagnostics(document, pointer, "--input=openapi")[0])
        self.assertFalse(self.overlap_diagnostics(document, "/components/schemas/U/oneOf", "--input=openapi",
                                                  alone=False)[0])
