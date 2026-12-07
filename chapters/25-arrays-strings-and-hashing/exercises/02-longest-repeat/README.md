# Exercise 25.2: Find the longest repeat

Write `longest`, which finds the longest passage that comes more than once in a text:
how long it is, how many times it comes, and where it first does. A passage is any run
of characters in a row, spaces and line breaks included, and two times that it comes may
overlap, as `ana` does in `banana`.

```text
$ echo banana | longest
text: 6 characters
longest repeat: 3 characters, 2 times, first at 2
"ana"
$ printf 'I scream; you scream, we all scream\n' | longest
text: 35 characters
longest repeat: 7 characters, 3 times, first at 2
" scream"
```

Comparing every place in the text with every other, to see how far they agree, takes
about n²/2 comparisons, and the largest test has 138,916 characters, so you'll need
something faster.

**Input.** The text is all of the input, in UTF-8, except that a `\n` or `\r\n` at the
very end isn't part of it. Any other line breaks are, as `\n` or `\r\n` characters, and
so is a byte order mark at the start, U+FEFF.

**Characters.** A character is a Unicode code point, so `é` is one character, though
it's two bytes in UTF-8, and so is `😀`, though it's four bytes in UTF-8 and two code
units in UTF-16. Places in the text are counted in characters, from 1.

**Output.** First, the length of the text:

```text
text: N characters
```

with `1 character` for one. If no character comes twice, the second and last line is
`longest repeat: none`. Otherwise, two more lines:

```text
longest repeat: L characters, C times, first at P
"PASSAGE"
```

- L is the length of the longest passage that comes at least twice, with `1 character`
  for one.
- When more than one passage is that long and comes at least twice, it's the one that
  comes first in the text, the one with the smallest P.
- C is how many times it comes, overlaps included, so `aaa` comes 2 times in `aaaa`.
- P is where it first comes.
- PASSAGE is the passage itself, between double quotes, with each `\` written as `\\`,
  each `"` as `\"`, each line feed as `\n`, each carriage return as `\r`, and each tab
  as `\t`. Every other character is written as itself.

The exit status is 0.

**Errors.** When the input isn't valid UTF-8, `longest` prints this on stderr, prints
nothing on stdout, and exits with 1:

```text
longest: the input isn't valid UTF-8
```

Valid UTF-8 is as the Unicode standard defines it: no byte that can't start a character,
no character cut short, none written with more bytes than it needs, and no code point
above U+10FFFF or from U+D800 to U+DFFF, which UTF-16 keeps for its pairs.

The tests give each program its input on stdin, and check stdout, stderr, and the exit
status. Tests 18 and 19 have 120,000 and 138,916 characters, and the time limit is 20
seconds:

```sh
python3 tools/check.py 25 --lang rust
```

**Things to notice:**

- **A binary search on the answer.** If a passage of length L comes twice, so do its
  first L − 1 characters, so the lengths that repeat are all those from 0 up to the
  answer, and none above it. So the question "does any passage of length L come twice?"
  can be asked of a middle length, and each answer rules out half of the lengths that
  are left: about 17 questions for 120,000 characters.
- **A rolling hash answers each question in one pass.** Example 02's Rabin–Karp hashed
  each window of bytes from the one before it. Here the windows are of characters, each
  a digit in base 0x110000, one more than the largest code point. Put each window's hash
  in a hash table, and two windows with the same hash are a likely repeat. With a prime
  of 2^31 − 1, a base below 2^22 keeps every product below 2^53, so JavaScript's numbers
  stay exact.
- **A likely repeat isn't a repeat.** With 120,000 windows and about 2 × 10^9 hash
  values, the birthday problem of chapter 24 says to expect a few pairs of different
  windows with the same hash in each pass: n²/2 pairs, each matching with a chance of 1
  in 2^31 − 1, is about 3.4. So compare the characters of two windows whose hashes match
  before calling it a repeat. Then the program's answers are always right, and only its
  speed depends on the hash.
- **Characters, not code units.** Python's strings, Go's `[]rune`, Rust's `char`, and
  Dart's `runes` give code points. A JavaScript string's `length` and `[i]` count UTF-16
  code units, so `😀` is 2 of them, but `Array.from(text)` or `for (const c of text)`
  goes by code points, and so does `codePointAt`. A Kotlin `String` is UTF-16 too, and
  `codePoints()` gives the code points. In C and C++, decode the UTF-8 yourself.
- **Decoders that don't complain.** Python's `decode`, Go's `utf8.Valid`, Rust's
  `String::from_utf8`, and Dart's `utf8.decode` all reject bad UTF-8. But JavaScript's
  `TextDecoder` and Node's `readFileSync(0, "utf8")`, and Kotlin's `String(bytes)`,
  replace bad bytes with U+FFFD and carry on, unless you ask them not to:
  `new TextDecoder("utf-8", { fatal: true })` throws, and so does a Java
  `CharsetDecoder` set to `CodingErrorAction.REPORT`.
- **Decoders that drop a character.** JavaScript's `TextDecoder` and Dart's
  `utf8.decode` also drop a byte order mark at the start of the bytes, without a word.
  Test 26 starts with one. In JavaScript, `ignoreBOM: true` keeps it; in Dart, check for
  its three bytes, EF BB BF, and put it back.
- **Another way: sort the suffixes.** Sort every suffix of the text, the run from each
  place to the end, and the longest repeat is the longest prefix that two neighbors in
  the sorted order share. That's a **suffix array**, and it's how the tests' answers
  were checked.

**Stretch:** find the longest passage that two texts share. Join them with a character
that's in neither, and the same binary search works, as long as each repeat it finds has
one place in each text.
