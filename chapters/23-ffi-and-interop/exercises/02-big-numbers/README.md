# Exercise 23.2: Add up big numbers

Write `bigsum`, which reads whole numbers of any size, one on each line, and prints
their sum and their product, which it works out with `big`, a C library in
[`lib/`](lib/), and then how many of the library's objects are still alive, which must
be none:

```text
$ bigsum < numbers.txt
sum: 123456789012345678901234567908
product: 2820740715354074071535407405231488
live: 0
```

where `numbers.txt` was:

```text
12
34
56
123456789012345678901234567806
```

**The library.** [`big.h`](lib/big.h) declares it. A `Big` is a whole number, zero or
more, which the program only ever holds a pointer to. `big_parse` reads one from digits,
`big_from_u64` makes one from a 64-bit integer, and `big_add` and `big_mul` each make a
new `Big` from two others, which they leave as they were. `big_to_string` gives the
number in decimal, as a C string that the program must give back with
`big_free_string`, and `big_free` frees a `Big`. Every `Big` and every string that the
library makes is the program's, to free exactly once.

**Lines.** Each line is one or more ASCII digits, `0` to `9`, such as `007` or
`18446744073709551616`. Let `big_parse` decide: for a line that isn't, such as `-5`,
`1 000`, or `12a`, it returns `BIG_SYNTAX` and the offset of the first byte that isn't
a digit, and the program prints `bigsum: line N, column C: not a digit` on stderr, where
`C` is that offset plus 1 and the message is `big_error`'s, and goes on to the next
line. Skip blank lines, and take a `\r` before a `\n` off the end of a line.

**Output.** `sum: ` and the sum of the numbers, `product: ` and their product, and
`live: ` and what `big_live()` returns after the program has freed every `Big` and
every string. With no numbers, the sum is 0 and the product is 1. Any error makes the
exit status 1.

The checker builds `lib/` into a shared library, `libbig.so` (`libbig.dylib` on macOS),
and sets the paths that let each language find it: C and C++ include `<big.h>` and link
with `-lbig`, Rust names `big` in `#[link]`, Go's cgo asks for `-lbig` in a `#cgo`
line, and Python, JavaScript, TypeScript, Dart, and Kotlin open `libbig.so` by name.

```sh
python3 tools/check.py 23 --lang python
```

**Things to notice:**

- **Who frees what.** A sum of 200 numbers makes some 600 `Big`s along the way, and each
  must be freed once, after its last use and not before. C, and Go, which defers, free
  each one by hand. C++'s `unique_ptr` with `big_free` as its deleter, and a Rust struct
  with `Drop`, free one when it's replaced, so `sum = sum + value` frees the old sum.
- **The garbage collector won't do it.** Python, JavaScript, Dart, and Kotlin can attach
  a finalizer, or a `Cleaner` in Java, that frees a `Big` when its wrapper becomes
  garbage, but the collector runs when memory is short, which C's memory doesn't make it,
  and needn't run at all before the program ends. So `live` would be the number that the
  collector hadn't got to. Free them explicitly, with `with`, `use`, or `try` and
  `finally`, as you would a file.
- **Strings that C returns.** `big_to_string`'s string is from C's `malloc`, and the
  program has to read it and then give it back with `big_free_string`, so it needs the
  pointer, not a copy. ctypes copies a `c_char_p` result into `bytes` and drops the
  pointer, and Koffi copies a `char *` result into a string, so declare it as a
  `void *`, and read the text from it yourself.
- **Two allocators.** The string came from C's `malloc`, so Rust's allocator, Go's
  garbage collector, and Python's memory manager mustn't free it, and nor should C's
  `free`, since the library may change how it allocates. That's why the library has a
  function of its own for freeing.

**Stretch:** add `big_sub`, which fails when the result would be negative, with an
error code that the program reports. Then make the program print the numbers as it
goes, `sum so far: ...`, and use your language's tools for finding leaks, such as
Valgrind or `-fsanitize=address` for C, to show that a version which skips one
`big_free_string` loses memory.
