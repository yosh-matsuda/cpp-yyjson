from dataclasses import replace
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from cases import DIALECT, cases, generator_cases, obj
from run import HERE, ROOT, build_probe, diagnostic_errors, exercise, has_diagnostic, observe, source_checks, validator
from schema_oracle import compare_schema


class Fixtures(unittest.TestCase):
    def test_source_oracles(self):
        for case in (*cases(), *generator_cases()):
            with self.subTest(case=case.name):
                source_checks(case)
                self.assertTrue(case.writes)

    def test_extra_constraint_between_samples(self):
        case = next(c for c in generator_cases() if c.name == "open")
        generated = {**case.oracle, "maxProperties": 2}
        self.assertTrue(all(validator(generated).is_valid(v) == ok for v, ok in case.samples))
        self.assertTrue(compare_schema(case, generated, "read", "schema-read", validator)[1])

    def test_sentinel_is_not_schema_metadata(self):
        case = next(c for c in cases() if c.name == "limit")
        for op in ("schema-read", "schema-write"):
            self.assertTrue(compare_schema(case, case.oracle, "read", op, validator)[1])
            self.assertFalse(compare_schema(case, case.oracle, "write", op, validator)[1])

    def test_directional_metadata(self):
        for case in (c for c in cases() if c.role):
            preserved = compare_schema(case, case.oracle, "write", "schema-write", validator)
            self.assertEqual(preserved, (set(), []))
            lost = {**case.oracle, "properties": {"id": {"type": "integer"}}}
            warnings, errors = compare_schema(case, lost, "read", "schema-read", validator)
            self.assertEqual(errors, [])
            self.assertEqual(warnings, {("/components/schemas/Root/properties/id/" + case.name,
                                         "metadata-loss", "schema-read")})

    def test_annotations_beside_a_generated_reference(self):
        case = next(c for c in cases() if c.name == "readOnly")
        generated = {**case.oracle, "$defs": {"Id": {"type": "integer"}},
                     "properties": {"id": {"$ref": "#/$defs/Id", "readOnly": True}}}
        self.assertEqual(compare_schema(case, generated, "read", "schema-read", validator), (set(), []))
        generated["properties"]["id"]["readOnly"] = False
        self.assertTrue(compare_schema(case, generated, "read", "schema-read", validator)[1])

    def test_draft7_reference_context(self):
        case = next(c for c in generator_cases() if c.name == "draft7-object-external")

        def generated(a, b, y="boolean", shared=False, required=("pa",)):
            def point(x):
                return {"type": "object", "additionalProperties": False, "required": ["x"],
                        "properties": {"x": {"type": x}, "y": {"type": y}}}
            thing = {**obj({"z": {"type": "string"}}), "required": []}
            refs = {"pa": "A", "pb": "A" if shared else "B", "t1": "T", "t2": "T"}
            return {"$schema": DIALECT, "$defs": {"A": point(a), "B": point(b), "T": thing},
                    **obj({key: {"$ref": "#/$defs/" + name} for key, name in refs.items()}, *required)}

        compare = lambda schema, c=case: compare_schema(c, schema, "read", "schema-read", validator)
        self.assertEqual(compare(generated("string", "integer")), (set(), []))
        for wrong in (generated("string", "integer", y="integer"), generated("integer", "string"),
                      generated("string", "string", shared=True)):
            with self.subTest(wrong=wrong):
                self.assertTrue(compare(wrong)[1])
        # With equal presence, only the resource context tells the two uses of one dict apart.
        optional = replace(case, oracle={k: v for k, v in case.oracle.items() if k != "required"})
        self.assertEqual(compare(generated("string", "integer", required=()), optional), (set(), []))
        for kind in ("string", "integer"):
            self.assertTrue(compare(generated(kind, kind, shared=True, required=()), optional)[1])

    def test_selective_promotion(self):
        expected = {("/s", "metadata-loss", "read"), ("/s", "schema-quality", "schema")}
        first = "d#/s: error [metadata-loss] [read]: message"
        second = "d#/s: warning [schema-quality] [schema]: message"
        self.assertFalse(diagnostic_errors(first + "\n" + second, "d", expected, "metadata-loss"))
        self.assertTrue(diagnostic_errors(first + "\n" + second.replace("warning", "error"),
                                          "d", expected, "metadata-loss"))
        self.assertTrue(diagnostic_errors(first, "d", expected, "metadata-loss"))

    def test_bad_union_writer(self):
        case = next(c for c in cases() if c.name == "oneOf")

        def faulty_writer(exe, op, arg):
            if op.startswith("schema-"):
                return {"status": "accept", "value": case.oracle}
            if op == "write":
                return {"status": "accept", "value": {"tag": "base", "n": 1}}
            return {"status": "reject"}

        with patch("run.observe", side_effect=faulty_writer):
            _, errors = exercise(case, "write", None, {})
        self.assertIn("write overlap", errors)
        self.assertIn("write unique", errors)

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
                self.assertEqual(warnings, {("/properties/limit/default", "metadata-loss", "schema-read"),
                                            ("/properties/limit/default", "metadata-loss", "schema-write"),
                                            ("/properties/limit/default", "schema-quality", "schema"),
                                            ("/properties/limit/type", "rejects-valid", "read")})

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
