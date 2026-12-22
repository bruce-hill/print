#pragma once

// This file defines some functions to make it easy to do formatted text
// without using printf style specifiers:
//
//     print(...) - print text
//     fprint(file, ...) - print text to file
//
// If you put `#define PRINT_COLOR 1` before the import, text will be printed
// with terminal colors.
//
// The formatters are print_hex(), print_oct(), print_bin(), print_num() and
// print_quoted(). The names hex(), oct(), bin(), num_format() and quoted() are
// short aliases. If you
// put `#define PRINT_NO_SHORT_NAMES` before the import, the aliases aren't
// defined. Names that begin with "print_" or "PRINT_" are reserved for this
// file.

#include <assert.h>
#include <ctype.h>
#include <float.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PRINT_COLOR
#define PRINT_COLOR 0
#endif

#define PRINT_EVAL0(...) __VA_ARGS__
#define PRINT_EVAL1(...) PRINT_EVAL0(PRINT_EVAL0(PRINT_EVAL0(__VA_ARGS__)))
#define PRINT_EVAL2(...) PRINT_EVAL1(PRINT_EVAL1(PRINT_EVAL1(__VA_ARGS__)))
#define PRINT_EVAL3(...) PRINT_EVAL2(PRINT_EVAL2(PRINT_EVAL2(__VA_ARGS__)))
// Each level multiplies the number of rescans by 3. PRINT_EVAL3 rescans 27 times.
// That allows 40 arguments per call. Each extra level slows the compilation of
// every call.
#define PRINT_EVAL(...)  PRINT_EVAL3(__VA_ARGS__)

#define PRINT_MAP_END(...)
#define PRINT_MAP_OUT
#define PRINT_MAP_COMMA ,

#define PRINT_MAP_GET_END2() 0, PRINT_MAP_END
#define PRINT_MAP_GET_END1(...) PRINT_MAP_GET_END2
#define PRINT_MAP_GET_END(...) PRINT_MAP_GET_END1
#define PRINT_MAP_NEXT0(test, next, ...) next PRINT_MAP_OUT

#define PRINT_MAP_LIST_NEXT1(test, next) PRINT_MAP_NEXT0(test, PRINT_MAP_COMMA next, 0)
#define PRINT_MAP_LIST_NEXT(test, next)  PRINT_MAP_LIST_NEXT1(PRINT_MAP_GET_END test, next)

#define PRINT_MAP_LIST0(f, x, peek, ...) f(x) PRINT_MAP_LIST_NEXT(peek, PRINT_MAP_LIST1)(f, peek, __VA_ARGS__)
#define PRINT_MAP_LIST1(f, x, peek, ...) f(x) PRINT_MAP_LIST_NEXT(peek, PRINT_MAP_LIST0)(f, peek, __VA_ARGS__)

#define PRINT_MAP_LIST(f, ...) PRINT_EVAL(PRINT_MAP_LIST1(f, __VA_ARGS__, ()()(), ()()(), ()()(), 0))

// A call to print() holds the stream's lock until the whole message is written.
// Messages from different threads then don't mix. POSIX provides flockfile().
// Define PRINT_LOCK and PRINT_UNLOCK to override these on other platforms.
// Define PRINT_NEEDS_LOCK() to return false when no other thread can print.
#ifndef PRINT_LOCK
#if defined(_POSIX_C_SOURCE) || defined(__APPLE__)
#define PRINT_LOCK(f) flockfile(f)
#define PRINT_UNLOCK(f) funlockfile(f)
#define PRINT_PUTC(c, f) putc_unlocked(c, f)
#if defined(__has_include)
#if __has_include(<sys/single_threaded.h>)
// glibc 2.32 and later clears this flag when the process starts a second thread.
// A call that starts while the flag is set skips the lock.
#include <sys/single_threaded.h>
#define PRINT_NEEDS_LOCK() (!__libc_single_threaded)
#endif
#endif
#if defined(__GLIBC__) && defined(_DEFAULT_SOURCE)
#define PRINT_WRITE(p, size, n, f) fwrite_unlocked(p, size, n, f)
#endif
#else
#define PRINT_LOCK(f) ((void)0)
#define PRINT_UNLOCK(f) ((void)0)
#endif
#endif
#ifndef PRINT_NEEDS_LOCK
#define PRINT_NEEDS_LOCK() 1
#endif
#ifndef PRINT_PUTC
#define PRINT_PUTC(c, f) fputc(c, f)
#endif
#ifndef PRINT_WRITE
#define PRINT_WRITE(p, size, n, f) fwrite(p, size, n, f)
#endif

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
} print_hex_t;
#define print_hex(x, ...) ((print_hex_t){.n=x, __VA_ARGS__})

typedef struct {
    uint64_t n;
    bool no_prefix;
    int digits;
} print_oct_t;
#define print_oct(x, ...) ((print_oct_t){.n=x, __VA_ARGS__})

typedef struct {
    uint64_t n;
    bool no_prefix;
    int digits;
} print_bin_t;
#define print_bin(x, ...) ((print_bin_t){.n=x, __VA_ARGS__})

typedef struct {
    double n;
    int precision;
} print_num_t;
#define print_num(x, ...) ((print_num_t){.n=x, __VA_ARGS__})

typedef struct {
    const char *str;
} print_quoted_t;
#define print_quoted(s) ((print_quoted_t){s})

#if PRINT_COLOR
#define PRINT_HL_ON "\033[35m"
#define PRINT_HL_OFF "\033[m"
#else
#define PRINT_HL_ON ""
#define PRINT_HL_OFF ""
#endif
#define hl(s) PRINT_HL_ON s PRINT_HL_OFF

// Escapes that are shared by characters and quoted strings.
#define PRINT_ESCAPES(X) \
    X('\n', "n") X('\t', "t") X('\r', "r") X('\033', "e") \
    X('\v', "v") X('\a', "a") X('\b', "b") X('\\', "\\")

// Each formatter returns the number of bytes written, or -1 if a write failed.
PRINT_FN print__puts(FILE *f, const char *s) {
    size_t n = strlen(s);
    return PRINT_WRITE(s, 1, n, f) == n ? (int)n : -1;
}
PRINT_FN print__putc(FILE *f, char c) { return PRINT_PUTC((unsigned char)c, f) == EOF ? -1 : 1; }
// Integers are formatted backward into a stack buffer and written in one call.
PRINT_FN print__integer(FILE *f, unsigned long long x, bool negative) {
    char buf[sizeof(PRINT_HL_ON) + 21 + sizeof(PRINT_HL_OFF)];
    char *p = buf + sizeof(buf);
    p -= sizeof(PRINT_HL_OFF) - 1;
    memcpy(p, PRINT_HL_OFF, sizeof(PRINT_HL_OFF) - 1);
    do { *--p = (char)('0' + x % 10); x /= 10; } while (x);
    if (negative) *--p = '-';
    p -= sizeof(PRINT_HL_ON) - 1;
    memcpy(p, PRINT_HL_ON, sizeof(PRINT_HL_ON) - 1);
    size_t n = (size_t)(buf + sizeof(buf) - p);
    return PRINT_WRITE(p, 1, n, f) == n ? (int)n : -1;
}
PRINT_FN print__int(FILE *f, long long x) {
    return print__integer(f, x < 0 ? 0ULL - (unsigned long long)x : (unsigned long long)x, x < 0);
}
PRINT_FN print__uint(FILE *f, unsigned long long x) { return print__integer(f, x, false); }
// Floating-point numbers print with FLT_DIG, DBL_DIG or LDBL_DIG significant
// digits. A decimal string with that many digits survives a round trip through
// the type, so 0.1 prints as "0.1" and not as the nearest binary value.
PRINT_FN print__float(FILE *f, float x) { return fprintf(f, hl("%.*g"), FLT_DIG, (double)x); }
PRINT_FN print__double(FILE *f, double x) { return fprintf(f, hl("%.*g"), DBL_DIG, x); }
PRINT_FN print__long_double(FILE *f, long double x) { return fprintf(f, hl("%.*Lg"), LDBL_DIG, x); }
PRINT_FN print__pointer(FILE *f, const void *p) { return fprintf(f, hl("%p"), p); }
PRINT_FN print__bool(FILE *f, bool b) { return print__puts(f, b ? hl("yes") : hl("no")); }
PRINT_FN print__str(FILE *f, const char *s) { return print__puts(f, s ? s : hl("(null)")); }
PRINT_FN print__char(FILE *f, char c) {
#if PRINT_COLOR
#define ESC(e) "\033[35m'\033[34;1m\\" e "\033[0;35m'\033[m"
#else
#define ESC(e) "'\\" e "'"
#endif
#define CASE(ch, e) case ch: return print__puts(f, ESC(e));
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
PRINT_FN print__quoted(FILE *f, print_quoted_t x) {
    if (x.str == NULL)
        return print__puts(f, hl("NULL"));
#if PRINT_COLOR
#define ESC(e) "\033[34;1m\\" e "\033[0;35m"
#else
#define ESC(e) "\\" e
#endif
#define OUT(expr) do { int _r = (expr); if (_r < 0) return -1; printed += _r; } while (0)
#define CASE(ch, e) case ch: OUT(print__puts(f, ESC(e))); break;
    int printed = 0;
    OUT(print__puts(f, PRINT_COLOR ? "\033[35m\"" : "\""));
    for (const char *p = x.str; *p; p++) {
        switch (*p) {
            PRINT_ESCAPES(CASE)
            CASE('"', "\"")
            default:
                if (isprint((unsigned char)*p) || (uint8_t)*p > 0x7F)
                    OUT(print__putc(f, *p));
                else
                    OUT(fprintf(f, ESC("x%02X"), (unsigned)(uint8_t)*p));
        }
    }
    OUT(print__puts(f, PRINT_COLOR ? "\"\033[m" : "\""));
#undef CASE
#undef OUT
#undef ESC
    return printed;
}
// Hex, octal and binary share one routine. It formats backward into a stack
// buffer. `bits` is the number of bits per digit. `digits` is the minimum number
// of digits, not counting the prefix, and it can't exceed 64.
PRINT_FN print__base(FILE *f, uint64_t n, int bits, bool uppercase, const char *prefix, int digits) {
    char buf[sizeof(PRINT_HL_ON) + 2 + 64 + sizeof(PRINT_HL_OFF)];
    char *p = buf + sizeof(buf);
    p -= sizeof(PRINT_HL_OFF) - 1;
    memcpy(p, PRINT_HL_OFF, sizeof(PRINT_HL_OFF) - 1);
    const char *alphabet = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    char *digits_end = p;
    do { *--p = alphabet[n & ((1u << bits) - 1)]; n >>= bits; } while (n);
    if (digits > 64) digits = 64;
    while (digits_end - p < digits) *--p = '0';
    size_t prefix_len = strlen(prefix);
    p -= prefix_len;
    memcpy(p, prefix, prefix_len);
    p -= sizeof(PRINT_HL_ON) - 1;
    memcpy(p, PRINT_HL_ON, sizeof(PRINT_HL_ON) - 1);
    size_t len = (size_t)(buf + sizeof(buf) - p);
    return PRINT_WRITE(p, 1, len, f) == len ? (int)len : -1;
}
PRINT_FN print__hex(FILE *f, print_hex_t x) {
    return print__base(f, x.n, 4, x.uppercase, x.no_prefix ? "" : "0x", x.digits);
}
PRINT_FN print__oct(FILE *f, print_oct_t x) {
    return print__base(f, x.n, 3, false, x.no_prefix ? "" : "0", x.digits);
}
PRINT_FN print__bin(FILE *f, print_bin_t x) {
    return print__base(f, x.n, 1, false, x.no_prefix ? "" : "0b", x.digits);
}
PRINT_FN print__num(FILE *f, print_num_t x) {
    return fprintf(f, hl("%.*f"), x.precision, x.n);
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
#define print__fallback(x) print_error__unsupported_type_use_PRINT_EXTRA_TYPES
#else
#define print__fallback(x) __builtin_choose_expr(__builtin_classify_type(x) == 5, \
    print__pointer, print_error__unsupported_type_use_PRINT_EXTRA_TYPES)
#endif

#define print__fprint1(f, x) _Generic((x), \
    char*: print__str, \
    const char*: print__str, \
    char: print__char, \
    bool: print__bool, \
    signed char: print__int, \
    short: print__int, \
    int: print__int, \
    long: print__int, \
    long long: print__int, \
    unsigned char: print__uint, \
    unsigned short: print__uint, \
    unsigned int: print__uint, \
    unsigned long: print__uint, \
    unsigned long long: print__uint, \
    float: print__float, \
    double: print__double, \
    long double: print__long_double, \
    print_hex_t: print__hex, \
    print_oct_t: print__oct, \
    print_bin_t: print__bin, \
    print_num_t: print__num, \
    print_quoted_t: print__quoted, \
    void*: print__pointer, \
    const void*: print__pointer, \
    PRINT_EXTRA_TYPES \
    default: print__fallback(x))(f, x)

// The first failed write makes the total -1 and skips the remaining arguments.
PRINT_FN print__sum(int total, int written) { return written < 0 ? -1 : total + written; }
#define print__arg(x) print__n = print__n < 0 ? -1 : print__sum(print__n, print__fprint1(print__file, x))
#define print__fprint(f, ...) ({ FILE *print__file = f; int print__n = 0; bool print__locking = PRINT_NEEDS_LOCK(); if (print__locking) PRINT_LOCK(print__file); PRINT_MAP_LIST(print__arg, __VA_ARGS__); if (print__locking) PRINT_UNLOCK(print__file); print__n; })
#define fprint(f, ...) print__fprint(f, __VA_ARGS__, "\n")
#define print(...) fprint(stdout, __VA_ARGS__)
#define fprint_inline(f, ...) print__fprint(f, __VA_ARGS__)
#define print_inline(...) fprint_inline(stdout, __VA_ARGS__)

// Short names for the formatters. Define PRINT_NO_SHORT_NAMES before the
// include to use only the print_-prefixed names.
#ifndef PRINT_NO_SHORT_NAMES
#define hex(...) print_hex(__VA_ARGS__)
#define oct(...) print_oct(__VA_ARGS__)
#define bin(...) print_bin(__VA_ARGS__)
#define num_format(...) print_num(__VA_ARGS__)
#define quoted(...) print_quoted(__VA_ARGS__)
#endif
