# Chapter 25: Arrays, strings, hashing

Arrays, strings, and hash tables are the three data structures that almost every program
uses, and chapter 7 showed how to use each language's. This chapter is about what's
inside them, and about the algorithms that the inside makes possible. An array is a
block of memory with its items side by side, so the computer can work out where any one
of them is, and that one fact gives you two-dimensional arrays in one block and sums of
any range in two lookups. A string is an array too, but of bytes in some languages, of
UTF-16 code units in others, and of whole characters only in Python, so `s[i]` means
three different things across the nine languages. And a hash table is an array whose
index is worked out from a key, by a hash function, which is the idea behind finding a
key among millions in a step or two, and behind finding text without comparing it letter
by letter.

The chapter's three examples, in all nine languages, answer sums over rectangles of a
grid from a table of running totals, search text in two ways and count the work each
does, and build a hash table from nothing, with a good hash function and a poor one.
Then it opens up each language's own map: chains of nodes in C++ and Java, open
addressing with a separate index in Python and Dart, and Swiss tables, which check eight
or sixteen slots at once, in Go and Rust.

**Languages:** all nine · **Time:** about 3 hours

| You will learn | Why it matters later |
| --- | --- |
| How an array finds its items, and how one block holds a grid | Graphs (chapter 28), stored as arrays of neighbors, and linear algebra (chapter 43) |
| Prefix sums: totals of any range, or any rectangle, in O(1) | Recursion, backtracking, dynamic programming (chapter 30), which fill tables like these |
| What `s[i]` and a string's length mean in each language, and what they cost | Text handling in web servers (chapter 37) |
| Searching text, and a rolling hash that makes each step O(1) | Sorting and searching (chapter 29) |
| Hash functions, collisions, chaining, and open addressing with tombstones | Linked lists, stacks, queues (chapter 26), whose nodes chaining uses, and design problems (chapter 31) |
| How each language's map is built, and how to make your own types into keys | Schema design and query performance (chapter 33), where an index does for a table what a map does for a list |

---

## 25.1 The concept: an index you can compute

**An array is arithmetic.** Its items are all the same size, side by side, so item i is
at the start plus i times that size. Reading item 5 or item 5,000,000 is one
multiplication and one load, which is why indexing is O(1), and why inserting at the
front is O(n): to make room, every item after it moves. A grid of R rows and C columns
fits in one block too, row after row, with the cell in row r and column c at r × C + c.
That's **row-major** order, and it's how C lays out a two-dimensional array.

**A string is an array of code units.** Chapter 6 showed the three answers to "what is a
character?": bytes of UTF-8, 16-bit code units of UTF-16, and Unicode code points. Each
language's string is an array of one of them, and its length and its `s[i]` count in
those units:

- **Bytes**, usually UTF-8: C, C++, Rust, and Go. `é` is 2 of them, and `😀` is 4.
- **UTF-16 code units**: JavaScript, TypeScript, Dart, and Kotlin. `é` is 1, and `😀`,
  which is past U+FFFF, is 2, a **surrogate pair**.
- **Code points**: Python. `é` is 1, and so is `😀`.

Only in Python is "the i-th character" one step. Everywhere else, characters take one,
two, three, or four units, so finding the i-th one means counting from the start, which
is O(n). Searching, splitting, and comparing work fine on the units, though, and the
fast algorithms for them, such as the ones in section 25.5, work on bytes.

**A hash table is an array indexed by a key.** A **hash function** turns a key into a
number, always the same number for the same key, and the table uses that number, modulo
the length of its array, as an index. Two keys can land in the same slot, which is a
**collision**, and the birthday problem, from exercise 24.3, says they will long before
the array is full: with 2048 slots, 54 keys give an even chance of two in one slot. So a
hash table is two choices, a hash function that spreads keys well and a way to handle
collisions:

- **Chaining**: each slot holds a list of the keys that landed there.
- **Open addressing**: each slot holds one key, and a key whose slot is taken goes in
  another, found by a fixed rule, such as the next slot along.

Either way, if the hash spreads keys well and the table grows as it fills, a lookup
looks at a few slots on average, however many keys there are, which is O(1). If the hash
is poor, or an attacker chooses keys that collide, as in section 24.9, every key lands
in a few slots, and a lookup is a search through all of them, which is O(n).

---

## 25.2 What each language gives you

| Language | A string is an array of | `"😀"` has length | Its hash map | How the map handles collisions | Its default hash for strings |
| --- | --- | --- | --- | --- | --- |
| C | `char`, bytes | 4, from `strlen` | None | Your choice | None |
| C++ | `char`, bytes | 4 | `std::unordered_map` | Chaining, which the standard's interface all but requires | In GCC, MurmurHash2, with a fixed seed |
| Rust | `u8`, bytes, always valid UTF-8 | 4 | `HashMap` | Open addressing: a Swiss table, from the hashbrown crate | SipHash-1-3, with random keys |
| Go | `byte`, usually UTF-8 | 4 | `map[K]V` | Open addressing: a Swiss table, since Go 1.24 | The runtime's, with a random seed for each map |
| Python | Code points | 1 | `dict` | Open addressing, in an index that points into an array of entries in insertion order | SipHash-1-3, with a random key for each run |
| JavaScript | UTF-16 code units | 2 | `Map` | Not given: the standard asks only for insertion order, and for lookups that are faster than a search on average | Not visible |
| TypeScript | As JavaScript | 2 | As JavaScript | As JavaScript | As JavaScript |
| Dart | UTF-16 code units | 2 | `Map`, which is a `LinkedHashMap` | Open addressing, in an index that points into a list of entries in insertion order | The VM's `String.hashCode` |
| Kotlin | UTF-16 code units, on the JVM | 2 | `HashMap`, and `mutableMapOf`, which is a `LinkedHashMap` | Chaining, and a bucket with 8 or more keys becomes a balanced tree | `s[0] × 31^(n−1) + … + s[n−1]`, in 32 bits |

The fifth column is what section 25.8 opens up, and the last is what section 24.9 was
about: Rust's SipHash, and Python's and Go's random seeds, keep an attacker from
choosing keys that collide. Java's and Kotlin's string hash is the opposite: it's the
same on every run, and it's simple enough that `"Aa"` and `"BB"` both hash to 2112, so a
list of keys that all collide is easy to make. Java's tree bins, which section 25.8
shows, are its defense: a bucket that grows long turns into a balanced tree, so even
keys that all collide are found in O(log n).

Strings are arrays of bytes in C, C++, Rust, and Go, the four languages closest to the
machine, though only Rust promises that the bytes are UTF-8. JavaScript and Java chose
16-bit units in the 1990s, when Unicode expected 65,536 characters to be enough, as
section 6.9 told; Kotlin inherits Java's strings, and Dart, built to compile to
JavaScript, matches JavaScript's. Python 3 is the only one of the nine that indexes by
code point, and section 25.4 shows what that costs.

---

## 25.3 Arrays: a grid in one block, and prefix sums

Example 01 reads a grid of whole numbers, then answers questions about it: what do the
cells of this rectangle add up to? The first line gives the rows and columns, the next
lines the rows, and each line after them a rectangle, as the row and column of its top
left and bottom right corners, counting from 1:

```text
$ printf '3 4\n1 2 3 4\n5 6 7 8\n9 10 11 12\n1 1 3 4\n2 2 3 3\n1 2 2 3\n' | grid
grid: 3 rows, 4 columns
rows 1 to 3, columns 1 to 4: 78
rows 2 to 3, columns 2 to 3: 34
rows 1 to 2, columns 2 to 3: 18
```

Adding up the cells for each question would take as many steps as the rectangle has
cells, up to a million. The program does it in four lookups instead, with a
**summed-area table**: `sums[r][c]` is the total of every cell above row r and left of
column c. Build it once, row by row, and the total of any rectangle is the table at its
bottom right corner, less what's above the rectangle and what's left of it, plus the
part above and left of it, which those two both took away. The table has one more row
and one more column than the grid, all zeros, so that a rectangle at the top or left
edge needs no special case:

**C**

```c
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one block of
// memory, so that each answer takes four lookups however big the rectangle is.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_CELLS = 1000000 };
static const long long LIMIT = 1000000000;  // the largest a cell can be, either way

// Reads the whole numbers on a line into out, up to max of them, and returns how many
// there were, which can be more than max, or -1 if a word isn't one from -LIMIT to
// LIMIT.
static long numbers(char *line, long long *out, long max) {
    long count = 0;
    for (char *word = strtok(line, " \t\r\n"); word; word = strtok(NULL, " \t\r\n")) {
        const char *digits = word[0] == '-' ? word + 1 : word;
        size_t length = strlen(digits);
        if (length == 0 || length > 10 || strspn(digits, "0123456789") != length) {
            return -1;
        }
        long long n = strtoll(word, NULL, 10);
        if (n < -LIMIT || n > LIMIT) {
            return -1;
        }
        if (count < max) {
            out[count] = n;
        }
        count++;
    }
    return count;
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    long long size[2];
    if (getline(&line, &capacity, stdin) < 0 || numbers(line, size, 2) != 2) {
        fprintf(stderr, "grid: line 1: expected ROWS COLUMNS\n");
        free(line);
        return 1;
    }
    long long rows = size[0], cols = size[1];
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        fprintf(stderr, "grid: line 1: expected 1 to %d cells\n", MAX_CELLS);
        free(line);
        return 1;
    }

    // sums[r][c] is the sum of the cells above row r and left of column c, counting
    // from 0, so row 0 and column 0 are all zeros, and no rectangle needs a special
    // case at the edge. The memory is one block, row after row, and sums is a pointer
    // to an array of cols + 1 numbers, a type whose size is only known when the program
    // runs. So C works out where sums[r][c] is, r * (cols + 1) + c numbers from the
    // start.
    long long (*sums)[cols + 1] = calloc((size_t)rows + 1, sizeof *sums);
    long long *cells = malloc((size_t)cols * sizeof *cells);
    if (!sums || !cells) {
        fprintf(stderr, "grid: out of memory\n");
        free(line);
        free(sums);
        free(cells);
        return 1;
    }
    for (long long r = 0; r < rows; r++) {
        if (getline(&line, &capacity, stdin) < 0 || numbers(line, cells, cols) != cols) {
            fprintf(stderr, "grid: line %lld: expected %lld whole number%s\n", r + 2, cols,
                    cols == 1 ? "" : "s");
            free(line);
            free(sums);
            free(cells);
            return 1;
        }
        for (long long c = 0; c < cols; c++) {
            sums[r + 1][c + 1] = cells[c] + sums[r][c + 1] + sums[r + 1][c] - sums[r][c];
        }
    }
    printf("grid: %lld rows, %lld columns\n", rows, cols);

    int status = 0;
    long long number = rows + 1;
    while (getline(&line, &capacity, stdin) >= 0) {
        number++;
        if (strspn(line, " \t\r\n") == strlen(line)) {
            continue;
        }
        long long corners[4] = {0};
        if (numbers(line, corners, 4) != 4) {
            corners[0] = 0;  // which is never inside the grid
        }
        long long r1 = corners[0], c1 = corners[1], r2 = corners[2], c2 = corners[3];
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            fprintf(stderr,
                    "grid: line %lld: expected ROW COLUMN ROW COLUMN, the top left and "
                    "bottom right corners of a rectangle in the grid\n",
                    number);
            status = 1;
            continue;
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        long long total = sums[r2][c2] - sums[r1 - 1][c2] - sums[r2][c1 - 1] + sums[r1 - 1][c1 - 1];
        printf("rows %lld to %lld, columns %lld to %lld: %lld\n", r1, r2, c1, c2, total);
    }
    free(line);
    free(sums);
    free(cells);
    return status;
}
```

**C++**

```cpp
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat vector, so
// that each answer takes four lookups however big the rectangle is.
#include <charconv>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr long long MAX_CELLS = 1'000'000;
constexpr long long LIMIT = 1'000'000'000;  // the largest a cell can be, either way

// The whole numbers on a line, or nothing if a word isn't one from -LIMIT to LIMIT.
std::optional<std::vector<long long>> numbers(const std::string& line) {
    std::vector<long long> out;
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
        std::string_view digits = word;
        if (digits.starts_with('-')) {
            digits.remove_prefix(1);
        }
        if (digits.empty() || digits.size() > 10 ||
            digits.find_first_not_of("0123456789") != std::string_view::npos) {
            return std::nullopt;
        }
        long long n = 0;
        std::from_chars(word.data(), word.data() + word.size(), n);
        if (n < -LIMIT || n > LIMIT) {
            return std::nullopt;
        }
        out.push_back(n);
    }
    return out;
}

}  // namespace

int main() {
    std::string line;
    std::optional<std::vector<long long>> size;
    if (std::getline(std::cin, line)) {
        size = numbers(line);
    }
    if (!size || size->size() != 2) {
        std::cerr << "grid: line 1: expected ROWS COLUMNS\n";
        return 1;
    }
    long long rows = (*size)[0], cols = (*size)[1];
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        std::cerr << "grid: line 1: expected 1 to " << MAX_CELLS << " cells\n";
        return 1;
    }

    // sums[r * width + c] is the sum of the cells above row r and left of column c,
    // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    // special case at the edge. One flat vector, row after row, is a two-dimensional
    // array: the cell in row r and column c is r * width + c from the start, which `at`
    // works out.
    long long width = cols + 1;
    std::vector<long long> sums((rows + 1) * width);
    auto at = [&](long long r, long long c) -> long long& { return sums[r * width + c]; };
    for (long long r = 0; r < rows; r++) {
        std::optional<std::vector<long long>> cells;
        if (std::getline(std::cin, line)) {
            cells = numbers(line);
        }
        if (!cells || static_cast<long long>(cells->size()) != cols) {
            std::cerr << "grid: line " << r + 2 << ": expected " << cols << " whole number"
                      << (cols == 1 ? "" : "s") << "\n";
            return 1;
        }
        for (long long c = 0; c < cols; c++) {
            at(r + 1, c + 1) = (*cells)[c] + at(r, c + 1) + at(r + 1, c) - at(r, c);
        }
    }
    std::cout << "grid: " << rows << " rows, " << cols << " columns\n";

    int status = 0;
    long long number = rows + 1;
    while (std::getline(std::cin, line)) {
        number++;
        if (line.find_first_not_of(" \t\r") == std::string::npos) {
            continue;
        }
        auto corners = numbers(line).value_or(std::vector<long long>{});
        if (corners.size() != 4) {
            corners.assign(4, 0);  // which is never inside the grid
        }
        long long r1 = corners[0], c1 = corners[1], r2 = corners[2], c2 = corners[3];
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            std::cerr << "grid: line " << number
                      << ": expected ROW COLUMN ROW COLUMN, the top left and bottom right "
                         "corners of a rectangle in the grid\n";
            status = 1;
            continue;
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        long long total = at(r2, c2) - at(r1 - 1, c2) - at(r2, c1 - 1) + at(r1 - 1, c1 - 1);
        std::cout << "rows " << r1 << " to " << r2 << ", columns " << c1 << " to " << c2
                  << ": " << total << "\n";
    }
    return status;
}
```

**Rust**

```rust
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat Vec, so
// that each answer takes four lookups however big the rectangle is.
use std::io::{self, Read};
use std::ops::{Index, IndexMut};
use std::process::ExitCode;

const MAX_CELLS: usize = 1_000_000;
const LIMIT: i64 = 1_000_000_000; // the largest a cell can be, either way

/// A two-dimensional table of numbers in one flat Vec, row after row: the number in row
/// r and column c is r * width + c from the start. Index and IndexMut let callers write
/// table[(r, c)] for it.
struct Table {
    width: usize,
    cells: Vec<i64>,
}

impl Table {
    fn new(rows: usize, cols: usize) -> Table {
        Table {
            width: cols,
            cells: vec![0; rows * cols],
        }
    }
}

impl Index<(usize, usize)> for Table {
    type Output = i64;
    fn index(&self, (r, c): (usize, usize)) -> &i64 {
        &self.cells[r * self.width + c]
    }
}

impl IndexMut<(usize, usize)> for Table {
    fn index_mut(&mut self, (r, c): (usize, usize)) -> &mut i64 {
        &mut self.cells[r * self.width + c]
    }
}

/// The whole numbers on a line, or None if a word isn't one from -LIMIT to LIMIT.
fn numbers(line: &str) -> Option<Vec<i64>> {
    line.split_ascii_whitespace()
        .map(|word| {
            let digits = word.strip_prefix('-').unwrap_or(word);
            if digits.is_empty() || digits.len() > 10 || !digits.bytes().all(|b| b.is_ascii_digit())
            {
                return None;
            }
            word.parse::<i64>().ok().filter(|n| n.abs() <= LIMIT)
        })
        .collect()
}

fn main() -> ExitCode {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        eprintln!("grid: the input isn't UTF-8 text");
        return ExitCode::FAILURE;
    }
    let lines: Vec<&str> = input.lines().collect();

    let size = lines.first().and_then(|line| numbers(line));
    let Some(&[rows, cols]) = size.as_deref() else {
        eprintln!("grid: line 1: expected ROWS COLUMNS");
        return ExitCode::FAILURE;
    };
    if rows < 1 || cols < 1 || rows * cols > MAX_CELLS as i64 {
        eprintln!("grid: line 1: expected 1 to {MAX_CELLS} cells");
        return ExitCode::FAILURE;
    }
    let (rows, cols) = (rows as usize, cols as usize);

    // sums[(r, c)] is the sum of the cells above row r and left of column c, counting
    // from 0, so row 0 and column 0 are all zeros, and no rectangle needs a special
    // case at the edge.
    let mut sums = Table::new(rows + 1, cols + 1);
    for r in 0..rows {
        let cells = lines.get(r + 1).and_then(|line| numbers(line));
        let Some(cells) = cells.filter(|cells| cells.len() == cols) else {
            let plural = if cols == 1 { "" } else { "s" };
            eprintln!("grid: line {}: expected {cols} whole number{plural}", r + 2);
            return ExitCode::FAILURE;
        };
        for (c, cell) in cells.into_iter().enumerate() {
            sums[(r + 1, c + 1)] = cell + sums[(r, c + 1)] + sums[(r + 1, c)] - sums[(r, c)];
        }
    }
    println!("grid: {rows} rows, {cols} columns");

    let mut status = ExitCode::SUCCESS;
    for (number, line) in lines.iter().enumerate().skip(rows + 1) {
        if line.trim().is_empty() {
            continue;
        }
        let corners = match numbers(line).as_deref() {
            Some(&[r1, c1, r2, c2])
                if 1 <= r1
                    && r1 <= r2
                    && r2 <= rows as i64
                    && 1 <= c1
                    && c1 <= c2
                    && c2 <= cols as i64 =>
            {
                Some([r1, c1, r2, c2].map(|n| n as usize))
            }
            _ => None,
        };
        let Some([r1, c1, r2, c2]) = corners else {
            eprintln!(
                "grid: line {}: expected ROW COLUMN ROW COLUMN, the top left and bottom \
                 right corners of a rectangle in the grid",
                number + 1
            );
            status = ExitCode::FAILURE;
            continue;
        };
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        let total =
            sums[(r2, c2)] - sums[(r1 - 1, c2)] - sums[(r2, c1 - 1)] + sums[(r1 - 1, c1 - 1)];
        println!("rows {r1} to {r2}, columns {c1} to {c2}: {total}");
    }
    status
}
```

**Go**

```go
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
```

**Python**

```python
# Reads a grid of whole numbers, then answers questions about it: what do the cells of
# this rectangle add up to? It builds a summed-area table first, in one flat list, so
# that each answer takes four lookups however big the rectangle is.
import sys

MAX_CELLS = 1_000_000
LIMIT = 1_000_000_000  # the largest a cell can be, either way


def numbers(line: str) -> list[int] | None:
    """The whole numbers on a line, or None if a word isn't one from -LIMIT to LIMIT."""
    out = []
    for word in line.split():
        digits = word.removeprefix("-")
        if not (digits.isascii() and digits.isdigit() and len(digits) <= 10):
            return None
        if abs(n := int(word)) > LIMIT:
            return None
        out.append(n)
    return out


def main() -> int:
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    lines = [line.removesuffix("\r") for line in lines]

    size = numbers(lines[0]) if lines else None
    if size is None or len(size) != 2:
        print("grid: line 1: expected ROWS COLUMNS", file=sys.stderr)
        return 1
    rows, cols = size
    if rows < 1 or cols < 1 or rows * cols > MAX_CELLS:
        print(f"grid: line 1: expected 1 to {MAX_CELLS} cells", file=sys.stderr)
        return 1

    # sums[r * width + c] is the sum of the cells above row r and left of column c,
    # counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    # special case at the edge. One flat list, row after row, is a two-dimensional
    # array: the cell in row r and column c is r * width + c from the start.
    width = cols + 1
    sums = [0] * ((rows + 1) * width)
    for r in range(rows):
        cells = numbers(lines[r + 1]) if r + 1 < len(lines) else None
        if cells is None or len(cells) != cols:
            plural = "" if cols == 1 else "s"
            print(
                f"grid: line {r + 2}: expected {cols} whole number{plural}",
                file=sys.stderr,
            )
            return 1
        above, here = r * width, (r + 1) * width
        for c, cell in enumerate(cells):
            sums[here + c + 1] = (
                cell + sums[above + c + 1] + sums[here + c] - sums[above + c]
            )
    print(f"grid: {rows} rows, {cols} columns")

    status = 0
    for number in range(rows + 2, len(lines) + 1):
        line = lines[number - 1]
        if line.strip() == "":
            continue
        corners = numbers(line)
        if corners is None or len(corners) != 4:
            corners = [0, 0, 0, 0]
        r1, c1, r2, c2 = corners
        if not (1 <= r1 <= r2 <= rows and 1 <= c1 <= c2 <= cols):
            print(
                f"grid: line {number}: expected ROW COLUMN ROW COLUMN, the top left"
                " and bottom right corners of a rectangle in the grid",
                file=sys.stderr,
            )
            status = 1
            continue
        # Everything above and left of the bottom right corner, less what's above the
        # rectangle and what's left of it, plus what's above and left of it, which
        # those two both took away.
        total = (
            sums[r2 * width + c2]
            - sums[(r1 - 1) * width + c2]
            - sums[r2 * width + c1 - 1]
            + sums[(r1 - 1) * width + c1 - 1]
        )
        print(f"rows {r1} to {r2}, columns {c1} to {c2}: {total}")
    return status


if __name__ == "__main__":
    sys.exit(main())
```

**JavaScript**

```js
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat typed
// array, so that each answer takes four lookups however big the rectangle is.
import { readFileSync } from "node:fs";

const MAX_CELLS = 1_000_000;
const LIMIT = 1_000_000_000; // the largest a cell can be, either way

// The whole numbers on a line, or null if a word isn't one from -LIMIT to LIMIT.
function numbers(line) {
  const out = [];
  for (const word of line.split(/[ \t\r]+/)) {
    if (word === "") {
      continue;
    }
    if (!/^-?[0-9]{1,10}$/.test(word) || Math.abs(Number(word)) > LIMIT) {
      return null;
    }
    out.push(Number(word));
  }
  return out;
}

function main() {
  const lines = readFileSync(0, "utf8").split("\n");
  if (lines.at(-1) === "") {
    lines.pop(); // the input ended with a newline, or was empty
  }

  const size = lines.length > 0 ? numbers(lines[0]) : null;
  if (size === null || size.length !== 2) {
    console.error("grid: line 1: expected ROWS COLUMNS");
    return 1;
  }
  const [rows, cols] = size;
  if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
    console.error(`grid: line 1: expected 1 to ${MAX_CELLS} cells`);
    return 1;
  }

  // sums[r * width + c] is the sum of the cells above row r and left of column c,
  // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
  // special case at the edge. One flat array, row after row, is a two-dimensional
  // array: the cell in row r and column c is r * width + c from the start. A
  // Float64Array holds plain numbers side by side, and whole numbers are exact in it up
  // to 2^53, far more than a million cells of a billion each can add up to.
  const width = cols + 1;
  const sums = new Float64Array((rows + 1) * width);
  for (let r = 0; r < rows; r++) {
    const cells = r + 1 < lines.length ? numbers(lines[r + 1]) : null;
    if (cells === null || cells.length !== cols) {
      const plural = cols === 1 ? "" : "s";
      console.error(
        `grid: line ${r + 2}: expected ${cols} whole number${plural}`,
      );
      return 1;
    }
    const above = r * width;
    const here = (r + 1) * width;
    for (let c = 0; c < cols; c++) {
      sums[here + c + 1] =
        cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c];
    }
  }
  const out = [`grid: ${rows} rows, ${cols} columns`];

  let status = 0;
  for (let number = rows + 2; number <= lines.length; number++) {
    const line = lines[number - 1];
    if (line.trim() === "") {
      continue;
    }
    let corners = numbers(line);
    if (corners === null || corners.length !== 4) {
      corners = [0, 0, 0, 0]; // which is never inside the grid
    }
    const [r1, c1, r2, c2] = corners;
    if (
      !(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)
    ) {
      console.error(
        `grid: line ${number}: expected ROW COLUMN ROW COLUMN, the top left and bottom ` +
          "right corners of a rectangle in the grid",
      );
      status = 1;
      continue;
    }
    // Everything above and left of the bottom right corner, less what's above the
    // rectangle and what's left of it, plus what's above and left of it, which those
    // two both took away.
    const total =
      sums[r2 * width + c2] -
      sums[(r1 - 1) * width + c2] -
      sums[r2 * width + c1 - 1] +
      sums[(r1 - 1) * width + c1 - 1];
    out.push(`rows ${r1} to ${r2}, columns ${c1} to ${c2}: ${total}`);
  }
  process.stdout.write(out.join("\n") + "\n");
  return status;
}

process.exitCode = main();
```

**TypeScript**

```ts
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat typed
// array, so that each answer takes four lookups however big the rectangle is.
import { readFileSync } from "node:fs";

const MAX_CELLS = 1_000_000;
const LIMIT = 1_000_000_000; // the largest a cell can be, either way

// The whole numbers on a line, or null if a word isn't one from -LIMIT to LIMIT.
function numbers(line: string): number[] | null {
  const out: number[] = [];
  for (const word of line.split(/[ \t\r]+/)) {
    if (word === "") {
      continue;
    }
    if (!/^-?[0-9]{1,10}$/.test(word) || Math.abs(Number(word)) > LIMIT) {
      return null;
    }
    out.push(Number(word));
  }
  return out;
}

function main(): number {
  const lines = readFileSync(0, "utf8").split("\n");
  if (lines.at(-1) === "") {
    lines.pop(); // the input ended with a newline, or was empty
  }

  const size = lines.length > 0 ? numbers(lines[0]) : null;
  if (size === null || size.length !== 2) {
    console.error("grid: line 1: expected ROWS COLUMNS");
    return 1;
  }
  const [rows, cols] = size;
  if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
    console.error(`grid: line 1: expected 1 to ${MAX_CELLS} cells`);
    return 1;
  }

  // sums[r * width + c] is the sum of the cells above row r and left of column c,
  // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
  // special case at the edge. One flat array, row after row, is a two-dimensional
  // array: the cell in row r and column c is r * width + c from the start. A
  // Float64Array holds plain numbers side by side, and whole numbers are exact in it up
  // to 2^53, far more than a million cells of a billion each can add up to.
  const width = cols + 1;
  const sums = new Float64Array((rows + 1) * width);
  for (let r = 0; r < rows; r++) {
    const cells = r + 1 < lines.length ? numbers(lines[r + 1]) : null;
    if (cells === null || cells.length !== cols) {
      const plural = cols === 1 ? "" : "s";
      console.error(
        `grid: line ${r + 2}: expected ${cols} whole number${plural}`,
      );
      return 1;
    }
    const above = r * width;
    const here = (r + 1) * width;
    for (let c = 0; c < cols; c++) {
      sums[here + c + 1] =
        cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c];
    }
  }
  const out = [`grid: ${rows} rows, ${cols} columns`];

  let status = 0;
  for (let number = rows + 2; number <= lines.length; number++) {
    const line = lines[number - 1];
    if (line.trim() === "") {
      continue;
    }
    let corners = numbers(line);
    if (corners === null || corners.length !== 4) {
      corners = [0, 0, 0, 0]; // which is never inside the grid
    }
    const [r1, c1, r2, c2] = corners;
    if (
      !(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)
    ) {
      console.error(
        `grid: line ${number}: expected ROW COLUMN ROW COLUMN, the top left and bottom ` +
          "right corners of a rectangle in the grid",
      );
      status = 1;
      continue;
    }
    // Everything above and left of the bottom right corner, less what's above the
    // rectangle and what's left of it, plus what's above and left of it, which those
    // two both took away.
    const total =
      sums[r2 * width + c2] -
      sums[(r1 - 1) * width + c2] -
      sums[r2 * width + c1 - 1] +
      sums[(r1 - 1) * width + c1 - 1];
    out.push(`rows ${r1} to ${r2}, columns ${c1} to ${c2}: ${total}`);
  }
  process.stdout.write(out.join("\n") + "\n");
  return status;
}

process.exitCode = main();
```

**Dart**

```dart
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat typed
// list, so that each answer takes four lookups however big the rectangle is.
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

const maxCells = 1000000;
const limit = 1000000000; // the largest a cell can be, either way
final wholeNumber = RegExp(r'^-?[0-9]{1,10}$');
final space = RegExp(r'[ \t\r]+');

/// The whole numbers on a line, or null if a word isn't one from -limit to limit.
List<int>? numbers(String line) {
  final out = <int>[];
  for (final word in line.split(space)) {
    if (word.isEmpty) continue;
    if (!wholeNumber.hasMatch(word)) return null;
    final n = int.parse(word);
    if (n.abs() > limit) return null;
    out.add(n);
  }
  return out;
}

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last.isEmpty) {
    lines.removeLast(); // the input ended with a newline, or was empty
  }

  final size = lines.isNotEmpty ? numbers(lines[0]) : null;
  if (size == null || size.length != 2) {
    stderr.writeln('grid: line 1: expected ROWS COLUMNS');
    exitCode = 1;
    return;
  }
  final [rows, cols] = size;
  if (rows < 1 || cols < 1 || rows * cols > maxCells) {
    stderr.writeln('grid: line 1: expected 1 to $maxCells cells');
    exitCode = 1;
    return;
  }

  // sums[r * width + c] is the sum of the cells above row r and left of column c,
  // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
  // special case at the edge. One flat list, row after row, is a two-dimensional array:
  // the cell in row r and column c is r * width + c from the start. An Int64List holds
  // the 64-bit numbers themselves side by side, as a C array does.
  final width = cols + 1;
  final sums = Int64List((rows + 1) * width);
  for (var r = 0; r < rows; r++) {
    final cells = r + 1 < lines.length ? numbers(lines[r + 1]) : null;
    if (cells == null || cells.length != cols) {
      final plural = cols == 1 ? '' : 's';
      stderr.writeln('grid: line ${r + 2}: expected $cols whole number$plural');
      exitCode = 1;
      return;
    }
    final above = r * width, here = (r + 1) * width;
    for (var c = 0; c < cols; c++) {
      sums[here + c + 1] =
          cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c];
    }
  }
  final out = StringBuffer('grid: $rows rows, $cols columns\n');

  var status = 0;
  for (var number = rows + 2; number <= lines.length; number++) {
    final line = lines[number - 1];
    if (line.trim().isEmpty) continue;
    var corners = numbers(line);
    if (corners == null || corners.length != 4) {
      corners = [0, 0, 0, 0]; // which is never inside the grid
    }
    final [r1, c1, r2, c2] = corners;
    if (!(1 <= r1 &&
        r1 <= r2 &&
        r2 <= rows &&
        1 <= c1 &&
        c1 <= c2 &&
        c2 <= cols)) {
      stderr.writeln(
        'grid: line $number: expected ROW COLUMN ROW COLUMN, the top left and bottom '
        'right corners of a rectangle in the grid',
      );
      status = 1;
      continue;
    }
    // Everything above and left of the bottom right corner, less what's above the
    // rectangle and what's left of it, plus what's above and left of it, which those
    // two both took away.
    final total =
        sums[r2 * width + c2] -
        sums[(r1 - 1) * width + c2] -
        sums[r2 * width + c1 - 1] +
        sums[(r1 - 1) * width + c1 - 1];
    out.writeln('rows $r1 to $r2, columns $c1 to $c2: $total');
  }
  stdout.write(out);
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat LongArray,
// so that each answer takes four lookups however big the rectangle is.
import kotlin.math.abs
import kotlin.system.exitProcess

const val MAX_CELLS = 1_000_000L
const val LIMIT = 1_000_000_000L // the largest a cell can be, either way
val wholeNumber = Regex("-?[0-9]{1,10}")
val space = Regex("[ \t\r]+")

// The whole numbers on a line, or null if a word isn't one from -LIMIT to LIMIT.
fun numbers(line: String): List<Long>? {
    val out = mutableListOf<Long>()
    for (word in line.split(space)) {
        if (word.isEmpty()) continue
        if (!wholeNumber.matches(word)) return null
        val n = word.toLong()
        if (abs(n) > LIMIT) return null
        out.add(n)
    }
    return out
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    if (lines.last().isEmpty()) {
        lines.removeLast() // the input ended with a newline, or was empty
    }

    val size = lines.firstOrNull()?.let(::numbers)
    if (size == null || size.size != 2) {
        System.err.println("grid: line 1: expected ROWS COLUMNS")
        exitProcess(1)
    }
    val (rows, cols) = size
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        System.err.println("grid: line 1: expected 1 to $MAX_CELLS cells")
        exitProcess(1)
    }

    // sums[r * width + c] is the sum of the cells above row r and left of column c,
    // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    // special case at the edge. One flat array, row after row, is a two-dimensional
    // array: the cell in row r and column c is r * width + c from the start. A
    // LongArray holds the numbers themselves side by side, where a List<Long> holds a
    // reference to an object for each.
    val width = (cols + 1).toInt()
    val sums = LongArray((rows.toInt() + 1) * width)
    for (r in 0 until rows.toInt()) {
        val cells = lines.getOrNull(r + 1)?.let(::numbers)
        if (cells == null || cells.size.toLong() != cols) {
            val plural = if (cols == 1L) "" else "s"
            System.err.println("grid: line ${r + 2}: expected $cols whole number$plural")
            exitProcess(1)
        }
        val above = r * width
        val here = (r + 1) * width
        for (c in 0 until width - 1) {
            sums[here + c + 1] = cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c]
        }
    }
    val out = StringBuilder("grid: $rows rows, $cols columns\n")

    var status = 0
    for (number in rows.toInt() + 2..lines.size) {
        val line = lines[number - 1]
        if (line.isBlank()) continue
        val corners = numbers(line)?.takeIf { it.size == 4 } ?: listOf(0L, 0L, 0L, 0L)
        val (r1, c1, r2, c2) = corners.map { it.toInt() }
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            System.err.println(
                "grid: line $number: expected ROW COLUMN ROW COLUMN, the top left and " +
                    "bottom right corners of a rectangle in the grid"
            )
            status = 1
            continue
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        val total =
            sums[r2 * width + c2] - sums[(r1 - 1) * width + c2] - sums[r2 * width + c1 - 1] +
                sums[(r1 - 1) * width + c1 - 1]
        out.append("rows $r1 to $r2, columns $c1 to $c2: $total\n")
    }
    print(out)
    exitProcess(status)
}
```

**Prefix sums.** In one dimension, the same idea is a list of running totals:
`prefix[i]` is the sum of the first i numbers, and the sum of numbers i to j, counting
from 1, is `prefix[j] − prefix[i − 1]`. That's two lookups for any range, after one pass
to build the list, and it turns questions about ranges into questions about pairs of
running totals. Exercise 25.1 asks which pairs differ by a given amount, and a hash
table of the totals seen so far answers that in one pass.

**One block, or a row at a time?** There are two ways to store a grid. One block, with
the cell in row r and column c at r × width + c, is one allocation, and the whole grid
is together in memory. A list of rows, such as a Python list of lists, a
`std::vector<std::vector<long long>>`, or Kotlin's `Array<LongArray>`, is an allocation
for each row, and a list of references to them, so reading a cell follows a reference
first. The example uses one block in every language:

- **C** gets the arithmetic done for it. `long long (*sums)[cols + 1]` is a pointer to
  an array of `cols + 1` numbers, a **variable-length array** type, whose size is only
  known when the program runs. `sums[r][c]` then works out r × (cols + 1) + c, and one
  `calloc` makes the whole table, zeroed. C99 added variable-length arrays, and C11 made
  them optional, but GCC and Clang support them.
- **C++** and **Go** do the arithmetic by hand, in a `std::vector` and a slice. Go's
  arrays of arrays, such as `[3][4]int`, are one block too, but their sizes are part of
  the type, fixed when the program is compiled. C++23 adds `std::mdspan`, a view that
  reads one block as a grid.
- **Rust** wraps the vector in a `Table` type and implements the `Index` and `IndexMut`
  traits for it, with a pair of numbers as the index, so the code can write
  `sums[(r, c)]` and the arithmetic stays in one place.
- **Python** uses one flat `list`. Each item is a reference to an `int` object, so the
  numbers aren't side by side, but the list is one block of references.
- **JavaScript** and **TypeScript** use a `Float64Array`, a typed array of plain 64-bit
  floats, side by side. A float holds every whole number up to 2<sup>53</sup> exactly,
  and the largest total here is a million cells of a billion each, 10<sup>15</sup>.
- **Dart** uses an `Int64List`, and **Kotlin** a `LongArray`, which hold the 64-bit
  numbers themselves side by side. A `List<Long>` in Kotlin would hold a reference to a
  boxed `Long` object for each.

The order in which a program walks a grid matters too, as section 24.9 measured: memory
comes into the processor's caches 64 bytes at a time, so walking a row-major grid row by
row reads each line of the cache once, and walking it column by column can read a new
line for every cell. The summed-area table is built row by row.

**Overflow.** The cells go from −10<sup>9</sup> to 10<sup>9</sup>, so the totals need
more than 32 bits, and test 06's whole-grid total is 998,000,000,000. Every language
here adds them in 64-bit integers, or JavaScript's 64-bit floats, and none can overflow,
since a million cells add up to at most 10<sup>15</sup>, well under 2<sup>63</sup>, and
in JavaScript, well under 2<sup>53</sup>.

---

## 25.4 Strings as arrays

Here's what a string's length and its `s[i]` give for `"aé😀"`, which is three
characters: `a` is 1 byte in UTF-8, `é` is 2, and `😀` is 4, and in UTF-16, `😀` is a
surrogate pair, 0xD83D and 0xDE00:

| Language | Length | `s[1]` | The third character |
| --- | --- | --- | --- |
| C | `strlen(s)` is 7 | The byte 0xC3, as a `char`, which is −61 on x86-64, where `char` is signed | Decode the bytes yourself, as exercise 25.2's solution does |
| C++ | `s.size()` is 7 | The byte 0xC3, as a `char` | Decode the bytes yourself |
| Rust | `s.len()` is 7 | Doesn't compile: a `str` can't be indexed by a number. `s.as_bytes()[1]` is 195, and `&s[1..3]` is `"é"` | `s.chars().nth(2)`, which decodes from the start |
| Go | `len(s)` is 7 | The byte 195 | `[]rune(s)[2]`, which decodes the whole string |
| Python | `len(s)` is 3 | `'é'` | `s[2]` |
| JavaScript | `s.length` is 4 | `'é'` | `[...s][2]`; `s[2]` is the lone surrogate `"\ud83d"` |
| TypeScript | As JavaScript | As JavaScript | As JavaScript |
| Dart | `s.length` is 4 | `'é'` | `s.runes.elementAt(2)`; `s[2]` is a lone surrogate |
| Kotlin | `s.length` is 4 | `'é'` | `s.codePointAt(2)`, at code unit 2; `s[2]` is the `Char` `'\uD83D'` |

Every language but Python indexes by unit, in O(1), and gets to characters by decoding
from the start, in O(n). Rust is the strict one: it has no `s[i]` at all, since a byte
in the middle of a character isn't a character, and it panics on a slice that would cut
one: `&s[0..2]`, the first two bytes, `a` and half of `é`, panics with
`end byte index 2 is not a char boundary; it is inside 'é' (bytes 1..3 of string)`.
Chapter 6 showed these, in section 6.4, and how to slice without cutting a character in
half.

**What Python pays for `s[i]`.** CPython stores each string with one, two, or four bytes
for every character, as many as its largest character needs. That's **PEP 393**, from
Python 3.3, and it makes `s[i]` one step in every string. It also means one character
can change the size of all the others:

```python
>>> import sys
>>> sys.getsizeof("a" * 1000), sys.getsizeof("a" * 999 + "😀")
(1041, 4060)
```

**Counting characters without decoding.** A byte of UTF-8 that starts with the bits 10
continues a character, and every other byte starts one, so the number of characters is
the number of bytes `b` with `b & 0xC0 != 0x80`. Example 02 counts that way to turn a
byte offset into a column. The same rule finds the start of the character that a byte
belongs to: step back while the byte is a continuation, at most three times.

**Comparing is O(n) too.** Two strings are equal if their units are, one by one, so
comparing them takes as long as the shorter one, and two strings that look alike can be
different: `é` as one code point, U+00E9, and `e` followed by a combining accent,
U+0301, are different strings in every language here, and different keys in a hash
table, as exercise 25.3's test 12 shows. Section 6.7 showed how to normalize them.

---

## 25.5 Searching text

Example 02 searches for a pattern, the first line of its input, in each line after it,
in two ways, and counts the work each does. It works on the UTF-8 bytes, and prints
where the matches are in characters:

```text
$ printf 'ana\nbanana\nno match here\nAna and Diana ate a banana\n' | search
pattern: 3 bytes, 3 characters
line 1: at 2, 4
line 3: at 11, 22, 24
5 matches on 2 lines
naive: 56 bytes compared
Rabin-Karp: 39 windows, 5 hash hits (0 false), 15 bytes compared
```

The **naive** search tries each place in the line, and compares the pattern with the
bytes there until one differs. It's usually quick, since most places differ at the first
byte, but a pattern of m bytes can agree for most of its length at each of n places, and
then it's O(nm). Test 04 searches for `aaaaaaaaab` in two lines of a thousand `a`s, the
second ending with the pattern: the naive search compares 10 bytes at each of the 1982
places, 19,820 in all.

**Rabin–Karp** compares numbers instead. It treats a window of m bytes as a number in
base 256, modulo a prime p, and compares that hash with the pattern's. Only when they
agree does it compare bytes, to be sure. The trick is that the next window's hash comes
from this one in O(1): take away the byte that leaves, times 256<sup>m−1</sup>, shift
the rest up a place by multiplying by 256, and add the byte that arrives. Test 04 takes
1982 windows, 1 hash hit, and 10 bytes compared:

**C**

```c
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t BASE = 256;           // one digit for each value a byte can have
static const uint64_t PRIME = 2147483647;  // 2^31 - 1, so every product fits in 64 bits

typedef struct {
    long naive;       // bytes compared by the naive search
    long windows;     // windows whose hash Rabin-Karp compared
    long hits;        // windows whose hash was the pattern's
    long false_hits;  // hits whose bytes weren't the pattern's
    long checked;     // bytes compared by Rabin-Karp, to check its hits
} Counts;

static const char *plural(long n, const char *one, const char *many) {
    return n == 1 ? one : many;
}

// Writes where pattern starts in text into found, trying each place from the left, and
// returns how many places there were.
static size_t naive(const unsigned char *text, size_t n, const unsigned char *pattern,
                    size_t m, size_t *found, Counts *counts) {
    size_t count = 0;
    for (size_t i = 0; i + m <= n; i++) {
        size_t j = 0;
        while (j < m) {
            counts->naive++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found[count++] = i;
        }
    }
    return count;
}

// The same as naive, but comparing hashes first.
static size_t rabin_karp(const unsigned char *text, size_t n, const unsigned char *pattern,
                         size_t m, size_t *found, Counts *counts) {
    if (m > n) {
        return 0;
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    uint64_t top = 1, want = 0, have = 0;
    for (size_t k = 0; k < m; k++) {
        if (k > 0) {
            top = top * BASE % PRIME;
        }
        want = (want * BASE + pattern[k]) % PRIME;
        have = (have * BASE + text[k]) % PRIME;
    }
    size_t count = 0;
    for (size_t i = 0; i + m <= n; i++) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which an unsigned number would wrap
            // around.
            have = (have + PRIME - text[i - 1] * top % PRIME) % PRIME;
            have = (have * BASE + text[i + m - 1]) % PRIME;
        }
        counts->windows++;
        if (have != want) {
            continue;
        }
        counts->hits++;
        size_t j = 0;
        while (j < m) {
            counts->checked++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found[count++] = i;
        } else {
            counts->false_hits++;
        }
    }
    return count;
}

// How many characters the first n bytes of s hold: a byte that doesn't start with the
// bits 10 starts a character.
static size_t characters(const unsigned char *s, size_t n) {
    size_t count = 0;
    for (size_t i = 0; i < n; i++) {
        count += (s[i] & 0xC0) != 0x80;
    }
    return count;
}

// Reads a line into *line, without its \n or \r\n, and returns its length, or -1 at the
// end of the input.
static ssize_t read_line(char **line, size_t *capacity) {
    ssize_t n = getline(line, capacity, stdin);
    if (n > 0 && (*line)[n - 1] == '\n') {
        n--;
    }
    if (n > 0 && (*line)[n - 1] == '\r') {
        n--;
    }
    return n;
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    ssize_t m = read_line(&line, &capacity);
    if (m <= 0) {
        fprintf(stderr, "search: line 1: expected a pattern to search for\n");
        free(line);
        return 1;
    }
    unsigned char *pattern = malloc((size_t)m);
    if (!pattern) {
        free(line);
        return 1;
    }
    memcpy(pattern, line, (size_t)m);
    size_t chars = characters(pattern, (size_t)m);
    printf("pattern: %zd %s, %zu %s\n", m, plural(m, "byte", "bytes"), chars,
           plural((long)chars, "character", "characters"));

    Counts counts = {0};
    long matches = 0, lines_with = 0, number = 0;
    ssize_t n;
    while ((n = read_line(&line, &capacity)) >= 0) {
        number++;
        // A line of n bytes has at most n places where a match can start.
        size_t *found = malloc(((size_t)n + 1) * sizeof *found);
        size_t *again = malloc(((size_t)n + 1) * sizeof *again);
        if (!found || !again) {
            fprintf(stderr, "search: out of memory\n");
            abort();
        }
        const unsigned char *text = (const unsigned char *)line;
        size_t count = naive(text, (size_t)n, pattern, (size_t)m, found, &counts);
        size_t count_again = rabin_karp(text, (size_t)n, pattern, (size_t)m, again, &counts);
        if (count != count_again || memcmp(found, again, count * sizeof *found) != 0) {
            fprintf(stderr, "search: line %ld: the two searches disagree\n", number + 1);
            abort();
        }
        if (count > 0) {
            // The column of a match is one more than the characters before it.
            printf("line %ld: at", number);
            for (size_t k = 0; k < count; k++) {
                printf("%s %zu", k > 0 ? "," : "", characters(text, found[k]) + 1);
            }
            printf("\n");
            matches += (long)count;
            lines_with++;
        }
        free(found);
        free(again);
    }

    printf("%ld %s on %ld %s\n", matches, plural(matches, "match", "matches"), lines_with,
           plural(lines_with, "line", "lines"));
    printf("naive: %ld %s compared\n", counts.naive, plural(counts.naive, "byte", "bytes"));
    printf("Rabin-Karp: %ld %s, %ld %s (%ld false), %ld %s compared\n", counts.windows,
           plural(counts.windows, "window", "windows"), counts.hits,
           plural(counts.hits, "hash hit", "hash hits"), counts.false_hits, counts.checked,
           plural(counts.checked, "byte", "bytes"));
    free(pattern);
    free(line);
    return 0;
}
```

**C++**

```cpp
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::uint64_t BASE = 256;           // one digit for each value a byte can have
constexpr std::uint64_t PRIME = 2147483647;  // 2^31 - 1, so every product fits in 64 bits

struct Counts {
    long naive = 0;       // bytes compared by the naive search
    long windows = 0;     // windows whose hash Rabin-Karp compared
    long hits = 0;        // windows whose hash was the pattern's
    long false_hits = 0;  // hits whose bytes weren't the pattern's
    long checked = 0;     // bytes compared by Rabin-Karp, to check its hits
};

std::string plural(long n, std::string_view one, std::string_view many) {
    return std::to_string(n) + " " + std::string(n == 1 ? one : many);
}

// A std::string holds bytes, and so does a string_view of one; this reads one of them
// as a number from 0 to 255, where a char may be signed.
unsigned byte(std::string_view s, std::size_t i) { return static_cast<unsigned char>(s[i]); }

// Where pattern starts in text, trying each place from the left.
std::vector<std::size_t> naive(std::string_view text, std::string_view pattern,
                               Counts& counts) {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i + pattern.size() <= text.size(); i++) {
        std::size_t j = 0;
        while (j < pattern.size()) {
            counts.naive++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == pattern.size()) {
            found.push_back(i);
        }
    }
    return found;
}

// Where pattern starts in text, comparing hashes first.
std::vector<std::size_t> rabin_karp(std::string_view text, std::string_view pattern,
                                    Counts& counts) {
    std::size_t m = pattern.size();
    if (m > text.size()) {
        return {};
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    std::uint64_t top = 1, want = 0, have = 0;
    for (std::size_t k = 0; k < m; k++) {
        if (k > 0) {
            top = top * BASE % PRIME;
        }
        want = (want * BASE + byte(pattern, k)) % PRIME;
        have = (have * BASE + byte(text, k)) % PRIME;
    }
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i + m <= text.size(); i++) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which an unsigned number would wrap
            // around.
            have = (have + PRIME - byte(text, i - 1) * top % PRIME) % PRIME;
            have = (have * BASE + byte(text, i + m - 1)) % PRIME;
        }
        counts.windows++;
        if (have != want) {
            continue;
        }
        counts.hits++;
        std::size_t j = 0;
        while (j < m) {
            counts.checked++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found.push_back(i);
        } else {
            counts.false_hits++;
        }
    }
    return found;
}

// How many characters s holds: a byte that doesn't start with the bits 10 starts one.
long characters(std::string_view s) {
    long count = 0;
    for (std::size_t i = 0; i < s.size(); i++) {
        count += (byte(s, i) & 0xC0) != 0x80;
    }
    return count;
}

// Reads a line without its \n or \r\n, and says whether there was one.
bool read_line(std::string& line) {
    if (!std::getline(std::cin, line)) {
        return false;
    }
    if (line.ends_with('\r')) {
        line.pop_back();
    }
    return true;
}

}  // namespace

int main() {
    std::string pattern;
    if (!read_line(pattern) || pattern.empty()) {
        std::cerr << "search: line 1: expected a pattern to search for\n";
        return 1;
    }
    std::cout << "pattern: " << plural(static_cast<long>(pattern.size()), "byte", "bytes")
              << ", " << plural(characters(pattern), "character", "characters") << "\n";

    Counts counts;
    long matches = 0, lines_with = 0, number = 0;
    std::string line;
    while (read_line(line)) {
        number++;
        auto found = naive(line, pattern, counts);
        if (rabin_karp(line, pattern, counts) != found) {
            std::cerr << "search: line " << number + 1 << ": the two searches disagree\n";
            std::abort();
        }
        if (found.empty()) {
            continue;
        }
        // The column of a match is one more than the characters before it.
        std::cout << "line " << number << ": at";
        for (std::size_t k = 0; k < found.size(); k++) {
            std::string_view before = std::string_view(line).substr(0, found[k]);
            std::cout << (k > 0 ? ", " : " ") << characters(before) + 1;
        }
        std::cout << "\n";
        matches += static_cast<long>(found.size());
        lines_with++;
    }

    std::cout << plural(matches, "match", "matches") << " on "
              << plural(lines_with, "line", "lines") << "\n";
    std::cout << "naive: " << plural(counts.naive, "byte", "bytes") << " compared\n";
    std::cout << "Rabin-Karp: " << plural(counts.windows, "window", "windows") << ", "
              << plural(counts.hits, "hash hit", "hash hits") << " (" << counts.false_hits
              << " false), " << plural(counts.checked, "byte", "bytes") << " compared\n";
    return 0;
}
```

**Rust**

```rust
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
use std::io::{self, Read};
use std::process::ExitCode;

const BASE: u64 = 256; // one digit for each value a byte can have
const PRIME: u64 = 2_147_483_647; // 2^31 - 1, so every product fits in 64 bits

#[derive(Default)]
struct Counts {
    naive: u64,      // bytes compared by the naive search
    windows: u64,    // windows whose hash Rabin-Karp compared
    hits: u64,       // windows whose hash was the pattern's
    false_hits: u64, // hits whose bytes weren't the pattern's
    checked: u64,    // bytes compared by Rabin-Karp, to check its hits
}

fn plural(n: u64, one: &str, many: &str) -> String {
    format!("{n} {}", if n == 1 { one } else { many })
}

/// Where pattern starts in text, trying each place from the left.
fn naive(text: &[u8], pattern: &[u8], counts: &mut Counts) -> Vec<usize> {
    let mut found = Vec::new();
    for i in 0..(text.len() + 1).saturating_sub(pattern.len()) {
        let mut j = 0;
        while j < pattern.len() {
            counts.naive += 1;
            if text[i + j] != pattern[j] {
                break;
            }
            j += 1;
        }
        if j == pattern.len() {
            found.push(i);
        }
    }
    found
}

/// Where pattern starts in text, comparing hashes first.
fn rabin_karp(text: &[u8], pattern: &[u8], counts: &mut Counts) -> Vec<usize> {
    let m = pattern.len();
    if m > text.len() {
        return Vec::new();
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    let top = (1..m).fold(1, |top, _| top * BASE % PRIME);
    let hash = |bytes: &[u8]| {
        bytes
            .iter()
            .fold(0, |h, &b| (h * BASE + u64::from(b)) % PRIME)
    };
    let want = hash(pattern);
    let mut have = hash(&text[..m]);
    let mut found = Vec::new();
    for i in 0..=text.len() - m {
        if i > 0 {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which a u64 can't hold: a debug build
            // panics, and a release build wraps around.
            have = (have + PRIME - u64::from(text[i - 1]) * top % PRIME) % PRIME;
            have = (have * BASE + u64::from(text[i + m - 1])) % PRIME;
        }
        counts.windows += 1;
        if have != want {
            continue;
        }
        counts.hits += 1;
        let mut j = 0;
        while j < m {
            counts.checked += 1;
            if text[i + j] != pattern[j] {
                break;
            }
            j += 1;
        }
        if j == m {
            found.push(i);
        } else {
            counts.false_hits += 1;
        }
    }
    found
}

/// How many characters bytes holds: a byte that doesn't start with the bits 10 starts
/// one.
fn characters(bytes: &[u8]) -> u64 {
    bytes.iter().filter(|&&b| b & 0xC0 != 0x80).count() as u64
}

fn main() -> ExitCode {
    let mut input = Vec::new();
    if io::stdin().read_to_end(&mut input).is_err() {
        eprintln!("search: can't read the input");
        return ExitCode::FAILURE;
    }
    let mut lines: Vec<&[u8]> = input.split(|&b| b == b'\n').collect();
    if lines.last().is_some_and(|line| line.is_empty()) {
        lines.pop(); // the input ended with a newline, or was empty
    }
    let lines: Vec<&[u8]> = lines
        .into_iter()
        .map(|line| line.strip_suffix(b"\r").unwrap_or(line))
        .collect();
    let Some(&pattern) = lines.first().filter(|pattern| !pattern.is_empty()) else {
        eprintln!("search: line 1: expected a pattern to search for");
        return ExitCode::FAILURE;
    };
    println!(
        "pattern: {}, {}",
        plural(pattern.len() as u64, "byte", "bytes"),
        plural(characters(pattern), "character", "characters")
    );

    let mut counts = Counts::default();
    let (mut matches, mut lines_with) = (0, 0);
    for (number, line) in lines.iter().enumerate().skip(1) {
        let found = naive(line, pattern, &mut counts);
        assert_eq!(
            rabin_karp(line, pattern, &mut counts),
            found,
            "line {}: the two searches disagree",
            number + 1
        );
        if found.is_empty() {
            continue;
        }
        // The column of a match is one more than the characters before it.
        let columns: Vec<String> = found
            .iter()
            .map(|&i| (characters(&line[..i]) + 1).to_string())
            .collect();
        println!("line {number}: at {}", columns.join(", "));
        matches += found.len() as u64;
        lines_with += 1;
    }

    println!(
        "{} on {}",
        plural(matches, "match", "matches"),
        plural(lines_with, "line", "lines")
    );
    println!("naive: {} compared", plural(counts.naive, "byte", "bytes"));
    println!(
        "Rabin-Karp: {}, {} ({} false), {} compared",
        plural(counts.windows, "window", "windows"),
        plural(counts.hits, "hash hit", "hash hits"),
        counts.false_hits,
        plural(counts.checked, "byte", "bytes")
    );
    ExitCode::SUCCESS
}
```

**Go**

```go
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"os"
	"slices"
	"strconv"
	"strings"
)

const (
	base  = 256        // one digit for each value a byte can have
	prime = 2147483647 // 2^31 - 1, so every product fits in 64 bits
)

type counts struct {
	naive     int // bytes compared by the naive search
	windows   int // windows whose hash Rabin-Karp compared
	hits      int // windows whose hash was the pattern's
	falseHits int // hits whose bytes weren't the pattern's
	checked   int // bytes compared by Rabin-Karp, to check its hits
}

func plural(n int, one, many string) string {
	if n == 1 {
		return fmt.Sprintf("%d %s", n, one)
	}
	return fmt.Sprintf("%d %s", n, many)
}

// naive returns where pattern starts in text, trying each place from the left.
func naive(text, pattern []byte, c *counts) []int {
	var found []int
	for i := 0; i+len(pattern) <= len(text); i++ {
		j := 0
		for j < len(pattern) {
			c.naive++
			if text[i+j] != pattern[j] {
				break
			}
			j++
		}
		if j == len(pattern) {
			found = append(found, i)
		}
	}
	return found
}

// rabinKarp returns where pattern starts in text, comparing hashes first.
func rabinKarp(text, pattern []byte, c *counts) []int {
	m := len(pattern)
	if m > len(text) {
		return nil
	}
	// A window's hash is its bytes read as a number in base 256, modulo prime. top is
	// what the first byte of a window is worth: base^(m-1), modulo prime.
	var top, want, have uint64 = 1, 0, 0
	for k := range m {
		if k > 0 {
			top = top * base % prime
		}
		want = (want*base + uint64(pattern[k])) % prime
		have = (have*base + uint64(text[k])) % prime
	}
	var found []int
	for i := 0; i+m <= len(text); i++ {
		if i > 0 {
			// Roll the window one byte right: take away the byte that leaves, shift the
			// rest up a place, and add the byte that arrives. Adding prime first keeps
			// the number from going below 0, which a uint64 would wrap around.
			have = (have + prime - uint64(text[i-1])*top%prime) % prime
			have = (have*base + uint64(text[i+m-1])) % prime
		}
		c.windows++
		if have != want {
			continue
		}
		c.hits++
		j := 0
		for j < m {
			c.checked++
			if text[i+j] != pattern[j] {
				break
			}
			j++
		}
		if j == m {
			found = append(found, i)
		} else {
			c.falseHits++
		}
	}
	return found
}

// characters returns how many characters b holds: a byte that doesn't start with the
// bits 10 starts one. For valid UTF-8, utf8.RuneCount gives the same count.
func characters(b []byte) int {
	count := 0
	for _, x := range b {
		if x&0xC0 != 0x80 {
			count++
		}
	}
	return count
}

func main() {
	os.Exit(run())
}

func run() int {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "search: can't read the input")
		return 1
	}
	lines := bytes.Split(input, []byte("\n"))
	if len(lines[len(lines)-1]) == 0 {
		lines = lines[:len(lines)-1] // the input ended with a newline, or was empty
	}
	for i, line := range lines {
		lines[i] = bytes.TrimSuffix(line, []byte("\r"))
	}
	if len(lines) == 0 || len(lines[0]) == 0 {
		fmt.Fprintln(os.Stderr, "search: line 1: expected a pattern to search for")
		return 1
	}
	pattern := lines[0]
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	fmt.Fprintf(out, "pattern: %s, %s\n", plural(len(pattern), "byte", "bytes"),
		plural(characters(pattern), "character", "characters"))

	var c counts
	matches, linesWith := 0, 0
	for number, line := range lines[1:] {
		found := naive(line, pattern, &c)
		if !slices.Equal(rabinKarp(line, pattern, &c), found) {
			panic(fmt.Sprintf("line %d: the two searches disagree", number+2))
		}
		if len(found) == 0 {
			continue
		}
		// The column of a match is one more than the characters before it.
		columns := make([]string, len(found))
		for k, i := range found {
			columns[k] = strconv.Itoa(characters(line[:i]) + 1)
		}
		fmt.Fprintf(out, "line %d: at %s\n", number+1, strings.Join(columns, ", "))
		matches += len(found)
		linesWith++
	}

	fmt.Fprintf(out, "%s on %s\n", plural(matches, "match", "matches"),
		plural(linesWith, "line", "lines"))
	fmt.Fprintf(out, "naive: %s compared\n", plural(c.naive, "byte", "bytes"))
	fmt.Fprintf(out, "Rabin-Karp: %s, %s (%d false), %s compared\n",
		plural(c.windows, "window", "windows"), plural(c.hits, "hash hit", "hash hits"),
		c.falseHits, plural(c.checked, "byte", "bytes"))
	return 0
}
```

**Python**

```python
# Finds a pattern, the first line of its input, in each line after it, in two ways: by
# trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
# window of the line with the pattern's hash, and compares bytes only when they agree.
# Both work on the UTF-8 bytes, and the program prints where the matches are, in
# characters, and how much work each way did.
import sys

BASE = 256  # one digit for each value a byte can have
PRIME = 2_147_483_647  # 2^31 - 1, so every product below fits in 64 bits


def plural(n: int, one: str, many: str) -> str:
    return f"{n} {one if n == 1 else many}"


class Counts:
    def __init__(self) -> None:
        self.naive = 0  # bytes compared by the naive search
        self.windows = 0  # windows whose hash Rabin-Karp compared
        self.hits = 0  # windows whose hash was the pattern's
        self.false_hits = 0  # hits whose bytes weren't the pattern's
        self.checked = 0  # bytes compared by Rabin-Karp, to check its hits


def naive(text: bytes, pattern: bytes, counts: Counts) -> list[int]:
    """Where pattern starts in text, trying each place from the left."""
    found = []
    for i in range(len(text) - len(pattern) + 1):
        j = 0
        while j < len(pattern):
            counts.naive += 1
            if text[i + j] != pattern[j]:
                break
            j += 1
        if j == len(pattern):
            found.append(i)
    return found


def rabin_karp(text: bytes, pattern: bytes, counts: Counts) -> list[int]:
    """Where pattern starts in text, comparing hashes first."""
    m = len(pattern)
    if m > len(text):
        return []
    # A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    # what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    top = pow(BASE, m - 1, PRIME)
    want = have = 0
    for k in range(m):
        want = (want * BASE + pattern[k]) % PRIME
        have = (have * BASE + text[k]) % PRIME
    found = []
    for i in range(len(text) - m + 1):
        if i > 0:
            # Roll the window one byte right: take away the byte that leaves, shift the
            # rest up a place, and add the byte that arrives. Python's % gives a
            # remainder from 0 to PRIME - 1 even when the left side is below 0.
            have = ((have - text[i - 1] * top) * BASE + text[i + m - 1]) % PRIME
        counts.windows += 1
        if have != want:
            continue
        counts.hits += 1
        j = 0
        while j < m:
            counts.checked += 1
            if text[i + j] != pattern[j]:
                break
            j += 1
        if j == m:
            found.append(i)
        else:
            counts.false_hits += 1
    return found


def main() -> int:
    lines = sys.stdin.buffer.read().split(b"\n")
    if lines[-1] == b"":  # the input ended with a newline, or was empty
        lines.pop()
    lines = [line.removesuffix(b"\r") for line in lines]
    if not lines or lines[0] == b"":
        print("search: line 1: expected a pattern to search for", file=sys.stderr)
        return 1
    pattern = lines[0]
    # A byte that doesn't start with the bits 10 starts a character.
    characters = sum(1 for b in pattern if b & 0xC0 != 0x80)
    print(
        f"pattern: {plural(len(pattern), 'byte', 'bytes')}, "
        f"{plural(characters, 'character', 'characters')}"
    )

    counts = Counts()
    matches = lines_with = 0
    for number, line in enumerate(lines[1:], 2):
        found = naive(line, pattern, counts)
        if rabin_karp(line, pattern, counts) != found:
            raise AssertionError(f"line {number}: the two searches disagree")
        if not found:
            continue
        # The column of a match is one more than the characters before it.
        columns = [sum(1 for b in line[:i] if b & 0xC0 != 0x80) + 1 for i in found]
        print(f"line {number - 1}: at {', '.join(map(str, columns))}")
        matches += len(found)
        lines_with += 1

    print(
        f"{plural(matches, 'match', 'matches')} on {plural(lines_with, 'line', 'lines')}"
    )
    print(f"naive: {plural(counts.naive, 'byte', 'bytes')} compared")
    print(
        f"Rabin-Karp: {plural(counts.windows, 'window', 'windows')}, "
        f"{plural(counts.hits, 'hash hit', 'hash hits')} "
        f"({counts.false_hits} false), {plural(counts.checked, 'byte', 'bytes')} compared"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
```

**JavaScript**

```js
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
import { readFileSync } from "node:fs";

const BASE = 256; // one digit for each value a byte can have
// 2^31 - 1. Every number below stays under 2^53, so a JavaScript number holds it
// exactly, and no BigInt is needed.
const PRIME = 2147483647;

function plural(n, one, many) {
  return `${n} ${n === 1 ? one : many}`;
}

// Where pattern starts in text, trying each place from the left.
function naive(text, pattern, counts) {
  const found = [];
  for (let i = 0; i + pattern.length <= text.length; i++) {
    let j = 0;
    while (j < pattern.length) {
      counts.naive++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === pattern.length) {
      found.push(i);
    }
  }
  return found;
}

// Where pattern starts in text, comparing hashes first.
function rabinKarp(text, pattern, counts) {
  const m = pattern.length;
  if (m > text.length) {
    return [];
  }
  // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
  // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
  let top = 1;
  let want = 0;
  let have = 0;
  for (let k = 0; k < m; k++) {
    if (k > 0) {
      top = (top * BASE) % PRIME;
    }
    want = (want * BASE + pattern[k]) % PRIME;
    have = (have * BASE + text[k]) % PRIME;
  }
  const found = [];
  for (let i = 0; i + m <= text.length; i++) {
    if (i > 0) {
      // Roll the window one byte right: take away the byte that leaves, shift the rest
      // up a place, and add the byte that arrives. Adding PRIME first keeps the number
      // from going below 0, where % would give a negative remainder.
      have = (have + PRIME - ((text[i - 1] * top) % PRIME)) % PRIME;
      have = (have * BASE + text[i + m - 1]) % PRIME;
    }
    counts.windows++;
    if (have !== want) {
      continue;
    }
    counts.hits++;
    let j = 0;
    while (j < m) {
      counts.checked++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === m) {
      found.push(i);
    } else {
      counts.falseHits++;
    }
  }
  return found;
}

// How many characters the bytes hold: a byte that doesn't start with the bits 10 starts
// one.
function characters(bytes) {
  let count = 0;
  for (const b of bytes) {
    if ((b & 0xc0) !== 0x80) {
      count++;
    }
  }
  return count;
}

// The lines of the input, as views of its bytes, without their \n or \r\n.
function lines(input) {
  const out = [];
  let start = 0;
  while (start < input.length) {
    let end = input.indexOf(10, start);
    if (end === -1) {
      end = input.length;
    }
    const line = input.subarray(start, end);
    out.push(line.at(-1) === 13 ? line.subarray(0, -1) : line);
    start = end + 1;
  }
  return out;
}

function main() {
  // Without an encoding, readFileSync gives the bytes, in a Buffer, a kind of
  // Uint8Array.
  const input = lines(readFileSync(0));
  if (input.length === 0 || input[0].length === 0) {
    console.error("search: line 1: expected a pattern to search for");
    return 1;
  }
  const pattern = input[0];
  const out = [
    `pattern: ${plural(pattern.length, "byte", "bytes")}, ` +
      plural(characters(pattern), "character", "characters"),
  ];

  const counts = { naive: 0, windows: 0, hits: 0, falseHits: 0, checked: 0 };
  let matches = 0;
  let linesWith = 0;
  for (let number = 1; number < input.length; number++) {
    const line = input[number];
    const found = naive(line, pattern, counts);
    if (rabinKarp(line, pattern, counts).join() !== found.join()) {
      throw new Error(`line ${number + 1}: the two searches disagree`);
    }
    if (found.length === 0) {
      continue;
    }
    // The column of a match is one more than the characters before it.
    const columns = found.map((i) => characters(line.subarray(0, i)) + 1);
    out.push(`line ${number}: at ${columns.join(", ")}`);
    matches += found.length;
    linesWith++;
  }

  out.push(
    `${plural(matches, "match", "matches")} on ${plural(linesWith, "line", "lines")}`,
  );
  out.push(`naive: ${plural(counts.naive, "byte", "bytes")} compared`);
  out.push(
    `Rabin-Karp: ${plural(counts.windows, "window", "windows")}, ` +
      `${plural(counts.hits, "hash hit", "hash hits")} (${counts.falseHits} false), ` +
      `${plural(counts.checked, "byte", "bytes")} compared`,
  );
  process.stdout.write(out.join("\n") + "\n");
  return 0;
}

process.exitCode = main();
```

**TypeScript**

```ts
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
import { readFileSync } from "node:fs";

const BASE = 256; // one digit for each value a byte can have
// 2^31 - 1. Every number below stays under 2^53, so a JavaScript number holds it
// exactly, and no BigInt is needed.
const PRIME = 2147483647;

interface Counts {
  naive: number; // bytes compared by the naive search
  windows: number; // windows whose hash Rabin-Karp compared
  hits: number; // windows whose hash was the pattern's
  falseHits: number; // hits whose bytes weren't the pattern's
  checked: number; // bytes compared by Rabin-Karp, to check its hits
}

function plural(n: number, one: string, many: string): string {
  return `${n} ${n === 1 ? one : many}`;
}

// Where pattern starts in text, trying each place from the left.
function naive(
  text: Uint8Array,
  pattern: Uint8Array,
  counts: Counts,
): number[] {
  const found: number[] = [];
  for (let i = 0; i + pattern.length <= text.length; i++) {
    let j = 0;
    while (j < pattern.length) {
      counts.naive++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === pattern.length) {
      found.push(i);
    }
  }
  return found;
}

// Where pattern starts in text, comparing hashes first.
function rabinKarp(
  text: Uint8Array,
  pattern: Uint8Array,
  counts: Counts,
): number[] {
  const m = pattern.length;
  if (m > text.length) {
    return [];
  }
  // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
  // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
  let top = 1;
  let want = 0;
  let have = 0;
  for (let k = 0; k < m; k++) {
    if (k > 0) {
      top = (top * BASE) % PRIME;
    }
    want = (want * BASE + pattern[k]) % PRIME;
    have = (have * BASE + text[k]) % PRIME;
  }
  const found: number[] = [];
  for (let i = 0; i + m <= text.length; i++) {
    if (i > 0) {
      // Roll the window one byte right: take away the byte that leaves, shift the rest
      // up a place, and add the byte that arrives. Adding PRIME first keeps the number
      // from going below 0, where % would give a negative remainder.
      have = (have + PRIME - ((text[i - 1] * top) % PRIME)) % PRIME;
      have = (have * BASE + text[i + m - 1]) % PRIME;
    }
    counts.windows++;
    if (have !== want) {
      continue;
    }
    counts.hits++;
    let j = 0;
    while (j < m) {
      counts.checked++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === m) {
      found.push(i);
    } else {
      counts.falseHits++;
    }
  }
  return found;
}

// How many characters the bytes hold: a byte that doesn't start with the bits 10 starts
// one.
function characters(bytes: Uint8Array): number {
  let count = 0;
  for (const b of bytes) {
    if ((b & 0xc0) !== 0x80) {
      count++;
    }
  }
  return count;
}

// The lines of the input, as views of its bytes, without their \n or \r\n.
function lines(input: Uint8Array): Uint8Array[] {
  const out: Uint8Array[] = [];
  let start = 0;
  while (start < input.length) {
    let end = input.indexOf(10, start);
    if (end === -1) {
      end = input.length;
    }
    const line = input.subarray(start, end);
    out.push(line.at(-1) === 13 ? line.subarray(0, -1) : line);
    start = end + 1;
  }
  return out;
}

function main(): number {
  // Without an encoding, readFileSync gives the bytes, in a Buffer, a kind of
  // Uint8Array.
  const input = lines(readFileSync(0));
  if (input.length === 0 || input[0].length === 0) {
    console.error("search: line 1: expected a pattern to search for");
    return 1;
  }
  const pattern = input[0];
  const out = [
    `pattern: ${plural(pattern.length, "byte", "bytes")}, ` +
      plural(characters(pattern), "character", "characters"),
  ];

  const counts: Counts = {
    naive: 0,
    windows: 0,
    hits: 0,
    falseHits: 0,
    checked: 0,
  };
  let matches = 0;
  let linesWith = 0;
  for (let number = 1; number < input.length; number++) {
    const line = input[number];
    const found = naive(line, pattern, counts);
    if (rabinKarp(line, pattern, counts).join() !== found.join()) {
      throw new Error(`line ${number + 1}: the two searches disagree`);
    }
    if (found.length === 0) {
      continue;
    }
    // The column of a match is one more than the characters before it.
    const columns = found.map((i) => characters(line.subarray(0, i)) + 1);
    out.push(`line ${number}: at ${columns.join(", ")}`);
    matches += found.length;
    linesWith++;
  }

  out.push(
    `${plural(matches, "match", "matches")} on ${plural(linesWith, "line", "lines")}`,
  );
  out.push(`naive: ${plural(counts.naive, "byte", "bytes")} compared`);
  out.push(
    `Rabin-Karp: ${plural(counts.windows, "window", "windows")}, ` +
      `${plural(counts.hits, "hash hit", "hash hits")} (${counts.falseHits} false), ` +
      `${plural(counts.checked, "byte", "bytes")} compared`,
  );
  process.stdout.write(out.join("\n") + "\n");
  return 0;
}

process.exitCode = main();
```

**Dart**

```dart
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
import 'dart:io';
import 'dart:typed_data';

const base = 256; // one digit for each value a byte can have
const prime = 2147483647; // 2^31 - 1, so every product fits in 64 bits

class Counts {
  var naive = 0; // bytes compared by the naive search
  var windows = 0; // windows whose hash Rabin-Karp compared
  var hits = 0; // windows whose hash was the pattern's
  var falseHits = 0; // hits whose bytes weren't the pattern's
  var checked = 0; // bytes compared by Rabin-Karp, to check its hits
}

String plural(int n, String one, String many) => '$n ${n == 1 ? one : many}';

/// Where pattern starts in text, trying each place from the left.
List<int> naive(Uint8List text, Uint8List pattern, Counts counts) {
  final found = <int>[];
  for (var i = 0; i + pattern.length <= text.length; i++) {
    var j = 0;
    while (j < pattern.length) {
      counts.naive++;
      if (text[i + j] != pattern[j]) break;
      j++;
    }
    if (j == pattern.length) found.add(i);
  }
  return found;
}

/// Where pattern starts in text, comparing hashes first.
List<int> rabinKarp(Uint8List text, Uint8List pattern, Counts counts) {
  final m = pattern.length;
  if (m > text.length) return [];
  // A window's hash is its bytes read as a number in base 256, modulo prime. top is
  // what the first byte of a window is worth: base^(m-1), modulo prime.
  var top = 1, want = 0, have = 0;
  for (var k = 0; k < m; k++) {
    if (k > 0) top = top * base % prime;
    want = (want * base + pattern[k]) % prime;
    have = (have * base + text[k]) % prime;
  }
  final found = <int>[];
  for (var i = 0; i + m <= text.length; i++) {
    if (i > 0) {
      // Roll the window one byte right: take away the byte that leaves, shift the
      // rest up a place, and add the byte that arrives. Dart's % never gives a
      // negative remainder, but adding prime first keeps the steps the same as in
      // the other languages.
      have = (have + prime - text[i - 1] * top % prime) % prime;
      have = (have * base + text[i + m - 1]) % prime;
    }
    counts.windows++;
    if (have != want) continue;
    counts.hits++;
    var j = 0;
    while (j < m) {
      counts.checked++;
      if (text[i + j] != pattern[j]) break;
      j++;
    }
    if (j == m) {
      found.add(i);
    } else {
      counts.falseHits++;
    }
  }
  return found;
}

/// How many characters the bytes hold: a byte that doesn't start with the bits 10
/// starts one.
int characters(Uint8List bytes) => bytes.where((b) => b & 0xC0 != 0x80).length;

/// The lines of the input, as views of its bytes, without their \n or \r\n.
List<Uint8List> lines(Uint8List input) {
  final out = <Uint8List>[];
  var start = 0;
  while (start < input.length) {
    var end = input.indexOf(10, start);
    if (end == -1) end = input.length;
    if (end > start && input[end - 1] == 13) {
      out.add(Uint8List.sublistView(input, start, end - 1));
    } else {
      out.add(Uint8List.sublistView(input, start, end));
    }
    start = end + 1;
  }
  return out;
}

Future<void> main() async {
  // stdin is a stream of chunks of bytes; a BytesBuilder puts them together.
  final builder = await stdin.fold(BytesBuilder(), (b, chunk) => b..add(chunk));
  final input = lines(builder.takeBytes());
  if (input.isEmpty || input[0].isEmpty) {
    stderr.writeln('search: line 1: expected a pattern to search for');
    exitCode = 1;
    return;
  }
  final pattern = input[0];
  final out = StringBuffer()
    ..writeln(
      'pattern: ${plural(pattern.length, 'byte', 'bytes')}, '
      '${plural(characters(pattern), 'character', 'characters')}',
    );

  final counts = Counts();
  var matches = 0, linesWith = 0;
  for (var number = 1; number < input.length; number++) {
    final line = input[number];
    final found = naive(line, pattern, counts);
    if (rabinKarp(line, pattern, counts).join() != found.join()) {
      throw StateError('line ${number + 1}: the two searches disagree');
    }
    if (found.isEmpty) continue;
    // The column of a match is one more than the characters before it.
    final columns = found.map(
      (i) => characters(Uint8List.sublistView(line, 0, i)) + 1,
    );
    out.writeln('line $number: at ${columns.join(', ')}');
    matches += found.length;
    linesWith++;
  }

  out
    ..writeln(
      '${plural(matches, 'match', 'matches')} on '
      '${plural(linesWith, 'line', 'lines')}',
    )
    ..writeln('naive: ${plural(counts.naive, 'byte', 'bytes')} compared')
    ..writeln(
      'Rabin-Karp: ${plural(counts.windows, 'window', 'windows')}, '
      '${plural(counts.hits, 'hash hit', 'hash hits')} '
      '(${counts.falseHits} false), '
      '${plural(counts.checked, 'byte', 'bytes')} compared',
    );
  stdout.write(out);
}
```

**Kotlin**

```kotlin
// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
const val BASE = 256L // one digit for each value a byte can have
const val PRIME = 2_147_483_647L // 2^31 - 1, so every product fits in a Long

class Counts {
    var naive = 0L // bytes compared by the naive search
    var windows = 0L // windows whose hash Rabin-Karp compared
    var hits = 0L // windows whose hash was the pattern's
    var falseHits = 0L // hits whose bytes weren't the pattern's
    var checked = 0L // bytes compared by Rabin-Karp, to check its hits
}

fun plural(n: Long, one: String, many: String) = "$n ${if (n == 1L) one else many}"

// Byte i, from 0 to 255: a Byte is from -128 to 127 in Kotlin, as in Java.
fun ByteArray.unsigned(i: Int): Long = (this[i].toInt() and 0xFF).toLong()

// Where pattern starts in text, trying each place from the left.
fun naive(text: ByteArray, pattern: ByteArray, counts: Counts): List<Int> {
    val found = mutableListOf<Int>()
    for (i in 0..text.size - pattern.size) {
        var j = 0
        while (j < pattern.size) {
            counts.naive++
            if (text[i + j] != pattern[j]) break
            j++
        }
        if (j == pattern.size) found.add(i)
    }
    return found
}

// Where pattern starts in text, comparing hashes first.
fun rabinKarp(text: ByteArray, pattern: ByteArray, counts: Counts): List<Int> {
    val m = pattern.size
    if (m > text.size) return emptyList()
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    var top = 1L
    var want = 0L
    var have = 0L
    for (k in 0 until m) {
        if (k > 0) top = top * BASE % PRIME
        want = (want * BASE + pattern.unsigned(k)) % PRIME
        have = (have * BASE + text.unsigned(k)) % PRIME
    }
    val found = mutableListOf<Int>()
    for (i in 0..text.size - m) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Kotlin's % keeps the sign
            // of the left side, as Java's does, but mod gives a remainder from 0 to
            // PRIME - 1.
            have =
                ((have - text.unsigned(i - 1) * top) * BASE + text.unsigned(i + m - 1)).mod(PRIME)
        }
        counts.windows++
        if (have != want) continue
        counts.hits++
        var j = 0
        while (j < m) {
            counts.checked++
            if (text[i + j] != pattern[j]) break
            j++
        }
        if (j == m) found.add(i) else counts.falseHits++
    }
    return found
}

// How many characters the first end bytes hold: a byte that doesn't start with the bits
// 10 starts one.
fun characters(bytes: ByteArray, end: Int = bytes.size): Long =
    (0 until end).count { bytes[it].toInt() and 0xC0 != 0x80 }.toLong()

// The lines of the input, without their \n or \r\n.
fun lines(input: ByteArray): List<ByteArray> {
    val out = mutableListOf<ByteArray>()
    var start = 0
    while (start < input.size) {
        var end = input.indexOf('\n'.code.toByte(), start)
        if (end == -1) end = input.size
        val last = if (end > start && input[end - 1] == '\r'.code.toByte()) end - 1 else end
        out.add(input.copyOfRange(start, last))
        start = end + 1
    }
    return out
}

// The index of the first b in this at or after start, or -1.
fun ByteArray.indexOf(b: Byte, start: Int): Int {
    for (i in start until size) {
        if (this[i] == b) return i
    }
    return -1
}

fun main() {
    val input = lines(System.`in`.readBytes())
    if (input.isEmpty() || input[0].isEmpty()) {
        System.err.println("search: line 1: expected a pattern to search for")
        kotlin.system.exitProcess(1)
    }
    val pattern = input[0]
    val out = StringBuilder()
    out.append("pattern: ${plural(pattern.size.toLong(), "byte", "bytes")}, ")
    out.append("${plural(characters(pattern), "character", "characters")}\n")

    val counts = Counts()
    var matches = 0L
    var linesWith = 0L
    for (number in 1 until input.size) {
        val line = input[number]
        val found = naive(line, pattern, counts)
        check(rabinKarp(line, pattern, counts) == found) {
            "line ${number + 1}: the two searches disagree"
        }
        if (found.isEmpty()) continue
        // The column of a match is one more than the characters before it.
        val columns = found.map { characters(line, it) + 1 }
        out.append("line $number: at ${columns.joinToString(", ")}\n")
        matches += found.size
        linesWith++
    }

    out.append("${plural(matches, "match", "matches")} on ${plural(linesWith, "line", "lines")}\n")
    out.append("naive: ${plural(counts.naive, "byte", "bytes")} compared\n")
    out.append("Rabin-Karp: ${plural(counts.windows, "window", "windows")}, ")
    out.append("${plural(counts.hits, "hash hit", "hash hits")} (${counts.falseHits} false), ")
    out.append("${plural(counts.checked, "byte", "bytes")} compared\n")
    print(out)
}
```

**Rolling down below 0.** Taking away the byte that leaves can make the number negative,
before the modulo brings it back, and chapter 3 showed that the nine languages don't
agree on the remainder of a negative number. `-7 % 3` is `-1` in C, C++, Rust, Go,
JavaScript, and Kotlin, which keep the sign of the left side, and `2` in Python, which
keeps the sign of the right, and in Dart, whose `%` is never negative. So:

- **C, C++, Rust, and Go** keep the hash in an unsigned 64-bit number, where going below
  0 would wrap around to a huge number, so they add p before they subtract.
- **JavaScript** and **TypeScript** add p first too, so that `%` never sees a negative
  number. Every value stays below 2<sup>53</sup>, where a JavaScript number is exact.
- **Python** subtracts and lets `%` bring the result into 0 to p − 1, and **Kotlin**
  does the same with `mod`, which, unlike its `%`, is never negative.
- **Dart**'s `%` would be safe, but the example adds p first anyway, to match the
  others.

**A false hit.** Two different windows can have the same hash. Test 05 searches for
`ytvtrp` in `the vtvtxp and the ytvtrp`, and `vtvtxp` has the same hash when p is
2<sup>31</sup> − 1. Since 2<sup>31</sup> is 1 more than p, 2<sup>31</sup> ≡ 1, so
256<sup>5</sup> = 2<sup>40</sup> ≡ 2<sup>9</sup>, which is 2 × 256. The first bytes
differ by 3, `y` − `v`, worth 3 × 2<sup>40</sup> ≡ 6 × 256, and the fifth by −6, `r` −
`x`, worth −6 × 256, so the two cancel. That's why the bytes are compared after every
hit. With a prime this large, text that isn't made to collide hits falsely about once in
2 billion windows, so Rabin–Karp's work is about n + m on most text, and O(nm) only when
most windows really match.

The rolling hash is useful beyond one search: exercise 25.2 uses one to find the longest
passage that comes twice in a text, by hashing every window of a given length and
looking for two that agree, and the same idea finds any of many patterns of one length
at once, with their hashes in a set.

**What the libraries do.** Each language has a search built in: `strstr` in C,
`std::string::find` in C++, `str::find` in Rust, `strings.Index` in Go, `str.find` in
Python, and `indexOf` in JavaScript, Dart, and Kotlin. Two of them are easy to read in
their sources. For a long pattern, Go's `strings.Index` looks for its first byte with a
fast scan, and if that finds too many places where the rest doesn't match, it switches
to Rabin–Karp, with 16,777,619, FNV's prime, as the base, and arithmetic modulo
2<sup>32</sup>, which a `uint32` does for free. Rust's `str::find` uses the **Two-Way**
algorithm, which compares O(n + m) bytes even at worst. C++17 added
`std::boyer_moore_searcher`, which skips ahead by up to the pattern's length after a
mismatch, for use with `std::search`.

---

## 25.6 Hash functions

A hash function for a table has one rule and two wishes. The rule: equal keys must get
equal hashes, every time, or the table will look for a key in the wrong place. The
wishes: different keys should get hashes that look random, so that they spread over the
slots, and the hash should be quick, since every lookup computes one.

**FNV-1a** is about the simplest hash that's good enough. For 32 bits, it starts at
2,166,136,261, and for each byte, it mixes the byte in with xor, then multiplies by
16,777,619, a prime, keeping the low 32 bits:

```text
h = 2166136261
for each byte b:
    h = (h xor b) × 16777619, modulo 2^32
```

The multiplication carries each byte's bits up into the higher bits, so a change to one
byte changes many bits of the hash. It doesn't carry them down, though: the low k bits
of a product depend only on the low k bits of what's multiplied, so the low 4 bits of an
FNV-1a hash depend only on the low 4 bits of each byte. The letters `c` and `s` are 0x63
and 0x73, which differ only in bit 4, and so `cat` and `sat` land in the same bucket of
16 in example 03's very first test, and so would `dog` and `tog`. With 2048 buckets, the
table uses 11 bits, and every bit of a byte counts. Real tables guard against this in
one of three ways, and section 25.8 shows who does which:

- **Mix the hash before using it.** Java's `HashMap` uses `h ^ (h >>> 16)`, which folds
  the high bits down into the low ones.
- **Take the high bits.** Multiply by an odd constant and keep the top bits of the
  product, which depend on every bit. Exercise 25.1's C solution multiplies by
  0x9E3779B97F4A7C15, which is 2<sup>64</sup> divided by the golden ratio, an idea
  called **Fibonacci hashing**.
- **Use a prime number of slots.** A remainder modulo a prime depends on every bit,
  which is why GCC's `std::unordered_map` grows through 13, 29, 59, 127 buckets, and so
  on. It pays for a division on every lookup.

**A poor hash.** Example 03's other hash adds up the bytes, and it fails both wishes at
once. Words with the same letters, in any order, add up the same, so `stop`, `pots`,
`tops`, `opts`, `post`, and `spot` all collide, in test 11. And short words have small
sums: test 10's 1992 different words, of 2 to 8 lowercase letters, add up to between 204
and 915, only 211 different totals, so they can't use more than 211 of the 2048 buckets,
however the table is built.

**Integers often hash to themselves.** GCC's `std::hash<int>` returns the number, and so
does Python's `hash` for small integers, with one exception, since `-1` is an error code
in CPython's C code: `hash(-1)` is `-2`, the same as `hash(-2)`. Keys that are multiples
of 1024 would all land in the same slot of a power-of-two table that uses the low bits,
which is one reason why Java's `HashMap` mixes the hash first.

**Not a cryptographic hash.** SHA-256 and its kind are built so that nobody can find two
inputs with the same hash, or an input with a given hash. A hash table doesn't need
that. It needs the keys it's given to spread out, and when those keys come from someone
who might choose them to collide, a hash with a secret random key, such as Rust's and
Python's SipHash, or Go's seeded hash, which section 24.9 showed.

---

## 25.7 A hash table of your own

Example 03 counts the words of its input with a hash table that it builds itself, with
separate chaining, and builds it twice: once with FNV-1a, and once with the sum of the
bytes. It prints the five most common words, and how long the chains got with each hash:

```text
$ cat words.txt
the cat sat on the mat and the dog sat on a log
listen silent enlist tinsel inlets
$ hashtable < words.txt
words: 18, different: 14
most common: the (3), sat (2), on (2), cat (1), mat (1)
FNV-1a: 16 buckets, 9 in use, longest chain 3, 21 steps to find every word
sum of bytes: 16 buckets, 7 in use, longest chain 5, 27 steps to find every word
```

The table starts with 8 buckets, each the head of a chain of entries. Adding a word
hashes it, picks a bucket with `h & (n − 1)`, which is `h % n` when n is a power of two,
and walks the chain: if the word is there, its count goes up, and if not, a new entry
joins the chain. When there are more words than buckets, the table doubles its buckets,
and every entry moves, since its bucket depends on n. That's O(n) for one add, but it
happens each time the size doubles, so it adds O(1) to each add on average, as section
24.4 showed for a growing list. The steps count how many entries a lookup of every word
would look at, 1 + 2 + … + k for a chain of k:

**C**

```c
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIRST_BUCKETS = 8, SHOWN = 5 };

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A uint32_t
// keeps the low 32 bits of the product, which is what FNV-1a wants.
static uint32_t fnv1a(const unsigned char *key, size_t length) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < length; i++) {
        h = (h ^ key[i]) * 16777619u;
    }
    return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
static uint32_t byte_sum(const unsigned char *key, size_t length) {
    uint32_t h = 0;
    for (size_t i = 0; i < length; i++) {
        h += key[i];
    }
    return h;
}

// An entry is a node of a linked list, the chain of its bucket. Its key points into the
// input, which outlives the tables, so nothing is copied.
typedef struct Entry {
    const unsigned char *key;
    size_t length;
    long count;
    long first;  // where the word first appeared, to break ties
    struct Entry *next;
} Entry;

typedef struct {
    uint32_t (*hash)(const unsigned char *, size_t);
    Entry **buckets;  // each one the first entry of its chain, or NULL
    size_t n;         // how many buckets, always a power of two
    size_t size;      // how many keys
} Table;

static void *checked(void *p) {
    if (!p) {
        fprintf(stderr, "hashtable: out of memory\n");
        exit(1);
    }
    return p;
}

static Table table_new(uint32_t (*hash)(const unsigned char *, size_t)) {
    Table t = {hash, checked(calloc(FIRST_BUCKETS, sizeof(Entry *))), FIRST_BUCKETS, 0};
    return t;
}

// The bucket for a key. n is a power of two, so the hash's low bits pick one:
// h & (n - 1) is h % n, without a division.
static Entry **bucket(Table *t, const unsigned char *key, size_t length) {
    return &t->buckets[t->hash(key, length) & (t->n - 1)];
}

// Every key's bucket depends on how many buckets there are, so every entry moves. In C
// that's relinking the nodes, with no copying. It's O(n), but it happens each time the
// size doubles, so it adds O(1) to each add on average, as with a growing array.
static void grow(Table *t) {
    Entry **old = t->buckets;
    size_t old_n = t->n;
    t->n *= 2;
    t->buckets = checked(calloc(t->n, sizeof(Entry *)));
    for (size_t i = 0; i < old_n; i++) {
        Entry *e = old[i];
        while (e) {
            Entry *next = e->next;
            Entry **head = bucket(t, e->key, e->length);
            e->next = *head;
            *head = e;
            e = next;
        }
    }
    free(old);
}

static void add(Table *t, const unsigned char *key, size_t length, long position) {
    Entry **head = bucket(t, key, length);
    for (Entry *e = *head; e; e = e->next) {
        if (e->length == length && memcmp(e->key, key, length) == 0) {
            e->count++;
            return;
        }
    }
    Entry *e = checked(malloc(sizeof *e));
    *e = (Entry){key, length, 1, position, *head};
    *head = e;
    if (++t->size > t->n) {
        grow(t);
    }
}

static void report(const char *name, const Table *t) {
    size_t used = 0, longest = 0, steps = 0;
    for (size_t i = 0; i < t->n; i++) {
        size_t length = 0;
        for (const Entry *e = t->buckets[i]; e; e = e->next) {
            length++;
        }
        used += length > 0;
        longest = length > longest ? length : longest;
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        steps += length * (length + 1) / 2;
    }
    printf("%s: %zu buckets, %zu in use, longest chain %zu, %zu %s to find every word\n",
           name, t->n, used, longest, steps, steps == 1 ? "step" : "steps");
}

static void table_free(Table *t) {
    for (size_t i = 0; i < t->n; i++) {
        Entry *e = t->buckets[i];
        while (e) {
            Entry *next = e->next;
            free(e);
            e = next;
        }
    }
    free(t->buckets);
}

// Most common first, and of words as common, the one that appeared first.
static int by_rank(const void *a, const void *b) {
    const Entry *x = *(const Entry *const *)a, *y = *(const Entry *const *)b;
    if (x->count != y->count) {
        return x->count > y->count ? -1 : 1;
    }
    return (x->first > y->first) - (x->first < y->first);
}

int main(void) {
    // Read all the input, which is UTF-8; the tables hash the bytes of each word.
    size_t length = 0, capacity = 1 << 16;
    unsigned char *input = checked(malloc(capacity));
    size_t got;
    while ((got = fread(input + length, 1, capacity - length, stdin)) > 0) {
        length += got;
        if (length == capacity) {
            capacity *= 2;
            input = checked(realloc(input, capacity));
        }
    }

    Table good = table_new(fnv1a), poor = table_new(byte_sum);
    long words = 0;
    const char *spaces = " \t\r\n";
    for (size_t i = 0; i < length;) {
        if (memchr(spaces, input[i], 4)) {
            i++;
            continue;
        }
        size_t start = i;
        while (i < length && !memchr(spaces, input[i], 4)) {
            i++;
        }
        add(&good, input + start, i - start, words);
        add(&poor, input + start, i - start, words);
        words++;
    }

    printf("words: %ld, different: %zu\n", words, good.size);
    if (good.size > 0) {
        Entry **ranked = checked(malloc(good.size * sizeof *ranked));
        size_t k = 0;
        for (size_t i = 0; i < good.n; i++) {
            for (Entry *e = good.buckets[i]; e; e = e->next) {
                ranked[k++] = e;
            }
        }
        qsort(ranked, good.size, sizeof *ranked, by_rank);
        printf("most common:");
        for (size_t i = 0; i < good.size && i < SHOWN; i++) {
            printf("%s %.*s (%ld)", i > 0 ? "," : "", (int)ranked[i]->length,
                   (const char *)ranked[i]->key, ranked[i]->count);
        }
        printf("\n");
        free(ranked);
    }
    report("FNV-1a", &good);
    report("sum of bytes", &poor);
    table_free(&good);
    table_free(&poor);
    free(input);
    return 0;
}
```

**C++**

```cpp
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t FIRST_BUCKETS = 8;
constexpr std::size_t SHOWN = 5;

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A uint32_t
// keeps the low 32 bits of the product, which is what FNV-1a wants.
std::uint32_t fnv1a(std::string_view key) {
    std::uint32_t h = 2166136261u;
    for (unsigned char b : key) {
        h = (h ^ b) * 16777619u;
    }
    return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
std::uint32_t byte_sum(std::string_view key) {
    std::uint32_t h = 0;
    for (unsigned char b : key) {
        h += b;
    }
    return h;
}

struct Entry {
    std::string key;
    long count;
    long first;  // where the word first appeared, to break ties
};

// A hash table that counts keys. Each bucket is a vector of the entries whose hash
// picks it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable {
public:
    using Hash = std::uint32_t (*)(std::string_view);

    explicit ChainedTable(Hash hash) : hash_(hash), buckets_(FIRST_BUCKETS) {}

    std::size_t size() const { return size_; }

    void add(std::string_view key, long position) {
        auto& chain = bucket(key);
        for (Entry& entry : chain) {
            if (entry.key == key) {
                entry.count++;
                return;
            }
        }
        chain.push_back({std::string(key), 1, position});
        if (++size_ > buckets_.size()) {
            grow();
        }
    }

    std::vector<Entry> entries() const {
        std::vector<Entry> out;
        for (const auto& chain : buckets_) {
            out.insert(out.end(), chain.begin(), chain.end());
        }
        return out;
    }

    void report(std::string_view name) const {
        std::size_t used = 0, longest = 0, steps = 0;
        for (const auto& chain : buckets_) {
            used += !chain.empty();
            longest = std::max(longest, chain.size());
            // Finding the k-th key of a chain looks at k entries, so finding all the
            // keys in a chain of n takes 1 + 2 + ... + n steps.
            steps += chain.size() * (chain.size() + 1) / 2;
        }
        std::cout << name << ": " << buckets_.size() << " buckets, " << used
                  << " in use, longest chain " << longest << ", " << steps
                  << (steps == 1 ? " step" : " steps") << " to find every word\n";
    }

private:
    // The number of buckets is a power of two, so the hash's low bits pick one:
    // h & (n - 1) is h % n, without a division.
    std::vector<Entry>& bucket(std::string_view key) {
        return buckets_[hash_(key) & (buckets_.size() - 1)];
    }

    // Every key's bucket depends on how many buckets there are, so every entry moves.
    // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
    // on average, as with a growing vector. Moving the entries moves their strings'
    // buffers too, rather than copying the characters.
    void grow() {
        std::vector<std::vector<Entry>> old(buckets_.size() * 2);
        old.swap(buckets_);
        for (auto& chain : old) {
            for (Entry& entry : chain) {
                bucket(entry.key).push_back(std::move(entry));
            }
        }
    }

    Hash hash_;
    std::vector<std::vector<Entry>> buckets_;
    std::size_t size_ = 0;
};

}  // namespace

int main() {
    // The input is UTF-8, and the tables hash the bytes of each word. >> reads the
    // words between spaces, tabs, and line breaks.
    ChainedTable good(fnv1a), poor(byte_sum);
    long words = 0;
    std::string word;
    while (std::cin >> word) {
        good.add(word, words);
        poor.add(word, words);
        words++;
    }

    std::cout << "words: " << words << ", different: " << good.size() << "\n";
    auto ranked = good.entries();
    // Most common first, and of words as common, the one that appeared first.
    std::ranges::sort(ranked, [](const Entry& a, const Entry& b) {
        return a.count != b.count ? a.count > b.count : a.first < b.first;
    });
    if (!ranked.empty()) {
        std::cout << "most common:";
        for (std::size_t i = 0; i < ranked.size() && i < SHOWN; i++) {
            std::cout << (i > 0 ? ", " : " ") << ranked[i].key << " (" << ranked[i].count
                      << ")";
        }
        std::cout << "\n";
    }
    good.report("FNV-1a");
    poor.report("sum of bytes");
    return 0;
}
```

**Rust**

```rust
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
use std::io::{self, Read};
use std::process::ExitCode;

const FIRST_BUCKETS: usize = 8;
const SHOWN: usize = 5;

/// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply, keeping
/// the low 32 bits of the product, which wrapping_mul does without panicking in a debug
/// build.
fn fnv1a(key: &[u8]) -> u32 {
    key.iter().fold(2166136261, |h, &b| {
        (h ^ u32::from(b)).wrapping_mul(16777619)
    })
}

/// A poor hash: words with the same letters, in any order, add up the same.
fn byte_sum(key: &[u8]) -> u32 {
    key.iter().map(|&b| u32::from(b)).sum()
}

/// An entry borrows its key from the input, which the 'a says must outlive the table.
struct Entry<'a> {
    key: &'a str,
    count: u64,
    first: usize, // where the word first appeared, to break ties
}

/// A hash table that counts keys. Each bucket is a Vec of the entries whose hash picks
/// it, and the table doubles its buckets when there are more keys than buckets.
struct ChainedTable<'a> {
    hash: fn(&[u8]) -> u32,
    buckets: Vec<Vec<Entry<'a>>>,
    size: usize,
}

impl<'a> ChainedTable<'a> {
    fn new(hash: fn(&[u8]) -> u32) -> ChainedTable<'a> {
        let buckets = (0..FIRST_BUCKETS).map(|_| Vec::new()).collect();
        ChainedTable {
            hash,
            buckets,
            size: 0,
        }
    }

    /// The bucket for a key. The number of buckets is a power of two, so the hash's low
    /// bits pick one: h & (n - 1) is h % n, without a division.
    fn bucket(&self, key: &str) -> usize {
        (self.hash)(key.as_bytes()) as usize & (self.buckets.len() - 1)
    }

    fn add(&mut self, key: &'a str, position: usize) {
        let b = self.bucket(key);
        if let Some(entry) = self.buckets[b].iter_mut().find(|entry| entry.key == key) {
            entry.count += 1;
            return;
        }
        self.buckets[b].push(Entry {
            key,
            count: 1,
            first: position,
        });
        self.size += 1;
        if self.size > self.buckets.len() {
            self.grow();
        }
    }

    /// Every key's bucket depends on how many buckets there are, so every entry moves.
    /// It's O(n), but it happens each time the size doubles, so it adds O(1) to each
    /// add on average, as with a growing Vec.
    fn grow(&mut self) {
        let bigger = (0..2 * self.buckets.len()).map(|_| Vec::new()).collect();
        let old = std::mem::replace(&mut self.buckets, bigger);
        for entry in old.into_iter().flatten() {
            let b = self.bucket(entry.key);
            self.buckets[b].push(entry);
        }
    }

    fn report(&self, name: &str) {
        let used = self
            .buckets
            .iter()
            .filter(|chain| !chain.is_empty())
            .count();
        let longest = self.buckets.iter().map(Vec::len).max().unwrap_or(0);
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        let steps: usize = self
            .buckets
            .iter()
            .map(|c| c.len() * (c.len() + 1) / 2)
            .sum();
        let word = if steps == 1 { "step" } else { "steps" };
        println!(
            "{name}: {} buckets, {used} in use, longest chain {longest}, {steps} {word} to \
             find every word",
            self.buckets.len()
        );
    }
}

fn main() -> ExitCode {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        eprintln!("hashtable: the input isn't UTF-8 text");
        return ExitCode::FAILURE;
    }
    // The tables hash the bytes of each word.
    let words: Vec<&str> = input
        .split([' ', '\t', '\r', '\n'])
        .filter(|word| !word.is_empty())
        .collect();
    let mut good = ChainedTable::new(fnv1a);
    let mut poor = ChainedTable::new(byte_sum);
    for (position, &word) in words.iter().enumerate() {
        good.add(word, position);
        poor.add(word, position);
    }

    println!("words: {}, different: {}", words.len(), good.size);
    let mut ranked: Vec<&Entry> = good.buckets.iter().flatten().collect();
    // Most common first, and of words as common, the one that appeared first.
    ranked.sort_by_key(|entry| (std::cmp::Reverse(entry.count), entry.first));
    if !ranked.is_empty() {
        let shown: Vec<String> = ranked
            .iter()
            .take(SHOWN)
            .map(|entry| format!("{} ({})", entry.key, entry.count))
            .collect();
        println!("most common: {}", shown.join(", "));
    }
    good.report("FNV-1a");
    poor.report("sum of bytes");
    ExitCode::SUCCESS
}
```

**Go**

```go
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
package main

import (
	"bufio"
	"cmp"
	"fmt"
	"io"
	"os"
	"slices"
	"strings"
)

const (
	firstBuckets = 8
	shown        = 5
)

// fnv1a is the 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A
// uint32 keeps the low 32 bits of the product, which is what FNV-1a wants. The standard
// library has it too, as hash/fnv's New32a.
func fnv1a(key string) uint32 {
	h := uint32(2166136261)
	for i := 0; i < len(key); i++ { // indexing a string gives its bytes
		h = (h ^ uint32(key[i])) * 16777619
	}
	return h
}

// byteSum is a poor hash: words with the same letters, in any order, add up the same.
func byteSum(key string) uint32 {
	var h uint32
	for i := 0; i < len(key); i++ {
		h += uint32(key[i])
	}
	return h
}

type entry struct {
	key   string
	count int
	first int // where the word first appeared, to break ties
}

// chainedTable is a hash table that counts keys. Each bucket is a slice of the entries
// whose hash picks it, and the table doubles its buckets when there are more keys than
// buckets.
type chainedTable struct {
	hash    func(string) uint32
	buckets [][]*entry
	size    int
}

func newTable(hash func(string) uint32) *chainedTable {
	return &chainedTable{hash: hash, buckets: make([][]*entry, firstBuckets)}
}

// bucket returns the index of a key's bucket. The number of buckets is a power of two,
// so the hash's low bits pick one: h & (n - 1) is h % n, without a division.
func (t *chainedTable) bucket(key string) int {
	return int(t.hash(key) & uint32(len(t.buckets)-1))
}

func (t *chainedTable) add(key string, position int) {
	b := t.bucket(key)
	for _, e := range t.buckets[b] {
		if e.key == key {
			e.count++
			return
		}
	}
	t.buckets[b] = append(t.buckets[b], &entry{key, 1, position})
	t.size++
	if t.size > len(t.buckets) {
		t.grow()
	}
}

// grow moves every entry, since every key's bucket depends on how many buckets there
// are. It's O(n), but it happens each time the size doubles, so it adds O(1) to each
// add on average, as with a growing slice.
func (t *chainedTable) grow() {
	old := t.buckets
	t.buckets = make([][]*entry, 2*len(old))
	for _, chain := range old {
		for _, e := range chain {
			b := t.bucket(e.key)
			t.buckets[b] = append(t.buckets[b], e)
		}
	}
}

func (t *chainedTable) report(out io.Writer, name string) {
	used, longest, steps := 0, 0, 0
	for _, chain := range t.buckets {
		if len(chain) > 0 {
			used++
		}
		longest = max(longest, len(chain))
		// Finding the k-th key of a chain looks at k entries, so finding all the keys in
		// a chain of n takes 1 + 2 + ... + n steps.
		steps += len(chain) * (len(chain) + 1) / 2
	}
	word := "steps"
	if steps == 1 {
		word = "step"
	}
	fmt.Fprintf(out, "%s: %d buckets, %d in use, longest chain %d, %d %s to find every word\n",
		name, len(t.buckets), used, longest, steps, word)
}

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "hashtable: can't read the input")
		os.Exit(1)
	}
	// The input is UTF-8, and the tables hash the bytes of each word.
	words := strings.FieldsFunc(string(input), func(r rune) bool {
		return r == ' ' || r == '\t' || r == '\r' || r == '\n'
	})
	good, poor := newTable(fnv1a), newTable(byteSum)
	for position, word := range words {
		good.add(word, position)
		poor.add(word, position)
	}

	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	fmt.Fprintf(out, "words: %d, different: %d\n", len(words), good.size)
	var ranked []*entry
	for _, chain := range good.buckets {
		ranked = append(ranked, chain...)
	}
	// Most common first, and of words as common, the one that appeared first.
	slices.SortFunc(ranked, func(a, b *entry) int {
		return cmp.Or(cmp.Compare(b.count, a.count), cmp.Compare(a.first, b.first))
	})
	if len(ranked) > 0 {
		var shownWords []string
		for _, e := range ranked[:min(shown, len(ranked))] {
			shownWords = append(shownWords, fmt.Sprintf("%s (%d)", e.key, e.count))
		}
		fmt.Fprintf(out, "most common: %s\n", strings.Join(shownWords, ", "))
	}
	good.report(out, "FNV-1a")
	poor.report(out, "sum of bytes")
}
```

**Python**

```python
# Counts the words of its input with a hash table of its own: an array of buckets, each
# a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
# and one with a poor hash, the sum of the bytes, and prints the most common words, and
# how long the chains got with each.
import re
import sys
from collections.abc import Callable

FIRST_BUCKETS = 8
SHOWN = 5  # how many of the most common words to print


def fnv1a(key: bytes) -> int:
    """The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply."""
    h = 2166136261
    for b in key:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF  # & keeps the 32 bits that C would
    return h


def byte_sum(key: bytes) -> int:
    """A poor hash: words with the same letters, in any order, add up the same."""
    return sum(key)


class Entry:
    def __init__(self, key: bytes, first: int) -> None:
        self.key = key
        self.count = 0
        self.first = first  # where the word first appeared, to break ties


class ChainedTable:
    """A hash table that counts keys. Each bucket is a list of the entries whose hash
    picks it, and the table doubles its buckets when there are more keys than buckets."""

    def __init__(self, hash: Callable[[bytes], int]) -> None:
        self.hash = hash
        self.buckets: list[list[Entry]] = [[] for _ in range(FIRST_BUCKETS)]
        self.size = 0

    def bucket(self, key: bytes) -> list[Entry]:
        # The number of buckets is a power of two, so the hash's low bits pick one:
        # h & (n - 1) is h % n, without a division.
        return self.buckets[self.hash(key) & (len(self.buckets) - 1)]

    def add(self, key: bytes, position: int) -> None:
        chain = self.bucket(key)
        for entry in chain:
            if entry.key == key:
                entry.count += 1
                return
        entry = Entry(key, position)
        entry.count = 1
        chain.append(entry)
        self.size += 1
        if self.size > len(self.buckets):
            self.grow()

    def grow(self) -> None:
        # Every key's bucket depends on how many buckets there are, so every entry
        # moves. That's O(n), but it happens each time the size doubles, so it adds
        # O(1) to each add on average, as with a growing list.
        old = self.buckets
        self.buckets = [[] for _ in range(2 * len(old))]
        for chain in old:
            for entry in chain:
                self.bucket(entry.key).append(entry)

    def entries(self) -> list[Entry]:
        return [entry for chain in self.buckets for entry in chain]

    def report(self) -> str:
        used = sum(1 for chain in self.buckets if chain)
        longest = max(len(chain) for chain in self.buckets)
        # Finding the k-th key of a chain looks at k entries, so finding all the keys in
        # a chain of n takes 1 + 2 + ... + n steps.
        steps = sum(len(chain) * (len(chain) + 1) // 2 for chain in self.buckets)
        return (
            f"{len(self.buckets)} buckets, {used} in use, longest chain {longest}, "
            f"{steps} {'step' if steps == 1 else 'steps'} to find every word"
        )


def main() -> None:
    # The input is UTF-8, and the tables hash the bytes of each word.
    keys = [word for word in re.split(rb"[ \t\r\n]+", sys.stdin.buffer.read()) if word]
    good, poor = ChainedTable(fnv1a), ChainedTable(byte_sum)
    for position, key in enumerate(keys):
        good.add(key, position)
        poor.add(key, position)

    print(f"words: {len(keys)}, different: {good.size}")
    ranked = sorted(good.entries(), key=lambda e: (-e.count, e.first))
    if ranked:
        shown = [f"{e.key.decode()} ({e.count})" for e in ranked[:SHOWN]]
        print(f"most common: {', '.join(shown)}")
    print(f"FNV-1a: {good.report()}")
    print(f"sum of bytes: {poor.report()}")


if __name__ == "__main__":
    main()
```

**JavaScript**

```js
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
import { readFileSync } from "node:fs";

const FIRST_BUCKETS = 8;
const SHOWN = 5;
const encoder = new TextEncoder();

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A string is
// UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. Math.imul
// multiplies as 32-bit integers, keeping the low 32 bits, and >>> 0 reads them as a
// number from 0 to 2^32 - 1.
function fnv1a(key) {
  let h = 2166136261;
  for (const b of encoder.encode(key)) {
    h = Math.imul(h ^ b, 16777619) >>> 0;
  }
  return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
function byteSum(key) {
  let h = 0;
  for (const b of encoder.encode(key)) {
    h += b;
  }
  return h;
}

// A hash table that counts keys. Each bucket is an array of the entries whose hash
// picks it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable {
  constructor(hash) {
    this.hash = hash;
    this.buckets = Array.from({ length: FIRST_BUCKETS }, () => []);
    this.size = 0;
  }

  // The number of buckets is a power of two, so the hash's low bits pick one:
  // h & (n - 1) is h % n, without a division.
  bucket(key) {
    return this.buckets[this.hash(key) & (this.buckets.length - 1)];
  }

  add(key, position) {
    const chain = this.bucket(key);
    const entry = chain.find((e) => e.key === key);
    if (entry !== undefined) {
      entry.count++;
      return;
    }
    // first is where the word first appeared, to break ties.
    chain.push({ key, count: 1, first: position });
    this.size++;
    if (this.size > this.buckets.length) {
      this.grow();
    }
  }

  // Every key's bucket depends on how many buckets there are, so every entry moves.
  // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
  // on average, as with a growing array.
  grow() {
    const old = this.buckets;
    this.buckets = Array.from({ length: 2 * old.length }, () => []);
    for (const entry of old.flat()) {
      this.bucket(entry.key).push(entry);
    }
  }

  report(name) {
    let used = 0;
    let longest = 0;
    let steps = 0;
    for (const chain of this.buckets) {
      used += chain.length > 0 ? 1 : 0;
      longest = Math.max(longest, chain.length);
      // Finding the k-th key of a chain looks at k entries, so finding all the keys in
      // a chain of n takes 1 + 2 + ... + n steps.
      steps += (chain.length * (chain.length + 1)) / 2;
    }
    return (
      `${name}: ${this.buckets.length} buckets, ${used} in use, longest chain ${longest}, ` +
      `${steps} ${steps === 1 ? "step" : "steps"} to find every word`
    );
  }
}

function main() {
  // The input is UTF-8, and the tables hash the bytes of each word.
  const words = readFileSync(0, "utf8")
    .split(/[ \t\r\n]+/)
    .filter((word) => word !== "");
  const good = new ChainedTable(fnv1a);
  const poor = new ChainedTable(byteSum);
  words.forEach((word, position) => {
    good.add(word, position);
    poor.add(word, position);
  });

  const out = [`words: ${words.length}, different: ${good.size}`];
  // Most common first, and of words as common, the one that appeared first.
  const ranked = good.buckets
    .flat()
    .sort((a, b) => b.count - a.count || a.first - b.first);
  if (ranked.length > 0) {
    const shown = ranked.slice(0, SHOWN).map((e) => `${e.key} (${e.count})`);
    out.push(`most common: ${shown.join(", ")}`);
  }
  out.push(good.report("FNV-1a"), poor.report("sum of bytes"));
  process.stdout.write(out.join("\n") + "\n");
}

main();
```

**TypeScript**

```ts
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
import { readFileSync } from "node:fs";

const FIRST_BUCKETS = 8;
const SHOWN = 5;
const encoder = new TextEncoder();

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A string is
// UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. Math.imul
// multiplies as 32-bit integers, keeping the low 32 bits, and >>> 0 reads them as a
// number from 0 to 2^32 - 1.
function fnv1a(key: string): number {
  let h = 2166136261;
  for (const b of encoder.encode(key)) {
    h = Math.imul(h ^ b, 16777619) >>> 0;
  }
  return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
function byteSum(key: string): number {
  let h = 0;
  for (const b of encoder.encode(key)) {
    h += b;
  }
  return h;
}

// A hash table that counts keys. Each bucket is an array of the entries whose hash
// picks it, and the table doubles its buckets when there are more keys than buckets.
interface Entry {
  key: string;
  count: number;
  first: number; // where the word first appeared, to break ties
}

class ChainedTable {
  hash: (key: string) => number;
  buckets: Entry[][];
  size: number;

  constructor(hash: (key: string) => number) {
    this.hash = hash;
    this.buckets = Array.from({ length: FIRST_BUCKETS }, (): Entry[] => []);
    this.size = 0;
  }

  // The number of buckets is a power of two, so the hash's low bits pick one:
  // h & (n - 1) is h % n, without a division.
  bucket(key: string): Entry[] {
    return this.buckets[this.hash(key) & (this.buckets.length - 1)];
  }

  add(key: string, position: number): void {
    const chain = this.bucket(key);
    const entry = chain.find((e) => e.key === key);
    if (entry !== undefined) {
      entry.count++;
      return;
    }
    chain.push({ key, count: 1, first: position });
    this.size++;
    if (this.size > this.buckets.length) {
      this.grow();
    }
  }

  // Every key's bucket depends on how many buckets there are, so every entry moves.
  // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
  // on average, as with a growing array.
  grow(): void {
    const old = this.buckets;
    this.buckets = Array.from({ length: 2 * old.length }, (): Entry[] => []);
    for (const entry of old.flat()) {
      this.bucket(entry.key).push(entry);
    }
  }

  report(name: string): string {
    let used = 0;
    let longest = 0;
    let steps = 0;
    for (const chain of this.buckets) {
      used += chain.length > 0 ? 1 : 0;
      longest = Math.max(longest, chain.length);
      // Finding the k-th key of a chain looks at k entries, so finding all the keys in
      // a chain of n takes 1 + 2 + ... + n steps.
      steps += (chain.length * (chain.length + 1)) / 2;
    }
    return (
      `${name}: ${this.buckets.length} buckets, ${used} in use, longest chain ${longest}, ` +
      `${steps} ${steps === 1 ? "step" : "steps"} to find every word`
    );
  }
}

function main(): void {
  // The input is UTF-8, and the tables hash the bytes of each word.
  const words = readFileSync(0, "utf8")
    .split(/[ \t\r\n]+/)
    .filter((word) => word !== "");
  const good = new ChainedTable(fnv1a);
  const poor = new ChainedTable(byteSum);
  words.forEach((word, position) => {
    good.add(word, position);
    poor.add(word, position);
  });

  const out = [`words: ${words.length}, different: ${good.size}`];
  // Most common first, and of words as common, the one that appeared first.
  const ranked = good.buckets
    .flat()
    .sort((a, b) => b.count - a.count || a.first - b.first);
  if (ranked.length > 0) {
    const shown = ranked.slice(0, SHOWN).map((e) => `${e.key} (${e.count})`);
    out.push(`most common: ${shown.join(", ")}`);
  }
  out.push(good.report("FNV-1a"), poor.report("sum of bytes"));
  process.stdout.write(out.join("\n") + "\n");
}

main();
```

**Dart**

```dart
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
import 'dart:convert';
import 'dart:io';

const firstBuckets = 8;
const shown = 5;

/// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A String
/// is UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. A Dart
/// int has 64 bits, so & keeps the low 32 bits of the product.
int fnv1a(String key) {
  var h = 2166136261;
  for (final b in utf8.encode(key)) {
    h = ((h ^ b) * 16777619) & 0xFFFFFFFF;
  }
  return h;
}

/// A poor hash: words with the same letters, in any order, add up the same.
int byteSum(String key) => utf8.encode(key).fold(0, (h, b) => h + b);

class Entry {
  final String key;
  var count = 1;
  final int first; // where the word first appeared, to break ties
  Entry(this.key, this.first);
}

/// A hash table that counts keys. Each bucket is a list of the entries whose hash picks
/// it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable {
  final int Function(String) hash;
  var buckets = List.generate(firstBuckets, (_) => <Entry>[]);
  var size = 0;

  ChainedTable(this.hash);

  /// The number of buckets is a power of two, so the hash's low bits pick one:
  /// h & (n - 1) is h % n, without a division.
  List<Entry> bucket(String key) => buckets[hash(key) & (buckets.length - 1)];

  void add(String key, int position) {
    final chain = bucket(key);
    for (final entry in chain) {
      if (entry.key == key) {
        entry.count++;
        return;
      }
    }
    chain.add(Entry(key, position));
    size++;
    if (size > buckets.length) grow();
  }

  /// Every key's bucket depends on how many buckets there are, so every entry moves.
  /// It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
  /// on average, as with a growing list.
  void grow() {
    final old = buckets;
    buckets = List.generate(2 * old.length, (_) => <Entry>[]);
    for (final entry in old.expand((chain) => chain)) {
      bucket(entry.key).add(entry);
    }
  }

  String report(String name) {
    var used = 0, longest = 0, steps = 0;
    for (final chain in buckets) {
      if (chain.isNotEmpty) used++;
      if (chain.length > longest) longest = chain.length;
      // Finding the k-th key of a chain looks at k entries, so finding all the keys in
      // a chain of n takes 1 + 2 + ... + n steps.
      steps += chain.length * (chain.length + 1) ~/ 2;
    }
    return '$name: ${buckets.length} buckets, $used in use, longest chain $longest, '
        '$steps ${steps == 1 ? 'step' : 'steps'} to find every word';
  }
}

Future<void> main() async {
  // The input is UTF-8, and the tables hash the bytes of each word.
  final text = await utf8.decodeStream(stdin);
  final words = text.split(RegExp(r'[ \t\r\n]+')).where((w) => w.isNotEmpty);
  final good = ChainedTable(fnv1a), poor = ChainedTable(byteSum);
  var count = 0;
  for (final word in words) {
    good.add(word, count);
    poor.add(word, count);
    count++;
  }

  final out = StringBuffer('words: $count, different: ${good.size}\n');
  final ranked = good.buckets.expand((chain) => chain).toList()
    // Most common first, and of words as common, the one that appeared first.
    ..sort(
      (a, b) =>
          a.count != b.count ? b.count - a.count : a.first.compareTo(b.first),
    );
  if (ranked.isNotEmpty) {
    final shownWords = ranked.take(shown).map((e) => '${e.key} (${e.count})');
    out.writeln('most common: ${shownWords.join(', ')}');
  }
  out
    ..writeln(good.report('FNV-1a'))
    ..writeln(poor.report('sum of bytes'));
  stdout.write(out);
}
```

**Kotlin**

```kotlin
// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
const val FIRST_BUCKETS = 8
const val SHOWN = 5

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A String is
// UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. A UInt
// keeps the low 32 bits of the product. A Byte is from -128 to 127, and b.toUInt()
// would copy its sign bit into the 24 bits above it, so the byte goes through UByte
// first.
fun fnv1a(key: String): UInt {
    var h = 2166136261u
    for (b in key.toByteArray()) {
        h = (h xor b.toUByte().toUInt()) * 16777619u
    }
    return h
}

// A poor hash: words with the same letters, in any order, add up the same.
fun byteSum(key: String): UInt = key.toByteArray().sumOf { it.toUByte().toUInt() }

class Entry(val key: String, val first: Int) { // first: where it appeared, to break ties
    var count = 1
}

// A hash table that counts keys. Each bucket is a list of the entries whose hash picks
// it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable(val hash: (String) -> UInt) {
    var buckets = List(FIRST_BUCKETS) { mutableListOf<Entry>() }
    var size = 0

    // The number of buckets is a power of two, so the hash's low bits pick one:
    // h & (n - 1) is h % n, without a division.
    fun bucket(key: String) = buckets[(hash(key) and (buckets.size - 1).toUInt()).toInt()]

    fun add(key: String, position: Int) {
        val chain = bucket(key)
        val entry = chain.find { it.key == key }
        if (entry != null) {
            entry.count++
            return
        }
        chain.add(Entry(key, position))
        size++
        if (size > buckets.size) grow()
    }

    // Every key's bucket depends on how many buckets there are, so every entry moves.
    // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
    // on average, as with a growing list.
    fun grow() {
        val old = buckets
        buckets = List(2 * old.size) { mutableListOf<Entry>() }
        for (entry in old.flatten()) bucket(entry.key).add(entry)
    }

    fun report(name: String): String {
        val used = buckets.count { it.isNotEmpty() }
        val longest = buckets.maxOf { it.size }
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        val steps = buckets.sumOf { it.size * (it.size + 1) / 2 }
        return "$name: ${buckets.size} buckets, $used in use, longest chain $longest, " +
            "$steps ${if (steps == 1) "step" else "steps"} to find every word"
    }
}

fun main() {
    // The input is UTF-8, and the tables hash the bytes of each word.
    val text = System.`in`.readBytes().toString(Charsets.UTF_8)
    val words = text.split(Regex("[ \t\r\n]+")).filter { it.isNotEmpty() }
    val good = ChainedTable(::fnv1a)
    val poor = ChainedTable(::byteSum)
    for ((position, word) in words.withIndex()) {
        good.add(word, position)
        poor.add(word, position)
    }

    val out = StringBuilder("words: ${words.size}, different: ${good.size}\n")
    // Most common first, and of words as common, the one that appeared first.
    val ranked =
        good.buckets
            .flatten()
            .sortedWith(compareByDescending<Entry> { it.count }.thenBy { it.first })
    if (ranked.isNotEmpty()) {
        val shown = ranked.take(SHOWN).joinToString(", ") { "${it.key} (${it.count})" }
        out.append("most common: $shown\n")
    }
    out.append(good.report("FNV-1a")).append("\n")
    out.append(poor.report("sum of bytes")).append("\n")
    print(out)
}
```

The **load factor** is the number of keys over the number of buckets. This table keeps
it at most 1, as GCC's `std::unordered_map` does by default; Java's `HashMap` keeps it
at most 0.75. With a hash that looks random, a chain has α keys on average, for a load
factor α, and a lookup of a key that's there looks at about 1 + α/2 of them, so the
table stays O(1) as long as α is bounded and the hash is good.

Test 10, with 30,000 words, 1992 of them different, shows how good FNV-1a is, and how
bad the sum is:

```text
FNV-1a: 2048 buckets, 1297 in use, longest chain 5, 2943 steps to find every word
sum of bytes: 2048 buckets, 211 in use, longest chain 37, 17288 steps to find every word
```

A hash that put each key in a random bucket would leave about 1 − e<sup>−n/m</sup> of
the m buckets in use, for n keys: 1274 of 2048, here. FNV-1a's 1297 is as good as
random, and 2943 steps is about 1.5 for each word. The sum of the bytes uses 211
buckets, as many as there are totals, and takes 8.7 steps for each word, almost six
times as many.

This is the table that chapters 6, 7, and 21 promised for C, where they found words,
keys, and lines by comparing with each one in turn. A few things the code shows about
the languages:

- **C** chains nodes from `malloc`, and each key points into the input, which outlives
  the table, so no word is copied. Growing relinks the nodes into the new buckets,
  without copying them, and puts each at the head of its chain, so the chains come out
  in another order than in the other languages, with the same lengths.
- **C++** and **Rust** keep each chain in a vector. Rust's entries borrow their keys
  from the input, and the lifetime `'a` makes the compiler check that the input lives
  longer than the table. C++ moves each entry's `std::string` when the table grows,
  which moves the pointer to its characters, not the characters.
- **Go** uses slices, and notes that the standard library has FNV-1a too, as
  `hash/fnv`'s `New32a`.
- **JavaScript**, **TypeScript**, **Dart**, and **Kotlin** strings are UTF-16 inside, so
  each hashes the word's UTF-8 bytes, for the same buckets as the other languages:
  `TextEncoder` in JavaScript, `utf8.encode` in Dart, and `encodeToByteArray` in Kotlin.
- **Keeping 32 bits.** C, C++, and Go multiply `uint32` numbers, which wrap around at
  2<sup>32</sup>. Rust uses `wrapping_mul`, since `*` would panic on overflow in a debug
  build. JavaScript's `Math.imul` multiplies as 32-bit integers, and `>>> 0` reads the
  result as unsigned. Python and Dart keep the low 32 bits with `& 0xFFFFFFFF`, and
  Kotlin uses a `UInt`. A Kotlin `Byte` is from −128 to 127, and `b.toUInt()` would copy
  its sign bit into the 24 bits above it, so the byte goes through `UByte` first.

---

## 25.8 Open addressing, deletion, and how each language's map is built

**Open addressing** keeps every key in the array of slots itself, with no chains. A key
starts at the slot its hash picks, and if that one is taken, it goes on to another, by a
fixed rule. The simplest rule is **linear probing**, the next slot along, around to slot
0 after the last, and a lookup follows the same path until it finds the key or an empty
slot. There are no nodes and no pointers to follow, so a lookup reads slots that sit
side by side in memory, which the caches reward, as section 24.9 showed.

The price is that the table must never fill up, and that it slows down sooner than a
chained one as it fills. Keys gather in runs, since a key that lands anywhere in a run
joins the end of it, so a long run grows faster than a short one. Knuth worked out how
many slots linear probing looks at, on average, with a hash that looks random, for a
load factor α:

```text
to find a key that's there:      (1 + 1/(1 − α)) / 2
to learn that a key isn't there: (1 + 1/(1 − α)²) / 2
```

| Load factor | Slots to find a key | Slots to miss one |
| --- | --- | --- |
| 0.5 | 1.5 | 2.5 |
| 0.75 | 2.5 | 8.5 |
| 0.875 | 4.5 | 32.5 |

A simulation with 65,536 slots and random hashes agrees with these to within 2%. That's
why tables with open addressing grow at two thirds full, as Python's does, or three
quarters, as exercise 25.3's does, and why the ones that go to seven eighths look at
many slots at once, as Go's and Rust's do.

**Deletion needs a tombstone.** Emptying a deleted key's slot would break every search
that passed through it on the way to a key further along, since a search stops at an
empty slot. So a deleted key leaves a **tombstone**, a mark that a search walks past and
an insert can reuse. Tombstones fill the table as keys do, so they count toward when it
grows, and a rebuild leaves them behind. Exercise 25.3 builds exactly this, and its
tests check where every key goes. Its stretch is the other way: on a delete, move the
keys after it back, so that no tombstone is needed.

Here's how each language builds its own map. None of it is in the language standards,
except where the table says so; it's what the libraries this book uses did when this
chapter was written, read from their sources, or measured:

| Language | Collisions | Slots | Grows when it's | Deleting | Order of a walk |
| --- | --- | --- | --- | --- | --- |
| C++ (GCC) | Chaining, through one linked list of nodes | A prime number: 13, 29, 59, 127, and so on | Full: one key for each bucket | Unlinks the node | Unspecified |
| Java, Kotlin | Chaining, and a bin of 8 or more becomes a red-black tree | A power of two, from 16 | Three quarters full | Unlinks the node | Unspecified; `LinkedHashMap` keeps insertion order |
| Python | Open addressing, in an index of positions in an array of entries | A power of two, from 8 | Two thirds full | A tombstone in the index | Insertion order, which the language promises |
| Dart | Open addressing, in an index of positions in a list of entries | A power of two, from 8 | Half full, counting deleted entries | A deleted mark in the list | Insertion order, for `LinkedHashMap`, the default |
| Go | A Swiss table: groups of 8 slots, and quadratic probing from group to group | A power of two in each table, and tables of at most 1024 slots | Seven eighths full | A tombstone, unless the group has an empty slot | Random, on purpose |
| Rust | A Swiss table: groups of 16 slots on x86-64, and quadratic probing from group to group | A power of two | Seven eighths full, for 16 slots or more | A tombstone | A different order on each run |

**C++: nodes, and a promise about them.** The standard says that rehashing an
`unordered_map` doesn't invalidate pointers or references to its elements, and it gives
the table an interface of buckets, with `bucket_count`, `bucket(key)`, and a way to walk
one bucket. Both all but require chaining with a node for each element, which can stay
where it is while the buckets change. GCC keeps every node in one singly linked list,
and each bucket points to the node before its first, so that walking the whole map is
walking one list. It starts with 1 bucket, grows to 13 when the first key arrives, and
then, each time the keys outnumber the buckets, to a prime from its list a little over
twice as many:

```text
1 -> 13
14 -> 29
30 -> 59
60 -> 127
```

**Java and Kotlin: chains that turn into trees.** `HashMap` keeps a power of two of
bins, 16 at first, and doubles them when the 13th key arrives, at three quarters full.
Each bin is a chain of `Node`s. When one bin reaches 8 keys, and the table has at least
64 bins, the chain becomes a red-black tree of `TreeNode`s, so that a bin of n keys that
all collide takes O(log n) to search; in a smaller table, the table doubles instead.
That's the answer to the string hash of section 25.2, which an attacker can make collide
at will. `LinkedHashMap`, which Kotlin's `mutableMapOf` returns, threads a doubly linked
list through the entries as well, with `before` and `after` fields, for insertion order.

**Python and Dart: an index, and the entries in order.** CPython's `dict` keeps the
entries, each a key and its value, in an array in the order they were added, and a
separate **index**, a power-of-two array of small numbers, each the position of an
entry, or −1 for empty, or −2 for a tombstone. The index is what's probed, with open
addressing, and its numbers are 1, 2, 4, or 8 bytes each, as few as the table's size
allows, so the part that's probed is small. A walk goes through the entries array, which
is why a `dict` came to keep insertion order in Python 3.6, as section 7.9 told. The
index grows when two thirds of it is used: `sys.getsizeof` jumps as the 6th, 11th, 22nd,
43rd, and 86th keys arrive. Dart's VM builds its default map the same way, and the
comment at the top of its source says so: "Hash table with open addressing that
separates the index from keys/values." Its index has twice as many slots as its list has
room for entries, so it's never more than half full, and when the list fills up, it
makes the same choice as exercise 25.3: if more than a quarter of the entries are
deleted, it rebuilds at the same size, and if not, it doubles.

**Go and Rust: Swiss tables.** Both use a design from Google's Abseil library, the
**Swiss table**. The slots are in groups, and each group has a control byte for each
slot: empty, deleted, or full, and when it's full, the byte holds 7 bits of the key's
hash. A lookup takes the 7 bits of its own hash and compares them with every control
byte of a group at once, with a few 64-bit operations for Go's groups of 8, or a couple
of SSE2 instructions for Rust's groups of 16 on x86-64. Only the slots whose 7 bits
match, about 1 in 128 of the others, get a real key comparison. If the group has no
match and no empty slot, the lookup goes on to another group. So a table can be seven
eighths full and still find most keys in its first group. Rust's `HashMap` is the
hashbrown crate's table, and its `capacity`, how many keys fit before it grows, goes 3,
7, 14, 28, 56, and 112, which from 14 on is seven eighths of 16, 32, 64, and 128 slots.
Go's maps have used Swiss tables since Go 1.24, and add a twist to keep growth short: no
table grows past 1024 slots, and a map that needs more splits a table in two and keeps a
directory of tables, so a single insert never moves more than 1024 keys.

**JavaScript: only what's promised.** The language standard asks a `Map` for insertion
order, and for lookups that take less than linear time on average, and leaves the rest
to each engine. Nothing in Node shows which table V8 uses.

---

## 25.9 Keys of your own

A table needs two things from a key's type: a way to tell if two keys are equal, and a
hash. They have to agree: if two keys are equal, their hashes must be equal too, or the
table will look for a key in a slot where an equal one never went. Here's a point with
two whole numbers, as a key, in each language:

**C** has no table, so you write both functions, as example 03 and exercise 25.3 do for
strings: one that hashes the bytes of a key, and one that compares two keys.

**C++** asks for `operator==`, which C++20 can write for you with `= default`, and a
specialization of `std::hash`. The standard library has nothing to combine two hashes
into one, so this packs both numbers into 64 bits and hashes that:

```cpp
struct Point {
    int x, y;
    bool operator==(const Point&) const = default;
};

template <>
struct std::hash<Point> {
    std::size_t operator()(const Point& p) const noexcept {
        auto bits = static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.x)) << 32 |
                    static_cast<std::uint32_t>(p.y);
        return std::hash<std::uint64_t>{}(bits);
    }
};

std::unordered_map<Point, int> seen;
```

**Rust** derives them, and the derived `Hash` feeds each field to the hasher in turn. A
type with an `f64` field can't derive `Eq` or `Hash`, since `NaN` isn't equal to itself,
so the compiler refuses floats as keys with `the trait bound f64: Eq is not satisfied`:

```rust
#[derive(PartialEq, Eq, Hash)]
struct Point {
    x: i32,
    y: i32,
}
```

**Go** needs nothing: a struct whose fields can be compared with `==` can be a key, as
can an array. A slice, a map, or a function can't, and `map[[]int]int` doesn't compile,
with `invalid map key type []int`:

```go
type point struct{ x, y int }

seen := map[point]int{}
seen[point{1, 2}] = 3
```

**Python** hashes a `dataclass` that's `frozen`, which can't be changed after it's made.
A class that defines `__eq__` and not `__hash__` gets no hash at all, so `{Loose(): 1}`
raises `TypeError: unhashable type: 'Loose'`, as a list does. A tuple, such as `(1, 2)`,
is a key as it is:

```python
from dataclasses import dataclass

@dataclass(frozen=True)
class Point:
    x: int
    y: int

seen = {Point(1, 2): 3}
```

**JavaScript** and **TypeScript** compare `Map` keys as `===` does, except that `NaN`
equals itself, so an object is only equal to itself: `new Map([[{x: 1, y: 2}, 3]])` has
no value for another `{x: 1, y: 2}`. There's no way to give a class its own equality, so
the usual answer is a string made from the fields:

```js
const key = (p) => `${p.x},${p.y}`;
seen.set(key({ x: 1, y: 2 }), 3);
```

**Dart** asks for `==` and `hashCode`, and `Object.hash` combines the fields' hashes. A
record, such as `(1, 2)`, is equal to every record with equal fields, and hashes the
same, so it's a key as it is:

```dart
class Point {
  final int x, y;
  const Point(this.x, this.y);

  @override
  bool operator ==(Object other) => other is Point && other.x == x && other.y == y;

  @override
  int get hashCode => Object.hash(x, y);
}
```

**Kotlin** writes `equals` and `hashCode` for a `data class`, from the fields in its
constructor. Arrays compare by identity, so an `IntArray` is a poor key, and Kotlin
warns about `==` on arrays:

```kotlin
data class Point(val x: Int, val y: Int)

val seen = hashMapOf(Point(1, 2) to 3)
```

**Don't change a key while it's in a table.** A table files a key under its hash when it
goes in. If the key changes after that, its hash does too, so a lookup with the changed
key goes to the wrong slot, and a lookup with the old value goes to the right slot but
finds a key that isn't equal to it any more. In Kotlin, with
`data class Moving(var x: Int)`, a map that holds `Moving(1)` whose `x` then becomes 2
has a size of 1, and no value for the key itself, for `Moving(1)`, or for `Moving(2)`.
That's why Python's built-in types that can change, such as lists, dicts, and sets, have
no hash, why Rust's maps never hand out a key that can be changed, and why the other
languages leave it to you.

---

## 25.10 Why each language looks the way it does

- **C** (1972) defines `a[i]` as `*(a + i)`: an array is a pointer and some arithmetic,
  with nothing that checks i, which is as fast as indexing gets and the source of most
  buffer overflows. The standard library has no hash table. POSIX's `<search.h>` has
  `hsearch`, but it works on one table for the whole program, which must be given its
  largest size when it's made, and only GNU adds `hsearch_r` for more than one. So C
  programs write their own, as example 03 does, or use a library.
- **C++** added `std::unordered_map` in C++11, after years as a library extension, and
  the interface it standardized, with buckets that a program can walk and elements that
  never move, fixed its design as chaining. Tables with open addressing, such as
  Abseil's `flat_hash_map`, a Swiss table, and Boost's `unordered_flat_map`, give up
  those promises to keep their keys in one array, and so they live outside the standard.
- **Rust** checks every index, and panics rather than read past the end. Its strings are
  always valid UTF-8, so `s[i]` was left out rather than made slow or wrong. Its
  `HashMap` defaults to SipHash-1-3 with random keys, which keeps an attacker from
  choosing keys that collide, and it has been the hashbrown crate's Swiss table since
  Rust 1.36, in 2019.
- **Go** built its map into the language, with its own syntax, years before Go 1.18 gave
  it generics, so `map[K]V` worked for every key type from the start. It randomizes the
  order of a walk over a map so that no program can depend on one, and it moved to Swiss
  tables in Go 1.24, in 2025, without a change to the language.
- **Python** runs on dictionaries: a module's global names, an object's attributes, and
  a call's keyword arguments are all `dict`s, so CPython tunes its `dict` as hard as
  anything it has. The compact layout of section 25.8 came in 3.6, to save memory, and
  kept insertion order as a side effect, which 3.7 made a promise. PEP 393, in 3.3, made
  every string an array of fixed-width characters, so that `s[i]` is O(1).
- **JavaScript** used objects as maps for twenty years, with keys that could only be
  strings, and with keys such as `toString` inherited from `Object.prototype`. ES2015
  added `Map` and `Set`, with any value as a key, and insertion order. Its strings are
  UTF-16 code units, as section 6.9 told.
- **TypeScript** keeps JavaScript's maps and strings, and its types can't make two
  different objects equal as keys.
- **Dart** gave its default map insertion order, as a `LinkedHashMap`, and its VM builds
  it with an index and a list of entries, as CPython does. `HashMap`, from
  `dart:collection`, makes no promise about order.
- **Kotlin** runs on the JVM, whose `HashMap` dates from Java 1.2, in 1998. Java 8, in
  2014, made long bins into trees, to defend against keys built to collide, as Java's
  string hash makes easy. Kotlin's `mutableMapOf` returns a `LinkedHashMap`, so that a
  map's order is the order of its keys' arrival, as in Python and Dart.

---

## 25.11 Pitfalls

**A grid whose rows are one row.** In Python, `[[0] * 3] * 2` is a list of two
references to the same list, so `g[0][0] = 1` changes both rows:
`[[1, 0, 0], [1, 0, 0]]`. Dart's `List.filled(2, List.filled(3, 0))` does the same. Make
each row on its own, with `[[0] * 3 for _ in range(2)]` or
`List.generate(2, (_) => List.filled(3, 0))`, or use one flat list, as example 01 does.

**`s[i]` isn't the i-th character.** In C, C++, and Go, it's a byte, and in JavaScript,
TypeScript, Dart, and Kotlin, it's a UTF-16 code unit, so `"😀"[0]` is half of a
surrogate pair. Rust has no `s[i]`, and only Python's is a character. Section 25.4 has
the table.

**A negative index from a hash.** A Kotlin or Java `hashCode` is a signed `Int`, and
`"banana".hashCode()` is −1,396,355,227, so `"banana".hashCode() % 16` is −11, which is
no index at all. `Math.abs` doesn't help: `"polygenelubricants".hashCode()` is
−2<sup>31</sup>, and `Math.abs` of that is still −2<sup>31</sup>, since +2<sup>31</sup>
doesn't fit in an `Int`. Use `h and (n - 1)` for a power of two, or `h.mod(n)`, both 5
here. C, C++, Rust, Go, and JavaScript have the same `%`, and chapter 3 showed why.

**Overflowing the hash.** FNV-1a and the rolling hashes multiply past the size of their
numbers on purpose, and each language needs to be told: Rust's `*` panics on overflow in
a debug build, so use `wrapping_mul`; JavaScript's numbers lose whole numbers past
2<sup>53</sup>, where `2 ** 53 + 1 === 2 ** 53`, so use `Math.imul` for 32-bit products;
and Python's integers never overflow, so mask with `& 0xFFFFFFFF`.

**Changing a key in a table.** Section 25.9 showed a Kotlin map that can no longer find
its only key. Use keys that can't change.

**Arrays and objects as keys.** An `IntArray` in Kotlin, a `List` in Dart, and an array
or object in JavaScript compare by identity, so `{[1]: 1}[[1]]` is `null` in Dart: the
two `[1]`s are different lists. Python refuses lists, sets, and dicts as keys, with
`TypeError: unhashable type`, and Go refuses slices and maps when it compiles.

**`NaN` as a key.** `NaN` isn't equal to itself, so in Python, a `dict` with
`float("nan")` as a key has no value for another `float("nan")`, though it finds the
same object, since it checks identity before equality. JavaScript's `Map` treats every
`NaN` as the same key, and Rust's `HashMap` won't take a float as a key at all.

**Counting on the order.** Go's maps and Rust's `HashMap` walk in a different order on
each run, and a Python `set` of strings does too. Sort the keys, or use a map that
promises an order, as chapter 7 showed.

**A nil map in Go.** A map declared with `var m map[string]int` is `nil`: reading it
gives 0, and writing to it panics, with `assignment to entry in nil map`. Make it with
`make` or `map[string]int{}`.

**A hash anyone can predict, on input anyone can send.** A table of your own, with
FNV-1a, is fine for a word count, and wrong for keys that come from the network, where
someone can find thousands that collide, as section 24.9 showed. Use the language's own
map, with its random keys, or a keyed hash.

---

## 25.12 Idiom check

**C: one block, a length, and unsigned hashes.** Allocate a grid as one block, and let a
pointer to a variable-length array do the arithmetic, or write `r * width + c` in one
helper. Keep a length with every array and string, index with `size_t`, and hash with
`uint32_t` or `uint64_t`, whose overflow wraps by definition. For a hash table, use a
power of two of slots and a hash whose low bits are good, or a library.

**C++: `vector`, `string_view`, and `std::hash`.** Keep a grid in one `std::vector` with
an indexing helper, or `std::mdspan` in C++23. Pass text around as `std::string_view`,
search it with `find`, or `std::search` with `std::boyer_moore_searcher` for long
patterns. Use `std::unordered_map` with `reserve`, and give your own key types
`operator== = default` and a `std::hash` specialization.

**Rust: `Index`, bytes or chars, and the entry API.** Wrap a flat `Vec` in a type with
`Index` and `IndexMut`, choose `bytes()` or `chars()` on purpose, and slice strings only
at character boundaries. Count with `*map.entry(key).or_insert(0) += 1`, derive
`PartialEq, Eq, Hash` for keys, and use `wrapping_mul` in hashes of your own.

**Go: slices, `range` over runes, and comma-ok.** Keep a grid in one slice, walk the
characters of a string with `for i, r := range s`, which gives byte offsets and runes,
and search with `strings.Index`. Read a map with `v, ok := m[k]` when a missing key
matters, use structs as keys as they are, and make maps with `make` before writing.

**Python: comprehensions, `dict`, and frozen keys.** Build a grid with a comprehension
of rows, never by multiplying a list of rows, or use one flat list. Index strings
freely, but remember what PEP 393 costs. Count with `collections.Counter` or
`dict.get(k, 0) + 1`, and use tuples or frozen dataclasses as keys.

**JavaScript: typed arrays, `for...of`, and string keys.** Use a typed array, such as a
`Float64Array`, for a grid of numbers, and `for...of` or `Array.from` for the characters
of a string. Use a `Map` for a hash map, with keys made into strings when they're
objects, and `Math.imul` with `>>> 0` for 32-bit hash arithmetic.

**TypeScript: as JavaScript, with the types.** A `Map<string, number>` with a key
function, and typed arrays for numbers.

**Dart: typed data, `runes`, and records.** Use `Int64List` and its kin for grids of
numbers, and `List.generate` for rows. Walk characters with `runes`. Use records as
keys, or give a class `==` and `hashCode` with `Object.hash`.

**Kotlin: primitive arrays, `codePoints`, and data classes.** Use `IntArray` or
`LongArray` rather than `List<Int>` for numbers in bulk, and `codePoints()` for the
characters of a string. Use data classes as keys, never arrays, count with `getOrPut` or
`groupingBy { it }.eachCount()`, and take a slot from a hash with `and (n - 1)` or
`mod`, never `%`.

---

## 25.13 Exercises

| # | Exercise | Practises |
| --- | --- | --- |
| 1 | [Find the stretches](exercises/01-stretches/) | Prefix sums and a hash table of the running totals, to count the stretches of a million days that add up to a given amount, in one pass |
| 2 | [Find the longest repeat](exercises/02-longest-repeat/) | A rolling hash over code points, a binary search on the answer, and checking every match that the hash finds |
| 3 | [Build a hash table with open addressing](exercises/03-open-addressing/) | Linear probing, tombstones, and a rule for growing that counts them, checked slot by slot |

```sh
python3 tools/check.py 25                     # your code, every language
python3 tools/check.py 25 --lang go,python    # some languages
python3 tools/check.py 25 --solutions         # the solutions, and the examples
```

Each test gives the program its input on standard input, and checks what it prints on
standard output, its exit status, and for the tests that expect an error, what it prints
on standard error. Exercises 25.1 and 25.2 have large tests that make the plain way
slow: a million days have about 5 × 10<sup>11</sup> stretches to add up, and 138,916
characters have about 9.6 billion pairs of places to compare, which took 17.5 seconds in
C, on bytes, against the checker's time limit of 20. The starters print nothing and exit
with 0, so they fail at once.

**Stretch:** in your solution to exercise 25.3, count the slots that a `get` looks at,
and run test 18 with a `get` of every key after the sets. Is the average close to what
Knuth's formula in section 25.8 gives for the table's load factor? Then change the start
slot to the top bits of the hash times 2,654,435,769, which is 2<sup>32</sup> divided by
the golden ratio, as Fibonacci hashing does, and run test 21 again. Does its longest
probe change?

---

Previous: [Chapter 24: Complexity and benchmarking](../24-complexity-and-benchmarking/) ·
Next: Chapter 26: Linked lists, stacks, queues (coming soon)
