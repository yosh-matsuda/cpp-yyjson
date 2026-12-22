"""Check the bundled and external dependencies of installed, subproject and copied headers.

Both prefixes hold installed packages. Set CC, CXX and CXXFLAGS to select the compiler.
"""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
HEADER = Path("include/field_reflection.hpp")
BUNDLED = Path("include/cpp_yyjson/field_reflection.hpp")


def command(*args, fails=False):
    p = subprocess.run([str(a) for a in args], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if (p.returncode != 0) != fails:
        raise RuntimeError(f"{args}: exit {p.returncode}\n{p.stdout}")
    return p.stdout


def configure(cmake, source, build, prefixes, *options, fails=False):
    return command(cmake, "-S", source, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug",
                   f"-DCMAKE_PREFIX_PATH={';'.join(map(str, prefixes))}", *options, fails=fails)


def consume(cmake, build, prefixes, external, *options):
    configure(cmake, HERE, build, prefixes, *options)
    command(cmake, "--build", build)
    for name in ("json_first", "reflection_first"):
        command(build / name)
    used = {Path(line.strip()).parent.name for line in command("ninja", "-C", build, "-t", "deps").splitlines()
            if line.strip().endswith("field_reflection.hpp")}
    assert used == {"include" if external else "cpp_yyjson"}, used


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--field-reflection", type=Path, required=True)
    parser.add_argument("--yyjson", type=Path, required=True)
    parser.add_argument("--old-field-reflection", type=Path, help="a prefix of field-reflection before 1.2.0")
    parser.add_argument("--cmake", default="cmake")
    args = parser.parse_args()
    fr, yy, cmake = args.field_reflection.resolve(), args.yyjson.resolve(), args.cmake
    # The bundled header equals the upstream one, so the external copy is marked.
    marked = b"// external\n" + (fr / HEADER).read_bytes()

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        for own_yyjson in ("ON", "OFF"):
            for own_reflection in ("ON", "OFF"):
                name = f"yyjson-{own_yyjson}-reflection-{own_reflection}"
                external = own_reflection == "OFF"
                options = (f"-DCPPYYJSON_USE_BUNDLED_YYJSON={own_yyjson}",
                           f"-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION={own_reflection}")
                build, prefix = work / name, work / f"{name}-prefix"
                shutil.copytree(fr / "include", prefix / "include")
                (prefix / HEADER).write_bytes(marked)
                configure(cmake, ROOT, build, (fr, yy), "-DCPPYYJSON_BUILD_TEST=OFF", *options)
                command(cmake, "--build", build)
                command(cmake, "--install", build, "--prefix", prefix)
                assert (prefix / HEADER).read_bytes() == marked, "the installation replaced an external header"
                (prefix / HEADER).unlink()
                assert (prefix / BUNDLED).exists() != external
                assert (prefix / "include/yyjson_simd.h").exists() == (own_yyjson == "ON")
                consume(cmake, work / f"{name}-installed", (prefix, fr, yy), external)
                consume(cmake, work / f"{name}-subproject", (fr, yy), external, f"-DCPP_YYJSON_SOURCE={ROOT}", *options)
                print(name, "passed", flush=True)

        subproject = (f"-DCPP_YYJSON_SOURCE={ROOT}", "-DCPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=OFF")
        consume(cmake, work / "existing-target", (fr,), True, "-DFIELD_REFLECTION_FIRST=ON", *subproject)
        installed = work / "yyjson-ON-reflection-OFF-prefix"
        if args.old_field_reflection:
            old = args.old_field_reflection.resolve()
            for first in ("ON", "OFF"):
                for kind, options in (("subproject", subproject), ("installed", ())):
                    output = configure(cmake, HERE, work / f"old-{kind}-{first}", (old, installed),
                                       f"-DFIELD_REFLECTION_FIRST={first}", *options, fails=True)
                    assert "1.2.0" in output and "1.1.1" in output, output

        copied = work / "copied"
        shutil.copytree(ROOT / "include", copied)
        cxx = [os.environ.get("CXX", "c++"), "-std=c++20", *shlex.split(os.environ.get("CXXFLAGS", ""))]
        command(*cxx, "-I", copied, "-fsyntax-only", HERE / "main.cpp")
        both = work / "both.cpp"
        both.write_text("#include <field_reflection.hpp>\n#include <cpp_yyjson.hpp>\n", encoding="utf-8")
        output = command(*cxx, "-I", copied, "-I", fr / "include", "-fsyntax-only", both, fails=True)
        assert "set CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION to 0" in output, output
        assert output.count("error:") == 1, output
        print("existing target and copied headers passed")


if __name__ == "__main__":
    main()
