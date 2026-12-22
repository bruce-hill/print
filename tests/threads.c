// Threads that print to one stream must not mix their messages. Each message
// has 7 arguments, so without a lock around the whole message, another thread
// can write between two arguments.
#include "../print.h"
#include <pthread.h>
#include <string.h>

#define THREADS 4
#define LINES 20000

static FILE *out;

static void *worker(void *arg) {
    int id = (int)(intptr_t)arg;
    for (int i = 0; i < LINES; i++)
        fprint(out, "T", id, ":", i, ":", "end", id);
    return NULL;
}

int main(void) {
    out = tmpfile();
    if (!out) { perror("tmpfile"); return 1; }
    pthread_t threads[THREADS];
    for (int t = 0; t < THREADS; t++) pthread_create(&threads[t], NULL, worker, (void*)(intptr_t)t);
    for (int t = 0; t < THREADS; t++) pthread_join(threads[t], NULL);

    rewind(out);
    char line[128];
    int lines = 0, bad = 0;
    while (fgets(line, sizeof(line), out)) {
        lines++;
        int id = -1, i = -1, end = -1;
        char tail[16] = "";
        if (sscanf(line, "T%d:%d:end%d%15s", &id, &i, &end, tail) != 3 || id != end) {
            if (bad++ < 3) fprintf(stderr, "Mixed line: %s", line);
        }
    }
    if (bad || lines != THREADS * LINES) {
        fprintf(stderr, "%d mixed lines, %d of %d lines.\n", bad, lines, THREADS * LINES);
        return 1;
    }
    return 0;
}
