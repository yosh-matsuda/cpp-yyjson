import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from jsonschema import Draft202012Validator
from jsonschema.exceptions import SchemaError
from referencing import Registry
from referencing.exceptions import Unresolvable

from cases import REJECT, cases, generator_cases


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
LEGACY = "6ea2fd5513546f94aad530b519d00ccb51f1823f"


def dump(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)


def validator(schema, assert_formats=False):
    Draft202012Validator.check_schema(schema)
    return Draft202012Validator(schema, registry=Registry(),
                                format_checker=Draft202012Validator.FORMAT_CHECKER if assert_formats else None)


def source_checks(case):
    common = validator(case.oracle, case.assert_formats)
    for data, valid in case.samples:
        if common.is_valid(data) != valid:
            raise ValueError(f"{case.name}: source oracle disagrees for {data}")
    roles = {}
    if case.role:
        component = case.document["components"]["schemas"]["Root"]
        for role in ("request", "response"):
            exempt = "readOnly" if role == "request" else "writeOnly"
            required = [key for key in component["required"] if not component["properties"][key].get(exempt)]
            roles[role] = validator({**component, "required": required})
            for value, valid in case.samples:
                if roles[role].is_valid(value) != (valid and (role != case.role or "id" in value)):
                    raise ValueError(f"{case.name}: {role} oracle disagrees for {value}")
    return common, roles


def has_diagnostic(stderr, document, pointer, category, operation, severity="warning"):
    # Keep the CLI spelling here. All four fields must belong to one diagnostic.
    record = (rf"^{re.escape(document)}#{re.escape(pointer)}: {severity} "
              rf"\[{re.escape(category)}\] \[{re.escape(operation)}\](?: |:|$)")
    return re.search(record, stderr, re.MULTILINE) is not None


def command(args, cwd):
    return subprocess.run(args, cwd=cwd, text=True, capture_output=True, timeout=180)


def observe(exe, op, arg):
    p = command([exe, op, arg], exe.parent)
    if p.returncode == 10:
        return {"status": "reject"}
    if p.returncode == 11:
        return {"status": "setup-rejected"}
    if p.returncode:
        raise RuntimeError(f"{op}: probe exited {p.returncode}: {p.stderr}")
    if op in ("read", "strict", "cast"):
        if p.stdout:
            raise ValueError(f"{op}: unexpected probe output: {p.stdout}")
        return {"status": "accept"}
    return {"status": "accept", "value": json.loads(p.stdout)}


def property_schema(schema, name):
    node = schema
    seen = set()
    while "$ref" in node:
        ref = node["$ref"]
        if not ref.startswith("#/") or ref in seen:
            raise ValueError(f"unexpected schema reference: {ref}")
        seen.add(ref)
        node = schema
        for token in ref[2:].split("/"):
            node = node[token.replace("~1", "/").replace("~0", "~")]
    return node["properties"][name]


def exercise(case, model, exe, report):
    common, roles = source_checks(case)
    legacy = model == "legacy"
    errors = []
    warnings = set(case.warnings)
    checks = report["operations"] = {}

    def check(op, arg, status="accept", expected=REJECT):
        key = f"{op} {arg}".rstrip()
        try:
            result = observe(exe, op, arg)
        except (ValueError, RuntimeError, subprocess.TimeoutExpired) as e:
            result = {"status": "error", "reason": str(e)}
            errors.append(key + ": probe error")
        checks[key] = result
        if not legacy and ((status is not None and result["status"] != status) or
                           (expected is not REJECT and result.get("value", REJECT) != expected)):
            errors.append(key)
        return result

    def check_output(key, result):
        if result["status"] != "accept":
            return
        valid = common.is_valid(result["value"])
        result["valid"] = valid
        if not legacy and not valid:
            errors.append("invalid output: " + key)
        if roles:
            result["valid_for"] = {role: schema.is_valid(result["value"]) for role, schema in roles.items()}

    for direction in ("read", "write"):
        op = "schema-" + direction
        result = check(op, "")
        if result["status"] != "accept":
            continue
        schema = result["value"]
        try:
            regenerated = validator(schema, case.assert_formats)
            for data, valid in case.samples:
                if regenerated.is_valid(data) != valid and not legacy:
                    errors.append(f"{op} {dump(data)}")
        except (SchemaError, Unresolvable) as e:
            errors.append(f"{op}: validator error: {e}")
            continue
        if not legacy and case.name == "limit":
            try:
                prop = property_schema(schema, "limit")
            except (KeyError, ValueError, TypeError) as e:
                errors.append(f"{op}: cannot locate limit metadata: {e}")
                continue
            if "default" not in prop:
                warnings.add(("/properties/limit/default", "metadata-loss", op))
            elif model != "write" or prop["default"] != -1:
                errors.append(f"{op}: incorrect default for limit")

    for data, valid in case.samples:
        arg = dump(data)
        expected = "accept" if valid else "reject"
        for op in ("read", "strict", "cast"):
            result = check(op, arg, None if model == "write" else expected)
            if roles:
                result["valid_for"] = {role: schema.is_valid(data) for role, schema in roles.items()}
        if valid:
            preserve = model != "write" and (case.name in ("presence", "nested") or case.role or case.preserve)
            result = check("roundtrip", arg, None if model == "write" else "accept", data if preserve else REJECT)
            check_output("roundtrip " + arg, result)
    if case.probe == "LIMIT" and model != "write":
        check("field", "{}", expected=case.oracle["properties"]["limit"]["default"])
    if model in ("write", "legacy"):
        for setup, output in case.writes:
            checked = check("write", setup, "reject" if output is REJECT else "accept", output)
            check_output("write " + setup, checked)
    return warnings, errors


def build_probe(cxx, include, library, directory, defines, cpp26=False):
    flags = ["-std=c++26", "-freflection"] if cpp26 else ["-std=c++20"]
    return command([cxx, *flags, "-O0", "-I", directory, "-I", include, *defines,
                    HERE / "probe.cpp", library, "-o", directory / "probe"], directory)


def run_case(args, case, model, directory):
    directory.mkdir()
    document = case.name + ".json"
    text = dump(case.document)
    (directory / document).write_text(text, encoding="utf-8")
    report = {"case": case.name, "model": model, "input_sha256": hashlib.sha256(text.encode()).hexdigest()}
    legacy = model == "legacy"
    cli = [args.generator, document, "--namespace", "acceptance"]
    cli += ["--input=openapi"] if "openapi" in case.document else ["--root-name", "Root"]
    if model in ("read", "write"):
        cli.append("--model=" + model)
    if args.cpp26:
        cli.append("--cpp26")
    if case.assert_formats:
        cli.append("--formats=assertion")
    gen = command(cli, directory)
    stderr = gen.stderr.strip()
    if legacy and stderr.startswith("cpp-yyjson-codegen: unknown option --input=openapi\nusage:"):
        stderr = stderr.splitlines()[0]
    report["generation"] = {"exit": gen.returncode, "stderr": stderr}
    if gen.returncode:
        unsupported = (legacy and "openapi" in case.document and gen.returncode == 2
                       and stderr == "cpp-yyjson-codegen: unknown option --input=openapi")
        return report, [] if unsupported else ["generation"]
    (directory / "model.hpp").write_text(gen.stdout, encoding="utf-8")
    defines = ["-DLEGACY"] if legacy else []
    if case.probe:
        defines.append("-D" + case.probe)
    p = build_probe(args.cxx, args.include, args.library, directory, defines, args.cpp26)
    if p.returncode:
        report["compile_error"] = p.stderr
        return report, ["compile"]

    warnings, errors = exercise(case, model, directory / "probe", report)
    if not legacy:
        for pointer, category, op in sorted(warnings):
            if not has_diagnostic(gen.stderr, document, pointer, category, op):
                errors.append(f"missing diagnostic: {pointer} {category} {op}")
        for category in sorted({w[1] for w in warnings}):
            promoted = command([*cli, "--warnings-as-errors=" + category], directory)
            report.setdefault("promotion", {})[category] = {
                "exit": promoted.returncode, "stderr": promoted.stderr.strip()}
            if promoted.returncode <= 0 or not any(
                has_diagnostic(promoted.stderr, document, ptr, cls, op, "error")
                for ptr, cls, op in warnings if cls == category
            ):
                errors.append("warning promotion: " + category)
        if case.role:
            unrelated = command([*cli, "--warnings-as-errors=rejects-valid"], directory)
            report["promotion"]["rejects-valid"] = {"exit": unrelated.returncode, "stderr": unrelated.stderr.strip()}
            if unrelated.returncode:
                errors.append("unrelated warning promotion: rejects-valid")
    else:
        report["validated_write"] = "unavailable; write and roundtrip use plain write"
    return report, errors


def main():
    parser = argparse.ArgumentParser(description="Check generated C++ models against the acceptance cases.")
    parser.add_argument("--generator", type=Path, required=True)
    parser.add_argument("--library", type=Path, required=True, help="Bundled yyjson archive matching --include")
    parser.add_argument("--include", type=Path, default=ROOT / "include")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--legacy", action="store_true", help=f"Record observations from {LEGACY}")
    parser.add_argument("--case", choices=[c.name for c in (*cases(), *generator_cases())], action="append")
    parser.add_argument("--json-schema", action="store_true", help="Run the JSON Schema cases only")
    parser.add_argument("--cpp26", action="store_true", help="Test C++26 annotations with a reflection-enabled GCC")
    parser.add_argument("--work-dir", type=Path, default=ROOT / "build")
    args = parser.parse_args()
    selected = list(cases())
    if not args.legacy:
        selected.extend(generator_cases())
    if args.json_schema:
        selected = [case for case in selected if "openapi" not in case.document]
    if args.case and not set(args.case) <= {case.name for case in selected}:
        parser.error("requested case is not in the selected suite")
    for name in ("generator", "library", "include", "work_dir"):
        setattr(args, name, getattr(args, name).resolve())
    args.work_dir.mkdir(exist_ok=True, parents=True)
    failures = 0
    with tempfile.TemporaryDirectory(dir=args.work_dir) as tmp:
        for case in selected:
            if args.case and case.name not in args.case:
                continue
            models = ("read", "write", "default") if case.name == "limit" else ("read", "write")
            for model in (("legacy",) if args.legacy else models):
                report, errors = run_case(args, case, model, Path(tmp) / (case.name + "-" + model))
                if errors:
                    report["failures"] = errors
                    failures += len(errors)
                print(dump(report), flush=True)
    return int(failures != 0)


if __name__ == "__main__":
    sys.exit(main())
