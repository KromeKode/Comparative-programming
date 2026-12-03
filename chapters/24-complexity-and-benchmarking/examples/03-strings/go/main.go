// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and with a strings.Builder. It prints the length on stdout, and how
// long each way took on stderr. Each way runs once: a run that takes milliseconds is far
// above the clock's resolution, and doubling n shows the growth.
package main

import (
	"fmt"
	"io"
	"os"
	"strconv"
	"strings"
	"time"
)

const maxN = 1_000_000

// byAdding uses +=, which makes a new string, with a copy of all of s, every time,
// since a string can't change.
func byAdding(n int) string {
	s := ""
	for i := range n {
		s += strconv.Itoa(i) + ","
	}
	return s
}

// byBuilding appends to a Builder's []byte, which append grows by doubling it at first,
// and String() hands that over without copying it.
func byBuilding(n int) string {
	var b strings.Builder
	for i := range n {
		b.WriteString(strconv.Itoa(i))
		b.WriteByte(',')
	}
	return b.String()
}

// timed gives what build(n) gives, and how long it took, in milliseconds.
func timed(build func(int) string, n int) (string, float64) {
	start := time.Now()
	text := build(n)
	return text, float64(time.Since(start).Nanoseconds()) / 1e6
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
		fmt.Fprintln(os.Stderr, "strings:", err)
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
			fmt.Fprintf(os.Stderr, "strings: line %d: not a size from 1 to %d\n", index+1, maxN)
			status = 1
			continue
		}
		added, addingMs := timed(byAdding, n)
		built, buildingMs := timed(byBuilding, n)
		if added != built {
			fmt.Fprintf(os.Stderr, "strings: n=%d: the two ways differ\n", n)
			os.Exit(1)
		}
		fmt.Printf("n=%d: %d characters, the same both ways\n", n, len(added))
		fmt.Fprintf(os.Stderr, "n=%d: adding %.1f ms, building %.1f ms\n", n, addingMs, buildingMs)
	}
	os.Exit(status)
}
