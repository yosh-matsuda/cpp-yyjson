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
