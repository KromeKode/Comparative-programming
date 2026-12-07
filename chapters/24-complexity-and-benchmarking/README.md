# Chapter 24: Complexity and benchmarking

Part 4 is about data structures and algorithms, and every one of its chapters asks the
same question of each: how long does it take? There are two ways to answer, and this
chapter is about both. The first is to count the steps that an algorithm takes, and to
ask how that count grows as the input does, which is its **complexity**, written in big
O: a search through a list is O(n), and a search in a hash set is O(1). That answer
doesn't depend on the machine or the language, and it's what tells you that a program
that's fine on a thousand items will take hours on a million. The second is to run the
code and time it, which is **benchmarking**, and that's the answer that includes
everything the first leaves out: the constant in front of the n, the caches, the
allocator, the JIT compiler, and the other programs on the machine. Timing code well is
harder than it looks, because a compiler may delete work whose result isn't used, a JIT
compiler speeds code up while it's being timed, and two runs of the same code never take
the same time.

The chapter's three examples, in all nine languages, count the comparisons that four
algorithms make, time looking numbers up in a list and in a set with a small benchmark
harness, and build a long string in two ways, one of which is quadratic in five of the
languages. Then it looks at each language's benchmark tools, at how to tell a real
change from noise, and at where big O and the clock disagree.

**Languages:** all nine · **Time:** about 3 hours

| You will learn | Why it matters later |
| --- | --- |
| Big O, and the classes that most algorithms fall into | Every chapter of part 4, from arrays, strings, hashing (chapter 25) to recursion, backtracking, dynamic programming (chapter 30) |
| Counting steps, best and worst cases, and amortized cost | Trees and heaps (chapter 27), where the shape of the tree decides the cost |
| Timing code: a monotonic clock, warm-up, batches, medians, and keeping the work from being optimized away | Sorting and searching (chapter 29), which times sorts against each other |
| What lists, sets, maps, and strings cost in each language | Linked lists, stacks, queues (chapter 26), and design problems (chapter 31) |
| Each language's benchmark tools, and telling a change from noise | Schema design and query performance (chapter 33), where a query plan's cost is measured too |
| Where big O and the clock disagree: constants, caches, dispatch, laziness, and threads | Graphs (chapter 28), whose algorithms live or die by their data's layout in memory |

---

## 24.1 The concept: steps, not seconds

A program's running time depends on the machine, the language, the compiler, and the
input. To compare algorithms apart from all that, count something that each one does a
known number of times, such as comparisons, and ask how the count grows with n, the size
of the input. A search through n numbers for one that isn't there compares it with each
of them, so n comparisons; binary search, in a sorted list, halves the range each time,
so about log₂ n; and insertion sort, which moves each number left past every larger one
before it, compares about n²/4 times on numbers in no order.

**Big O** keeps the growth and drops the rest. A count f(n) is O(g(n)) if some constant
times g(n) is at least f(n) for every n past some point: n²/4 + n is O(n²), and so is
3n² + 100. It's an upper bound, so n is O(n²) too, but by habit, people give the
smallest one that's true. The constant is dropped because it depends on what's counted
as a step, and the smaller terms because they stop mattering as n grows. These are the
classes that come up most, with how many steps each takes, roughly, for a thousand items
and for a million:

| Class | Name | For example | n = 1,000 | n = 1,000,000 |
| --- | --- | --- | --- | --- |
| O(1) | Constant | Indexing an array, a lookup in a hash table | 1 | 1 |
| O(log n) | Logarithmic | Binary search | 10 | 20 |
| O(n) | Linear | Searching a list, adding up a list | 1,000 | 1,000,000 |
| O(n log n) | Linearithmic | Merge sort, and every good comparison sort | 10,000 | 20,000,000 |
| O(n²) | Quadratic | Insertion sort, comparing every pair | 1,000,000 | 10<sup>12</sup> |
| O(2<sup>n</sup>) | Exponential | Trying every subset | 10<sup>301</sup> | More than can be written here |

At a billion simple steps a second, the last two columns are the difference between a
millisecond and 17 minutes for the quadratic algorithm, and between 10 microseconds and
20 milliseconds for the linearithmic one. That's why complexity comes first: no constant
factor makes up for the wrong class, once n is large.

A few more words come up with it:

- **Worst, best, and average case.** The count can depend on the input as well as its
  size. Insertion sort compares n − 1 times on numbers that are already in order, and n
  × (n − 1) / 2 times on numbers in reverse order. Big O without a qualifier usually
  means the worst case, and "on average" means over inputs in random order.
- **Amortized.** An operation that's usually cheap and now and then expensive can have a
  small average over any sequence of them. Adding to the end of a growable list copies
  the whole list once in a while, when it runs out of room, but the copies add up to
  less than two per item, so an append is **amortized O(1)**. Section 24.4 is about
  that.
- **Space.** Memory has a complexity too. Merge sort needs O(n) extra memory for its
  halves, and insertion sort needs O(1).
- **Θ and Ω.** Big O is an upper bound, Ω (omega) is a lower bound, and Θ (theta) is
  both. When people say that merge sort is O(n log n), they usually mean Θ(n log n):
  never much more, and never much less.

Big O says nothing about a particular n, or about the constants. An O(n) search through
a short list is faster than an O(1) lookup in a hash set when the hash takes longer than
the few comparisons, and section 24.5 measures where that happens in each language. So
the second half of the chapter is about measuring, which is the only way to know how
long code takes on a given machine.

---

## 24.2 What each language gives you

| Language | A clock for timing | A benchmark tool | Keeping the work from being optimized away |
| --- | --- | --- | --- |
| C | `clock_gettime(CLOCK_MONOTONIC)`, from POSIX | None in the standard library | Using the result, or `asm volatile("" ::: "memory")`, a GCC and Clang extension |
| C++ | `std::chrono::steady_clock` | None in the standard library; Google Benchmark | `benchmark::DoNotOptimize`, from Google Benchmark, or the same `asm` |
| Rust | `std::time::Instant` | Criterion, a crate; the built-in `#[bench]` is only on nightly Rust | `std::hint::black_box` |
| Go | `time.Now`, which has a monotonic reading in it, and `time.Since` | `testing.B`, run by `go test -bench`, and benchstat for comparing runs | `b.Loop`, which keeps what its loop computes |
| Python | `time.perf_counter_ns` | `timeit`, in the standard library; pyperf | Nothing: CPython runs every loop it's given |
| JavaScript | `performance.now`, and in Node, `process.hrtime.bigint` | None built in; tinybench and mitata, on npm | Using the result |
| TypeScript | As JavaScript | As JavaScript | As JavaScript |
| Dart | `Stopwatch` | `benchmark_harness`, a package | Using the result |
| Kotlin | `System.nanoTime`, and `measureTime` and `TimeSource.Monotonic` | JMH, a Java tool, through kotlinx-benchmark | JMH's `Blackhole` |

A **monotonic** clock only goes forward, at a steady rate, from some point that isn't
the time of day. The time of day itself is the wrong clock for timing, because the
system can set it back or forward while a program runs, when it syncs with a time
server. Every clock in the second column is monotonic, with a resolution of a nanosecond
or so on Linux, except JavaScript's `performance.now`, which browsers round to a few
microseconds or more, so that a web page can't time the processor's caches.

The fourth column is about compilers. An optimizing compiler may delete code whose
result is never used, and a loop that's timed only to see how long it takes is such
code. C, C++, and Rust compile ahead of time with the optimizer on, and JavaScript's,
Dart's, and the JVM's JIT compilers optimize code while it runs, so each of them can
make a benchmark time nothing at all. Python's interpreter doesn't optimize like that,
so it runs what it's told. Section 24.5 shows the difference.

Only Go and Python have a benchmark tool in the box. Every language has a well-known
one, and section 24.7 shows what they do for you.

---

## 24.3 Counting steps

Example 01 counts the comparisons that four algorithms make on n numbers, for each n on
a line of its input. The numbers come from the Park–Miller generator, which multiplies
by 48271 modulo 2<sup>31</sup> − 1, so every language works on the same ones, and the
counts come out the same in all nine. The four are a linear search for a number that
isn't there, a binary search in a sorted copy for one larger than all of them, insertion
sort, and merge sort. Each row also says how much each count grew since the row before:

```text
$ printf '1000\n2000\n4000\n' | steps
n=1000: linear 1000, binary 9, insertion 248082, merge 8710
n=2000: linear 2000 (x2.00), binary 10 (x1.11), insertion 998674 (x4.03), merge 19435 (x2.23)
n=4000: linear 4000 (x2.00), binary 11 (x1.10), insertion 3937731 (x3.94), merge 42895 (x2.21)
```

**C**

```c
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_N = 100000 };  // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
static void numbers(int32_t *out, int n) {
    int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out[i] = (int32_t)state;
    }
}

static int64_t linear_search(const int32_t *a, int n, int32_t target) {
    int64_t steps = 0;
    for (int i = 0; i < n; i++) {
        steps++;
        if (a[i] == target) break;
    }
    return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
static int64_t binary_search(const int32_t *a, int n, int64_t target) {
    int64_t steps = 0;
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        steps++;
        if (a[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
static int64_t insertion_sort(int32_t *a, int n) {
    int64_t steps = 0;
    for (int i = 1; i < n; i++) {
        int32_t key = a[i];
        int j = i;
        while (j > 0) {
            steps++;
            if (a[j - 1] <= key) break;
            a[j] = a[j - 1];
            j--;
        }
        a[j] = key;
    }
    return steps;
}

// Sorts a[lo:hi] in place: sorts each half, then merges the halves through spare, which
// has room for n numbers.
static int64_t merge_sort(int32_t *a, int lo, int hi, int32_t *spare) {
    if (hi - lo < 2) return 0;
    int mid = lo + (hi - lo) / 2;
    int64_t steps = merge_sort(a, lo, mid, spare) + merge_sort(a, mid, hi, spare);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        steps++;
        spare[k++] = a[i] <= a[j] ? a[i++] : a[j++];
    }
    while (i < mid) spare[k++] = a[i++];
    while (j < hi) spare[k++] = a[j++];
    memcpy(a + lo, spare + lo, (size_t)(hi - lo) * sizeof *a);
    return steps;
}

static int compare(const void *x, const void *y) {
    int32_t a = *(const int32_t *)x, b = *(const int32_t *)y;
    return (a > b) - (a < b);
}

// Prints now / before, to two decimal places, rounded half up in whole numbers, so that
// every language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
static void print_ratio(int64_t now, int64_t before) {
    int64_t hundredths = (200 * now + before) / (2 * before);
    printf(" (x%lld.%02lld)", (long long)(hundredths / 100), (long long)(hundredths % 100));
}

// The line as a size, or 0 if it isn't one: only ASCII digits, as strtol would also take
// " 12" and "+5".
static int parse_size(const char *line) {
    if (*line == '\0') return 0;
    long n = 0;
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > MAX_N) return 0;
    }
    return n >= 2 ? (int)n : 0;
}

int main(void) {
    static int32_t a[MAX_N], work[MAX_N], spare[MAX_N];
    int64_t previous[4];
    int have_previous = 0, status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int n = parse_size(line);
        if (n == 0) {
            fprintf(stderr, "steps: line %d: not a size from 2 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        numbers(a, n);
        int64_t counts[4];
        counts[0] = linear_search(a, n, 0);  // 0 is never one of the numbers
        memcpy(work, a, (size_t)n * sizeof *a);
        qsort(work, (size_t)n, sizeof *work, compare);
        counts[1] = binary_search(work, n, INT64_C(1) << 31);  // larger than them all
        memcpy(work, a, (size_t)n * sizeof *a);
        counts[2] = insertion_sort(work, n);
        memcpy(work, a, (size_t)n * sizeof *a);
        counts[3] = merge_sort(work, 0, n, spare);
        const char *names[] = {"linear", "binary", "insertion", "merge"};
        printf("n=%d: ", n);
        for (int i = 0; i < 4; i++) {
            printf("%s%s %lld", i > 0 ? ", " : "", names[i], (long long)counts[i]);
            if (have_previous) print_ratio(counts[i], previous[i]);
            previous[i] = counts[i];
        }
        printf("\n");
        have_previous = 1;
    }
    free(line);
    return status;
}
```

**C++**

```cpp
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <vector>

constexpr int max_n = 100'000;  // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
std::vector<std::int64_t> numbers(int n) {
    std::vector<std::int64_t> out;
    std::int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out.push_back(state);
    }
    return out;
}

std::int64_t linear_search(std::span<const std::int64_t> a, std::int64_t target) {
    std::int64_t steps = 0;
    for (auto x : a) {
        steps++;
        if (x == target) break;
    }
    return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
std::int64_t binary_search(std::span<const std::int64_t> a, std::int64_t target) {
    std::int64_t steps = 0;
    std::size_t lo = 0, hi = a.size();
    while (lo < hi) {
        auto mid = lo + (hi - lo) / 2;
        steps++;
        if (a[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
std::int64_t insertion_sort(std::span<std::int64_t> a) {
    std::int64_t steps = 0;
    for (std::size_t i = 1; i < a.size(); i++) {
        auto key = a[i];
        auto j = i;
        while (j > 0) {
            steps++;
            if (a[j - 1] <= key) break;
            a[j] = a[j - 1];
            j--;
        }
        a[j] = key;
    }
    return steps;
}

// Sorts a in place: sorts each half, then merges the halves.
std::int64_t merge_sort(std::span<std::int64_t> a) {
    if (a.size() < 2) return 0;
    auto mid = a.size() / 2;
    std::vector<std::int64_t> left(a.begin(), a.begin() + mid), right(a.begin() + mid, a.end());
    auto steps = merge_sort(left) + merge_sort(right);
    std::size_t i = 0, j = 0, k = 0;
    while (i < left.size() && j < right.size()) {
        steps++;
        a[k++] = left[i] <= right[j] ? left[i++] : right[j++];
    }
    while (i < left.size()) a[k++] = left[i++];
    while (j < right.size()) a[k++] = right[j++];
    return steps;
}

// now / before, to two decimal places, rounded half up in whole numbers, so that every
// language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
std::string ratio(std::int64_t now, std::int64_t before) {
    auto hundredths = (200 * now + before) / (2 * before);
    return std::format("x{}.{:02}", hundredths / 100, hundredths % 100);
}

// The line as a size: only ASCII digits, as std::stoi would also take " 12" and "+5".
std::optional<int> parse_size(const std::string& line) {
    if (line.empty()) return std::nullopt;
    long n = 0;
    for (char c : line) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
        if (n > max_n) return std::nullopt;
    }
    if (n < 2) return std::nullopt;
    return static_cast<int>(n);
}

int main() {
    std::optional<std::array<std::int64_t, 4>> previous;
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.empty()) continue;
        auto n = parse_size(line);
        if (!n) {
            std::cerr << std::format("steps: line {}: not a size from 2 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        auto a = numbers(*n);
        auto ordered = a;
        std::ranges::sort(ordered);
        auto insertion = a, merge = a;
        std::array<std::int64_t, 4> counts = {
            linear_search(a, 0),                            // 0 is never one of the numbers
            binary_search(ordered, std::int64_t{1} << 31),  // larger than them all
            insertion_sort(insertion),
            merge_sort(merge),
        };
        const std::array<const char*, 4> names = {"linear", "binary", "insertion", "merge"};
        std::cout << "n=" << *n << ": ";
        for (std::size_t i = 0; i < counts.size(); i++) {
            std::cout << (i > 0 ? ", " : "") << names[i] << " " << counts[i];
            if (previous) std::cout << " (" << ratio(counts[i], (*previous)[i]) << ")";
        }
        std::cout << "\n";
        previous = counts;
    }
    return status;
}
```

**Rust**

```rust
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
use std::io::{self, Read};
use std::process::ExitCode;

const MAX_N: usize = 100_000; // insertion sort takes 2.5 billion comparisons at this size

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
fn numbers(n: usize) -> Vec<i64> {
    let mut state: i64 = 1;
    (0..n)
        .map(|_| {
            state = state * 48271 % 2147483647;
            state
        })
        .collect()
}

fn linear_search(a: &[i64], target: i64) -> u64 {
    let mut steps = 0;
    for &x in a {
        steps += 1;
        if x == target {
            break;
        }
    }
    steps
}

/// a must be sorted. Finds where target would go, halving the range each step.
fn binary_search(a: &[i64], target: i64) -> u64 {
    let mut steps = 0;
    let (mut lo, mut hi) = (0, a.len());
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        steps += 1;
        if a[mid] < target {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    steps
}

/// Sorts a in place. Each number moves left past every larger one before it.
fn insertion_sort(a: &mut [i64]) -> u64 {
    let mut steps = 0;
    for i in 1..a.len() {
        let key = a[i];
        let mut j = i;
        while j > 0 {
            steps += 1;
            if a[j - 1] <= key {
                break;
            }
            a[j] = a[j - 1];
            j -= 1;
        }
        a[j] = key;
    }
    steps
}

/// Sorts a in place: sorts each half, then merges the halves.
fn merge_sort(a: &mut [i64]) -> u64 {
    if a.len() < 2 {
        return 0;
    }
    let mid = a.len() / 2;
    let (mut left, mut right) = (a[..mid].to_vec(), a[mid..].to_vec());
    let mut steps = merge_sort(&mut left) + merge_sort(&mut right);
    let (mut i, mut j) = (0, 0);
    while i < left.len() && j < right.len() {
        steps += 1;
        if left[i] <= right[j] {
            a[i + j] = left[i];
            i += 1;
        } else {
            a[i + j] = right[j];
            j += 1;
        }
    }
    if i < left.len() {
        a[i + j..].copy_from_slice(&left[i..]);
    } else {
        a[i + j..].copy_from_slice(&right[j..]);
    }
    steps
}

/// now / before, to two decimal places, rounded half up in whole numbers, so that every
/// language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
fn ratio(now: u64, before: u64) -> String {
    let hundredths = (200 * now + before) / (2 * before);
    format!("x{}.{:02}", hundredths / 100, hundredths % 100)
}

/// The line as a size: only ASCII digits, as parse would also take "+5".
fn parse_size(line: &str) -> Option<usize> {
    if line.is_empty() || !line.bytes().all(|b| b.is_ascii_digit()) || line.len() > 6 {
        return None;
    }
    let n: usize = line.parse().ok()?;
    (2..=MAX_N).contains(&n).then_some(n)
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("steps: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut previous: Option<[u64; 4]> = None;
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        let Some(n) = parse_size(line) else {
            eprintln!("steps: line {}: not a size from 2 to {MAX_N}", index + 1);
            status = ExitCode::FAILURE;
            continue;
        };
        let a = numbers(n);
        let mut ordered = a.clone();
        ordered.sort();
        let counts = [
            linear_search(&a, 0),             // 0 is never one of the numbers
            binary_search(&ordered, 1 << 31), // larger than them all
            insertion_sort(&mut a.clone()),
            merge_sort(&mut a.clone()),
        ];
        let names = ["linear", "binary", "insertion", "merge"];
        let parts: Vec<String> = (0..4)
            .map(|i| match previous {
                Some(before) => format!(
                    "{} {} ({})",
                    names[i],
                    counts[i],
                    ratio(counts[i], before[i])
                ),
                None => format!("{} {}", names[i], counts[i]),
            })
            .collect();
        println!("n={n}: {}", parts.join(", "));
        previous = Some(counts);
    }
    status
}
```

**Go**

```go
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
```

**Python**

```python
# Counts the steps that four algorithms take on n numbers, for each n on a line of its
# input: comparisons, which don't depend on the machine or the language. The numbers are
# the same in every language, from the Park-Miller generator, and each row says how much
# each count grew since the row before, which is how the growth shows: x2 for a linear
# algorithm when n doubles, and x4 for a quadratic one.
import sys

MAX_N = 100_000  # insertion sort takes 2.5 billion comparisons at this size


def numbers(n: int) -> list[int]:
    """n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2."""
    state = 1
    out = []
    for _ in range(n):
        state = state * 48271 % 2147483647
        out.append(state)
    return out


def linear_search(a: list[int], target: int) -> int:
    steps = 0
    for x in a:
        steps += 1
        if x == target:
            break
    return steps


def binary_search(a: list[int], target: int) -> int:
    """a must be sorted. Finds where target would go, halving the range each step."""
    steps = 0
    lo, hi = 0, len(a)
    while lo < hi:
        mid = (lo + hi) // 2
        steps += 1
        if a[mid] < target:
            lo = mid + 1
        else:
            hi = mid
    return steps


def insertion_sort(a: list[int]) -> int:
    """Sorts a in place. Each number moves left past every larger one before it."""
    steps = 0
    for i in range(1, len(a)):
        key = a[i]
        j = i
        while j > 0:
            steps += 1
            if a[j - 1] <= key:
                break
            a[j] = a[j - 1]
            j -= 1
        a[j] = key
    return steps


def merge_sort(a: list[int]) -> int:
    """Sorts a in place: sorts each half, then merges the halves."""
    if len(a) < 2:
        return 0
    mid = len(a) // 2
    left, right = a[:mid], a[mid:]
    steps = merge_sort(left) + merge_sort(right)
    i = j = 0
    while i < len(left) and j < len(right):
        steps += 1
        if left[i] <= right[j]:
            a[i + j] = left[i]
            i += 1
        else:
            a[i + j] = right[j]
            j += 1
    a[i + j :] = left[i:] if i < len(left) else right[j:]
    return steps


def ratio(now: int, before: int) -> str:
    """now / before, to two decimal places, rounded half up in whole numbers, so that
    every language prints the same: 9 / 8 is 1.13, where a float would give 1.12."""
    hundredths = (200 * now + before) // (2 * before)
    return f"x{hundredths // 100}.{hundredths % 100:02}"


def main() -> int:
    status = 0
    previous: list[int] | None = None
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if line == "":
            continue
        # Not int(line), which takes " 12", "+5", "1_000", and "٣".
        if not (line.isascii() and line.isdigit() and 2 <= int(line) <= MAX_N):
            print(
                f"steps: line {number}: not a size from 2 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        n = int(line)
        a = numbers(n)
        ordered = sorted(a)
        counts = [
            linear_search(a, 0),  # 0 is never one of the numbers, so it reads them all
            binary_search(ordered, 2**31),  # larger than them all
            insertion_sort(a.copy()),
            merge_sort(a.copy()),
        ]
        names = ["linear", "binary", "insertion", "merge"]
        parts = []
        for i, (name, count) in enumerate(zip(names, counts)):
            part = f"{name} {count}"
            if previous is not None:
                part += f" ({ratio(count, previous[i])})"
            parts.append(part)
        print(f"n={n}: " + ", ".join(parts))
        previous = counts
    return status


if __name__ == "__main__":
    sys.exit(main())
```

**JavaScript**

```js
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import { readFileSync } from "node:fs";

const MAX_N = 100_000; // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2. The product
// is below 2**53, so a Number holds it exactly.
function numbers(n) {
  const out = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

function linearSearch(a, target) {
  let steps = 0;
  for (const x of a) {
    steps++;
    if (x === target) break;
  }
  return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
function binarySearch(a, target) {
  let steps = 0;
  let lo = 0;
  let hi = a.length;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    steps++;
    if (a[mid] < target) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
function insertionSort(a) {
  let steps = 0;
  for (let i = 1; i < a.length; i++) {
    const key = a[i];
    let j = i;
    while (j > 0) {
      steps++;
      if (a[j - 1] <= key) break;
      a[j] = a[j - 1];
      j--;
    }
    a[j] = key;
  }
  return steps;
}

// Sorts a in place: sorts each half, then merges the halves.
function mergeSort(a) {
  if (a.length < 2) return 0;
  const mid = Math.floor(a.length / 2);
  const left = a.slice(0, mid);
  const right = a.slice(mid);
  let steps = mergeSort(left) + mergeSort(right);
  let i = 0;
  let j = 0;
  while (i < left.length && j < right.length) {
    steps++;
    if (left[i] <= right[j]) {
      a[i + j] = left[i++];
    } else {
      a[i + j] = right[j++];
    }
  }
  while (i < left.length) a[i + j] = left[i++];
  while (j < right.length) a[i + j] = right[j++];
  return steps;
}

// now / before, to two decimal places, rounded half up in whole numbers, so that every
// language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
function ratio(now, before) {
  const hundredths = Math.floor((200 * now + before) / (2 * before));
  const cents = String(hundredths % 100).padStart(2, "0");
  return `x${Math.floor(hundredths / 100)}.${cents}`;
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let previous = null;
let status = 0;
const names = ["linear", "binary", "insertion", "merge"];
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 2 || n > MAX_N) {
    console.error(`steps: line ${index + 1}: not a size from 2 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const a = numbers(n);
  // sort() with no function compares numbers as strings, so 10 would come before 9.
  const ordered = a.toSorted((x, y) => x - y);
  const counts = [
    linearSearch(a, 0), // 0 is never one of the numbers
    binarySearch(ordered, 2 ** 31), // larger than them all
    insertionSort([...a]),
    mergeSort([...a]),
  ];
  const parts = counts.map((count, i) =>
    previous === null
      ? `${names[i]} ${count}`
      : `${names[i]} ${count} (${ratio(count, previous[i])})`,
  );
  console.log(`n=${n}: ${parts.join(", ")}`);
  previous = counts;
}
process.exitCode = status;
```

**TypeScript**

```ts
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import { readFileSync } from "node:fs";

const MAX_N = 100_000; // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2. The product
// is below 2**53, so a Number holds it exactly.
function numbers(n: number): number[] {
  const out: number[] = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

function linearSearch(a: number[], target: number): number {
  let steps = 0;
  for (const x of a) {
    steps++;
    if (x === target) break;
  }
  return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
function binarySearch(a: number[], target: number): number {
  let steps = 0;
  let lo = 0;
  let hi = a.length;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    steps++;
    if (a[mid] < target) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
function insertionSort(a: number[]): number {
  let steps = 0;
  for (let i = 1; i < a.length; i++) {
    const key = a[i];
    let j = i;
    while (j > 0) {
      steps++;
      if (a[j - 1] <= key) break;
      a[j] = a[j - 1];
      j--;
    }
    a[j] = key;
  }
  return steps;
}

// Sorts a in place: sorts each half, then merges the halves.
function mergeSort(a: number[]): number {
  if (a.length < 2) return 0;
  const mid = Math.floor(a.length / 2);
  const left = a.slice(0, mid);
  const right = a.slice(mid);
  let steps = mergeSort(left) + mergeSort(right);
  let i = 0;
  let j = 0;
  while (i < left.length && j < right.length) {
    steps++;
    if (left[i] <= right[j]) {
      a[i + j] = left[i++];
    } else {
      a[i + j] = right[j++];
    }
  }
  while (i < left.length) a[i + j] = left[i++];
  while (j < right.length) a[i + j] = right[j++];
  return steps;
}

// now / before, to two decimal places, rounded half up in whole numbers, so that every
// language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
function ratio(now: number, before: number): string {
  const hundredths = Math.floor((200 * now + before) / (2 * before));
  const cents = String(hundredths % 100).padStart(2, "0");
  return `x${Math.floor(hundredths / 100)}.${cents}`;
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let previous: number[] | null = null;
let status = 0;
const names = ["linear", "binary", "insertion", "merge"];
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 2 || n > MAX_N) {
    console.error(`steps: line ${index + 1}: not a size from 2 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const a = numbers(n);
  // sort() with no function compares numbers as strings, so 10 would come before 9.
  const ordered = a.toSorted((x, y) => x - y);
  const counts = [
    linearSearch(a, 0), // 0 is never one of the numbers
    binarySearch(ordered, 2 ** 31), // larger than them all
    insertionSort([...a]),
    mergeSort([...a]),
  ];
  const parts = counts.map((count, i) =>
    previous === null
      ? `${names[i]} ${count}`
      : `${names[i]} ${count} (${ratio(count, previous[i])})`,
  );
  console.log(`n=${n}: ${parts.join(", ")}`);
  previous = counts;
}
process.exitCode = status;
```

**Dart**

```dart
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import 'dart:convert';
import 'dart:io';

// Insertion sort takes 2.5 billion comparisons at this size.
const maxN = 100000;

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
List<int> numbers(int n) {
  var state = 1;
  return [for (var i = 0; i < n; i++) state = state * 48271 % 2147483647];
}

int linearSearch(List<int> a, int target) {
  var steps = 0;
  for (final x in a) {
    steps++;
    if (x == target) break;
  }
  return steps;
}

/// a must be sorted. Finds where target would go, halving the range each step.
int binarySearch(List<int> a, int target) {
  var steps = 0;
  var (lo, hi) = (0, a.length);
  while (lo < hi) {
    final mid = (lo + hi) ~/ 2;
    steps++;
    if (a[mid] < target) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return steps;
}

/// Sorts a in place. Each number moves left past every larger one before it.
int insertionSort(List<int> a) {
  var steps = 0;
  for (var i = 1; i < a.length; i++) {
    final key = a[i];
    var j = i;
    while (j > 0) {
      steps++;
      if (a[j - 1] <= key) break;
      a[j] = a[j - 1];
      j--;
    }
    a[j] = key;
  }
  return steps;
}

/// Sorts a in place: sorts each half, then merges the halves.
int mergeSort(List<int> a) {
  if (a.length < 2) return 0;
  final mid = a.length ~/ 2;
  final left = a.sublist(0, mid), right = a.sublist(mid);
  var steps = mergeSort(left) + mergeSort(right);
  var (i, j) = (0, 0);
  while (i < left.length && j < right.length) {
    steps++;
    if (left[i] <= right[j]) {
      a[i + j] = left[i++];
    } else {
      a[i + j] = right[j++];
    }
  }
  while (i < left.length) {
    a[i + j] = left[i++];
  }
  while (j < right.length) {
    a[i + j] = right[j++];
  }
  return steps;
}

/// now / before, to two decimal places, rounded half up in whole numbers, so that every
/// language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
String ratio(int now, int before) {
  final hundredths = (200 * now + before) ~/ (2 * before);
  final cents = '${hundredths % 100}'.padLeft(2, '0');
  return 'x${hundredths ~/ 100}.$cents';
}

final digits = RegExp(r'^[0-9]+$');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  List<int>? previous;
  var status = 0;
  const names = ['linear', 'binary', 'insertion', 'merge'];
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    if (line.isEmpty) continue;
    // Not int.parse(line), which takes " 12" and "+5". The length check keeps a long run
    // of digits from overflowing.
    final n = digits.hasMatch(line) && line.length <= 6 ? int.parse(line) : 0;
    if (n < 2 || n > maxN) {
      stderr.writeln('steps: line ${index + 1}: not a size from 2 to $maxN');
      status = 1;
      continue;
    }
    final a = numbers(n);
    final ordered = [...a]..sort();
    final counts = [
      linearSearch(a, 0), // 0 is never one of the numbers
      binarySearch(ordered, 1 << 31), // larger than them all
      insertionSort([...a]),
      mergeSort([...a]),
    ];
    final parts = [
      for (final (i, count) in counts.indexed)
        previous == null
            ? '${names[i]} $count'
            : '${names[i]} $count (${ratio(count, previous[i])})',
    ];
    print('n=$n: ${parts.join(', ')}');
    previous = counts;
  }
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import kotlin.system.exitProcess

const val MAX_N = 100_000 // insertion sort takes 2.5 billion comparisons at this size

/** n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2. */
fun numbers(n: Int): LongArray {
    var state = 1L
    return LongArray(n) {
        state = state * 48271 % 2147483647
        state
    }
}

fun linearSearch(a: LongArray, target: Long): Long {
    var steps = 0L
    for (x in a) {
        steps++
        if (x == target) break
    }
    return steps
}

/** a must be sorted. Finds where target would go, halving the range each step. */
fun binarySearch(a: LongArray, target: Long): Long {
    var steps = 0L
    var lo = 0
    var hi = a.size
    while (lo < hi) {
        val mid = (lo + hi) / 2
        steps++
        if (a[mid] < target) lo = mid + 1 else hi = mid
    }
    return steps
}

/** Sorts a in place. Each number moves left past every larger one before it. */
fun insertionSort(a: LongArray): Long {
    var steps = 0L
    for (i in 1 until a.size) {
        val key = a[i]
        var j = i
        while (j > 0) {
            steps++
            if (a[j - 1] <= key) break
            a[j] = a[j - 1]
            j--
        }
        a[j] = key
    }
    return steps
}

/** Sorts a in place: sorts each half, then merges the halves. */
fun mergeSort(a: LongArray): Long {
    if (a.size < 2) return 0
    val mid = a.size / 2
    val left = a.copyOfRange(0, mid)
    val right = a.copyOfRange(mid, a.size)
    var steps = mergeSort(left) + mergeSort(right)
    var i = 0
    var j = 0
    while (i < left.size && j < right.size) {
        steps++
        a[i + j] = if (left[i] <= right[j]) left[i++] else right[j++]
    }
    while (i < left.size) a[i + j] = left[i++]
    while (j < right.size) a[i + j] = right[j++]
    return steps
}

/**
 * now / before, to two decimal places, rounded half up in whole numbers, so that every language
 * prints the same: 9 / 8 is 1.13, where a Double would give 1.12.
 */
fun ratio(now: Long, before: Long): String {
    val hundredths = (200 * now + before) / (2 * before)
    return "x${hundredths / 100}.${(hundredths % 100).toString().padStart(2, '0')}"
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var previous: LongArray? = null
    var status = 0
    val names = listOf("linear", "binary", "insertion", "merge")
    for ((index, text) in lines.withIndex()) {
        val line = text.removeSuffix("\r")
        if (line.isEmpty()) continue
        // Not toInt(), which takes "+5" and "٣".
        val n = if (line.length <= 6 && line.all { it in '0'..'9' }) line.toInt() else 0
        if (n < 2 || n > MAX_N) {
            System.err.println("steps: line ${index + 1}: not a size from 2 to $MAX_N")
            status = 1
            continue
        }
        val a = numbers(n)
        val ordered = a.sortedArray()
        val counts =
            longArrayOf(
                linearSearch(a, 0), // 0 is never one of the numbers
                binarySearch(ordered, 1L shl 31), // larger than them all
                insertionSort(a.copyOf()),
                mergeSort(a.copyOf()),
            )
        val before = previous
        val parts =
            counts.mapIndexed { i, count ->
                if (before == null) "${names[i]} $count"
                else "${names[i]} $count (${ratio(count, before[i])})"
            }
        println("n=$n: ${parts.joinToString(", ")}")
        previous = counts
    }
    exitProcess(status)
}
```

Doubling n is the way to read the classes off a table like that:

- **Linear: x2.** The search compares with every number, so twice as many numbers is
  twice as many comparisons, exactly.
- **Logarithmic: one more.** Binary search halves the range at each comparison, so twice
  as many numbers take one more. From a thousand numbers to a hundred thousand, the
  count goes from 9 to 16.
- **Quadratic: x4.** Insertion sort's count goes up four times, give or take the luck of
  the numbers: 248,082 is close to 1000²/4. At n = 100,000, it's 2,504,576,999
  comparisons, against 1,536,262 for merge sort.
- **Linearithmic: a little more than x2.** Merge sort makes about n log₂ n comparisons,
  and doubling n doubles n and adds one to log₂ n, so the ratio is 2 × 11/10 at n =
  1000, and it falls toward 2 as n grows: x2.15 from 32,000 to 64,000.

The comparisons are counted in the code, by hand, with a variable that each comparison
adds one to. That's the cheap way to check a claim about complexity, and it works for
any operation that the algorithm does a lot of, such as array reads or hash
calculations. The counts don't depend on the language, and they don't change from run to
run, so they can be tested, as they are here. What they can't say is how long a
comparison takes, which is what the rest of the chapter measures.

A few things the code shows about the languages:

- **The same algorithm, nine times.** Each language writes the four algorithms out,
  since no library function counts its comparisons. A library's sort is a hybrid: C++'s
  `std::sort` is introsort, Rust's `sort` and Python's `sorted` are merge sorts that
  look for runs that are already in order, and Java's `List.sort` is TimSort, which is
  one of those. They're all O(n log n), with smaller constants than the merge sort here,
  and section 24.9 shows why constants matter.
- **Recursion and copies.** The merge sort here copies each half into a new list, which
  is simple, and costs O(n) memory and an allocation at each level. A version for
  production would allocate one buffer of n items and reuse it, which C's version does
  with its `spare` array.
- **Overflow.** The Park–Miller state times 48271 needs more than 32 bits, so the
  languages with fixed-size integers use 64 bits for it. JavaScript's numbers are 64-bit
  floats, which hold whole numbers exactly up to 2<sup>53</sup>, and the product is
  never more than about 1.04 × 10<sup>14</sup>, so it's exact.

---

## 24.4 Amortized cost: how lists grow

Chapter 7 said that appending to a growable list costs O(1) **amortized**, and showed
how each language's list grows. Here's why the growth rule makes that true. A list that
doubles its capacity when it's full copies 1 item, then 2, then 4, and so on, up to half
of its last capacity C. That adds up to less than C, and C is less than 2n, so n appends
copy fewer than 2n items in all: less than two copies per append, however long the list
gets. A factor smaller than 2 copies more often, but the same argument works for any
factor greater than 1: the copies add up to about C / (factor − 1), so 2C for a factor
of 1.5. What doesn't work is growing by a fixed amount, K items at a time: then the
copies are K, 2K, 3K, up to n, which adds up to about n² / 2K, and appending is O(n) on
average.

Exercise 24.1 works this out for the rules that the runtimes really use. For a million
appends:

| Policy | Growths | Items copied | Per append | The most in one append | Room left over |
| --- | --- | --- | --- | --- | --- |
| C++'s `std::vector`, doubling from 1 | 21 | 1,048,575 | 1.05 | 524,288 | 48,576 |
| Rust's `Vec`, doubling from 4 | 19 | 1,048,572 | 1.05 | 524,288 | 48,576 |
| Java's `ArrayList`, from 10, then × 1.5 | 30 | 2,430,972 | 2.43 | 810,325 | 215,487 |
| JavaScript's arrays in V8, × 1.5 plus 16 | 26 | 2,607,522 | 2.61 | 869,461 | 304,209 |
| Python's `list`, × 1.125 plus 6 | 86 | 8,445,096 | 8.45 | 938,736 | 56,084 |
| Adding 1000 each time | 1000 | 499,500,000 | 499.50 | 999,000 | 0 |

The factor is a trade between copying and memory: doubling copies the least and, just
after it grows, leaves half the list empty, and Python's list copies the most and is
never much more than an eighth empty. CPython can afford it because its list holds
pointers, 8 bytes each, and grows with `realloc`, which can often make the block larger
where it is, so that nothing moves at all.

"Amortized" is about the total, not about each append. The append that finds the list
full copies all of it, so one in a while takes O(n). Timing each of ten million appends
to a Go slice, one at a time, the slowest took more than a tenth of a second, at one of
the last growths, when the slice copied about 80 MB. For most programs, only the total
matters. For a game that has 16 milliseconds to draw each frame, or a server that
promises to answer within a few milliseconds, one slow append is a bug, and the cure is
to reserve the room up front: `reserve` in C++, `Vec::with_capacity` in Rust, `make`
with a capacity in Go, and `ArrayList(n)` in Kotlin, as chapter 7 showed. Python,
JavaScript, and Dart have no way to reserve room in a list without filling it, though
`[None] * n` in Python and `List.filled` in Dart make a full list of n items that the
program can then write into.

Hash tables grow the same way. When a table gets too full, which is two thirds full for
a Python `dict` and three quarters for a Java `HashMap`, it makes a table about twice as
large and moves every entry into it, so inserting is O(1) amortized too, with a slow
insert now and then. Reserving helps here as well: the C++ solution to exercise 24.3
reserves room in its `unordered_map`s for every value, and that took its time for test
5, a million values with no repeats, from 1.8 seconds to 1.1.

---

## 24.5 Measuring time

Counting steps says how the cost grows. To know how long something takes, you have to
time it, and the naive way, reading a clock, running the code once, and reading the
clock again, goes wrong in four ways:

1. **The clock is too coarse, or too slow to read.** Reading a clock takes tens of
   nanoseconds, and a lookup in a hash set takes a few. Timing one lookup times mostly
   the clock.
2. **The first runs are different.** The first time code runs, its instructions and data
   aren't in the processor's caches, the memory it allocates hasn't been touched yet,
   and in JavaScript, Dart, and Kotlin, the JIT compiler hasn't compiled it yet.
3. **The compiler is too clever.** If the result isn't used, an optimizing compiler may
   not compute it.
4. **Every run takes a different time.** Other programs, interrupts, the processor's
   clock speed, and the garbage collector all get in the way, a little or a lot.

Example 02 times a lookup in a list against a lookup in a hash set, with a function,
`measure`, that deals with all four. It runs the work for a tenth of a second before
timing anything, the **warm-up**; then it doubles the number of runs in a batch until a
batch takes at least 10 milliseconds, so that reading the clock is lost in the noise;
then it times 7 batches and reports the **median**, with the spread from the fastest to
the slowest as a fraction of it. Each batch is 1,000 lookups, half of them for numbers
that are there, at one of n places, and half for numbers that aren't, which a list has
to compare with all n. The program prints what it found on standard output, which the
tests check, and the times on standard error, which they don't, since the times change
from run to run:

```text
$ printf '10\n100\n1000\n' | lookup
n=10: list found 500, set found 500
n=10: list 3.7 ns ±7%, set 1.5 ns ±6% per lookup
n=100: list found 500, set found 500
n=100: list 29.9 ns ±1%, set 1.4 ns ±4% per lookup
n=1000: list found 500, set found 500
n=1000: list 209.6 ns ±14%, set 2.0 ns ±16% per lookup
```

**C**

```c
// Times looking numbers up in an array and in a hash set, for each n on a line of its
// input: n numbers from the Park-Miller generator, and 1,000 lookups, half of them for
// numbers that are there. It prints how many each found on stdout, and the median time
// per lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_N = 1000000, PROBES = 1000, SAMPLES = 7 };
#define WARM_UP_NS 100000000  // 0.1 s of runs first, so that caches settle
#define SAMPLE_NS 10000000    // each sample at least 10 ms, far above the clock's resolution

// C's library has no hash table, so here is a small one: open addressing, with room for
// twice as many numbers as it holds, and 0, which is never one of them, for an empty slot.
typedef struct {
    int64_t *slots;
    size_t mask;  // the number of slots, a power of 2, less 1
    int shift;    // 64 less the bits in mask
} Set;

static size_t slot_of(const Set *set, int64_t x) {
    // Fibonacci hashing: multiply by 2^64 / phi, and take the top bits from the product.
    size_t i = (size_t)(((uint64_t)x * UINT64_C(0x9E3779B97F4A7C15)) >> set->shift);
    while (set->slots[i] != 0 && set->slots[i] != x) i = (i + 1) & set->mask;
    return i;
}

static Set set_of(const int64_t *items, int n) {
    size_t size = 2;
    int shift = 63;
    while (size < 2 * (size_t)n) size *= 2, shift--;
    Set set = {calloc(size, sizeof(int64_t)), size - 1, shift};
    if (set.slots == NULL) {
        fputs("lookup: out of memory\n", stderr);
        exit(1);
    }
    for (int i = 0; i < n; i++) set.slots[slot_of(&set, items[i])] = items[i];
    return set;
}

static bool set_has(const Set *set, int64_t x) { return set->slots[slot_of(set, x)] == x; }

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
static void numbers(int64_t *out, int n) {
    int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out[i] = state;
    }
}

typedef struct {
    const int64_t *items;
    int n;
    const Set *set;
    int64_t wanted[PROBES];  // every other one is in items, and the rest are larger
} Work;

static int count_in_array(const Work *w) {
    int found = 0;
    for (int p = 0; p < PROBES; p++) {
        for (int i = 0; i < w->n; i++) {
            if (w->items[i] == w->wanted[p]) {
                found++;
                break;
            }
        }
    }
    return found;
}

static int count_in_set(const Work *w) {
    int found = 0;
    for (int p = 0; p < PROBES; p++) found += set_has(w->set, w->wanted[p]);
    return found;
}

static int64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);  // never goes back, unlike CLOCK_REALTIME
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

// Runs run(w) and checks what it found. The empty asm statement tells the compiler that
// it may have changed any memory, so it can't work out the result once and reuse it.
static void run_once(int (*run)(const Work *), const Work *w, int expected) {
    int got = run(w);
    __asm__ volatile("" : : : "memory");
    if (got != expected) {
        fprintf(stderr, "lookup: found %d, then %d\n", expected, got);
        exit(1);
    }
}

static int compare(const void *x, const void *y) {
    double a = *(const double *)x, b = *(const double *)y;
    return (a > b) - (a < b);
}

typedef struct {
    double median_ns, spread;  // per batch, and as a fraction of the median
    int found;
} Result;

// Times run(w), which does one batch of work and returns what it found.
static Result measure(int (*run)(const Work *), const Work *w) {
    int expected = run(w);
    int64_t start = now_ns();
    while (now_ns() - start < WARM_UP_NS) run_once(run, w, expected);
    long reps = 1;
    for (;;) {  // double the runs in a sample until it takes long enough
        start = now_ns();
        for (long r = 0; r < reps; r++) run_once(run, w, expected);
        if (now_ns() - start >= SAMPLE_NS) break;
        reps *= 2;
    }
    double samples[SAMPLES];
    for (int s = 0; s < SAMPLES; s++) {
        start = now_ns();
        for (long r = 0; r < reps; r++) run_once(run, w, expected);
        samples[s] = (double)(now_ns() - start) / (double)reps;
    }
    qsort(samples, SAMPLES, sizeof *samples, compare);
    double median = samples[SAMPLES / 2];
    return (Result){median, (samples[SAMPLES - 1] - samples[0]) / 2 / median, expected};
}

static void report(int n) {
    int64_t *items = malloc((size_t)n * sizeof *items);
    Work *w = malloc(sizeof *w);
    if (items == NULL || w == NULL) {
        fputs("lookup: out of memory\n", stderr);
        exit(1);
    }
    numbers(items, n);
    Set set = set_of(items, n);
    *w = (Work){.items = items, .n = n, .set = &set};
    for (int i = 0; i < PROBES; i++) {
        w->wanted[i] = i % 2 == 0 ? items[(int64_t)i * 7919 % n] : (INT64_C(1) << 31) + i;
    }
    Result array = measure(count_in_array, w), hashed = measure(count_in_set, w);
    printf("n=%d: list found %d, set found %d\n", n, array.found, hashed.found);
    fprintf(stderr, "n=%d: list %.1f ns ±%.0f%%, set %.1f ns ±%.0f%% per lookup\n", n,
            array.median_ns / PROBES, array.spread * 100, hashed.median_ns / PROBES,
            hashed.spread * 100);
    free(set.slots);
    free(w);
    free(items);
}

// The line as a size, or 0 if it isn't one: only ASCII digits, as strtol would also take
// " 12" and "+5".
static int parse_size(const char *line) {
    if (*line == '\0') return 0;
    long n = 0;
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > MAX_N) return 0;
    }
    return (int)n;
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int n = parse_size(line);
        if (n == 0) {
            fprintf(stderr, "lookup: line %d: not a size from 1 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        report(n);
    }
    free(line);
    return status;
}
```

**C++**

```cpp
// Times looking numbers up in a vector and in an unordered_set, for each n on a line of
// its input: n numbers from the Park-Miller generator, and 1,000 lookups, half of them
// for numbers that are there. It prints how many each found on stdout, and the median
// time per lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

using Clock = std::chrono::steady_clock;  // never goes back, unlike system_clock
using namespace std::chrono_literals;

constexpr int max_n = 1'000'000;
constexpr int probes = 1000;
constexpr auto warm_up = 100ms;  // runs first, so that caches settle
constexpr auto sample_time = 10ms;  // each sample at least this, far above the resolution
constexpr int samples_wanted = 7;

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
std::vector<std::int64_t> numbers(int n) {
    std::vector<std::int64_t> out;
    std::int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out.push_back(state);
    }
    return out;
}

struct Result {
    double median_ns, spread;  // per batch, and as a fraction of the median
    int found;
};

// Times run(), which does one batch of work and returns what it found, and checks what
// it found each time. The empty asm statement tells the compiler that it may have
// changed any memory, so it can't work out the result once and reuse it.
template <typename Run>
Result measure(Run run) {
    const int expected = run();
    auto run_once = [&] {
        int got = run();
        asm volatile("" : : : "memory");
        if (got != expected) {
            std::cerr << std::format("lookup: found {}, then {}\n", expected, got);
            std::exit(1);
        }
    };
    auto start = Clock::now();
    while (Clock::now() - start < warm_up) run_once();
    long reps = 1;
    for (;;) {  // double the runs in a sample until it takes long enough
        start = Clock::now();
        for (long r = 0; r < reps; r++) run_once();
        if (Clock::now() - start >= sample_time) break;
        reps *= 2;
    }
    std::array<double, samples_wanted> samples;
    for (auto& sample : samples) {
        start = Clock::now();
        for (long r = 0; r < reps; r++) run_once();
        std::chrono::duration<double, std::nano> elapsed = Clock::now() - start;
        sample = elapsed.count() / static_cast<double>(reps);
    }
    std::ranges::sort(samples);
    double median = samples[samples_wanted / 2];
    return {median, (samples.back() - samples.front()) / 2 / median, expected};
}

void report(int n) {
    auto items = numbers(n);
    std::unordered_set<std::int64_t> item_set(items.begin(), items.end());
    std::vector<std::int64_t> wanted;  // every other one is in items, and the rest larger
    for (int i = 0; i < probes; i++) {
        wanted.push_back(i % 2 == 0 ? items[std::int64_t{i} * 7919 % n] : (1LL << 31) + i);
    }
    auto in_list = measure([&] {
        int found = 0;
        for (auto x : wanted) found += std::ranges::find(items, x) != items.end();
        return found;
    });
    auto in_set = measure([&] {
        int found = 0;
        for (auto x : wanted) found += item_set.contains(x);
        return found;
    });
    std::cout << std::format("n={}: list found {}, set found {}\n", n, in_list.found,
                             in_set.found);
    std::cerr << std::format("n={}: list {:.1f} ns ±{:.0f}%, set {:.1f} ns ±{:.0f}% per lookup\n",
                             n, in_list.median_ns / probes, in_list.spread * 100,
                             in_set.median_ns / probes, in_set.spread * 100);
}

// The line as a size: only ASCII digits, as std::stoi would also take " 12" and "+5".
std::optional<int> parse_size(const std::string& line) {
    if (line.empty()) return std::nullopt;
    long n = 0;
    for (char c : line) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
        if (n > max_n) return std::nullopt;
    }
    if (n < 1) return std::nullopt;
    return static_cast<int>(n);
}

int main() {
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.empty()) continue;
        auto n = parse_size(line);
        if (!n) {
            std::cerr << std::format("lookup: line {}: not a size from 1 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        report(*n);
    }
    return status;
}
```

**Rust**

```rust
// Times looking numbers up in a Vec and in a HashSet, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
use std::collections::HashSet;
use std::hint::black_box;
use std::io::{self, Read};
use std::process::ExitCode;
use std::time::{Duration, Instant};

const MAX_N: usize = 1_000_000;
const PROBES: usize = 1000;
const WARM_UP: Duration = Duration::from_millis(100); // runs first, so that caches settle
const SAMPLE: Duration = Duration::from_millis(10); // far above the clock's resolution
const SAMPLES: usize = 7;

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
fn numbers(n: usize) -> Vec<i64> {
    let mut state: i64 = 1;
    (0..n)
        .map(|_| {
            state = state * 48271 % 2147483647;
            state
        })
        .collect()
}

struct Measured {
    median_ns: f64, // per batch
    spread: f64,    // as a fraction of the median
    found: usize,
}

/// Times run(), which does one batch of work and returns what it found, and checks what
/// it found each time. black_box hides a value from the optimizer, which then can't
/// work out the result once and reuse it.
fn measure(run: impl Fn() -> usize) -> Measured {
    let expected = run();
    let run_once = || {
        let got = black_box(run());
        assert_eq!(got, expected, "found {expected}, then {got}");
    };
    let start = Instant::now(); // Instant never goes back, unlike SystemTime
    while start.elapsed() < WARM_UP {
        run_once();
    }
    let mut reps = 1;
    loop {
        // double the runs in a sample until it takes long enough
        let start = Instant::now();
        for _ in 0..reps {
            run_once();
        }
        if start.elapsed() >= SAMPLE {
            break;
        }
        reps *= 2;
    }
    let mut samples: Vec<f64> = (0..SAMPLES)
        .map(|_| {
            let start = Instant::now();
            for _ in 0..reps {
                run_once();
            }
            start.elapsed().as_nanos() as f64 / reps as f64
        })
        .collect();
    samples.sort_by(f64::total_cmp);
    let median = samples[SAMPLES / 2];
    Measured {
        median_ns: median,
        spread: (samples[SAMPLES - 1] - samples[0]) / 2.0 / median,
        found: expected,
    }
}

fn report(n: usize) {
    let items = numbers(n);
    let item_set: HashSet<i64> = items.iter().copied().collect();
    // Every other one is in items, and the rest are larger than any of them.
    let wanted: Vec<i64> = (0..PROBES)
        .map(|i| match i % 2 {
            0 => items[i * 7919 % n],
            _ => (1 << 31) + i as i64,
        })
        .collect();
    let in_list = measure(|| {
        let items = black_box(&items);
        wanted.iter().filter(|x| items.contains(x)).count()
    });
    let in_set = measure(|| {
        let item_set = black_box(&item_set);
        wanted.iter().filter(|x| item_set.contains(x)).count()
    });
    println!(
        "n={n}: list found {}, set found {}",
        in_list.found, in_set.found
    );
    eprintln!(
        "n={n}: list {:.1} ns ±{:.0}%, set {:.1} ns ±{:.0}% per lookup",
        in_list.median_ns / PROBES as f64,
        in_list.spread * 100.0,
        in_set.median_ns / PROBES as f64,
        in_set.spread * 100.0
    );
}

/// The line as a size: only ASCII digits, as parse would also take "+5".
fn parse_size(line: &str) -> Option<usize> {
    if line.is_empty() || line.len() > 7 || !line.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n: usize = line.parse().ok()?;
    (1..=MAX_N).contains(&n).then_some(n)
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("lookup: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        match parse_size(line) {
            Some(n) => report(n),
            None => {
                eprintln!("lookup: line {}: not a size from 1 to {MAX_N}", index + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    status
}
```

**Go**

```go
// Times looking numbers up in a slice and in a map, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure is a small benchmark harness: it runs the work for a while before timing it,
// times enough runs at once that the clock's resolution doesn't matter, takes several
// samples, and reports the median.
package main

import (
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
	"time"
)

const (
	maxN    = 1_000_000
	probes  = 1000
	warmUp  = 100 * time.Millisecond // runs first, so that caches settle
	sample  = 10 * time.Millisecond  // far above the clock's resolution
	samples = 7
)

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

type measured struct {
	medianNs, spread float64 // per batch, and as a fraction of the median
	found            int
}

// measure times run, which does one batch of work and returns what it found, and checks
// what it found each time.
func measure(run func() int) measured {
	expected := run()
	runOnce := func() {
		if got := run(); got != expected {
			panic(fmt.Sprintf("found %d, then %d", expected, got))
		}
	}
	// time.Now has a monotonic reading as well as the wall time, and time.Since uses
	// it, so a change to the system's clock doesn't change the result.
	start := time.Now()
	for time.Since(start) < warmUp {
		runOnce()
	}
	reps := 1
	for { // double the runs in a sample until it takes long enough
		start = time.Now()
		for range reps {
			runOnce()
		}
		if time.Since(start) >= sample {
			break
		}
		reps *= 2
	}
	times := make([]float64, samples)
	for s := range times {
		start = time.Now()
		for range reps {
			runOnce()
		}
		times[s] = float64(time.Since(start).Nanoseconds()) / float64(reps)
	}
	slices.Sort(times)
	median := times[samples/2]
	return measured{median, (times[samples-1] - times[0]) / 2 / median, expected}
}

func report(n int) {
	items := numbers(n)
	itemSet := make(map[int64]struct{}, n)
	for _, x := range items {
		itemSet[x] = struct{}{}
	}
	// Every other one is in items, and the rest are larger than any of them.
	wanted := make([]int64, probes)
	for i := range wanted {
		if i%2 == 0 {
			wanted[i] = items[i*7919%n]
		} else {
			wanted[i] = 1<<31 + int64(i)
		}
	}
	inList := measure(func() int {
		found := 0
		for _, x := range wanted {
			if slices.Contains(items, x) {
				found++
			}
		}
		return found
	})
	inSet := measure(func() int {
		found := 0
		for _, x := range wanted {
			if _, ok := itemSet[x]; ok {
				found++
			}
		}
		return found
	})
	fmt.Printf("n=%d: list found %d, set found %d\n", n, inList.found, inSet.found)
	fmt.Fprintf(os.Stderr, "n=%d: list %.1f ns ±%.0f%%, set %.1f ns ±%.0f%% per lookup\n", n,
		inList.medianNs/probes, inList.spread*100, inSet.medianNs/probes, inSet.spread*100)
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
		fmt.Fprintln(os.Stderr, "lookup:", err)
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
			fmt.Fprintf(os.Stderr, "lookup: line %d: not a size from 1 to %d\n", index+1, maxN)
			status = 1
			continue
		}
		report(n)
	}
	os.Exit(status)
}
```

**Python**

```python
# Times looking numbers up in a list and in a set, for each n on a line of its input: n
# numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
# that are there. It prints how many each found on stdout, and the median time per
# lookup on stderr, since the times change from run to run and the counts don't.
#
# measure() is a small benchmark harness: it runs the work for a while before timing
# it, times enough runs at once that the clock's resolution doesn't matter, takes
# several samples, and reports the median.
import sys
import time
from collections.abc import Callable, Container

MAX_N = 1_000_000
PROBES = 1000
WARM_UP_NS = 100_000_000  # 0.1 s of runs first, so that caches, and JITs, settle
SAMPLE_NS = 10_000_000  # each sample at least 10 ms, far above the clock's resolution
SAMPLES = 7


def numbers(n: int) -> list[int]:
    """n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2."""
    state = 1
    out = []
    for _ in range(n):
        state = state * 48271 % 2147483647
        out.append(state)
    return out


def probes(items: list[int]) -> list[int]:
    """PROBES numbers to look up: every other one is in items, and the rest are larger
    than any of them, so a search for one goes through the whole list."""
    n = len(items)
    return [items[i * 7919 % n] if i % 2 == 0 else 2**31 + i for i in range(PROBES)]


def count_found(container: Container[int], wanted: list[int]) -> int:
    found = 0
    for x in wanted:
        if x in container:
            found += 1
    return found


def measure(run: Callable[[], int]) -> tuple[float, float, int]:
    """Times run(), which does one batch of work and returns what it found. Gives the
    median time of a batch in nanoseconds, the spread of the samples as a fraction of
    it, and what every run found, which is checked so that the work has to be done."""
    expected = run()

    def check(got: int) -> None:
        if got != expected:
            raise RuntimeError(f"found {got}, then {expected}")

    start = time.perf_counter_ns()
    while time.perf_counter_ns() - start < WARM_UP_NS:
        check(run())
    reps = 1
    while True:  # double the runs in a sample until it takes long enough
        start = time.perf_counter_ns()
        for _ in range(reps):
            check(run())
        if time.perf_counter_ns() - start >= SAMPLE_NS:
            break
        reps *= 2
    samples = []
    for _ in range(SAMPLES):
        start = time.perf_counter_ns()
        for _ in range(reps):
            check(run())
        samples.append((time.perf_counter_ns() - start) / reps)
    samples.sort()
    median = samples[SAMPLES // 2]
    return median, (samples[-1] - samples[0]) / 2 / median, expected


def report(n: int) -> None:
    items = numbers(n)
    item_set = set(items)
    wanted = probes(items)
    in_list = measure(lambda: count_found(items, wanted))
    in_set = measure(lambda: count_found(item_set, wanted))
    print(f"n={n}: list found {in_list[2]}, set found {in_set[2]}")
    print(
        f"n={n}: list {in_list[0] / PROBES:.1f} ns ±{in_list[1]:.0%},"
        f" set {in_set[0] / PROBES:.1f} ns ±{in_set[1]:.0%} per lookup",
        file=sys.stderr,
    )


def main() -> int:
    status = 0
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if line == "":
            continue
        if not (line.isascii() and line.isdigit() and 1 <= int(line) <= MAX_N):
            print(
                f"lookup: line {number}: not a size from 1 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        report(int(line))
    return status


if __name__ == "__main__":
    sys.exit(main())
```

**JavaScript**

```js
// Times looking numbers up in an array and in a Set, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;
const PROBES = 1000;
const WARM_UP_MS = 100; // runs first, so that V8 compiles the code that's run most
const SAMPLE_MS = 10; // each sample at least this, far above the clock's resolution
const SAMPLES = 7;

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2.
function numbers(n) {
  const out = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

// Times run(), which does one batch of work and returns what it found, and checks what
// it found each time. performance.now() is in milliseconds, with a fraction, and never
// goes back, unlike Date.now().
function measure(run) {
  const expected = run();
  const runOnce = () => {
    const got = run();
    if (got !== expected) throw new Error(`found ${expected}, then ${got}`);
  };
  let start = performance.now();
  while (performance.now() - start < WARM_UP_MS) runOnce();
  let reps = 1;
  for (;;) {
    // double the runs in a sample until it takes long enough
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    if (performance.now() - start >= SAMPLE_MS) break;
    reps *= 2;
  }
  const samples = [];
  for (let s = 0; s < SAMPLES; s++) {
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    samples.push(((performance.now() - start) * 1e6) / reps);
  }
  samples.sort((x, y) => x - y);
  const median = samples[Math.floor(SAMPLES / 2)];
  return {
    medianNs: median, // per batch
    spread: (samples[SAMPLES - 1] - samples[0]) / 2 / median, // as a fraction of the median
    found: expected,
  };
}

function report(n) {
  const items = numbers(n);
  const itemSet = new Set(items);
  // Every other one is in items, and the rest are larger than any of them.
  const wanted = Array.from({ length: PROBES }, (_, i) =>
    i % 2 === 0 ? items[(i * 7919) % n] : 2 ** 31 + i,
  );
  const inList = measure(() => wanted.filter((x) => items.includes(x)).length);
  const inSet = measure(() => wanted.filter((x) => itemSet.has(x)).length);
  console.log(`n=${n}: list found ${inList.found}, set found ${inSet.found}`);
  const show = (m) =>
    `${(m.medianNs / PROBES).toFixed(1)} ns ±${(m.spread * 100).toFixed(0)}%`;
  console.error(`n=${n}: list ${show(inList)}, set ${show(inSet)} per lookup`);
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 1 || n > MAX_N) {
    console.error(`lookup: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  report(n);
}
process.exitCode = status;
```

**TypeScript**

```ts
// Times looking numbers up in an array and in a Set, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;
const PROBES = 1000;
const WARM_UP_MS = 100; // runs first, so that V8 compiles the code that's run most
const SAMPLE_MS = 10; // each sample at least this, far above the clock's resolution
const SAMPLES = 7;

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2.
function numbers(n: number): number[] {
  const out: number[] = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

// Times run(), which does one batch of work and returns what it found, and checks what
// it found each time. performance.now() is in milliseconds, with a fraction, and never
// goes back, unlike Date.now().
interface Measured {
  medianNs: number;
  spread: number;
  found: number;
}

function measure(run: () => number): Measured {
  const expected = run();
  const runOnce = () => {
    const got = run();
    if (got !== expected) throw new Error(`found ${expected}, then ${got}`);
  };
  let start = performance.now();
  while (performance.now() - start < WARM_UP_MS) runOnce();
  let reps = 1;
  for (;;) {
    // double the runs in a sample until it takes long enough
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    if (performance.now() - start >= SAMPLE_MS) break;
    reps *= 2;
  }
  const samples: number[] = [];
  for (let s = 0; s < SAMPLES; s++) {
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    samples.push(((performance.now() - start) * 1e6) / reps);
  }
  samples.sort((x, y) => x - y);
  const median = samples[Math.floor(SAMPLES / 2)];
  return {
    medianNs: median, // per batch
    spread: (samples[SAMPLES - 1] - samples[0]) / 2 / median, // as a fraction of the median
    found: expected,
  };
}

function report(n: number): void {
  const items = numbers(n);
  const itemSet = new Set(items);
  // Every other one is in items, and the rest are larger than any of them.
  const wanted = Array.from({ length: PROBES }, (_, i) =>
    i % 2 === 0 ? items[(i * 7919) % n] : 2 ** 31 + i,
  );
  const inList = measure(() => wanted.filter((x) => items.includes(x)).length);
  const inSet = measure(() => wanted.filter((x) => itemSet.has(x)).length);
  console.log(`n=${n}: list found ${inList.found}, set found ${inSet.found}`);
  const show = (m: Measured): string =>
    `${(m.medianNs / PROBES).toFixed(1)} ns ±${(m.spread * 100).toFixed(0)}%`;
  console.error(`n=${n}: list ${show(inList)}, set ${show(inSet)} per lookup`);
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 1 || n > MAX_N) {
    console.error(`lookup: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  report(n);
}
process.exitCode = status;
```

**Dart**

```dart
// Times looking numbers up in a List and in a Set, for each n on a line of its input: n
// numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import 'dart:convert';
import 'dart:io';

const maxN = 1000000;
const probes = 1000;
// Runs first, so that the VM compiles the code that's run most.
const warmUpUs = 100000;
// Each sample at least this, far above the clock's resolution.
const sampleUs = 10000;
const samples = 7;

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
List<int> numbers(int n) {
  var state = 1;
  return [for (var i = 0; i < n; i++) state = state * 48271 % 2147483647];
}

/// The median time of a batch in nanoseconds, the spread of the samples as a fraction
/// of it, and what every batch found.
typedef Measured = ({double medianNs, double spread, int found});

/// Times run(), which does one batch of work and returns what it found, and checks what
/// it found each time. A Stopwatch counts the VM's monotonic clock, which never goes
/// back, unlike DateTime.now().
Measured measure(int Function() run) {
  final expected = run();
  void runOnce() {
    final got = run();
    if (got != expected) throw StateError('found $expected, then $got');
  }

  final watch = Stopwatch()..start();
  while (watch.elapsedMicroseconds < warmUpUs) {
    runOnce();
  }
  var reps = 1;
  for (;;) {
    // double the runs in a sample until it takes long enough
    watch.reset();
    for (var r = 0; r < reps; r++) {
      runOnce();
    }
    if (watch.elapsedMicroseconds >= sampleUs) break;
    reps *= 2;
  }
  final times = <double>[];
  for (var s = 0; s < samples; s++) {
    watch.reset();
    for (var r = 0; r < reps; r++) {
      runOnce();
    }
    times.add(watch.elapsedMicroseconds * 1000 / reps);
  }
  times.sort();
  final median = times[samples ~/ 2];
  return (
    medianNs: median,
    spread: (times.last - times.first) / 2 / median,
    found: expected,
  );
}

void report(int n) {
  final items = numbers(n);
  final itemSet = items.toSet();
  // Every other one is in items, and the rest are larger than any of them.
  final wanted = [
    for (var i = 0; i < probes; i++)
      i % 2 == 0 ? items[i * 7919 % n] : (1 << 31) + i,
  ];
  final inList = measure(() => wanted.where(items.contains).length);
  final inSet = measure(() => wanted.where(itemSet.contains).length);
  print('n=$n: list found ${inList.found}, set found ${inSet.found}');
  String show(Measured m) =>
      '${(m.medianNs / probes).toStringAsFixed(1)} ns '
      '±${(m.spread * 100).toStringAsFixed(0)}%';
  stderr.writeln('n=$n: list ${show(inList)}, set ${show(inSet)} per lookup');
}

final digits = RegExp(r'^[0-9]+$');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  var status = 0;
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    if (line.isEmpty) continue;
    // Not int.parse(line), which takes " 12" and "+5". The length check keeps a long run
    // of digits from overflowing.
    final n = digits.hasMatch(line) && line.length <= 7 ? int.parse(line) : 0;
    if (n < 1 || n > maxN) {
      stderr.writeln('lookup: line ${index + 1}: not a size from 1 to $maxN');
      status = 1;
      continue;
    }
    report(n);
  }
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Times looking numbers up in a List and in a Set, for each n on a line of its input: n
// numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import java.util.Locale
import kotlin.system.exitProcess

const val MAX_N = 1_000_000
const val PROBES = 1000
const val WARM_UP_NS = 100_000_000L // runs first, so that the JIT compiles what's run most
const val SAMPLE_NS = 10_000_000L // each sample at least this, far above the resolution
const val SAMPLES = 7

/** n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2. */
fun numbers(n: Int): List<Long> {
    var state = 1L
    return List(n) {
        state = state * 48271 % 2147483647
        state
    }
}

/**
 * The median time of a batch, the spread of the samples as a fraction of it, and what every batch
 * found.
 */
data class Measured(val medianNs: Double, val spread: Double, val found: Int)

/**
 * Times run(), which does one batch of work and returns what it found, and checks what it found
 * each time. System.nanoTime() never goes back, unlike currentTimeMillis().
 */
fun measure(run: () -> Int): Measured {
    val expected = run()
    fun runOnce() {
        val got = run()
        check(got == expected) { "found $expected, then $got" }
    }
    var start = System.nanoTime()
    while (System.nanoTime() - start < WARM_UP_NS) runOnce()
    var reps = 1
    while (true) { // double the runs in a sample until it takes long enough
        start = System.nanoTime()
        repeat(reps) { runOnce() }
        if (System.nanoTime() - start >= SAMPLE_NS) break
        reps *= 2
    }
    val times =
        List(SAMPLES) {
                start = System.nanoTime()
                repeat(reps) { runOnce() }
                (System.nanoTime() - start).toDouble() / reps
            }
            .sorted()
    val median = times[SAMPLES / 2]
    return Measured(median, (times.last() - times.first()) / 2 / median, expected)
}

fun report(n: Int) {
    val items = numbers(n)
    val itemSet = items.toHashSet()
    // Every other one is in items, and the rest are larger than any of them.
    val wanted = List(PROBES) { i -> if (i % 2 == 0) items[i * 7919 % n] else (1L shl 31) + i }
    val inList = measure { wanted.count { it in items } }
    val inSet = measure { wanted.count { it in itemSet } }
    println("n=$n: list found ${inList.found}, set found ${inSet.found}")
    // Locale.ROOT, so that the decimal point is a point wherever the program runs.
    fun show(m: Measured) =
        "%.1f ns ±%.0f%%".format(Locale.ROOT, m.medianNs / PROBES, m.spread * 100)
    System.err.println("n=$n: list ${show(inList)}, set ${show(inSet)} per lookup")
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var status = 0
    for ((index, text) in lines.withIndex()) {
        val line = text.removeSuffix("\r")
        if (line.isEmpty()) continue
        // Not toInt(), which takes "+5" and "٣".
        val n = if (line.length <= 7 && line.all { it in '0'..'9' }) line.toInt() else 0
        if (n < 1 || n > MAX_N) {
            System.err.println("lookup: line ${index + 1}: not a size from 1 to $MAX_N")
            status = 1
            continue
        }
        report(n)
    }
    exitProcess(status)
}
```

That was the C version. Here's what all of them measured, in nanoseconds per lookup, on
the machine that this book was checked on, a Linux machine with 4 cores of an Intel Xeon
at 2.1 GHz, with the versions that the README's table gives for this chapter:

| n | C | C++ | Rust | Go | Python | JavaScript | Dart | Kotlin |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| List, n = 1 | 0.5 | 0.8 | 0.8 | 0.8 | 20.7 | 6.5 | 5.9 | 2.4 |
| Set, n = 1 | 1.3 | 3.2 | 7.0 | 2.3 | 20.6 | 9.5 | 13.3 | 1.8 |
| List, n = 16 | 5.1 | 5.2 | 2.0 | 4.9 | 93.1 | 14.5 | 18.9 | 12.7 |
| Set, n = 16 | 2.3 | 4.3 | 7.9 | 5.4 | 23.2 | 12.5 | 6.5 | 2.0 |
| List, n = 1,000 | 245 | 211 | 144 | 221 | 6,105 | 510 | 509 | 1,865 |
| Set, n = 1,000 | 2.1 | 5.8 | 8.4 | 7.1 | 28.1 | 11.7 | 8.2 | 3.1 |
| List, n = 1,000,000 | 391,637 | 371,138 | 326,197 | 386,369 | 9,654,231 | 587,478 | 615,974 | 1,862,926 |
| Set, n = 1,000,000 | 2.1 | 4.8 | 10.8 | 8.6 | 30.4 | 42.4 | 9.4 | 6.1 |

TypeScript's numbers were JavaScript's, give or take the noise. A few things stand out:

- **Big O wins in the end.** From n = 1,000 to n = 1,000,000, a list lookup took 1,000
  to 2,300 times as long, as O(n) says, and more than 1,000 because a million numbers
  don't fit in the processor's faster caches. A set lookup took about as long at a
  million as at a thousand, within a factor of two, in every language but JavaScript, as
  O(1) says. At a million items, the set was 14,000 to 300,000 times faster.
- **But not at the start.** With one item, a list is a single comparison, and a hash set
  has to hash the number first. The list was faster in six of the eight, and in Rust it
  was still faster at 16 items, since Rust's `HashSet` uses SipHash, with a key chosen
  at random, which takes longer than a simple hash, but keeps an attacker from choosing
  keys that all land in the same slot. Section 24.9 comes back to that.
- **The constant is the language's.** Each lookup in a list of a million numbers is
  about 750,000 comparisons on average, so C took about 0.5 ns a comparison, about one
  cycle of the processor's clock, and Python took about 13 ns, since each of its numbers
  is an object, and `in` asks each one if it's equal.
- **O(1) isn't the same time at every size.** JavaScript's set took 12 ns a lookup at a
  thousand numbers, and 42 at a million, since a table of a million numbers doesn't fit
  in the processor's caches, and most lookups have to wait for memory. Section 24.9 is
  about that too.

The harness is small, but it deals with each of the four problems:

- **A monotonic clock, read seldom.** Each language reads the clock from section 24.2,
  in nanoseconds, twice for each batch of many runs, so the time it takes to read the
  clock is spread over the whole batch.
- **A warm-up.** A tenth of a second of runs before timing gives a JIT compiler time to
  compile the hot code. To see how much it matters, a search like the list one here, run
  a thousand times in a row and timed each time, took about 4 ms the first time in Node
  and about 0.6 ms from the second time on, and on the JVM, about 5 ms the first time, 1
  to 2 ms the next few times, and about 0.13 ms from about the fifth, almost 40 times
  faster than the first. C, C++, Rust, and Go compile ahead of time, but a warm-up still
  fills the caches and settles the processor's clock speed.
- **Using the result.** Every run's result is compared with the first run's, so the
  compiler can't skip the work, but a compiler that can see what the work does might
  work out the answer once and reuse it, since it's the same every time. C and C++ put
  an empty `asm volatile` statement that says it may change any memory after each run,
  and Rust passes the data and the result through `std::hint::black_box`, a function
  that the optimizer can't see into. To show what happens without such care, a C loop
  that does a billion steps of arithmetic, timed with its result thrown away, took 0.001
  ms with `-O2`, since GCC deleted the loop, and 1,070 ms with the result kept.
- **A median of several samples.** The median is the middle sample, so one batch that a
  garbage collection or another program slowed down moves it hardly at all. The spread,
  half the distance from the fastest sample to the slowest as a fraction of the median,
  says how far to trust it: ±2% is steady, and ±30% means something else was going on.
  Python's `timeit` reports the fastest of its samples instead, on the grounds that
  noise only ever makes code slower. Both are fair, as long as you compare like with
  like.

The versions differ in how they hand the work to `measure`. C passes a function pointer
and a struct, and Go a function value. C++ passes a lambda to a template, and Rust a
closure to a generic function, which each compiler makes a copy of for that closure, so
the call can be inlined. Python, JavaScript, Dart, and Kotlin pass a function value, and
the JIT compilers of the last three may inline it once they've seen that it's always the
same one. A call through a pointer costs a few nanoseconds at most, which is noise next
to a batch of 1,000 lookups, but not next to one lookup, which is another reason to time
batches.

---

## 24.6 What everyday operations cost

Chapter 7's table gave the cost of each operation on a list, a hash map, and a sorted
map, and chapter 6 warned that building a string a piece at a time can copy it over and
over. Example 03 measures that warning. It builds the text `0,1,2,...,` of n numbers in
two ways: by adding each piece to a string with `+` or `+=`, and with each language's
way of building a string, a buffer that grows by doubling, or a list of pieces that are
joined at the end. It checks that the two give the same text, prints its length on
standard output, and the time each way took on standard error:

```text
$ printf '1000\n2000\n4000\n' | strings
n=1000: 3890 characters, the same both ways
n=2000: 8890 characters, the same both ways
n=4000: 18890 characters, the same both ways
```

**C**

```c
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// by adding each number to the end with strcat, and by keeping track of where the end
// is. It prints the length on stdout, and how long each way took on stderr. Each way runs
// once: a run that takes milliseconds is far above the clock's resolution, and doubling
// n shows the growth.
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_N = 1000000 };

// Makes room for at least needed bytes, doubling the buffer, so that the copies that
// growing makes add up to less than twice the final size.
static char *reserve(char *s, size_t *capacity, size_t needed) {
    if (needed <= *capacity) return s;
    while (*capacity < needed) *capacity = *capacity == 0 ? 64 : 2 * *capacity;
    char *grown = realloc(s, *capacity);
    if (grown == NULL) {
        fputs("strings: out of memory\n", stderr);
        exit(1);
    }
    return grown;
}

// strcat finds the end of s by reading it from the start, every time: the copying is
// cheap, but each append reads everything before it.
static char *by_adding(int n) {
    size_t capacity = 0, length = 0;
    char *s = reserve(NULL, &capacity, 1);
    s[0] = '\0';
    char piece[16];
    for (int i = 0; i < n; i++) {
        int size = snprintf(piece, sizeof piece, "%d,", i);
        length += (size_t)size;
        s = reserve(s, &capacity, length + 1);
        strcat(s, piece);
    }
    return s;
}

// The same, but writing each piece at the end, which it keeps track of.
static char *by_building(int n) {
    size_t capacity = 0, length = 0;
    char *s = reserve(NULL, &capacity, 1);
    s[0] = '\0';
    char piece[16];
    for (int i = 0; i < n; i++) {
        int size = snprintf(piece, sizeof piece, "%d,", i);
        s = reserve(s, &capacity, length + (size_t)size + 1);
        memcpy(s + length, piece, (size_t)size + 1);
        length += (size_t)size;
    }
    return s;
}

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);  // never goes back, unlike CLOCK_REALTIME
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}

// The line as a size, or 0 if it isn't one: only ASCII digits, as strtol would also take
// " 12" and "+5".
static int parse_size(const char *line) {
    if (*line == '\0') return 0;
    long n = 0;
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > MAX_N) return 0;
    }
    return (int)n;
}

int main(void) {
    int status = 0;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    for (int number = 1; (length = getline(&line, &capacity, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        int n = parse_size(line);
        if (n == 0) {
            fprintf(stderr, "strings: line %d: not a size from 1 to %d\n", number, MAX_N);
            status = 1;
            continue;
        }
        double start = now_ms();
        char *added = by_adding(n);
        double adding_ms = now_ms() - start;
        start = now_ms();
        char *built = by_building(n);
        double building_ms = now_ms() - start;
        if (strcmp(added, built) != 0) {
            fprintf(stderr, "strings: n=%d: the two ways differ\n", n);
            return 1;
        }
        printf("n=%d: %zu characters, the same both ways\n", n, strlen(added));
        fprintf(stderr, "n=%d: adding %.1f ms, building %.1f ms\n", n, adding_ms,
                building_ms);
        free(added);
        free(built);
    }
    free(line);
    return status;
}
```

**C++**

```cpp
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s = s + piece, and with s += piece. It prints the length on stdout, and how long
// each way took on stderr. Each way runs once: a run that takes milliseconds is far above
// the clock's resolution, and doubling n shows the growth.
#include <chrono>
#include <format>
#include <iostream>
#include <optional>
#include <string>

using Clock = std::chrono::steady_clock;  // never goes back, unlike system_clock

constexpr int max_n = 1'000'000;

// s + piece makes a new string, with a copy of all of s, and then it replaces s.
std::string by_adding(int n) {
    std::string s;
    for (int i = 0; i < n; i++) s = s + std::to_string(i) + ",";
    return s;
}

// s += piece appends to s in place, and s doubles its buffer when it runs out of room.
std::string by_building(int n) {
    std::string s;
    for (int i = 0; i < n; i++) s += std::to_string(i) + ",";
    return s;
}

// What build(n) gives, and how long it took, in milliseconds.
template <typename Build>
std::pair<std::string, double> timed(Build build, int n) {
    auto start = Clock::now();
    auto text = build(n);
    std::chrono::duration<double, std::milli> elapsed = Clock::now() - start;
    return {std::move(text), elapsed.count()};
}

// The line as a size: only ASCII digits, as std::stoi would also take " 12" and "+5".
std::optional<int> parse_size(const std::string& line) {
    if (line.empty()) return std::nullopt;
    long n = 0;
    for (char c : line) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
        if (n > max_n) return std::nullopt;
    }
    if (n < 1) return std::nullopt;
    return static_cast<int>(n);
}

int main() {
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.empty()) continue;
        auto n = parse_size(line);
        if (!n) {
            std::cerr << std::format("strings: line {}: not a size from 1 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        auto [added, adding_ms] = timed(by_adding, *n);
        auto [built, building_ms] = timed(by_building, *n);
        if (added != built) {
            std::cerr << std::format("strings: n={}: the two ways differ\n", *n);
            return 1;
        }
        std::cout << std::format("n={}: {} characters, the same both ways\n", *n,
                                 added.size());
        std::cerr << std::format("n={}: adding {:.1f} ms, building {:.1f} ms\n", *n,
                                 adding_ms, building_ms);
    }
    return status;
}
```

**Rust**

```rust
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s = s + &piece, and with write! into one String. It prints the length on stdout,
// and how long each way took on stderr. Each way runs once: a run that takes
// milliseconds is far above the clock's resolution, and doubling n shows the growth.
use std::fmt::Write;
use std::io::{self, Read};
use std::process::ExitCode;
use std::time::Instant;

const MAX_N: usize = 1_000_000;

/// The + operator takes s by value, so it can append to s's own buffer and hand it
/// back: no copy of s, unlike + in most languages.
fn by_adding(n: usize) -> String {
    let mut s = String::new();
    for i in 0..n {
        s = s + &format!("{i},");
    }
    s
}

/// write! formats each number straight into s, without a String for each piece.
fn by_building(n: usize) -> String {
    let mut s = String::new();
    for i in 0..n {
        write!(s, "{i},").expect("writing to a String can't fail");
    }
    s
}

/// What build(n) gives, and how long it took, in milliseconds.
fn timed(build: fn(usize) -> String, n: usize) -> (String, f64) {
    let start = Instant::now(); // Instant never goes back, unlike SystemTime
    let text = build(n);
    (text, start.elapsed().as_secs_f64() * 1e3)
}

/// The line as a size: only ASCII digits, as parse would also take "+5".
fn parse_size(line: &str) -> Option<usize> {
    if line.is_empty() || line.len() > 7 || !line.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n: usize = line.parse().ok()?;
    (1..=MAX_N).contains(&n).then_some(n)
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("strings: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        let Some(n) = parse_size(line) else {
            eprintln!("strings: line {}: not a size from 1 to {MAX_N}", index + 1);
            status = ExitCode::FAILURE;
            continue;
        };
        let (added, adding_ms) = timed(by_adding, n);
        let (built, building_ms) = timed(by_building, n);
        assert_eq!(added, built, "n={n}: the two ways differ");
        println!("n={n}: {} characters, the same both ways", added.len());
        eprintln!("n={n}: adding {adding_ms:.1} ms, building {building_ms:.1} ms");
    }
    status
}
```

**Go**

```go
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
```

**Python**

```python
# Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
# with s += piece, and with str.join. It prints the length on stdout, and how long each
# way took on stderr. Each way runs once: a run that takes milliseconds is far above the
# clock's resolution, and doubling n shows the growth.
import sys
import time
from collections.abc import Callable

MAX_N = 1_000_000


def by_adding(n: int) -> str:
    # A str can't change, so s += piece makes a new one: in general, a copy of all of s.
    # But CPython resizes s in place when nothing else refers to it, as here.
    s = ""
    for i in range(n):
        s += f"{i},"
    return s


def by_building(n: int) -> str:
    # join adds up the lengths first, makes one str of that size, and copies each in.
    return "".join(f"{i}," for i in range(n))


def timed(build: Callable[[int], str], n: int) -> tuple[str, float]:
    """What build(n) gives, and how long it took, in milliseconds."""
    start = time.perf_counter_ns()
    text = build(n)
    return text, (time.perf_counter_ns() - start) / 1e6


def main() -> int:
    status = 0
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if line == "":
            continue
        if not (line.isascii() and line.isdigit() and 1 <= int(line) <= MAX_N):
            print(
                f"strings: line {number}: not a size from 1 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        n = int(line)
        added, adding_ms = timed(by_adding, n)
        built, building_ms = timed(by_building, n)
        if added != built:
            raise AssertionError(f"n={n}: the two ways differ")
        print(f"n={n}: {len(added)} characters, the same both ways")
        print(
            f"n={n}: adding {adding_ms:.1f} ms, building {building_ms:.1f} ms",
            file=sys.stderr,
        )
    return status


if __name__ == "__main__":
    sys.exit(main())
```

**JavaScript**

```js
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and by putting the pieces in an array and joining them. It prints the
// length on stdout, and how long each way took on stderr. Each way runs once: a run that
// takes milliseconds is far above the clock's resolution, and doubling n shows the
// growth.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;

// A string can't change, so s += piece makes a new one. V8 makes it a rope: a node that
// points to the two strings, and copies them into one flat string only when something
// reads its characters, here the comparison below.
function byAdding(n) {
  let s = "";
  for (let i = 0; i < n; i++) s += `${i},`;
  return s;
}

function byBuilding(n) {
  const pieces = [];
  for (let i = 0; i < n; i++) pieces.push(`${i},`);
  return pieces.join("");
}

// What build(n) gives, and how long it took, in milliseconds.
function timed(build, n) {
  const start = performance.now();
  const text = build(n);
  return [text, performance.now() - start];
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 1 || n > MAX_N) {
    console.error(`strings: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const [added, addingMs] = timed(byAdding, n);
  const [built, buildingMs] = timed(byBuilding, n);
  if (added !== built) throw new Error(`n=${n}: the two ways differ`);
  console.log(`n=${n}: ${added.length} characters, the same both ways`);
  console.error(
    `n=${n}: adding ${addingMs.toFixed(1)} ms, building ${buildingMs.toFixed(1)} ms`,
  );
}
process.exitCode = status;
```

**TypeScript**

```ts
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and by putting the pieces in an array and joining them. It prints the
// length on stdout, and how long each way took on stderr. Each way runs once: a run that
// takes milliseconds is far above the clock's resolution, and doubling n shows the
// growth.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;

// A string can't change, so s += piece makes a new one. V8 makes it a rope: a node that
// points to the two strings, and copies them into one flat string only when something
// reads its characters, here the comparison below.
function byAdding(n: number): string {
  let s = "";
  for (let i = 0; i < n; i++) s += `${i},`;
  return s;
}

function byBuilding(n: number): string {
  const pieces: string[] = [];
  for (let i = 0; i < n; i++) pieces.push(`${i},`);
  return pieces.join("");
}

// What build(n) gives, and how long it took, in milliseconds.
function timed(build: (n: number) => string, n: number): [string, number] {
  const start = performance.now();
  const text = build(n);
  return [text, performance.now() - start];
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 1 || n > MAX_N) {
    console.error(`strings: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const [added, addingMs] = timed(byAdding, n);
  const [built, buildingMs] = timed(byBuilding, n);
  if (added !== built) throw new Error(`n=${n}: the two ways differ`);
  console.log(`n=${n}: ${added.length} characters, the same both ways`);
  console.error(
    `n=${n}: adding ${addingMs.toFixed(1)} ms, building ${buildingMs.toFixed(1)} ms`,
  );
}
process.exitCode = status;
```

**Dart**

```dart
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and with a StringBuffer. It prints the length on stdout, and how long
// each way took on stderr. Each way runs once: a run that takes milliseconds is far
// above the clock's resolution, and doubling n shows the growth.
import 'dart:convert';
import 'dart:io';

const maxN = 1000000;

/// A String can't change, so s += piece makes a new one, with a copy of all of s.
String byAdding(int n) {
  var s = '';
  for (var i = 0; i < n; i++) {
    s += '$i,';
  }
  return s;
}

/// A StringBuffer keeps the pieces, and toString() copies them into one String.
String byBuilding(int n) {
  final buffer = StringBuffer();
  for (var i = 0; i < n; i++) {
    buffer.write('$i,');
  }
  return buffer.toString();
}

/// What build(n) gives, and how long it took, in milliseconds.
(String, double) timed(String Function(int) build, int n) {
  final watch = Stopwatch()..start();
  final text = build(n);
  return (text, watch.elapsedMicroseconds / 1000);
}

final digits = RegExp(r'^[0-9]+$');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  var status = 0;
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    if (line.isEmpty) continue;
    // Not int.parse(line), which takes " 12" and "+5". The length check keeps a long run
    // of digits from overflowing.
    final n = digits.hasMatch(line) && line.length <= 7 ? int.parse(line) : 0;
    if (n < 1 || n > maxN) {
      stderr.writeln('strings: line ${index + 1}: not a size from 1 to $maxN');
      status = 1;
      continue;
    }
    final (added, addingMs) = timed(byAdding, n);
    final (built, buildingMs) = timed(byBuilding, n);
    if (added != built) throw StateError('n=$n: the two ways differ');
    print('n=$n: ${added.length} characters, the same both ways');
    stderr.writeln(
      'n=$n: adding ${addingMs.toStringAsFixed(1)} ms, '
      'building ${buildingMs.toStringAsFixed(1)} ms',
    );
  }
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and with buildString, which appends to a StringBuilder. It prints the
// length on stdout, and how long each way took on stderr. Each way runs once: a run that
// takes milliseconds is far above the clock's resolution, and doubling n shows the
// growth.
import java.util.Locale
import kotlin.system.exitProcess

const val MAX_N = 1_000_000

// A String can't change, so s += piece makes a new one, with a copy of all of s.
fun byAdding(n: Int): String {
    var s = ""
    for (i in 0 until n) s += "$i,"
    return s
}

// A StringBuilder grows its array as it needs to, and toString() copies it once.
fun byBuilding(n: Int): String = buildString { for (i in 0 until n) append(i).append(',') }

// What build(n) gives, and how long it took, in milliseconds. System.nanoTime() never
// goes back, unlike currentTimeMillis().
fun timed(build: (Int) -> String, n: Int): Pair<String, Double> {
    val start = System.nanoTime()
    val text = build(n)
    return text to (System.nanoTime() - start) / 1e6
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var status = 0
    for ((index, text) in lines.withIndex()) {
        val line = text.removeSuffix("\r")
        if (line.isEmpty()) continue
        // Not toInt(), which takes "+5" and "٣".
        val n = if (line.length <= 7 && line.all { it in '0'..'9' }) line.toInt() else 0
        if (n < 1 || n > MAX_N) {
            System.err.println("strings: line ${index + 1}: not a size from 1 to $MAX_N")
            status = 1
            continue
        }
        val (added, addingMs) = timed(::byAdding, n)
        val (built, buildingMs) = timed(::byBuilding, n)
        check(added == built) { "n=$n: the two ways differ" }
        println("n=$n: ${added.length} characters, the same both ways")
        // Locale.ROOT, so that the decimal point is a point wherever the program runs.
        System.err.println(
            "n=$n: adding %.1f ms, building %.1f ms".format(Locale.ROOT, addingMs, buildingMs)
        )
    }
    exitProcess(status)
}
```

Each way runs once for each n, since a run takes milliseconds, which is far above the
clock's resolution, and doubling n shows the growth. Here's what the two ways took, in
milliseconds:

| Language | Adding | n = 10,000 | 20,000 | 40,000 | 80,000 | Building, at 80,000 |
| --- | --- | --- | --- | --- | --- | --- |
| C | `strcat` | 78 | 327 | 1,297 | 5,959 | 3.3 |
| C++ | `s = s + piece` | 15 | 142 | 611 | 3,760 | 1.4 |
| Rust | `s = s + &piece` | 0.6 | 1.1 | 2.2 | 4.6 | 2.0 |
| Go | `s += piece` | 61 | 244 | 1,349 | 7,342 | 3.6 |
| Python | `s += piece` | 1.0 | 2.9 | 7.2 | 7.9 | 9.4 |
| JavaScript | `s += piece` | 5.2 | 0.8 | 3.9 | 5.7 | 13.2 |
| Dart | `s += piece` | 46 | 175 | 461 | 15,508 | 12.2 |
| Kotlin | `s += piece` | 258 | 748 | 2,819 | 5,040 | 1.9 |

TypeScript's times were JavaScript's, give or take the noise. Adding is quadratic in
five of the languages, and linear in the other four, and the reasons are different in
each:

- **Go, Dart, and Kotlin: a string can't change.** So `s += piece` makes a new string
  and copies all of `s` into it, and adding n pieces copies about n²/2 pieces' worth of
  characters. The times go up about four times for each doubling, give or take the
  noise, and Dart's went up 34 times at the last one.
- **C++: `s + piece` makes a new string.** `operator+` returns a new `std::string`, and
  `s = ...` then replaces `s` with it, so each step copies all of `s`. `s += piece`
  appends in place, and that's the fast way. So does `std::move(s) + piece`, which lets
  `+` take over `s`'s buffer.
- **C: `strcat` reads to the end.** The C version grows its buffer by doubling, so it
  rarely copies, but `strcat` has to find the end of `s` before it can append, and the
  only way to find the end of a C string is to read it up to its `'\0'`. That's
  quadratic in reading rather than copying, and the fix is to keep the length, as the
  building version does with `memcpy`.
- **Rust: `+` takes `s`.** Rust's `String + &str` takes the left string by value, so it
  can append to the left string's buffer and hand it back, which is what `+=` does too.
  Writing it out shows where the cost is: `s = s + &piece` moves `s`, and nothing else
  could use it afterwards.
- **Python: CPython cheats.** A `str` can't change, but CPython's `+=` notices when
  nothing else refers to the string on the left, and resizes it in place. It's an
  optimization of CPython's, not a rule of the language, and PEP 8, Python's style
  guide, says not to rely on it: write `"".join(pieces)`.
- **JavaScript: ropes.** V8 makes `s + piece` a **rope**, a small object that points to
  both strings, in constant time, and copies the pieces into one flat string only when
  something reads the characters, which here is the comparison at the end. The times
  jump around because they're only a few milliseconds, where the JIT compiling the loop
  or a garbage collection makes a big difference: run again, the first n = 10,000 took
  4.7 ms, and the next two, 1.3 and 1.4.

The rule that works in every language is to build with the language's builder: an array
of `char` with a length in C, `+=` on a `std::string` in C++, `String` and `write!` in
Rust, `strings.Builder` in Go, `"".join` in Python, an array and `join` in JavaScript,
`StringBuffer` in Dart, and `StringBuilder` or `buildString` in Kotlin. Each of them was
linear here, and none took more than 20 milliseconds for 80,000 pieces.

Strings aren't the only operation whose cost hides behind short syntax. Each of these is
O(n), or worse, though it's written like something cheap:

- **Inserting or removing at the front of a list.** Every other item moves over by one.
  In Python, 100,000 `insert(0, x)`s took 876 ms, 100,000 `append(x)`s took 2.0, and
  100,000 `appendleft(x)`s on a `collections.deque` took 2.0. Each language has a
  double-ended queue for work at both ends: C++'s `std::deque`, Rust's `VecDeque`,
  Python's `deque`, Java's `ArrayDeque` for Kotlin, and Dart's `ListQueue`.
- **Searching a list.** `x in items` in Python, `includes` in JavaScript, `contains` in
  Kotlin, Dart, and Go's `slices`, and `std::find` in C++ all read the list from the
  start, as example 02 showed.
- **Copying a slice.** `items[a:b]` in Python, `slice` in JavaScript, and `sublist` in
  Dart copy the items, so taking slices in a loop can be quadratic. Go's `s[a:b]`,
  Rust's `&v[a..b]`, and Kotlin's `subList` share the memory instead, in O(1).
- **Finding a C string's length.** `strlen` reads to the `'\0'`, so
  `for (i = 0; i < strlen(s); i++)` reads the string once for each character, unless the
  compiler can prove that `s` doesn't change in the loop. Every other language keeps the
  length.
- **Removing duplicates with a list.** Checking whether each item is already in a list
  of the ones seen so far is O(n²) in all; a set makes it O(n), as exercise 24.3 does.

---

## 24.7 Benchmark tools

Example 02's `measure` is about 40 lines in each language, and a benchmark tool is the
same idea, done more carefully: it chooses how many runs make a sample, warms up, keeps
the results from being optimized away, and reports statistics, and some of them save
each run's results to compare the next with. Go's is part of `go test`. A benchmark is a
function whose name starts with `Benchmark`, in a `_test.go` file, next to the tests of
chapter 19:

```go
package lookup

import (
	"fmt"
	"slices"
	"testing"
)

func numbers(n int) []int {
	out := make([]int, n)
	state := 1
	for i := range out {
		state = state * 48271 % 2147483647
		out[i] = state
	}
	return out
}

func BenchmarkContains(b *testing.B) {
	for _, n := range []int{10, 1000} {
		items := numbers(n)
		set := make(map[int]bool, n)
		for _, x := range items {
			set[x] = true
		}
		missing := 1 << 31
		b.Run(fmt.Sprintf("slice/n=%d", n), func(b *testing.B) {
			for b.Loop() {
				slices.Contains(items, missing)
			}
		})
		b.Run(fmt.Sprintf("map/n=%d", n), func(b *testing.B) {
			for b.Loop() {
				_ = set[missing]
			}
		})
	}
}
```

`b.Loop`, new in Go 1.24, runs its body as many times as it takes to fill a second, and
keeps the compiler from optimizing away the calls in it; before it, benchmarks looped
`for i := 0; i < b.N; i++`, and `go test` called the function again and again with a
larger `b.N`. `b.Run` makes a sub-benchmark for each case. `-count` runs each benchmark
that many times, and `-benchmem` adds the bytes and allocations of each run:

```text
$ go test -bench . -count 3
goos: linux
goarch: amd64
pkg: example.com/lookup
cpu: Intel(R) Xeon(R) Processor @ 2.10GHz
BenchmarkContains/slice/n=10-4         	211881555	         4.726 ns/op
BenchmarkContains/slice/n=10-4         	276977124	         4.094 ns/op
BenchmarkContains/slice/n=10-4         	293870719	         3.778 ns/op
BenchmarkContains/map/n=10-4           	224644387	         5.482 ns/op
BenchmarkContains/map/n=10-4           	242820738	         5.328 ns/op
BenchmarkContains/map/n=10-4           	223530597	         5.495 ns/op
BenchmarkContains/slice/n=1000-4       	 3305094	       342.1 ns/op
BenchmarkContains/slice/n=1000-4       	 3577936	       342.7 ns/op
BenchmarkContains/slice/n=1000-4       	 3318495	       346.6 ns/op
BenchmarkContains/map/n=1000-4         	208200999	         6.119 ns/op
BenchmarkContains/map/n=1000-4         	196141910	         5.836 ns/op
BenchmarkContains/map/n=1000-4         	218229862	         5.398 ns/op
PASS
ok  	example.com/lookup	14.116s
```

The second column is how many times the loop ran, and the third the time of each. That
format is what exercise 24.2 reads. Python's tool, `timeit`, is in the standard library,
and runs from the command line, with `-s` for setup that isn't timed:

```text
$ python3 -m timeit -s "items = list(range(1000))" "1000 in items"
50000 loops, best of 5: 4.83 usec per loop
$ python3 -m timeit -s "items = set(range(1000))" "1000 in items"
20000000 loops, best of 5: 13.1 nsec per loop
```

It tries 1, 2, 5, 10, 20, 50, and so on loops until a sample takes at least 0.2 seconds,
then takes 5 samples of that many, and reports the fastest. The others are libraries or
tools from outside the standard library:

- **Rust: Criterion.** A crate, run by `cargo bench`, with benchmarks in `benches/`. It
  warms up for 3 seconds, takes 100 samples, saves them in `target/criterion`, and on
  the next run says whether the time changed, with a confidence interval and a p-value,
  as exercise 24.2 does. Rust's own `#[bench]` and `test::Bencher` have been unstable
  for years, and run only on nightly Rust.
- **C++: Google Benchmark.** A library: a benchmark is a function that loops
  `for (auto _ : state)`, registered with `BENCHMARK(name)`, and `->Range(8, 1 << 20)`
  runs it for a range of sizes. `benchmark::DoNotOptimize(x)` is its `black_box`, and it
  can fit the times to O(n), O(n log n), and so on, and say which fits best.
- **C: hyperfine, for whole programs.** C has no common benchmark library, and C
  programmers often use Google Benchmark through C++, or time whole programs with
  hyperfine, which runs a command many times, with `--warmup` for runs that aren't
  timed, and reports the mean, the spread, and how two commands compare.
- **JavaScript and TypeScript: tinybench or mitata.** Libraries from npm. Node has none
  of its own, though `node --cpu-prof` writes the profile of chapter 20.
- **Dart: `benchmark_harness`.** A package from the Dart team: a class that extends
  `BenchmarkBase`, with a `run` method, and a `report` method that times it and prints
  the result.
- **Kotlin: JMH.** The Java Microbenchmark Harness, from the OpenJDK project, through
  the kotlinx-benchmark plugin for Gradle. It runs each benchmark in a fresh JVM, with
  warm-up rounds for the JIT, and its `Blackhole` takes results so that the JIT can't
  remove the work. It's the most careful of these, because the JVM gives it the most to
  be careful about.

A profiler, from chapter 20, and a benchmark answer different questions: the profiler
says where a program spends its time, and the benchmark says how long one piece takes,
and whether a change made it faster. Profile first, to find the piece that's worth
benchmarking, then benchmark it before and after each change.

---

## 24.8 Noise, and comparing runs

The `±` in example 02's output was ±1% for some sizes and ±47% for others, on a machine
that had nothing else to do. Two runs of the same code take different times because of
everything else that's going on: other programs and the operating system take turns on
the processor, the processor changes its clock speed with its temperature and its load,
the garbage collector runs when it decides to, and the layout of memory, which changes
from run to run, changes which data share a cache line. On a virtual machine in a cloud,
other customers' programs share the hardware too.

So a single time for "before" and one for "after" can't say whether a change made code
faster. Running each several times, and comparing the two sets of times, can. Here's the
Go benchmark above, run ten times, then run ten times again, with nothing changed, and
the two runs compared by exercise 24.2's `benchcmp`:

```text
$ go test -bench . -count 10 > old.txt
$ go test -bench . -count 10 > new.txt
$ benchcmp old.txt new.txt
name                     old time/op   new time/op   delta
Contains/slice/n=10-4    4.00ns ± 44%  4.12ns ± 83%  ~      (p=0.393 n=10+10)
Contains/map/n=10-4      6.04ns ± 26%  5.71ns ± 27%  ~      (p=0.579 n=10+10)
Contains/slice/n=1000-4  378ns ± 16%   343ns ± 48%   ~      (p=0.393 n=10+10)
Contains/map/n=1000-4    5.91ns ± 33%  5.73ns ± 65%  ~      (p=0.393 n=10+10)
```

The medians moved by up to 9%, but the times of the two runs were mixed together, and
the `~` says that the difference is what noise would give. Then, with the slice sorted,
and `slices.Contains` replaced by `slices.BinarySearch`:

```text
$ benchcmp old.txt sorted.txt
name                     old time/op   new time/op   delta
Contains/slice/n=10-4    4.00ns ± 44%  3.91ns ± 51%  ~        (p=0.853 n=10+10)
Contains/map/n=10-4      6.04ns ± 26%  6.39ns ± 34%  ~        (p=0.853 n=10+10)
Contains/slice/n=1000-4  378ns ± 16%   9.81ns ± 23%  -97.41%  (p=0.000 n=10+10)
Contains/map/n=1000-4    5.91ns ± 33%  6.52ns ± 49%  ~        (p=0.247 n=10+10)
```

Binary search made no difference that could be told from noise with 10 items, and cut
the time by 97% with 1,000. Go's own tool for this is benchstat, from
`golang.org/x/perf`, which does the same test, and the same comparison works for any
language's benchmarks, once their times are in a file.

A few habits make the noise smaller, and the comparison fairer:

- **The same machine, the same build.** Compare runs from one machine, with the same
  compiler flags, and with the laptop plugged in. Run "before" and "after" one after the
  other, or better, take turns between them, so that whatever drifts during the runs
  drifts for both.
- **A quiet machine.** Close what you can. On Linux, `taskset` can keep a benchmark on
  one core, and the `performance` CPU governor keeps the processor at its top speed
  rather than changing it with the load.
- **Enough runs.** As exercise 24.2 shows, with 3 runs on each side, no change can be
  called real, however large; 10 is a common choice.
- **Not too many questions.** With p ≤ 0.05 as the line, up to 1 benchmark in 20 that
  didn't change at all will look as if it did. With a hundred benchmarks, expect a few
  false alarms, and check a surprise by running it again.

That's also why benchmarks in CI, which chapter 19 left for this chapter, need care. CI
runs on shared machines whose speed changes from job to job, so a test that fails when a
benchmark takes more than a fixed time is a flaky test. Projects that track performance
in CI do some of these: run the old and the new code in the same job, on the same
machine, and compare them with a test like exercise 24.2's; count instructions instead
of time, with Valgrind's Cachegrind or the processor's own counters, which change far
less from run to run than time does; and fail only on large changes, keeping a history
of each benchmark to look at by eye.

---

## 24.9 When big O and the clock disagree

Big O counts steps, and treats every step as the same. On a real machine, some steps
take a hundred times as long as others, and that's where the measurements part company
with the counts. Each of these was measured on the same machine as section 24.5, and
each is the subject of an earlier chapter that sent its question here.

**Small n, and constants.** Big O is about large n, and for small n, the constant in
front decides. Example 02's list beat the hash set with one item in six of the eight
languages, and with 16 items in Rust. Library sorts use the same fact: libstdc++'s
`std::sort` sorts stretches of fewer than 16 items with insertion sort, which is O(n²),
and the merge sorts in Python and Java sort short runs of a few dozen items with
insertion sort before they merge them, because for so few items, its small constant
beats merge sort's smaller growth.

**Memory, and caches.** Reading a number from memory that isn't in the processor's
caches takes about 100 nanoseconds, a few hundred times as long as adding two numbers.
The caches load memory 64 bytes at a time, a **cache line**, and the processor guesses
which lines will be needed next when it sees memory being read in order. So the order of
the reads matters as much as how many there are. Adding up 16 million `int`s in C,
reading them through an array of their indexes, took 1.3 ns per number with the indexes
in order, and 7.9 ns with the same indexes shuffled: six times as long, for the same
steps. With a million `int`s, 4 MB, it was 0.6 ns and 2.7, and with 65,536, 256 KB,
which fits in the caches, 0.4 and 0.5. That's why a linked list, chapter 26's subject,
is slower to walk than an array of the same length, since each node can be anywhere, and
why JavaScript's set lookups in section 24.5 took 12 ns at a thousand numbers and 42 at
a million.

**Static and dynamic dispatch.** Chapter 13 showed two ways to call a method on a value
whose type varies: generics, which the compiler makes a copy of for each type, and
dynamic dispatch, through a table of function pointers, a `dyn Trait`, a virtual method,
or an interface. Adding up the areas of a million shapes in Rust, the generic version
took 0.7 ns per shape. With `&dyn Shape` pointing at the same squares, it took 2.8 ns,
since each call goes through a pointer, and can't be inlined into the loop, and with a
`Box<dyn Shape>` for each of a random mix of squares and circles, 7.5 ns, since the
processor can't guess which function each call goes to. An `enum` of the two shapes,
with a `match`, took 4.8 ns on the same mix: one branch that's hard to guess, but no
call. A few nanoseconds a call matters only when the calls are many and small, which is
when it's worth choosing generics or an `enum` over `dyn`.

**Lazy and eager.** Chapter 14's lazy pipelines produce one item at a time, and its
eager ones a whole list at each step. In Python 3.13, `sum([x * x for x in range(n)])`,
with a million numbers, took 51 ms and used 40 MB at its peak, for the list, and
`sum(x * x for x in range(n))`, lazily, took 32 ms and used less than 1 KB. Laziness
wins by most when the pipeline can stop early: the first item over 10 in a list of a
million took 310 ns with `next` on a generator, and 24 ms with a list comprehension that
filtered all of them first. In Rust, a filter, a map, and a sum over ten million numbers
took 19 ms with iterators, 22 with a hand-written loop, and 37 with a `Vec` collected at
each step, so Rust's lazy iterators cost nothing over the loop. How much laziness saves
in time depends on the language and its version, so choose it for memory and for
stopping early, and measure before choosing it for speed.

**Work done while compiling.** Chapter 15 moved work into the compiler: a C++
`constexpr` table, a Rust `const` array built by a `const fn`, or code that a macro
writes, is computed while the program compiles, so it costs nothing when the program
runs. The cost moves to the build, which is usually the right trade for a table that
every run needs.

**Threads.** Chapter 16 split work across threads. Counting the numbers below three
million whose Collatz sequences take more than 100 steps, which is all arithmetic and no
shared memory, with Go's goroutines on 4 cores:

| Goroutines | Time | Speedup |
| --- | --- | --- |
| 1 | 820 ms | 1.00 |
| 2 | 420 ms | 1.95 |
| 3 | 286 ms | 2.87 |
| 4 | 223 ms | 3.68 |
| 8 | 228 ms | 3.59 |

That's close to the best there could be, until the cores run out, and eight goroutines
on four cores are no faster than four. Work that's less tidy gets less. If a fraction p
of the work can run in parallel, and the rest can't, then k cores can make it at most 1
/ ((1 − p) + p / k) times as fast, which is **Amdahl's law**: with 90% of it parallel,
no number of cores makes it more than 10 times as fast. And CPython's global interpreter
lock lets only one thread run Python code at a time, so the same count in Python took
1.46 s with one thread, 1.67 with two, and 1.60 with four. Python needs processes, or
the free-threaded build that Python 3.13 added as an experiment, for that kind of work.

**Hash tables under attack.** A hash table's O(1) is an average, over keys that spread
out across its slots. Keys that all land in the same slot make every lookup O(n), and
someone who knows the hash function can choose such keys, and send them to a server as,
say, the names of a form's fields. So Python randomizes the hash of its strings for each
run of the interpreter, Rust's `HashMap` and Go's maps hash with a key chosen at random,
and Java's `HashMap` turns a slot that has too many keys into a small balanced tree,
which is O(log n). That's part of why Rust's `HashSet` was slower than C's simple table
in section 24.5: it pays for SipHash, which resists that attack, on every lookup.

---

## 24.10 Why each language looks the way it does

- **C** shows every cost, because the program writes every loop, and hides almost none:
  there's no list that grows by itself, no hash table in the standard library, and no
  benchmark tool. Its one famous hidden cost is `strlen`, which reads to the `'\0'`,
  since a C string is only bytes with a `'\0'` after them, a convention that C took from
  B, the language it grew out of. GCC and Clang optimize hard at `-O2`, so a benchmark
  in C has to make its result count, or the compiler deletes the work, as section 24.5
  showed.
- **C++** promises that what you don't use costs nothing, and its standard says how much
  each operation costs: `push_back` is amortized constant time, `std::sort` makes O(n
  log n) comparisons, and `std::list::size` is O(1). Its `unordered_map` keeps each
  entry in a node of its own, because the standard promises that an entry stays where it
  is while the table grows, and that makes it slower than tables that keep entries in
  one array, which is why many projects use other hash tables. Benchmarks come from
  libraries, such as Google Benchmark.
- **Rust** aims for abstractions that cost nothing over the code you'd write by hand,
  which its iterators manage, as section 24.9 measured, and its standard library's
  documentation gives the cost of most operations. `std::hint::black_box` became stable
  in Rust 1.66, but the built-in `#[bench]` has stayed unstable, so the ecosystem
  settled on Criterion. Its `HashMap` chooses safety over speed by default, with SipHash
  and a random key, and takes another hasher when a program knows its keys aren't an
  attacker's.
- **Go** put benchmarks in `go test` from Go 1, next to tests, so that every Go project
  has the same way to write and run them, and the same text format, which benchstat
  reads. Its strings can't change, so `+=` copies, and `strings.Builder`, added in Go
  1.10, is the way to build one. Goroutines make splitting work across cores cheap to
  write, which is why the threads measurement in section 24.9 is in Go.
- **Python** runs each operation through its interpreter, which costs tens of
  nanoseconds, so the idiom is to hand the loop to a built-in that's written in C:
  `sum`, `sorted`, `set`, `"".join`, and `in` on a set. `timeit` has been in the
  standard library since Python 2.3, and the Python wiki's TimeComplexity page gives the
  cost of each operation on the built-in types. The global interpreter lock keeps
  threads from running Python code at the same time, which Python 3.13's free-threaded
  build began to change.
- **JavaScript**'s costs are the engine's, not the language's: the standard says what
  `+=` and `includes` do, and V8 decides how, with ropes, kinds of arrays, and a JIT
  compiler that can speed code up many times after it has run a while. Browsers made
  `performance.now` coarser in 2018, after the Spectre attacks showed that a precise
  clock could read the processor's caches.
- **TypeScript** compiles to JavaScript and erases its types, so its costs at run time
  are JavaScript's, and the time that its types take is the compiler's.
- **Dart** runs with a JIT compiler under `dart run`, as this book does, and compiles
  ahead of time with `dart compile exe` for programs that are shipped, and the two can
  take different times for the same code. A benchmark should say which it measured, and
  measure the one that users will run.
- **Kotlin** on the JVM has the most going on under a benchmark: a JIT compiler that
  compiles hot code twice, first quickly and then well, a garbage collector, and
  optimizations that can remove allocations and whole loops. That's why the JVM has the
  most careful benchmark tool, JMH, written by the people who work on the JVM's
  performance, and why a hand-written benchmark on the JVM needs a long warm-up.

---

## 24.11 Pitfalls

| Language | Mistake | What happens |
| --- | --- | --- |
| All | Timing with the time of day, such as `time.time()` or `Date.now()` | The clock can jump when the system syncs it, and a time comes out negative or far too long |
| All | Timing one run of something that takes nanoseconds | The time is mostly the clock's resolution and the time it takes to read it |
| All | Timing the first run only | It includes the JIT, the caches warming up, and memory being touched for the first time |
| All | Comparing two single runs | The difference is as likely to be noise as a change; compare several runs of each, as exercise 24.2 does |
| All | Benchmarking a debug build | `-O0`, `cargo run` without `--release`, and the like can be ten times slower, and differently so |
| All | Testing a small n only | An O(n²) algorithm looks fine on 100 items and takes hours on a million |
| All | A benchmark with a fixed time limit in CI | A flaky test, since shared CI machines change speed from job to job |
| C | A result that's never used | GCC and Clang delete the work, and the benchmark times nothing |
| C | `strlen` in a loop's condition, or `strcat` in a loop | Each call reads the whole string, so the loop is O(n²) |
| C++ | `s = s + piece` in a loop | A copy of `s` each time: O(n²). Use `s += piece` |
| C++ | `std::unordered_map` without `reserve`, when the size is known | Rehashing as it grows, many times over for a large table |
| Rust | Timing a build from `cargo run` or `cargo build` without `--release` | Debug builds don't optimize, and can be many times slower |
| Rust | `HashMap` with the default hasher for a hot table of trusted keys | SipHash's cost on every lookup, where a faster hasher would do |
| Go | `s += piece` in a loop | A copy of `s` each time; use `strings.Builder` |
| Go | Slow setup before a `b.N` loop, with no `b.ResetTimer()` after it | The setup is timed with the work; `b.Loop` starts the timer itself |
| Python | `x in items` on a list in a loop | O(n) for each, O(n²) in all; use a `set` |
| Python | `items.insert(0, x)` or `items.pop(0)` in a loop | Every item moves; use `collections.deque` |
| Python | CPU-bound work split across threads | No faster, and often slower, because of the global interpreter lock |
| JavaScript | `performance.now()` in a browser, for something short | Its resolution is coarsened to a few microseconds or more |
| JavaScript | `arr.shift()` or `arr.unshift(x)` in a loop | May move every item each time |
| Dart | Timing under `dart run` and shipping `dart compile exe` | The JIT's and the AOT compiler's times can differ |
| Kotlin | Timing a loop with `System.nanoTime()` and no warm-up | The first runs are interpreted, and the JIT may then remove an unused result's whole loop |
| Kotlin | `s += piece` in a loop | A copy of `s` each time; use `buildString` |

---

## 24.12 Idiom check

**C: keep the length, and use the result.** Keep a length with every array and every
string you build, so that appending never has to search for the end, and grow buffers by
doubling. Time with `clock_gettime(CLOCK_MONOTONIC)`, build with `-O2` as you'll ship,
and make every benchmark's result count, by printing it or checking it.

**C++: `reserve`, `+=`, and the standard's guarantees.** Call `reserve` on a `vector`,
`string`, or `unordered_map` when you know the size, append to strings with `+=`, and
pick containers by the costs that the standard gives them. Time with
`std::chrono::steady_clock`, and use Google Benchmark, with `DoNotOptimize`, for
anything you'll time more than once.

**Rust: iterators, `with_capacity`, and Criterion.** Write pipelines with iterators,
which cost no more than loops, give `Vec::with_capacity` and `String::with_capacity` the
size when you know it, and build strings with `push_str` or `write!`. Time with
`Instant`, pass inputs and results through `std::hint::black_box`, and use Criterion,
with `cargo bench`, which builds with optimizations.

**Go: `strings.Builder`, capacities, and `go test -bench`.** Build strings with
`strings.Builder`, give `make` a capacity when you know it, and use a map for lookups.
Write benchmarks as `Benchmark` functions with `b.Loop`, run them with `-count 10`, and
compare runs with benchstat.

**Python: let the built-ins loop.** Use `set` and `dict` for lookups, `"".join` for
strings, `collections.deque` for work at both ends, and built-ins such as `sum`,
`sorted`, and `any` over loops written in Python. Time with `time.perf_counter_ns`, and
use `timeit` for small things, or `pyperf` for anything you'll compare over time.

**JavaScript: `Set`, `Map`, `join`, and a warm-up.** Use a `Set` or a `Map` for lookups,
not `includes` on an array, and build long strings with an array and `join`, or trust
V8's ropes for short ones. Time with `performance.now`, run the code many times before
timing it, and use a library such as tinybench, which does both.

**TypeScript: as JavaScript.** The same costs and the same tools; the types change
nothing about how long code takes.

**Dart: `StringBuffer`, `Set`, and the build you'll ship.** Use a `Set` or a `Map` for
lookups, `StringBuffer` for strings, and `ListQueue` for work at both ends. Time with
`Stopwatch`, warm up before timing under the JIT, and benchmark the AOT build, with
`benchmark_harness`, for code that will ship compiled.

**Kotlin: `buildString`, `HashSet`, and JMH.** Build strings with `buildString`, use a
`HashSet` or a `HashMap` for lookups, and `ArrayDeque` for work at both ends. Time with
`measureTime` or `System.nanoTime`, and for anything that matters, use JMH through
kotlinx-benchmark, which knows how the JIT can fool a benchmark.

---

## 24.13 Exercises

| # | Exercise | Practises |
| --- | --- | --- |
| 1 | [Grow a list](exercises/01-grow/) | Amortized cost, by simulating the growth rules of five languages' lists, and growing by a fixed amount, which is quadratic |
| 2 | [Compare benchmark runs](exercises/02-benchcmp/) | Medians, spreads, and a rank-sum test for telling a change from noise, with counting that has to be polynomial rather than exponential |
| 3 | [Find the repeats](exercises/03-repeats/) | Hash tables and sliding windows, to do in one pass over a million values what the plain way does in minutes |

```sh
python3 tools/check.py 24                     # your code, every language
python3 tools/check.py 24 --lang go,python    # some languages
python3 tools/check.py 24 --solutions         # the solutions, and the examples
```

Each test gives the program its input on standard input, or, for exercise 24.2, the
names of two files that the test puts in the folder it runs in, and checks what it
prints on standard output, its exit status, and for the tests that expect an error, what
it prints on standard error. The examples print their times on standard error, and their
tests have no expected standard error, so that only what doesn't change from run to run
is checked. Exercises 24.2 and 24.3 have large tests that a slow algorithm won't finish
within the checker's time limit of 20 seconds. The starters print nothing and exit with
0, so they fail at once.

**Stretch:** take a program you've written for an earlier chapter, find its slowest part
with a profiler, as in chapter 20, and write a benchmark for that part with your
language's tool from section 24.7. Make it faster, run the benchmark ten times before
and ten times after, and compare the two with your `benchcmp` from exercise 24.2. Did
the change make a difference that the test can tell from noise?

---

Previous: [Chapter 23: FFI and interop](../23-ffi-and-interop/) ·
Next: [Chapter 25: Arrays, strings, hashing](../25-arrays-strings-and-hashing/)
