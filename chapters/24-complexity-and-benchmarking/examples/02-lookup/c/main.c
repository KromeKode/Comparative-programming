// Times looking numbers up in an array and in a hash set, for each n on a line of its
// input: n numbers from the Park-Miller generator, and 1,000 lookups, half of them for
// numbers that are there. It prints how many each found on stdout, and the median time
// per lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_N = 1000000, PROBES = 1000, SAMPLES = 7 };
#define WARM_UP_NS 100000000  // 0.1 s of runs first, so that caches settle
#define SAMPLE_NS 10000000    // each sample at least 10 ms, far above the clock's resolution

// C's library has no hash table, so here is a small one: open addressing, with room for
// twice as many numbers as it holds, and 0, which is never one of them, for an empty slot.
typedef struct {
    int64_t *slots;
    size_t mask;  // the number of slots, a power of 2, less 1
    int shift;    // 64 less the bits in mask
} Set;

static size_t slot_of(const Set *set, int64_t x) {
    // Fibonacci hashing: multiply by 2^64 / phi, and take the top bits from the product.
    size_t i = (size_t)(((uint64_t)x * UINT64_C(0x9E3779B97F4A7C15)) >> set->shift);
    while (set->slots[i] != 0 && set->slots[i] != x) i = (i + 1) & set->mask;
    return i;
}

static Set set_of(const int64_t *items, int n) {
    size_t size = 2;
    int shift = 63;
    while (size < 2 * (size_t)n) size *= 2, shift--;
    Set set = {calloc(size, sizeof(int64_t)), size - 1, shift};
    if (set.slots == NULL) {
        fputs("lookup: out of memory\n", stderr);
        exit(1);
    }
    for (int i = 0; i < n; i++) set.slots[slot_of(&set, items[i])] = items[i];
    return set;
}

static bool set_has(const Set *set, int64_t x) { return set->slots[slot_of(set, x)] == x; }

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
static void numbers(int64_t *out, int n) {
    int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out[i] = state;
    }
}

typedef struct {
    const int64_t *items;
    int n;
    const Set *set;
    int64_t wanted[PROBES];  // every other one is in items, and the rest are larger
} Work;

static int count_in_array(const Work *w) {
    int found = 0;
    for (int p = 0; p < PROBES; p++) {
        for (int i = 0; i < w->n; i++) {
            if (w->items[i] == w->wanted[p]) {
                found++;
                break;
            }
        }
    }
    return found;
}

static int count_in_set(const Work *w) {
    int found = 0;
    for (int p = 0; p < PROBES; p++) found += set_has(w->set, w->wanted[p]);
    return found;
}

static int64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);  // never goes back, unlike CLOCK_REALTIME
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

// Runs run(w) and checks what it found. The empty asm statement tells the compiler that
// it may have changed any memory, so it can't work out the result once and reuse it.
static void run_once(int (*run)(const Work *), const Work *w, int expected) {
    int got = run(w);
    __asm__ volatile("" : : : "memory");
    if (got != expected) {
        fprintf(stderr, "lookup: found %d, then %d\n", expected, got);
        exit(1);
    }
}

static int compare(const void *x, const void *y) {
    double a = *(const double *)x, b = *(const double *)y;
    return (a > b) - (a < b);
}

typedef struct {
    double median_ns, spread;  // per batch, and as a fraction of the median
    int found;
} Result;

// Times run(w), which does one batch of work and returns what it found.
static Result measure(int (*run)(const Work *), const Work *w) {
    int expected = run(w);
    int64_t start = now_ns();
    while (now_ns() - start < WARM_UP_NS) run_once(run, w, expected);
    long reps = 1;
    for (;;) {  // double the runs in a sample until it takes long enough
        start = now_ns();
        for (long r = 0; r < reps; r++) run_once(run, w, expected);
        if (now_ns() - start >= SAMPLE_NS) break;
        reps *= 2;
    }
    double samples[SAMPLES];
    for (int s = 0; s < SAMPLES; s++) {
        start = now_ns();
        for (long r = 0; r < reps; r++) run_once(run, w, expected);
        samples[s] = (double)(now_ns() - start) / (double)reps;
    }
    qsort(samples, SAMPLES, sizeof *samples, compare);
    double median = samples[SAMPLES / 2];
    return (Result){median, (samples[SAMPLES - 1] - samples[0]) / 2 / median, expected};
}

static void report(int n) {
    int64_t *items = malloc((size_t)n * sizeof *items);
    Work *w = malloc(sizeof *w);
    if (items == NULL || w == NULL) {
        fputs("lookup: out of memory\n", stderr);
        exit(1);
    }
    numbers(items, n);
    Set set = set_of(items, n);
    *w = (Work){.items = items, .n = n, .set = &set};
    for (int i = 0; i < PROBES; i++) {
        w->wanted[i] = i % 2 == 0 ? items[(int64_t)i * 7919 % n] : (INT64_C(1) << 31) + i;
    }
    Result array = measure(count_in_array, w), hashed = measure(count_in_set, w);
    printf("n=%d: list found %d, set found %d\n", n, array.found, hashed.found);
    fprintf(stderr, "n=%d: list %.1f ns ±%.0f%%, set %.1f ns ±%.0f%% per lookup\n", n,
            array.median_ns / PROBES, array.spread * 100, hashed.median_ns / PROBES,
            hashed.spread * 100);
    free(set.slots);
    free(w);
    free(items);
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
            fprintf(stderr, "lookup: line %d: not a size from 1 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        report(n);
    }
    free(line);
    return status;
}
