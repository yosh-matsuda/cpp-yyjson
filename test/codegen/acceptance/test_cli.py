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
