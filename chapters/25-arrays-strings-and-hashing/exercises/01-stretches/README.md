# Exercise 25.1: Find the stretches

Write `stretches`, which reads how much a number went up or down each day, such as a
shop's stock of something or the balance of an account, and finds the stretches of days
in a row whose changes add up to a given net change: how many there are, the longest,
and the shortest. The first way you think of adds up every stretch, and there are about
n²/2 of them, so for the tests, which have up to a million days, you'll need something
faster.

```text
$ printf '5\n3\n-1\n2\n4\n-2\n1\n6\n-6\n5\n0\n' | stretches
days: 10
stretches with a net change of 5: 8
longest: days 3 to 8, 6 days
shortest: day 9, 1 day
```

The ten changes are `3 -1 2 4 -2 1 6 -6 5 0`, and the eight stretches that add up to 5
are days 2 to 4 (`-1 2 4`), 3 to 6, 3 to 8, 5 to 7, 7 to 9, 7 to 10, 9, and 9 to 10.

**Input.** The first line is the net change to look for, a whole number from
-1,000,000,000,000,000 to 1,000,000,000,000,000. Each line after it is either one day's
change, a whole number from -1,000,000,000 to 1,000,000,000, or a line that makes many
days at once:

```text
random N SEED SPREAD
```

A whole number is written in ASCII digits, at most 16 of them for the first line and 10
for the others, with a `-` before them if it's below 0, and no `+`. The words of a
`random` line are separated by one or more spaces or tabs, and any line can have spaces
or tabs before and after it. A line can end with `\r\n` or `\n`, and the last one may
have no `\n`. There can be no days at all, and at most 1,000,000.

**The made days.** `random N SEED SPREAD` adds N days, from 1 to 1,000,000 of them, with
changes from -SPREAD to SPREAD, where SPREAD is from 0 to 1,000,000,000. They come from
the Park–Miller generator of chapter 24: a number S starts as SEED, from 1 to
2,147,483,646, and for each day, S becomes S × 48271 mod 2,147,483,647, and the day's
change is (S mod (2 × SPREAD + 1)) − SPREAD. `random 3 1 3` makes the changes 3, -3, and
2, since S is 48271, 182605794, and 1291394886.

**Output.** Four lines:

```text
days: N
stretches with a net change of K: C
longest: days A to B, L days
shortest: days A to B, L days
```

- N is how many days there are, and K is the net change, as a number, so `-05` is `-5`.
- C is how many stretches of one or more days in a row add up to K. Days are numbered
  from 1, in the order of the input.
- The longest line is about the longest of those stretches, and the shortest line about
  the shortest. When several are as long, it's the one that starts first. A stretch of
  one day is `day A, 1 day`, and when there are none at all, both lines say `none`, as
  in `longest: none`.

The exit status is 0.

**Errors.** At the first line that isn't as above, `stretches` prints one of these on
stderr, with the number of the line, counted from 1, prints nothing on stdout, and exits
with 1:

```text
stretches: line 1: expected a net change from -1000000000000000 to 1000000000000000
stretches: line L: expected a change from -1000000000 to 1000000000, or random N SEED SPREAD
stretches: line L: more than 1000000 days
```

The second is for any other line that isn't as above, an empty one included, and the
third is for the line that makes the 1,000,001st day. The tests give each program its
input on stdin, and check stdout, stderr, and the exit status. Tests 10 to 12 have a
million days each, and the time limit is 20 seconds:

```sh
python3 tools/check.py 25 --lang go
```

**Things to notice:**

- **Running totals.** Let total(j) be the sum of the first j days, with total(0) = 0.
  Then days i + 1 to j add up to total(j) − total(i), so a stretch is one subtraction,
  once the totals are known. The 2D version of this is example 01's summed-area table.
- **Chapter 7's two-sum, again.** A stretch that ends on day j adds up to K when it
  starts just after a day i whose total is total(j) − K. So for each day j, the question
  is: how many days before it had that total, and which was the first and the last of
  them? A hash table keyed by the total answers it in one lookup, which makes the whole
  pass O(n). Adding up every stretch is O(n²): about 5 × 10^11 additions for a million
  days, which takes many minutes.
- **The counts need 64 bits.** Test 10 has 210,491,168 stretches, and a million days
  that are all 0 would have 500,000,500,000. The totals can reach 10^15, and total(j) −
  K can reach 2 × 10^15. A JavaScript number holds whole numbers exactly up to 2^53,
  about 9 × 10^15, so it can hold them all.
- **C has no hash table.** Write one, as example 03 does, keyed by a 64-bit total. Open
  addressing, from section 25.8, suits it: an array of slots, each with a key, a count,
  a first day, and a last day, and a flag for whether it's in use. A key such as a
  running total is a poor hash on its own, since the totals of test 10 are all close
  together; multiplying it by a large odd constant, such as 0x9E3779B97F4A7C15, and
  taking the top bits of the product spreads them out.
- **An array can be the table.** When the changes are small, the totals stay in a small
  range: in test 10, from -805 to 2526, so an array of 3332 slots, indexed by total +
  805, would do. But a program can't know the range until it has seen every day, and in
  test 12 the totals go below -6 × 10^13, so a hash table is the way to go.

**Stretch:** find the stretch with the largest net change, and where it starts and ends.
For each day j, it's total(j) minus the smallest total before it, so it takes one pass
with no table at all. That's known as Kadane's algorithm.
