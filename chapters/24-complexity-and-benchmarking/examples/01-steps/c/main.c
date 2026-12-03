// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_N = 100000 };  // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
static void numbers(int32_t *out, int n) {
    int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out[i] = (int32_t)state;
    }
}

static int64_t linear_search(const int32_t *a, int n, int32_t target) {
    int64_t steps = 0;
    for (int i = 0; i < n; i++) {
        steps++;
        if (a[i] == target) break;
    }
    return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
static int64_t binary_search(const int32_t *a, int n, int64_t target) {
    int64_t steps = 0;
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        steps++;
        if (a[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
static int64_t insertion_sort(int32_t *a, int n) {
    int64_t steps = 0;
    for (int i = 1; i < n; i++) {
        int32_t key = a[i];
        int j = i;
        while (j > 0) {
            steps++;
            if (a[j - 1] <= key) break;
            a[j] = a[j - 1];
            j--;
        }
        a[j] = key;
    }
    return steps;
}

// Sorts a[lo:hi] in place: sorts each half, then merges the halves through spare, which
// has room for n numbers.
static int64_t merge_sort(int32_t *a, int lo, int hi, int32_t *spare) {
    if (hi - lo < 2) return 0;
    int mid = lo + (hi - lo) / 2;
    int64_t steps = merge_sort(a, lo, mid, spare) + merge_sort(a, mid, hi, spare);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        steps++;
        spare[k++] = a[i] <= a[j] ? a[i++] : a[j++];
    }
    while (i < mid) spare[k++] = a[i++];
    while (j < hi) spare[k++] = a[j++];
    memcpy(a + lo, spare + lo, (size_t)(hi - lo) * sizeof *a);
    return steps;
}

static int compare(const void *x, const void *y) {
    int32_t a = *(const int32_t *)x, b = *(const int32_t *)y;
    return (a > b) - (a < b);
}

// Prints now / before, to two decimal places, rounded half up in whole numbers, so that
// every language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
static void print_ratio(int64_t now, int64_t before) {
    int64_t hundredths = (200 * now + before) / (2 * before);
    printf(" (x%lld.%02lld)", (long long)(hundredths / 100), (long long)(hundredths % 100));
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
    return n >= 2 ? (int)n : 0;
}

int main(void) {
    static int32_t a[MAX_N], work[MAX_N], spare[MAX_N];
    int64_t previous[4];
    int have_previous = 0, status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int n = parse_size(line);
        if (n == 0) {
            fprintf(stderr, "steps: line %d: not a size from 2 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        numbers(a, n);
        int64_t counts[4];
        counts[0] = linear_search(a, n, 0);  // 0 is never one of the numbers
        memcpy(work, a, (size_t)n * sizeof *a);
        qsort(work, (size_t)n, sizeof *work, compare);
        counts[1] = binary_search(work, n, INT64_C(1) << 31);  // larger than them all
        memcpy(work, a, (size_t)n * sizeof *a);
        counts[2] = insertion_sort(work, n);
        memcpy(work, a, (size_t)n * sizeof *a);
        counts[3] = merge_sort(work, 0, n, spare);
        const char *names[] = {"linear", "binary", "insertion", "merge"};
        printf("n=%d: ", n);
        for (int i = 0; i < 4; i++) {
            printf("%s%s %lld", i > 0 ? ", " : "", names[i], (long long)counts[i]);
            if (have_previous) print_ratio(counts[i], previous[i]);
            previous[i] = counts[i];
        }
        printf("\n");
        have_previous = 1;
    }
    free(line);
    return status;
}
