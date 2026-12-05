// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// by adding each number to the end with strcat, and by keeping track of where the end
// is. It prints the length on stdout, and how long each way took on stderr. Each way runs
// once: a run that takes milliseconds is far above the clock's resolution, and doubling
// n shows the growth.
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_N = 1000000 };

// Makes room for at least needed bytes, doubling the buffer, so that the copies that
// growing makes add up to less than twice the final size.
static char *reserve(char *s, size_t *capacity, size_t needed) {
    if (needed <= *capacity) return s;
    while (*capacity < needed) *capacity = *capacity == 0 ? 64 : 2 * *capacity;
    char *grown = realloc(s, *capacity);
    if (grown == NULL) {
        fputs("strings: out of memory\n", stderr);
        exit(1);
    }
    return grown;
}

// strcat finds the end of s by reading it from the start, every time: the copying is
// cheap, but each append reads everything before it.
static char *by_adding(int n) {
    size_t capacity = 0, length = 0;
    char *s = reserve(NULL, &capacity, 1);
    s[0] = '\0';
    char piece[16];
    for (int i = 0; i < n; i++) {
        int size = snprintf(piece, sizeof piece, "%d,", i);
        length += (size_t)size;
        s = reserve(s, &capacity, length + 1);
        strcat(s, piece);
    }
    return s;
}

// The same, but writing each piece at the end, which it keeps track of.
static char *by_building(int n) {
    size_t capacity = 0, length = 0;
    char *s = reserve(NULL, &capacity, 1);
    s[0] = '\0';
    char piece[16];
    for (int i = 0; i < n; i++) {
        int size = snprintf(piece, sizeof piece, "%d,", i);
        s = reserve(s, &capacity, length + (size_t)size + 1);
        memcpy(s + length, piece, (size_t)size + 1);
        length += (size_t)size;
    }
    return s;
}

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);  // never goes back, unlike CLOCK_REALTIME
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}

// The line as a size, or 0 if it isn't one: only ASCII digits, as strtol would also take
// " 12" and "+5".
static int parse_size(const char *line) {
    if (*line == '\0') return 0;
    long n = 0;
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > MAX_N) return 0;
    }
    return (int)n;
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int n = parse_size(line);
        if (n == 0) {
            fprintf(stderr, "strings: line %d: not a size from 1 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        double start = now_ms();
        char *added = by_adding(n);
        double adding_ms = now_ms() - start;
        start = now_ms();
        char *built = by_building(n);
        double building_ms = now_ms() - start;
        if (strcmp(added, built) != 0) {
            fprintf(stderr, "strings: n=%d: the two ways differ\n", n);
            return 1;
        }
        printf("n=%d: %zu characters, the same both ways\n", n, strlen(added));
        fprintf(stderr, "n=%d: adding %.1f ms, building %.1f ms\n", n, adding_ms,
                building_ms);
        free(added);
        free(built);
    }
    free(line);
    return status;
}
