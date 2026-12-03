// Times looking numbers up in a slice and in a map, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure is a small benchmark harness: it runs the work for a while before timing it,
// times enough runs at once that the clock's resolution doesn't matter, takes several
// samples, and reports the median.
package main

import (
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
	"time"
)

const (
	maxN    = 1_000_000
	probes  = 1000
	warmUp  = 100 * time.Millisecond // runs first, so that caches settle
	sample  = 10 * time.Millisecond  // far above the clock's resolution
	samples = 7
)

// numbers gives n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
func numbers(n int) []int64 {
	out := make([]int64, n)
	state := int64(1)
	for i := range out {
		state = state * 48271 % 2147483647
		out[i] = state
	}
	return out
}

type measured struct {
	medianNs, spread float64 // per batch, and as a fraction of the median
	found            int
}

// measure times run, which does one batch of work and returns what it found, and checks
// what it found each time.
func measure(run func() int) measured {
	expected := run()
	runOnce := func() {
		if got := run(); got != expected {
			panic(fmt.Sprintf("found %d, then %d", expected, got))
		}
	}
	// time.Now has a monotonic reading as well as the wall time, and time.Since uses
	// it, so a change to the system's clock doesn't change the result.
	start := time.Now()
	for time.Since(start) < warmUp {
		runOnce()
	}
	reps := 1
	for { // double the runs in a sample until it takes long enough
		start = time.Now()
		for range reps {
			runOnce()
		}
		if time.Since(start) >= sample {
			break
		}
		reps *= 2
	}
	times := make([]float64, samples)
	for s := range times {
		start = time.Now()
		for range reps {
			runOnce()
		}
		times[s] = float64(time.Since(start).Nanoseconds()) / float64(reps)
	}
	slices.Sort(times)
	median := times[samples/2]
	return measured{median, (times[samples-1] - times[0]) / 2 / median, expected}
}

func report(n int) {
	items := numbers(n)
	itemSet := make(map[int64]struct{}, n)
	for _, x := range items {
		itemSet[x] = struct{}{}
	}
	// Every other one is in items, and the rest are larger than any of them.
	wanted := make([]int64, probes)
	for i := range wanted {
		if i%2 == 0 {
			wanted[i] = items[i*7919%n]
		} else {
			wanted[i] = 1<<31 + int64(i)
		}
	}
	inList := measure(func() int {
		found := 0
		for _, x := range wanted {
			if slices.Contains(items, x) {
				found++
			}
		}
		return found
	})
	inSet := measure(func() int {
		found := 0
		for _, x := range wanted {
			if _, ok := itemSet[x]; ok {
				found++
			}
		}
		return found
	})
	fmt.Printf("n=%d: list found %d, set found %d\n", n, inList.found, inSet.found)
	fmt.Fprintf(os.Stderr, "n=%d: list %.1f ns ±%.0f%%, set %.1f ns ±%.0f%% per lookup\n", n,
		inList.medianNs/probes, inList.spread*100, inSet.medianNs/probes, inSet.spread*100)
}

// parseSize gives the line as a size: only ASCII digits, as Atoi would also take "+5".
func parseSize(line string) (int, bool) {
	if line == "" || len(line) > 7 || strings.Trim(line, "0123456789") != "" {
		return 0, false
	}
	n, err := strconv.Atoi(line)
	return n, err == nil && n >= 1 && n <= maxN
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "lookup:", err)
		os.Exit(1)
	}
	lines := strings.Split(string(data), "\n")
	if lines[len(lines)-1] == "" { // the input ended with a newline, or was empty
		lines = lines[:len(lines)-1]
	}
	status := 0
	for index, line := range lines {
		line = strings.TrimSuffix(line, "\r")
		if line == "" {
			continue
		}
		n, ok := parseSize(line)
		if !ok {
			fmt.Fprintf(os.Stderr, "lookup: line %d: not a size from 1 to %d\n", index+1, maxN)
			status = 1
			continue
		}
		report(n)
	}
	os.Exit(status)
}
