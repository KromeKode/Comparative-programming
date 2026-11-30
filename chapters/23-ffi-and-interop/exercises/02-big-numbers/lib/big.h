// big: whole numbers of any size, as small C libraries such as GMP and libtommath give
// them, with an interface that any language can call. Every Big, and every string that
// big_to_string returns, belongs to the caller, who must free it, and big_live counts
// those that haven't been freed, so that a program can check that it freed them all.
#ifndef BIG_H
#define BIG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A whole number, zero or more. Opaque: only the library sees inside.
typedef struct Big Big;

enum {
    BIG_OK = 0,
    BIG_SYNTAX = 1,     // the text isn't one or more ASCII digits
    BIG_NO_MEMORY = 2,
};

// Reads length bytes of ASCII digits, which needn't end with '\0', such as "007" or
// "123456789012345678901234567890". On success, sets *result to a new Big and returns
// BIG_OK. Otherwise returns an error, and for BIG_SYNTAX, sets *error_offset to the
// offset of the first byte that isn't a digit, or to 0 if length is 0.
int big_parse(const char *text, size_t length, Big **result, size_t *error_offset);

// A new Big with the value given, or NULL if there's no memory.
Big *big_from_u64(uint64_t value);

// A new Big, a + b or a * b, or NULL if there's no memory. a and b are left as they are,
// and are still the caller's to free.
Big *big_add(const Big *a, const Big *b);
Big *big_mul(const Big *a, const Big *b);

// The number in decimal, ending with '\0', or NULL if there's no memory. The string is
// the caller's, and must be given to big_free_string, not to free.
char *big_to_string(const Big *big);
void big_free_string(char *text);

// Frees a Big. big_free(NULL) does nothing.
void big_free(Big *big);

// The number of Bigs and strings that the library has made and that haven't been freed.
size_t big_live(void);

// A message for an error code, such as "not a digit". The string is static.
const char *big_error(int code);

#ifdef __cplusplus
}
#endif

#endif
