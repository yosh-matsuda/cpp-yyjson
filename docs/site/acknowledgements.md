# Libraries and licenses { #acknowledgements }

## yyjson

cpp-yyjson uses [yyjson](https://github.com/ibireme/yyjson) to parse, represent and write JSON.

By default, cpp-yyjson uses the bundled [fork of yyjson 0.13.0](https://github.com/yosh-matsuda/yyjson/tree/simd). It optimizes string processing with SIMD. From 2.7, the bundled C API uses separate names so that other libraries can link upstream yyjson. You can also [use upstream yyjson](installation.md#use-an-existing-yyjson).

## xjb

The bundled yyjson uses C ports of `xjb32` and `xjb64` from [xjb](https://github.com/xjb714/xjb) to convert `float` and `double` values to decimal strings.

## Licenses

*   cpp-yyjson: [MIT License](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/LICENSE)
*   yyjson: [MIT License and copyright notice](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/include/yyjson_simd.h#L1-L23)
*   xjb: [Apache License 2.0](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/LICENSE-xjb) and [porting notes](https://github.com/yosh-matsuda/cpp-yyjson/blob/v2.7.0/src/yyjson_simd.c#L8681-L8690)
