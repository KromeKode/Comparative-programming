// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIRST_BUCKETS = 8, SHOWN = 5 };

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A uint32_t
// keeps the low 32 bits of the product, which is what FNV-1a wants.
static uint32_t fnv1a(const unsigned char *key, size_t length) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < length; i++) {
        h = (h ^ key[i]) * 16777619u;
    }
    return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
static uint32_t byte_sum(const unsigned char *key, size_t length) {
    uint32_t h = 0;
    for (size_t i = 0; i < length; i++) {
        h += key[i];
    }
    return h;
}

// An entry is a node of a linked list, the chain of its bucket. Its key points into the
// input, which outlives the tables, so nothing is copied.
typedef struct Entry {
    const unsigned char *key;
    size_t length;
    long count;
    long first;  // where the word first appeared, to break ties
    struct Entry *next;
} Entry;

typedef struct {
    uint32_t (*hash)(const unsigned char *, size_t);
    Entry **buckets;  // each one the first entry of its chain, or NULL
    size_t n;         // how many buckets, always a power of two
    size_t size;      // how many keys
} Table;

static void *checked(void *p) {
    if (!p) {
        fprintf(stderr, "hashtable: out of memory\n");
        exit(1);
    }
    return p;
}

static Table table_new(uint32_t (*hash)(const unsigned char *, size_t)) {
    Table t = {hash, checked(calloc(FIRST_BUCKETS, sizeof(Entry *))), FIRST_BUCKETS, 0};
    return t;
}

// The bucket for a key. n is a power of two, so the hash's low bits pick one:
// h & (n - 1) is h % n, without a division.
static Entry **bucket(Table *t, const unsigned char *key, size_t length) {
    return &t->buckets[t->hash(key, length) & (t->n - 1)];
}

// Every key's bucket depends on how many buckets there are, so every entry moves. In C
// that's relinking the nodes, with no copying. It's O(n), but it happens each time the
// size doubles, so it adds O(1) to each add on average, as with a growing array.
static void grow(Table *t) {
    Entry **old = t->buckets;
    size_t old_n = t->n;
    t->n *= 2;
    t->buckets = checked(calloc(t->n, sizeof(Entry *)));
    for (size_t i = 0; i < old_n; i++) {
        Entry *e = old[i];
        while (e) {
            Entry *next = e->next;
            Entry **head = bucket(t, e->key, e->length);
            e->next = *head;
            *head = e;
            e = next;
        }
    }
    free(old);
}

static void add(Table *t, const unsigned char *key, size_t length, long position) {
    Entry **head = bucket(t, key, length);
    for (Entry *e = *head; e; e = e->next) {
        if (e->length == length && memcmp(e->key, key, length) == 0) {
            e->count++;
            return;
        }
    }
    Entry *e = checked(malloc(sizeof *e));
    *e = (Entry){key, length, 1, position, *head};
    *head = e;
    if (++t->size > t->n) {
        grow(t);
    }
}

static void report(const char *name, const Table *t) {
    size_t used = 0, longest = 0, steps = 0;
    for (size_t i = 0; i < t->n; i++) {
        size_t length = 0;
        for (const Entry *e = t->buckets[i]; e; e = e->next) {
            length++;
        }
        used += length > 0;
        longest = length > longest ? length : longest;
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        steps += length * (length + 1) / 2;
    }
    printf("%s: %zu buckets, %zu in use, longest chain %zu, %zu %s to find every word\n",
           name, t->n, used, longest, steps, steps == 1 ? "step" : "steps");
}

static void table_free(Table *t) {
    for (size_t i = 0; i < t->n; i++) {
        Entry *e = t->buckets[i];
        while (e) {
            Entry *next = e->next;
            free(e);
            e = next;
        }
    }
    free(t->buckets);
}

// Most common first, and of words as common, the one that appeared first.
static int by_rank(const void *a, const void *b) {
    const Entry *x = *(const Entry *const *)a, *y = *(const Entry *const *)b;
    if (x->count != y->count) {
        return x->count > y->count ? -1 : 1;
    }
    return (x->first > y->first) - (x->first < y->first);
}

int main(void) {
    // Read all the input, which is UTF-8; the tables hash the bytes of each word.
    size_t length = 0, capacity = 1 << 16;
    unsigned char *input = checked(malloc(capacity));
    size_t got;
    while ((got = fread(input + length, 1, capacity - length, stdin)) > 0) {
        length += got;
        if (length == capacity) {
            capacity *= 2;
            input = checked(realloc(input, capacity));
        }
    }

    Table good = table_new(fnv1a), poor = table_new(byte_sum);
    long words = 0;
    const char *spaces = " \t\r\n";
    for (size_t i = 0; i < length;) {
        if (memchr(spaces, input[i], 4)) {
            i++;
            continue;
        }
        size_t start = i;
        while (i < length && !memchr(spaces, input[i], 4)) {
            i++;
        }
        add(&good, input + start, i - start, words);
        add(&poor, input + start, i - start, words);
        words++;
    }

    printf("words: %ld, different: %zu\n", words, good.size);
    if (good.size > 0) {
        Entry **ranked = checked(malloc(good.size * sizeof *ranked));
        size_t k = 0;
        for (size_t i = 0; i < good.n; i++) {
            for (Entry *e = good.buckets[i]; e; e = e->next) {
                ranked[k++] = e;
            }
        }
        qsort(ranked, good.size, sizeof *ranked, by_rank);
        printf("most common:");
        for (size_t i = 0; i < good.size && i < SHOWN; i++) {
            printf("%s %.*s (%ld)", i > 0 ? "," : "", (int)ranked[i]->length,
                   (const char *)ranked[i]->key, ranked[i]->count);
        }
        printf("\n");
        free(ranked);
    }
    report("FNV-1a", &good);
    report("sum of bytes", &poor);
    table_free(&good);
    table_free(&poor);
    free(input);
    return 0;
}
