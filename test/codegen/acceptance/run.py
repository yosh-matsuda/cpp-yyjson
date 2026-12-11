import argparse
from dataclasses import replace
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from urllib.parse import quote

from jsonschema import Draft7Validator, Draft202012Validator
from jsonschema.exceptions import SchemaError
from referencing import Registry, Resource
from referencing.exceptions import Unresolvable

from cases import DIALECT, DRAFT7, REJECT, Raw, cases, generator_cases
from schema_oracle import compare_schema, json_numbers, resolve, token
from store_cases import store_cases


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
LEGACY = "6ea2fd5513546f94aad530b519d00ccb51f1823f"


def dump(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)


def sample_value(data):
    return data.value if isinstance(data, Raw) else data


def sample_text(data):
    """The JSON text that the probe reads for a sample."""
    return data.text if isinstance(data, Raw) else dump(data)


class Validator:
    """A validator that reads each whole float in the schema and in the instance as the JSON text that it stands for."""

    def __init__(self, schema, assert_formats, cls, registry):
        schema = json_numbers(schema)
        cls.check_schema(schema)
        self.cls = cls
        self.inner = cls(schema, registry=registry, format_checker=cls.FORMAT_CHECKER if assert_formats else None)

    def is_valid(self, instance):
        return self.inner.is_valid(json_numbers(instance))


def validator(schema, assert_formats=False, cls=Draft202012Validator, registry=Registry()):
    return Validator(schema, assert_formats, cls, registry)


def strings(value):
    if isinstance(value, str):
        yield value
    elif isinstance(value, list):
        for item in value:
            yield from strings(item)
    elif isinstance(value, dict):
        for key, item in value.items():
            yield key
            yield from strings(item)


def nodes(value):
    if isinstance(value, (list, dict)):
        yield value
        for item in value.values() if isinstance(value, dict) else value:
            yield from nodes(item)


def check_printable(case):
    """Keep a case with a pattern to the strings on which Python's re and ECMA-262 agree, as far as the oracle uses."""
    found = [node for node in nodes([case.document, case.oracle]) if isinstance(node, dict)]
    # A key of patternProperties is a pattern too, and propertyNames holds one in its own pattern.
    if not any(isinstance(node.get("pattern"), str) or isinstance(node.get("patternProperties"), dict)
               for node in found):
        return
    texts = [sample_value(data) for data, *_ in case.samples] + [out for _, out, *_ in case.writes if out is not REJECT]
    texts += [node["default"] for node in found if "default" in node]
    for text in strings(texts):
        if any(not " " <= c <= "~" for c in text):
            raise ValueError(f"{case.name}: a case with a pattern holds a string outside printable ASCII: {text!r}")


def source_checks(case):
    check_printable(case)
    dialect = case.oracle.get("$schema", DIALECT)
    cls = {DIALECT: Draft202012Validator, DRAFT7: Draft7Validator, DRAFT7 + "#": Draft7Validator}[dialect]
    registry = Registry()
    for uri, (_, schema) in case.resources.items():
        schema = json_numbers(schema)
        cls.check_schema(schema)
        canonical = schema.get("$id", uri)
        registry = registry.with_resource(canonical, Resource.from_contents(schema))
        if canonical != uri:
            # The pinned validator uses the URI of a pointer lookup as the base for the next reference.
            aliases = {container: {key: {"$ref": canonical + f"#/{container}/" + quote(token(key), safe="")}
                                   for key in schema[container]}
                       for container in ("definitions", "$defs") if isinstance(schema.get(container), dict)}
            registry = registry.with_resource(uri, Resource.from_contents({"$schema": DRAFT7, **aliases}))
    common = validator(case.oracle, case.assert_formats, cls, registry)
    for data, valid, *_ in case.samples:
        if common.is_valid(sample_value(data)) != valid:
            raise ValueError(f"{case.name}: source oracle disagrees for {data}")
    roles = {}
    if case.role:
        component = case.document["components"]["schemas"]["Root"]
        for role in ("request", "response"):
            exempt = "readOnly" if role == "request" else "writeOnly"
            required = [key for key in component["required"] if not component["properties"][key].get(exempt)]
            roles[role] = validator({**component, "required": required})
            for value, valid, *_ in case.samples:
                value = sample_value(value)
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


def diagnostic_errors(stderr, document, expected, promoted=None):
    seen = set()
    lines = set()
    errors = []
    for line in stderr.splitlines():
        if line in lines:
            errors.append("duplicate diagnostic: " + line)
        lines.add(line)
        match = re.fullmatch(r"([^#]+)#(.*?): (warning|error) \[([^]]+)\] \[([^]]+)\](?:[: ].*)?", line)
        if not match:
            errors.append("unexpected diagnostic: " + line)
            continue
        owner, path, severity, category, operation = match.groups()
        if owner != document:
            path = owner + "#" + path
        key = path, category, operation
        if severity != ("error" if category == promoted else "warning"):
            errors.append("wrong severity: " + line)
        seen.add(key)
    if seen != expected:
        errors.append(f"diagnostics: missing {sorted(expected - seen)}, unexpected {sorted(seen - expected)}")
    return errors


WITNESS = {"accepts-invalid": False, "rejects-valid": True}


def outcome(case, data, valid, why):
    """Return whether C++ accepts a read sample. A diagnostic in why explains a difference from the source."""
    if not why:
        return valid
    if WITNESS.get(why[0][1]) != valid:
        raise ValueError(f"{case.name}: {why[0][1]} cannot explain a sample with source validity {valid}: {data}")
    return not valid


def exercise(case, model, exe, report):
    common, roles = source_checks(case)
    legacy = model == "legacy"
    errors = []
    warnings = set(case.warnings)
    checks = report["operations"] = {}
    explained = {entry[2] for entry in (*case.samples, *case.writes) if len(entry) > 2}

    def check(op, arg, status="accept", expected=REJECT):
        key = f"{op} {arg}".rstrip()
        try:
            result = observe(exe, op, arg)
        except (ValueError, RuntimeError, subprocess.TimeoutExpired) as e:
            result = {"status": "error", "reason": str(e)}
            errors.append(key + ": probe error")
        checks[key] = result
        if not legacy and ((status is not None and result["status"] != status) or
                           (expected is not REJECT and ("value" not in result or dump(result["value"]) != dump(expected)))):
            errors.append(key)
        return result

    def check_output(key, result, unchecked=False):
        if result["status"] != "accept":
            return
        valid = common.is_valid(result["value"])
        result["valid"] = valid
        if not legacy and valid == unchecked:
            errors.append(("valid" if unchecked else "invalid") + " output: " + key)
        if roles:
            result["valid_for"] = {role: schema.is_valid(result["value"]) for role, schema in roles.items()}

    for direction in ("read", "write"):
        op = "schema-" + direction
        result = check(op, "")
        if result["status"] != "accept":
            continue
        schema = result["value"]
        try:
            if not legacy and schema.get("$schema") != DIALECT:
                errors.append(f"{op}: expected a JSON Schema 2020-12 document")
            regenerated = validator(schema, case.assert_formats)
            for data, valid, *why in case.samples:
                if regenerated.is_valid(sample_value(data)) != outcome(case, data, valid, why) and not legacy:
                    errors.append(f"{op} {sample_text(data)}")
            if not legacy:
                structural = replace(case, oracle=case.normalized_schema) if case.normalized_schema else case
                lost, mismatches = compare_schema(structural, schema, model, op,
                                                  lambda s, formats=False: validator(s, formats, common.cls))
                warnings.update(lost)
                errors.extend(f"{op}: {msg}" for msg in mismatches)
        except (SchemaError, Unresolvable, KeyError, TypeError, ValueError) as e:
            errors.append(f"{op}: validator error: {e}")

    for data, valid, *why in case.samples:
        arg = sample_text(data)
        data = sample_value(data)
        accepted = outcome(case, data, common.is_valid(data), why)
        expected = "accept" if accepted else "reject"
        for op in ("read", "strict", "cast"):
            result = check(op, arg, None if model == "write" else expected)
            if roles:
                result["valid_for"] = {role: schema.is_valid(data) for role, schema in roles.items()}
        if valid and accepted:
            preserve = model != "write" and (case.name in ("presence", "nested") or case.role or case.preserve)
            result = check("roundtrip", arg, None if model == "write" else "accept", data if preserve else REJECT)
            check_output("roundtrip " + arg, result)
    if case.probe == "TAGGED_UNION" and model == "read":
        for op in ("read", "strict", "cast"):
            check(op, '{"shape":{"kind":"unknown","kind":"circle","r":1}}', "reject")
    # Python's re would judge these keys unlike ECMA-262, so the expectation is the hand-written one alone.
    for data, valid in case.ecma_samples:
        arg = sample_text(data)
        for op in ("read", "strict", "cast"):
            check(op, arg, None if model == "write" else "accept" if valid else "reject")
        if valid and model != "write":
            check("roundtrip", arg, "accept", data.value)
    if model == "write":
        for setup, output in case.ecma_writes:
            check("write", setup, "reject" if output is REJECT else "accept", output)
    if case.probe in ("LIMIT", "REF_DEFAULT", "REF_NULLABLE") and model != "write":
        limit, _, annotations, _ = resolve(case.oracle["properties"]["limit"], case.oracle, "/properties/limit",
                                        case.resources)
        check("field", "{}", expected={**limit, **annotations}["default"])
    if case.probe == "REF_ABSENT" and model != "write":
        check("field", "{}", expected=None)
    if model != "write":
        for data, output in case.fields:
            check("field", dump(data), expected=output)
    if model in ("write", "legacy"):
        for setup, output, *why in case.writes:
            if why and (output is REJECT or why[0][1] != "output-unchecked"):
                raise ValueError(f"{case.name}: only an accepted write can witness output-unchecked")
            checked = check("write", setup, "reject" if output is REJECT else "accept", output)
            check_output("write " + setup, checked, bool(why))
    if not legacy and explained - warnings:
        errors.append(f"witnesses without a diagnostic: {sorted(explained - warnings)}")
    return warnings, errors


def without_comments(schema):
    """The schema without $comment in each subschema, and without the annotations beside a $ref.

    A property named $comment stays, and so does each value inside examples.
    """
    if isinstance(schema, list):
        return [without_comments(item) for item in schema]
    if not isinstance(schema, dict):
        return schema
    dropped = ("$comment", "title", "description", "examples") if "$ref" in schema else ("$comment",)
    out = {key: value for key, value in schema.items() if key not in dropped}
    for key in ("items", "additionalProperties", "not", "if", "then", "else", "contains", "propertyNames",
                "oneOf", "anyOf", "allOf", "prefixItems"):
        if key in out:
            out[key] = without_comments(out[key])
    for key in ("properties", "patternProperties", "dependentSchemas", "$defs", "definitions"):
        if isinstance(out.get(key), dict):
            out[key] = {name: without_comments(value) for name, value in out[key].items()}
    return out


def neutral_document(document):
    if "openapi" not in document:
        return without_comments(document)
    schemas = document["components"]["schemas"]
    return {**document, "components": {**document["components"],
                                       "schemas": {name: without_comments(s) for name, s in schemas.items()}}}


def neutral_errors(operations, exe):
    """Each operation other than a schema must give the same status and value without $comment."""
    errors = []
    for key, result in operations.items():
        if key.startswith("schema-"):
            continue
        op, _, arg = key.partition(" ")
        try:
            other = observe(exe, op, arg)
        except (ValueError, RuntimeError, subprocess.TimeoutExpired) as e:
            other = {"status": "error", "reason": str(e)}
        if [result.get("status"), dump(result.get("value"))] != [other.get("status"), dump(other.get("value"))]:
            errors.append(f"neutral: {key}: {other} without $comment")
    return errors


MAPS = ("std::map", "std::unordered_map", "std::flat_map")


def standard_flags(cpp26=False, container=None):
    if cpp26:
        return ["-std=c++26", "-freflection"]
    return ["-std=c++23" if container == "std::flat_map" else "-std=c++20"]


def container_arguments(container):
    """Return the generator options and the probe defines that select a dictionary container."""
    if container is None:
        return [], []
    defines = ["-DACCEPTANCE_MAP=" + container]
    if container == "std::flat_map":
        defines.append("-DACCEPTANCE_FLAT_MAP")
    return ["--map=" + container], defines


def build_probe(cxx, include, library, directory, defines, cpp26=False, container=None, source="probe.cpp"):
    return command([cxx, *standard_flags(cpp26, container), "-O0", "-Werror=delete-incomplete",
                    "-I", directory, "-I", include, *defines, HERE / source, library, "-o", directory / "probe"],
                   directory)


def run_case(args, case, model, directory):
    directory.mkdir()
    document = case.name + ".json"
    data = case.source_bytes if case.source_bytes is not None else dump(case.document).encode()
    (directory / document).write_bytes(data)
    report = {"case": case.name, "model": model, "input_sha256": hashlib.sha256(data).hexdigest()}
    legacy = model == "legacy"
    cli = [args.generator, document, "--namespace", "acceptance"]
    cli += ["--input=openapi"] if "openapi" in case.document else ["--root-name", "Root"]
    if model in ("read", "write"):
        cli.append("--model=" + model)
    if args.cpp26:
        cli.append("--cpp26")
    map_options, map_defines = container_arguments(args.map)
    cli += map_options
    if case.assert_formats:
        cli.append("--formats=assertion")
    if case.no_pattern:
        cli.append("--no-pattern")
    for uri, (name, resource) in case.resources.items():
        resource_data = dump(resource).encode()
        (directory / name).write_bytes(resource_data)
        report.setdefault("resource_sha256", {})[uri] = hashlib.sha256(resource_data).hexdigest()
        cli.extend(["--resource", uri, name])

    def diagnostics(result):
        stderr = result.stderr.strip()
        for name, _ in case.resources.values():
            stderr = re.sub(r"^" + re.escape(str(directory / name)) + r"(?=#)", name, stderr, flags=re.MULTILINE)
        return stderr

    gen = command(cli, directory)
    stderr = diagnostics(gen)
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
    p = build_probe(args.cxx, args.include, args.library, directory, [*defines, *map_defines], args.cpp26, args.map)
    if p.returncode:
        report["compile_error"] = p.stderr
        return report, ["compile"]

    warnings, errors = exercise(case, model, directory / "probe", report)
    if case.normalized_schema and not legacy:
        for op in ("schema-read", "schema-write"):
            result = report["operations"][op]
            if result["status"] != "accept":
                continue
            emitted = directory / (op + ".json")
            emitted.write_text(dump(result["value"]), encoding="utf-8")
            regenerated = command([args.generator, emitted, "--model=" + model], directory)
            if regenerated.returncode or not regenerated.stdout.strip():
                errors.append(f"{op}: cannot regenerate header: {regenerated.stderr}")
    if case.neutral and not legacy:
        neutral = directory / "neutral"
        neutral.mkdir()
        (neutral / document).write_text(dump(neutral_document(case.document)), encoding="utf-8")
        for name, resource in case.resources.values():
            (neutral / name).write_text(dump(without_comments(resource)), encoding="utf-8")
        other = command(cli, neutral)
        if other.returncode:
            errors.append("neutral: generation")
        else:
            (neutral / "model.hpp").write_text(other.stdout, encoding="utf-8")
            p = build_probe(args.cxx, args.include, args.library, neutral, [*defines, *map_defines], args.cpp26,
                            args.map)
            if p.returncode:
                report["neutral_compile_error"] = p.stderr
                errors.append("neutral: compile")
            else:
                errors.extend(neutral_errors(report["operations"], neutral / "probe"))
    if not legacy:
        errors.extend(diagnostic_errors(stderr, document, warnings))
        categories = {w[1] for w in warnings}
        unrelated = {"rejects-valid", "accepts-invalid", "schema-quality", "metadata-loss", "output-unchecked",
                     "unknown-keyword"} - categories
        for category in sorted(categories | set(sorted(unrelated)[:1])):
            promoted = command([*cli, "--warnings-as-errors=" + category], directory)
            stderr = diagnostics(promoted)
            report.setdefault("promotion", {})[category] = {
                "exit": promoted.returncode, "stderr": stderr}
            errors.extend(diagnostic_errors(stderr, document, warnings, promoted=category))
            if (promoted.returncode > 0) != (category in categories) or promoted.returncode < 0:
                errors.append("warning promotion: " + category)
    else:
        report["validated_write"] = "unavailable; write and roundtrip use plain write"
    return report, errors


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description="Check generated C++ models against the acceptance cases.")
    parser.add_argument("--generator", type=Path, required=True)
    parser.add_argument("--library", type=Path, required=True, help="Bundled yyjson archive matching --include")
    parser.add_argument("--include", type=Path, default=ROOT / "include")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--legacy", action="store_true", help=f"Record observations from {LEGACY}")
    parser.add_argument("--case", action="append")
    parser.add_argument("--store", type=Path, help="Add acceptance cases from the pinned SchemaStore source tree")
    parser.add_argument("--json-schema", action="store_true", help="Run the JSON Schema cases only")
    parser.add_argument("--cpp26", action="store_true", help="Test C++26 annotations with a reflection-enabled GCC")
    parser.add_argument("--map", choices=MAPS, help="Generate every dictionary with this container")
    parser.add_argument("--work-dir", type=Path, default=ROOT / "build")
    args = parser.parse_args(argv)
    if args.legacy and args.map:
        parser.error("--map requires the candidate generator")
    return parser, args


def main():
    parser, args = parse_arguments()
    selected = list(cases(legacy=args.legacy))
    if not args.legacy:
        selected.extend(generator_cases())
    if args.store:
        if args.legacy:
            parser.error("--store requires the candidate generator")
        selected.extend(store_cases(args.store))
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
