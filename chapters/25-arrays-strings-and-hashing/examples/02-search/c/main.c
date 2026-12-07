// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t BASE = 256;           // one digit for each value a byte can have
static const uint64_t PRIME = 2147483647;  // 2^31 - 1, so every product fits in 64 bits

typedef struct {
    long naive;       // bytes compared by the naive search
    long windows;     // windows whose hash Rabin-Karp compared
    long hits;        // windows whose hash was the pattern's
    long false_hits;  // hits whose bytes weren't the pattern's
    long checked;     // bytes compared by Rabin-Karp, to check its hits
} Counts;

static const char *plural(long n, const char *one, const char *many) {
    return n == 1 ? one : many;
}

// Writes where pattern starts in text into found, trying each place from the left, and
// returns how many places there were.
static size_t naive(const unsigned char *text, size_t n, const unsigned char *pattern,
                    size_t m, size_t *found, Counts *counts) {
    size_t count = 0;
    for (size_t i = 0; i + m <= n; i++) {
        size_t j = 0;
        while (j < m) {
            counts->naive++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found[count++] = i;
        }
    }
    return count;
}

// The same as naive, but comparing hashes first.
static size_t rabin_karp(const unsigned char *text, size_t n, const unsigned char *pattern,
                         size_t m, size_t *found, Counts *counts) {
    if (m > n) {
        return 0;
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    uint64_t top = 1, want = 0, have = 0;
    for (size_t k = 0; k < m; k++) {
        if (k > 0) {
            top = top * BASE % PRIME;
        }
        want = (want * BASE + pattern[k]) % PRIME;
        have = (have * BASE + text[k]) % PRIME;
    }
    size_t count = 0;
    for (size_t i = 0; i + m <= n; i++) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which an unsigned number would wrap
            // around.
            have = (have + PRIME - text[i - 1] * top % PRIME) % PRIME;
            have = (have * BASE + text[i + m - 1]) % PRIME;
        }
        counts->windows++;
        if (have != want) {
            continue;
        }
        counts->hits++;
        size_t j = 0;
        while (j < m) {
            counts->checked++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found[count++] = i;
        } else {
            counts->false_hits++;
        }
    }
    return count;
}

// How many characters the first n bytes of s hold: a byte that doesn't start with the
// bits 10 starts a character.
static size_t characters(const unsigned char *s, size_t n) {
    size_t count = 0;
    for (size_t i = 0; i < n; i++) {
        count += (s[i] & 0xC0) != 0x80;
    }
    return count;
}

// Reads a line into *line, without its \n or \r\n, and returns its length, or -1 at the
// end of the input.
static ssize_t read_line(char **line, size_t *capacity) {
    ssize_t n = getline(line, capacity, stdin);
    if (n > 0 && (*line)[n - 1] == '\n') {
        n--;
    }
    if (n > 0 && (*line)[n - 1] == '\r') {
        n--;
    }
    return n;
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    ssize_t m = read_line(&line, &capacity);
    if (m <= 0) {
        fprintf(stderr, "search: line 1: expected a pattern to search for\n");
        free(line);
        return 1;
    }
    unsigned char *pattern = malloc((size_t)m);
    if (!pattern) {
        free(line);
        return 1;
    }
    memcpy(pattern, line, (size_t)m);
    size_t chars = characters(pattern, (size_t)m);
    printf("pattern: %zd %s, %zu %s\n", m, plural(m, "byte", "bytes"), chars,
           plural((long)chars, "character", "characters"));

    Counts counts = {0};
    long matches = 0, lines_with = 0, number = 0;
    ssize_t n;
    while ((n = read_line(&line, &capacity)) >= 0) {
        number++;
        // A line of n bytes has at most n places where a match can start.
        size_t *found = malloc(((size_t)n + 1) * sizeof *found);
        size_t *again = malloc(((size_t)n + 1) * sizeof *again);
        if (!found || !again) {
            fprintf(stderr, "search: out of memory\n");
            abort();
        }
        const unsigned char *text = (const unsigned char *)line;
        size_t count = naive(text, (size_t)n, pattern, (size_t)m, found, &counts);
        size_t count_again = rabin_karp(text, (size_t)n, pattern, (size_t)m, again, &counts);
        if (count != count_again || memcmp(found, again, count * sizeof *found) != 0) {
            fprintf(stderr, "search: line %ld: the two searches disagree\n", number + 1);
            abort();
        }
        if (count > 0) {
            // The column of a match is one more than the characters before it.
            printf("line %ld: at", number);
            for (size_t k = 0; k < count; k++) {
                printf("%s %zu", k > 0 ? "," : "", characters(text, found[k]) + 1);
            }
            printf("\n");
            matches += (long)count;
            lines_with++;
        }
        free(found);
        free(again);
    }

    printf("%ld %s on %ld %s\n", matches, plural(matches, "match", "matches"), lines_with,
           plural(lines_with, "line", "lines"));
    printf("naive: %ld %s compared\n", counts.naive, plural(counts.naive, "byte", "bytes"));
    printf("Rabin-Karp: %ld %s, %ld %s (%ld false), %ld %s compared\n", counts.windows,
           plural(counts.windows, "window", "windows"), counts.hits,
           plural(counts.hits, "hash hit", "hash hits"), counts.false_hits, counts.checked,
           plural(counts.checked, "byte", "bytes"));
    free(pattern);
    free(line);
    return 0;
}
