// Tests for print.h. Build with `make test`. The expected output depends on
// PRINT_COLOR, which the Makefile sets to 0 and 1 in separate builds.
#define _GNU_SOURCE
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct { int x, y; } point_t;
static int print_point(FILE *f, point_t p) { return fprintf(f, "(%d,%d)", p.x, p.y); }
#define PRINT_EXTRA_TYPES point_t: print_point,
#include "print.h"

#if PRINT_COLOR
#define C(s) "\033[35m" s "\033[m"
#define E(s) "\033[34;1m\\" s "\033[0;35m"
#define CE(s) "\033[35m'\033[34;1m\\" s "\033[0;35m'\033[m"
#define Q(s) "\033[35m\"" s "\"\033[m"
#else
#define C(s) s
#define E(s) "\\" s
#define CE(s) "'\\" s "'"
#define Q(s) "\"" s "\""
#endif

// A stream that accepts `limit` bytes and then fails every write.
static ssize_t limited_write(void *cookie, const char *buf, size_t size) {
    (void)buf;
    size_t *remaining = cookie;
    if (size > *remaining) return 0;
    *remaining -= size;
    return (ssize_t)size;
}

static int failures = 0;
static int checks = 0;

// Check both the text and the return value of a print.
#define CHECK(expected, ...) do { \
    char *_buf = NULL; size_t _size = 0; \
    FILE *_f = open_memstream(&_buf, &_size); \
    int _ret = fprint_inline(_f, __VA_ARGS__); \
    fclose(_f); \
    checks++; \
    if (strcmp(_buf, expected) != 0 || _ret != (int)strlen(expected)) { \
        failures++; \
        fprintf(stderr, "%s:%d: expected [%s] (%d bytes), got [%s] (%d)\n", \
                __FILE__, __LINE__, expected, (int)strlen(expected), _buf, _ret); \
    } \
    free(_buf); \
} while (0)

#define ASSERT(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

int main(void) {
    // Every integer type must be in the type table. A missing or duplicated
    // entry is a compile error, so this list also guards the table.
    CHECK(C("-9223372036854775808") C("18446744073709551615"), INT64_MIN, UINT64_MAX);
    CHECK(C("-2147483648") C("4000000000"), INT_MIN, 4000000000u);
    CHECK(C("-3") C("65535") C("-1") C("200"),
          (short)-3, (unsigned short)65535, (signed char)-1, (unsigned char)200);
    CHECK(C("-5") C("5"), (long long)-5, (unsigned long long)5);
    CHECK(C("-8") C("-16") C("-32") C("8") C("16") C("32"),
          (int8_t)-8, (int16_t)-16, (int32_t)-32, (uint8_t)8, (uint16_t)16, (uint32_t)32);
    CHECK(C("5") C("-5") C("-9") C("9") C("-1") C("1"),
          (size_t)5, (ptrdiff_t)-5, (intptr_t)-9, (uintptr_t)9, (intmax_t)-1, (uintmax_t)1);

    // Digit boundaries of the integer formatter, positive and negative.
    CHECK(C("0") C("9") C("10") C("99") C("100") C("-1") C("-10"), 0, 9, 10, 99, 100, -1, -10);
    CHECK(C("0") C("18446744073709551614"), 0ULL, UINT64_MAX - 1);

    // Floats, booleans, and number formats
    CHECK(C("1.5") C("2.5") C("2.5"), 1.5, 2.5f, 2.5L);
    // Each type prints with its DIG significant digits, so 0.1f isn't 0.100000001.
    CHECK(C("0.1") C("0.1") C("0.1"), 0.1f, 0.1, 0.1L);
    CHECK(C("0.333333") C("0.333333333333333") C("0.333333333333333333"), 1.0f/3, 1.0/3, 1.0L/3);
    CHECK(C("3.14159265358979") C("33333.3333333333") C("1e+21") C("-0"), 3.14159265358979323846, 100000.0/3, 1e21, -0.0);
    CHECK(C("3.14") C("3"), num_format(3.14159, .precision=2), num_format(3.14159));
    // The macros true and false are ints before C23, so use bool values.
    bool yes = true, no = false;
    CHECK(C("yes") C("no"), yes, no);

    // Strings, including every pointer qualification and a NULL.
    const char *cs = "const";
    char *ms = (char*)"mutable";
    char arr[] = "array";
    CHECK("const mutable array", cs, " ", ms, " ", arr);
    CHECK(C("(null)") C("(null)"), (char*)NULL, (const char*)NULL);

    // Characters: named escapes, the quote and backslash, and unprintable bytes.
    CHECK(C("'a'"), (char)'a');
    CHECK(CE("n") CE("t") CE("r") CE("e") CE("v") CE("a") CE("b"),
          (char)'\n', (char)'\t', (char)'\r', (char)'\033', (char)'\v', (char)'\a', (char)'\b');
    CHECK(CE("\\") CE("'"), (char)'\\', (char)'\'');
    CHECK(CE("x01") CE("xFF"), (char)1, (char)-1);

    // Quoted strings: escapes, quote and backslash, non-ASCII bytes, and NULL.
    CHECK(Q("a" E("n") "b" E("t") "c"), quoted("a\nb\tc"));
    CHECK(Q(E("\"") "x" E("\\") E("x01")), quoted("\"x\\\x01"));
    CHECK(Q("caf\xc3\xa9"), quoted("caf\xc3\xa9"));
    CHECK(C("NULL"), quoted(NULL));

    // Hex and octal. The `digits` option doesn't count the prefix.
    CHECK(C("0xff") C("0xFF") C("0x00ff"),
          hex(255), hex(255, .uppercase=true), hex(255, .digits=4));
    CHECK(C("ff") C("00FF"), hex(255, .no_prefix=true), hex(255, .no_prefix=true, .uppercase=true, .digits=4));
    CHECK(C("0xffffffffffffffff"), hex(UINT64_MAX));
    CHECK(C("010") C("00010") C("10"), oct(8), oct(8, .digits=4), oct(8, .no_prefix=true));

    // The print_-prefixed formatters match the short names.
    CHECK(C("0xff") C("010") C("1.5") Q("q"),
          print_hex(255), print_oct(8), print_num(1.5, .precision=1), print_quoted("q"));

    // Binary
    CHECK(C("0b101") C("0b00000101") C("101") C("0b0"),
          print_bin(5), print_bin(5, .digits=8), print_bin(5, .no_prefix=true), bin(0));
    CHECK(C("0b1111111111111111111111111111111111111111111111111111111111111111"), print_bin(UINT64_MAX));

    // The digits option is clamped to 64.
    CHECK(C("0000000000000000000000000000000000000000000000000000000000000000"),
          print_hex(0, .no_prefix=true, .digits=100));
    CHECK(C("0x0000000000000000000000000000000000000000000000000000000000000001"), print_hex(1, .digits=64));

    // Pointers
    int n = 0;
    char ptr_text[64];
    snprintf(ptr_text, sizeof(ptr_text), "%p", (void*)&n);
    char expected_ptr[128];
    snprintf(expected_ptr, sizeof(expected_ptr), C("%s"), ptr_text);
    CHECK(expected_ptr, (void*)&n);
    CHECK(expected_ptr, (const void*)&n);
#ifndef __TINYC__
    CHECK(expected_ptr, &n);
#endif

    // Custom types through PRINT_EXTRA_TYPES
    point_t p = {3, 4};
    CHECK("p=(3,4)!", "p=", p, "!");

    // Variables named like the old internal variables aren't captured.
    int _n = 5;
    const char *_printing = "x";
    CHECK(C("5") " x", _n, " ", _printing);

    // An argument is evaluated exactly once.
    int counter = 0;
    CHECK(C("1"), ++counter);
    ASSERT(counter == 1);

    // print() adds a newline, and fprint() returns the byte count.
    {
        char *buf = NULL; size_t size = 0;
        FILE *f = open_memstream(&buf, &size);
        int len = fprint(f, "a", 1);
        fclose(f);
        ASSERT(strcmp(buf, "a" C("1") "\n") == 0);
        ASSERT(len == (int)strlen(buf));
        free(buf);
    }

    // A failed write returns -1, even after earlier arguments were written.
    {
        size_t remaining = 3;
        FILE *f = fopencookie(&remaining, "w", (cookie_io_functions_t){.write=limited_write});
        ASSERT(f != NULL);
        setvbuf(f, NULL, _IONBF, 0);
        ASSERT(fprint_inline(f, "ab", "cdef", "g") == -1);
        ASSERT(remaining == 1);
        fclose(f);
    }
    {
        FILE *full = fopen("/dev/full", "w");
        ASSERT(full != NULL);
        if (full) {
            setvbuf(full, NULL, _IONBF, 0);
            ASSERT(fprint(full, "hello", 1) == -1);
            ASSERT(fprint_inline(full, quoted("abc")) == -1);
            fclose(full);
        }
    }

    if (failures) {
        fprintf(stderr, "%d of %d checks failed.\n", failures, checks);
        return 1;
    }
    printf("All %d checks passed.\n", checks);
    return 0;
}
