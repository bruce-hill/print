# print - a simple C printing library

This project is a single-file header that defines some functions to make it easy to do formatted text
without using printf style specifiers. For example:

```c
int x = 42;
print("My number is ", x, " and that's ", hex(x), " in hex");
```

## API

```c
print(...) // print text with a trailing newline
print_inline(...) // print text without a trailing newline

fprint(file, ...) // print text to a file with a trailing newline
fprint_inline(file, ...) // print text to a file without a trailing newline
```

If you put `#define PRINT_COLOR 1` before the import, text will be printed with
terminal colors.

A call can have at most 40 arguments.

Each call holds the stream's lock until the whole message is written, so messages from
different threads don't mix. This uses `flockfile()`. On a platform without it, define
`PRINT_LOCK(f)` and `PRINT_UNLOCK(f)` before the import.

On glibc 2.32 and later, a call skips the lock while the process has only one thread.
Don't start a thread that prints to the same stream from inside an argument of `print`.
To define your own rule, define `PRINT_NEEDS_LOCK()` before the import.

## Formatters

```c
print_hex(n, .digits=4, .uppercase=true, .no_prefix=true) // 0x00FF
print_oct(n, .digits=4, .no_prefix=true) // 0010
print_bin(n, .digits=8, .no_prefix=true) // 00000101
print_num(x, .precision=2) // 3.14
print_quoted(str) // "escaped \"text\"\n"
```

The short names `hex`, `oct`, `bin`, `num_format` and `quoted` are aliases for these. If one of
them clashes with your code, put `#define PRINT_NO_SHORT_NAMES` before the import. Names that
begin with `print_` or `PRINT_` are reserved for this library. Names that begin with
`print__` are internal.

`digits` is the minimum number of digits, up to 64. It doesn't count the `0x`, `0` or `0b` prefix.
All options are optional.

Floating-point numbers print with 6 (`float`), 15 (`double`) or 18 (`long double`)
significant digits. That is `FLT_DIG`, `DBL_DIG` and `LDBL_DIG`.

Character literals like `'a'` have type `int` in C, so they print as numbers.
Cast them with `(char)'a'` to print a character.

Before C23, `true` and `false` are the integers `1` and `0`, so they print as numbers.
Values of type `bool`, like `x > 3` stored in a `bool` variable, print as `yes` or `no`.

## Custom types

Define `PRINT_EXTRA_TYPES` before the import to print your own types. Each entry is
`type: function,` and the function has the signature `int function(FILE *f, type x)`.

```c
#define PRINT_EXTRA_TYPES point_t: print_point,
#include "print.h"
```

Pointers to other types print as addresses (not on TCC). Any other unsupported type is
a compile error that names `PRINT_EXTRA_TYPES`.

## Allocating strings

Additionally, if you are using the Boehm Garbage Collector, you can use
`#include "gcprint.h"` to print to an allocated string.

```c
char *s = String(...); // return an allocated string
```
