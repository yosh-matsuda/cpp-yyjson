import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from cases import obj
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
