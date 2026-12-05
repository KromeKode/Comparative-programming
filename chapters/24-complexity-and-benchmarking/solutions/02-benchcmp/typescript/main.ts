// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
import { readFileSync } from "node:fs";

const MOST_RUNS = 20;
const UNITS = ["ns", "µs", "ms", "s"];

class Problem extends Error {}

// The ns/op of a result's fields after its name, or null if they aren't a result. Not
// Number(value) alone, which takes "1e3", "0x10", and "Infinity".
function timePerOp(fields: string[]): number | null {
  if (
    fields.length < 3 ||
    fields.length % 2 === 0 ||
    !/^[0-9]+$/.test(fields[0])
  ) {
    return null;
  }
  const times: number[] = [];
  for (let i = 1; i < fields.length; i += 2) {
    if (!/^[0-9]+(\.[0-9]+)?$/.test(fields[i])) return null;
    if (fields[i + 1] === "ns/op") times.push(Number(fields[i]));
  }
  return times.length === 1 && times[0] > 0 ? times[0] : null;
}

// Each benchmark's times, in the order the file first has them, which a Map keeps.
function read(path: string): Map<string, number[]> {
  let text: string;
  try {
    text = readFileSync(path, "utf8");
  } catch {
    throw new Problem(`${path}: can't read it`);
  }
  const results = new Map<string, number[]>();
  for (const [index, line] of text.split("\n").entries()) {
    // Spaces and tabs only: /\s+/ would also split at U+00A0, a no-break space.
    const fields = line
      .replace(/\r$/, "")
      .split(/[ \t]+/)
      .filter((field) => field !== "");
    // Go prints a name on its own before its result when it runs with -v.
    if (fields.length < 2 || !fields[0].startsWith("Benchmark")) continue;
    const time = timePerOp(fields.slice(1));
    if (time === null) {
      throw new Problem(`${path}:${index + 1}: not a benchmark result`);
    }
    const name = fields[0].slice("Benchmark".length);
    const times = results.get(name) ?? [];
    if (times.length === MOST_RUNS) {
      throw new Problem(
        `${path}:${index + 1}: more than ${MOST_RUNS} results for ${name}`,
      );
    }
    times.push(time);
    results.set(name, times);
  }
  if (results.size === 0) throw new Problem(`${path}: no benchmark results`);
  return results;
}

function median(times: number[]): number {
  // sort() with no function would sort them as strings, so that 10 comes before 9.
  const ordered = times.toSorted((a, b) => a - b);
  const middle = Math.floor(ordered.length / 2);
  if (ordered.length % 2 === 1) return ordered[middle];
  return (ordered[middle - 1] + ordered[middle]) / 2;
}

// ns to three significant digits, in the largest unit that it's at least 1 of.
function duration(ns: number): string {
  let exponent = Math.floor(Math.log10(ns));
  // 100 to 999, or 1000 if it rounded up
  let digits = Math.round(ns / 10 ** (exponent - 2));
  if (digits === 1000) {
    digits = 100;
    exponent += 1;
  }
  const unit = Math.min(
    Math.max(Math.floor(exponent / 3), 0),
    UNITS.length - 1,
  );
  const places = 3 * unit + 2 - exponent; // after the "."
  if (places <= 0) return `${digits * 10 ** -places}${UNITS[unit]}`;
  const text = String(digits).padStart(places + 1, "0");
  return `${text.slice(0, -places)}.${text.slice(-places)}${UNITS[unit]}`;
}

function summary(times: number[]): string {
  const middle = median(times);
  const spread =
    (Math.max(middle - Math.min(...times), Math.max(...times) - middle) /
      middle) *
    100;
  return `${duration(middle)} ± ${spread.toFixed(0)}%`;
}

// The chance, as ways over all ways, of choosing older.length of all the times so that
// their ranks add up to at least as far from the middle as the older times' do. The
// counts are at most about 1.4e11, and a Number holds whole numbers exactly up to
// 2 ** 53, about 9e15.
function chance(older: number[], newer: number[]): [number, number] {
  const together = [...older, ...newer].sort((a, b) => a - b);
  const count = together.length;
  // Each time's rank, doubled so that the mean of a tie's ranks is a whole number.
  const rank = new Map<number, number>();
  for (let index = 0; index < count; ) {
    let last = index; // ranks index + 1 to last
    while (last < count && together[last] === together[index]) last++;
    rank.set(together[index], index + 1 + last);
    index = last;
  }
  const picks = older.length;
  const middle = picks * (count + 1);
  const far = Math.abs(
    older.reduce((sum, time) => sum + rank.get(time)!, 0) - middle,
  );
  // ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
  const most = count * (count + 1);
  const ways = Array.from({ length: picks + 1 }, () =>
    new Array(most + 1).fill(0),
  );
  ways[0][0] = 1;
  for (const time of together) {
    const step = rank.get(time)!;
    for (let chosen = picks; chosen > 0; chosen--) {
      const below = ways[chosen - 1];
      const row = ways[chosen];
      for (let total = most; total >= step; total--)
        row[total] += below[total - step];
    }
  }
  let farEnough = 0;
  let all = 0;
  ways[picks].forEach((n, total) => {
    all += n;
    if (Math.abs(total - middle) >= far) farEnough += n;
  });
  return [farEnough, all];
}

// The delta and the p and n for a benchmark in both files.
function compare(older: number[], newer: number[]): [string, string] {
  const [ways, all] = chance(older, newer);
  let delta = "~";
  if (20 * ways <= all) {
    // p <= 0.05
    const was = median(older);
    const change = ((median(newer) - was) / was) * 100;
    delta = `${change >= 0 ? "+" : ""}${change.toFixed(2)}%`;
  }
  // p, rounded half up. Taking away the remainder first makes the division exact.
  const top = 2000 * ways + all;
  const thousandths = (top - (top % (2 * all))) / (2 * all);
  const p = `${Math.floor(thousandths / 1000)}.${String(thousandths % 1000).padStart(3, "0")}`;
  return [delta, `(p=${p} n=${older.length}+${newer.length})`];
}

// A string's length counts UTF-16 code units, and an emoji is two. Spreading it counts
// code points.
const characters = (text: string): number => [...text].length;

function main(): number {
  const args = process.argv.slice(2);
  if (args.length !== 2) {
    console.error("usage: benchcmp OLD NEW");
    return 2;
  }
  let older: Map<string, number[]>, newer: Map<string, number[]>;
  try {
    older = read(args[0]);
    newer = read(args[1]);
  } catch (err) {
    if (!(err instanceof Problem)) throw err;
    console.error(`benchcmp: ${err.message}`);
    return 1;
  }

  const rows: string[][] = [
    ["name", "old time/op", "new time/op", "delta", ""],
  ];
  for (const [name, times] of older) {
    const same = newer.get(name);
    if (same) {
      rows.push([name, summary(times), summary(same), ...compare(times, same)]);
    } else {
      rows.push([name, summary(times), "-", "", ""]);
    }
  }
  for (const [name, times] of newer) {
    if (!older.has(name)) rows.push([name, "-", summary(times), "", ""]);
  }
  const widths = [0, 1, 2, 3].map((column) =>
    Math.max(...rows.map((row) => characters(row[column]) + 2)),
  );
  for (const row of rows) {
    // padEnd() pads to a number of code units.
    const cells = widths.map(
      (width, column) =>
        row[column] + " ".repeat(width - characters(row[column])),
    );
    console.log((cells.join("") + row[4]).replace(/ +$/, ""));
  }
  return 0;
}

process.exitCode = main();
