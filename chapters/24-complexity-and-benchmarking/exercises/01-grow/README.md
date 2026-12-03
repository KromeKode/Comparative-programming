# Exercise 24.1: Grow a list

Write `grow`, which works out what a growable list does while items are pushed onto it,
one at a time: how many times it runs out of room and grows, how many items it copies
when it does, and how much room is left over at the end. Each language's list grows in
its own way, and five of those ways are below, as the runtimes do them.

```text
$ grow < policies.txt
c++ 1000: 11 growths, 1023 copies (1.02 per item, at most 512 in one push), 24 unused
java 1000: 13 growths, 2456 copies (2.46 per item, at most 823 in one push), 234 unused
add 100 1000: 10 growths, 4500 copies (4.50 per item, at most 900 in one push), 0 unused
```

where `policies.txt` was:

```text
c++ 1000
java 1000
add 100 1000
```

**Input.** Each line is a policy and N, the number of items to push, as `POLICY N`, or,
for the policy that adds a fixed amount, `add K N`. The fields are separated by one or
more spaces or tabs, and there may be spaces or tabs before the first and after the
last. N and K are whole numbers from 1 to 1,000,000, written in ASCII digits with no
sign. A line with nothing on it, or only spaces and tabs, is skipped. A line can end
with `\r\n` or `\n`, and the last one may have no `\n`.

**The list.** It starts empty, with a capacity of 0. Before each push, if it holds as
many items as its capacity, it grows: it gets a new capacity from its policy, and copies
every item it holds into the new space. Then the item goes in. The policies, where C is
the capacity it has when it's full and `/` is division that drops the remainder:

| Policy | Whose | New capacity |
| --- | --- | --- |
| `c++` | `std::vector` in libstdc++, GCC's library | 1 if C is 0, and 2 × C after that |
| `rust` | `Vec`, of items of 8 bytes | 4 if C is 0, and 2 × C after that |
| `java` | `ArrayList`, which is Kotlin's `mutableListOf()` | 10 if C is 0, and C + C / 2 after that |
| `python` | CPython's `list` | M + M / 8 + 6, rounded down to a multiple of 4, where M = C + 1 |
| `v8` | JavaScript's arrays, in Node and Chrome | M + M / 2 + 16, where M = C + 1 |
| `add K` | none of them | C + K |

So `python` goes 0, 4, 8, 16, 24, 32, 40, 52, 64, and `v8` goes 0, 17, 43, 82, 140.

**Output.** For each line, in order, one line:

```text
NAME N: G growths, X copies (R per item, at most B in one push), U unused
```

NAME is the policy, as `add K` for the one with a K. G is how many times the list grew,
and X is how many items it copied in all, counting C at each growth from C; when G is 1,
it's `1 growth`, and when X is 1, `1 copy`. R is X / N to two decimal places, rounded
half up: 4.505 is `4.51`. B is the most it copied in one growth, and U is the capacity
at the end less N. The exit status is 0.

**Errors.** For a line it can't read, `grow` prints one of these on stderr, with the
number of the line, counted from 1, and goes on to the next line. At the end, the exit
status is 1.

```text
grow: line L: expected POLICY N, or add K N
grow: line L: unknown policy "NAME"
grow: line L: N must be a whole number from 1 to 1000000
grow: line L: K must be a whole number from 1 to 1000000
```

A line whose first field is `add` needs three fields, and any other line needs two;
otherwise it's the first message. Then a NAME that isn't one of the five policies is the
second, with NAME as it was written; then K, if there is one; then N.

The tests give each program its input on stdin, and check stdout, stderr, and the exit
status:

```sh
python3 tools/check.py 24 --lang python
```

**Things to notice:**

- **Growing by a factor costs a constant per item.** With a factor of 2, the copies are
  1 + 2 + 4 + ... up to half the last capacity, which adds up to less than the last
  capacity, and that's less than 2N. So a push costs at most two copies on average,
  however large the list gets, even though one push in a while copies everything. That's
  **amortized** constant time. With a factor of 1.5, the copies add up to about twice
  the last capacity, which is why `java` copies about twice as much as `c++`.
- **Growing by a fixed amount costs a quadratic total.** `add K` copies K, 2K, 3K, and
  so on, which adds up to about N² / 2K, so the copies per item grow with N. `add 1000`
  for a million items copies 499.5 million.
- **The factor trades copies for room.** A larger factor copies less and leaves more
  room unused: just after `c++` grows, half its capacity is empty. Python's list grows
  by about an eighth, so it copies the most of the five, and a large one is never more
  than about an eighth empty.
- **A copy isn't always a copy.** `realloc`, which CPython uses for a list's array, can
  sometimes make a block larger where it is, and then nothing moves. The counts here are
  the most it could copy.
- **The policies change.** These are libstdc++ 13, Rust 1.97, Java 21, CPython 3.13, and
  Node 22. Go's `append` doubles small slices and grows larger ones by about 1.25,
  rounded up to the sizes its allocator hands out, and Dart's `List` doesn't say how
  much room it has.

**Stretch:** add `go`, which doubles a slice until it holds 256 items, and after that
adds a quarter of its capacity and 192 each time, and then rounds the size in bytes up
to the next of the allocator's size classes, which are in `runtime/sizeclasses.go`, or,
past 32 KiB, to a multiple of 8 KiB. Check what your program says against `cap()` in a
Go program that appends one item at a time.
