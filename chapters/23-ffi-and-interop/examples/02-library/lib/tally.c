// tally: counts the words in UTF-8 text. See tally.h.
#include "tally.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *word;  // NULL for an empty slot
    uint32_t length;
    uint64_t hash;
    uint64_t count;
} Slot;

// A hash table with open addressing: a word goes in the first empty slot at or after
// its hash, and the table doubles when it's more than half full.
struct Tally {
    Slot *slots;
    size_t capacity;  // a power of 2
    size_t distinct;
    uint64_t total;
};

static uint64_t hash_of(const char *word, size_t length) {
    uint64_t hash = 14695981039346656037u;  // FNV-1a
    for (size_t i = 0; i < length; i++) {
        hash ^= (unsigned char)word[i];
        hash *= 1099511628211u;
    }
    return hash;
}

Tally *tally_new(void) {
    Tally *tally = malloc(sizeof *tally);
    if (tally == NULL) return NULL;
    tally->capacity = 64;
    tally->slots = calloc(tally->capacity, sizeof *tally->slots);
    if (tally->slots == NULL) {
        free(tally);
        return NULL;
    }
    tally->distinct = 0;
    tally->total = 0;
    return tally;
}

void tally_free(Tally *tally) {
    if (tally == NULL) return;
    for (size_t i = 0; i < tally->capacity; i++) free(tally->slots[i].word);
    free(tally->slots);
    free(tally);
}

// Returns the length of the UTF-8 character at text[i], or 0 if it isn't one: a lead
// byte, the right number of continuation bytes, no overlong forms, no surrogates, and
// nothing past U+10FFFF.
static size_t utf8_length(const unsigned char *text, size_t i, size_t length) {
    unsigned char c = text[i];
    if (c < 0x80) return 1;
    size_t n;
    unsigned char low = 0x80, high = 0xBF;  // the range of the second byte
    if (c >= 0xC2 && c <= 0xDF) {
        n = 2;
    } else if (c >= 0xE0 && c <= 0xEF) {
        n = 3;
        if (c == 0xE0) low = 0xA0;   // overlong
        if (c == 0xED) high = 0x9F;  // surrogates
    } else if (c >= 0xF0 && c <= 0xF4) {
        n = 4;
        if (c == 0xF0) low = 0x90;   // overlong
        if (c == 0xF4) high = 0x8F;  // past U+10FFFF
    } else {
        return 0;
    }
    if (length - i < n) return 0;
    if (text[i + 1] < low || text[i + 1] > high) return 0;
    for (size_t k = 2; k < n; k++) {
        if (text[i + k] < 0x80 || text[i + k] > 0xBF) return 0;
    }
    return n;
}

// Returns the code point of the valid UTF-8 character at text[i], which is n bytes long.
static uint32_t decode(const unsigned char *text, size_t i, size_t n) {
    static const unsigned char lead_bits[] = {0, 0x7F, 0x1F, 0x0F, 0x07};
    uint32_t c = text[i] & lead_bits[n];
    for (size_t k = 1; k < n; k++) c = (c << 6) | (text[i + k] & 0x3F);
    return c;
}

// ASCII letters and digits, and characters from outside ASCII except for the spaces and
// punctuation of U+00A0 to U+00BF, such as "«", U+2000 to U+206F, such as "—" and "’",
// and U+3000 to U+303F, such as "。".
static bool is_word_char(uint32_t c) {
    if (c < 0x80) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }
    return !((c >= 0xA0 && c <= 0xBF) || (c >= 0x2000 && c <= 0x206F) ||
             (c >= 0x3000 && c <= 0x303F));
}

static bool is_apostrophe(uint32_t c) { return c == '\'' || c == 0x2019; }

static bool grow(Tally *tally) {
    size_t capacity = tally->capacity * 2;
    Slot *slots = calloc(capacity, sizeof *slots);
    if (slots == NULL) return false;
    for (size_t i = 0; i < tally->capacity; i++) {
        Slot slot = tally->slots[i];
        if (slot.word == NULL) continue;
        size_t at = slot.hash & (capacity - 1);
        while (slots[at].word != NULL) at = (at + 1) & (capacity - 1);
        slots[at] = slot;
    }
    free(tally->slots);
    tally->slots = slots;
    tally->capacity = capacity;
    return true;
}

static int count_word(Tally *tally, const char *word, size_t length) {
    uint64_t hash = hash_of(word, length);
    size_t at = hash & (tally->capacity - 1);
    for (; tally->slots[at].word != NULL; at = (at + 1) & (tally->capacity - 1)) {
        Slot *slot = &tally->slots[at];
        if (slot->hash == hash && slot->length == length &&
            memcmp(slot->word, word, length) == 0) {
            slot->count++;
            tally->total++;
            return TALLY_OK;
        }
    }
    if (2 * (tally->distinct + 1) > tally->capacity) {
        if (!grow(tally)) return TALLY_NO_MEMORY;
        return count_word(tally, word, length);
    }
    char *copy = malloc(length + 1);
    if (copy == NULL) return TALLY_NO_MEMORY;
    memcpy(copy, word, length);
    copy[length] = '\0';
    tally->slots[at] = (Slot){copy, (uint32_t)length, hash, 1};
    tally->distinct++;
    tally->total++;
    return TALLY_OK;
}

int tally_add(Tally *tally, const char *text, size_t length, size_t *error_offset) {
    const unsigned char *bytes = (const unsigned char *)text;
    // Check it all first, so that a mistake leaves the Tally as it was.
    for (size_t i = 0; i < length;) {
        size_t n = utf8_length(bytes, i, length);
        if (n == 0) {
            if (error_offset != NULL) *error_offset = i;
            return TALLY_INVALID_UTF8;
        }
        i += n;
    }
    char *word = NULL;
    size_t capacity = 0;
    size_t start = 0, end = 0;  // the word so far, as offsets into text
    for (size_t i = 0; i <= length;) {
        size_t n = i < length ? utf8_length(bytes, i, length) : 0;
        uint32_t c = i < length ? decode(bytes, i, n) : 0;
        bool in_word = end > start;
        if (i < length && is_word_char(c)) {
            if (!in_word) start = i;
            end = i + n;
            i += n;
            continue;
        }
        // An apostrophe between two word characters is part of the word.
        if (i < length && in_word && end == i && is_apostrophe(c) && i + n < length) {
            size_t next = utf8_length(bytes, i + n, length);
            if (is_word_char(decode(bytes, i + n, next))) {
                end = i + n;
                i += n;
                continue;
            }
        }
        if (in_word) {
            size_t size = end - start;
            if (size > UINT32_MAX) size = UINT32_MAX;
            if (size > capacity) {
                char *grown = realloc(word, size);
                if (grown == NULL) {
                    free(word);
                    return TALLY_NO_MEMORY;
                }
                word = grown;
                capacity = size;
            }
            for (size_t k = 0; k < size; k++) {
                unsigned char b = bytes[start + k];
                word[k] = (char)(b >= 'A' && b <= 'Z' ? b - 'A' + 'a' : b);
            }
            int status = count_word(tally, word, size);
            if (status != TALLY_OK) {
                free(word);
                return status;
            }
            start = end = 0;
        }
        i += i < length ? n : 1;
    }
    free(word);
    return TALLY_OK;
}

uint64_t tally_total(const Tally *tally) { return tally->total; }

size_t tally_distinct(const Tally *tally) { return tally->distinct; }

static int compare_entries(const void *a, const void *b) {
    const TallyEntry *x = a, *y = b;
    if (x->count != y->count) return x->count > y->count ? -1 : 1;
    size_t n = x->length < y->length ? x->length : y->length;
    int order = memcmp(x->word, y->word, n);
    if (order != 0) return order;
    return (x->length > y->length) - (x->length < y->length);
}

size_t tally_top(const Tally *tally, TallyEntry *entries, size_t capacity) {
    if (tally->distinct == 0 || capacity == 0) return 0;
    TallyEntry *all = malloc(tally->distinct * sizeof *all);
    if (all == NULL) return 0;
    size_t n = 0;
    for (size_t i = 0; i < tally->capacity; i++) {
        const Slot *slot = &tally->slots[i];
        if (slot->word != NULL) all[n++] = (TallyEntry){slot->word, slot->length, slot->count};
    }
    qsort(all, n, sizeof *all, compare_entries);
    if (n > capacity) n = capacity;
    memcpy(entries, all, n * sizeof *entries);
    free(all);
    return n;
}

const char *tally_error(int code) {
    switch (code) {
        case TALLY_OK: return "no error";
        case TALLY_INVALID_UTF8: return "invalid UTF-8";
        case TALLY_NO_MEMORY: return "out of memory";
        default: return "unknown error";
    }
}
