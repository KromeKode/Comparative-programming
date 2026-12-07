// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
package main

import (
	"fmt"
	"io"
	"os"
	"slices"
	"strings"
	"unicode/utf8"
)

const (
	base  = 0x110000   // one more than the largest code point
	prime = 2147483647 // 2^31 - 1
)

// hashes returns the rolling hashes of every window of a given length.
func hashes(text []rune, length int) []uint32 {
	var top, h uint64 = 1, 0
	for k := range length {
		if k > 0 {
			top = top * base % prime
		}
		h = (h*base + uint64(text[k])) % prime
	}
	out := []uint32{uint32(h)}
	for i := 1; i+length <= len(text); i++ {
		// Roll the window one character right, as example 02 rolls it one byte.
		h = (h + prime - uint64(text[i-1])*top%prime) % prime
		h = (h*base + uint64(text[i+length-1])) % prime
		out = append(out, uint32(h))
	}
	return out
}

// same says whether the windows of a length at i and j have the same characters, which
// equal hashes make likely but don't promise.
func same(text []rune, length, i, j int) bool {
	return slices.Equal(text[i:i+length], text[j:j+length])
}

// repeats says whether some passage of this length comes twice.
func repeats(text []rune, length int) bool {
	seen := make(map[uint32][]int) // hash -> starts
	for i, h := range hashes(text, length) {
		for _, j := range seen[h] {
			if same(text, length, i, j) {
				return true
			}
		}
		seen[h] = append(seen[h], i)
	}
	return false
}

type passage struct{ first, count int }

// longest returns, of the passages of this length that come more than once, the one
// that comes first: where it starts, and how many times it comes.
func longest(text []rune, length int) passage {
	groups := make(map[uint32][]*passage) // hash -> the passages with that hash
	for i, h := range hashes(text, length) {
		found := false
		for _, p := range groups[h] {
			if same(text, length, i, p.first) {
				p.count++
				found = true
				break
			}
		}
		if !found {
			groups[h] = append(groups[h], &passage{i, 1})
		}
	}
	best := passage{len(text), 0}
	for _, group := range groups {
		for _, p := range group {
			if p.count > 1 && p.first < best.first {
				best = *p
			}
		}
	}
	return best
}

var escaper = strings.NewReplacer(`\`, `\\`, `"`, `\"`, "\n", `\n`, "\r", `\r`, "\t", `\t`)

func plural(n int, one, many string) string {
	if n == 1 {
		return one
	}
	return many
}

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "longest: can't read the input")
		os.Exit(1)
	}
	// Converting bytes to runes turns each bad byte into U+FFFD without a word, so
	// utf8.Valid checks them first.
	if !utf8.Valid(input) {
		fmt.Fprintln(os.Stderr, "longest: the input isn't valid UTF-8")
		os.Exit(1)
	}
	// A \n or \r\n at the very end isn't part of the text.
	text := string(input)
	if strings.HasSuffix(text, "\n") {
		text = strings.TrimSuffix(strings.TrimSuffix(text, "\n"), "\r")
	}
	chars := []rune(text)
	n := len(chars)
	fmt.Printf("text: %d %s\n", n, plural(n, "character", "characters"))

	// If a passage of length L comes twice, so do its first L - 1 characters, so the
	// lengths that repeat are 0 to some best. A binary search finds the best with about
	// log2(n) tests, each a pass over the text.
	low, high := 0, max(n-1, 0) // low repeats, and nothing longer than high can
	for low < high {
		mid := (low + high + 1) / 2
		if repeats(chars, mid) {
			low = mid
		} else {
			high = mid - 1
		}
	}
	if low == 0 {
		fmt.Println("longest repeat: none")
		return
	}
	best := longest(chars, low)
	fmt.Printf("longest repeat: %d %s, %d times, first at %d\n", low,
		plural(low, "character", "characters"), best.count, best.first+1)
	fmt.Printf("\"%s\"\n", escaper.Replace(string(chars[best.first:best.first+low])))
}
