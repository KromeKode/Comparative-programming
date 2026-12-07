// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one block of
// memory, so that each answer takes four lookups however big the rectangle is.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_CELLS = 1000000 };
static const long long LIMIT = 1000000000;  // the largest a cell can be, either way

// Reads the whole numbers on a line into out, up to max of them, and returns how many
// there were, which can be more than max, or -1 if a word isn't one from -LIMIT to
// LIMIT.
static long numbers(char *line, long long *out, long max) {
    long count = 0;
    for (char *word = strtok(line, " \t\r\n"); word; word = strtok(NULL, " \t\r\n")) {
        const char *digits = word[0] == '-' ? word + 1 : word;
        size_t length = strlen(digits);
        if (length == 0 || length > 10 || strspn(digits, "0123456789") != length) {
            return -1;
        }
        long long n = strtoll(word, NULL, 10);
        if (n < -LIMIT || n > LIMIT) {
            return -1;
        }
        if (count < max) {
            out[count] = n;
        }
        count++;
    }
    return count;
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    long long size[2];
    if (getline(&line, &capacity, stdin) < 0 || numbers(line, size, 2) != 2) {
        fprintf(stderr, "grid: line 1: expected ROWS COLUMNS\n");
        free(line);
        return 1;
    }
    long long rows = size[0], cols = size[1];
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        fprintf(stderr, "grid: line 1: expected 1 to %d cells\n", MAX_CELLS);
        free(line);
        return 1;
    }

    // sums[r][c] is the sum of the cells above row r and left of column c, counting
    // from 0, so row 0 and column 0 are all zeros, and no rectangle needs a special
    // case at the edge. The memory is one block, row after row, and sums is a pointer
    // to an array of cols + 1 numbers, a type whose size is only known when the program
    // runs. So C works out where sums[r][c] is, r * (cols + 1) + c numbers from the
    // start.
    long long (*sums)[cols + 1] = calloc((size_t)rows + 1, sizeof *sums);
    long long *cells = malloc((size_t)cols * sizeof *cells);
    if (!sums || !cells) {
        fprintf(stderr, "grid: out of memory\n");
        free(line);
        free(sums);
        free(cells);
        return 1;
    }
    for (long long r = 0; r < rows; r++) {
        if (getline(&line, &capacity, stdin) < 0 || numbers(line, cells, cols) != cols) {
            fprintf(stderr, "grid: line %lld: expected %lld whole number%s\n", r + 2, cols,
                    cols == 1 ? "" : "s");
            free(line);
            free(sums);
            free(cells);
            return 1;
        }
        for (long long c = 0; c < cols; c++) {
            sums[r + 1][c + 1] = cells[c] + sums[r][c + 1] + sums[r + 1][c] - sums[r][c];
        }
    }
    printf("grid: %lld rows, %lld columns\n", rows, cols);

    int status = 0;
    long long number = rows + 1;
    while (getline(&line, &capacity, stdin) >= 0) {
        number++;
        if (strspn(line, " \t\r\n") == strlen(line)) {
            continue;
        }
        long long corners[4] = {0};
        if (numbers(line, corners, 4) != 4) {
            corners[0] = 0;  // which is never inside the grid
        }
        long long r1 = corners[0], c1 = corners[1], r2 = corners[2], c2 = corners[3];
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            fprintf(stderr,
                    "grid: line %lld: expected ROW COLUMN ROW COLUMN, the top left and "
                    "bottom right corners of a rectangle in the grid\n",
                    number);
            status = 1;
            continue;
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        long long total = sums[r2][c2] - sums[r1 - 1][c2] - sums[r2][c1 - 1] + sums[r1 - 1][c1 - 1];
        printf("rows %lld to %lld, columns %lld to %lld: %lld\n", r1, r2, c1, c2, total);
    }
    free(line);
    free(sums);
    free(cells);
    return status;
}
