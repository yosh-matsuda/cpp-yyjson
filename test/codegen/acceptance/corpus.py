import argparse
from collections import Counter
from decimal import Decimal
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess


SUITE = "d4dc6449c90e15f32de0a3b66352b9807e42d74fde95e168fba451a53e1e1a2a"
STORE = "974599328666926aabf489e68be02468bb6b7761bf6b04deff7d16f8ecf56649"
DIALECTS = {
    6: "http://json-schema.org/draft-06/schema#",
    7: "http://json-schema.org/draft-07/schema#",
    2019: "https://json-schema.org/draft/2019-09/schema",
    2020: "https://json-schema.org/draft/2020-12/schema",
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def verify_tree(root, expected):
    manifest = hashlib.sha256()
    for path in sorted((p for p in root.rglob("*") if p.is_file()), key=lambda p: p.relative_to(root).as_posix()):
        manifest.update(path.relative_to(root).as_posix().encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    if manifest.hexdigest() != expected:
        raise ValueError(f"{root}: input differs from the release corpus")


def compatible(constraints, version):
    for term in constraints.split(","):
        op, release = re.fullmatch(r"(<=|=)?([0-9]+)", term).groups()
        release = int(release)
        matches = version <= release if op == "<=" else version == release if op == "=" else version >= release
        if version <= release:
            break
    return matches


def encode(value):
    if isinstance(value, Decimal):
        return str(value)
    if isinstance(value, list):
        return "[" + ",".join(map(encode, value)) + "]"
    if isinstance(value, dict):
        return "{" + ",".join(json.dumps(k) + ":" + encode(v) for k, v in value.items()) + "}"
    return json.dumps(value, allow_nan=False)


def suite_inputs(root):
    for path in sorted(root.glob("*.json"), key=lambda p: p.name):
        for i, group in enumerate(json.loads(path.read_bytes(), parse_float=Decimal)["tests"]):
            for version, uri in DIALECTS.items():
                if "compatibility" in group and not compatible(group["compatibility"], version):
                    continue
                schema = group["schema"]
                case = {"source": "suite", "file": path.name, "group": i, "description": group["description"],
                        "dialect": uri, "samples": len(group["tests"]), "tags": group.get("tags", []),
                        "external_uris": sorted(group.get("externalSchemas", {}))}
                if isinstance(schema, dict) and "$schema" not in schema:
                    schema = {"$schema": uri, **schema}
                    case["dialect_input"] = "inserted"
                elif isinstance(schema, bool):
                    case["dialect_input"] = "implicit" if version == 2020 else "unselectable"
                else:
                    case["dialect_input"] = "declared"
                yield case, encode(schema).encode()


def schema_refusal(log, entry, data):
    match = re.fullmatch(r"([^\n]+?)#(/.*?)?: [^\n]+\n", log, re.DOTALL)
    if not match:
        return False
    pointer = match[2] or ""
    if "\n" not in pointer:
        return True
    if match[1] != entry:
        return False
    value = json.loads(data)
    for token in pointer[1:].split("/"):
        token = token.replace("~1", "/").replace("~0", "~")
        if isinstance(value, dict) and token in value:
            value = value[token]
        elif isinstance(value, list) and re.fullmatch(r"0|[1-9][0-9]*", token) and int(token) < len(value):
            value = value[int(token)]
        else:
            return False
    return True


def generate(cli, path, data, model, assertion, headers):
    args = [cli, path.name if path else "-", "--namespace", "acceptance", "--root-name", "Root", "--model=" + model]
    if assertion:
        args.append("--formats=assertion")
    try:
        p = subprocess.run(args, input=None if path else data, cwd=path.parent if path else headers,
                           capture_output=True, timeout=30)
    except subprocess.TimeoutExpired:
        return {"outcome": "timeout"}
    log = p.stderr.decode("utf-8", errors="backslashreplace").replace(os.linesep, "\n")
    if path:
        directory = path.parent.resolve()
        for prefix in (str(directory) + os.sep, directory.as_posix() + "/"):
            log = log.replace(prefix, "./")
    record = {"exit": p.returncode, "diagnostics": log.removesuffix("\n").split("\n") if log else []}
    if p.returncode == 0 and p.stdout.strip():
        header = p.stdout.replace(b"\r\n", b"\n")
        sha = digest(header)
        (headers / (sha + ".hpp")).write_bytes(header)
        return {**record, "outcome": "generated", "header_sha256": sha}
    if p.returncode == 1 and not p.stdout and schema_refusal(log, path.name if path else "<stdin>", data):
        return {**record, "diagnostics": [log.removesuffix("\n")], "outcome": "diagnosed-refusal"}
    return {**record, "outcome": "generation-error"}


def inventory(cli, suite, store, out):
    verify_tree(suite, SUITE)
    verify_tree(store, STORE)
    out.mkdir()
    headers = out / "headers"
    headers.mkdir()
    counts = Counter()
    with (out / "generation.jsonl").open("x", encoding="utf-8", newline="\n") as log:
        def record(case, path, data):
            for model in ("read", "write"):
                result = ({"outcome": "dialect-unselectable"} if case.get("dialect_input") == "unselectable" else
                          generate(cli, path, data, model, "format-assertion" in case.get("tags", []), headers))
                counts[case["source"], model, result["outcome"]] += 1
                print(json.dumps({**case, "input_sha256": digest(data), "model": model, **result}), file=log)

        for case, data in suite_inputs(suite):
            record(case, None, data)
        for path in sorted(store.rglob("*.json"), key=lambda p: p.relative_to(store).as_posix()):
            data = path.read_bytes()
            obj = json.loads(data)
            record({"source": "store", "file": path.relative_to(store).as_posix(),
                    "dialect": obj.get("$schema") if isinstance(obj, dict) else None}, path, data)
    summary = {"cli_sha256": digest(cli.read_bytes()), "suite_manifest": SUITE, "store_manifest": STORE,
               "excluded_suite_files": sorted(p.relative_to(suite).as_posix()
                                              for p in suite.rglob("*.json") if p.parent != suite),
               "counts": [{"source": s, "model": m, "outcome": k, "count": n}
                          for (s, m, k), n in sorted(counts.items())]}
    (out / "summary.json").write_bytes((json.dumps(summary, indent=2) + "\n").encode())
    return int(any(k in ("generation-error", "timeout") for _, _, k in counts))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Inventory generation outcomes. This does not certify conformance.")
    for option in ("generator", "suite", "store", "out"):
        parser.add_argument("--" + option, type=Path, required=True)
    args = parser.parse_args()
    raise SystemExit(inventory(args.generator.resolve(strict=True), args.suite / "validation/tests",
                               args.store / "src/schemas/json", args.out))
