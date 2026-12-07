// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
)

const (
	base  = 256        // one digit for each value a byte can have
	prime = 2147483647 // 2^31 - 1, so every product fits in 64 bits
)

type counts struct {
	naive     int // bytes compared by the naive search
	windows   int // windows whose hash Rabin-Karp compared
	hits      int // windows whose hash was the pattern's
	falseHits int // hits whose bytes weren't the pattern's
	checked   int // bytes compared by Rabin-Karp, to check its hits
}

func plural(n int, one, many string) string {
	if n == 1 {
		return fmt.Sprintf("%d %s", n, one)
	}
	return fmt.Sprintf("%d %s", n, many)
}

// naive returns where pattern starts in text, trying each place from the left.
func naive(text, pattern []byte, c *counts) []int {
	var found []int
	for i := 0; i+len(pattern) <= len(text); i++ {
		j := 0
		for j < len(pattern) {
			c.naive++
			if text[i+j] != pattern[j] {
				break
			}
			j++
		}
		if j == len(pattern) {
			found = append(found, i)
		}
	}
	return found
}

// rabinKarp returns where pattern starts in text, comparing hashes first.
func rabinKarp(text, pattern []byte, c *counts) []int {
	m := len(pattern)
	if m > len(text) {
		return nil
	}
	// A window's hash is its bytes read as a number in base 256, modulo prime. top is
	// what the first byte of a window is worth: base^(m-1), modulo prime.
	var top, want, have uint64 = 1, 0, 0
	for k := range m {
		if k > 0 {
			top = top * base % prime
		}
		want = (want*base + uint64(pattern[k])) % prime
		have = (have*base + uint64(text[k])) % prime
	}
	var found []int
	for i := 0; i+m <= len(text); i++ {
		if i > 0 {
			// Roll the window one byte right: take away the byte that leaves, shift the
			// rest up a place, and add the byte that arrives. Adding prime first keeps
			// the number from going below 0, which a uint64 would wrap around.
			have = (have + prime - uint64(text[i-1])*top%prime) % prime
			have = (have*base + uint64(text[i+m-1])) % prime
		}
		c.windows++
		if have != want {
			continue
		}
		c.hits++
		j := 0
		for j < m {
			c.checked++
			if text[i+j] != pattern[j] {
				break
			}
			j++
		}
		if j == m {
			found = append(found, i)
		} else {
			c.falseHits++
		}
	}
	return found
}

// characters returns how many characters b holds: a byte that doesn't start with the
// bits 10 starts one. For valid UTF-8, utf8.RuneCount gives the same count.
func characters(b []byte) int {
	count := 0
	for _, x := range b {
		if x&0xC0 != 0x80 {
			count++
		}
	}
	return count
}

func main() {
	os.Exit(run())
}

func run() int {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "search: can't read the input")
		return 1
	}
	lines := bytes.Split(input, []byte("\n"))
	if len(lines[len(lines)-1]) == 0 {
		lines = lines[:len(lines)-1] // the input ended with a newline, or was empty
	}
	for i, line := range lines {
		lines[i] = bytes.TrimSuffix(line, []byte("\r"))
	}
	if len(lines) == 0 || len(lines[0]) == 0 {
		fmt.Fprintln(os.Stderr, "search: line 1: expected a pattern to search for")
		return 1
	}
	pattern := lines[0]
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	fmt.Fprintf(out, "pattern: %s, %s\n", plural(len(pattern), "byte", "bytes"),
		plural(characters(pattern), "character", "characters"))

	var c counts
	matches, linesWith := 0, 0
	for number, line := range lines[1:] {
		found := naive(line, pattern, &c)
		if !slices.Equal(rabinKarp(line, pattern, &c), found) {
			panic(fmt.Sprintf("line %d: the two searches disagree", number+2))
		}
		if len(found) == 0 {
			continue
		}
		// The column of a match is one more than the characters before it.
		columns := make([]string, len(found))
		for k, i := range found {
			columns[k] = strconv.Itoa(characters(line[:i]) + 1)
		}
		fmt.Fprintf(out, "line %d: at %s\n", number+1, strings.Join(columns, ", "))
		matches += len(found)
		linesWith++
	}

	fmt.Fprintf(out, "%s on %s\n", plural(matches, "match", "matches"),
		plural(linesWith, "line", "lines"))
	fmt.Fprintf(out, "naive: %s compared\n", plural(c.naive, "byte", "bytes"))
	fmt.Fprintf(out, "Rabin-Karp: %s, %s (%d false), %s compared\n",
		plural(c.windows, "window", "windows"), plural(c.hits, "hash hit", "hash hits"),
		c.falseHits, plural(c.checked, "byte", "bytes"))
	return 0
}
