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
// TypeScript can't see the types in these strings: every function that Koffi makes is a
// KoffiFunction, which takes any arguments and returns any. The types are given below,
// in the functions that wrap the calls.
const strtol = libc.func(
  "long strtol(const char *text, _Out_ void **end, int base)",
);
const Compare = koffi.proto("int Compare(const void *a, const void *b)");
const qsort = libc.func(
  "void qsort(void *base, size_t count, size_t size, Compare *compare)",
);

const ERANGE = koffi.os.errno.ERANGE;

class ParseError extends Error {}

function parse(line: Buffer): bigint {
  // A Buffer is bytes, and C reads its bytes in place, so it needs a '\0' at the end.
  const text = Buffer.concat([line, Buffer.from([0])]);
  const end: [unknown] = [null];
  koffi.errno(0);
  const value = BigInt(strtol(text, end, 10) as number | bigint);
  const errno = koffi.errno();
  // A '\0' in the line stops strtol early, so the length it used is checked.
  const used = Number(koffi.address(end[0]) - koffi.address(text));
  if (used === 0 || used !== line.length)
    throw new ParseError("not a whole number");
  if (errno === ERANGE) throw new ParseError("out of range");
  return value;
}

// a and b are pointers, opaque to TypeScript, which decode reads as C longs.
function compareLongs(a: unknown, b: unknown): number {
  const x = koffi.decode.long(a),
    y = koffi.decode.long(b);
  return x < y ? -1 : x > y ? 1 : 0;
}

function lines(input: Buffer): Buffer[] {
  const result: Buffer[] = [];
  for (let start = 0; start < input.length;) {
    let end = input.indexOf(0x0a, start);
    if (end === -1) end = input.length;
    result.push(input.subarray(start, end));
    start = end + 1;
  }
  return result;
}

const numbers: bigint[] = [];
let status = 0;
// Bytes, not text, since a C string is bytes.
lines(readFileSync(0)).forEach((line, i) => {
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) return;
  try {
    numbers.push(parse(line));
  } catch (problem) {
    if (!(problem instanceof ParseError)) throw problem;
    process.stderr.write(`sortnums: line ${i + 1}: ${problem.message}\n`);
    status = 1;
  }
});
// A BigInt64Array is laid out as C's array of long is on Linux and macOS, and Koffi
// passes C a pointer to its elements, which qsort sorts in place.
const array = BigInt64Array.from(numbers);
qsort(array, array.length, koffi.sizeof("long"), compareLongs);
process.stdout.write(array.join("\n") + (array.length ? "\n" : ""));
process.exitCode = status;
