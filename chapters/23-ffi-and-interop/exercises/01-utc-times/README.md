# Exercise 23.1: Format times with C

Write `utctime`, which reads a time and a format on each line and prints the time in
that format, in UTC, by calling two functions from the C library: `gmtime_r`, which
splits a count of seconds into a date and a time, and `strftime`, which formats them.

```text
$ utctime < times.txt
2026-11-30
00:00:00 on day 334 of 2026
2001-09-09 01:46:40 +0000
```

where `times.txt` was:

```text
1795996800 %Y-%m-%d
1795996800 %H:%M:%S on day %j of %Y
1000000000 %F %T %z
```

**Lines.** Each line is `SECONDS FORMAT`: the number of seconds since 1970-01-01
00:00:00 UTC, which is an optional `-` and the ASCII digits `0` to `9` and fits in 64
bits, then one space, then the format, which is the rest of the line and can be empty.
Print what `strftime` makes of the format, on a line of its own. A line that isn't in
that form, such as `+5 %Y`, ` 5 %Y`, `1.5 %Y`, or `12`, gets `utctime: line N: expected
SECONDS FORMAT` on stderr. Skip blank lines, and take a `\r` before a `\n` off the end
of a line.

**The C functions.** Use these two, from your language's FFI. Don't use your language's
own dates or formatting:

```c
struct tm *gmtime_r(const time_t *time, struct tm *result);
size_t strftime(char *buffer, size_t size, const char *format, const struct tm *tm);
```

`gmtime_r` reads the seconds through a pointer and fills in the `struct tm` that
`result` points at, which the caller provides. It returns `NULL` when the year doesn't
fit in an `int`, as for `9223372036854775807`, and then print `utctime: line N: out of
range` on stderr. `strftime` writes at most `size` bytes, including a `'\0'`, into
`buffer`, and returns how many it wrote without the `'\0'`, or 0 when the result doesn't
fit. The result can be any length: test 5 makes one of over 3,000 bytes.

**`struct tm`.** On Linux and macOS, `time_t` is a 64-bit integer, and `struct tm` is
nine `int`s, `tm_sec`, `tm_min`, `tm_hour`, `tm_mday`, `tm_mon`, `tm_year`, `tm_wday`,
`tm_yday`, and `tm_isdst`, then a `long`, `tm_gmtoff`, and a `const char *`, `tm_zone`.
Those last two aren't in the C standard, but both systems have them, and `gmtime_r`
writes them, so a struct without them is too small. Languages that read the header, C,
C++, and Go's cgo, get the struct from it. In the others, write it out, or at least make
room for all of it.

Any error makes the exit status 1, and the other lines are still printed. The tests use
only conversions that don't depend on the locale, so not `%a`, `%b`, `%c`, `%p`, `%x`,
or `%X`, which give names of days and months in the language of the locale that the
program runs in.

```sh
python3 tools/check.py 23 --lang python
```

The JavaScript and TypeScript starters are npm projects with Koffi, and the Dart starter
is a package with `package:ffi`. The other languages call C with nothing to install.

**Things to notice:**

- **An empty result looks like a failure.** `strftime` returns 0 both for a result that
  doesn't fit and for one that's empty, as `""` and `%p` in some locales are, so a loop
  that grows the buffer until the result fits never ends on an empty format. One way out
  is to put a character in front of the format, so that the result is never empty, and
  take it off after; test 6 has empty formats.
- **Inputs through pointers.** `gmtime_r` takes the time as a `const time_t *`, not a
  `time_t`, which dates from Unix before C had a `long`, when a time was an array of two
  16-bit `int`s, and an array can only be passed by pointer. The time has to be
  somewhere in memory for the pointer to point at: a local variable in C, C++, Rust, and
  Go, a `ctypes.c_int64` in Python, a one-element `BigInt64Array` in JavaScript, and C's
  memory from an arena in Dart and Kotlin.
- **Memory that C fills in.** The `struct tm` and the buffer are the caller's, and C
  writes into them. Rust can leave the struct uninitialized with `MaybeUninit`, since
  `gmtime_r` writes all of it, and Kotlin has to say where the padding is, with
  `MemoryLayout.paddingLayout(4)` before `tm_gmtoff`, or `structLayout` refuses the
  layout.
- **What 64 bits holds.** `9223372036854775807` fits in a `time_t` but its year doesn't
  fit in an `int`, so `gmtime_r` fails; `9223372036854775808` doesn't fit in a `time_t`
  at all, which the program has to notice before C sees it, since a C `int64_t` can't
  hold it. JavaScript's numbers can't hold every 64-bit integer either, so the seconds
  go to C as a `BigInt`.

**Stretch:** take a time zone too, as `SECONDS ZONE FORMAT` with a zone such as
`Europe/London`, and convert with `localtime_r` after setting `TZ` and calling `tzset`.
Then notice that `TZ` belongs to the whole process, so two threads can't format times in
two zones at once this way, which is why newer libraries pass the zone as an argument.
