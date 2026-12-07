// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat slice, so
// that each answer takes four lookups however big the rectangle is.
package main

import (
	"bufio"
	"fmt"
	"os"
	"strconv"
	"strings"
)

const (
	maxCells = 1_000_000
	limit    = 1_000_000_000 // the largest a cell can be, either way
)

// numbers returns the whole numbers on a line, and false if a word isn't one from
// -limit to limit.
func numbers(line string) ([]int64, bool) {
	var out []int64
	for _, word := range strings.Fields(line) {
		digits := strings.TrimPrefix(word, "-")
		if digits == "" || len(digits) > 10 || strings.Trim(digits, "0123456789") != "" {
			return nil, false
		}
		n, _ := strconv.ParseInt(word, 10, 64)
		if n < -limit || n > limit {
			return nil, false
		}
		out = append(out, n)
	}
	return out, true
}

func main() {
	os.Exit(run())
}

func run() int {
	scanner := bufio.NewScanner(os.Stdin)
	scanner.Buffer(make([]byte, 0, 1<<16), 1<<30)
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()

	var size []int64
	ok := false
	if scanner.Scan() {
		size, ok = numbers(scanner.Text())
	}
	if !ok || len(size) != 2 {
		fmt.Fprintln(os.Stderr, "grid: line 1: expected ROWS COLUMNS")
		return 1
	}
	rows, cols := size[0], size[1]
	if rows < 1 || cols < 1 || rows*cols > maxCells {
		fmt.Fprintf(os.Stderr, "grid: line 1: expected 1 to %d cells\n", maxCells)
		return 1
	}

	// sums[r*width+c] is the sum of the cells above row r and left of column c, counting
	// from 0, so row 0 and column 0 are all zeros, and no rectangle needs a special case
	// at the edge. One flat slice, row after row, is a two-dimensional array: the cell in
	// row r and column c is r*width + c from the start, which at works out.
	width := cols + 1
	sums := make([]int64, (rows+1)*width)
	at := func(r, c int64) *int64 { return &sums[r*width+c] }
	for r := range rows {
		var cells []int64
		ok := false
		if scanner.Scan() {
			cells, ok = numbers(scanner.Text())
		}
		if !ok || int64(len(cells)) != cols {
			plural := "s"
			if cols == 1 {
				plural = ""
			}
			fmt.Fprintf(os.Stderr, "grid: line %d: expected %d whole number%s\n", r+2, cols,
				plural)
			return 1
		}
		for c, cell := range cells {
			c := int64(c)
			*at(r+1, c+1) = cell + *at(r, c+1) + *at(r+1, c) - *at(r, c)
		}
	}
	fmt.Fprintf(out, "grid: %d rows, %d columns\n", rows, cols)

	status := 0
	number := rows + 1
	for scanner.Scan() {
		number++
		line := scanner.Text()
		if strings.TrimSpace(line) == "" {
			continue
		}
		corners, ok := numbers(line)
		if !ok || len(corners) != 4 {
			corners = []int64{0, 0, 0, 0} // which is never inside the grid
		}
		r1, c1, r2, c2 := corners[0], corners[1], corners[2], corners[3]
		if !(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols) {
			fmt.Fprintf(os.Stderr, "grid: line %d: expected ROW COLUMN ROW COLUMN, the top "+
				"left and bottom right corners of a rectangle in the grid\n", number)
			status = 1
			continue
		}
		// Everything above and left of the bottom right corner, less what's above the
		// rectangle and what's left of it, plus what's above and left of it, which those
		// two both took away.
		total := *at(r2, c2) - *at(r1-1, c2) - *at(r2, c1-1) + *at(r1-1, c1-1)
		fmt.Fprintf(out, "rows %d to %d, columns %d to %d: %d\n", r1, r2, c1, c2, total)
	}
	return status
}
