// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
package main

import (
	"bufio"
	"cmp"
	"fmt"
	"io"
	"os"
	"slices"
	"strings"
)

const (
	firstBuckets = 8
	shown        = 5
)

// fnv1a is the 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A
// uint32 keeps the low 32 bits of the product, which is what FNV-1a wants. The standard
// library has it too, as hash/fnv's New32a.
func fnv1a(key string) uint32 {
	h := uint32(2166136261)
	for i := 0; i < len(key); i++ { // indexing a string gives its bytes
		h = (h ^ uint32(key[i])) * 16777619
	}
	return h
}

// byteSum is a poor hash: words with the same letters, in any order, add up the same.
func byteSum(key string) uint32 {
	var h uint32
	for i := 0; i < len(key); i++ {
		h += uint32(key[i])
	}
	return h
}

type entry struct {
	key   string
	count int
	first int // where the word first appeared, to break ties
}

// chainedTable is a hash table that counts keys. Each bucket is a slice of the entries
// whose hash picks it, and the table doubles its buckets when there are more keys than
// buckets.
type chainedTable struct {
	hash    func(string) uint32
	buckets [][]*entry
	size    int
}

func newTable(hash func(string) uint32) *chainedTable {
	return &chainedTable{hash: hash, buckets: make([][]*entry, firstBuckets)}
}

// bucket returns the index of a key's bucket. The number of buckets is a power of two,
// so the hash's low bits pick one: h & (n - 1) is h % n, without a division.
func (t *chainedTable) bucket(key string) int {
	return int(t.hash(key) & uint32(len(t.buckets)-1))
}

func (t *chainedTable) add(key string, position int) {
	b := t.bucket(key)
	for _, e := range t.buckets[b] {
		if e.key == key {
			e.count++
			return
		}
	}
	t.buckets[b] = append(t.buckets[b], &entry{key, 1, position})
	t.size++
	if t.size > len(t.buckets) {
		t.grow()
	}
}

// grow moves every entry, since every key's bucket depends on how many buckets there
// are. It's O(n), but it happens each time the size doubles, so it adds O(1) to each
// add on average, as with a growing slice.
func (t *chainedTable) grow() {
	old := t.buckets
	t.buckets = make([][]*entry, 2*len(old))
	for _, chain := range old {
		for _, e := range chain {
			b := t.bucket(e.key)
			t.buckets[b] = append(t.buckets[b], e)
		}
	}
}

func (t *chainedTable) report(out io.Writer, name string) {
	used, longest, steps := 0, 0, 0
	for _, chain := range t.buckets {
		if len(chain) > 0 {
			used++
		}
		longest = max(longest, len(chain))
		// Finding the k-th key of a chain looks at k entries, so finding all the keys in
		// a chain of n takes 1 + 2 + ... + n steps.
		steps += len(chain) * (len(chain) + 1) / 2
	}
	word := "steps"
	if steps == 1 {
		word = "step"
	}
	fmt.Fprintf(out, "%s: %d buckets, %d in use, longest chain %d, %d %s to find every word\n",
		name, len(t.buckets), used, longest, steps, word)
}

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "hashtable: can't read the input")
		os.Exit(1)
	}
	// The input is UTF-8, and the tables hash the bytes of each word.
	words := strings.FieldsFunc(string(input), func(r rune) bool {
		return r == ' ' || r == '\t' || r == '\r' || r == '\n'
	})
	good, poor := newTable(fnv1a), newTable(byteSum)
	for position, word := range words {
		good.add(word, position)
		poor.add(word, position)
	}

	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	fmt.Fprintf(out, "words: %d, different: %d\n", len(words), good.size)
	var ranked []*entry
	for _, chain := range good.buckets {
		ranked = append(ranked, chain...)
	}
	// Most common first, and of words as common, the one that appeared first.
	slices.SortFunc(ranked, func(a, b *entry) int {
		return cmp.Or(cmp.Compare(b.count, a.count), cmp.Compare(a.first, b.first))
	})
	if len(ranked) > 0 {
		var shownWords []string
		for _, e := range ranked[:min(shown, len(ranked))] {
			shownWords = append(shownWords, fmt.Sprintf("%s (%d)", e.key, e.count))
		}
		fmt.Fprintf(out, "most common: %s\n", strings.Join(shownWords, ", "))
	}
	good.report(out, "FNV-1a")
	poor.report(out, "sum of bytes")
}
