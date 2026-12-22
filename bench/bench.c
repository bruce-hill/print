// Benchmark: print() against printf() for equivalent messages. Higher numbers
// are better.
// Build and run with `make bench`.
#define _GNU_SOURCE
#include "../print.h"
#include <string.h>
#include <time.h>

#define ITERATIONS 2000000
#define REPEATS 7

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

// The inputs are volatile so the compiler can't fold the messages at compile time.
static volatile int vi = 1234567;
static volatile long vl = -9876543210L;
static volatile double vd = 3.14159;
static volatile uint64_t vu = 0xdeadbeefcafe;
static const char *volatile vs = "world";
static const char *volatile vt = "a somewhat longer string, about fifty characters";

// Each case runs `stmt` with `f` as the FILE and `i` as the loop counter.
typedef struct {
    const char *name;
    void (*run_print)(FILE *f, int i);
    void (*run_printf)(FILE *f, int i);
} bench_t;

#define CASE(id, print_stmt, printf_stmt) \
    static void id##_print(FILE *f, int i) { (void)i; print_stmt; } \
    static void id##_printf(FILE *f, int i) { (void)i; printf_stmt; }

CASE(literal,
     fprint(f, "hello, world"),
     fprintf(f, "hello, world\n"))
CASE(one_string,
     fprint(f, "hello, ", vs),
     fprintf(f, "hello, %s\n", vs))
CASE(long_string,
     fprint(f, vt),
     fprintf(f, "%s\n", vt))
CASE(one_int,
     fprint(f, "n = ", i),
     fprintf(f, "n = %d\n", i))
CASE(three_ints,
     fprint(f, i, " ", vi, " ", i + 1),
     fprintf(f, "%d %d %d\n", i, vi, i + 1))
CASE(long_int,
     fprint(f, "n = ", vl),
     fprintf(f, "n = %ld\n", vl))
CASE(double,
     fprint(f, "x = ", vd),
     fprintf(f, "x = %.15g\n", vd))
CASE(hex,
     fprint(f, "addr ", print_hex(vu)),
     fprintf(f, "addr %#lx\n", (unsigned long)vu))
CASE(mixed,
     fprint(f, "id=", i, " name=", vs, " score=", vd, " flags=", print_hex(vu)),
     fprintf(f, "id=%d name=%s score=%.15g flags=%#lx\n", i, vs, vd, (unsigned long)vu))
CASE(many_args,
     fprint(f, "a", i, "b", i, "c", i, "d", i, "e", i, "f", i, "g", i, "h", i),
     fprintf(f, "a%db%dc%dd%de%df%dg%dh%d\n", i, i, i, i, i, i, i, i))

static const bench_t benches[] = {
    {"literal only", literal_print, literal_printf},
    {"one string", one_string_print, one_string_printf},
    {"long string", long_string_print, long_string_printf},
    {"one int", one_int_print, one_int_printf},
    {"three ints", three_ints_print, three_ints_printf},
    {"long", long_int_print, long_int_printf},
    {"double", double_print, double_printf},
    {"hex", hex_print, hex_printf},
    {"mixed (5 values)", mixed_print, mixed_printf},
    {"many args (16)", many_args_print, many_args_printf},
};

// Both functions must write the same bytes, or the comparison is meaningless.
static int same_output(const bench_t *b) {
    char *a = NULL, *c = NULL; size_t sa = 0, sc = 0;
    FILE *fa = open_memstream(&a, &sa), *fc = open_memstream(&c, &sc);
    b->run_print(fa, 42);
    b->run_printf(fc, 42);
    fclose(fa); fclose(fc);
    int same = strcmp(a, c) == 0;
    if (!same) fprintf(stderr, "Output differs for %s:\n  print:  %s  printf: %s", b->name, a, c);
    free(a); free(c);
    return same;
}

// Returns the throughput of the fastest run, in millions of calls per second.
static double best_million_calls_per_sec(void (*run)(FILE *, int), FILE *f) {
    double best = 0;
    for (int r = 0; r < REPEATS; r++) {
        double start = now_ms();
        for (int i = 0; i < ITERATIONS; i++) run(f, i);
        double elapsed_ms = now_ms() - start;
        double rate = ITERATIONS / 1e3 / elapsed_ms;
        if (rate > best) best = rate;
    }
    return best;
}

int main(void) {
    FILE *f = fopen("/dev/null", "w");
    if (!f) { perror("/dev/null"); return 1; }
    // A large buffer keeps the cost of write() out of the numbers.
    setvbuf(f, NULL, _IOFBF, 1 << 16);

    for (size_t k = 0; k < sizeof(benches) / sizeof(benches[0]); k++)
        if (!same_output(&benches[k])) return 1;

    printf("%d calls per run, best of %d runs. Higher is better.\n", ITERATIONS, REPEATS);
    printf("Throughput is in millions of calls per second (Mcalls/s).\n");
    printf("Speedup is print's throughput divided by printf's. Above 1.00x, print is faster.\n\n");
    printf("%-20s %15s %15s %9s\n", "case", "print Mcalls/s", "printf Mcalls/s", "speedup");
    for (size_t k = 0; k < sizeof(benches) / sizeof(benches[0]); k++) {
        double p = best_million_calls_per_sec(benches[k].run_print, f);
        double c = best_million_calls_per_sec(benches[k].run_printf, f);
        printf("%-20s %15.1f %15.1f %8.2fx\n", benches[k].name, p, c, p / c);
    }
    return 0;
}
