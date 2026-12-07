# Exercise 25.3: Build a hash table with open addressing

Write `table`, a hash table with **open addressing**: no chains, as example 03 had, but
one array of slots, with each key in a slot of its own. A key's hash picks the slot to
try first, and when that one is taken, the key goes in the next free slot after it. The
program reads commands to set, get, and delete keys, and can print where every key went,
so the tests can check that your table puts each key where this one would.

```text
$ cat fruit.txt
set apple red
set banana yellow
set cherry dark-red
get banana
del banana
get banana
get cherry
stats
dump
$ table < fruit.txt
banana = yellow
banana is not set
cherry = dark-red
size 2, capacity 8, tombstones 1, longest probe 2
0: (tombstone)
1: cherry = dark-red
7: apple = red
```

`apple` starts at slot 7, and `banana` and `cherry` both start at slot 0, so `cherry`,
set after `banana`, goes in slot 1. Deleting `banana` leaves a tombstone in slot 0, so
that a get of `cherry` still looks past it.

**Input.** Each line is one of these commands:

```text
set KEY VALUE
get KEY
del KEY
stats
dump
```

A KEY or a VALUE is any run of characters other than spaces and tabs, so `café`, `a=b`,
and `get` are keys. The words of a line are separated by one or more spaces or tabs, and
a line can have spaces or tabs before and after it. A line of nothing else is blank and
is skipped. The input is UTF-8, and what `table` does with bytes that aren't is up to
you. A line can end with `\r\n` or `\n`, and the last one may have no `\n`.

**The table.** It has a **capacity**, a power of two that starts at 8, and as many
slots, numbered from 0. Each slot is empty, holds a key and its value, or holds a
**tombstone**, which is what a deleted key leaves behind.

- **Where a key starts.** Its hash is the 32-bit FNV-1a hash of its UTF-8 bytes, as in
  example 03, and its start slot is the hash's low bits, hash & (capacity − 1).
- **Looking for a key.** Look at its start slot, then the one after, and so on, going
  around to slot 0 after the last, until you find the key, or an empty slot, which means
  it isn't set. Look past tombstones.
- **set.** If the key is set, change its value, where it is. If not, put the key in the
  first tombstone that the search for it passed, if there was one, and otherwise in the
  empty slot where the search stopped.
- **Growing.** After a set puts a key in an empty slot, if (size + tombstones) × 4 >
  capacity × 3, where size is how many keys are set, rebuild the table: with twice the
  capacity if size × 2 > capacity, and with the same capacity if not. Go through the old
  slots from 0 up, and put each key in the first empty slot from its start in the new
  slots. The new table has no tombstones.
- **del.** If the key is set, its slot becomes a tombstone. The table never shrinks.

**Output.** `set` prints nothing, and the other commands print:

- `get KEY`: `KEY = VALUE`, or `KEY is not set`.
- `del KEY`: nothing, or `KEY is not set` if it wasn't.
- `stats`: `size S, capacity C, tombstones T, longest probe P`, where P is how many
  slots a get looks at to find the key that's furthest from its start, its own slot
  included, and 0 when no key is set.
- `dump`: a line for each slot that isn't empty, in order: `SLOT: KEY = VALUE`, or
  `SLOT: (tombstone)`.

**Errors.** Any other line, such as `set a` or `stats now`, is an error. Print this on
stderr, with the line's number, counting from 1, and blank lines too:

```text
table: line L: expected set KEY VALUE, get KEY, del KEY, stats, or dump
```

then carry on with the next line. The exit status is 1 if there were any errors, and 0
if not.

The tests give each program its input on stdin, and check stdout, stderr, and the exit
status:

```sh
python3 tools/check.py 25 --lang go
```

**Things to notice:**

- **Three kinds of slot.** Empty, a key and its value, or a tombstone: that's a tagged
  union, as in chapter 8. Rust's `enum` can hold the key and value in one of its
  variants, and so can a sealed class in Kotlin or Dart, or a union type in TypeScript.
  Python can use `None`, a tuple, and one object of its own for every tombstone. In C
  and Go, a slot can be a struct with a field that says which kind it is.
- **Why a tombstone.** Emptying a deleted key's slot would end the search for every key
  that went past it on its way to its own slot. Test 07 deletes the middle of three keys
  with the same start, and then gets the third.
- **Why a set looks past a tombstone.** The key might be set further along, and putting
  it in the tombstone too would set it twice. Test 09 deletes a key and then sets the
  one after it.
- **Why tombstones count toward growing.** A search stops only at an empty slot, so a
  table of keys and tombstones, with no empty slot, would search forever for a key that
  isn't set. Test 11 sets and deletes key after key, and the sixth set rebuilds the
  table with the same capacity.
- **The bytes of a key.** Hashing a key's UTF-8 bytes, rather than its characters or
  UTF-16 code units, makes every language put it in the same slot. In JavaScript and
  TypeScript, `new TextEncoder().encode(key)` gives them, and so does Dart's
  `utf8.encode` and Kotlin's `encodeToByteArray()`. A Kotlin `Byte` is signed, from −128
  to 127, as in chapter 2's byte casts, so `b.toInt() and 0xFF` gives a byte from 0
  to 255. Go's `key[i]` and Rust's `key.bytes()` are already bytes. Test 12 has keys of
  2, 3, and 4 bytes a character, and two keys that look alike: `é` as one code point,
  and as `e` and a combining accent, which are different bytes, and so different keys.
- **Clusters.** A key that's taken another's start pushes the next key with that start
  further along, so keys gather in runs, and a run grows faster the longer it is. With
  FNV-1a, test 18's 12,000 keys have a longest probe of 41. Test 21's 1000 keys have
  hashes that end in eleven 0 bits, so they all start at slot 0 at every capacity up to
  2048, and the last one set is 1000 slots from its start. Setting them looks at 500,500
  slots, and rebuilding the table 8 times looks at 395,513 more.

**Stretch:** delete without tombstones. When a key is deleted, empty its slot, and then
look at each key after it, up to the next empty slot: if the empty slot is on that key's
way from its start to where it is, move the key into it, and its old slot becomes the
empty one. Every get still finds its key, and no tombstones pile up, but the dumps won't
match the tests.
