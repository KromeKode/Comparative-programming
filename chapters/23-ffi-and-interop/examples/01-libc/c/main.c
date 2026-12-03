// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
#define _POSIX_C_SOURCE 200809L  // for getline, from POSIX
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// qsort calls this with pointers to two elements of the array, as void *, and wants a
// number below, at, or above 0. (x > y) - (x < y) can't overflow, as x - y can.
static int compare_longs(const void *a, const void *b) {
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

int main(void) {
    long *numbers = NULL;
    size_t count = 0, capacity = 0;
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        // strtol says where it stopped in end, and sets errno to ERANGE when the number
        // doesn't fit, but never sets it to 0, so that's done first.
        char *end;
        errno = 0;
        long value = strtol(line, &end, 10);
        // A line with a '\0' in it stops strtol early, so end is checked against the
        // length that getline read, not against the first '\0'.
        if (end == line || end != line + length) {
            fprintf(stderr, "sortnums: line %ld: not a whole number\n", number);
            status = 1;
            continue;
        }
        if (errno == ERANGE) {
            fprintf(stderr, "sortnums: line %ld: out of range\n", number);
            status = 1;
            continue;
        }
        if (count == capacity) {
            capacity = capacity ? 2 * capacity : 16;
            long *grown = realloc(numbers, capacity * sizeof *numbers);
            if (grown == NULL) {
                fputs("sortnums: out of memory\n", stderr);
                return 1;
            }
            numbers = grown;
        }
        numbers[count++] = value;
    }
    free(line);
    if (count > 0) qsort(numbers, count, sizeof *numbers, compare_longs);
    for (size_t i = 0; i < count; i++) printf("%ld\n", numbers[i]);
    free(numbers);
    return status;
}
