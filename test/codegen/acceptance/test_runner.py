from dataclasses import replace
import json
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from cases import DIALECT, DRAFT7, Case, cases, generator_cases, obj, openapi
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

    def test_array_elements(self):
        row = {**obj({"n": {"type": "integer", "minimum": 0, "maximum": 9}}, "n"), "title": "Row"}
        source = obj({"tags": {"type": "array", "minItems": 1,
                               "items": {"type": "string", "enum": ["x", "y"], "description": "A tag"}},
                      "rows": {"type": ["array", "null"], "maxItems": 3, "items": {**row, "type": ["object", "null"]}},
                      "grid": {"type": "array", "items": {"type": "array", "maxItems": 2,
                                                          "items": {"type": "integer", "minimum": 0, "maximum": 9}}},
                      "counts": {"type": ["array", "null"], "items": {"type": "integer", "minimum": 0, "maximum": 9}}},
                     "tags", "rows", "grid")
        case = Case("arrays", {}, {"$schema": DIALECT, **source}, [])

        def generated(described=False, inline=False, **change):
            tags = {"type": "string", "enum": ["x", "y"], **({"description": "A tag"} if described else {})}
            int64 = {"type": "integer", "minimum": -(2**63), "maximum": 2**63 - 1}
            item = {"anyOf": [row if inline else {"$ref": "#/$defs/Row"}, {"type": "null"}]}
            root = obj({"tags": {"type": "array", "minItems": 1, "items": tags},
                        "rows": {"anyOf": [{"type": "array", "items": item}, {"type": "null"}], "maxItems": 3},
                        "grid": source["properties"]["grid"],
                        "counts": {"anyOf": [{"type": "array", "items": int64}, {"type": "null"}],
                                   "items": {"minimum": 0, "maximum": 9}}}, "tags", "rows", "grid")
            schema = {"$schema": DIALECT, "$defs": {"Root": root, "Row": row}, "$ref": "#/$defs/Root"}
            return json.loads(json.dumps(schema) if not change else
                              json.dumps(schema).replace(*change["replace"], 1))

        lost = {("/properties/tags/items/description", "metadata-loss", "schema-read")}
        compare = lambda schema: compare_schema(case, schema, "read", "schema-read", validator)
        self.assertEqual(compare(generated()), (lost, []))
        self.assertEqual(compare(generated(described=True, inline=True)), (set(), []))
        for old, new in (('"enum": ["x", "y"]', '"enum": ["x", "y", "z"]'), ('"maxItems": 2', '"maxItems": 3'),
                         ('"maximum": 9', '"maximum": 10'), ('"required": ["n"]', '"required": []'),
                         (', "title": "Row"', ''), ('"maxItems": 3', '"maxItems": 4'),
                         ('"items": {"minimum": 0, "maximum": 9}', '"items": {"minimum": 0, "maximum": 10}')):
            with self.subTest(change=old):
                schema = generated(replace=(old, new))
                self.assertNotEqual(schema, generated())
                self.assertTrue(compare(schema)[1])

    def test_map_values(self):
        def digit(maximum):
            return {"type": "integer", "minimum": 0, "maximum": maximum}

        source = obj({"counts": {"type": "object", "title": "Counts", "additionalProperties": digit(9)},
                      "labels": {"type": ["object", "null"], "additionalProperties": {"type": "string", "enum": ["x", "y"]}},
                      "rows": {"type": "object", "additionalProperties": obj({"n": digit(8)}, "n")},
                      "grid": {"type": "array", "items": {"type": "object", "title": "Row", "description": "A row",
                                                          "additionalProperties": digit(7)}},
                      "deps": {"type": "object", "dependentRequired": {}, "additionalProperties": digit(6)}},
                     "counts", "labels")
        case = Case("maps", {}, {"$schema": DIALECT, **source}, [])

        def generated(described=False, inline=False, replace=None):
            value = obj({"n": digit(8)}, "n")
            row = {"type": "object", **({"title": "Row", "description": "A row"} if described else {}),
                   "additionalProperties": digit(7)}
            root = obj({"counts": {"type": "object", "title": "Counts", "additionalProperties": digit(9)},
                        "labels": {"anyOf": [{"type": "object", "additionalProperties": {"type": "string"}},
                                             {"type": "null"}], "additionalProperties": {"enum": ["x", "y"]}},
                        "rows": {"type": "object", "additionalProperties": value if inline else {"$ref": "#/$defs/V"}},
                        "grid": {"type": "array", "items": row},
                        "deps": {"type": "object", "additionalProperties": digit(6)}}, "counts", "labels")
            text = json.dumps({"$schema": DIALECT, "$defs": {"Root": root, "V": value}, "$ref": "#/$defs/Root"})
            return json.loads(text.replace(*replace, 1) if replace else text)

        lost = {("/properties/grid/items/" + key, "metadata-loss", "schema-read") for key in ("title", "description")}
        compare = lambda schema: compare_schema(case, schema, "read", "schema-read", validator)
        self.assertEqual(compare(generated()), (lost, []))
        self.assertEqual(compare(generated(described=True, inline=True)), (set(), []))
        for old, new in (('"maximum": 9}', '"maximum": 10}'), ('"enum": ["x", "y"]', '"enum": ["x", "y", "z"]'),
                         ('"maximum": 8}', '"maximum": 9}'), ('"required": ["n"]', '"required": []'),
                         ('"maximum": 7}', '"maximum": 8}'), ('"maximum": 6}', '"maximum": 7}'),
                         ('"title": "Counts", ', ''), ('{"type": "string"}', '{"type": "integer"}'),
                         ('"additionalProperties": {"type": "integer", "minimum": 0, "maximum": 6}', '"maxProperties": 9'),
                         ('{"type": "null"}', '{"type": "boolean"}')):
            with self.subTest(change=old):
                schema = generated(replace=(old, new))
                self.assertNotEqual(schema, generated())
                self.assertTrue(compare(schema)[1])

    def test_nullable_open_object(self):
        flag, word = {"type": "boolean"}, {"type": "string"}
        source = obj({"o": {"type": ["object", "null"], "properties": {"k": flag}, "additionalProperties": word}})
        case = Case("open", {}, {"$schema": DIALECT, **source}, [])
        whole = {"type": "object", "properties": {"k": flag}, "additionalProperties": word}
        split = {"type": "object", "properties": {"k": flag}}
        for name, branch, beside in (("whole", whole, {}), ("properties", split, {"additionalProperties": word}),
                                     ("extra", {"type": "object", "additionalProperties": word},
                                      {"properties": {"k": flag}})):
            with self.subTest(branch=name):
                root = obj({"o": {"anyOf": [{"$ref": "#/$defs/O"}, {"type": "null"}], **beside}})
                schema = {"$schema": DIALECT, "$defs": {"Root": root, "O": branch}, "$ref": "#/$defs/Root"}
                try:
                    errors = compare_schema(case, schema, "read", "schema-read", validator)[1]
                except ValueError as e:
                    errors = [str(e)]
                self.assertEqual(bool(errors), name != "whole", errors)

    def test_referenced_scalar_elements(self):
        def source(dialect, defs):
            return {"$schema": dialect, defs: {"V": {"type": "string", "title": "V"}},
                    **obj({"vs": {"type": "array", "items": {"$ref": f"#/{defs}/V"}}}, "vs")}

        def generated(items):
            return {"$schema": DIALECT, "$defs": {"V": {"type": "string", "title": "V"}},
                    **obj({"vs": {"type": "array", "items": items}}, "vs")}

        draft7 = Case("draft7", {}, source(DRAFT7, "definitions"), [])
        self.assertEqual(compare_schema(draft7, generated({"type": "string"}), "read", "schema-write", validator),
                         ({("/definitions/V/title", "metadata-loss", "schema-write")}, []))
        named = Case("named", {}, source(DIALECT, "$defs"), [])
        self.assertEqual(compare_schema(named, generated({"$ref": "#/$defs/V"}), "read", "schema-read", validator),
                         (set(), []))
        self.assertTrue(compare_schema(named, generated({"type": "string"}), "read", "schema-read", validator)[1])
        v = {"type": "string", "title": "V"}
        root = obj({"vs": {"type": "array", "items": {"$ref": "#/components/schemas/V"}}}, "vs")
        component = Case("component", openapi("3.1.1", {"V": v, "Root": root}),
                         obj({"vs": {"type": "array", "items": v}}, "vs"), [])

        def regenerated(items):
            return {"$schema": DIALECT, "$ref": "#/$defs/Root",
                    "$defs": {"V": v, "Root": obj({"vs": {"type": "array", "items": items}}, "vs")}}

        compare = lambda schema: compare_schema(component, schema, "read", "schema-read", validator)
        self.assertEqual(compare(regenerated({"$ref": "#/$defs/V"})), (set(), []))
        self.assertTrue(compare(regenerated({"type": "string"}))[1])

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
