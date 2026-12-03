# Exercise 24.2: Compare benchmark runs

Write `benchcmp`, which reads the results of running the same benchmarks twice, before
and after a change, and says which ones changed by more than noise.

```text
usage: benchcmp OLD NEW
```

The files are what `go test -bench` prints, as in section 24.7, with `-count 5` to run
each benchmark five times. Here is part of `old.txt`:

```text
goos: linux
goarch: amd64
pkg: example.com/words
cpu: AMD EPYC 7B13
BenchmarkCount-8              	     10492	         95310 ns/op	      64 B/op	       1 allocs/op
BenchmarkCount-8              	     10414	         96020 ns/op	      64 B/op	       1 allocs/op
```

The rest of it has three more runs of `Count`, and five each of `Split` and `Join`.
`new.txt` has `Count` and `Split` again, after the change, and a new `Sort`, and test 1
has both files in full.

```text
$ benchcmp old.txt new.txt
name     old time/op  new time/op  delta
Count-8  95.7µs ± 2%  61.2µs ± 2%  -36.02%  (p=0.008 n=5+5)
Split-8  1.24µs ± 1%  1.25µs ± 1%  ~        (p=0.730 n=5+5)
Join-8   389ns ± 2%   -
Sort-8   -            4.57ms ± 1%
```

`Count` takes 36% less time, and that's real. `Split` looks a bit slower, but the times
before and after are mixed up together, so `benchcmp` won't say it changed.

**The files.** `benchcmp` reads each file a line at a time, and splits each line into
fields, separated by one or more spaces or tabs. A line whose first field starts with
`Benchmark`, and that has more than one field, is a result; every other line is ignored.
A result's fields are:

```text
BenchmarkNAME ITERATIONS VALUE UNIT VALUE UNIT ...
```

with at least one `VALUE UNIT` pair. ITERATIONS is ASCII digits. Each VALUE is ASCII
digits, with or without a `.` and more digits after it, as in `95310`, `389.2`, or
`0.2514`. A UNIT can be any field, but exactly one of them must be `ns/op`, and its
VALUE, the time, must be more than 0. The benchmark's name is NAME, which is everything
in the first field after `Benchmark`, including the `-8`, which is how many threads can
run its Go code at once. A line can end with `\r\n` or `\n`, and the last one may have
no `\n`. You can count on the files being UTF-8.

**The times.** For each benchmark, in each file, `benchcmp` works out:

- The **median**: the middle of its times, when they're sorted, or the mean of the two
  in the middle when there's an even number of them.
- The **spread**: the larger of the median less the smallest time and the largest time
  less the median, as a percent of the median, rounded to a whole number.

and writes them as `95.7µs ± 2%`. A time is written with three significant digits, in
the largest of `ns`, `µs`, `ms`, and `s` that it's at least 1 of, as in `0.251ns`,
`7.21ns`, `389ns`, `1.24µs`, `95.7µs`, `4.57ms`, and `2.35s`. That's rounded first, so
999.7 ns is `1.00µs`. A time of 1000 s or more is in seconds, so 4012.3 s is `4010s`.
The `µ` is U+00B5, the micro sign.

**Is it a real change?** Runs of a benchmark never take quite the same time, so two
medians always differ a little. The question is whether they differ by more than they
would if nothing had changed. For a benchmark in both files, with A runs in OLD and B in
NEW, and N = A + B:

1. Put all N of its times together, sort them, and give each one a rank, from 1 for the
   smallest to N for the largest. Times that are equal each get the mean of the ranks
   they would cover: three equal times that come 4th, 5th, and 6th all get 5.
2. Let W be the sum of the ranks of the times from OLD. If the change made no
   difference, then any A of the N times would be as likely as any other to be the ones
   from OLD, and the sum of their ranks would be A × (N + 1) / 2 on average.
3. Count the ways to choose A of the N ranks whose sum is at least as far from A × (N +
   1) / 2 as W is, in either direction. Two ranks that are equal are still two different
   ranks to choose. p is that count, divided by the number of ways to choose A of N.

p is the chance of a difference at least as large as this one if there were no change at
all. When p is 0.05 or less, `benchcmp` calls it real, and the delta is the change in
the median from OLD to NEW, as a percent of OLD's median, with two decimal places and a
sign, `+` when the median didn't go down: `-36.02%` or `+7.73%`. Otherwise the delta is
`~`. Either way, after it comes `(p=P n=A+B)`, with P to three decimal places, rounded
half up.

This is the **Mann–Whitney U test**, also called the Wilcoxon rank-sum test. There are
more ways to choose 20 of 40 times than you can count one at a time, and test 6 has 20
runs of each benchmark in each file, so you'll need a better way to count: see the hint
at the end.

**Output.** A table, with a line for the names of the columns, and then one for each
benchmark, in the order that OLD first has them, and then the ones that only NEW has, in
the order that NEW first has them:

```text
name     old time/op  new time/op  delta
Count-8  95.7µs ± 2%  61.2µs ± 2%  -36.02%  (p=0.008 n=5+5)
```

A benchmark that's only in one of the files has `-` in the other's column, and nothing
in the last two. Each of the first four columns is as wide as its widest entry, counted
in characters, and two spaces more. A line has no spaces at the end. The exit status
is 0.

**Problems.** `benchcmp` reads OLD and then NEW, and stops at the first problem, with a
message on stderr and an exit status of 1, or 2 if it wasn't given two arguments. L is
the number of a line, counted from 1.

| Problem | stderr |
| --- | --- |
| Not two arguments | `usage: benchcmp OLD NEW` |
| A file that can't be read | `benchcmp: NAME: can't read it` |
| A result that isn't as above | `benchcmp: NAME:L: not a benchmark result` |
| A 21st result for one benchmark | `benchcmp: NAME:L: more than 20 results for BENCH` |
| A file with no results | `benchcmp: NAME: no benchmark results` |

The tests give each program the two files' names as its arguments, and check stdout,
stderr, and the exit status:

```sh
python3 tools/check.py 24 --lang rust
```

**Hint.** Double every rank, so that a mean of two ranks, such as 4.5, is a whole
number, 9. Then the doubled ranks add up to at most N × (N + 1), which is 1640. Make a
table with a row for each number of ranks chosen, from 0 to A, and a column for each
sum, from 0 to N × (N + 1), and start with 1 way to choose 0 ranks that add up to 0.
Then take the ranks one at a time, and for each one, r, add the ways to choose j − 1
ranks that add up to s − r to the ways to choose j that add up to s. Go from the largest
j and s down, so that each rank is only chosen once, as in the knapsack problem.

**Things to notice:**

- **Counting the ways one at a time doesn't scale.** There are 137,846,528,820 ways to
  choose 20 of 40. The table is 21 rows by 1641 columns, and it's updated once for each
  of the 40 ranks, which is about 1.3 million additions. That's the step from
  exponential to polynomial that section 24.3 is about: one more run on each side makes
  the ways about 4 times as many, and the table about a fifth larger.
- **The median shrugs off a bad run.** A run that a garbage collection or another
  program got in the way of can take 10 times as long. That moves the mean by a lot and
  the median not at all, and the ranks only know that it was the slowest, not by how
  much.
- **How many runs it takes.** With 3 runs on each side, the smallest p there can be is 2
  in 20, which is 0.100, so `benchcmp` can never call a change real, however large it
  is. With 4 and 4 it's 2 in 70, 0.029, and with 5 and 5 it's 2 in 252, 0.008, which is
  what you get whenever every new time is less than every old one.
- **What a character is.** The `µ` and `±` are two bytes each in UTF-8. Go's `len`,
  Rust's `str::len`, and C's `strlen` count bytes, and `printf("%-12s", ...)` and, in
  GCC 13's library, C++'s `std::format("{:<12}", ...)` pad to a number of bytes. Go's
  `fmt` and Rust's `format!` pad to a number of code points, as Python's `len` counts
  them. JavaScript, Dart, and Kotlin count UTF-16 code units, and pad to a number of
  them, which is the same thing for every character in the tests, but not for one such
  as an emoji, which is two. Test 10 has names that aren't ASCII.
- **Whole numbers where you can.** The tests don't have a time, a spread, or a delta
  that lands on a halfway point, so the rounding there can be done in floating point.
  But p is a whole number over a whole number, and rounding it exactly is easy:
  `(2000 × count + all) / (2 × all)`, dropping the remainder, gives thousandths. The
  largest count is about 1.4 × 10^11, so 2000 × that fits easily in 64 bits, and in a
  JavaScript number, which holds whole numbers exactly up to 2^53. With 30 runs on each
  side, the largest count would be about 1.2 × 10^17, more than a JavaScript number
  holds exactly, and 2000 times that is more than 64 bits hold. That's why there's a
  limit of 20.

**Stretch:** add a last line, `geomean`, for the benchmarks in both files, with the
geometric mean of their old medians, of their new ones, and the change from one to the
other, with no p. The geometric mean of K numbers is the Kth root of their product, and
it's the right mean for changes that multiply: one benchmark that gets twice as fast and
one that gets twice as slow have a geometric mean that doesn't change at all.
