from concurrent.futures import ThreadPoolExecutor
import contextlib
from dataclasses import replace
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from cases import DIALECT, DRAFT7, Case, cases, generator_cases, obj, openapi
from run import (HERE, ROOT, build_probe, command, container_arguments, diagnostic_errors, exercise, has_diagnostic,
                 neutral_document, neutral_errors, observe, outcome, parse_arguments, run_case, source_checks,
                 standard_flags, validator, without_comments)
from schema_oracle import UnionOverlap, compare_schema, resolve


class Fixtures(unittest.TestCase):
    def test_draft7_recursive_resource_oracle(self):
        uri = "https://example.test/trees"
        ref = {"$ref": "#/definitions/Node"}
        local = obj({"left": {"type": "boolean"}, "next": {"$ref": uri + ref["$ref"]}})
        remote = obj({"n": {"type": "integer", "minimum": 1}, "next": ref})
        source = {"$schema": DRAFT7, **ref, "definitions": {"Node": local}}
        case = Case("recursive", source, source, [], resources={uri: ("tree.json", {"definitions": {"Node": remote}})})
        link = lambda name: {"$ref": "#/$defs/" + name}
        root = obj({**local["properties"], "next": link("Other")})
        other = obj({**remote["properties"], "next": link("Other")})
        defs = {"Root": root, "Other": other}
        for name, changes in [
                ("original", {}),
                ("wrong resource", {"Root": obj({**root["properties"], "next": link("Root")})}),
                ("missing grandchild bound", {"Other": obj({**other["properties"], "next": link("Grand")}),
                                              "Grand": obj({**other["properties"], "n": {"type": "integer"}})})]:
            with self.subTest(name=name):
                generated = {"$schema": DIALECT, **link("Root"), "$defs": {**defs, **changes}}
                errors = compare_schema(case, generated, "read", "schema-read", validator)[1]
                self.assertEqual(bool(errors), name != "original", errors)

    def test_implicit_items_oracle(self):
        source = obj({"x": {"type": "array", "maxItems": 2}}, "x")
        for doc in (source, openapi("3.1.1", {"Root": source})):
            case = Case("array", doc, source, [])
            for operation in ("schema-read", "schema-write"):
                for items, bound, ok in [(True, True, True), ({}, True, True), ({"type": "string"}, True, False),
                                         ({}, False, False)]:
                    generated = obj({"x": {"type": "array", "items": items, **({"maxItems": 2} if bound else {})}}, "x")
                    warnings, errors = compare_schema(case, generated, "read", operation, validator)
                    self.assertEqual(not errors, ok, errors)
                    self.assertEqual(warnings, set())

    def test_implicit_items_overlap(self):
        narrow = obj({"x": {"type": "array", "items": {"type": "integer"}}}, "x")
        for items, wide in [({}, True), ({"items": True}, True),
                            ({"items": {"type": "integer", "minimum": 0, "maximum": 1}}, False)]:
            union = {"oneOf": [narrow, obj({"x": {"type": ["array", "null"], **items}}, "x")]}
            self.assertEqual(UnionOverlap(union)(union["oneOf"]), wide)

    def test_inferred_enum_schema(self):
        source = obj({"mode": {"enum": ["a", "b"]}}, "mode")
        case = Case("enum", source, source, [])
        for model in ("read", "write"):
            def errors(leaf):
                return compare_schema(case, obj({"mode": leaf}, "mode"), model, "schema-" + model, validator)[1]
            self.assertFalse(errors({"type": "string", "enum": ["a", "b"]}))
            for bad in ({"enum": ["a", "b"]}, {"type": "string"}, {"type": "string", "enum": ["a"]},
                        {"type": "string", "enum": ["a", "b", None]}):
                self.assertTrue(errors(bad))

    def test_inferred_const_schema(self):
        source = obj({"x": {"const": False}}, "x")
        case = Case("inferred", source, source, [])
        for op in ("schema-read", "schema-write"):
            def errors(leaf):
                return compare_schema(case, obj({"x": leaf}, "x"), "write", op, validator)[1]
            self.assertFalse(errors({"type": "boolean", "const": False}))
            for bad in ({"type": "boolean"}, {"const": False}, {"type": "boolean", "const": 0}):
                self.assertTrue(errors(bad))

    def test_source_oracles(self):
        for case in (*cases(), *generator_cases()):
            with self.subTest(case=case.name):
                source_checks(case)
                self.assertTrue(case.writes)

    def test_extra_constraint_between_samples(self):
        case = next(c for c in generator_cases() if c.name == "open")
        generated = {**case.oracle, "maxProperties": 2}
        self.assertTrue(all(validator(generated).is_valid(v) == ok for v, ok, *_ in case.samples))
        self.assertTrue(compare_schema(case, generated, "read", "schema-read", validator)[1])

    def test_sentinel_is_not_schema_metadata(self):
        case = next(c for c in cases() if c.name == "limit")
        for op in ("schema-read", "schema-write"):
            self.assertTrue(compare_schema(case, case.oracle, "read", op, validator)[1])
            self.assertTrue(compare_schema(case, case.oracle, "write", op, validator)[1])

    def test_default_only_on_an_optional_field(self):
        strings = {"type": "array", "items": {"type": "string"}}
        grid = {"type": "array", "items": {**strings, "default": []}}
        default = {**strings, "default": []}
        source = {"$schema": DIALECT, **obj({"x": default, "y": grid, "z": default}, "z")}
        case = Case("defaults", source, source, [])
        without = lambda *keys: {**source, "properties": {**source["properties"], **{
            key: {"x": strings, "y": {"type": "array", "items": strings}, "z": strings}[key] for key in keys}}}
        lost = lambda op, *keys: {("/properties/" + key + "/default", "metadata-loss", op) for key in keys}
        self.assertEqual(compare_schema(case, without("y", "z"), "read", "schema-read", validator),
                         (lost("schema-read", "y/items", "z"), []))
        for generated, model in [(source, "read"), (without("y"), "read"), (without("z"), "read"),
                                 (without("y", "z"), "write")]:
            self.assertTrue(compare_schema(case, generated, model, "schema-read", validator)[1])
        self.assertEqual(compare_schema(case, without("x", "y", "z"), "write", "schema-write", validator),
                         (lost("schema-write", "x", "y/items", "z"), []))
        self.assertTrue(compare_schema(case, without("x", "y", "z"), "read", "schema-read", validator)[1])
        for root in ({"$schema": DIALECT, **strings, "default": []},
                     {"$schema": DIALECT, "anyOf": [{**strings, "default": []}, {"type": "string"}]}):
            path = "/anyOf/0" if "anyOf" in root else ""
            generated = {"$schema": DIALECT, **{k: v for k, v in root.items() if k != "default"}}
            if path:
                generated["anyOf"] = [strings, {"type": "string"}]
            root_case = Case("root", root, root, [])
            self.assertEqual(compare_schema(root_case, generated, "read", "schema-read", validator),
                             ({(path + "/default", "metadata-loss", "schema-read")}, []))
            self.assertTrue(compare_schema(root_case, root, "read", "schema-read", validator)[1])
        # A field that keeps its presence, or cannot hold the default, is std::optional and gives no default.
        kept = Case("kept", source, source, [], presence_defaults=("/properties/x/default",))
        odd = {"$schema": DIALECT, **obj({"x": {**strings, "default": "[]"}})}
        for c in (kept, Case("odd", odd, odd, [])):
            errors = compare_schema(c, c.document, "read", "schema-read", validator)[1]
            self.assertIn("/properties/x/default: regenerated a default that no field holds", errors)
        # A definition that a union alternative reaches first still needs its default on a later optional field.
        labels = {"type": "object", "additionalProperties": {"type": "string"}}
        shared = lambda default: {"$schema": DIALECT, "$defs": {"Labels": {**labels, **default}, "Holder": obj(
            {"labels": {"$ref": "#/$defs/Labels"}})}, "anyOf": [{"$ref": "#/$defs/Labels"}, {"$ref": "#/$defs/Holder"}]}
        case = Case("shared", shared({"default": {}}), shared({"default": {}}), [])
        errors = compare_schema(case, shared({}), "read", "schema-read", validator)[1]
        self.assertIn("/$defs/Labels/default: missing representable default", errors)

    def test_array_default_rounding(self):
        arr = {"type": "array", "items": {"type": "number"}}
        src = obj({"x": {**arr, "default": [9007199254740993]}})
        case = Case("array-rounding", src, src, [])
        for op in ("schema-read", "schema-write"):
            for model in ("read", "write"):
                lost, errors = compare_schema(case, obj({"x": arr}), model, op, validator)
                self.assertEqual(errors, [])
                self.assertIn(("/properties/x/default", "metadata-loss", op), lost)
                self.assertNotIn(("/properties/x/default", "schema-quality", "schema"), lost)
                rounded = obj({"x": {**arr, "default": [9007199254740992]}})
                self.assertTrue(compare_schema(case, rounded, model, op, validator)[1])
        arr = {"type": "array", "items": {"type": "boolean"}, "uniqueItems": True}
        src = obj({"x": {**arr, "default": [False, True]}})
        case = Case("array-order", src, src, [])
        for op in ("schema-read", "schema-write"):
            self.assertFalse(compare_schema(case, src, "read", op, validator)[1])
            for other in (arr, {**arr, "default": [True, False]}, {**arr, "default": [0, 1]},
                          {"type": "array", "items": arr["items"], "default": [False, True]}):
                self.assertTrue(compare_schema(case, obj({"x": other}), "read", op, validator)[1])

    def test_presence_at_one_use_of_a_shared_default(self):
        # x and y keep their presence, and a and b, which share the definitions, keep the defaults.
        source = {"$schema": DRAFT7, "definitions": {
            "D": {"type": "integer", "default": 0},
            "N": {"anyOf": [{"type": "string"}, {"type": "null"}], "default": None}},
            **obj({key: {"$ref": "#/definitions/" + ("D" if key in "ax" else "N")} for key in "axby"})}
        case = Case("site", source, source, [], presence_defaults=(("/properties/x", "/definitions/D/default"),
                                                                   ("/properties/y", "/definitions/N/default")))
        integer, text = {"type": "integer"}, {"type": ["string", "null"]}

        def generated(*kept):
            fields = {"a": integer, "x": integer, "b": text, "y": text}
            return {"$schema": DIALECT, **obj({key: {**value, **({"default": 0 if key in "ax" else None}
                                                                if key in kept else {})}
                                               for key, value in fields.items()})}

        self.assertEqual(compare_schema(case, generated("a", "b"), "read", "schema-read", validator)[1], [])
        for kept, wrong in [("abx", "D"), ("aby", "N"), ("b", "D"), ("a", "N")]:
            with self.subTest(kept=kept):
                errors = compare_schema(case, generated(*kept), "read", "schema-read", validator)[1]
                self.assertTrue(any(e.startswith(f"/definitions/{wrong}/default") for e in errors), errors)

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

    def test_deprecated_stays_on_the_field(self):
        defs = {"Id": {"type": "integer"}}
        properties = {"id": {"$ref": "#/$defs/Id", "deprecated": True}, "n": {"type": "string", "deprecated": False}}
        source = {"$schema": DIALECT, "$defs": defs, **obj(properties)}
        case = Case("deprecated", source, source, [])
        generated = lambda fields, definitions=defs: {"$schema": DIALECT, "$defs": definitions, **obj(fields)}
        good = {"id": {"$ref": "#/$defs/Id", "deprecated": True}, "n": {"type": "string"}}
        compare = lambda schema, c=case: compare_schema(c, schema, "read", "schema-read", validator)
        self.assertEqual(compare(generated(good)), ({("/properties/n/deprecated", "metadata-loss", "schema-read")}, []))
        # The annotation of the field must not move to the definition, and an explicit false must not stay.
        moved = {**good, "id": {"$ref": "#/$defs/Id"}}
        for wrong in (generated(moved, {"Id": {"type": "integer", "deprecated": True}}), generated(moved),
                      generated(properties)):
            with self.subTest(wrong=wrong):
                self.assertTrue(compare(wrong)[1])
        # Draft-07 ignores it beside a $ref, so the field must not take it.
        draft7 = {"$schema": DRAFT7, "definitions": defs,
                  **obj({"id": {"$ref": "#/definitions/Id", "deprecated": True}})}
        case = Case("draft7-deprecated", draft7, draft7, [])
        self.assertEqual(compare(generated({"id": {"$ref": "#/$defs/Id"}}), case), (set(), []))
        self.assertTrue(compare(generated({"id": {"$ref": "#/$defs/Id", "deprecated": True}}), case)[1])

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

    def test_draft7_root_reference_ignores_root_id(self):
        base = "https://example.test/a/"
        other = {"definitions": {"N": {"type": "integer"}}}
        resources = {base + "other.json": ("other.json", other)}
        root = {"$schema": DRAFT7, "$id": base + "entry.json", "$ref": "#/definitions/T",
                "definitions": {"T": obj({}), "N": {"type": "integer"}}}
        for ref in ("other.json#/definitions/N", base + "entry.json#/definitions/N"):
            with self.subTest(ref=ref), self.assertRaises(ValueError):
                resolve({"$ref": ref}, root, "/definitions/T/properties/n", resources)
        node = resolve({"$ref": base + "other.json#/definitions/N"}, root, "", resources)[0]
        self.assertEqual(node, {"type": "integer"})
        typed = {**root, "type": "object"}
        del typed["$ref"]
        self.assertEqual(resolve({"$ref": "other.json#/definitions/N"}, typed, "", resources)[0], {"type": "integer"})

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
        # nullable_form replaces the type beside the anyOf, so that type would escape the comparison.
        for kind in ("array", "null"):
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "no type beside"):
                compare(generated(replace=('"maxItems": 3', f'"maxItems": 3, "type": "{kind}"')))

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

    def test_dependent_required_order(self):
        integer = {"type": "integer"}
        source = {"$schema": DIALECT, **obj({"x": integer, "a": integer, "b": integer}),
                  "dependentRequired": {"x": ["b", "a"]}}
        compare = lambda names: compare_schema(Case("deps", {}, source, []), {
            "$schema": DIALECT, "$ref": "#/$defs/Root", "$defs": {"Root": {
                **obj({"x": integer, "a": integer, "b": integer}), "dependentRequired": {"x": names}}}},
            "read", "schema-read", validator)
        self.assertEqual(compare(["a", "b"]), (set(), []))
        self.assertTrue(compare(["a"])[1])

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

    def test_nullable_unions(self):
        null = {"type": "null"}
        box = obj({"k": {"type": "boolean"}})
        source = {"$schema": DIALECT, "$defs": {"Box": box}, **obj({
            "s": {"anyOf": [{"type": "string", "maxLength": 1, "title": "T"}, null], "title": "S"},
            "b": {"oneOf": [null, {"$ref": "#/$defs/Box"}], "description": "R"},
            "l": {"type": "array", "items": {"anyOf": [{"type": "integer", "title": "I"}, null]}}})}
        case = Case("n2", source, source, [])
        good = {"s": {"type": ["string", "null"], "maxLength": 1, "title": "S"},
                "b": {"anyOf": [{"$ref": "#/$defs/Box"}, null], "description": "R"},
                "l": {"type": "array", "items": {"type": ["integer", "null"]}}}

        def generated(**properties):
            return {"$schema": DIALECT, "$defs": {"Box": box}, **obj({**good, **properties})}
        for op in ("schema-read", "schema-write"):
            lost, errors = compare_schema(case, generated(), "read", op, validator)
            self.assertEqual(errors, [])
            self.assertEqual(set(lost), {("/properties/s/anyOf/0/title", "metadata-loss", op),
                                         ("/properties/l/items/anyOf/0/title", "metadata-loss", op)})
        for name, properties in (
                ("constraint", {"s": {"type": ["string", "null"], "title": "S"}}),
                ("inner title", {"s": {"type": ["string", "null"], "maxLength": 1, "title": "T"}}),
                ("scalar null", {"s": {"type": "string", "maxLength": 1, "title": "S"}}),
                ("reference null", {"b": {"$ref": "#/$defs/Box", "description": "R"}}),
                ("description", {"b": {"anyOf": [{"$ref": "#/$defs/Box"}, null]}}),
                ("element null", {"l": {"type": "array", "items": {"type": "integer"}}})):
            with self.subTest(mutation=name):
                try:
                    errors = compare_schema(case, generated(**properties), "read", "schema-read", validator)[1]
                except ValueError as e:
                    errors = [str(e)]
                self.assertTrue(errors)

    def test_kind_unions(self):
        # The library writes a variant of bare kinds as one type list, in the order of the alternatives.
        boolean, digit = {"type": "boolean"}, {"type": "integer", "minimum": 0, "maximum": 9}
        source = {"$schema": DIALECT, **obj({"p": {"anyOf": [boolean, digit], "title": "P"}})}
        case = Case("kinds", source, source, [])

        def generated(**p):
            return {"$schema": DIALECT, **obj({"p": {"title": "P", **p}})}
        good = {"type": ["boolean", "integer"], "minimum": 0, "maximum": 9}
        self.assertEqual(compare_schema(case, generated(**good), "read", "schema-read", validator), (set(), []))
        for name, p in (("order", {**good, "type": ["integer", "boolean"]}),
                        ("extra type", {**good, "type": ["boolean", "integer", "string"]}),
                        ("bound", {**good, "maximum": 10}),
                        ("two numbers", {**good, "type": ["boolean", "integer", "number"]}),
                        ("title", {k: v for k, v in good.items()})):
            with self.subTest(mutation=name):
                schema = generated(**p) if name != "title" else {"$schema": DIALECT, **obj({"p": p})}
                try:
                    errors = compare_schema(case, schema, "read", "schema-read", validator)[1]
                except ValueError as e:
                    errors = [str(e)]
                self.assertTrue(errors)

    def test_named_nullable_unions(self):
        # An object with dependentRequired is a struct, and an element keeps no comment beside its reference.
        null = {"type": "null"}
        dependent = {"type": "object", "dependentRequired": {"a": ["b"]}, "title": "Inner"}
        box = obj({"k": {"type": "boolean"}})
        source = {"$schema": DIALECT, "$defs": {"Box": box}, **obj({
            "d": {"anyOf": [dependent, null], "title": "Outer"},
            "l": {"type": "array", "items": {"anyOf": [{"$ref": "#/$defs/Box"}, null], "$comment": "c"}}})}
        case = Case("n2-named", source, source, [])
        items = {"anyOf": [{"$ref": "#/$defs/Box"}, null]}

        def generated(**element):
            return {"$schema": DIALECT, "$defs": {"Box": box, "D": dependent}, **obj({
                "d": {"anyOf": [{"$ref": "#/$defs/D"}, null], "title": "Outer"}, "l": {"type": "array", "items": {**items, **element}}})}
        lost, errors = compare_schema(case, generated(), "read", "schema-read", validator)
        self.assertEqual(errors, [])
        self.assertEqual(set(lost), {("/properties/l/items/$comment", "metadata-loss", "schema-read")})
        errors = compare_schema(case, generated(**{"$comment": "c"}), "read", "schema-read", validator)[1]
        self.assertIn("/properties/l/items: an element holds a comment", errors)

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

    def check_comments(self, case, generated, lost, mutations):
        compare = lambda schema: compare_schema(case, schema, "read", "schema-read", validator)
        text = json.dumps(generated)
        self.assertEqual(compare(generated), ({(p + "/$comment", "metadata-loss", "schema-read") for p in lost}, []))
        for old, new in mutations:
            with self.subTest(change=old):
                self.assertEqual(text.count(old), 1)
                self.assertTrue(compare(json.loads(text.replace(old, new)))[1])

    def test_comments_of_fields_and_elements(self):
        box = {**obj({"k": {"type": "boolean"}}), "$comment": "own"}
        ref = lambda name, comment=None: {"$ref": "#/$defs/" + name, **({"$comment": comment} if comment else {})}
        source = {"$schema": DIALECT, "$defs": {"Box": box}, **obj({
            "a": ref("Box", "a"), "b": ref("Box", "b"), "c": ref("Box"),
            "boxes": {"type": "array", "items": ref("Box", "site")},
            "list": {"type": "array", "items": {"type": "boolean", "$comment": "item"}},
            "any": {"type": "object", "additionalProperties": {"$comment": "only"}},
            "ns": {**obj({}), "type": ["object", "null"], "$comment": "ns"},
            "nb": {"type": ["array", "null"], "items": {"type": "boolean"}, "$comment": "nb"}})}
        root = obj({"a": ref("Box", "a"), "b": ref("Box", "b"), "c": ref("Box"),
                    "boxes": {"type": "array", "items": ref("Box")},
                    "list": {"type": "array", "items": {"type": "boolean"}},
                    "any": {"type": "object", "additionalProperties": {}},
                    "ns": {"anyOf": [ref("Root_ns"), {"type": "null"}]},
                    "nb": {"anyOf": [{"type": "array", "items": {"type": "boolean"}}, {"type": "null"}],
                           "$comment": "nb"}})
        generated = {"$schema": DIALECT, "$defs": {"Root": root, "Box": box, "Root_ns": {**obj({}), "$comment": "ns"}},
                     "$ref": "#/$defs/Root"}
        self.check_comments(
            Case("comments", source, source, []), generated,
            ("/properties/boxes/items", "/properties/list/items", "/properties/any/additionalProperties"),
            [('"$comment": "b"', '"$comment": "a"'),
             ('"c": {"$ref": "#/$defs/Box"}', '"c": ' + json.dumps(ref("Box", "c"))),
             ('"items": {"$ref": "#/$defs/Box"}', '"items": ' + json.dumps(ref("Box", "site"))),
             ('"items": {"type": "boolean"}}, "any"', '"items": {"type": "boolean", "$comment": "item"}}, "any"'),
             ('"additionalProperties": {}', '"additionalProperties": {"$comment": "only"}'),
             (', "$comment": "own"', ''), ('"$comment": "ns"', '"$comment": "other"'),
             (', "$comment": "nb"', '')])

    def test_comments_of_unions_and_aliases(self):
        first = {**obj({"x": {"type": "boolean"}}), "$comment": "first"}
        second = {**obj({"y": {"type": "string"}}), "$comment": "second"}
        source = {"$schema": DIALECT, "$comment": "union", "$defs": {"First": first},
                  "oneOf": [{"$ref": "#/$defs/First", "$comment": "site"}, second]}
        generated = {"$schema": DIALECT, "$defs": {"First": first, "Root_1": second},
                     "oneOf": [{"$ref": "#/$defs/First"}, {"$ref": "#/$defs/Root_1"}]}
        self.check_comments(Case("union", source, source, []), generated, ("", "/oneOf/0"),
                            [('{"$schema"', '{"$comment": "union", "$schema"'),
                             ('[{"$ref": "#/$defs/First"}', '[{"$ref": "#/$defs/First", "$comment": "site"}'),
                             (', "$comment": "second"', '')])

        alias = {"$schema": DIALECT, "$ref": "#/$defs/First", "$comment": "alias", "$defs": {"First": first}}
        generated = {"$schema": DIALECT, "$defs": {"First": first}, "$ref": "#/$defs/First"}
        self.check_comments(Case("alias", alias, alias, []), generated, ("",),
                            [('"$ref": "#/$defs/First"}', '"$ref": "#/$defs/First", "$comment": "alias"}')])

        box = obj({"k": {"type": "boolean"}})
        chain = {"$schema": DIALECT, **obj({"p": {"$ref": "#/$defs/A", "$comment": "p"}}),
                 "$defs": {"A": {"$ref": "#/$defs/B", "$comment": "alias"}, "B": box}}
        generated = {"$schema": DIALECT, **obj({"p": {"$ref": "#/$defs/A", "$comment": "p"}}),
                     "$defs": {"A": {"$ref": "#/$defs/B"}, "B": box}}
        self.check_comments(Case("chain", chain, chain, []), generated, ("/$defs/A",),
                            [('{"$ref": "#/$defs/B"}', '{"$ref": "#/$defs/B", "$comment": "alias"}')])

        document = openapi("3.0.3", {"Code": {"type": "string"}, "Root": obj(
            {"c": {"$ref": "#/components/schemas/Code", "$comment": "ignored"}})})
        oracle = {"$schema": DIALECT, **obj({"c": {"type": "string"}})}
        generated = {"$schema": DIALECT, "$ref": "#/$defs/Root",
                     "$defs": {"Root": obj({"c": {"$ref": "#/$defs/Code"}}), "Code": {"type": "string"}}}
        self.check_comments(Case("openapi30", document, oracle, []), generated, (),
                            [('{"$ref": "#/$defs/Code"}', '{"$ref": "#/$defs/Code", "$comment": "ignored"}')])

        code = {"type": "string", "$comment": "own"}
        component = lambda name, comment=None: {"$ref": "#/components/schemas/" + name,
                                                **({"$comment": comment} if comment else {})}
        document = openapi("3.1.1", {
            "Code": code, "Al": component("Code", "alias"), "Box": obj({}),
            "U": {"oneOf": [component("Box", "alternative")], "$comment": "union"},
            "Root": obj({"al": component("Al", "al"), "u": component("U", "u"),
                         "e": {"type": "array", "items": component("Code", "element")}})})
        oracle = {"$schema": DIALECT, **obj({"al": code, "u": {"oneOf": [obj({})], "$comment": "union"},
                                             "e": {"type": "array", "items": code}})}
        generated = {"$schema": DIALECT, "$ref": "#/$defs/Root", "$defs": {
            "Root": obj({"al": {"$ref": "#/$defs/Code", "$comment": "al"},
                         "u": {"oneOf": [{"$ref": "#/$defs/Box"}], "$comment": "u"},
                         "e": {"type": "array", "items": {"$ref": "#/$defs/Code"}}}),
            "Code": code, "Box": obj({})}}
        schemas = "/components/schemas/"
        self.check_comments(Case("openapi", document, oracle, []), generated,
                            (schemas + "Al", schemas + "U", schemas + "U/oneOf/0", schemas + "Root/properties/e/items"),
                            [('"$comment": "al"', '"$comment": "alias"'), ('"$comment": "u"', '"$comment": "union"'),
                             ('"items": {"$ref": "#/$defs/Code"}',
                              '"items": {"$ref": "#/$defs/Code", "$comment": "own"}'),
                             ('[{"$ref": "#/$defs/Box"}]', '[{"$ref": "#/$defs/Box", "$comment": "alternative"}]'),
                             (', "$comment": "own"', '')])

    def test_reference_annotations(self):
        compare = lambda case, schema: compare_schema(case, schema, "read", "schema-read", validator)
        box = {**obj({"k": {"type": "boolean"}}), "description": "own"}
        ref = lambda name, **notes: {"$ref": "#/$defs/" + name, **notes}
        source = {"$schema": DIALECT, "$defs": {"Box": box}, **obj({
            "a": ref("Box", title="t", description="d", examples=[{"k": True}]),
            "big": ref("Box", examples=[2**70]), "e": ref("Box", examples=[])})}
        generated = {**source, **obj({"a": source["properties"]["a"], "big": ref("Box"), "e": ref("Box", examples=[])})}
        case = Case("site", source, source, [])
        self.assertEqual(compare(case, generated), ({("/properties/big/examples", "metadata-loss", "schema-read")}, []))
        text = json.dumps(generated)
        for old, new in [('"title": "t", ', ''), ('"description": "d"', '"description": "own"'),
                         (', "examples": []', ''), ('"description": "own"', '"description": "d"')]:
            with self.subTest(change=old):
                self.assertEqual(text.count(old), 1)
                self.assertTrue(compare(case, json.loads(text.replace(old, new)))[1])

        # A union component comes back inline, and a nullable component keeps its own definition.
        other = obj({"o": {"type": "integer"}})
        null = {"type": "null"}
        component = lambda name, **notes: {"$ref": "#/components/schemas/" + name, **notes}
        document = openapi("3.1.1", {
            "Box": box, "Other": other, "U": {"oneOf": [component("Box"), component("Other")]},
            "M": {"anyOf": [component("Box"), null]},
            "Root": obj({"u": component("U", description="u", examples=[{}]), "m": component("M", title="m")})})
        oracle = {"$schema": DIALECT, **obj({"u": {"oneOf": [box, other]}, "m": {"anyOf": [box, null]}})}
        generated = {"$schema": DIALECT, "$ref": "#/$defs/Root", "$defs": {
            "Root": obj({"u": {"oneOf": [ref("Box"), ref("Other")], "description": "u", "examples": [{}]},
                         "m": ref("M", title="m")}),
            "Box": box, "Other": other, "M": {"anyOf": [ref("Box"), null]}}}
        case = Case("openapi", document, oracle, [])
        self.assertEqual(compare(case, generated), (set(), []))
        text = json.dumps(generated)
        for old, new in [(', "description": "u"', ''), ('"title": "m"', '"title": "x"'),
                         (', "examples": [{}]', ', "examples": []')]:
            with self.subTest(change=old):
                self.assertEqual(text.count(old), 1)
                self.assertTrue(compare(case, json.loads(text.replace(old, new)))[1])

    def test_neutral_comparison(self):
        schema = {"$comment": "x", "properties": {"$comment": {"type": "string", "$comment": "y"}},
                  "items": [{"$comment": "z"}], "oneOf": [{"$comment": "w", "not": {"$comment": "v"}}],
                  "$defs": {"A": {"$comment": "u"}, "B": {"$ref": "#/$defs/A", "title": "t", "description": "d",
                                                          "examples": [{"$ref": "x", "title": "e"}]},
                            "C": {"type": "object", "title": "kept"}},
                  "default": {"$comment": "data"}}
        self.assertEqual(without_comments(schema), {"properties": {"$comment": {"type": "string"}}, "items": [{}],
                                                    "oneOf": [{"not": {}}],
                                                    "$defs": {"A": {}, "B": {"$ref": "#/$defs/A"},
                                                              "C": {"type": "object", "title": "kept"}},
                                                    "default": {"$comment": "data"}})
        document = {**openapi("3.1.1", {"Root": {"$comment": "a", "type": "object"}}), "$comment": "kept"}
        self.assertEqual(neutral_document(document)["components"]["schemas"], {"Root": {"type": "object"}})
        self.assertEqual(neutral_document(document)["$comment"], "kept")

        operations = {"schema-read": {"status": "accept", "value": {}}, "read {}": {"status": "accept"},
                      "write a": {"status": "accept", "value": {"a": 1}, "valid": True}, "write": {"status": "reject"}}
        same = lambda exe, op, arg: {key: value for key, value in operations[(op + " " + arg).rstrip()].items()
                                     if key != "valid"}
        with patch("run.observe", side_effect=same):
            self.assertEqual(neutral_errors(operations, None), [])
        for key, other in (("write a", {"status": "accept", "value": {"a": 2}}), ("write", {"status": "accept"}),
                           ("read {}", {"status": "reject"})):
            with self.subTest(key=key), patch("run.observe",
                                              side_effect=lambda exe, op, arg: other if (op + " " + arg).rstrip() == key
                                              else same(exe, op, arg)):
                errors = neutral_errors(operations, None)
                self.assertEqual(len(errors), 1)
                self.assertTrue(errors[0].startswith("neutral: " + key + ":"))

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

    def test_number_decimals(self):
        base = next(c for c in generator_cases() if c.name == "numbers-2020-12")
        low = {"type": "number", "minimum": -1.7976931348623157e308}
        big = 18446744073709552000  # JSON writes the double 2**64 as 1.8446744073709552e19

        def compare(source, generated):
            document = {"$schema": DIALECT, **obj({"x": source})}
            case = replace(base, oracle=document, document=document)
            return compare_schema(case, {"$schema": DIALECT, **obj({"x": generated})}, "read", "schema-read",
                                  validator)

        self.assertEqual(compare({"type": "number", "maximum": big}, {**low, "maximum": float(big)}), (set(), []))
        # The reader holds the bound as 2**64, so it rejects the default as the source does and keeps it.
        warnings, errors = compare({"type": "number", "exclusiveMaximum": big, "default": big},
                                   {**low, "exclusiveMaximum": float(big)})
        self.assertEqual(errors, [])
        self.assertNotIn(("/properties/x/default", "metadata-loss", "read"), warnings)
        warnings, errors = compare({"type": "number", "default": 2**64}, {**low, "maximum": 1.7976931348623157e308})
        self.assertEqual(errors, [])
        self.assertIn(("/properties/x/default", "metadata-loss", "read"), warnings)
        # A whole float stands for its shortest text: an integer bound, or a double bound that the reader keeps.
        near = 1.0000000000000001e18
        warnings, errors = compare({"type": "number", "maximum": near, "default": near},
                                   {**low, "maximum": 1000000000000000100})
        self.assertEqual(errors, [])
        self.assertIn(("/properties/x/default", "metadata-loss", "read"), warnings)
        self.assertEqual(compare({"type": "number", "maximum": 1e23, "default": 1e23},
                                 {**low, "maximum": 1e23, "default": 1e23}), (set(), []))
        uri = "https://example.test/numbers.json"
        document = {"$schema": DRAFT7, **obj({"x": {"$ref": uri + "#/definitions/N"}})}
        numbers = {"$schema": DRAFT7, "definitions": {"N": {"type": "number", "maximum": 1e23}}}
        resources = {uri: ("numbers.json", numbers)}
        case = replace(base, oracle=document, document=document, resources=resources)
        self.assertEqual(compare_schema(case, {"$schema": DIALECT, **obj({"x": {**low, "maximum": 1e23}})}, "read",
                                        "schema-read", validator), (set(), []))

    def test_union_overlap(self):
        integer, string, open_object = {"type": "integer"}, {"type": "string"}, {"type": "object"}
        kind = lambda value, access=None: {**string, "enum": [value], **({access: True} if access else {})}
        tagged = lambda access, *required: [
            obj({"kind": kind("a", access), "n": integer}, *required),
            {"type": "object", "properties": {"kind": kind("b", access)}, "required": list(required)}]
        null_or = lambda kinds, **keys: {"type": [*kinds, "null"], **keys}
        nullable = [obj({"k": null_or(["string"], enum=["a", None]), "n": integer}, "k"),
                    {"type": "object", "properties": {"k": null_or(["boolean"])}, "required": ["k"]}]
        null_union = lambda k, other: [obj({"k": k, "n": integer}, "k"),
                                       {"type": "object", "properties": {"k": other}, "required": ["k"]}]
        root = {"$defs": {"List": obj({"next": {"$ref": "#/$defs/List"}, "n": integer}),
                          "U": {"anyOf": [string, {"$ref": "#/$defs/U"}]}}}
        either = {"anyOf": [string, integer]}
        for alternatives, expected in (
                ([obj({"n": integer}), open_object], True),
                ([obj({"n": {**integer, "minimum": 0, "maximum": 9}}), open_object], False),
                ([obj({"n": {**integer, "minimum": 0, "exclusiveMaximum": 9}}), open_object], False),
                ([obj({"n": {**integer, "exclusiveMinimum": 0}}), open_object], True),
                ([obj({"n": integer}, "n"), {"type": "object", "properties": {"n": integer}}], False),
                ([obj({"n": integer}), {**open_object, "properties": {"k": string}, "required": ["k"]}], False),
                (tagged(None, "kind"), False),
                (tagged("readOnly", "kind"), False),
                (tagged(None), True),
                (nullable, True),
                ([{"$ref": "#/$defs/List"}, open_object], True),
                ([obj({"l": {"$ref": "#/$defs/List", "title": "L", "deprecated": True}}), open_object], True),
                ([obj({"n": integer}, "n"), obj({"n": {}}, "n")], True),
                ([obj({"n": integer}, "n"), obj({"n": True}, "n")], True),
                ([obj({"n": integer}, "n"), obj({"l": {"type": "array", "items": True}}, "l")], False),
                ([obj({"l": {"type": "array", "items": integer}}), obj({"l": {"type": "array", "items": True}})],
                 True),
                ([obj({"n": {**integer, "minimum": 0, "maximum": 9}}, "n"), obj({"n": {"title": "N"}}, "n")], False),
                (null_union({"anyOf": [string, {"type": "null"}]}, {"type": "boolean"}), False),
                (null_union({"oneOf": [{"type": "null"}, string]}, {"type": "null"}), True),
                # Alternatives of distinct JSON kinds never match one value.
                ([obj({"n": integer}), {"type": "array"}], False),
                ([{**open_object, "additionalProperties": integer}, {"type": "array", "items": string}], False),
                ([string, {"anyOf": [integer, open_object]}], False),
                # An integer is a number, so 1 matches both alternatives.
                ([{"type": ["integer", "object"], "properties": {"n": integer}}, {"type": "number"}], True),
                # A union accepts the kinds of its alternatives, and a cycle accepts any value.
                (null_union(either, integer), True),
                (null_union(either, {"type": "boolean"}), False),
                (null_union({"$ref": "#/$defs/U"}, {"type": "boolean"}), True)):
            with self.subTest(alternatives=alternatives):
                self.assertEqual(UnionOverlap(root)(alternatives), expected)

    def test_pattern_object_overlap(self):
        integer, string = {"type": "integer"}, {"type": "string"}
        po = lambda patterns, **keys: {"type": "object", "patternProperties": patterns, **keys}
        for alternatives, expected in (
                # A pattern value reads x as std::int64_t, and a double of the other alternative keeps it.
                ([po({"^x$": integer, "^y$": string}, additionalProperties=False), obj({"x": {"type": "number"}}, "x")],
                 True),
                ([obj({"x": {"type": "number"}}, "x"), po({"^x$": integer, "^y$": string}, additionalProperties=False)],
                 True),
                # A pattern can take the required key, so additionalProperties false does not separate them.
                ([obj({"n": integer}, "n"), po({"^a": True, "^b": string}, additionalProperties=False)], True),
                ([obj({"n": integer}, "n"), po({"^a": string, "^b": string}, additionalProperties=False)], False),
                # A covered fallback receives no key, and a lowered universal map is a map of its value.
                ([po({".*": string, "^b": {"type": "boolean"}}), obj({"n": integer}, "n")], False),
                ([po({".*": string, "^b": True}), obj({"n": integer}, "n")], True),
                ([po({"^a": string, "^b": string}), obj({"n": integer}, "n")], True),
                ([po({".*": string}), obj({"n": integer}, "n")], False),
                ([po({".*": True}), obj({"n": integer}, "n")], True)):
            with self.subTest(alternatives=alternatives):
                self.assertEqual(UnionOverlap({})(alternatives), expected)

    def test_pattern_objects(self):
        string, digit = {"type": "string"}, {"type": "integer", "minimum": 0, "maximum": 9}
        po = lambda patterns, **keys: {"type": "object", "patternProperties": patterns, **keys}
        source = obj({"o": po({"z$": string, "^a": digit}), "c": po({"^a": string, "^b": True}, additionalProperties=False),
                      "n": {**po({"^x": string}, additionalProperties={"type": "boolean"}), "type": ["object", "null"]},
                      "u": po({".*": digit}, additionalProperties={"$comment": "c"}),
                      "w": po({"": string}, additionalProperties={"properties": {"title": string}})})
        case = Case("patterns", {}, {"$schema": DIALECT, **source}, [])
        struct = lambda patterns, fallback: {"type": "object", "properties": {}, "patternProperties": patterns,
                                             "additionalProperties": fallback}
        good = {"$schema": DIALECT, "$ref": "#/$defs/Root", "$defs": {
            "Root": obj({"o": struct({"z$": string, "^a": digit}, {}), "c": struct({"^a": string, "^b": {}}, False),
                         "n": {"anyOf": [{"$ref": "#/$defs/N"}, {"type": "null"}]},
                         "u": {"type": "object", "additionalProperties": digit},
                         "w": {"type": "object", "additionalProperties": string}}),
            "N": struct({"^x": string}, {"type": "boolean"})}}
        lost = {("/properties/u/additionalProperties", "metadata-loss", "schema-read")}
        compare = lambda schema, c=case: compare_schema(c, schema, "read", "schema-read", validator)
        self.assertEqual(compare(good), (lost, []))
        text = json.dumps(good)
        for old, new in (('"z$": {"type": "string"}, "^a"', '"^a": {"type": "integer", "minimum": 0, "maximum": 9}, "z$"'),
                         ('"maximum": 9}}, "additionalProperties": {}', '"maximum": 8}}, "additionalProperties": {}'),
                         ('"properties": {}, "patternProperties": {"z$"', '"patternProperties": {"z$"'),
                         ('"maximum": 9}}, "additionalProperties": {}}', '"maximum": 9}}}'),
                         ('"maximum": 9}}, "additionalProperties": {}}', '"maximum": 9}}, "additionalProperties": false}'),
                         ('"^b": {}}, "additionalProperties": false', '"^b": {}}, "additionalProperties": {}'),
                         ('"^b": {}}', '"^b": {}, "^c": {}}'), ('"^b": {}}', '"^b": {"type": "string"}}'),
                         ('{"type": "boolean"}', '{}'),
                         ('"additionalProperties": {"type": "string"}}', '"additionalProperties": {}}')):
            with self.subTest(change=old):
                schema = json.loads(text.replace(old, new, 1))
                self.assertNotEqual(schema, good)
                self.assertTrue(compare(schema)[1])
        # Without the patterns, a pattern object is a map of any value, and the universal map keeps its value.
        relaxed = replace(case, no_pattern=True)
        dropped = {"type": "object"}
        loose = json.loads(text)
        loose["$defs"]["Root"]["properties"].update({"o": dropped, "c": dropped, "n": {"type": ["object", "null"]}})
        expected = {(at, category, op) for at in ("/properties/o/patternProperties/z$",
                                                  "/properties/o/patternProperties/^a",
                                                  "/properties/c/patternProperties/^a",
                                                  "/properties/c/patternProperties/^b",
                                                  "/properties/c/additionalProperties",
                                                  "/properties/n/patternProperties/^x",
                                                  "/properties/n/additionalProperties")
                    for category, op in (("accepts-invalid", "read"), ("output-unchecked", "write"))}
        self.assertEqual(compare(loose, relaxed), (expected | lost, []))
        self.assertTrue(compare(good, relaxed)[1])

    def test_pattern_wrappers(self):
        case = next(c for c in generator_cases() if c.name == "pattern-object-write-split")
        number = {"type": "number", "enum": [1, 1.5], "minimum": -1.7976931348623157e308,
                  "maximum": 1.7976931348623157e308}
        v = {"type": "object", "properties": {"x": number}, "additionalProperties": False}
        ref = lambda name: {"$ref": "#/$defs/acceptance." + name}
        either = lambda name: {"anyOf": [ref(name), {"type": "boolean"}]}

        def generated(b, c, *names):
            root = {"type": "object", "properties": {}, "additionalProperties": False,
                    "patternProperties": {"^a": {"type": "string"}, "^b": b, "^c": c}}
            return {"$schema": DIALECT, "$ref": "#/$defs/acceptance.Root",
                    "$defs": {"acceptance.Root": root, **{"acceptance." + name: v for name in names}}}

        compare = lambda schema, op="schema-write": compare_schema(case, schema, "write", op, validator)
        self.assertEqual(compare(generated(ref("V"), either("V"), "V"), "schema-read"), (set(), []))
        written = {"anyOf": [ref("V-Output"), ref("V-Input")]}
        wrapped = {"anyOf": [either("V-Output"), either("V-Input")]}
        self.assertEqual(compare(generated(written, wrapped, "V-Output", "V-Input")), (set(), []))
        self.assertTrue(compare(generated(written, wrapped, "V-Output", "V-Input"), "schema-read")[1])
        for name, b, c in (("no ^b wrapper", ref("V-Input"), wrapped),
                           ("same branches", {"anyOf": [ref("V-Output"), ref("V-Output")]}, wrapped),
                           ("swapped", {"anyOf": [ref("V-Input"), ref("V-Output")]}, wrapped),
                           ("no ^c wrapper", written, either("V-Output")),
                           ("swapped ^c", written, {"anyOf": [either("V-Input"), either("V-Output")]})):
            with self.subTest(mutation=name):
                self.assertTrue(compare(generated(b, c, "V-Output", "V-Input"))[1])
        schema = generated(written, wrapped, "V-Output", "V-Input")
        schema["$defs"]["acceptance.Root"]["patternProperties"]["^a"] = {"anyOf": [{"type": "string"}, ref("V-Input")]}
        self.assertTrue(compare(schema)[1])
        # A site that the case does not list compares its value as it is, also when a wrapper holds two equal forms.
        text = {"type": "string", "maxLength": 3}
        source = {"$schema": DIALECT, "$defs": {"S": text}, "type": "object",
                  "patternProperties": {"^a": {"type": "string"}, "^b": {"$ref": "#/$defs/S"}}, "additionalProperties": False}
        two = Case("two-strings", {}, source, [])
        root = {"type": "object", "properties": {}, "additionalProperties": False,
                "patternProperties": {"^a": {"type": "string"}, "^b": ref("S")}}
        plain = {"$schema": DIALECT, "$ref": "#/$defs/acceptance.Root",
                 "$defs": {"acceptance.Root": root, "acceptance.S": text}}
        self.assertEqual(compare_schema(two, plain, "write", "schema-write", validator), (set(), []))
        root["patternProperties"]["^b"] = {"anyOf": [ref("S-Output"), ref("S-Input")]}
        plain["$defs"].update({"acceptance.S-Output": text, "acceptance.S-Input": text})
        self.assertTrue(compare_schema(two, plain, "write", "schema-write", validator)[1])

    def test_any_values(self):
        source = obj({"a": True, "b": {"title": "B", "default": {"k": [1, None]}}, "c": {"default": 2**64},
                      "l": {"type": "array", "items": True}, "n": {"type": "array", "items": {"title": "N"}},
                      "m": {"type": "object", "additionalProperties": {"title": "V"}}}, "a")
        case = Case("any", {}, {"$schema": DIALECT, **source}, [])
        good = {"$schema": DIALECT, **obj({"a": {}, "b": {"title": "B", "default": {"k": [1, None]}}, "c": {},
                                           "l": {"type": "array", "items": {}}, "n": {"type": "array", "items": {}},
                                           "m": {"type": "object", "additionalProperties": {}}}, "a")}
        lost = {("/properties/c/default", "metadata-loss", "read"), ("/properties/c/default", "metadata-loss",
                                                                     "schema-read"),
                ("/properties/n/items/title", "metadata-loss", "schema-read"),
                ("/properties/m/additionalProperties/title", "metadata-loss", "schema-read")}
        compare = lambda schema: compare_schema(case, schema, "read", "schema-read", validator)
        self.assertEqual(compare(good), (lost, []))
        self.assertEqual(compare(json.loads(json.dumps(good).replace('"a": {}', '"a": true'))), (lost, []))
        for old, new in (('"a": {}', '"a": {"type": "string"}'), ('"default": {"k": [1, null]}', '"default": 1'),
                         (', "default": {"k": [1, null]}', ''), ('"title": "B", ', ''), ('"required": ["a"]', '"required": []'),
                         ('"items": {}', '"items": {"type": "integer"}'),
                         ('"additionalProperties": {}}', '"additionalProperties": false}')):
            with self.subTest(change=old):
                schema = json.loads(json.dumps(good).replace(old, new, 1))
                self.assertNotEqual(schema, good)
                self.assertTrue(compare(schema)[1])
        nested = lambda depth: [] if depth == 1 else [nested(depth - 1)]
        # A default that the field cannot hold leaves the read model without a field initializer.
        for value, fits in ((nested(100), True), (nested(101), False), (2**64 - 1, True), (-(2**63), True), (-(2**63) - 1, False), (2**64, False),
                            (1e300, True), (2.0**64, True), ([{"k": 2**64}], False), ({"k": [0.5]}, True)):
            with self.subTest(default=value):
                one = replace(case, oracle={"$schema": DIALECT, **obj({"x": {"default": value}})})
                generated = {"$schema": DIALECT, **obj({"x": {"default": value} if fits else {}})}
                warnings, errors = compare_schema(one, generated, "read", "schema-read", validator)
                self.assertEqual(errors, [])
                self.assertEqual(("/properties/x/default", "metadata-loss", "read") in warnings, not fits)
        # A value schema that the source leaves out is not the {} of a dropped true.
        absent = Case("absent", openapi("3.1.1", {"Root": {"type": "object"}}), {"$schema": DIALECT, "type": "object"},
                      [])
        typed = {"$schema": DIALECT, "type": "object", "additionalProperties": {"type": "boolean"}}
        self.assertEqual(compare_schema(absent, typed, "read", "schema-read", validator),
                         (set(), ["/components/schemas/Root/additionalProperties: expected a value schema on both sides"]))

    def test_union_witnesses(self):
        case = next(c for c in generator_cases() if c.name == "oneOf-int64-overlap")
        key = ("/oneOf", "accepts-invalid", "read")
        self.assertTrue(outcome(case, {"n": 2**63}, False, [key]))
        self.assertFalse(outcome(case, {"n": 2**63}, True, [("/n", "rejects-valid", "read")]))
        with self.assertRaises(ValueError):
            outcome(case, {"n": 2**63}, True, [key])

        def schema_only(exe, op, arg):
            return {"status": "accept", "value": case.oracle} if op.startswith("schema-") else {"status": "reject"}

        for samples, failed in ((case.samples, False), ([({"n": 2**63}, False, ("/x", *key[1:]))], True)):
            with self.subTest(failed=failed), patch("run.observe", side_effect=schema_only):
                _, errors = exercise(replace(case, samples=samples), "read", None, {})
                self.assertEqual(any(e.startswith("witnesses without a diagnostic") for e in errors), failed, errors)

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


class RunnerArguments(unittest.TestCase):
    required = ["--generator", "g", "--library", "l"]

    def parse(self, *extra):
        with contextlib.redirect_stderr(io.StringIO()) as stderr:
            try:
                return parse_arguments([*self.required, *extra])[1]
            except SystemExit:
                return stderr.getvalue()

    def test_map_option(self):
        self.assertIsNone(self.parse().map)
        self.assertEqual(container_arguments(None), ([], []))
        for container in ("std::map", "std::unordered_map"):
            self.assertEqual(self.parse("--map", container).map, container)
            self.assertEqual(container_arguments(container),
                             (["--map=" + container], ["-DACCEPTANCE_MAP=" + container]))
        self.assertEqual(container_arguments("std::flat_map"),
                         (["--map=std::flat_map"], ["-DACCEPTANCE_MAP=std::flat_map", "-DACCEPTANCE_FLAT_MAP"]))
        self.assertIn("invalid choice", self.parse("--map", "map"))
        self.assertIn("--map requires the candidate generator", self.parse("--legacy", "--map", "std::map"))
        for cpp26, container, flags in ((False, None, ["-std=c++20"]), (False, "std::map", ["-std=c++20"]),
                                        (False, "std::unordered_map", ["-std=c++20"]),
                                        (False, "std::flat_map", ["-std=c++23"]),
                                        (True, "std::flat_map", ["-std=c++26", "-freflection"]),
                                        (True, None, ["-std=c++26", "-freflection"])):
            self.assertEqual(standard_flags(cpp26, container), flags)

    def test_map_option_reaches_commands(self):
        case = next(c for c in generator_cases() if c.name == "map-scalars")
        for container in (None, "std::map", "std::flat_map"):
            with self.subTest(container=container), tempfile.TemporaryDirectory() as work:
                args = parse_arguments([*self.required, *(["--map", container] if container else [])])[1]
                calls = []

                def fake(cli, cwd):
                    calls.append([str(a) for a in cli])
                    generated = len(calls) == 1
                    return subprocess.CompletedProcess(cli, 0 if generated else 1, "", "" if generated else "stop")

                with patch("run.command", side_effect=fake):
                    _, errors = run_case(args, case, "read", Path(work) / "case")
                self.assertEqual(errors, ["compile"])
                generation, compilation = calls
                maps = [a for a in generation if a.startswith("--map")]
                self.assertEqual(maps, ["--map=" + container] if container else [])
                defines = [a for a in compilation if a.startswith("-DACCEPTANCE_")]
                self.assertEqual(defines, container_arguments(container)[1])
                self.assertIn("-std=c++23" if container == "std::flat_map" else "-std=c++20", compilation)


@unittest.skipUnless(os.environ.get("CPPYYJSON_TEST_GENERATOR"), "set CPPYYJSON_TEST_GENERATOR to test the containers")
class MapContainers(unittest.TestCase):
    """Run the same models with each dictionary container through the public API."""

    string = {"type": "string"}
    item = obj({"name": string, "n": {"type": "integer", "minimum": 0, "default": 5}}, "name")
    document = {"$schema": DIALECT, "$defs": {"Item": item}, **obj({
        "items": {"type": "object", "additionalProperties": {"$ref": "#/$defs/Item"}},
        "open": {"type": "object", "properties": {"k": string}, "required": ["k"],
                 "additionalProperties": {"type": "integer", "minimum": 0}},
        "flags": {"type": "object", "additionalProperties": {"type": "boolean"}}}, "items", "open", "flags")}
    base = {"items": {"b": {"name": "x"}, "a": {"name": "y", "n": 7}}, "open": {"k": "s", "z": 2, "c": 1},
            "flags": {"y": True, "x": False}}
    empty = {"items": {}, "open": {"k": "s"}, "flags": {}}

    @classmethod
    def generate(cls, directory, document, *options):
        directory.mkdir(parents=True)
        generator = Path(os.environ["CPPYYJSON_TEST_GENERATOR"]).resolve(strict=True)
        result = subprocess.run([generator, "-", "--namespace", "acceptance", "--root-name", "Root", *options],
                                input=json.dumps(document), capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr)
        (directory / "model.hpp").write_text(result.stdout, encoding="utf-8")
        return directory

    @classmethod
    def setUpClass(cls):
        cls.cxx = os.environ.get("CXX", "c++")
        archive = Path(os.environ.get("CPPYYJSON_TEST_LIBRARY", ROOT / "build/Debug/libcpp_yyjson.a")).resolve()
        cls.temp = tempfile.TemporaryDirectory(dir=archive.parent)
        cls.addClassCleanup(cls.temp.cleanup)
        check = subprocess.run([cls.cxx, "-std=c++23", "-fsyntax-only", "-x", "c++", "-"], text=True,
                               capture_output=True, input="#include <version>\n#ifndef __cpp_lib_flat_map\n#error\n#endif\n")
        cls.containers = ["std::map", "std::unordered_map"] + (["std::flat_map"] if not check.returncode else [])
        work = Path(cls.temp.name)

        def build(container, model):
            directory = cls.generate(work / (container[5:] + "-" + model), cls.document, "--model=" + model,
                                     "--map=" + container)
            p = command([cls.cxx, *standard_flags(False, container), "-O0", "-I", directory, "-I", ROOT / "include",
                         HERE / "container_probe.cpp", archive, "-o", directory / "probe"], directory)
            if p.returncode:
                raise RuntimeError(p.stderr)
            return (container, model), directory / "probe"

        with ThreadPoolExecutor() as pool:
            jobs = [pool.submit(build, c, m) for c in cls.containers for m in ("read", "write")]
            cls.probes = dict(job.result() for job in jobs)

    def run_probe(self, container, model, op, arg=""):
        p = command([self.probes[container, model], op, arg if isinstance(arg, str) else json.dumps(arg)],
                    self.probes[container, model].parent)
        self.assertIn(p.returncode, (0, 10), p.stderr)
        return p.returncode, p.stdout

    def pairs(self, text):
        """Return the members of each object as a list, so that order and repetition stay visible."""
        return json.loads(text, object_pairs_hook=list)

    def check_members(self, container, value):
        if isinstance(value, list) and all(isinstance(m, tuple) for m in value):
            keys = [k for k, _ in value]
            self.assertEqual(len(keys), len(set(keys)), keys)
            for _, member in value:
                self.check_members(container, member)

    def test_read_and_write(self):
        for container in self.containers:
            for model in ("read", "write"):
                with self.subTest(container=container, model=model):
                    code, out = self.run_probe(container, model, "read", self.base)
                    self.assertEqual(code, 0)
                    self.assertEqual(json.loads(out), self.base)
                    default = self.run_probe(container, model, "default", self.base)
                    self.assertEqual(default, (0, "5" if model == "read" else "null"))
                    root = dict(self.pairs(out))
                    self.check_members(container, list(root.items()))
                    open_keys = [k for k, _ in root["open"]]
                    self.assertEqual(open_keys[0], "k")
                    if container != "std::unordered_map":
                        self.assertEqual(open_keys, ["k", "c", "z"])
                        self.assertEqual([k for k, _ in root["items"]], ["a", "b"])
                        self.assertEqual([k for k, _ in root["flags"]], ["x", "y"])
                    self.assertEqual(self.run_probe(container, model, "strict", self.base), (code, out))

    def test_rejections(self):
        for container in self.containers:
            for model in ("read", "write"):
                with self.subTest(container=container, model=model):
                    for op, arg in (("read", {**self.empty, "items": {"a": {"name": "y", "n": -1}}}),
                                    ("read", {**self.empty, "open": {"k": "s", "c": -1}}),
                                    ("read", {**self.empty, "items": {"a": {"name": "y", "x": 1}}}),
                                    ("strict", {**self.empty, "flags": {"x": 1}}),
                                    ("nested=-1", self.empty), ("extra=-1", self.empty)):
                        self.assertEqual(self.run_probe(container, model, op, arg)[0], 10, (op, arg))
                    code, out = self.run_probe(container, model, "nested=1", self.empty)
                    self.assertEqual((code, json.loads(out)["items"]), (0, {"z": {"name": "", "n": 1}}))
                    code, out = self.run_probe(container, model, "extra=1", self.empty)
                    self.assertEqual((code, json.loads(out)["open"]), (0, {"k": "s", "z": 1}))

    def test_repeated_keys(self):
        # docs/validation.md leaves the member that a read takes unspecified, so any one of them passes.
        for raw, path, candidates in (
                ('{"items":{"a":{"name":"p"},"a":{"name":"q"}},"open":{"k":"s"},"flags":{}}', ("items", "a", "name"),
                 ("p", "q")),
                ('{"items":{},"open":{"k":"s","z":1,"z":2},"flags":{}}', ("open", "z"), (1, 2)),
                ('{"items":{},"open":{"k":"s"},"flags":{"x":true,"x":false}}', ("flags", "x"), (True, False))):
            for container in self.containers:
                for model in ("read", "write"):
                    with self.subTest(raw=raw, container=container, model=model):
                        self.assertEqual(self.run_probe(container, model, "strict", raw)[0], 10)
                        code, out = self.run_probe(container, model, "read", raw)
                        self.assertEqual(code, 0)
                        self.check_members(container, self.pairs(out))
                        value = json.loads(out)
                        for key in path:
                            value = value[key]
                        self.assertIn(value, candidates)

    def test_schemas_do_not_depend_on_the_container(self):
        for model in ("read", "write"):
            for op in ("schema-read", "schema-write"):
                expected = self.run_probe("std::map", model, op)
                for container in self.containers[1:]:
                    with self.subTest(container=container, model=model, op=op):
                        self.assertEqual(self.run_probe(container, model, op), expected)

    def test_headers_without_maps_need_no_new_standard(self):
        closed = {"$schema": DIALECT, **obj({"s": self.string})}
        work = Path(self.temp.name) / "c++20"
        for container in ("std::unordered_map", "std::flat_map"):
            with self.subTest(container=container):
                directory = self.generate(work / container[5:], closed, "--map=" + container)
                p = command([self.cxx, "-std=c++20", "-fsyntax-only", "-I", ROOT / "include", "-x", "c++",
                             directory / "model.hpp"], directory)
                self.assertEqual(p.returncode, 0, p.stderr)
        directory = self.generate(work / "flat_map-used", self.document, "--map=std::flat_map")
        p = command([self.cxx, "-std=c++20", "-fsyntax-only", "-I", ROOT / "include", "-x", "c++",
                     directory / "model.hpp"], directory)
        self.assertNotEqual(p.returncode, 0)
        self.assertIn("this header requires std::flat_map", p.stderr)


if __name__ == "__main__":
    unittest.main()
