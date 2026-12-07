// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t BASE = 0x110000;      // one more than the largest code point
static const uint64_t PRIME = 2147483647;  // 2^31 - 1

static void *checked(void *p) {
    if (!p) {
        fprintf(stderr, "longest: out of memory\n");
        exit(1);
    }
    return p;
}

// Decodes UTF-8 into code points, and where each starts in the bytes, and returns how
// many there are, or -1 if the bytes aren't valid UTF-8: a byte that can't start a
// character, a character cut short, one written with more bytes than it needs, or a
// code point above U+10FFFF or from U+D800 to U+DFFF.
static long decode(const unsigned char *s, size_t n, uint32_t *chars, size_t *starts) {
    long count = 0;
    size_t i = 0;
    while (i < n) {
        // The first byte says how many bytes follow, and holds the code point's top
        // bits; least is the smallest code point that needs that many bytes.
        unsigned char b = s[i];
        int extra;
        uint32_t c, least;
        if (b < 0x80) {
            extra = 0;
            c = b;
            least = 0;
        } else if ((b & 0xE0) == 0xC0) {
            extra = 1;
            c = b & 0x1F;
            least = 0x80;
        } else if ((b & 0xF0) == 0xE0) {
            extra = 2;
            c = b & 0x0F;
            least = 0x800;
        } else if ((b & 0xF8) == 0xF0) {
            extra = 3;
            c = b & 0x07;
            least = 0x10000;
        } else {
            return -1;
        }
        if (n - i <= (size_t)extra) {
            return -1;
        }
        for (int k = 1; k <= extra; k++) {
            if ((s[i + k] & 0xC0) != 0x80) {
                return -1;
            }
            c = c << 6 | (s[i + k] & 0x3F);
        }
        if (c < least || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
            return -1;
        }
        starts[count] = i;
        chars[count++] = c;
        i += extra + 1;
    }
    starts[count] = n;
    return count;
}

// A slot of the table: a window's hash, where the first window with its characters
// starts, and how many windows have had them. A count of 0 is an empty slot.
typedef struct {
    uint32_t hash;
    long first, count;
} Slot;

typedef struct {
    const uint32_t *text;
    long n, length;  // the text's length, and the windows'
    Slot *slots;
    int bits;  // there are 2^bits slots, at least twice as many as windows
} Windows;

static bool same(const Windows *w, long i, long j) {
    return memcmp(w->text + i, w->text + j, (size_t)w->length * sizeof *w->text) == 0;
}

// Puts every window of the given length in the table, each in the slot of the first
// window with the same characters, and returns the start of the first window whose
// characters came before, or -1 if there was none. With stop, it returns there;
// without, it goes on, and counts them all.
static long fill(Windows *w, long length, bool stop) {
    long windows = w->n - length + 1;
    w->length = length;
    w->bits = 1;
    while ((1L << w->bits) < 2 * windows) {
        w->bits++;
    }
    size_t size = (size_t)1 << w->bits;
    memset(w->slots, 0, size * sizeof *w->slots);
    uint64_t top = 1, h = 0;
    for (long k = 0; k < length; k++) {
        top = k > 0 ? top * BASE % PRIME : 1;
        h = (h * BASE + w->text[k]) % PRIME;
    }
    long found = -1;
    for (long i = 0; i < windows; i++) {
        if (i > 0) {
            // Roll the window one character right, as example 02 rolls it one byte.
            h = (h + PRIME - w->text[i - 1] * top % PRIME) % PRIME;
            h = (h * BASE + w->text[i + length - 1]) % PRIME;
        }
        // The slot to start at: the top bits of the hash times 2^64 over the golden
        // ratio. Then linear probing: each slot after it, until the characters match or
        // a slot is empty. Windows with the same hash but other characters each get
        // their own slot, further on.
        size_t s = (size_t)((h * 0x9E3779B97F4A7C15u) >> (64 - w->bits));
        while (w->slots[s].count > 0 &&
               !(w->slots[s].hash == h && same(w, w->slots[s].first, i))) {
            s = (s + 1) & (size - 1);
        }
        if (w->slots[s].count == 0) {
            w->slots[s] = (Slot){(uint32_t)h, i, 1};
            continue;
        }
        w->slots[s].count++;
        if (found < 0) {
            found = i;
        }
        if (stop) {
            return found;
        }
    }
    return found;
}

static void print_escaped(const unsigned char *s, size_t n) {
    putchar('"');
    for (size_t i = 0; i < n; i++) {
        switch (s[i]) {
            case '\\':
                fputs("\\\\", stdout);
                break;
            case '"':
                fputs("\\\"", stdout);
                break;
            case '\n':
                fputs("\\n", stdout);
                break;
            case '\r':
                fputs("\\r", stdout);
                break;
            case '\t':
                fputs("\\t", stdout);
                break;
            default:
                putchar(s[i]);
        }
    }
    puts("\"");
}

int main(void) {
    size_t n = 0, capacity = 1 << 16;
    unsigned char *input = checked(malloc(capacity));
    size_t got;
    while ((got = fread(input + n, 1, capacity - n, stdin)) > 0) {
        n += got;
        if (n == capacity) {
            capacity *= 2;
            input = checked(realloc(input, capacity));
        }
    }
    // A \n or \r\n at the very end isn't part of the text.
    if (n > 0 && input[n - 1] == '\n') {
        n--;
        if (n > 0 && input[n - 1] == '\r') {
            n--;
        }
    }
    uint32_t *chars = checked(malloc((n + 1) * sizeof *chars));
    size_t *starts = checked(malloc((n + 1) * sizeof *starts));
    long count = decode(input, n, chars, starts);
    if (count < 0) {
        fprintf(stderr, "longest: the input isn't valid UTF-8\n");
        free(input);
        free(chars);
        free(starts);
        return 1;
    }
    printf("text: %ld %s\n", count, count == 1 ? "character" : "characters");

    // If a passage of length L comes twice, so do its first L - 1 characters, so the
    // lengths that repeat are 0 to some best. A binary search finds the best with about
    // log2(n) tests, each a pass over the text.
    Windows w = {chars, count, 0, NULL, 0};
    size_t most = 2;
    while ((long)most < 2 * count) {
        most *= 2;
    }
    w.slots = checked(malloc(most * sizeof *w.slots));
    long low = 0, high = count - 1;  // low repeats, and nothing longer than high can
    while (low < high) {
        long mid = (low + high + 1) / 2;
        if (fill(&w, mid, true) >= 0) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    if (low == 0) {
        printf("longest repeat: none\n");
    } else {
        // Fill the table with every window of the best length, and of the passages that
        // came more than once, take the one that came first.
        fill(&w, low, false);
        long first = -1, times = 0;
        for (size_t s = 0; s < ((size_t)1 << w.bits); s++) {
            if (w.slots[s].count > 1 && (first < 0 || w.slots[s].first < first)) {
                first = w.slots[s].first;
                times = w.slots[s].count;
            }
        }
        printf("longest repeat: %ld %s, %ld times, first at %ld\n", low,
               low == 1 ? "character" : "characters", times, first + 1);
        print_escaped(input + starts[first], starts[first + low] - starts[first]);
    }
    free(w.slots);
    free(input);
    free(chars);
    free(starts);
    return 0;
}
