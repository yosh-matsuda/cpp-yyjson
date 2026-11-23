import hashlib
import json

from cases import Case, REJECT


def pinned(path, digest):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"{path}: does not match the pinned SchemaStore revision")
    return data


def store_cases(root):
    schemas = root / "src/schemas/json"
    erc = pinned(schemas / "ethereum-erc721.json", "22b62e0ca20952d7b54d7ff2d59672d24d6f641908a268a5b72bf6b0b4208b7e")
    example = pinned(root / "src/test/ethereum-erc721/ethereum-erc721.json",
                     "841b019ca190eceb2536932ae5052b5425af58b04f81aa2adf620d1dbe57b665")
    schema = json.loads(erc)
    yield Case("ethereum-erc721", schema, schema,
               [({}, True), (json.loads(example), True), ({"name": None}, False), ({"name": 12}, False),
                ({"extra": 1}, True)], probe="ERC721", preserve=True, source_bytes=erc,
               writes=[("", {}), ("name", {"name": "asset"}), ("extra", {"extra": 1}), ("collision", REJECT)])
    api = pinned(schemas / "partial-fastapi.json", "6d4cd6eba604582362aa05a711c64252627f99bbe3c8749ba1295629e7ab92e6")
    schema = json.loads(api)
    yield Case("partial-fastapi", schema, schema,
               [({}, True), ({"entrypoint": "main:app"}, True), ({"entrypoint": "backend.main:app"}, True),
                ({"entrypoint": None}, False), ({"entrypoint": 12}, False), ({"extra": 1}, False)],
               writes=[("", {}), ("main:app", {"entrypoint": "main:app"})],
               probe="ENTRYPOINT", preserve=True, source_bytes=api)
    particle = pinned(schemas / "minecraft-particle.json",
                      "a2dc06448161a7e0464cea8af8bc47e24087edd5f1c5ae344af9a7e3ad36df1e")
    example = pinned(root / "src/test/minecraft-particle/default.json",
                     "7df65db8330efe4e4106f98f01269a81d5e264a2fc020f49d2e9ad502e1c3c89")
    schema = json.loads(particle)
    yield Case("minecraft-particle", schema, schema,
               [({}, False), (json.loads(example), True), ({"textures": []}, True),
                ({"textures": ["oak"], "extra": 1}, True), ({"textures": None}, False),
                ({"textures": "oak"}, False), ({"textures": ["oak", 1]}, False), ({"textures": [None]}, False)],
               writes=[("", {"textures": []}), ("one", {"textures": ["oak"]})],
               probe="TEXTURES", preserve=True, source_bytes=particle)
    vsls = pinned(schemas / "vsls.json", "c4f4701d3648f6a09ba58ca3c6bcfc66a1677991fa5a4d6e57e7c24983058763")
    schema = json.loads(vsls)
    yield Case("vsls", schema, schema,
               [({}, True), ({"excludeFiles": []}, True), ({"hideFiles": ["*.key"]}, True),
                ({"excludeFiles": None}, False), ({"hideFiles": [None]}, False), ({"gitignore": "bogus"}, False)],
               writes=[("", {}), ("empty", {"excludeFiles": []}), ("hide", {"gitignore": "hide"})],
               probe="GLOBS", preserve=True, source_bytes=vsls)
    yield from object_store_cases(root, schemas)


def object_store_cases(root, schemas):
    def example(name, digest):
        return json.loads(pinned(root / "src/test" / name, digest))

    trim = pinned(schemas / "minecraft-trim-pattern.json",
                  "ee1e0dc998e71c495f0035daec5428a195347ed14f520ae4a06f99f2c3080886")
    sample = example("minecraft-trim-pattern/default.json",
                     "86268f9323800c48b26513d04b660fbcedc03f277aaff42a5b51a4d9f323af10")
    described = lambda description: {**sample, "description": description}
    yield Case("minecraft-trim-pattern", json.loads(trim), json.loads(trim),
               [(sample, True), ({}, False), (described(None), False), (described("x"), False),
                (described({}), False), (described({"translate": "a", "color": 1}), False),
                (described({"translate": "a", "with": [1, {"k": None}]}), True), ({**sample, "extra": {}}, True)],
               writes=[("", {"asset_id": "", "description": {"translate": ""}, "template_item": ""}),
                       ("color", {"asset_id": "", "description": {"translate": "", "color": "red"},
                                  "template_item": ""})],
               probe="TRIM", preserve=True, source_bytes=trim)

    solution = pinned(schemas / "solution-filter.json",
                      "b27eccdfb2192f0cf1dcbdc5a72f4b6b31c90a187f2b41a0c9d28c0fec7aea1c")
    sample = example("solution-filter/test1.json", "2502dd108309a8248d7c27d33c62b50c0525b1f2e7f24686a738153178f0ec99")
    yield Case("solution-filter", json.loads(solution), json.loads(solution),
               [(sample, True), ({}, True), ({"solution": None}, False), ({"solution": {}}, True),
                ({"solution": {"projects": [1]}}, False), ({"solution": {"path": 1}}, False),
                ({"solution": {"x": [1]}}, True), ({"solution": []}, False)],
               writes=[("", {}), ("empty", {"solution": {}}), ("projects", {"solution": {"projects": ["a"]}})],
               probe="SOLUTION", preserve=True, source_bytes=solution)

    tsd = pinned(schemas / "tsd.json", "d661ba41c8ff3d2049e3afb9c1b5cd3dd83a1af9e5a3682164915412fe12018d")
    sample = example("tsd/example.json", "9c9cc435b5d80137e3a3231e2c491b5905ef3ed02782c95da0e3a8551be26955")
    minimal = {"path": "p", "ref": "r", "repo": "o", "version": "v"}
    defaults = {"path": "typings", "ref": "master", "repo": "borisyankov/DefinitelyTyped", "version": "v4"}
    yield Case("tsd", json.loads(tsd), json.loads(tsd),
               [(sample, True), ({}, False), (minimal, True), ({**minimal, "installed": None}, False),
                ({**minimal, "installed": []}, False), ({**minimal, "installed": {}}, True),
                ({**minimal, "installed": {"a": {"b": [1]}}, "other": 1}, True)],
               writes=[("", defaults), ("empty", {**defaults, "installed": {}}),
                       ("installed", {**defaults, "installed": {"node/node.d.ts": {"commit": "x"}}})],
               fields=[(sample, sample["installed"]), (minimal, None)],
               probe="TSD", source_bytes=tsd)

    typewiz = pinned(schemas / "typewiz.json", "04586001bf4bfad8f17762a9d1f6160999a8127ff23b3ab96101c211cbcfa5c9")
    yield Case("typewiz", json.loads(typewiz), json.loads(typewiz),
               [({}, True), ({"x": 1}, False), ({"common": None}, False), ({"common": {"x": 1}}, True),
                ({"common": {"rootDir": "src"}}, True), ({"instrument": {"instrumentImplicitThis": True}}, True),
                ({"instrument": {"instrumentImplicitThis": 1}}, False), ({"applyTypes": {"prefix": 2}}, False)],
               writes=[("", {}), ("common", {"common": {}}),
                       ("instrument", {"instrument": {"instrumentImplicitThis": False}})],
               fields=[({}, [False, False]), ({"instrument": {}}, [True, False]),
                       ({"instrument": {"instrumentImplicitThis": True}}, [True, True])],
               probe="TYPEWIZ", source_bytes=typewiz)

    coffeelint = pinned(schemas / "coffeelint.json", "8b108eebe15049c2104791e1b9947d3ad51ac52095dbd51c6bf359d40245581a")
    schema = json.loads(coffeelint)
    if any(p.get("$ref") != "#/definitions/base" for p in schema["properties"].values()):
        raise ValueError("coffeelint: expected each property to refer to #/definitions/base")
    samples = [example("coffeelint/coffeelint-test.json",
                       "c370e126026118b126ef79df6bcf2aaad8c30e3d877fa3a2d6f509e5dfc4895f"), example("coffeelint/issue-4523.json",
                       "b65eb4c09dc9cf57c674400614f378e3b6928d40fd9ed25d55257a15f8c8954e")]
    yield Case("coffeelint", schema, schema,
               [*((s, True) for s in samples), ({}, True), ({"no_tabs": None}, False),
                ({"no_tabs": {"level": "bad"}}, False), ({"no_tabs": {"level": "warn", "x": [1]}}, True),
                ({"no_tabs": "warn"}, False), ({"unknown": 1}, True)],
               writes=[("", {}), ("level", {"no_tabs": {"level": "warn"}}), ("bad", REJECT)],
               probe="COFFEELINT", preserve=True, source_bytes=coffeelint)
