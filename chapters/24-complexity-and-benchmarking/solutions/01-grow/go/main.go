// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
package main

import (
	"errors"
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
)

const maxValue = 1_000_000

var policies = []string{"c++", "rust", "java", "python", "v8"}

// grown gives the capacity that a full list of this capacity grows to when one more is
// pushed.
func grown(policy string, k, capacity int64) int64 {
	needed := capacity + 1
	switch policy {
	case "c++": // libstdc++'s std::vector
		return max(2*capacity, 1)
	case "rust": // Vec, of items of 8 bytes
		return max(2*capacity, 4)
	case "java": // ArrayList, made empty
		if capacity == 0 {
			return 10
		}
		return capacity + capacity/2
	case "python": // list
		return (needed + needed>>3 + 6) &^ 3
	case "v8": // JavaScript's arrays, in V8
		return needed + needed>>1 + 16
	}
	return capacity + k // add
}

// whole gives the field as a whole number from 1 to maxValue: only ASCII digits, as
// ParseInt would also take "+5".
func whole(field string) (int64, bool) {
	if field == "" || len(field) > 7 || strings.Trim(field, "0123456789") != "" {
		return 0, false
	}
	n, err := strconv.ParseInt(field, 10, 64)
	return n, err == nil && n >= 1 && n <= maxValue
}

// describe gives the line for one policy and n, or what's wrong.
func describe(fields []string) (string, error) {
	errShape := errors.New("expected POLICY N, or add K N")
	var k int64
	var name string
	switch {
	case fields[0] == "add" && len(fields) == 3:
		var ok bool
		if k, ok = whole(fields[1]); !ok {
			return "", fmt.Errorf("K must be a whole number from 1 to %d", maxValue)
		}
		name = fmt.Sprintf("add %d", k)
	case fields[0] == "add" || len(fields) != 2:
		return "", errShape
	case !slices.Contains(policies, fields[0]):
		return "", fmt.Errorf("unknown policy \"%s\"", fields[0])
	default:
		name = fields[0]
	}
	n, ok := whole(fields[len(fields)-1])
	if !ok {
		return "", fmt.Errorf("N must be a whole number from 1 to %d", maxValue)
	}

	// It grows when a push finds it full, and then copies everything it holds.
	var capacity, growths, copies, most int64
	for capacity < n {
		copies += capacity
		most = capacity
		growths++
		capacity = grown(fields[0], k, capacity)
	}
	hundredths := (200*copies + n) / (2 * n) // copies / n, rounded half up
	growthWord, copyWord := "growths", "copies"
	if growths == 1 {
		growthWord = "growth"
	}
	if copies == 1 {
		copyWord = "copy"
	}
	return fmt.Sprintf("%s %d: %d %s, %d %s (%d.%02d per item, at most %d in one push), %d unused",
		name, n, growths, growthWord, copies, copyWord, hundredths/100, hundredths%100, most,
		capacity-n), nil
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "grow:", err)
		os.Exit(1)
	}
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
		described, err := describe(fields)
		if err != nil {
			fmt.Fprintf(os.Stderr, "grow: line %d: %v\n", index+1, err)
			status = 1
			continue
		}
		fmt.Println(described)
	}
	os.Exit(status)
}
