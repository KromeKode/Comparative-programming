// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
package main

import (
	"fmt"
	"math"
	"os"
	"regexp"
	"slices"
	"strconv"
	"strings"
	"unicode/utf8"
)

const mostRuns = 20

var units = []string{"ns", "µs", "ms", "s"}

var (
	digits = regexp.MustCompile(`^[0-9]+$`)
	// Not ParseFloat alone, which takes "1e3", "inf", and "0x10".
	number = regexp.MustCompile(`^[0-9]+(\.[0-9]+)?$`)
)

// timePerOp gives the ns/op of a result's fields after its name, and false if they
// aren't a result.
func timePerOp(fields []string) (float64, bool) {
	if len(fields) < 3 || len(fields)%2 == 0 || !digits.MatchString(fields[0]) {
		return 0, false
	}
	var times []float64
	for i := 1; i < len(fields); i += 2 {
		if !number.MatchString(fields[i]) {
			return 0, false
		}
		if fields[i+1] == "ns/op" {
			time, _ := strconv.ParseFloat(fields[i], 64)
			times = append(times, time)
		}
	}
	if len(times) != 1 || times[0] <= 0 {
		return 0, false
	}
	return times[0], true
}

// results holds each benchmark's times, and the names in the order a file first has
// them, as a map has no order.
type results struct {
	names []string
	times map[string][]float64
}

func read(path string) (results, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return results{}, fmt.Errorf("%s: can't read it", path)
	}
	found := results{times: map[string][]float64{}}
	for index, line := range strings.Split(string(data), "\n") {
		// Spaces and tabs only: strings.Fields would also split at U+00A0, a no-break
		// space.
		fields := strings.FieldsFunc(strings.TrimSuffix(line, "\r"), func(r rune) bool {
			return r == ' ' || r == '\t'
		})
		// Go prints a name on its own before its result when it runs with -v.
		if len(fields) < 2 || !strings.HasPrefix(fields[0], "Benchmark") {
			continue
		}
		time, ok := timePerOp(fields[1:])
		if !ok {
			return results{}, fmt.Errorf("%s:%d: not a benchmark result", path, index+1)
		}
		name := strings.TrimPrefix(fields[0], "Benchmark")
		times, seen := found.times[name]
		if !seen {
			found.names = append(found.names, name)
		}
		if len(times) == mostRuns {
			return results{}, fmt.Errorf("%s:%d: more than %d results for %s",
				path, index+1, mostRuns, name)
		}
		found.times[name] = append(times, time)
	}
	if len(found.names) == 0 {
		return results{}, fmt.Errorf("%s: no benchmark results", path)
	}
	return found, nil
}

func median(times []float64) float64 {
	ordered := slices.Sorted(slices.Values(times))
	middle := len(ordered) / 2
	if len(ordered)%2 == 1 {
		return ordered[middle]
	}
	return (ordered[middle-1] + ordered[middle]) / 2
}

// duration gives ns to three significant digits, in the largest unit that it's at
// least 1 of.
func duration(ns float64) string {
	exponent := int(math.Floor(math.Log10(ns)))
	// 100 to 999, or 1000 if it rounded up
	digits := int64(math.Round(ns / math.Pow(10, float64(exponent-2))))
	if digits == 1000 {
		digits, exponent = 100, exponent+1
	}
	// / rounds toward 0, not down, but max makes up for that.
	unit := min(max(exponent/3, 0), len(units)-1)
	places := 3*unit + 2 - exponent // after the "."
	if places <= 0 {
		return fmt.Sprint(digits*int64(math.Pow10(-places)), units[unit])
	}
	text := fmt.Sprintf("%0*d", places+1, digits)
	return text[:len(text)-places] + "." + text[len(text)-places:] + units[unit]
}

func summary(times []float64) string {
	middle := median(times)
	spread := max(middle-slices.Min(times), slices.Max(times)-middle) / middle * 100
	return fmt.Sprintf("%s ± %.0f%%", duration(middle), spread)
}

func distance(a, b int) int {
	if a < b {
		return b - a
	}
	return a - b
}

// chance gives the chance, as ways over all ways, of choosing len(older) of all the
// times so that their ranks add up to at least as far from the middle as the older
// times' do.
func chance(older, newer []float64) (int64, int64) {
	together := slices.Sorted(slices.Values(slices.Concat(older, newer)))
	count := len(together)
	// Each time's rank, doubled so that the mean of a tie's ranks is a whole number.
	rank := map[float64]int{}
	for index := 0; index < count; {
		last := index // ranks index + 1 to last
		for last < count && together[last] == together[index] {
			last++
		}
		rank[together[index]] = index + 1 + last
		index = last
	}
	picks := len(older)
	middle := picks * (count + 1)
	sum := 0
	for _, time := range older {
		sum += rank[time]
	}
	far := distance(sum, middle)
	// ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
	most := count * (count + 1)
	ways := make([][]int64, picks+1)
	for chosen := range ways {
		ways[chosen] = make([]int64, most+1)
	}
	ways[0][0] = 1
	for _, time := range together {
		step := rank[time]
		for chosen := picks; chosen > 0; chosen-- {
			below, row := ways[chosen-1], ways[chosen]
			for total := most; total >= step; total-- {
				row[total] += below[total-step]
			}
		}
	}
	var farEnough, all int64
	for total, n := range ways[picks] {
		all += n
		if distance(total, middle) >= far {
			farEnough += n
		}
	}
	return farEnough, all
}

// compare gives the delta and the p and n for a benchmark in both files.
func compare(older, newer []float64) (string, string) {
	ways, all := chance(older, newer)
	delta := "~"
	if 20*ways <= all { // p <= 0.05
		was, now := median(older), median(newer)
		delta = fmt.Sprintf("%+.2f%%", (now-was)/was*100)
	}
	thousandths := (2000*ways + all) / (2 * all) // p, rounded half up
	return delta, fmt.Sprintf("(p=%d.%03d n=%d+%d)",
		thousandths/1000, thousandths%1000, len(older), len(newer))
}

func main() {
	if len(os.Args) != 3 {
		fmt.Fprintln(os.Stderr, "usage: benchcmp OLD NEW")
		os.Exit(2)
	}
	older, err := read(os.Args[1])
	var newer results
	if err == nil {
		newer, err = read(os.Args[2])
	}
	if err != nil {
		fmt.Fprintln(os.Stderr, "benchcmp:", err)
		os.Exit(1)
	}

	rows := [][]string{{"name", "old time/op", "new time/op", "delta", ""}}
	for _, name := range older.names {
		if times, ok := newer.times[name]; ok {
			delta, p := compare(older.times[name], times)
			rows = append(rows, []string{name, summary(older.times[name]), summary(times),
				delta, p})
		} else {
			rows = append(rows, []string{name, summary(older.times[name]), "-", "", ""})
		}
	}
	for _, name := range newer.names {
		if _, ok := older.times[name]; !ok {
			rows = append(rows, []string{name, "-", summary(newer.times[name]), "", ""})
		}
	}
	// len counts bytes, and µ and ± are two each.
	widths := make([]int, 4)
	for _, row := range rows {
		for column := range widths {
			widths[column] = max(widths[column], utf8.RuneCountInString(row[column])+2)
		}
	}
	for _, row := range rows {
		var line strings.Builder
		for column, width := range widths {
			// fmt pads to a number of runes.
			fmt.Fprintf(&line, "%-*s", width, row[column])
		}
		line.WriteString(row[4])
		fmt.Println(strings.TrimRight(line.String(), " "))
	}
}
