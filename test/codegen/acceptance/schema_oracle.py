import json
import sys
from decimal import Decimal
from urllib.parse import unquote, urldefrag, urljoin

from cases import DIALECT, DRAFT7


def token(name):
    return name.replace("~", "~0").replace("/", "~1")


def pointed(root, path):
    node = root
    if not path:
        return node
    for key in path[1:].split("/"):
        node = node[int(key)] if isinstance(node, list) else node[key.replace("~1", "/").replace("~0", "~")]
    return node


def root_id(root):
    # Draft-07 ignores each sibling of $ref, the $id of the root too.
    if root.get("$schema") in (DRAFT7, DRAFT7 + "#") and "$ref" in root:
        return None
    return root.get("$id")


def draft7_index(root, resources):
    # Map each retrieval URI and each declared $id to (document name, resource root).
    index = {}
    if root_id(root) is not None:
        index[urldefrag(root_id(root))[0]] = ("", root)
    for uri, (name, schema) in (resources or {}).items():
        index[uri] = (name, schema)
        if "$id" in schema:
            index[urldefrag(schema["$id"])[0]] = (name, schema)
    return index


SITE = ("title", "description", "examples", "$comment")


def site_notes(node):
    return {key: node[key] for key in SITE if key in node}


def entry_context(root):
    return root, "", urldefrag(root_id(root) or "")[0]


def resolve(node, root, path, resources=None, context=None, comments=None):
    """Follow the $ref chain of node, which lies in context (owner, document, base).

    The annotations beside each 2020-12 $ref go into comments as (path, notes, whether the node is the first one).
    Without comments, title, description, and examples beside a $ref are not supported.
    """
    seen = set()
    annotations = {}
    owner, document, base = context or entry_context(root)
    while isinstance(node, dict) and "$ref" in node:
        if root.get("$schema") in (DRAFT7, DRAFT7 + "#"):
            uri, fragment = urldefrag(node["$ref"])
            if uri:
                target = urljoin(base, uri)
                index = draft7_index(root, resources)
                if target not in index:
                    raise ValueError(f"{path}: unknown draft-07 resource {target}")
                document, owner = index[target]
                base = urldefrag(owner.get("$id", target))[0]
            pointer = unquote(fragment, errors="strict")
            path = document + "#" + pointer if document else pointer
            if not pointer.startswith("/") or (base, document, pointer) in seen:
                raise ValueError(f"{path}: unsupported or cyclic draft-07 reference")
            seen.add((base, document, pointer))
            node = pointed(owner, pointer)
            continue
        if set(node) - {"$ref", "$schema", "$defs", "readOnly", "writeOnly", "default", "$comment",
                        *(SITE if comments is not None else ())}:
            raise ValueError(f"{path}: unsupported sibling of $ref")
        if comments is not None and (notes := site_notes(node)):
            comments.append((path, notes, not seen))
        for key in ("default", "readOnly", "writeOnly"):
            if key in node:
                if key in annotations and json.dumps(annotations[key]) != json.dumps(node[key]):
                    raise ValueError(f"{path}: conflicting {key} annotations")
                annotations[key] = node[key]
        ref = node["$ref"]
        if not (ref == "#" or ref.startswith("#/")) or ref in seen:
            raise ValueError(f"{path}: unsupported or cyclic reference {ref}")
        seen.add(ref)
        path = ref[1:]
        node = pointed(root, path)
    if node is True:
        node = {}
    if any(key in node and json.dumps(node[key]) != json.dumps(v) for key, v in annotations.items()):
        raise ValueError(f"{path}: conflicting annotations on reference target")
    return node, path, annotations, (owner, document, base)


BOUNDS = {"minimum": max, "minItems": max, "minLength": max, "maximum": min, "maxItems": min, "maxLength": min,
          "uniqueItems": max, "minProperties": max, "maxProperties": min}


def conjoin(x, y, path):
    """Both schemas hold. Bounds and enums intersect; any other shared keyword must agree."""
    for side, other in ((x, y), (y, x)):
        # additionalProperties exempts only the keys that its own schema object declares.
        if "additionalProperties" in side and set(other.get("properties", {})) - set(side.get("properties", {})):
            raise ValueError(f"{path}: additionalProperties and properties come from different schema objects")
    out = dict(x)
    for key, value in y.items():
        if key not in out:
            out[key] = value
        elif key in BOUNDS:
            out[key] = BOUNDS[key](out[key], value)
        elif key == "enum":
            out[key] = [v for v in out[key] if any(dump(v) == dump(w) for w in value)]
        elif key == "items":
            out[key] = conjoin(out[key], value, path + "/items")
        elif (key == "additionalProperties" and isinstance(out[key], dict) and isinstance(value, dict)
              and "properties" not in x and "properties" not in y):
            # Without declared keys on either side, both value schemas apply to every key.
            out[key] = conjoin(out[key], value, path + "/additionalProperties")
        elif dump(out[key]) != dump(value):
            raise ValueError(f"{path}/{key}: conflicting constraints {out[key]} and {value}")
    return out


def dump(value):
    return json.dumps(value, sort_keys=True)


def exact(number):
    """The decimal value of a JSON number. A float stands for its shortest text, as JSON writes it."""
    return Decimal(repr(number)) if isinstance(number, float) else number


def json_numbers(value):
    """The value with each whole float as the integer of its shortest text, which a JSON validator compares."""
    if isinstance(value, float) and value.is_integer():
        return int(exact(value))
    if isinstance(value, list):
        return [json_numbers(item) for item in value]
    if isinstance(value, dict):
        return {key: json_numbers(item) for key, item in value.items()}
    return value


def binary(number):
    """The exact value of a double. A whole one is an int, which json_numbers keeps."""
    return int(number) if isinstance(number, float) and number.is_integer() else number


def read_bounds(schema):
    """The schema with the bounds and the values that the reader holds: one outside the 64-bit integers is a double."""
    double = lambda v: binary(float(v)) if isinstance(v, float) or (type(v) is int and not -(2**63) <= v < 2**64) \
        else v
    out = dict(schema)
    for key in ("minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum", "const"):
        if key in out:
            out[key] = double(out[key])
    if isinstance(out.get("enum"), list):
        out["enum"] = [double(v) for v in out["enum"]]
    return out


def nullable_form(b, generated, path):
    """Rewrite anyOf [X, {"type": "null"}] with siblings into the single schema of X that also admits null."""
    alts = b["anyOf"]
    if len(alts) != 2 or {"type": "null"} not in alts:
        return b
    branch, _, annotations, _ = resolve(alts[0] if alts[1] == {"type": "null"} else alts[1], generated, "")
    if not isinstance(branch.get("type"), str):
        raise ValueError(f"{path}: expected one type beside null")
    if "type" in b:
        raise ValueError(f"{path}: expected no type beside a nullable anyOf")
    branch = {key: value for key, value in branch.items() if key not in ("$defs", "$schema")}
    merged = conjoin({**branch, **annotations}, {k: v for k, v in b.items() if k != "anyOf"}, path)
    merged["type"] = [branch["type"], "null"]
    return merged


def null_union(s):
    """Return (keyword, index of the other alternative) for anyOf or oneOf of two where one is {"type": "null"}."""
    if not isinstance(s, dict) or ("anyOf" in s) == ("oneOf" in s):
        return None
    keyword = "anyOf" if "anyOf" in s else "oneOf"
    alts = s[keyword]
    is_null = lambda alt: isinstance(alt, dict) and alt.get("type") == "null"
    if len(alts) != 2 or not any(map(is_null, alts)):
        return None
    return keyword, 0 if is_null(alts[1]) else 1


def split_types(b, path):
    """Split the type list of an anyOf that the library writes as one schema into one alternative for each type.

    The order of the list is the order of the alternatives. The bounds of the one number type go back to it.
    """
    bounds = {k: b[k] for k in ("minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum") if k in b}
    numbers = [t for t in b["type"] if t in ("integer", "number")]
    if bounds and len(numbers) != 1:
        raise ValueError(f"{path}: expected bounds of one number type")
    out = {k: v for k, v in b.items() if k != "type" and k not in bounds}
    out["anyOf"] = [{"type": t, **(bounds if t in numbers else {})} for t in b["type"]]
    return out


def any_value(schema):
    """Whether a schema accepts every value: true, {}, or a schema that holds only $comment."""
    return schema is True or (isinstance(schema, dict) and set(schema) <= {"$comment"})


def any_fits(value, depth=0):
    """Whether a yyjson::value can hold a default as its source gives it."""
    if isinstance(value, (list, dict)):
        items = value.values() if isinstance(value, dict) else value
        return depth < 100 and all(any_fits(item, depth + 1) for item in items)
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return True
    if isinstance(value, int) and -(2**63) <= value < 2**64:
        return True
    return abs(value) <= sys.float_info.max and exact(float(value)) == exact(value)


def kept_examples(schema, at, warnings, operation):
    """Drop examples that a yyjson::value cannot keep, and compare the others by value as JSON does."""
    if "examples" not in schema:
        return
    if not all(any_fits(item) for item in schema["examples"]):
        warnings.add((at, "metadata-loss", operation))
        schema.pop("examples")
    else:
        schema["examples"] = json_numbers(schema["examples"])


def key_pattern_map(s):
    """Return (the map form, the path of its value schema, the path of its key pattern), or None.

    A map takes one key pattern: either one entry of patternProperties beside additionalProperties false, or a
    propertyNames that holds only a pattern. The map form states the pattern in propertyNames.
    """
    if not isinstance(s, dict) or "$ref" in s:
        return None
    if s.get("type") not in ("object", ["object", "null"], ["null", "object"]):
        return None
    if s.get("properties", {}) != {} or s.get("required", []) != [] or s.get("dependentRequired", {}) != {}:
        return None
    if "patternProperties" in s:
        patterns = s["patternProperties"]
        if (not isinstance(patterns, dict) or len(patterns) != 1 or s.get("additionalProperties") is not False
                or "propertyNames" in s):
            return None
        (key, value), = patterns.items()
        if not isinstance(value, dict) and value is not True:
            return None
        out = {k: v for k, v in s.items() if k != "patternProperties"}
        out["additionalProperties"], out["propertyNames"] = value, {"pattern": key}
        at = "/patternProperties/" + token(key)
        return out, at, at
    names = s.get("propertyNames")
    extra = s.get("additionalProperties", True)
    if (not isinstance(names, dict) or list(names) != ["pattern"] or not isinstance(names["pattern"], str)
            or not (extra is True or isinstance(extra, dict))):
        return None
    return dict(s), "/additionalProperties", "/propertyNames/pattern"


UNIVERSAL = ("", ".*")  # The two pattern texts that match every key, the empty key and a newline too.
NOTES = ("title", "description", "$comment", "examples", "default")


def pattern_shape(s):
    """The shape that every pattern form shares: an object with patterns, which can also name keys."""
    if not isinstance(s, dict) or "$ref" in s or "propertyNames" in s:
        return False
    if s.get("type") not in ("object", ["object", "null"], ["null", "object"]):
        return False
    patterns = s.get("patternProperties")
    extra = s.get("additionalProperties", True)
    return (isinstance(patterns, dict) and len(patterns) > 0
            and all(isinstance(v, dict) or v is True for v in patterns.values())
            and (isinstance(extra, (bool, dict))))


def plain_object(s):
    """The pattern shape without a named key, which the map forms need."""
    return (pattern_shape(s) and s.get("properties", {}) == {} and s.get("required", []) == []
            and s.get("dependentRequired", {}) == {})


def annotated(schema):
    """Whether a schema position of the schema holds an annotation. A name of a property is no position."""
    if not isinstance(schema, dict):
        return False
    if any(key in schema for key in NOTES):
        return True
    children = [schema.get(key) for key in ("items", "additionalItems", "additionalProperties", "not", "propertyNames",
                                            "contains", "if", "then", "else", "unevaluatedItems",
                                            "unevaluatedProperties", "contentSchema")]
    for key in ("properties", "patternProperties", "$defs", "definitions", "dependentSchemas", "dependencies"):
        if isinstance(schema.get(key), dict):
            children += schema[key].values()
    for key in ("items", "oneOf", "anyOf", "allOf", "prefixItems"):
        if isinstance(schema.get(key), list):
            children += schema[key]
    return any(annotated(child) for child in children)


def universal_map(s):
    """Return (the map form, the path of its value schema, the dropped additionalProperties), or None.

    One pattern that matches every key leaves no key to additionalProperties, so the map takes the pattern value.
    With additionalProperties false the shape is a key-pattern map, which key_pattern_map gives.
    """
    if not plain_object(s) or len(s["patternProperties"]) != 1 or s.get("additionalProperties") is False:
        return None
    (key, value), = s["patternProperties"].items()
    if key not in UNIVERSAL:
        return None
    out = {k: v for k, v in s.items() if k not in ("patternProperties", "additionalProperties")}
    out["additionalProperties"] = value
    return out, "/patternProperties/" + token(key), s.get("additionalProperties")


def pattern_object(s):
    """Whether the schema becomes a struct of its named fields, its pattern maps and a fallback."""
    return pattern_shape(s) and key_pattern_map(s) is None and universal_map(s) is None


def covered(s):
    """Whether a pattern object has a pattern that takes every key, so that its fallback receives no key."""
    return pattern_object(s) and any(key in UNIVERSAL for key in s["patternProperties"])


def pattern_values(s):
    return [{} if v is True else v for v in s.get("patternProperties", {}).values()] if pattern_object(s) else []


def inferred_scalar(schema):
    if not isinstance(schema, dict) or schema.keys() & {
            "type", "$ref", "items", "properties", "propertyNames", "anyOf", "oneOf", "allOf"}:
        return schema
    values = schema.get("enum")
    if isinstance(values, list) and values and all(isinstance(v, str) for v in values):
        return {**schema, "type": "string"}
    if "enum" not in schema and "const" in schema:
        value = schema["const"]
        if isinstance(value, str):
            return {**schema, "type": "string"}
        if isinstance(value, bool):
            return {**schema, "type": "boolean"}
        if type(value) is int and -2**63 <= value < 2**63:
            return {**schema, "type": "integer"}
    return schema


def kinds_of(s):
    kinds = s.get("type")
    return set(kinds) if isinstance(kinds, list) else {kinds} - {None}


class UnionOverlap:
    """Decide from the source alone whether a read of a oneOf can find one match where the source finds two.

    That happens when one alternative reads an integer as std::int64_t and another one can hold the same integer
    in a yyjson::value. The root is the 2020-12 oracle of a case, so an OpenAPI 3.0 case gives its common model.
    Unions exist only in one document, so every schema here shares one resolution context.
    """

    def __init__(self, root, resources=None):
        self.root, self.resources = root, resources

    def schema(self, node):
        # A property keeps these annotations beside its $ref, and they change no value. The visit checks their site.
        if isinstance(node, dict) and "$ref" in node:
            node = {k: v for k, v in node.items() if k not in (*SITE, "deprecated")}
        node, _, annotations, _ = resolve(node, self.root, "", self.resources)
        merged = inferred_scalar({**node, **annotations})
        found = key_pattern_map(merged) or universal_map(merged)
        return node, found[0] if found else merged

    def reaches(self, node, test, seen):
        target, s = self.schema(node)
        if id(target) in seen:
            return False
        seen.add(id(target))
        children = [*s.get("properties", {}).values(), *pattern_values(s)]
        if s.get("type") not in ("object", "string"):
            children.extend([*s.get("oneOf", []), *s.get("anyOf", [])])
        # No key reaches the fallback of a covered pattern object.
        children += [s[key] for key in ("items", "additionalProperties") if (isinstance(s.get(key), dict)
                     or s.get(key) is True) and not (key == "additionalProperties" and covered(s))]
        if "array" in kinds_of(s) and "items" not in s:
            children.append(True)
        return test(s) or any(self.reaches(child, test, seen) for child in children)

    @staticmethod
    def unbounded(s):
        # A list of values keeps each integer inside std::int64_t.
        if "integer" not in kinds_of(s) or "enum" in s or "const" in s:
            return False
        return not (("minimum" in s or "exclusiveMinimum" in s) and ("maximum" in s or "exclusiveMaximum" in s))

    @staticmethod
    def open_object(s):
        return "object" in kinds_of(s) and any_value(s.get("additionalProperties", True)) and not covered(s)

    @staticmethod
    def wide_number(s):
        """Whether a double accepts an integer outside std::int64_t, below -2**63 or at 2**63 and above."""
        if "number" not in kinds_of(s):
            return False
        if "enum" in s or "const" in s:
            values = s["enum"] if "enum" in s else [s["const"]]
            admits = lambda v: (exact(s.get("minimum", v)) <= v <= exact(s.get("maximum", v)) and
                                exact(s.get("exclusiveMinimum", v - 1)) < v < exact(s.get("exclusiveMaximum", v + 1)))
            return any(type(v) in (int, float) and exact(v) == int(exact(v)) and
                       not -(2**63) <= exact(v) < 2**63 and admits(exact(v)) for v in values)
        low, high = -(2**63) - 1, 2**63
        lower = (("minimum" not in s or exact(s["minimum"]) <= low) and
                 exact(s.get("exclusiveMinimum", low - 1)) < low)
        upper = (("maximum" not in s or exact(s["maximum"]) >= high) and
                 exact(s.get("exclusiveMaximum", high + 1)) > high)
        return lower or upper

    def narrows(self, node):
        return self.reaches(node, self.unbounded, set())

    def wide(self, node):
        # A schema without a type and without alternatives is a yyjson::value.
        untyped = lambda s: "type" not in s and "oneOf" not in s and "anyOf" not in s
        return self.reaches(node, lambda s: self.open_object(s) or self.wide_number(s) or untyped(s), set())

    def extra_wide(self, s):
        """Whether a key that no property of s names can keep an integer outside std::int64_t."""
        if any(self.wide(v) for v in pattern_values(s)):
            return True
        extra = s.get("additionalProperties", True)
        return not covered(s) and (any_value(extra) or (isinstance(extra, dict) and self.wide(extra)))

    def holds(self, j, key):
        """Whether alternative j can keep an integer outside std::int64_t somewhere below the key."""
        properties = j.get("properties", {})
        return self.wide(properties[key]) if key in properties else self.extra_wide(j)

    def reach(self, i, j):
        mine, theirs = i.get("properties", {}), j.get("properties", {})
        if any(self.narrows(v) and self.holds(j, k) for k, v in mine.items()):
            return True
        extra = i.get("additionalProperties")
        by_extra = isinstance(extra, dict) and not covered(i) and self.narrows(extra)
        # A pattern can also check a named key of i, but additionalProperties cannot.
        by_pattern = any(self.narrows(v) for v in pattern_values(i))
        return (by_extra or by_pattern) and (
            self.extra_wide(j) or any(self.wide(v) for k, v in theirs.items() if by_pattern or k not in mine))

    def domain(self, node, seen=frozenset()):
        """Return the kinds other than string, the allowed strings, and the allowed numbers and booleans.

        None stands for any value, and None in place of the strings for any string. Each number or boolean is a pair of
        its kind and its value: boolean, integer for a whole number, or number.
        """
        target, s = self.schema(node)
        if shape := null_union(s):
            found = self.domain(s[shape[0]][shape[1]], seen)
            return found and (found[0] | {"null"}, found[1], found[2])
        kinds = kinds_of(s)
        if not kinds and ("oneOf" in s or "anyOf" in s):
            # A union accepts what one of its alternatives accepts.
            if id(target) in seen:
                return None
            found = (set(), set(), set())
            for alt in s.get("oneOf", s.get("anyOf")):
                each = self.domain(alt, seen | {id(target)})
                if each is None:
                    return None
                found = (found[0] | each[0], None if found[1] is None or each[1] is None else found[1] | each[1],
                         found[2] | each[2])
            return found
        if not kinds:
            return None
        if "number" in kinds:
            kinds = kinds | {"integer"}
        if "enum" in s or "const" in s:
            values = s["enum"] if "enum" in s else [s["const"]]
            scalar = lambda v: ("boolean", v) if isinstance(v, bool) else (
                "integer" if exact(v) == int(exact(v)) else "number", Decimal(exact(v)))
            return ({"null"} & kinds if None in values else set(),
                    {v for v in values if isinstance(v, str)} if "string" in kinds else set(),
                    {scalar(v) for v in values if not isinstance(v, str) and v is not None})
        return kinds - {"string"}, None if "string" in kinds else set(), set()

    @staticmethod
    def disjoint(x, y):
        if x is None or y is None or x[0] & y[0]:
            return False
        meets = lambda a, b: a[2] & b[2] or any(kind in b[0] for kind, _ in a[2])
        if meets(x, y) or meets(y, x):
            return False
        xs, ys = x[1], y[1]
        if xs is None or ys is None:
            return xs is not None and not xs or ys is not None and not ys
        return not xs & ys

    def separated(self, i, j):
        mine, theirs = i.get("properties", {}), j.get("properties", {})
        need_i, need_j = set(i.get("required", [])), set(j.get("required", []))
        # A pattern can take a key that the other alternative requires.
        closed = lambda s: s.get("additionalProperties") is False and "patternProperties" not in s
        if closed(j) and need_i - theirs.keys():
            return True
        if closed(i) and need_j - mine.keys():
            return True
        return any(self.disjoint(self.domain(mine[k]), self.domain(theirs[k]))
                   for k in (need_i | need_j) & mine.keys() & theirs.keys())

    def json_kinds(self, node, seen=frozenset()):
        """Return the JSON kinds of a schema, where integer counts as number, or None when they are unknown."""
        target, s = self.schema(node)
        if "type" in s:
            return {"number" if k == "integer" else k for k in (s["type"] if isinstance(s["type"], list)
                                                                  else [s["type"]])}
        alts = s.get("anyOf", s.get("oneOf"))
        if not alts or id(target) in seen:
            return None
        found = set()
        for alt in alts:
            each = self.json_kinds(alt, seen | {id(target)})
            if each is None:
                return None
            found |= each
        return found

    def distinct(self, alternatives):
        """Whether no two alternatives accept a value of the same JSON kind, so no value matches two."""
        found = []
        for alt in alternatives:
            each = self.json_kinds(alt)
            if each is None or any(each & other for other in found):
                return False
            found.append(each)
        return True

    def __call__(self, alternatives):
        if self.distinct(alternatives):
            return False
        alts = [self.schema(alt)[1] for alt in alternatives]
        return any(self.reach(i, j) and not self.separated(i, j)
                   for x, i in enumerate(alts) for y, j in enumerate(alts) if x != y)


def written_read(written, read):
    """Whether two branches differ only in references, the first to the -Output names and the second to -Input."""
    x, y = dump(written), dump(read)
    return (x != y and '-Input"' not in x and '-Output"' not in y and '-Output"' in x
            and x.replace('-Output"', '-Input"') == y)


def without_patterns(schema):
    """Remove the pattern of each subschema. A property named "pattern" stays."""
    if not isinstance(schema, dict):
        return schema
    if found := key_pattern_map(schema):
        schema = {key: value for key, value in found[0].items() if key != "propertyNames"}
    elif found := universal_map(schema):
        schema = found[0]
    elif pattern_object(schema):
        # The relaxed map takes any value for any key.
        schema = {key: value for key, value in schema.items()
                  if key not in ("patternProperties", "additionalProperties")}
    out = {key: value for key, value in schema.items() if key != "pattern" or not isinstance(value, str)}
    for key in ("items", "additionalProperties"):
        if key in out:
            out[key] = without_patterns(out[key])
    for key in ("properties", "$defs", "definitions"):
        if isinstance(out.get(key), dict):
            out[key] = {name: without_patterns(value) for name, value in out[key].items()}
    for key in ("oneOf", "anyOf", "allOf"):
        if isinstance(out.get(key), list):
            out[key] = [without_patterns(value) for value in out[key]]
    return out


def compare_schema(case, generated, model, operation, validator):
    source, generated = json_numbers(case.oracle), json_numbers(generated)
    resources = {uri: (base, json_numbers(schema)) for uri, (base, schema) in case.resources.items()}
    root_path = "/components/schemas/Root" if "openapi" in case.document else ""
    visited = {}  # Keeps the schemas of each pair alive, so that no later schema reuses their id.
    warnings = set()
    errors = []
    # The generated schemas omit a 2020-12 root $id, also beside a root $ref. The validator keeps case.oracle.
    if not root_path and source.get("$schema", DIALECT) == DIALECT and "$id" in source:
        source = {key: value for key, value in source.items() if key != "$id"}
        warnings.add(("/$id", "metadata-loss", operation))
    overlap = UnionOverlap(source, resources)

    def union_kinds(node, context):
        """The JSON kinds that a schema of known kinds accepts, where integer counts as number."""
        node, _, _, context = resolve(node, source, "", resources, context)
        node = inferred_scalar(node)
        if "type" in node or not ("anyOf" in node or "oneOf" in node):
            kinds = node.get("type") if isinstance(node.get("type"), list) else [node.get("type")]
            return {"number" if kind == "integer" else kind for kind in kinds}
        return set().union(*(union_kinds(alt, context) for alt in node.get("anyOf", node.get("oneOf"))))

    def union_leaf(node, value, context):
        """The alternative of the JSON kind of a default in a union of distinct kinds, down to one that is no union."""
        node, _, _, context = resolve(node, source, "", resources, context)
        node = inferred_scalar(node)
        if "type" in node or not ("anyOf" in node or "oneOf" in node):
            return node
        kind = ("null" if value is None else "boolean" if isinstance(value, bool) else "string" if isinstance(value, str)
                else "array" if isinstance(value, list) else "object" if isinstance(value, dict) else "number")
        return next(union_leaf(alt, value, context) for alt in node.get("anyOf", node.get("oneOf"))
                    if kind in union_kinds(alt, context))

    def default_quality(left, a, context):
        """Whether the source and the model accept the default, and whether a field can hold it as the source gives it."""
        # The alternative of the kind of the default decides it alone, because the kinds of the alternatives differ.
        if "type" not in a and ("anyOf" in a or "oneOf" in a) and not null_union(a):
            left = a = {**union_leaf({k: v for k, v in a.items() if k != "default"}, a["default"], context),
                        "default": a["default"]}
        # The source decides the quality of a default. The model checks it without a pattern that it drops.
        source_valid = validator(left, case.assert_formats).is_valid(a["default"])
        kept = without_patterns(left) if case.no_pattern else left
        valid = validator(kept, case.assert_formats).is_valid(a["default"])
        def fits(schema, value):
            schema = inferred_scalar(schema)
            if "type" not in schema:
                return any_fits(value)
            kinds = kinds_of(schema)
            if not validator({"type": list(kinds)}).is_valid(value):
                return False
            if value is not None and "integer" in kinds:
                return -(2**63) <= value < 2**63
            if value is not None and "number" in kinds:
                double = float(value) if abs(value) <= sys.float_info.max else None
                return (double is not None and exact(double) == exact(value) and
                        validator(read_bounds(schema), case.assert_formats).is_valid(binary(double)) ==
                        validator(schema, case.assert_formats).is_valid(value))
            if isinstance(value, list) and value and "array" in kinds:
                return all(fits(schema["items"], item) for item in value)
            return True

        return source_valid, valid, fits(a, a["default"])

    def compare_default(a, b, default_path, quality, field, required, site_presence=frozenset()):
        source_valid, valid, fits = quality
        if not source_valid:
            warnings.add((default_path, "schema-quality", "schema"))
        presence = default_path in case.presence_defaults or default_path in site_presence
        # Only an optional field of the read model holds a default. The root and an alternative are no field.
        member = field and not required and model != "write"
        if (presence or not fits) and member:
            warnings.add((default_path, "metadata-loss", "read"))
        if "default" not in b:
            if member and valid and fits and not presence:
                errors.append(default_path + ": missing representable default")
            warnings.add((default_path, "metadata-loss", operation))
            a.pop("default")
        elif not member or presence or not fits:
            errors.append(default_path + ": regenerated a default that no field holds")
        elif not valid:
            errors.append(default_path + ": regenerated an invalid sentinel")

    def visit_nullable_variant(outer, target, right, path, target_path, required, context, element, field,
                               site_presence):
        """Compare the annotations and alternatives of a nullable variant without a named wrapper."""
        b = dict(right)
        alts = b.pop("anyOf", [])
        if len(alts) != 2 or {"type": "null"} not in alts:
            errors.append(path + ": expected anyOf of a union and null")
            return
        notes = ("title", "description", "examples", "$comment")
        inner = {key: value for key, value in target.items() if key not in notes}
        visit(inner, alts[1 - alts.index({"type": "null"})], target_path, True, context, element)
        expected = {key: target[key] for key in notes if key in target}
        origins = dict.fromkeys(expected, target_path)
        # The field keeps only the comment of the outer schema.
        if "$comment" in expected:
            warnings.add((target_path + "/$comment", "metadata-loss", operation))
            del expected["$comment"]
        for key, value in outer.items():
            if key in expected:
                warnings.add((target_path + "/" + key, "metadata-loss", operation))
            expected[key], origins[key] = value, path
        if "default" in expected:
            if expected["default"] is not None:
                raise ValueError(path + "/default: expected a null default")
            compare_default(expected, b, path + "/default", (True, True, True), field, required, site_presence)
        if element:
            for key in notes:
                if key in expected:
                    warnings.add((origins[key] + "/" + key, "metadata-loss", operation))
                    del expected[key]
            if "$comment" in b:
                errors.append(path + ": an element holds a comment")
                b.pop("$comment")
        else:
            kept_examples(expected, origins.get("examples", path) + "/examples", warnings, operation)
            if "examples" in b:
                b["examples"] = json_numbers(b["examples"])
        if dump(expected) != dump(b):
            errors.append(f"{path}: expected keywords {expected}, got {b}")

    def visit_null_union(left, right, path, shape, required, context, element, field, site_presence=frozenset()):
        """Compare anyOf or oneOf [X, {"type": "null"}] with the schema of nullable<T>, where X gives T."""
        keyword, index = shape
        x_path, null_path = f"{path}/{keyword}/{index}", f"{path}/{keyword}/{1 - index}"
        if "$comment" in left[keyword][1 - index]:
            warnings.add((null_path + "/$comment", "metadata-loss", operation))
        outer = {key: value for key, value in left.items() if key != keyword}
        x = left[keyword][index]
        target, target_path, _, target_context = resolve(x, source, x_path, resources, context)
        target = inferred_scalar(target)
        kinds = target.get("type") if isinstance(target.get("type"), list) else [target.get("type")]
        dictionary = ("object" in kinds
                      and not any(target.get(key) for key in ("properties", "required", "dependentRequired"))
                      and (case.no_pattern if pattern_object(target) else
                           target.get("additionalProperties") is not False or key_pattern_map(target) is not None))
        draft7 = source.get("$schema") in (DRAFT7, DRAFT7 + "#")
        # The oracle of an OpenAPI case holds a component inline, and the document gives its $ref.
        component = bool(root_path) and resolve_openapi_path(case.document, x_path) != x_path
        alts = target.get("anyOf", target.get("oneOf"))
        if ((draft7 or ("$ref" not in x and not component)) and "type" not in target and alts
                and len(alts) > 1 and not null_union(target)
                and not all(isinstance(alt.get("const"), str) and alt.get("type", "string") == "string"
                            for alt in alts)):
            visit_nullable_variant(outer, target, right, path, target_path, required, target_context, element, field,
                                   site_presence)
            return
        if ("$ref" in x and not draft7) or component or ("object" in kinds and not dictionary):
            # T names X, so the outer schema carries only the annotations of the field.
            b = dict(right)
            alts = b.pop("anyOf", [])
            if len(alts) != 2 or {"type": "null"} not in alts:
                errors.append(path + ": expected anyOf of a named type and null")
                return
            visit(x, alts[1 - alts.index({"type": "null"})], x_path, True, context, element)
            if "default" in outer:
                if outer["default"] is not None:
                    raise ValueError(path + "/default: expected a null default")
                compare_default(outer, b, path + "/default", (True, True, True), field, required, site_presence)
            if not element:
                kept_examples(outer, path + "/examples", warnings, operation)
                if "examples" in b:
                    b["examples"] = json_numbers(b["examples"])
            if element:
                for key in ("title", "description", "examples"):
                    if key in outer and key not in b:
                        warnings.add((path + "/" + key, "metadata-loss", operation))
                        outer.pop(key)
                if "$comment" in outer:
                    warnings.add((path + "/$comment", "metadata-loss", operation))
                    outer.pop("$comment")
                if "$comment" in b:
                    errors.append(path + ": an element holds a comment")
                    b.pop("$comment")
            if dump(outer) != dump(b):
                errors.append(f"{path}: expected keywords {outer}, got {b}")
            return
        # T is the type of X, so X takes the outer annotations and null. The constant of X admits null as well.
        copy = dict(target)
        if "const" in copy:
            copy["enum"] = [copy.pop("const")]
        origins = {}
        if "default" in copy:
            if "array" in kinds and isinstance(copy["default"], list) and copy["default"]:
                if not default_quality(copy, copy, target_context)[0]:
                    warnings.add((target_path + "/default", "schema-quality", "schema"))
            warnings.add((target_path + "/default", "metadata-loss", operation))
            del copy["default"]
        for key, value in outer.items():
            if key in copy:
                warnings.add((target_path + "/" + key, "metadata-loss", operation))
            copy[key], origins[key] = value, path
        if not isinstance(copy.get("type"), str):
            raise ValueError(x_path + ": expected one type beside null")
        copy["type"] = [copy["type"], "null"]
        if "enum" in copy:
            copy["enum"] = [*copy["enum"], None]
        visit(copy, right, target_path, required, target_context, element, field, origins, site_presence)

    def field_deprecated(left, right, at):
        """Take deprecated from a property schema, the one site that keeps it. Draft-07 ignores it beside a $ref."""
        left, right = (dict(s) if isinstance(s, dict) else s for s in (left, right))
        ignored = not isinstance(left, dict) or ("$ref" in left and source.get("$schema") in (DRAFT7, DRAFT7 + "#"))
        given = None if ignored else left.pop("deprecated", None)
        kept = right.pop("deprecated", None) if isinstance(right, dict) else None
        if given is False:
            warnings.add((at + "/deprecated", "metadata-loss", operation))
        if kept is not (expected := True if given else None):
            errors.append(f"{at}/deprecated: expected {expected}, got {kept}")
        return left, right

    def visit(left, right, path, required=False, context=None, element=False, field=False, origins=None,
              presence=frozenset()):
        origin = lambda key: (origins or {}).get(key, path) + "/" + key
        # A pair (use path, default path) keeps the presence at one use of a shared definition.
        site_presence = presence | frozenset(entry[1] for entry in case.presence_defaults
                                             if isinstance(entry, tuple) and entry[0] == path)
        referenced = isinstance(left, dict) and "$ref" in left
        comments, right_comments = [], []
        left, path, left_annotations, context = resolve(left, source, path, resources, context, comments)
        property_path = path
        if root_path:
            comments = []
            path = resolve_openapi_path(case.document, path, comments)
            referenced |= path != property_path
        inline = not (isinstance(right, dict) and "$ref" in right)
        right, _, right_annotations, _ = resolve(right, generated, "", comments=right_comments)
        union = isinstance(left, dict) and ("anyOf" in left or "oneOf" in left)
        # The annotations beside the first $ref are the site. The generator keeps them only on a field.
        site = next(((at, notes) for at, notes, first in comments if first), None)
        for at, notes, first in comments:
            if not first:
                if set(notes) - {"$comment"}:
                    raise ValueError(at + ": unsupported annotation beside an alias reference")
                warnings.add((at + "/$comment", "metadata-loss", operation))
        if any(not first for _, _, first in right_comments):
            errors.append(path + ": a regenerated alias holds a comment")
        # An inline union has no target of its own, so its outer annotations are the site. A union with null that
        # no $ref names compares its outer annotations in visit_null_union. A draft-07 union keeps those of its
        # definition, because draft-07 ignores the annotations beside a $ref.
        draft7 = source.get("$schema") in (DRAFT7, DRAFT7 + "#")
        if inline and union and isinstance(right, dict) and ((referenced and not draft7) or not null_union(left)):
            right = dict(right)
            keys = SITE if referenced and not draft7 else ("$comment",)
            right_site = {key: right.pop(key) for key in keys if key in right}
        else:
            right_site = next((notes for _, notes, first in right_comments if first), {})
        if field:
            expected = dict(site[1]) if site else {}
            if site:
                kept_examples(expected, site[0] + "/examples", warnings, operation)
            if "examples" in right_site:
                right_site["examples"] = json_numbers(right_site["examples"])
            if dump(expected) != dump(right_site):
                errors.append(f"{path}: expected the reference annotations {expected}, got {right_site}")
        else:
            if site and set(site[1]) - {"$comment"}:
                raise ValueError(site[0] + ": unsupported annotation beside a reference that is not a field")
            if site:
                warnings.add((site[0] + "/$comment", "metadata-loss", operation))
            if right_site:
                errors.append(f"{path}: a comment beside a reference that is not a field")
        if shape := null_union(left):
            if any(not first for *_, first in comments + right_comments) or left_annotations or right_annotations:
                raise ValueError(path + ": unsupported reference beside a union with null")
            visit_null_union(left, right, path, shape, required, context, element, field, site_presence)
            return
        pair = (id(left), context[1], context[2], id(right), required, element, field, json.dumps(left_annotations),
                json.dumps(right_annotations), site_presence)
        if pair in visited:
            return
        visited[pair] = (left, right)
        if not isinstance(left, dict) or not isinstance(right, dict):
            raise ValueError(f"{path}: expected a schema object")
        a = inferred_scalar({**left, **left_annotations})
        b = {**right, **right_annotations}
        value_path = path + "/additionalProperties"
        patterns = None
        if found := key_pattern_map(a):
            a, value_path, key_path = found[0], path + found[1], path + found[2]
            if case.no_pattern:
                warnings.update({(key_path, "accepts-invalid", "read"), (key_path, "output-unchecked", "write")})
                a.pop("propertyNames")
        elif found := universal_map(a):
            a, value_path = found[0], path + found[1]
            if annotated(found[2]):
                warnings.add((path + "/additionalProperties", "metadata-loss", operation))
        elif pattern_object(a) and case.no_pattern:
            # The relaxed map takes any value for any key.
            extra = a.get("additionalProperties", True)
            dropped = [path + "/patternProperties/" + token(key) for key in a["patternProperties"]]
            if extra is False or (isinstance(extra, dict) and set(extra) - {"$comment"}):
                dropped.append(path + "/additionalProperties")
            warnings.update(w for at in dropped for w in ((at, "accepts-invalid", "read"), (at, "output-unchecked", "write")))
            a = {key: value for key, value in a.items() if key not in ("patternProperties", "additionalProperties")}
        elif pattern_object(a):
            if "anyOf" in b and isinstance(a.get("type"), list) and "null" in a["type"]:
                b = nullable_form(b, generated, path)
            keyless = plain_object(a)
            patterns, b = a.pop("patternProperties"), dict(b)
            regenerated = b.pop("patternProperties", None)
            extra = a.get("additionalProperties", True)
            fallback = b.get("additionalProperties", None)
            if keyless and b.get("properties") != {}:
                errors.append(path + ": expected the properties {} of a pattern object")
            if (fallback is None or (any_value(extra) and fallback != {}) or (extra is False) != (fallback is False)
                    or (isinstance(extra, dict) and not isinstance(fallback, dict))):
                errors.append(f"{path}: expected the fallback of {extra}, got {fallback}")
            if not isinstance(regenerated, dict) or list(regenerated) != list(patterns):
                errors.append(f"{path}/patternProperties: expected the patterns {list(patterns)} in this order")
                patterns = {}
            for key, value in patterns.items():
                at, value = path + "/patternProperties/" + token(key), {} if value is True else value
                if (operation, at) not in case.pattern_wrappers:
                    visit(value, regenerated[key], at, True, context, True)
                    continue
                # The write schema takes the written form and the read form of a later pattern of another type.
                wrapper = regenerated[key]
                branches = wrapper.get("anyOf", []) if isinstance(wrapper, dict) and list(wrapper) == ["anyOf"] else []
                if len(branches) != 2 or not written_read(*branches):
                    errors.append(f"{at}: expected anyOf of the written form and the read form, got {wrapper}")
                    continue
                for branch in branches:
                    visit(value, branch, at, True, context, True)
        if "anyOf" in a and "type" not in a and "anyOf" not in b and isinstance(b.get("type"), list):
            b = split_types(b, path)
        if union and "$comment" in a:
            warnings.add((path + "/$comment", "metadata-loss", operation))
            a.pop("$comment")
        if "anyOf" in b and "anyOf" not in a and isinstance(a.get("type"), list) and "null" in a["type"]:
            b = nullable_form(b, generated, path)
        if path == "" and a.get("$schema") in (DRAFT7, DRAFT7 + "#"):
            a.pop("definitions", None)
        if path == "" and a.get("$schema") in (DRAFT7, DRAFT7 + "#") and "$id" in a:
            warnings.add(("/$id", "metadata-loss", operation))
            del a["$id"]
        # A map of yyjson::value has the value schema {}, so it keeps no annotation of the source value schema.
        extra = a.get("additionalProperties")
        if isinstance(extra, dict) and extra and b.get("additionalProperties", True) in ({}, True):
            visit(extra, {}, value_path, True, context, True)
            a.pop("additionalProperties")
            b.pop("additionalProperties", None)
        stated = ["additionalProperties" in node for node in (a, b)]
        for node in (a, b):
            node.pop("$defs", None)
            node.pop("$schema", None)
            for key in ("type", "required"):
                if isinstance(node.get(key), list):
                    node[key] = sorted(node[key])
            if node.get("required") == []:
                del node["required"]
            if node.get("additionalProperties", True) in ({}, True):
                node.pop("additionalProperties", None)
            if node.get("dependentRequired") == {}:
                del node["dependentRequired"]
            if node.get("uniqueItems") is False:
                del node["uniqueItems"]
            if "dependentRequired" in node:
                node["dependentRequired"] = {k: sorted(v) for k, v in node["dependentRequired"].items()}

        # A double field has the bounds of a double, which the source can leave out.
        if "number" in kinds_of(a):
            for k, limit in (("minimum", -sys.float_info.max), ("maximum", sys.float_info.max)):
                if k not in a and b.get(k) == int(exact(limit)):
                    b.pop(k)

        if a.get("type") == "integer" or (isinstance(a.get("type"), list) and "integer" in a["type"]):
            for k, limit in (("minimum", -(2**63)), ("maximum", 2**63 - 1)):
                if k not in a and b.get(k) == limit:
                    b.pop(k)
                    exclusive = "exclusiveMinimum" if k == "minimum" else "exclusiveMaximum"
                    if exclusive not in a and "enum" not in a and "const" not in a:
                        warnings.add((path + "/type", "rejects-valid", "read"))

        if case.no_pattern and isinstance(a.get("pattern"), str):
            warnings.update({(path + "/pattern", "accepts-invalid", "read"),
                             (path + "/pattern", "output-unchecked", "write")})
            a.pop("pattern")
        if "default" in a:
            quality = default_quality(left, a, context)
            compare_default(a, b, origin("default"), quality, field, required, site_presence)

        # An inline element that is not a struct, or one behind a draft-07 reference, has no member for its annotations.
        kinds = a.get("type") if isinstance(a.get("type"), list) else [a.get("type")]
        dictionary = ("object" in kinds and not any(a.get(key) for key in ("properties", "required", "dependentRequired"))
                      and a.get("additionalProperties") is not False and patterns is None)
        loses = element and ("object" not in kinds or dictionary) and (not referenced or draft7)
        if not loses:
            kept_examples(a, origin("examples"), warnings, operation)
            if "examples" in b:
                b["examples"] = json_numbers(b["examples"])
        if loses:
            for key in ("title", "description", "examples"):
                if key in a and key not in b:
                    warnings.add((origin(key), "metadata-loss", operation))
                    a.pop(key)
            if "$comment" in a:
                warnings.add((origin("$comment"), "metadata-loss", operation))
                a.pop("$comment")
            if "$comment" in b:
                errors.append(path + ": an element holds a comment")
                b.pop("$comment")
        for key in ("readOnly", "writeOnly"):
            if key in a and key not in b:
                location = property_path if root_path and key in pointed(case.document, property_path) else path
                warnings.add((location + "/" + key, "metadata-loss", operation))
                a.pop(key)
        props, actual = a.pop("properties", {}), b.pop("properties", {})
        if props.keys() != actual.keys():
            errors.append(path + "/properties: different keys")
        for key in sorted(props.keys() & actual.keys()):
            at = path + "/properties/" + token(key)
            visit(*field_deprecated(props[key], actual[key], at), at, key in a.get("required", []), context,
                  field=True)
        if ("array" in kinds_of(a) and "items" not in a and "items" in b
                and not case.document.get("openapi", "").startswith("3.0.")):
            other = b.pop("items")
            if other is not True and other != {}:
                errors.append(path + "/items: expected an unconstrained element")
        elif "items" in a or "items" in b:
            items, other = ({} if s is True else s for s in (a.pop("items", None), b.pop("items", None)))
            if not isinstance(items, dict) or not isinstance(other, dict):
                errors.append(path + "/items: expected an item schema on both sides")
            else:
                visit(items, other, path + "/items", True, context, True)
        if isinstance(a.get("additionalProperties"), dict) or isinstance(b.get("additionalProperties"), dict):
            # The loop above drops a stated true or {} value schema, which accepts what {} accepts.
            values, other = ({} if s is True or (s is None and known) else s for s, known in
                             zip((a.pop("additionalProperties", None), b.pop("additionalProperties", None)), stated))
            if not isinstance(values, dict) or not isinstance(other, dict):
                errors.append(path + "/additionalProperties: expected a value schema on both sides")
            else:
                visit(values, other, value_path, True, context, True)
        for keyword in ("anyOf", "oneOf"):
            if keyword not in a and keyword not in b:
                continue
            alts, others = a.pop(keyword, []), b.pop(keyword, [])
            if a.get("type") == b.get("type") == "string":
                def predicate(branch):
                    if branch.get("type") == "string":
                        return {k: v for k, v in branch.items() if k != "type"}
                    return branch
                if list(map(predicate, alts)) != list(map(predicate, others)):
                    errors.append(path + "/" + keyword + ": different string predicates")
                continue
            if keyword == "oneOf" and len(alts) > 1 and overlap(alts):
                warnings.update({(path + "/oneOf", "accepts-invalid", "read"),
                                 (path + "/oneOf", "output-unchecked", "write")})
            if len(alts) != len(others):
                errors.append(path + "/" + keyword + ": different alternatives")
            for i, (alt, other) in enumerate(zip(alts, others)):
                visit(alt, other, f"{path}/{keyword}/{i}", context=context)
        if json.dumps(a, sort_keys=True) != json.dumps(b, sort_keys=True):
            errors.append(f"{path}: expected keywords {a}, got {b}")

    visit(source, generated, root_path)
    return warnings, errors


def resolve_openapi_path(document, path, comments=None):
    """Follow the $ref chain of an OpenAPI schema. The 3.1 annotations beside a $ref go into comments, as in resolve."""
    seen = set()
    while True:
        schema = pointed(document, path)
        if not isinstance(schema, dict) or "$ref" not in schema:
            return path
        if comments is not None and (notes := site_notes(schema)) and document["openapi"].startswith("3.1."):
            comments.append((path, notes, not seen))
        ref = schema["$ref"]
        if not ref.startswith("#/") or ref in seen:
            raise ValueError(f"{path}: unsupported or cyclic reference {ref}")
        seen.add(ref)
        path = ref[1:]
