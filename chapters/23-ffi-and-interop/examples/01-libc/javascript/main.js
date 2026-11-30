// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
import { readFileSync } from "node:fs";
// Node can't call C on its own. Koffi, from npm, is a native addon that can: it reads
// each function's C declaration, from a string, and converts the arguments both ways.
import koffi from "koffi";

// load(null) is the program itself, Node, with the C library it's linked to.
const libc = koffi.load(null);
// _Out_ marks a pointer that C writes through: Koffi passes the address of a slot, and
// afterwards copies what C put there into the array that's passed for it.
const strtol = libc.func(
  "long strtol(const char *text, _Out_ void **end, int base)",
);
// The type of a function that C calls back, and of qsort, which takes a pointer to one.
const Compare = koffi.proto("int Compare(const void *a, const void *b)");
const qsort = libc.func(
  "void qsort(void *base, size_t count, size_t size, Compare *compare)",
);

const ERANGE = koffi.os.errno.ERANGE;

// C's long can hold more than a JavaScript number can exactly, so Koffi returns a BigInt
// for a long beyond 2 ** 53. This keeps every value a BigInt.
function parse(line) {
  // A Buffer is bytes, and C reads its bytes in place, so it needs a '\0' at the end.
  const text = Buffer.concat([line, Buffer.from([0])]);
  const end = [null];
  koffi.errno(0);
  const value = BigInt(strtol(text, end, 10));
  const errno = koffi.errno();
  // A '\0' in the line stops strtol early, so the length it used is checked.
  const used = Number(koffi.address(end[0]) - koffi.address(text));
  if (used === 0 || used !== line.length) throw new Error("not a whole number");
  if (errno === ERANGE) throw new Error("out of range");
  return value;
}

// Koffi turns a JavaScript function into a C function pointer for the length of the call
// that it's passed to. a and b are pointers, which decode reads as 64-bit integers.
function compareLongs(a, b) {
  const x = koffi.decode(a, "long"),
    y = koffi.decode(b, "long");
  return x < y ? -1 : x > y ? 1 : 0;
}

const numbers = [];
let status = 0;
// Bytes, not text, since a C string is bytes.
const input = readFileSync(0);
const lines = [];
for (let start = 0; start < input.length;) {
  let end = input.indexOf(0x0a, start);
  if (end === -1) end = input.length;
  lines.push(input.subarray(start, end));
  start = end + 1;
}
lines.forEach((line, i) => {
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) return;
  try {
    numbers.push(parse(line));
  } catch (problem) {
    process.stderr.write(`sortnums: line ${i + 1}: ${problem.message}\n`);
    status = 1;
  }
});
// A BigInt64Array is an array of 64-bit integers, laid out as C's array of long is on
// Linux and macOS, and Koffi passes C a pointer to its elements, which qsort sorts in place.
const array = BigInt64Array.from(numbers);
qsort(array, array.length, koffi.sizeof("long"), compareLongs);
process.stdout.write(array.join("\n") + (array.length ? "\n" : ""));
process.exitCode = status;
