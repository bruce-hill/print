#pragma once

// This file defines some functions to make it easy to do formatted text
// without using printf style specifiers:
//
//     print(...) - print text
//     fprint(file, ...) - print text to file
//
// If you put `#define PRINT_COLOR 1` before the import, text will be printed
// with terminal colors.

#include <assert.h>
#include <ctype.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PRINT_COLOR
#define PRINT_COLOR 0
#endif

#define EVAL0(...) __VA_ARGS__
#define EVAL1(...) EVAL0(EVAL0(EVAL0(__VA_ARGS__)))
#define EVAL2(...) EVAL1(EVAL1(EVAL1(__VA_ARGS__)))
#define EVAL3(...) EVAL2(EVAL2(EVAL2(__VA_ARGS__)))
// Each level multiplies the number of rescans by 3. EVAL3 rescans 27 times.
// That allows 40 arguments per call. Each extra level slows the compilation of
// every call.
#define EVAL(...)  EVAL3(__VA_ARGS__)

#define MAP_END(...)
#define MAP_OUT
#define MAP_COMMA ,

#define MAP_GET_END2() 0, MAP_END
#define MAP_GET_END1(...) MAP_GET_END2
#define MAP_GET_END(...) MAP_GET_END1
#define MAP_NEXT0(test, next, ...) next MAP_OUT

#define MAP_LIST_NEXT1(test, next) MAP_NEXT0(test, MAP_COMMA next, 0)
#define MAP_LIST_NEXT(test, next)  MAP_LIST_NEXT1(MAP_GET_END test, next)

#define MAP_LIST0(f, x, peek, ...) f(x) MAP_LIST_NEXT(peek, MAP_LIST1)(f, peek, __VA_ARGS__)
#define MAP_LIST1(f, x, peek, ...) f(x) MAP_LIST_NEXT(peek, MAP_LIST0)(f, peek, __VA_ARGS__)

#define MAP_LIST(f, ...) EVAL(MAP_LIST1(f, __VA_ARGS__, ()()(), ()()(), ()()(), 0))

// GCC lets you define macro-like functions which are always inlined and never
// compiled using this combination of flags. See: https://gcc.gnu.org/onlinedocs/gcc/Inline.html
#ifndef PRINT_FN
#define PRINT_FN extern inline __attribute__((gnu_inline, always_inline)) int
#endif

typedef struct {
    uint64_t n;
    bool no_prefix;
    bool uppercase;
    int digits;
} hex_format_t;
#define hex(x, ...) ((hex_format_t){.n=x, __VA_ARGS__})

typedef struct {
    uint64_t n;
    bool no_prefix;
    int digits;
} oct_format_t;
#define oct(x, ...) ((oct_format_t){.n=x, __VA_ARGS__})

typedef struct {
    double n;
    int precision;
} num_format_t;
#define num_format(x, ...) ((num_format_t){.n=x, __VA_ARGS__})

typedef struct {
    const char *str;
} quoted_t;
#define quoted(s) ((quoted_t){s})

#if PRINT_COLOR
#define hl(s) "\033[35m" s "\033[m"
#else
#define hl(s) s
#endif

// Escapes that are shared by characters and quoted strings.
#define PRINT_ESCAPES(X) \
    X('\n', "n") X('\t', "t") X('\r', "r") X('\033', "e") \
    X('\v', "v") X('\a', "a") X('\b', "b") X('\\', "\\")

// Each formatter returns the number of bytes written, or -1 if a write failed.
PRINT_FN _print_puts(FILE *f, const char *s) { return fputs(s, f) < 0 ? -1 : (int)strlen(s); }
PRINT_FN _print_putc(FILE *f, char c) { return fputc((unsigned char)c, f) == EOF ? -1 : 1; }
PRINT_FN _print_int(FILE *f, long long x) { return fprintf(f, hl("%lld"), x); }
PRINT_FN _print_uint(FILE *f, unsigned long long x) { return fprintf(f, hl("%llu"), x); }
PRINT_FN _print_double(FILE *f, double x) { return fprintf(f, hl("%g"), x); }
PRINT_FN _print_long_double(FILE *f, long double x) { return fprintf(f, hl("%Lg"), x); }
PRINT_FN _print_pointer(FILE *f, const void *p) { return fprintf(f, hl("%p"), p); }
PRINT_FN _print_bool(FILE *f, bool b) { return _print_puts(f, b ? hl("yes") : hl("no")); }
PRINT_FN _print_str(FILE *f, const char *s) { return _print_puts(f, s ? s : hl("(null)")); }
PRINT_FN _print_char(FILE *f, char c) {
#if PRINT_COLOR
#define ESC(e) "\033[35m'\033[34;1m\\" e "\033[0;35m'\033[m"
#else
#define ESC(e) "'\\" e "'"
#endif
#define CASE(ch, e) case ch: return _print_puts(f, ESC(e));
    switch (c) {
        PRINT_ESCAPES(CASE)
        CASE('\'', "'")
        default: break;
    }
#undef CASE
    if (isprint((unsigned char)c))
        return fprintf(f, hl("'%c'"), c);
    return fprintf(f, ESC("x%02X"), (unsigned)(uint8_t)c);
#undef ESC
}
PRINT_FN _print_quoted(FILE *f, quoted_t quoted) {
    if (quoted.str == NULL)
        return _print_puts(f, hl("NULL"));
#if PRINT_COLOR
#define ESC(e) "\033[34;1m\\" e "\033[0;35m"
#else
#define ESC(e) "\\" e
#endif
#define OUT(expr) do { int _r = (expr); if (_r < 0) return -1; printed += _r; } while (0)
#define CASE(ch, e) case ch: OUT(_print_puts(f, ESC(e))); break;
    int printed = 0;
    OUT(_print_puts(f, PRINT_COLOR ? "\033[35m\"" : "\""));
    for (const char *p = quoted.str; *p; p++) {
        switch (*p) {
            PRINT_ESCAPES(CASE)
            CASE('"', "\"")
            default:
                if (isprint((unsigned char)*p) || (uint8_t)*p > 0x7F)
                    OUT(_print_putc(f, *p));
                else
                    OUT(fprintf(f, ESC("x%02X"), (unsigned)(uint8_t)*p));
        }
    }
    OUT(_print_puts(f, PRINT_COLOR ? "\"\033[m" : "\""));
#undef CASE
#undef OUT
#undef ESC
    return printed;
}
PRINT_FN _print_hex(FILE *f, hex_format_t hex) {
    if (hex.no_prefix)
        return fprintf(f, hex.uppercase ? hl("%0*" PRIX64) : hl("%0*" PRIx64), hex.digits, hex.n);
    return fprintf(f, hex.uppercase ? hl("0x%0*" PRIX64) : hl("0x%0*" PRIx64), hex.digits, hex.n);
}
PRINT_FN _print_oct(FILE *f, oct_format_t oct) {
    if (oct.no_prefix)
        return fprintf(f, hl("%0*" PRIo64), oct.digits, oct.n);
    return fprintf(f, hl("0%0*" PRIo64), oct.digits, oct.n);
}
PRINT_FN _print_num_format(FILE *f, num_format_t num) {
    return fprintf(f, hl("%.*f"), num.precision, num.n);
}
#undef hl
#undef PRINT_ESCAPES

// This is a placeholder for unsupported types, used for better compiler errors.
typedef struct { int unused; } print_unsupported_t;
int print_error__unsupported_type_use_PRINT_EXTRA_TYPES(FILE *f, print_unsupported_t x);

// If this macro is defined before including print.h, then it will be used to
// extend the supported types that can be printed. For example:
//
//     #define PRINT_EXTRA_TYPES point_t: print_point, color_t: print_color,
#ifndef PRINT_EXTRA_TYPES
#define PRINT_EXTRA_TYPES
#endif

// TCC has no __builtin_classify_type, so it reports every unlisted type as an error.
#ifdef __TINYC__
#define _print_fallback(x) print_error__unsupported_type_use_PRINT_EXTRA_TYPES
#else
#define _print_fallback(x) __builtin_choose_expr(__builtin_classify_type(x) == 5, \
    _print_pointer, print_error__unsupported_type_use_PRINT_EXTRA_TYPES)
#endif

#define _fprint1(f, x) _Generic((x), \
    char*: _print_str, \
    const char*: _print_str, \
    char: _print_char, \
    bool: _print_bool, \
    signed char: _print_int, \
    short: _print_int, \
    int: _print_int, \
    long: _print_int, \
    long long: _print_int, \
    unsigned char: _print_uint, \
    unsigned short: _print_uint, \
    unsigned int: _print_uint, \
    unsigned long: _print_uint, \
    unsigned long long: _print_uint, \
    float: _print_double, \
    double: _print_double, \
    long double: _print_long_double, \
    hex_format_t: _print_hex, \
    oct_format_t: _print_oct, \
    num_format_t: _print_num_format, \
    quoted_t: _print_quoted, \
    void*: _print_pointer, \
    const void*: _print_pointer, \
    PRINT_EXTRA_TYPES \
    default: _print_fallback(x))(f, x)

// The first failed write makes the total -1 and skips the remaining arguments.
PRINT_FN _print_sum(int total, int written) { return written < 0 ? -1 : total + written; }
#define _print(x) _n = _n < 0 ? -1 : _print_sum(_n, _fprint1(_printing, x))
#define _fprint(f, ...) ({ FILE *_printing = f; int _n = 0; MAP_LIST(_print, __VA_ARGS__); _n; })
#define fprint(f, ...) _fprint(f, __VA_ARGS__, "\n")
#define print(...) fprint(stdout, __VA_ARGS__)
#define fprint_inline(f, ...) _fprint(f, __VA_ARGS__)
#define print_inline(...) fprint_inline(stdout, __VA_ARGS__)
