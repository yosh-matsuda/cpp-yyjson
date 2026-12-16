# Upgrade from 2.6 to 2.7 { #upgrading-from-26-to-27 }

If you use `cpp-yyjson-codegen`, [regenerate your headers](#regenerate-headers). Check the [bundled C API changes](#backend) before you rebuild.

## Migration across releases { #upgrading-across-releases }

Start with the row for your current version and follow the table down to 2.7. On the documentation site, **Next** at the bottom of each page follows the same order. Even if you skip 2.4.0, read the 2.4.1 notes to see which changes to range handling were temporary.

| Current version | Read first | What to check |
| --- | --- | --- |
| 2.1.0 | [2.1 → 2.2](upgrade-22.md) | Exception handling, variant tags and `null` in patches |
| 2.2.0 | [2.2 → 2.3](upgrade-23.md) | Stored JSON, borrowed strings, variant selection and custom casters |
| 2.3.0 | [2.3 → 2.4](upgrade-24.md) | Diagnostic tests, DOM operations and array sinks |
| 2.4.0 | [2.4.0 → 2.4.1](upgrade-241.md) | Side effects in `push_back` |
| 2.4.1 | [2.4 → 2.5](upgrade-25.md) | Numeric diagnostics and generated string alternatives |
| 2.5.0 | [2.5 → 2.6](upgrade-26.md) | Shared definitions, union defaults and `allOf` |
| 2.6.0 | [2.6 → 2.7](#regenerate-headers) | Generated headers and bundled C names |

## Regenerate headers { #regenerate-headers }

The 2.6.0 Release CLI could omit `patternProperties` constraints without a warning, even with `--warnings-as-errors`. **Updating the library alone does not repair existing headers.**

1.  [Build and install the 2.7.0 CLI](schema-codegen.md#build-the-cli).
2.  Run it again for each model you use. Keep the original schema, model and other options. This example uses separate namespaces so you can include both headers together:

    ```sh
    cpp-yyjson-codegen schema.json --namespace incoming --model=read --warnings-as-errors -o read.hpp
    cpp-yyjson-codegen schema.json --namespace outgoing --model=write --warnings-as-errors -o write.hpp
    ```

3.  If the new headers contain `yyjson::pattern_properties`, supply a [`yyjson::pattern_matcher<>` specialization](rules-formats.md#pattern-matcher) before you use the models. Rebuild all programs and libraries that include the generated headers.
4.  Test a valid value and a value that must fail. In the [two-pattern example](schema-input.md#routing-keys-to-pattern-fields), reads and validated writes must accept `{"x-name":"ok"}` and reject `{"x-name":1}`.

## Bundled C API { #backend }

The bundled backend now uses `yyjson_simd.h`, `src/yyjson_simd.c` and the `yyjson_simd_` prefix. The C++ namespace remains `yyjson`. Remove the old bundled `yyjson.h` from your include path. Keep any upstream installation.

Use the [migration table](api-build.md#backend-migration) to replace backend-specific names. For example, use `yyjson::allocator` for the allocator type and `yyjson::allocator_like` for the concept. The old concept `yyjson::yyjson_allocator` still works.

Rebuild all consumers with the same backend. To use external yyjson, configure cpp-yyjson with `-DCPPYYJSON_USE_BUNDLED_YYJSON=OFF`.
