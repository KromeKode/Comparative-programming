// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
import { readFileSync } from "node:fs";

const MOST_VALUES = 1_000_000;
const MODULUS = 2_147_483_647; // 2^31 - 1, a prime

// The values that a Park-Miller generator makes from seed, each modulo m. state * 48271
// is at most about 1.04e14, and a Number holds whole numbers exactly up to 2 ** 53. The
// values are below 2 ** 31 - 1, so an Int32Array holds them.
function stream(n: number, m: number, seed: number): Int32Array {
  const values = new Int32Array(n);
  let state = seed;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % MODULUS;
    values[i] = state % m;
  }
  return values;
}

// Where the first of the longest runs with no repeat starts and ends, counting from 0.
// Each value moves the end of a run on by one, and the start past the last time that
// value came, if that's in the run, so it takes one step for each value.
function longestRun(values: Int32Array): [number, number] {
  const last = new Map<number, number>();
  let start = 0;
  let bestStart = 0;
  let bestEnd = 0;
  values.forEach((value, end) => {
    const before = last.get(value) ?? -1;
    if (before >= start) start = before + 1;
    last.set(value, end);
    if (end - start > bestEnd - bestStart) [bestStart, bestEnd] = [start, end];
  });
  return [bestStart, bestEnd];
}

// The fewest and the most different values in w values in a row. As the window moves
// on by one, one value comes in and one goes out, so it keeps a count of each.
function windows(values: Int32Array, w: number): [number, number] {
  const counts = new Map<number, number>();
  let different = 0;
  let fewest = w;
  let most = 0;
  values.forEach((value, i) => {
    const count = (counts.get(value) ?? 0) + 1;
    counts.set(value, count);
    if (count === 1) different++;
    if (i >= w) {
      const gone = values[i - w];
      const left = counts.get(gone)! - 1;
      counts.set(gone, left);
      if (left === 0) different--;
    }
    if (i >= w - 1)
      [fewest, most] = [Math.min(fewest, different), Math.max(most, different)];
  });
  return [fewest, most];
}

function report(n: number, m: number, w: number, seed: number): string {
  const values = stream(n, m, seed);
  const [start, end] = longestRun(values);
  const counts = new Map<number, number>();
  for (const value of values) counts.set(value, (counts.get(value) ?? 0) + 1);
  // The most times, and then the smallest value.
  let [common, times] = [-1, 0];
  for (const [value, count] of counts) {
    if (count > times || (count === times && value < common))
      [common, times] = [value, count];
  }
  const [fewest, most] = windows(values, w);
  return [
    `n=${n} m=${m} w=${w} seed=${seed}`,
    `  repeats: ${n - counts.size}`,
    `  longest run with no repeat: ${end - start + 1}, from ${start + 1} to ${end + 1}`,
    `  most common value: ${common}, ${times} ${times === 1 ? "time" : "times"}`,
    `  different values in a window: ${fewest} to ${most}`,
  ].join("\n");
}

// The field as a whole number, or -1. Not Number(field), which takes "0x10", "1e3",
// and " 12".
const whole = (field: string): number =>
  /^[0-9]{1,10}$/.test(field) ? Number(field) : -1;

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  // Spaces and tabs only: split(/\s+/) would also split at U+00A0, a no-break space.
  const fields = line.split(/[ \t]+/).filter((field) => field !== "");
  if (fields.length === 0) continue;
  const [n, m, w, seed] =
    fields.length === 4 ? fields.map(whole) : [-1, -1, -1, -1];
  const fits =
    1 <= n && n <= MOST_VALUES && 1 <= m && m <= MODULUS && 1 <= w && w <= n;
  if (fits && 1 <= seed && seed < MODULUS) {
    console.log(report(n, m, w, seed));
  } else {
    console.error(`repeats: line ${index + 1}: expected N M W SEED`);
    status = 1;
  }
}
process.exitCode = status;
