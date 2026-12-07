// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
package main

import (
	"bufio"
	"errors"
	"fmt"
	"os"
	"strconv"
	"strings"
)

const (
	maxDays     = 1_000_000
	limit       = 1_000_000_000         // the largest change, either way
	targetLimit = 1_000_000_000_000_000 // the largest target, either way
	modulus     = 2_147_483_647         // 2^31 - 1, for Park-Miller
	expected    = "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD"
)

var errTooMany = errors.New("more than 1000000 days")

// seen is what the hash table keeps for each running total: how many days so far have
// had it, and the first and the last of them.
type seen struct {
	count       int64
	first, last int
}

// whole reads a whole number of at most maxDigits digits, with a - before them if it's
// below 0, and says whether word was one.
func whole(word string, maxDigits int) (int64, bool) {
	digits := strings.TrimPrefix(word, "-")
	if digits == "" || len(digits) > maxDigits || strings.Trim(digits, "0123456789") != "" {
		return 0, false
	}
	n, err := strconv.ParseInt(word, 10, 64)
	return n, err == nil
}

// addDays adds the days that a line gives to days.
func addDays(line string, days []int64) ([]int64, error) {
	line = strings.Trim(line, " \t")
	if change, ok := whole(line, 10); ok {
		if change < -limit || change > limit {
			return days, errors.New(expected)
		}
		if len(days) == maxDays {
			return days, errTooMany
		}
		return append(days, change), nil
	}
	words := strings.FieldsFunc(line, func(r rune) bool { return r == ' ' || r == '\t' })
	if len(words) != 4 || words[0] != "random" {
		return days, errors.New(expected)
	}
	var numbers [3]int64
	for k, word := range words[1:] {
		n, ok := whole(word, 10)
		if !ok || strings.HasPrefix(word, "-") {
			return days, errors.New(expected)
		}
		numbers[k] = n
	}
	n, seed, spread := numbers[0], numbers[1], numbers[2]
	if n < 1 || n > maxDays || seed < 1 || seed >= modulus || spread > limit {
		return days, errors.New(expected)
	}
	if len(days)+int(n) > maxDays {
		return days, errTooMany
	}
	for range n {
		seed = seed * 48271 % modulus
		days = append(days, seed%(2*spread+1)-spread)
	}
	return days, nil
}

func stretch(start, end int) string {
	switch {
	case start == 0:
		return "none"
	case start == end:
		return fmt.Sprintf("day %d, 1 day", start)
	default:
		return fmt.Sprintf("days %d to %d, %d days", start, end, end-start+1)
	}
}

func main() {
	scanner := bufio.NewScanner(os.Stdin)
	var target int64
	ok := false
	if scanner.Scan() {
		target, ok = whole(strings.Trim(scanner.Text(), " \t"), 16)
	}
	if !ok || target < -targetLimit || target > targetLimit {
		fmt.Fprintln(os.Stderr, "stretches: line 1: expected a net change from "+
			"-1000000000000000 to 1000000000000000")
		os.Exit(1)
	}
	var days []int64
	for number := 2; scanner.Scan(); number++ {
		var err error
		if days, err = addDays(scanner.Text(), days); err != nil {
			fmt.Fprintf(os.Stderr, "stretches: line %d: %v\n", number, err)
			os.Exit(1)
		}
	}

	// The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
	// of the first j days. So a stretch that ends on day j and adds up to target starts
	// just after a day i whose total is total(j) - target. The map, keyed by total, says
	// how many days so far have had each total, and the first and the last of them.
	// Day 0, before the first, has a total of 0. The size hint to make makes room for
	// every total at the start, so the map never has to grow.
	totals := make(map[int64]*seen, len(days)+1)
	totals[0] = &seen{1, 0, 0}
	var total, stretches int64
	longStart, longEnd, shortStart, shortEnd := 0, 0, 0, 0
	for j := 1; j <= len(days); j++ {
		total += days[j-1]
		if want, ok := totals[total-target]; ok {
			stretches += want.count
			// The longest that ends here starts after the first such day, and the
			// shortest after the last. Only a longer or shorter one replaces the one
			// found before, so of those as long, the first is kept.
			if longStart == 0 || j-want.first > longEnd-longStart+1 {
				longStart, longEnd = want.first+1, j
			}
			if shortStart == 0 || j-want.last < shortEnd-shortStart+1 {
				shortStart, shortEnd = want.last+1, j
			}
		}
		here, ok := totals[total]
		if !ok {
			here = &seen{0, j, j}
			totals[total] = here
		}
		here.count++
		here.last = j
	}

	fmt.Printf("days: %d\n", len(days))
	fmt.Printf("stretches with a net change of %d: %d\n", target, stretches)
	fmt.Printf("longest: %s\n", stretch(longStart, longEnd))
	fmt.Printf("shortest: %s\n", stretch(shortStart, shortEnd))
}
