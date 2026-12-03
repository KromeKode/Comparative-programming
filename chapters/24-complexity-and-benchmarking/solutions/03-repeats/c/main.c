// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define MOST_VALUES 1000000
#define MODULUS 2147483647  // 2^31 - 1, a prime

static int by_value(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static void *allocate(size_t count, size_t size) {
    void *memory = calloc(count, size);
    if (memory == NULL) abort();
    return memory;
}

static void report(int64_t n, int64_t m, int64_t w, int64_t seed) {
    // The values that a Park-Miller generator makes from seed, each modulo m.
    int64_t *values = allocate(n, sizeof *values);
    int64_t state = seed;
    for (int64_t i = 0; i < n; i++) {
        state = state * 48271 % MODULUS;
        values[i] = state % m;
    }

    // C has no hash table, so each value is swapped for its place among the different
    // values, which sorting a copy of them and searching it finds. Then arrays, indexed
    // by those places, do what hash tables do in the other languages.
    int64_t *different = allocate(n, sizeof *different);
    memcpy(different, values, n * sizeof *values);
    qsort(different, n, sizeof *different, by_value);
    int64_t count = 0;
    for (int64_t i = 0; i < n; i++) {
        if (i == 0 || different[i] != different[i - 1]) different[count++] = different[i];
    }
    int32_t *places = allocate(n, sizeof *places);
    for (int64_t i = 0; i < n; i++) {
        int64_t *found = bsearch(&values[i], different, count, sizeof *different, by_value);
        places[i] = (int32_t)(found - different);
    }

    // The longest run with no repeat. Each value moves the end of a run on by one, and
    // the start past the last time that value came, if that's in the run, so it takes
    // one step for each value.
    int64_t *last = allocate(count, sizeof *last);
    for (int64_t i = 0; i < count; i++) last[i] = -1;
    int64_t start = 0, best_start = 0, best_end = 0;
    for (int64_t end = 0; end < n; end++) {
        if (last[places[end]] >= start) start = last[places[end]] + 1;
        last[places[end]] = end;
        if (end - start > best_end - best_start) {
            best_start = start;
            best_end = end;
        }
    }

    // The most common value: the places are in order of value, so the first with the
    // most is the smallest.
    int64_t *counts = allocate(count, sizeof *counts);
    for (int64_t i = 0; i < n; i++) counts[places[i]]++;
    int64_t common = 0;
    for (int64_t i = 1; i < count; i++) {
        if (counts[i] > counts[common]) common = i;
    }

    // The different values in w in a row. As the window moves on by one, one value
    // comes in and one goes out, so it keeps a count of each.
    int64_t *in_window = allocate(count, sizeof *in_window);
    int64_t now = 0, fewest = w, most = 0;
    for (int64_t i = 0; i < n; i++) {
        if (++in_window[places[i]] == 1) now++;
        if (i >= w && --in_window[places[i - w]] == 0) now--;
        if (i >= w - 1) {
            if (now < fewest) fewest = now;
            if (now > most) most = now;
        }
    }

    printf("n=%lld m=%lld w=%lld seed=%lld\n", (long long)n, (long long)m, (long long)w,
           (long long)seed);
    printf("  repeats: %lld\n", (long long)(n - count));
    printf("  longest run with no repeat: %lld, from %lld to %lld\n",
           (long long)(best_end - best_start + 1), (long long)best_start + 1,
           (long long)best_end + 1);
    printf("  most common value: %lld, %lld %s\n", (long long)different[common],
           (long long)counts[common], counts[common] == 1 ? "time" : "times");
    printf("  different values in a window: %lld to %lld\n", (long long)fewest,
           (long long)most);
    free(in_window);
    free(counts);
    free(last);
    free(places);
    free(different);
    free(values);
}

// The field as a whole number, or -1: only ASCII digits, at most 10, as strtoll would
// also take " 12" and "+5".
static int64_t whole(const char *field) {
    size_t length = strlen(field);
    if (length == 0 || length > 10 || strspn(field, "0123456789") != length) return -1;
    return strtoll(field, NULL, 10);
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        // Fields are separated by spaces and tabs. Five is one too many.
        int64_t numbers[5] = {0};
        int count = 0;
        for (char *field = strtok(line, " \t"); field != NULL && count < 5;
             field = strtok(NULL, " \t")) {
            numbers[count++] = whole(field);
        }
        if (count == 0) continue;
        int64_t n = numbers[0], m = numbers[1], w = numbers[2], seed = numbers[3];
        if (count == 4 && n >= 1 && n <= MOST_VALUES && m >= 1 && m <= MODULUS && w >= 1 &&
            w <= n && seed >= 1 && seed < MODULUS) {
            report(n, m, w, seed);
        } else {
            fprintf(stderr, "repeats: line %d: expected N M W SEED\n", number);
            status = 1;
        }
    }
    free(line);
    return status;
}
