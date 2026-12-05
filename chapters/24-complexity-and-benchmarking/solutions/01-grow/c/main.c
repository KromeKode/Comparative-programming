// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define MAX 1000000

typedef enum { CPP, RUST, JAVA, PYTHON, V8, ADD } Policy;

static const char *const NAMES[] = {"c++", "rust", "java", "python", "v8"};

// The capacity that a full list of this capacity grows to when one more is pushed.
static int64_t grown(Policy policy, int64_t k, int64_t capacity) {
    int64_t needed = capacity + 1;
    switch (policy) {
        case CPP: return capacity == 0 ? 1 : 2 * capacity;  // libstdc++'s std::vector
        case RUST: return capacity == 0 ? 4 : 2 * capacity;  // Vec, of items of 8 bytes
        case JAVA: return capacity == 0 ? 10 : capacity + capacity / 2;  // ArrayList
        case PYTHON: return (needed + (needed >> 3) + 6) & ~(int64_t)3;  // list
        case V8: return needed + (needed >> 1) + 16;  // JavaScript's arrays, in V8
        case ADD: return capacity + k;
    }
    return 0;
}

// The field as a whole number from 1 to MAX, or 0: only ASCII digits, as strtol would
// also take " 12" and "+5".
static int64_t whole(const char *field) {
    int64_t n = 0;
    for (const char *p = field; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > MAX) return 0;
    }
    return n;
}

// Prints the line for one policy and n, or returns what's wrong.
static const char *describe(char **fields, int count, char *message, size_t size) {
    Policy policy = ADD;
    int64_t k = 0;
    if (count == 3 && strcmp(fields[0], "add") == 0) {
        k = whole(fields[1]);
        if (k == 0) return "K must be a whole number from 1 to 1000000";
    } else if (count == 2 && strcmp(fields[0], "add") != 0) {
        policy = CPP;
        while (policy < ADD && strcmp(fields[0], NAMES[policy]) != 0) policy++;
        if (policy == ADD) {
            snprintf(message, size, "unknown policy \"%s\"", fields[0]);
            return message;
        }
    } else {
        return "expected POLICY N, or add K N";
    }
    int64_t n = whole(fields[count - 1]);
    if (n == 0) return "N must be a whole number from 1 to 1000000";

    // It grows when a push finds it full, and then copies everything it holds.
    int64_t capacity = 0, growths = 0, copies = 0, most = 0;
    while (capacity < n) {
        copies += capacity;
        most = capacity;
        growths++;
        capacity = grown(policy, k, capacity);
    }
    int64_t hundredths = (200 * copies + n) / (2 * n);  // copies / n, rounded half up
    if (policy == ADD) {
        printf("add %lld ", (long long)k);
    } else {
        printf("%s ", NAMES[policy]);
    }
    printf("%lld: %lld %s, %lld %s (%lld.%02lld per item, at most %lld in one push), %lld "
           "unused\n",
           (long long)n, (long long)growths, growths == 1 ? "growth" : "growths",
           (long long)copies, copies == 1 ? "copy" : "copies", (long long)(hundredths / 100),
           (long long)(hundredths % 100), (long long)most, (long long)(capacity - n));
    return NULL;
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        // Fields are separated by spaces and tabs. Four is one too many for any line.
        char *fields[4];
        int count = 0;
        for (char *field = strtok(line, " \t"); field != NULL && count < 4;
             field = strtok(NULL, " \t")) {
            fields[count++] = field;
        }
        if (count == 0) continue;
        char message[256];
        const char *wrong = describe(fields, count, message, sizeof message);
        if (wrong != NULL) {
            fprintf(stderr, "grow: line %d: %s\n", number, wrong);
            status = 1;
        }
    }
    free(line);
    return status;
}
