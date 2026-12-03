#define _POSIX_C_SOURCE 200809L  // for getline, from POSIX
#include <stdio.h>
#include <stdlib.h>

#include <big.h>

static void *checked(void *p) {
    if (p == NULL) {
        fputs("bigsum: out of memory\n", stderr);
        exit(1);
    }
    return p;
}

// Prints the number, and frees the string that big_to_string made.
static void print(const char *label, const Big *big) {
    char *text = checked(big_to_string(big));
    printf("%s: %s\n", label, text);
    big_free_string(text);
}

int main(void) {
    Big *sum = checked(big_from_u64(0));
    Big *product = checked(big_from_u64(1));
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') length--;
        if (length > 0 && line[length - 1] == '\r') length--;
        if (length == 0) continue;
        Big *value;
        size_t offset;
        int code = big_parse(line, (size_t)length, &value, &offset);
        if (code == BIG_SYNTAX) {
            fprintf(stderr, "bigsum: line %ld, column %zu: %s\n", number, offset + 1,
                    big_error(code));
            status = 1;
            continue;
        }
        checked(code == BIG_OK ? value : NULL);
        // Each operation makes a new Big, so the old sum and product are freed once the
        // new ones are made.
        Big *new_sum = checked(big_add(sum, value));
        Big *new_product = checked(big_mul(product, value));
        big_free(sum);
        big_free(product);
        big_free(value);
        sum = new_sum;
        product = new_product;
    }
    free(line);
    print("sum", sum);
    print("product", product);
    big_free(sum);
    big_free(product);
    printf("live: %zu\n", big_live());
    return status;
}
