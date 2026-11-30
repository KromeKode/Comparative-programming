// big: whole numbers of any size. See big.h.
#include "big.h"

#include <stdlib.h>
#include <string.h>

// The digits in base 10^9, least significant first, so that each fits in 32 bits and a
// product of two fits in 64. Zero has no limbs.
struct Big {
    uint32_t *limbs;
    size_t count;
};

enum { BASE = 1000000000, BASE_DIGITS = 9 };

static size_t live;

static Big *make(size_t count) {
    Big *big = malloc(sizeof *big);
    if (big == NULL) return NULL;
    big->limbs = calloc(count ? count : 1, sizeof *big->limbs);
    if (big->limbs == NULL) {
        free(big);
        return NULL;
    }
    big->count = count;
    live++;
    return big;
}

// Drops the zero limbs at the top, so that each number has one form.
static Big *trim(Big *big) {
    while (big->count > 0 && big->limbs[big->count - 1] == 0) big->count--;
    return big;
}

void big_free(Big *big) {
    if (big == NULL) return;
    free(big->limbs);
    free(big);
    live--;
}

int big_parse(const char *text, size_t length, Big **result, size_t *error_offset) {
    if (length == 0) {
        *error_offset = 0;
        return BIG_SYNTAX;
    }
    for (size_t i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') {
            *error_offset = i;
            return BIG_SYNTAX;
        }
    }
    Big *big = make((length + BASE_DIGITS - 1) / BASE_DIGITS);
    if (big == NULL) return BIG_NO_MEMORY;
    // Nine digits at a time, from the end.
    size_t limb = 0;
    for (size_t end = length; end > 0; limb++) {
        size_t start = end > BASE_DIGITS ? end - BASE_DIGITS : 0;
        uint32_t value = 0;
        for (size_t i = start; i < end; i++) value = value * 10 + (uint32_t)(text[i] - '0');
        big->limbs[limb] = value;
        end = start;
    }
    *result = trim(big);
    return BIG_OK;
}

Big *big_from_u64(uint64_t value) {
    Big *big = make(3);
    if (big == NULL) return NULL;
    for (size_t i = 0; i < 3; i++, value /= BASE) big->limbs[i] = (uint32_t)(value % BASE);
    return trim(big);
}

Big *big_add(const Big *a, const Big *b) {
    size_t count = (a->count > b->count ? a->count : b->count) + 1;
    Big *sum = make(count);
    if (sum == NULL) return NULL;
    uint32_t carry = 0;
    for (size_t i = 0; i < count; i++) {
        uint32_t digit = carry;
        if (i < a->count) digit += a->limbs[i];
        if (i < b->count) digit += b->limbs[i];
        carry = digit >= BASE;
        sum->limbs[i] = carry ? digit - BASE : digit;
    }
    return trim(sum);
}

Big *big_mul(const Big *a, const Big *b) {
    Big *product = make(a->count + b->count);
    if (product == NULL) return NULL;
    for (size_t i = 0; i < a->count; i++) {
        uint64_t carry = 0;
        for (size_t j = 0; j < b->count || carry > 0; j++) {
            uint64_t digit = product->limbs[i + j] + carry;
            if (j < b->count) digit += (uint64_t)a->limbs[i] * b->limbs[j];
            product->limbs[i + j] = (uint32_t)(digit % BASE);
            carry = digit / BASE;
        }
    }
    return trim(product);
}

char *big_to_string(const Big *big) {
    char *text = malloc(big->count * BASE_DIGITS + 2);
    if (text == NULL) return NULL;
    live++;
    if (big->count == 0) {
        strcpy(text, "0");
        return text;
    }
    char *out = text;
    // The top limb without leading zeros, and each of the others with all nine digits.
    for (size_t i = big->count; i-- > 0;) {
        char digits[BASE_DIGITS];
        uint32_t value = big->limbs[i];
        size_t n = 0;
        do {
            digits[n++] = (char)('0' + value % 10);
            value /= 10;
        } while (value > 0);
        if (i + 1 < big->count) {
            while (n < BASE_DIGITS) digits[n++] = '0';
        }
        while (n > 0) *out++ = digits[--n];
    }
    *out = '\0';
    return text;
}

void big_free_string(char *text) {
    if (text == NULL) return;
    free(text);
    live--;
}

size_t big_live(void) { return live; }

const char *big_error(int code) {
    switch (code) {
        case BIG_OK: return "no error";
        case BIG_SYNTAX: return "not a digit";
        case BIG_NO_MEMORY: return "out of memory";
        default: return "unknown error";
    }
}
