// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strconv"
	"strings"
)

const (
	mostValues = 1_000_000
	modulus    = 2_147_483_647 // 2^31 - 1, a prime
)

// stream gives the values that a Park-Miller generator makes from seed, each modulo m.
func stream(n, m, seed int) []int {
	values := make([]int, n)
	state := seed
	for i := range values {
		state = state * 48271 % modulus
		values[i] = state % m
	}
	return values
}

// longestRun gives where the first of the longest runs with no repeat starts and ends,
// counting from 0. Each value moves the end of a run on by one, and the start past the
// last time that value came, if that's in the run, so it takes one step for each value.
func longestRun(values []int) (int, int) {
	last := make(map[int]int)
	start, bestStart, bestEnd := 0, 0, 0
	for end, value := range values {
		if before, ok := last[value]; ok && before >= start {
			start = before + 1
		}
		last[value] = end
		if end-start > bestEnd-bestStart {
			bestStart, bestEnd = start, end
		}
	}
	return bestStart, bestEnd
}

// windows gives the fewest and the most different values in w values in a row. As the
// window moves on by one, one value comes in and one goes out, so it keeps a count of
// each.
func windows(values []int, w int) (int, int) {
	counts := make(map[int]int)
	different, fewest, most := 0, w, 0
	for i, value := range values {
		counts[value]++
		if counts[value] == 1 {
			different++
		}
		if i >= w {
			gone := values[i-w]
			counts[gone]--
			if counts[gone] == 0 {
				different--
			}
		}
		if i >= w-1 {
			fewest, most = min(fewest, different), max(most, different)
		}
	}
	return fewest, most
}

func report(n, m, w, seed int) string {
	values := stream(n, m, seed)
	start, end := longestRun(values)
	counts := make(map[int]int)
	for _, value := range values {
		counts[value]++
	}
	common := -1
	for value, count := range counts {
		if common < 0 || count > counts[common] || count == counts[common] && value < common {
			common = value
		}
	}
	times := "times"
	if counts[common] == 1 {
		times = "time"
	}
	fewest, most := windows(values, w)
	return fmt.Sprintf("n=%d m=%d w=%d seed=%d\n"+
		"  repeats: %d\n"+
		"  longest run with no repeat: %d, from %d to %d\n"+
		"  most common value: %d, %d %s\n"+
		"  different values in a window: %d to %d",
		n, m, w, seed, n-len(counts), end-start+1, start+1, end+1, common, counts[common],
		times, fewest, most)
}

// whole gives the field as a whole number, or -1: only ASCII digits, as Atoi would
// also take "+5".
func whole(field string) int {
	if field == "" || len(field) > 10 || strings.Trim(field, "0123456789") != "" {
		return -1
	}
	n, _ := strconv.Atoi(field)
	return n
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "repeats:", err)
		os.Exit(1)
	}
	out := bufio.NewWriter(os.Stdout)
	lines := strings.Split(string(data), "\n")
	if lines[len(lines)-1] == "" { // the input ended with a newline, or was empty
		lines = lines[:len(lines)-1]
	}
	status := 0
	for index, line := range lines {
		// Spaces and tabs only: strings.Fields would also split at U+00A0, a no-break
		// space.
		fields := strings.FieldsFunc(strings.TrimSuffix(line, "\r"), func(r rune) bool {
			return r == ' ' || r == '\t'
		})
		if len(fields) == 0 {
			continue
		}
		n, m, w, seed := -1, -1, -1, -1
		if len(fields) == 4 {
			n, m, w, seed = whole(fields[0]), whole(fields[1]), whole(fields[2]), whole(fields[3])
		}
		if 1 <= n && n <= mostValues && 1 <= m && m <= modulus && 1 <= w && w <= n &&
			1 <= seed && seed < modulus {
			fmt.Fprintln(out, report(n, m, w, seed))
		} else {
			fmt.Fprintf(os.Stderr, "repeats: line %d: expected N M W SEED\n", index+1)
			status = 1
		}
	}
	out.Flush() // os.Exit doesn't run deferred calls
	os.Exit(status)
}
