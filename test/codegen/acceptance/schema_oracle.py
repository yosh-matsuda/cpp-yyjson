import json


def token(name):
    return name.replace("~", "~0").replace("/", "~1")


def resolve(node, root, path):
    seen = set()
    while isinstance(node, dict) and "$ref" in node:
        if set(node) - {"$ref", "$schema", "$defs"}:
            raise ValueError(f"{path}: unsupported sibling of $ref")
        ref = node["$ref"]
        if not ref.startswith("#/") or ref in seen:
            raise ValueError(f"{path}: unsupported or cyclic reference {ref}")
        seen.add(ref)
        node = root
        path = ref[1:]
        for key in path[1:].split("/"):
            node = node[key.replace("~1", "/").replace("~0", "~")]
    return node, path


def compare_schema(case, generated, model, operation, validator):
    source = case.oracle
    root_path = "/components/schemas/Root" if "openapi" in case.document else ""
    visited = set()
    warnings = set()
    errors = []

    def visit(left, right, path, required=False):
        left, path = resolve(left, source, path)
        right, _ = resolve(right, generated, "")
        pair = (id(left), id(right), required)
        if pair in visited:
            return
        visited.add(pair)
        if not isinstance(left, dict) or not isinstance(right, dict):
            raise ValueError(f"{path}: expected a schema object")
        a = dict(left)
        b = dict(right)
        for node in (a, b):
            node.pop("$defs", None)
            node.pop("$schema", None)
            for key in ("type", "required"):
                if isinstance(node.get(key), list):
                    node[key] = sorted(node[key])
            if node.get("additionalProperties", True) in ({}, True):
                node.pop("additionalProperties", None)
            if "dependentRequired" in node:
                node["dependentRequired"] = {k: sorted(v) for k, v in node["dependentRequired"].items()}

        if a.get("type") == "integer" or (isinstance(a.get("type"), list) and "integer" in a["type"]):
            for k, limit in (("minimum", -(2**63)), ("maximum", 2**63 - 1)):
                if k not in a and b.get(k) == limit:
                    b.pop(k)
                    warnings.add((path + "/type", "rejects-valid", "read"))

        if "default" in a:
            default_path = path + "/default"
            valid = validator(left, case.assert_formats).is_valid(a["default"])
            kinds = a.get("type")
            kinds = kinds if isinstance(kinds, list) else [kinds]
            value = a["default"]
            fits = validator({"type": kinds}).is_valid(value)
            if fits and "integer" in kinds and value is not None:
                fits = -(2**63) <= value < 2**63
            if not valid:
                warnings.add((default_path, "schema-quality", "schema"))
            presence = default_path in case.presence_defaults
            if (presence or not fits) and not required and model != "write":
                warnings.add((default_path, "metadata-loss", "read"))
            if "default" not in b:
                if model != "write" and valid and fits and not presence and not required:
                    errors.append(default_path + ": missing representable default")
                warnings.add((default_path, "metadata-loss", operation))
                a.pop("default")
            elif model != "write" and not valid and fits and not required and not presence:
                errors.append(default_path + ": regenerated an invalid sentinel")

        for key in ("readOnly", "writeOnly"):
            if key in a and key not in b:
                warnings.add((path + "/" + key, "metadata-loss", operation))
                a.pop(key)
        props, actual = a.pop("properties", {}), b.pop("properties", {})
        if props.keys() != actual.keys():
            errors.append(path + "/properties: different keys")
        for key in props.keys() & actual.keys():
            visit(props[key], actual[key], path + "/properties/" + token(key), key in a.get("required", []))
        for keyword in ("anyOf", "oneOf"):
            if keyword not in a and keyword not in b:
                continue
            alts, others = a.pop(keyword, []), b.pop(keyword, [])
            if len(alts) != len(others):
                errors.append(path + "/" + keyword + ": different alternatives")
            for i, (alt, other) in enumerate(zip(alts, others)):
                location = f"{path}/{keyword}/{i}"
                if root_path and path == root_path:
                    ref = case.document["components"]["schemas"]["Root"][keyword][i]["$ref"]
                    location = ref[1:]
                visit(alt, other, location)
        if json.dumps(a, sort_keys=True) != json.dumps(b, sort_keys=True):
            errors.append(f"{path}: expected keywords {a}, got {b}")

    visit(source, generated, root_path)
    return warnings, errors
