# Code generator acceptance tests

`cases.py` defines the source documents, example inputs and expected results. Each report identifies the input document by its SHA-256 digest. The runner never reads the legacy report to decide a test.

| Model | Contract |
| --- | --- |
| Read (also the default) | Check ordinary read, strict read and DOM cast separately. Inspect the default in the C++ field. Distinguish an absent nullable key from an explicit `null` after a round trip. |
| Write | Construct a fresh C++ object. Assign fields before a validated write. An explicit value equal to a valid default must appear in the output. A value outside the constraint must fail validation. |
| Both | Generate the read and write schemas separately. Check each schema against the example inputs, and check validated output against the source constraints. |

A failed setup read has its own status. It cannot satisfy a test for a rejected write. For the write model, reads are observations, not requirements. For the OpenAPI examples, the report also gives request and response validity separately. A validator error fails the run.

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

Pass the candidate executable to `run.py`. Each line of output is a JSON record for one case and model. A failed operation gives a nonzero exit status. To run all cases, omit `--case limit`.

```sh
build/acceptance-venv/bin/python test/codegen/acceptance/run.py \
    --generator /path/to/cpp-yyjson-codegen --library build/Debug/libcpp_yyjson.a --case limit
```

`has_diagnostic` isolates the CLI message format. It matches one record of the form `document#pointer: warning [class] [operation]: message`. Promotion must report an `error` for the selected class. The tests do not match the message text.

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

The local cases use JSON Schema 2020-12 and OpenAPI 3.0.3 and 3.1.0. The reference validator checks the JSON Schema constraints, including the role-specific `required` lists for the OpenAPI examples. It does not interpret a whole OpenAPI document.

The release corpus uses these revisions. The local acceptance tests do not download or run either corpus.

| Corpus | Revision | Scope |
| --- | --- | --- |
| [JSON Schema Test Suite](https://github.com/json-schema-org/JSON-Schema-Test-Suite) | `e2a68a15cd490750fd6b95e604e4054d7d978d1f` | 2020-12, 2019-09, draft-07 and draft-06 |
| [SchemaStore](https://github.com/SchemaStore/schemastore) | `526b7d5314d1aa566262277accf6681b4eb3bf9a` | Compilation of generated headers |
