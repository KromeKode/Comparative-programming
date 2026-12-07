// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_DAYS = 1000000 };
static const int64_t LIMIT = 1000000000;            // the largest change, either way
static const int64_t TARGET_LIMIT = 1000000000000000;  // the largest target, either way
static const int64_t MODULUS = 2147483647;          // 2^31 - 1, for Park-Miller

// A slot of the table: a running total, how many days so far have had it, and the
// first and the last of them.
typedef struct {
    int64_t total;
    int64_t count;
    int32_t first, last;
    bool used;
} Slot;

// An open-addressing hash table with a fixed number of slots, a power of two at least
// twice the number of totals it will hold, so it never fills up or needs to grow.
typedef struct {
    Slot *slots;
    int bits;  // there are 2^bits slots
} Table;

// The slot for a total: the one that has it, or the empty one where it would go. The
// totals are often close together, and their low bits would put them in neighboring
// slots, so the hash multiplies by 2^64 divided by the golden ratio, which spreads them
// out, and takes the top bits of the product. Then it looks at each slot after that one
// in turn, wrapping around at the end, which is linear probing.
static Slot *find(const Table *t, int64_t total) {
    uint64_t mask = ((uint64_t)1 << t->bits) - 1;
    uint64_t i = ((uint64_t)total * 0x9E3779B97F4A7C15u) >> (64 - t->bits);
    while (t->slots[i].used && t->slots[i].total != total) {
        i = (i + 1) & mask;
    }
    return &t->slots[i];
}

// Reads a whole number into *n, and says whether word was one: at most max_digits
// digits, with a - before them if it's below 0.
static bool whole(const char *word, size_t max_digits, int64_t *n) {
    const char *digits = word[0] == '-' ? word + 1 : word;
    size_t length = strlen(digits);
    if (length == 0 || length > max_digits || strspn(digits, "0123456789") != length) {
        return false;
    }
    *n = strtoll(word, NULL, 10);
    return true;
}

// Takes away a line's \n or \r\n, and the spaces and tabs around it.
static char *trim(char *line) {
    size_t n = strlen(line);
    while (n > 0 && strchr(" \t\r\n", line[n - 1])) {
        line[--n] = '\0';
    }
    return line + strspn(line, " \t");
}

// Adds the days that a line gives to days, and returns NULL, or the error.
static const char *add_days(char *line, int64_t *days, int *n_days) {
    static const char *expected =
        "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD";
    int64_t change;
    if (whole(line, 10, &change)) {
        if (change < -LIMIT || change > LIMIT) {
            return expected;
        }
        if (*n_days == MAX_DAYS) {
            return "more than 1000000 days";
        }
        days[(*n_days)++] = change;
        return NULL;
    }
    char *word = strtok(line, " \t");
    if (!word || strcmp(word, "random") != 0) {
        return expected;
    }
    int64_t n, seed, spread;
    char *words[3];
    for (int k = 0; k < 3; k++) {
        words[k] = strtok(NULL, " \t");
        if (!words[k] || words[k][0] == '-') {
            return expected;
        }
    }
    if (strtok(NULL, " \t") || !whole(words[0], 10, &n) || !whole(words[1], 10, &seed) ||
        !whole(words[2], 10, &spread) || n < 1 || n > MAX_DAYS || seed < 1 ||
        seed >= MODULUS || spread > LIMIT) {
        return expected;
    }
    if (*n_days + n > MAX_DAYS) {
        return "more than 1000000 days";
    }
    for (int64_t k = 0; k < n; k++) {
        seed = seed * 48271 % MODULUS;
        days[(*n_days)++] = seed % (2 * spread + 1) - spread;
    }
    return NULL;
}

static void print_stretch(const char *name, int64_t start, int64_t end) {
    if (start == 0) {
        printf("%s: none\n", name);
    } else if (start == end) {
        printf("%s: day %lld, 1 day\n", name, (long long)start);
    } else {
        printf("%s: days %lld to %lld, %lld days\n", name, (long long)start, (long long)end,
               (long long)(end - start + 1));
    }
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    int64_t target;
    if (getline(&line, &capacity, stdin) < 0 || !whole(trim(line), 16, &target) ||
        target < -TARGET_LIMIT || target > TARGET_LIMIT) {
        fprintf(stderr,
                "stretches: line 1: expected a net change from -1000000000000000 to "
                "1000000000000000\n");
        free(line);
        return 1;
    }
    int64_t *days = malloc(MAX_DAYS * sizeof *days);
    if (!days) {
        return 1;
    }
    int n_days = 0;
    long number = 1;
    while (getline(&line, &capacity, stdin) >= 0) {
        number++;
        const char *error = add_days(trim(line), days, &n_days);
        if (error) {
            fprintf(stderr, "stretches: line %ld: %s\n", number, error);
            free(line);
            free(days);
            return 1;
        }
    }
    free(line);

    // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
    // of the first j days. So a stretch that ends on day j and adds up to target starts
    // just after a day i whose total is total(j) - target. The table, keyed by total,
    // says how many days so far have had each total, and the first and the last of
    // them; day 0, before the first, has a total of 0.
    Table table = {NULL, 1};
    while (((int64_t)1 << table.bits) < 2 * ((int64_t)n_days + 1)) {
        table.bits++;
    }
    table.slots = calloc((size_t)1 << table.bits, sizeof(Slot));
    if (!table.slots) {
        free(days);
        return 1;
    }
    *find(&table, 0) = (Slot){0, 1, 0, 0, true};
    int64_t total = 0, stretches = 0;
    int64_t long_start = 0, long_end = 0, short_start = 0, short_end = 0;
    for (int j = 1; j <= n_days; j++) {
        total += days[j - 1];
        const Slot *want = find(&table, total - target);
        if (want->used) {
            stretches += want->count;
            // The longest that ends here starts after the first such day, and the
            // shortest after the last. Only a longer or shorter one replaces the one
            // found before, so of those as long, the first is kept.
            if (long_start == 0 || j - want->first > long_end - long_start + 1) {
                long_start = want->first + 1;
                long_end = j;
            }
            if (short_start == 0 || j - want->last < short_end - short_start + 1) {
                short_start = want->last + 1;
                short_end = j;
            }
        }
        Slot *here = find(&table, total);
        if (!here->used) {
            *here = (Slot){total, 0, j, j, true};
        }
        here->count++;
        here->last = j;
    }

    printf("days: %d\n", n_days);
    printf("stretches with a net change of %lld: %lld\n", (long long)target,
           (long long)stretches);
    print_stretch("longest", long_start, long_end);
    print_stretch("shortest", short_start, short_end);
    free(table.slots);
    free(days);
    return 0;
}
