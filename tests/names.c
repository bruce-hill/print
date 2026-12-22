// This file checks that print.h doesn't capture or clash with the user's names.
// It must compile and run with no output on stdout other than the expected text.
#define PRINT_NO_SHORT_NAMES
#include "../print.h"
#include <string.h>

// The short formatter names are free for the user's own use.
static int hex(int x) { return x + 1; }
static int oct = 8;
static int quoted = 3;
static int num_format = 4;

int main(void) {
    // Variables with the names that the macros used to use internally.
    int _n = 7, _printing = 9, _buf = 5;
    const char *_stream = "text";
    size_t _size = 6;

    char *out = NULL; size_t size = 0;
    FILE *f = open_memstream(&out, &size);
    fprint(f, _buf, " ", _stream, " ", (long)_size, " ", _n, " ", _printing, " ",
           hex(1), " ", oct, " ", quoted, " ", num_format, " ", print_hex(255), " ", print_oct(8),
           " ", print_num(1.0, .precision=1), " ", print_quoted("q"));
    fclose(f);
    int ok = strcmp(out, "5 text 6 7 9 2 8 3 4 0xff 010 1.0 \"q\"\n") == 0;
    if (!ok) fprintf(stderr, "names.c: got [%s]\n", out);
    free(out);
    return ok ? 0 : 1;
}
