# Exercise 24.3: Find the repeats

Write `repeats`, which makes a long stream of pseudo-random values and finds out how
often they repeat: how many values the stream has already had, the longest run of it
with no repeat in it, the value that comes most often, and how many different values
there are in each stretch of it of a given length. The first answers you think of each
take a step for every value before this one, or every value in the stretch, and the
tests have a million values, so you'll need something faster.

```text
$ echo "20 10 5 1" | repeats
n=20 m=10 w=5 seed=1
  repeats: 13
  longest run with no repeat: 5, from 2 to 6
  most common value: 1, 6 times
  different values in a window: 2 to 5
```

The 20 values there are:

```text
1 4 6 7 1 3 1 5 1 1 1 7 7 9 3 9 9 4 3 5
```

There are 7 different values, so 13 of the 20 are repeats. The 2nd to the 6th,
`4 6 7 1 3`, are the longest run with no value in it twice. `1` comes 6 times. And among
the 16 windows of 5 values in a row, `1 5 1 1 1` has only 2 different values, and
`4 6 7 1 3` has 5.

**Input.** Each line is `N M W SEED`: four whole numbers, separated by one or more
spaces or tabs, with spaces or tabs before the first and after the last allowed. Each is
written in ASCII digits, at most 10 of them, with no sign. N, the number of values, is
from 1 to 1,000,000; M is from 1 to 2,147,483,647; W, the width of a window, is from 1
to N; and SEED is from 1 to 2,147,483,646. A line with nothing on it, or only spaces and
tabs, is skipped. A line can end with `\r\n` or `\n`, and the last one may have no `\n`.

**The stream.** It's made by the Park–Miller generator that the examples use. A number S
starts as SEED, and for each value, S becomes S × 48271 mod 2,147,483,647, and the value
is S mod M, so it's from 0 to M − 1. The values are numbered from 1. S × 48271 can be as
large as about 1.04 × 10^14, which needs more than 32 bits, but is a whole number that a
JavaScript number holds exactly.

**Output.** For each line, in order, five lines:

```text
n=N m=M w=W seed=SEED
  repeats: R
  longest run with no repeat: L, from A to B
  most common value: V, C times
  different values in a window: F to G
```

- N, M, W, and SEED are as numbers, so `0020` is `20`.
- R is how many of the values are the same as a value before them.
- L is the length of the longest run of values in a row that has no value in it twice,
  and A and B are the numbers of its first and last values. When there are several of
  that length, it's the first of them.
- V is the value that comes the most times, and C is how many: `1 time`, or `C times`
  for more. When several come that many times, it's the smallest of them.
- A window is W values in a row, so there are N − W + 1 of them. F is the fewest
  different values that any of them has, and G is the most.

The exit status is 0.

**Errors.** For a line that isn't as above, `repeats` prints this on stderr, with the
number of the line, counted from 1, and goes on to the next line. At the end, the exit
status is 1.

```text
repeats: line L: expected N M W SEED
```

The tests give each program its input on stdin, and check stdout, stderr, and the exit
status. Tests 5 to 8 and 12 each have a million values, and the time limit is 20
seconds:

```sh
python3 tools/check.py 24 --lang kotlin
```

**Things to notice:**

- **One pass, and a table.** Each of the four can be found by going through the values
  once, from the first to the last, and keeping a hash table: of the values seen so far,
  of the last place each value came, of how many times each has come, or of how many
  times each is in the window. A step that looks a value up in a hash table takes about
  the same time however many it holds, so the whole pass takes time in proportion to N.
- **The plain ways are quadratic.** Checking each value against a list of the values
  before it takes up to N²/2 steps, which is 5 × 10^11 for test 5, where no value
  repeats. Counting the different values in each window from scratch takes W steps for
  each of N − W + 1 windows, which for test 6 is about 9 × 10^10. At a billion simple
  steps a second, those take minutes, and one pass takes well under a second.
- **A window that moves.** When the window moves on by one, one value comes in and one
  goes out. Add one to the count of the one that comes in, take one from the count of
  the one that goes out, and the number of different values changes only when a count
  goes from 0 to 1 or from 1 to 0. The longest run is a window too, but one whose ends
  move by different amounts: the end moves on by one each time, and when the new value
  is already in the run, the start jumps to just after the place where it last came.
  Each end only moves forward, so the two of them together take at most 2N steps. That
  pattern is called **two pointers**, or a **sliding window**.
- **The birthday problem.** With M = 1,000,000, the first repeat comes after about 1,250
  values, on average, and the longest run with no repeat in test 6 is only 4532 values
  long. A repeat comes so soon because each new value can match any of the ones before
  it: in a run of K values, there are K × (K − 1) / 2 pairs, and each pair matches with
  a chance of 1 in M. That's the same reason that 23 people are more likely than not to
  have two birthdays on the same day of the year.
- **Arrays can be tables too.** When M is no more than N, an array of M counts, indexed
  by the value, does the job of a hash table with no hashing at all, and it's faster.
  When M is 2,147,483,647, an array would need 8 GiB of 4-byte counts, so a table that
  holds only the values that came is the way to go.

**Stretch:** find the shortest window that has every value that the whole stream has at
least once, and where the first such window starts. With two pointers, it takes one
pass.
