import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent


def command(*args, expected=0, cwd=None):
    p = subprocess.run(args, cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
    if (expected is None and p.returncode <= 0) or (expected is not None and p.returncode != expected):
        raise RuntimeError(f"{args}: expected exit {expected}, got {p.returncode}\n{p.stdout}")
    return p.stdout


def write(path, value):
    path.write_text(json.dumps(value), encoding="utf-8")


def snapshot(path):
    return path.read_bytes(), path.stat().st_mtime_ns


def exercise(work, prefix, generator, visibility=None):
    src = work / "consumer source"
    shutil.copytree(HERE / "app", src / "app")
    shutil.copyfile(HERE / "CMakeLists.txt", src / "CMakeLists.txt")
    root = src / "app/model.json"
    shared = src / "shared"
    shared.mkdir()
    mid, leaf = shared / "mid.json", shared / "leaf input.json"
    item = {"type": "object", "required": ["n"], "properties": {"n": {"type": "integer", "minimum": 1}}}
    write(leaf, {"$defs": {"Item": item, "Unused": False}})
    write(mid, {"$ref": "leaf%20input.json#/$defs/Item"})
    schema = {"type": "object", "properties": {"item": {"$ref": "../shared/mid.json"}}, "required": ["item"]}
    write(root, schema)
    build = work / "consumer build"
    cli = prefix / "bin" / ("cpp-yyjson-codegen.exe" if os.name == "nt" else "cpp-yyjson-codegen")
    header = build / "app/generated headers/model.hpp"
    depfile = header.with_suffix(".hpp.d")
    exe = build / "run" / ("consumer.exe" if os.name == "nt" else "consumer")

    def configure(options):
        command("cmake", "-S", src, "-B", build, "-G", generator, "-DCMAKE_BUILD_TYPE=Debug",
                f"-DPACKAGE_PREFIX={prefix}", f"-DSCHEMA={root}", f"-DGENERATION_OPTIONS={options}",
                f"-DVISIBILITY={visibility or ''}")

    def compile(expected=0):
        return command("cmake", "--build", build, "--config", "Debug", expected=expected)

    def direct(options=(), expected=0):
        return command(cli, root, "--namespace", "fixture", "--model=write", *options,
                       "-o", work / "direct.hpp", expected=expected)

    def parity(output, options=(), expected=0):
        diagnostic = direct(options, expected)
        assert diagnostic.strip(), "fixture must produce a diagnostic"
        actual = [line for line in output.splitlines() if ": warning [" in line or ": error [" in line
                  or line.startswith("cpp-yyjson-codegen:")]
        assert actual == diagnostic.splitlines(), (actual, diagnostic)
        if not expected:
            assert header.read_bytes() == (work / "direct.hpp").read_bytes()

    configure("INPUT;json-schema;ROOT_NAME;Root")
    if visibility:
        if generator == "Ninja" and os.name == "posix":
            command("cmake", "--build", build, "--target", "app/CMakeFiles/consumer.dir/main.cpp.o")
        compile()
        assert json.loads(command(exe, '{"item":{"n":1}}')) == {"item": {"n": 1}}
        return
    built = compile()
    parity(built, ("--input=json-schema", "--root-name", "Root"))
    assert f"{leaf}#/$defs/Item/properties/n/type: warning [rejects-valid] [read]" in built, built
    assert json.loads(command(exe, '{"item":{"n":1}}')) == {"item": {"n": 1}}
    previous = snapshot(header)
    compile()
    assert previous == snapshot(header), "no-op build rewrote the header"
    header.unlink()
    compile()
    assert previous[0] == header.read_bytes(), "missing header was not regenerated"

    item["properties"]["n"]["minimum"] = 2
    write(leaf, {"$defs": {"Item": item}})
    parity(compile())
    command(exe, '{"item":{"n":1}}', expected=2)
    command(exe, '{"item":{"n":2}}')
    new_leaf = shared / "new.json"
    shutil.copyfile(leaf, new_leaf)
    write(mid, {"$ref": "new.json#/$defs/Item"})
    compile()
    item["properties"]["n"]["minimum"] = 3
    write(new_leaf, {"$defs": {"Item": item}})
    parity(compile())
    command(exe, '{"item":{"n":2}}', expected=2)
    command(exe, '{"item":{"n":3}}')

    previous = snapshot(header), snapshot(depfile)
    new_leaf.unlink()
    compile(expected=None)
    assert previous == (snapshot(header), snapshot(depfile))
    write(new_leaf, {"$defs": {"Item": item}})
    compile()

    previous = snapshot(header), snapshot(depfile)
    for options, flag in [("WARNINGS_AS_ERRORS;metadata-loss;rejects-valid", "--warnings-as-errors=metadata-loss,rejects-valid"),
                          ("WARNINGS_AS_ERRORS", "--warnings-as-errors")]:
        configure(options)
        root.touch()
        parity(compile(expected=None), (flag,), 1)
        assert previous == (snapshot(header), snapshot(depfile)), "promotion replaced an output file"

    write(root, {"openapi": "3.1.1", "info": {"title": "test", "version": "1"}, "paths": {},
                 "components": {"schemas": {"Root": schema}}})
    configure("INPUT;openapi;ROOT_NAME;Root")
    parity(compile(expected=None), ("--input=openapi", "--root-name", "Root"), 2)
    assert previous == (snapshot(header), snapshot(depfile))
    configure("INPUT;openapi")
    parity(compile(), ("--input=openapi",))
    command(exe, '{"item":{"n":3}}')

    local = {"$schema": "http://json-schema.org/draft-07/schema#", "$id": "https://example.test/service",
             "type": "object", "definitions": {"Count": {"type": "integer", "minimum": 1, "maximum": 9}},
             "properties": {"n": {"$ref": "https://example.test/service#/definitions/Count"}}, "required": ["n"]}
    write(root, local)
    configure("INPUT;json-schema;ROOT_NAME;Root")
    parity(compile(), ("--root-name", "Root"))
    command(exe, '{"n":1}')
    local["definitions"]["Count"]["minimum"] = 2
    write(root, local)
    parity(compile(), ("--root-name", "Root"))
    command(exe, '{"n":1}', expected=2)
    command(exe, '{"n":2}')


def check_disabled(work):
    build, prefix = work / "library-only", work / "library install"
    command("cmake", "-S", HERE.parents[2], "-B", build, "-G", "Ninja", "-DCPPYYJSON_BUILD_TEST=OFF")
    command("cmake", "--build", build)
    command("cmake", "--install", build, "--prefix", prefix)
    assert not list(prefix.rglob("cpp-yyjson-codegen*")), "default install included a generator"
    src = work / "off-consumer"
    src.mkdir()
    (src / "CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.21)
project(off LANGUAGES CXX)
find_package(cpp_yyjson REQUIRED CONFIG PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
if(TARGET cpp_yyjson::cpp_yyjson_codegen)
  message(FATAL_ERROR "Unexpected installed generator")
endif()
add_executable(off main.cpp)
target_link_libraries(off PRIVATE cpp_yyjson::cpp_yyjson)
if(USE_GENERATOR)
  cpp_yyjson_generate(off missing.json)
endif()
""")
    (src / "main.cpp").write_text('#include <cpp_yyjson.hpp>\nint main() { return !yyjson::read("true").is_true(); }\n')
    flags = ["cmake", "-S", src, "-B", work / "off-build", "-G", "Ninja", f"-DPACKAGE_PREFIX={prefix}"]
    command(*flags)
    command("cmake", "--build", work / "off-build")
    assert "CPPYYJSON_BUILD_CODEGEN=ON" in command(*flags, "-DUSE_GENERATOR=ON", expected=1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--generator", default="Ninja")
    parser.add_argument("--visibility", choices=("PUBLIC", "INTERFACE"))
    parser.add_argument("--check-off", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    with tempfile.TemporaryDirectory(dir=build) as temp:
        work = Path(temp)
        original, relocated = work / "prefix", work / "relocated prefix"
        command("cmake", "--install", build, "--config", "Debug", "--prefix", original)
        original.rename(relocated)
        exercise(work, relocated, args.generator, args.visibility)
        if args.check_off:
            check_disabled(work)


if __name__ == "__main__":
    main()
