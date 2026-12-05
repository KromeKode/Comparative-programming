// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
package main

import (
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
)

const maxN = 100_000 // insertion sort takes 2.5 billion comparisons at this size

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

func linearSearch(a []int64, target int64) int64 {
	steps := int64(0)
	for _, x := range a {
		steps++
		if x == target {
			break
		}
	}
	return steps
}

// binarySearch finds where target would go in a, which must be sorted, halving the
// range each step.
func binarySearch(a []int64, target int64) int64 {
	steps := int64(0)
	lo, hi := 0, len(a)
	for lo < hi {
		mid := lo + (hi-lo)/2
		steps++
		if a[mid] < target {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	return steps
}

// insertionSort sorts a in place. Each number moves left past every larger one before
// it.
func insertionSort(a []int64) int64 {
	steps := int64(0)
	for i := 1; i < len(a); i++ {
		key := a[i]
		j := i
		for j > 0 {
			steps++
			if a[j-1] <= key {
				break
			}
			a[j] = a[j-1]
			j--
		}
		a[j] = key
	}
	return steps
}

// mergeSort sorts a in place: it sorts each half, then merges the halves.
func mergeSort(a []int64) int64 {
	if len(a) < 2 {
		return 0
	}
	mid := len(a) / 2
	left, right := slices.Clone(a[:mid]), slices.Clone(a[mid:])
	steps := mergeSort(left) + mergeSort(right)
	i, j := 0, 0
	for i < len(left) && j < len(right) {
		steps++
		if left[i] <= right[j] {
			a[i+j] = left[i]
			i++
		} else {
			a[i+j] = right[j]
			j++
		}
	}
	if i < len(left) {
		copy(a[i+j:], left[i:])
	} else {
		copy(a[i+j:], right[j:])
	}
	return steps
}

// ratio gives now / before, to two decimal places, rounded half up in whole numbers, so
// that every language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
func ratio(now, before int64) string {
	hundredths := (200*now + before) / (2 * before)
	return fmt.Sprintf("x%d.%02d", hundredths/100, hundredths%100)
}

// parseSize gives the line as a size: only ASCII digits, as Atoi would also take "+5".
func parseSize(line string) (int, bool) {
	if line == "" || len(line) > 6 || strings.Trim(line, "0123456789") != "" {
		return 0, false
	}
	n, err := strconv.Atoi(line)
	return n, err == nil && n >= 2 && n <= maxN
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "steps:", err)
		os.Exit(1)
	}
	lines := strings.Split(string(data), "\n")
	if lines[len(lines)-1] == "" { // the input ended with a newline, or was empty
		lines = lines[:len(lines)-1]
	}
	var previous []int64
	status := 0
	names := []string{"linear", "binary", "insertion", "merge"}
	for index, line := range lines {
		line = strings.TrimSuffix(line, "\r")
		if line == "" {
			continue
		}
		n, ok := parseSize(line)
		if !ok {
			fmt.Fprintf(os.Stderr, "steps: line %d: not a size from 2 to %d\n", index+1, maxN)
			status = 1
			continue
		}
		a := numbers(n)
		ordered := slices.Clone(a)
		slices.Sort(ordered)
		counts := []int64{
			linearSearch(a, 0),           // 0 is never one of the numbers
			binarySearch(ordered, 1<<31), // larger than them all
			insertionSort(slices.Clone(a)),
			mergeSort(slices.Clone(a)),
		}
		parts := make([]string, len(counts))
		for i, count := range counts {
			parts[i] = fmt.Sprintf("%s %d", names[i], count)
			if previous != nil {
				parts[i] += fmt.Sprintf(" (%s)", ratio(count, previous[i]))
			}
		}
		fmt.Printf("n=%d: %s\n", n, strings.Join(parts, ", "))
		previous = counts
	}
	os.Exit(status)
}
