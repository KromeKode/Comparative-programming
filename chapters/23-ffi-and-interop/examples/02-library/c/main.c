// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
#define _POSIX_C_SOURCE 200809L  // for getline, from POSIX
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

// The compiler finds tally.h on its search path for headers, which CPATH adds to, and
// the linker finds libtally.so with -ltally, on the path that LIBRARY_PATH adds to.
#include <tally.h>

enum { TOP = 10 };

int main(void) {
    Tally *tally = tally_new();
    if (tally == NULL) {
        fputs("tally: out of memory\n", stderr);
        return 1;
    }
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        size_t offset;
        int error = tally_add(tally, line, (size_t)length, &offset);
        if (error == TALLY_INVALID_UTF8) {
            fprintf(stderr, "tally: line %ld, byte %zu: %s\n", number, offset + 1,
                    tally_error(error));
            status = 1;
        } else if (error != TALLY_OK) {
            fprintf(stderr, "tally: %s\n", tally_error(error));
            return 1;
        }
    }
    free(line);
    printf("words: %" PRIu64 ", different: %zu\n", tally_total(tally), tally_distinct(tally));
    // The array is the caller's, and tally_top fills it in. The words it points at are
    // the Tally's, so they're printed before the Tally is freed.
    TallyEntry top[TOP];
    size_t n = tally_top(tally, top, TOP);
    for (size_t i = 0; i < n; i++) printf("%" PRIu64 " %s\n", top[i].count, top[i].word);
    tally_free(tally);
    return status;
}
