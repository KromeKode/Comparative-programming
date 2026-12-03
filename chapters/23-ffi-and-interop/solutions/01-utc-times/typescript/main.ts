import { readFileSync } from "node:fs";
import koffi from "koffi";

const libc = koffi.load(null);

// struct tm, as glibc and macOS lay it out: nine ints, then two fields that POSIX
// doesn't name but both have. gmtime_r writes all of it, so it must all be here.
const Tm = koffi.struct("Tm", {
  tm_sec: "int",
  tm_min: "int",
  tm_hour: "int",
  tm_mday: "int",
  tm_mon: "int",
  tm_year: "int",
  tm_wday: "int",
  tm_yday: "int",
  tm_isdst: "int",
  tm_gmtoff: "long",
  tm_zone: "const char *",
});
// time_t is 64 bits on 64-bit Linux and macOS. The struct goes to C as a Buffer of the
// right size, which gmtime_r fills in and strftime reads, so its fields are never
// converted to JavaScript at all.
const gmtimeR = libc.func("void *gmtime_r(const int64_t *time, void *result)");
const strftime = libc.func(
  "size_t strftime(void *buffer, size_t size, const char *format, const void *tm)",
);

class Problem extends Error {}

function formatTime(line: Buffer): Buffer {
  const space = line.indexOf(0x20);
  const number = space === -1 ? "" : line.subarray(0, space).toString("latin1");
  if (!/^-?[0-9]+$/.test(number)) throw new Problem("expected SECONDS FORMAT");
  // A BigInt, since a number can't hold every 64-bit integer.
  const seconds = BigInt(number);
  if (seconds < -(2n ** 63n) || seconds >= 2n ** 63n) {
    throw new Problem("expected SECONDS FORMAT");
  }
  const tm = Buffer.alloc(koffi.sizeof(Tm));
  if (gmtimeR(BigInt64Array.of(seconds), tm) === null)
    throw new Problem("out of range");
  // strftime returns 0 both when the result doesn't fit and when it's empty, so the
  // format gets an "x" in front, which makes it never empty, and the result loses it.
  const marked = Buffer.concat([
    Buffer.from("x"),
    line.subarray(space + 1),
    Buffer.from([0]),
  ]);
  for (let size = 64; ; size *= 2) {
    const buffer = Buffer.alloc(size);
    const n = Number(strftime(buffer, size, marked, tm) as number | bigint);
    if (n > 0) return buffer.subarray(1, n);
  }
}

let status = 0;
const output: Buffer[] = [];
const input = readFileSync(0);
let number = 0;
for (let start = 0; start < input.length;) {
  let end = input.indexOf(0x0a, start);
  if (end === -1) end = input.length;
  number++;
  let line = input.subarray(start, end);
  start = end + 1;
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) continue;
  try {
    output.push(formatTime(line), Buffer.from("\n"));
  } catch (problem) {
    if (!(problem instanceof Problem)) throw problem;
    process.stderr.write(`utctime: line ${number}: ${problem.message}\n`);
    status = 1;
  }
}
process.stdout.write(Buffer.concat(output));
process.exitCode = status;
