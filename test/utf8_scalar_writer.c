/* Keep the reference writer independent of the SIMD implementation. */
#define YYJSON_SIMD_DISABLE_SIMD 1
#define YYJSON_SIMD_DISABLE_READER 1
#define YYJSON_SIMD_DISABLE_UTILS 1
#define yyjson_simd_api static
#include "../src/yyjson_simd.c"

char *utf8_scalar_write(const yyjson_simd_mut_doc *doc, yyjson_simd_write_flag flags,
                        size_t *len, yyjson_simd_write_err *err) {
    return yyjson_simd_mut_write_opts(doc, flags, NULL, len, err);
}

size_t utf8_scalar_write_buf(char *buf, size_t cap, const yyjson_simd_mut_doc *doc,
                             yyjson_simd_write_flag flags, yyjson_simd_write_err *err) {
    return yyjson_simd_mut_write_buf(buf, cap, doc, flags, err);
}
