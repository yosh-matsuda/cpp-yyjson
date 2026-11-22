import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from cases import cases
from run import HERE, ROOT, build_probe, exercise, has_diagnostic, observe, source_checks


class Fixtures(unittest.TestCase):
    def test_source_oracles(self):
        for case in cases():
            with self.subTest(case=case.name):
                source_checks(case)

    def test_diagnostic_identity(self):
        fields = ("api.json", "/properties/id/readOnly", "accepts-invalid", "read:response")
        line = "{}#{}: warning [{}] [{}]: required in responses"
        self.assertTrue(has_diagnostic(line.format(*fields), *fields))
        self.assertFalse(has_diagnostic(line.format(*fields), *fields, severity="error"))
        unrelated = []
        for i in range(len(fields)):
            other = list(fields)
            other[i] += "-other"
            unrelated.append(line.format(*other))
        self.assertFalse(has_diagnostic("\n".join(unrelated), *fields))


class Controls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        archive = Path(os.environ.get("CPPYYJSON_TEST_LIBRARY", ROOT / "build/Debug/libcpp_yyjson.a")).resolve()
        cls.temp = tempfile.TemporaryDirectory(dir=archive.parent)
        cls.addClassCleanup(cls.temp.cleanup)
        cls.probes = {}
        for model in ("read", "write"):
            directory = Path(cls.temp.name) / model
            directory.mkdir()
            shutil.copyfile(HERE / "control.hpp", directory / "model.hpp")
            defines = ["-DLIMIT"]
            if model == "write":
                defines.append("-DWRITE_CONTROL")
            p = build_probe(os.environ.get("CXX", "c++"), ROOT / "include", archive, directory, defines)
            if p.returncode:
                raise RuntimeError(p.stderr)
            cls.probes[model] = directory / "probe"
        cls.case = next(case for case in cases() if case.name == "limit")

    def test_models(self):
        for model, exe in self.probes.items():
            with self.subTest(model=model):
                warnings, errors = exercise(self.case, model, exe, {})
                self.assertEqual(errors, [])
                self.assertEqual(warnings, {("/properties/limit/default", "metadata-loss", op)
                                            for op in ("schema-read", "schema-write")})

    def test_exchanged_models(self):
        for model, wrong, failure in (("read", "write", "field {}"), ("write", "read", "write negative")):
            with self.subTest(model=model):
                _, errors = exercise(self.case, model, self.probes[wrong], {})
                self.assertIn(failure, errors)

    def test_setup_read_is_not_a_write_rejection(self):
        exe = self.probes["write"]
        self.assertEqual(observe(exe, "roundtrip", '{"limit":-1}'), {"status": "setup-rejected"})
        self.assertEqual(observe(exe, "write", "negative"), {"status": "reject"})

    def test_validator_error(self):
        def malformed_schema(exe, op, arg):
            if op == "schema-read":
                return {"status": "accept", "value": {"type": 42}}
            return observe(exe, op, arg)

        report = {}
        with patch("run.observe", side_effect=malformed_schema):
            _, errors = exercise(self.case, "write", self.probes["write"], report)
        self.assertTrue(any(error.startswith("schema-read: validator error") for error in errors))
        self.assertEqual(report["operations"]["write negative"], {"status": "reject"})


if __name__ == "__main__":
    unittest.main()
