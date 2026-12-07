// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIRST_CAPACITY = 8, MOST_WORDS = 4 };
static const char EXPECTED[] = "expected set KEY VALUE, get KEY, del KEY, stats, or dump";

static void *checked(void *p) {
    if (!p) {
        fprintf(stderr, "table: out of memory\n");
        exit(1);
    }
    return p;
}

// A run of bytes that isn't a C string: it has a length, and no '\0' at the end, so it
// can point into the input, and a key could even hold a '\0'.
typedef struct {
    const char *bytes;
    size_t length;
} Text;

static bool same(Text a, Text b) {
    return a.length == b.length && memcmp(a.bytes, b.bytes, a.length) == 0;
}

static bool is(Text word, const char *s) {
    return same(word, (Text){s, strlen(s)});
}

static void print(Text t) {
    fwrite(t.bytes, 1, t.length, stdout);
}

// A copy of a run of bytes, for the table to keep after the input it came from.
static Text copy(Text t) {
    char *bytes = checked(malloc(t.length > 0 ? t.length : 1));
    memcpy(bytes, t.bytes, t.length);
    return (Text){bytes, t.length};
}

typedef enum { EMPTY, FULL, TOMBSTONE } State;  // a tombstone is what a deleted key leaves

typedef struct {
    State state;
    Text key, value;  // copies the slot owns, when it's FULL
} Slot;

typedef struct {
    Slot *slots;
    size_t capacity;
    size_t size;  // how many keys are set
    size_t tombstones;
} Table;

// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. Unsigned arithmetic
// in C wraps around, so a uint32_t keeps the low 32 bits of each product.
static uint32_t fnv1a(Text key) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < key.length; i++) {
        h = (h ^ (unsigned char)key.bytes[i]) * 16777619u;
    }
    return h;
}

// The slot to look in first. The capacity is a power of two, so the hash's low bits
// pick it.
static size_t start(const Table *t, Text key) {
    return fnv1a(key) & (t->capacity - 1);
}

// Looks at the slots from the key's start, one after another, around to slot 0 after
// the last, until the key or an empty slot. Returns where it stopped, and sets *first
// to the first tombstone on the way, or to the capacity if there was none.
static size_t find(const Table *t, Text key, size_t *first) {
    size_t s = start(t, key);
    *first = t->capacity;
    while (t->slots[s].state != EMPTY) {
        if (t->slots[s].state == TOMBSTONE) {
            if (*first == t->capacity) {
                *first = s;
            }
        } else if (same(t->slots[s].key, key)) {
            break;
        }
        s = (s + 1) & (t->capacity - 1);
    }
    return s;
}

// Puts every key in a new array of slots, in the order of the old slots, and leaves the
// tombstones behind.
static void rebuild(Table *t, size_t capacity) {
    Slot *old = t->slots;
    size_t old_capacity = t->capacity;
    t->slots = checked(calloc(capacity, sizeof *t->slots));  // all EMPTY, which is 0
    t->capacity = capacity;
    t->tombstones = 0;
    for (size_t i = 0; i < old_capacity; i++) {
        if (old[i].state == FULL) {
            size_t s = start(t, old[i].key);
            while (t->slots[s].state != EMPTY) {
                s = (s + 1) & (capacity - 1);
            }
            t->slots[s] = old[i];
        }
    }
    free(old);
}

static void set(Table *t, Text key, Text value) {
    size_t first;
    size_t s = find(t, key, &first);
    if (t->slots[s].state == FULL) {  // the key is set: change its value where it is
        free((char *)t->slots[s].value.bytes);
        t->slots[s].value = copy(value);
        return;
    }
    t->size++;
    if (first < t->capacity) {  // take the first tombstone on the way
        t->slots[first] = (Slot){FULL, copy(key), copy(value)};
        t->tombstones--;
        return;
    }
    t->slots[s] = (Slot){FULL, copy(key), copy(value)};
    // Tombstones count: a table full of them has no empty slot to stop a search.
    if ((t->size + t->tombstones) * 4 > t->capacity * 3) {
        rebuild(t, t->size * 2 > t->capacity ? t->capacity * 2 : t->capacity);
    }
}

static const Slot *get(const Table *t, Text key) {
    size_t first;
    const Slot *slot = &t->slots[find(t, key, &first)];
    return slot->state == FULL ? slot : NULL;
}

static bool del(Table *t, Text key) {
    size_t first;
    Slot *slot = &t->slots[find(t, key, &first)];
    if (slot->state != FULL) {
        return false;
    }
    free((char *)slot->key.bytes);
    free((char *)slot->value.bytes);
    *slot = (Slot){.state = TOMBSTONE};  // an empty slot would cut off the keys after it
    t->size--;
    t->tombstones++;
    return true;
}

// How many slots a get looks at for the key furthest from its start.
static size_t longest_probe(const Table *t) {
    size_t longest = 0;
    for (size_t s = 0; s < t->capacity; s++) {
        if (t->slots[s].state == FULL) {
            size_t probe = ((s - start(t, t->slots[s].key)) & (t->capacity - 1)) + 1;
            longest = probe > longest ? probe : longest;
        }
    }
    return longest;
}

static void print_slot(size_t s, const Slot *slot) {
    if (slot->state == FULL) {
        printf("%zu: ", s);
        print(slot->key);
        fputs(" = ", stdout);
        print(slot->value);
        putchar('\n');
    } else if (slot->state == TOMBSTONE) {
        printf("%zu: (tombstone)\n", s);
    }
}

// Splits a line into words at spaces and tabs, and returns how many there were, up to
// MOST_WORDS, which is one more than a command can have.
static int split(Text line, Text words[MOST_WORDS]) {
    int count = 0;
    size_t i = 0;
    while (count < MOST_WORDS) {
        while (i < line.length && (line.bytes[i] == ' ' || line.bytes[i] == '\t')) {
            i++;
        }
        if (i == line.length) {
            break;
        }
        size_t from = i;
        while (i < line.length && line.bytes[i] != ' ' && line.bytes[i] != '\t') {
            i++;
        }
        words[count++] = (Text){line.bytes + from, i - from};
    }
    return count;
}

int main(void) {
    size_t length = 0, capacity = 1 << 16;
    char *input = checked(malloc(capacity));
    size_t got;
    while ((got = fread(input + length, 1, capacity - length, stdin)) > 0) {
        length += got;
        if (length == capacity) {
            capacity *= 2;
            input = checked(realloc(input, capacity));
        }
    }
    Table t = {checked(calloc(FIRST_CAPACITY, sizeof(Slot))), FIRST_CAPACITY, 0, 0};
    int status = 0;
    size_t at = 0;
    for (long number = 1; at < length; number++) {
        const char *end = memchr(input + at, '\n', length - at);
        size_t stop = end ? (size_t)(end - input) : length;
        Text line = {input + at, stop - at};
        at = stop + 1;
        if (line.length > 0 && line.bytes[line.length - 1] == '\r') {
            line.length--;
        }
        Text w[MOST_WORDS];
        int n = split(line, w);
        if (n == 0) {
            continue;  // a blank line
        } else if (n == 3 && is(w[0], "set")) {
            set(&t, w[1], w[2]);
        } else if (n == 2 && is(w[0], "get")) {
            const Slot *slot = get(&t, w[1]);
            print(w[1]);
            if (slot) {
                fputs(" = ", stdout);
                print(slot->value);
                putchar('\n');
            } else {
                fputs(" is not set\n", stdout);
            }
        } else if (n == 2 && is(w[0], "del")) {
            if (!del(&t, w[1])) {
                print(w[1]);
                fputs(" is not set\n", stdout);
            }
        } else if (n == 1 && is(w[0], "stats")) {
            printf("size %zu, capacity %zu, tombstones %zu, longest probe %zu\n", t.size,
                   t.capacity, t.tombstones, longest_probe(&t));
        } else if (n == 1 && is(w[0], "dump")) {
            for (size_t s = 0; s < t.capacity; s++) {
                print_slot(s, &t.slots[s]);
            }
        } else {
            fprintf(stderr, "table: line %ld: %s\n", number, EXPECTED);
            status = 1;
        }
    }
    for (size_t s = 0; s < t.capacity; s++) {
        if (t.slots[s].state == FULL) {
            free((char *)t.slots[s].key.bytes);
            free((char *)t.slots[s].value.bytes);
        }
    }
    free(t.slots);
    free(input);
    return status;
}
