#define _POSIX_C_SOURCE 200809L  // for getline and gmtime_r, from POSIX
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Reads "SECONDS FORMAT": an optional '-' and ASCII digits that fit in 64 bits, a space,
// and the rest of the line.
static bool parse(const char *line, size_t length, int64_t *seconds, const char **format) {
    const char *space = memchr(line, ' ', length);
    if (space == NULL) return false;
    const char *p = line;
    bool negative = *p == '-';
    if (negative) p++;
    if (p == space) return false;
    uint64_t magnitude = 0;
    for (; p < space; p++) {
        if (*p < '0' || *p > '9') return false;
        unsigned digit = (unsigned)(*p - '0');
        if (magnitude > (UINT64_MAX - digit) / 10) return false;
        magnitude = magnitude * 10 + digit;
    }
    if (magnitude > (uint64_t)INT64_MAX + negative) return false;
    *seconds = negative ? (int64_t)(0 - magnitude) : (int64_t)magnitude;
    *format = space + 1;
    return true;
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    char *buffer = NULL;
    size_t capacity = 0;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int64_t seconds;
        const char *format;
        if (!parse(line, (size_t)length, &seconds, &format)) {
            fprintf(stderr, "utctime: line %ld: expected SECONDS FORMAT\n", number);
            status = 1;
            continue;
        }
        time_t t = (time_t)seconds;
        struct tm tm;
        if (gmtime_r(&t, &tm) == NULL) {
            fprintf(stderr, "utctime: line %ld: out of range\n", number);
            status = 1;
            continue;
        }
        // strftime returns 0 both when the result doesn't fit and when it's empty, so the
        // format gets an "x" in front, which makes it never empty, and the result is
        // printed without it.
        size_t format_length = strlen(format);
        char *marked = malloc(format_length + 2);
        if (marked == NULL) return 1;
        marked[0] = 'x';
        memcpy(marked + 1, format, format_length + 1);
        size_t n;
        while ((n = capacity ? strftime(buffer, capacity, marked, &tm) : 0) == 0) {
            capacity = capacity ? 2 * capacity : 64;
            char *grown = realloc(buffer, capacity);
            if (grown == NULL) return 1;
            buffer = grown;
        }
        free(marked);
        printf("%s\n", buffer + 1);
    }
    free(buffer);
    free(line);
    return status;
}
