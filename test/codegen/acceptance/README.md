# Code generator acceptance tests

`cases.py` defines the source documents, example inputs and expected results. Each report identifies the input document by its SHA-256 digest. The runner never reads the legacy report to decide a test.

| Model | Contract |
| --- | --- |
| Read (also the default) | Check ordinary read, strict read and DOM cast separately. Inspect the default in the C++ field. Distinguish an absent nullable key from an explicit `null` after a round trip. |
| Write | Construct a fresh C++ object. Assign fields before a validated write. An explicit value equal to a valid default must appear in the output. A value outside the constraint must fail validation. |
| Both | Generate the read and write schemas separately. Follow local references and compare the schema constraints, including constraints that no example input exercises. Check validated output against the source constraints. |

A failed setup read has its own status. It cannot satisfy a test for a rejected write. For the write model, reads and round trips are observations. The runner checks values that the program constructs without a read. For the OpenAPI examples, the report also gives request and response validity separately. A validator error fails the run.

## Run the controls

Use Python 3 and a C++20 compiler with the GCC or Clang command-line interface. The Python dependencies apply only to these tests. From the repository root, build the bundled backend and run the test runner's controls:

```sh
cmake -S . -B build -G "Ninja Multi-Config" -DCPPYYJSON_BUILD_TEST=OFF
cmake --build build --config Debug --target cpp_yyjson
python3 -m venv build/acceptance-venv
build/acceptance-venv/bin/pip install -r test/codegen/acceptance/requirements.txt
build/acceptance-venv/bin/python -m unittest discover -v -s test/codegen/acceptance
```

`control.hpp` declares two types with the public API of v2.2.0. The tests check each type against its own contract. They also exchange the types and check that the runner reports the failed operation.

## Test a generator

Enable `CPPYYJSON_BUILD_CODEGEN` to build the candidate CLI. The option defaults to `OFF`. The following commands use the build directory and Python environment from the controls:

```sh
cmake -S . -B build -DCPPYYJSON_BUILD_CODEGEN=ON
cmake --build build --config Debug --target cpp_yyjson_codegen
export CPPYYJSON_TEST_GENERATOR="$PWD/build/tools/codegen/Debug/cpp-yyjson-codegen"
build/acceptance-venv/bin/python -m unittest discover -v -s test/codegen/acceptance
build/acceptance-venv/bin/python test/codegen/acceptance/run.py \
    --generator "$CPPYYJSON_TEST_GENERATOR" --library build/Debug/libcpp_yyjson.a
```

Each output line gives one JSON record for one case and model. A failed operation gives a nonzero exit status. To run only the sentinel case, add `--case limit`. To test C++26 annotations with a reflection-enabled GCC, add `--cpp26 --cxx g++-16`. To test another dictionary container, add `--map std::unordered_map` or `--map std::flat_map`. The runner then passes the option to the CLI and compiles the cases with that container. `std::flat_map` needs C++23, so the runner compiles with `-std=c++23` unless `--cpp26` is also given.

The candidate reads JSON Schema 2020-12 object schemas, object references and root `anyOf` or `oneOf` unions of objects. Properties can hold strings, booleans, signed 64-bit integers or objects. The cases cover integer bounds, dependent keys, unknown keys, nullable fields, recursion and string formats. Unsupported property types, remote references and unsupported keywords on generated types stop generation. The [OpenAPI input examples](https://yosh-matsuda.github.io/cpp-yyjson/schema-input/#generating-types-from-openapi) cover both dialects. Add `--json-schema` to run only the JSON Schema cases.

The [draft-07 cases](https://yosh-matsuda.github.io/cpp-yyjson/schema-input/#draft-07-input) cover annotations, local scalar references, ignored `$ref` siblings and defaults. To also test the original SchemaStore documents that `store_cases.py` pins, pass the pinned source tree:

```sh
build/acceptance-venv/bin/python test/codegen/acceptance/run.py \
    --generator "$CPPYYJSON_TEST_GENERATOR" --library build/Debug/libcpp_yyjson.a \
    --store /path/to/schemastore --case ethereum-erc721 --case partial-fastapi
```

The runner checks the hashes of the documents and of their upstream examples. It passes the original document bytes to the CLI. It checks the source with a draft-07 validator and the regenerated schemas with a 2020-12 validator.

Run `python3 test/codegen/installed/run.py build --check-off` to test a relocated installation. The consumer generates a header, compiles it, changes a transitive reference and builds again. The test compares CLI and CMake diagnostics and checks the library-only installation.

In a `oneOf` with multiple alternatives, optional fields distinguish a missing member from an explicit default. Omitting an explicit default could change how many alternatives match the output. The read model reports `metadata-loss` when it keeps an optional field absent instead of supplying its default.

For JSON Schema input, the CLI emits only reachable object definitions. In unused definitions, it checks the shape of the keywords it supports. It does not validate the whole document against the JSON Schema meta-schema.

The runner compares diagnostic records of the form `document#pointer: warning [class] [operation]: message`. Promotion must report an `error` for each diagnostic in the selected class. All other diagnostics must remain warnings. The tests do not match the message text.

## Reproduce the legacy observations

The base library is `v2.2.0` (`f9a287020a95925a5888c88653dba946c3cb4e3e`). The legacy report uses the generator, headers and backend from `6ea2fd5513546f94aad530b519d00ccb51f1823f`. That revision has no validated write or OpenAPI input. The report labels plain writes and records the OpenAPI argument error.

```sh
mkdir -p build/legacy-src
git archive 6ea2fd5513546f94aad530b519d00ccb51f1823f | tar -x -C build/legacy-src
cmake -S build/legacy-src -B build/legacy -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DCPPYYJSON_BUILD_TEST=OFF -DCPPYYJSON_BUILD_CODEGEN=ON
cmake --build build/legacy --target cpp_yyjson_codegen
build/acceptance-venv/bin/python test/codegen/acceptance/run.py --legacy \
    --generator build/legacy/tools/codegen/cpp-yyjson-codegen --include build/legacy-src/include \
    --library build/legacy/libcpp_yyjson.a > build/legacy.jsonl
diff test/codegen/acceptance/legacy-6ea2fd551.jsonl build/legacy.jsonl
```

The local cases use JSON Schema 2020-12, draft-07 and OpenAPI 3.0 and 3.1. The reference validator checks the JSON Schema constraints, including the role-specific `required` lists for the OpenAPI examples. It does not interpret a whole OpenAPI document.

The release corpus uses these revisions. The local acceptance tests do not download either corpus.

| Corpus | Revision | Scope |
| --- | --- | --- |
| [JSON Schema Test Suite](https://github.com/json-schema-org/JSON-Schema-Test-Suite) | `e2a68a15cd490750fd6b95e604e4054d7d978d1f` | 2020-12, 2019-09, draft-07 and draft-06 |
| [SchemaStore](https://github.com/SchemaStore/schemastore) | `526b7d5314d1aa566262277accf6681b4eb3bf9a` | Compilation of generated headers |

## Inventory the release corpus

Extract both revisions from Git archives to preserve the original bytes. For a Git checkout, disable line-ending conversion before checkout (`core.autocrlf=false`). Pass both roots to this command. Choose an output directory that does not exist:

```sh
python3 test/codegen/acceptance/corpus.py --generator "$CPPYYJSON_TEST_GENERATOR" \
    --suite /path/to/JSON-Schema-Test-Suite --store /path/to/schemastore --out build/corpus
```

The runner checks the input trees against pinned content hashes. It tests both models on every compatible group in the required validation suite. Each object schema without a dialect declaration receives the group's target dialect. A boolean schema cannot declare its dialect. Only the default dialect runs for that schema. Format assertion groups use `--formats=assertion`. The runner lists excluded optional and proposal files in `summary.json`. It sends suite schemas on standard input and supplies no external resources.

For SchemaStore, the runner uses the original files and their relative references. `generation.jsonl` records each input, model, outcome and diagnostic. The runner normalizes header line endings to LF before hashing. The `headers` directory stores each distinct output by its SHA-256 digest. A refusal with a schema diagnostic gets a separate count. It does not count as a successful generation. Inspect each refusal against the supported input contract. A timeout or an unexpected failure gives the inventory command a nonzero exit status.

This inventory measures generation only. It does not compile headers, check input or output validity, or compare the legacy generator.
