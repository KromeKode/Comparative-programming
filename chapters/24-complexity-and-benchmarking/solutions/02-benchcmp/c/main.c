// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define MOST_RUNS 20

static const char *const UNITS[] = {"ns", "µs", "ms", "s"};

typedef struct {
    char *name;
    double times[MOST_RUNS];
    int count;
} Benchmark;

// The benchmarks in a file, in the order it first has them.
typedef struct {
    Benchmark *items;
    size_t count, room;
} Results;

static const char *after_digits(const char *p) {
    while (*p >= '0' && *p <= '9') p++;
    return p;
}

static bool is_digits(const char *field) {
    return *field != '\0' && *after_digits(field) == '\0';
}

// Digits, with or without a "." and more digits. Not strtod alone, which takes "1e3",
// "inf", "0x10", and " 5".
static bool is_number(const char *field) {
    const char *p = after_digits(field);
    if (p == field) return false;
    if (*p == '.') {
        const char *end = after_digits(p + 1);
        if (end == p + 1) return false;
        p = end;
    }
    return *p == '\0';
}

// The ns/op of a result's fields after its name, or 0 if they aren't a result.
static double time_per_op(char **fields, size_t count) {
    if (count < 3 || count % 2 == 0 || !is_digits(fields[0])) return 0;
    double time = 0;
    int times = 0;
    for (size_t i = 1; i < count; i += 2) {
        if (!is_number(fields[i])) return 0;
        if (strcmp(fields[i + 1], "ns/op") == 0) {
            time = strtod(fields[i], NULL);
            times++;
        }
    }
    return times == 1 ? time : 0;
}

// The benchmark with this name, or NULL. A linear search, which is quick for the dozens
// of benchmarks that a file has.
static Benchmark *find(const Results *results, const char *name) {
    for (size_t i = 0; i < results->count; i++) {
        if (strcmp(results->items[i].name, name) == 0) return &results->items[i];
    }
    return NULL;
}

static void forget(Results *results) {
    for (size_t i = 0; i < results->count; i++) free(results->items[i].name);
    free(results->items);
}

// Reads a file's results, or prints what's wrong and returns false.
static bool read_results(const char *path, Results *results) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "benchcmp: %s: can't read it\n", path);
        return false;
    }
    bool good = true;
    char *line = NULL;
    size_t capacity = 0;
    char **fields = NULL;
    size_t room = 0;
    ssize_t length;
    for (int number = 1; good && (length = getline(&line, &capacity, file)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        size_t count = 0;
        for (char *field = strtok(line, " \t"); field != NULL; field = strtok(NULL, " \t")) {
            if (count == room) {
                room = room == 0 ? 8 : 2 * room;
                fields = realloc(fields, room * sizeof *fields);
                if (fields == NULL) abort();
            }
            fields[count++] = field;
        }
        // Go prints a name on its own before its result when it runs with -v.
        if (count < 2 || strncmp(fields[0], "Benchmark", 9) != 0) continue;
        double time = time_per_op(fields + 1, count - 1);
        const char *name = fields[0] + 9;
        Benchmark *benchmark = find(results, name);
        if (time <= 0) {
            fprintf(stderr, "benchcmp: %s:%d: not a benchmark result\n", path, number);
            good = false;
        } else if (benchmark != NULL && benchmark->count == MOST_RUNS) {
            fprintf(stderr, "benchcmp: %s:%d: more than %d results for %s\n", path, number,
                    MOST_RUNS, name);
            good = false;
        } else {
            if (benchmark == NULL) {
                if (results->count == results->room) {
                    results->room = results->room == 0 ? 8 : 2 * results->room;
                    results->items =
                        realloc(results->items, results->room * sizeof *results->items);
                    if (results->items == NULL) abort();
                }
                benchmark = &results->items[results->count++];
                benchmark->name = strdup(name);
                benchmark->count = 0;
            }
            benchmark->times[benchmark->count++] = time;
        }
    }
    // getline gives -1 at the end of the file, and for a problem, such as a folder.
    if (good && ferror(file)) {
        fprintf(stderr, "benchcmp: %s: can't read it\n", path);
        good = false;
    }
    if (good && results->count == 0) {
        fprintf(stderr, "benchcmp: %s: no benchmark results\n", path);
        good = false;
    }
    free(fields);
    free(line);
    fclose(file);
    return good;
}

static int by_value(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double median(const Benchmark *benchmark) {
    double ordered[MOST_RUNS];
    int count = benchmark->count;
    memcpy(ordered, benchmark->times, count * sizeof *ordered);
    qsort(ordered, count, sizeof *ordered, by_value);
    if (count % 2 == 1) return ordered[count / 2];
    return (ordered[count / 2 - 1] + ordered[count / 2]) / 2;
}

// Writes ns to three significant digits, in the largest unit that it's at least 1 of.
static void duration(double ns, char *out, size_t size) {
    int exponent = (int)floor(log10(ns));
    // 100 to 999, or 1000 if it rounded up
    long long digits = llround(ns / pow(10, exponent - 2));
    if (digits == 1000) {
        digits = 100;
        exponent++;
    }
    int unit = exponent < 0 ? 0 : exponent / 3 > 3 ? 3 : exponent / 3;
    int places = 3 * unit + 2 - exponent;  // after the "."
    if (places <= 0) {
        for (int i = 0; i < -places; i++) digits *= 10;
        snprintf(out, size, "%lld%s", digits, UNITS[unit]);
    } else {
        char text[32];
        int length = snprintf(text, sizeof text, "%0*lld", places + 1, digits);
        snprintf(out, size, "%.*s.%s%s", length - places, text, text + length - places,
                 UNITS[unit]);
    }
}

static void summary(const Benchmark *benchmark, char *out, size_t size) {
    double middle = median(benchmark);
    double least = benchmark->times[0], most = benchmark->times[0];
    for (int i = 1; i < benchmark->count; i++) {
        least = fmin(least, benchmark->times[i]);
        most = fmax(most, benchmark->times[i]);
    }
    double spread = fmax(middle - least, most - middle) / middle * 100;
    char time[32];
    duration(middle, time, sizeof time);
    snprintf(out, size, "%s ± %.0f%%", time, spread);
}

// A time's rank among the sorted times, doubled so that the mean of a tie's ranks is a
// whole number. With at most 40 times, counting them one by one is quick.
static int rank(const double *together, int count, double time) {
    int below = 0, up_to = 0;  // ranks below + 1 to up_to
    for (int i = 0; i < count; i++) {
        below += together[i] < time;
        up_to += together[i] <= time;
    }
    return below + 1 + up_to;
}

// The chance of choosing older->count of all the times so that their ranks add up to at
// least as far from the middle as the older times' do, as ways over *all ways.
static uint64_t chance(const Benchmark *older, const Benchmark *newer, uint64_t *all) {
    double together[2 * MOST_RUNS];
    int count = older->count + newer->count;
    memcpy(together, older->times, older->count * sizeof *together);
    memcpy(together + older->count, newer->times, newer->count * sizeof *together);
    qsort(together, count, sizeof *together, by_value);
    int picks = older->count;
    int middle = picks * (count + 1);
    int sum = 0;
    for (int i = 0; i < picks; i++) sum += rank(together, count, older->times[i]);
    int far = abs(sum - middle);
    // ways[j * columns + s]: the ways to choose j of the times so far whose ranks add up
    // to s.
    int most = count * (count + 1), columns = most + 1;
    uint64_t *ways = calloc((size_t)(picks + 1) * columns, sizeof *ways);
    if (ways == NULL) abort();
    ways[0] = 1;
    for (int i = 0; i < count; i++) {
        int step = rank(together, count, together[i]);
        for (int chosen = picks; chosen > 0; chosen--) {
            uint64_t *row = ways + chosen * columns, *below = row - columns;
            for (int total = most; total >= step; total--) row[total] += below[total - step];
        }
    }
    uint64_t far_enough = 0;
    *all = 0;
    for (int total = 0; total <= most; total++) {
        uint64_t n = ways[picks * columns + total];
        *all += n;
        if (abs(total - middle) >= far) far_enough += n;
    }
    free(ways);
    return far_enough;
}

// A line of the table: the name, and then the old and new times, the delta, and p.
typedef struct {
    const char *name;
    char cells[4][64];
} Row;

static const char *cell(const Row *row, int column) {
    return column == 0 ? row->name : row->cells[column - 1];
}

// The number of characters in UTF-8 text, as strlen counts bytes, and µ and ± are two
// each: the bytes that don't continue a character.
static int characters(const char *text) {
    int count = 0;
    for (const char *p = text; *p != '\0'; p++) count += ((unsigned char)*p & 0xC0) != 0x80;
    return count;
}

static void compare(const Benchmark *older, const Benchmark *newer, Row *row) {
    uint64_t all;
    uint64_t ways = chance(older, newer, &all);
    if (20 * ways <= all) {  // p <= 0.05
        double was = median(older), now = median(newer);
        snprintf(row->cells[2], sizeof row->cells[2], "%+.2f%%", (now - was) / was * 100);
    } else {
        strcpy(row->cells[2], "~");
    }
    uint64_t thousandths = (2000 * ways + all) / (2 * all);  // p, rounded half up
    snprintf(row->cells[3], sizeof row->cells[3], "(p=%d.%03d n=%d+%d)",
             (int)(thousandths / 1000), (int)(thousandths % 1000), older->count,
             newer->count);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fputs("usage: benchcmp OLD NEW\n", stderr);
        return 2;
    }
    Results older = {0}, newer = {0};
    if (!read_results(argv[1], &older) || !read_results(argv[2], &newer)) {
        forget(&older);
        forget(&newer);
        return 1;
    }

    Row *rows = calloc(1 + older.count + newer.count, sizeof *rows);
    if (rows == NULL) abort();
    size_t count = 1;
    rows[0] = (Row){"name", {"old time/op", "new time/op", "delta", ""}};
    for (size_t i = 0; i < older.count; i++) {
        Row *row = &rows[count++];
        row->name = older.items[i].name;
        summary(&older.items[i], row->cells[0], sizeof row->cells[0]);
        const Benchmark *same = find(&newer, row->name);
        if (same == NULL) {
            strcpy(row->cells[1], "-");
        } else {
            summary(same, row->cells[1], sizeof row->cells[1]);
            compare(&older.items[i], same, row);
        }
    }
    for (size_t i = 0; i < newer.count; i++) {
        if (find(&older, newer.items[i].name) != NULL) continue;
        Row *row = &rows[count++];
        row->name = newer.items[i].name;
        strcpy(row->cells[0], "-");
        summary(&newer.items[i], row->cells[1], sizeof row->cells[1]);
    }
    int widths[4] = {0};
    for (size_t i = 0; i < count; i++) {
        for (int column = 0; column < 4; column++) {
            int width = characters(cell(&rows[i], column)) + 2;
            if (width > widths[column]) widths[column] = width;
        }
    }
    for (size_t i = 0; i < count; i++) {
        // The spaces after the last cell that isn't empty are left out.
        int last = 4;
        while (last > 0 && *cell(&rows[i], last) == '\0') last--;
        for (int column = 0; column <= last; column++) {
            const char *text = cell(&rows[i], column);
            int pad = column < last ? widths[column] - characters(text) : 0;
            printf("%s%*s", text, pad, "");
        }
        putchar('\n');
    }
    free(rows);
    forget(&older);
    forget(&newer);
    return 0;
}
