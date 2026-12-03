// tally: counts the words in UTF-8 text, a library with a C interface that any language
// can call. A word is a run of ASCII letters and digits and of characters from outside
// ASCII, with an apostrophe inside it, between two of those, as part of it, as in
// "don't". ASCII letters are counted as small letters, so "The" and "the" are one word.
#ifndef TALLY_H
#define TALLY_H

#include <stddef.h>
#include <stdint.h>

// A C++ compiler gives each function a name that includes its types, so that functions
// can share a name. This tells it that these are C functions, with C's plain names.
#ifdef __cplusplus
extern "C" {
#endif

// A Tally is opaque: callers have only pointers to one, and its fields are the library's
// business, so they can change without breaking a program that uses it.
typedef struct Tally Tally;

// One word and how often it came, as tally_top gives them.
typedef struct {
    const char *word;  // UTF-8, ending with '\0', owned by the Tally: valid until tally_free
    uint32_t length;   // in bytes, without the '\0'
    uint64_t count;
} TallyEntry;

enum {
    TALLY_OK = 0,
    TALLY_INVALID_UTF8 = 1,  // the text isn't UTF-8, and nothing in it was counted
    TALLY_NO_MEMORY = 2,
};

// Returns a new, empty Tally, or NULL if there's no memory for one. The caller owns it,
// and must give it to tally_free.
Tally *tally_new(void);

// Frees the Tally and its words. tally_free(NULL) does nothing.
void tally_free(Tally *tally);

// Counts the words in text, which is length bytes long and needn't end with '\0'.
// Returns TALLY_OK, or an error, and then, if error_offset isn't NULL, sets
// *error_offset to the offset of the first byte that's wrong.
int tally_add(Tally *tally, const char *text, size_t length, size_t *error_offset);

// The number of words counted, and the number of different words.
uint64_t tally_total(const Tally *tally);
size_t tally_distinct(const Tally *tally);

// Writes the most common words to entries, which has room for capacity of them, most
// common first, and words that came as often in the order of their bytes. Returns how
// many it wrote, which is the smaller of capacity and tally_distinct.
size_t tally_top(const Tally *tally, TallyEntry *entries, size_t capacity);

// A message for an error code, such as "invalid UTF-8". The string is static: the
// caller mustn't free it.
const char *tally_error(int code);

#ifdef __cplusplus
}
#endif

#endif
