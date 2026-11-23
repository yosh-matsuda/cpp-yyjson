from decimal import Decimal
import hashlib
import json
import os
from pathlib import Path
from subprocess import CompletedProcess, TimeoutExpired
import tempfile
import unittest
from unittest.mock import patch

from corpus import compatible, encode, generate, inventory, suite_inputs, verify_tree


class Corpus(unittest.TestCase):
    def test_disjoint_releases(self):
        for spec, expected in (("4,<=6,9999", [4, 6, 9999]), ("<=3,7", [3, 7, 2019, 2020, 9999]),
                               ("=3,7,<=2020", [3, 7, 2019, 2020]), ("=2019", [2019])):
            with self.subTest(spec=spec):
                self.assertEqual([v for v in (3, 4, 6, 7, 2019, 2020, 9999) if compatible(spec, v)], expected)

    def test_dialect_selection_preserves_schema(self):
        schemas = [False, {"minimum": Decimal("1.0000000000000001")}, {"$schema": "urn:custom"}]
        groups = [{"description": "test", "tests": [], "schema": s} for s in schemas]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "case.json").write_text(encode({"tests": groups}), encoding="utf-8")
            rows = list(suite_inputs(root))
            with self.assertRaises(ValueError):
                verify_tree(root, "bad pin")
        self.assertEqual([c["dialect_input"] for c, _ in rows[:4]], ["unselectable"] * 3 + ["implicit"])
        for case, body in rows[4:8]:
            self.assertEqual(json.loads(body, parse_float=Decimal), {"$schema": case["dialect"], **schemas[1]})
        self.assertEqual([json.loads(body) for _, body in rows[8:]], [schemas[2]] * 4)

    def test_only_clean_diagnosed_refusals(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "schema.json"
            for rc, stdout, stderr, status in (
                (1, b"", b"schema.json#/$schema: unsupported dialect\n", "diagnosed-refusal"),
                (0, b"", b"", "generation-error"), (1, b"partial header", b"schema.json#: message\n", "generation-error"),
                (-6, b"", b"schema.json#: message\n", "generation-error"), (1, b"", b"unclassified\n", "generation-error"),
                (1, b"", b"schema.json#/a: first\nschema.json#/b: second\n", "generation-error"),
            ):
                with self.subTest(rc=rc, stderr=stderr), patch("corpus.subprocess.run",
                        return_value=CompletedProcess([], rc, stdout, stderr)):
                    self.assertEqual(generate("cli", path, b"{}", "read", False, Path(tmp))["outcome"], status)

    def test_diagnostics_do_not_depend_on_the_input_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp).resolve() / "schema.json"
            message = f"schema.json#/$ref: cannot resolve {(path.parent / 'other.json').as_posix()}\n"
            with patch("corpus.subprocess.run", return_value=CompletedProcess([], 1, b"", message.encode())):
                record = generate("cli", path, b"{}", "read", False, path.parent)
            self.assertEqual(record["diagnostics"], ["schema.json#/$ref: cannot resolve ./other.json"])

    def test_control_characters_in_refusal_location(self):
        for key in ("a\nb", "a\rb", "a\fb", "a\r\nb", "a~/\nb"):
            pointer = key.replace("~", "~0").replace("/", "~1")
            message = f"<stdin>#/properties/{pointer}/type: unsupported property type"
            data = encode({"properties": {key: {"type": "number"}}}).encode()
            stderr = (message + "\n").replace("\n", os.linesep).encode()
            with self.subTest(key=key), patch("corpus.subprocess.run", return_value=CompletedProcess([], 1, b"", stderr)):
                row = generate("cli", None, data, "read", False, Path("."))
                self.assertEqual((row["outcome"], row["diagnostics"]), ("diagnosed-refusal", [message]))

    def test_census_counts_and_cli_contract(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            suite, store, out = root / "suite", root / "store", root / "out"
            (suite / "optional").mkdir(parents=True)
            store.mkdir()
            groups = [{"description": "boolean", "tests": [], "schema": False},
                      {"description": "assert format", "tests": [], "schema": {"type": "string"},
                       "tags": ["format-assertion"], "compatibility": "=2020"}]

            def fixture(base, entries):
                manifest = b""
                for name, value in entries:
                    data = json.dumps(value).encode()
                    (base / name).write_bytes(data)
                    manifest += name.encode() + b"\0" + hashlib.sha256(data).digest()
                return hashlib.sha256(manifest).hexdigest()

            suite_pin = fixture(suite, [("Z.json", {"tests": groups}), ("a.json", {"tests": []}),
                                        ("optional/x.json", {})])
            store_pin = fixture(store, [("local.json", {})])
            calls = []

            def cli(args, *, input, cwd, **kwargs):
                arg, *options = args[1:]
                value = json.loads(input) if input is not None else None
                calls.append((arg, options, value, cwd))
                if arg != "-":
                    if "--model=write" in options:
                        raise TimeoutExpired(args, 30)
                    return CompletedProcess(args, 2, b"", b"I/O error\n")
                if value is False:
                    return CompletedProcess(args, 1, b"", b"<stdin>#: expected an object\n")
                header = b"header\r\n" if "--model=read" in options else b"header\n"
                return CompletedProcess(args, 0, header, b"")

            with patch("corpus.SUITE", suite_pin), patch("corpus.STORE", store_pin), patch("corpus.subprocess.run", cli):
                self.assertEqual(inventory(Path(__file__), suite, store, out), 1)
            rows = [json.loads(line) for line in (out / "generation.jsonl").read_text().splitlines()]
            self.assertEqual(len(rows), 12)
            self.assertEqual(len(calls), 6)
            summary = json.loads((out / "summary.json").read_bytes())
            self.assertEqual(summary["excluded_suite_files"], ["optional/x.json"])
            counts = {(r["source"], r["model"], r["outcome"]): r["count"] for r in summary["counts"]}
            prefix = ["--namespace", "acceptance", "--root-name", "Root"]
            for i, model in enumerate(("read", "write")):
                options = [*prefix, "--model=" + model]
                self.assertEqual(calls[i], ("-", options, False, out / "headers"))
                self.assertEqual(calls[2 + i], ("-", [*options, "--formats=assertion"],
                                 {"$schema": "https://json-schema.org/draft/2020-12/schema", "type": "string"},
                                 out / "headers"))
                self.assertEqual(calls[4 + i], ("local.json", options, None, store))
                for kind, count in (("dialect-unselectable", 3), ("generated", 1), ("diagnosed-refusal", 1)):
                    self.assertEqual(counts["suite", model, kind], count)
            self.assertEqual(counts["store", "read", "generation-error"], 1)
            self.assertEqual(counts["store", "write", "timeout"], 1)
            self.assertEqual([p.read_bytes() for p in (out / "headers").iterdir()], [b"header\n"])
