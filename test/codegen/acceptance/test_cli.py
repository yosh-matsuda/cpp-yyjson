import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from cases import obj, openapi
from run import ROOT, has_diagnostic


@unittest.skipUnless(os.environ.get("CPPYYJSON_TEST_GENERATOR"), "set CPPYYJSON_TEST_GENERATOR to test the CLI")
class GeneratorCLI(unittest.TestCase):
    def setUp(self):
        self.exe = Path(os.environ["CPPYYJSON_TEST_GENERATOR"]).resolve(strict=True)

    def invoke(self, schema, *args):
        return subprocess.run([self.exe, "-", *args], input=json.dumps(schema), capture_output=True,
                              text=True, timeout=30)

    def test_promoted_warning_preserves_header(self):
        schema = obj({"limit": {"type": "integer", "minimum": 0, "default": -1}})
        with tempfile.TemporaryDirectory(dir=ROOT / "build") as directory:
            header = Path(directory) / "model.hpp"
            header.write_bytes(b"existing header\n")
            result = self.invoke(schema, "-o", header, "--warnings-as-errors=metadata-loss")
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(has_diagnostic(result.stderr, "<stdin>", "/properties/limit/default",
                                           "metadata-loss", "schema-read", "error"))
            self.assertEqual(header.read_bytes(), b"existing header\n")
            self.assertEqual(result.stdout, "")

    def test_unsupported_schema_stops_generation(self):
        for schema, pointer in [
            (obj({"node": {"$ref": "other.json"}}), "/properties/node/$ref"),
            (obj({"node": {"$ref": "#"}}, "node"), "/properties/node/$ref"),
            (obj({"a/b": {"type": "integer", "minimum": 2**63}}), "/properties/a~1b/minimum"),
            (obj({"n": {"type": "string", "pattern": "x"}}), "/properties/n/pattern"),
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

    def test_unused_definitions(self):
        valid = self.invoke({**obj({}), "$defs": {"Unused": False, "UnusedArray": {"type": "array"}}})
        self.assertEqual(valid.returncode, 0, valid.stderr)
        invalid = self.invoke({**obj({}), "$defs": {"Bad": {"type": "integer", "minimum": "1"}}})
        self.assertNotEqual(invalid.returncode, 0)
        self.assertIn("<stdin>#/$defs/Bad/minimum", invalid.stderr)
        self.assertEqual(invalid.stdout, "")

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
        source = (ROOT / "docs/json-schema.md").read_text().split("### YAML input\n", 1)[1]
        yaml = source.split("```yaml\n", 1)[1].split("\n```", 1)[0]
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
