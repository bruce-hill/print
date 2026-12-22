CFLAGS ?= -O0 -ggdb
TEST_CCS ?= gcc clang tcc

print: print.h print.c gcprint.h
	cc $(CFLAGS) print.c -lgc -o print

# Run the tests with each available compiler, with and without color.
test: test.c print.h tests/unsupported.c tests/names.c tests/threads.c
	@set -e; for cc in $(TEST_CCS); do \
	    if ! command -v $$cc >/dev/null; then echo "Skipping $$cc (not installed)."; continue; fi; \
	    for color in 0 1; do \
	        printf '%s, PRINT_COLOR=%s: ' $$cc $$color; \
	        $$cc -std=gnu11 -Wall -Wextra -DPRINT_COLOR=$$color test.c -o test-bin; \
	        ./test-bin; \
	    done; \
	    printf '%s, name clashes: ' $$cc; \
	    $$cc -std=gnu11 -Wall -Wextra tests/names.c -o test-bin; ./test-bin; echo "none."; \
	    printf '%s, threads: ' $$cc; \
	    $$cc -std=gnu11 -Wall -Wextra tests/threads.c -lpthread -o test-bin; ./test-bin; echo "no mixed lines."; \
	    printf '%s, unsupported type: ' $$cc; \
	    if $$cc -std=gnu11 -c tests/unsupported.c -o /dev/null 2>/dev/null; then \
	        echo "FAILED: the file compiled."; exit 1; \
	    else echo "rejected, as expected."; fi; \
	done
	@rm -f test-bin

# Compare print() with printf(). Use a high optimization level.
bench: bench/bench.c print.h
	cc -O2 -std=gnu11 bench/bench.c -o bench-bin
	./bench-bin
	@rm -f bench-bin

.PHONY: test bench
