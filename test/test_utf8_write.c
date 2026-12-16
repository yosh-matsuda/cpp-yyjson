#if defined(__linux__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE
#endif
#include <yyjson_simd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/mman.h>
#include <unistd.h>
#if !defined(MAP_ANONYMOUS) && defined(MAP_ANON)
#define MAP_ANONYMOUS MAP_ANON
#endif
#elif defined(_WIN32)
#include <windows.h>
#endif

char *utf8_scalar_write(const yyjson_simd_mut_doc *, yyjson_simd_write_flag,
                        size_t *, yyjson_simd_write_err *);
size_t utf8_scalar_write_buf(char *, size_t, const yyjson_simd_mut_doc *,
                             yyjson_simd_write_flag, yyjson_simd_write_err *);

static void check(const char *text, size_t len, size_t pos) {
    const yyjson_simd_write_flag bits[] = {
        YYJSON_SIMD_WRITE_ESCAPE_UNICODE, YYJSON_SIMD_WRITE_ALLOW_INVALID_UNICODE,
        YYJSON_SIMD_WRITE_ESCAPE_SLASHES, YYJSON_SIMD_WRITE_PRETTY
    };
    yyjson_simd_mut_doc *doc = yyjson_simd_mut_doc_new(NULL);
    yyjson_simd_mut_val *str, *roots[3];
    unsigned shape, mask, bit;
    if (!doc) abort();
    roots[0] = yyjson_simd_mut_obj(doc);
    roots[1] = yyjson_simd_mut_obj(doc);
    roots[2] = str = yyjson_simd_mut_strn(doc, text, len);
    if (!str ||
        !yyjson_simd_mut_obj_add(roots[0], str, yyjson_simd_mut_str(doc, "plain")) ||
        !yyjson_simd_mut_obj_add(roots[1], yyjson_simd_mut_str(doc, "plain"),
                            yyjson_simd_mut_strn(doc, text, len))) abort();
    for (shape = 0; shape < 3; ++shape) {
        yyjson_simd_mut_doc_set_root(doc, roots[shape]);
        for (mask = 0; mask < 16; ++mask) {
            yyjson_simd_write_flag flags = 0;
            yyjson_simd_write_err a, b;
            size_t na = 0, nb = 0;
            char *pa, *pb;
            for (bit = 0; bit < 4; ++bit)
                if (mask & (1u << bit)) flags |= bits[bit];
            pa = utf8_scalar_write(doc, flags, &na, &a);
            pb = yyjson_simd_mut_write_opts(doc, flags, NULL, &nb, &b);
            if (a.code != b.code || !!pa != !!pb || na != nb ||
                (pa && memcmp(pa, pb, na + 1))) {
                fprintf(stderr, "UTF-8 mismatch: len=%zu pos=%zu shape=%u flags=%u\n",
                        len, pos, shape, (unsigned)flags);
                abort();
            }
            free(pa);
            free(pb);
        }
    }
    yyjson_simd_mut_doc_free(doc);
}

static void check_capacity(char *end, int in_array) {
    static const char triple[] = "\xe7\x8c\xab";
    char text[80], reference[1024];
    yyjson_simd_mut_doc *doc = yyjson_simd_mut_doc_new(NULL);
    size_t i, cap;
    memset(text, 0, 60);
    for (i = 60; i < sizeof(text); ++i) text[i] = triple[i % 3];
    text[sizeof(text) - 2] = '/';
    text[sizeof(text) - 1] = '"';
    if (!doc) abort();
    if (in_array) {
        yyjson_simd_mut_val *arr = yyjson_simd_mut_arr(doc);
        text[72] = '/';
        text[73] = 'a';
        text[74] = 'b';
        if (!arr || !yyjson_simd_mut_arr_add_strn(doc, arr, text, sizeof(text))) abort();
        yyjson_simd_mut_doc_set_root(doc, arr);
    } else {
        yyjson_simd_mut_doc_set_root(doc, yyjson_simd_mut_strn(doc, text, sizeof(text)));
    }
    for (cap = 1; cap <= sizeof(reference); ++cap) {
        yyjson_simd_write_err a, b;
        yyjson_simd_write_flag flags = YYJSON_SIMD_WRITE_ESCAPE_SLASHES | YYJSON_SIMD_WRITE_PRETTY;
        size_t na = utf8_scalar_write_buf(reference + sizeof(reference) - cap, cap, doc, flags, &a);
        size_t nb = yyjson_simd_mut_write_buf(end - cap, cap, doc, flags, &b);
        if (na != nb || a.code != b.code ||
            (na && memcmp(reference + sizeof(reference) - cap, end - cap, na + 1))) abort();
    }
    yyjson_simd_mut_doc_free(doc);
}

int main(void) {
#if YYJSON_SIMD_DISABLE_UTF8_VALIDATION
    return 77;
#else
    static const char triple[] = "\xe7\x8c\xab";
    static const char mixed[] = "xyz/\"\\\n\xc2\xa2\xe0\xa0\x80\xed\x9f\xbf\xf0\x9f\x98\x80";
    char fallback[4096], *end = fallback + sizeof(fallback);
    size_t len, i, pos;
#if defined(MAP_ANONYMOUS)
    long page = sysconf(_SC_PAGESIZE);
    char *pages;
    if (page < (long)sizeof(fallback)) abort();
    pages = mmap(NULL, (size_t)page * 2, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (pages == MAP_FAILED || mprotect(pages + page, (size_t)page, PROT_NONE)) abort();
    end = pages + page;
#elif defined(_WIN32)
    SYSTEM_INFO info;
    DWORD old;
    char *pages;
    GetSystemInfo(&info);
    if (info.dwPageSize < sizeof(fallback)) abort();
    pages = VirtualAlloc(NULL, (size_t)info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!pages || !VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &old)) abort();
    end = pages + info.dwPageSize;
#endif
    for (len = 0; len <= 64; ++len) {
        char *s = end - len;
        for (i = 0; i < len; ++i) s[i] = triple[i % 3];
        check(s, len, len);
        for (pos = 0; pos < len; ++pos) {
            unsigned byte;
            char saved = s[pos];
            for (byte = 0; byte < 256; ++byte) {
                s[pos] = (char)byte;
                check(s, len, pos);
            }
            s[pos] = saved;
        }
    }
    len = 96;
    for (pos = 0; pos < len; ++pos) {
        static const char *const sequences[] = {
            "\xe0\x80\x80", "\xe0\x9f\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf",
            "\xed\xa0\x80", "\xed\xbf\xbf", "\xf0\x9f\x98\x80", mixed
        };
        size_t k;
        char *s = end - len;
        for (k = 0; k < sizeof(sequences) / sizeof(*sequences); ++k) {
            size_t n = strlen(sequences[k]);
            for (i = 0; i < len; ++i) s[i] = triple[i % 3];
            memcpy(s + pos, sequences[k], n < len - pos ? n : len - pos);
            check(s, len, pos);
        }
        if (pos + 2 < len) {
            unsigned second;
            for (i = 0; i < len; ++i) s[i] = triple[i % 3];
            s[pos + 2] = (char)0x80;
            for (second = 0x80; second <= 0xbf; ++second) {
                s[pos + 1] = (char)second;
                s[pos] = (char)0xe0;
                check(s, len, pos);
                s[pos] = (char)0xed;
                check(s, len, pos);
            }
        }
    }
    for (len = sizeof(fallback) - 32; len <= sizeof(fallback); ++len) {
        char *s = end - len;
        memset(s, 'a', len);
        check(s, len, len);
        for (i = 0; i < len; ++i) s[i] = triple[i % 3];
        check(s, len, len);
    }
    check_capacity(end, 0);
    check_capacity(end, 1);
#if defined(MAP_ANONYMOUS)
    if (munmap(pages, (size_t)page * 2)) abort();
#elif defined(_WIN32)
    if (!VirtualFree(pages, 0, MEM_RELEASE)) abort();
#endif
    return 0;
#endif
}
