// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
import { readFileSync } from "node:fs";

const MAX_DAYS = 1_000_000;
const LIMIT = 1_000_000_000; // the largest change, either way
const TARGET_LIMIT = 1e15; // the largest target, either way
const MODULUS = 2147483647; // 2^31 - 1, for Park-Miller
const WHOLE = /^[ \t]*(-?[0-9]{1,10})[ \t]*$/;
const TARGET = /^[ \t]*(-?[0-9]{1,16})[ \t]*$/;
const RANDOM =
  /^[ \t]*random[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]*$/;
const EXPECTED =
  "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD";
const TOO_MANY = "more than 1000000 days";

// What the map keeps for each running total: how many days so far have had it, and the
// first and the last of them.
interface Seen {
  count: number;
  first: number;
  last: number;
}

// Adds the days that a line gives to days, and returns null, or the error. Every number
// here, S × 48271 included, stays below 2^53, so a JavaScript number holds it exactly.
function addDays(line: string, days: number[]): string | null {
  let m = WHOLE.exec(line);
  if (m !== null) {
    const change = Number(m[1]);
    if (Math.abs(change) > LIMIT) {
      return EXPECTED;
    }
    if (days.length === MAX_DAYS) {
      return TOO_MANY;
    }
    days.push(change);
    return null;
  }
  m = RANDOM.exec(line);
  if (m === null) {
    return EXPECTED;
  }
  const [n, spread] = [Number(m[1]), Number(m[3])];
  let seed = Number(m[2]);
  if (n < 1 || n > MAX_DAYS || seed < 1 || seed >= MODULUS || spread > LIMIT) {
    return EXPECTED;
  }
  if (days.length + n > MAX_DAYS) {
    return TOO_MANY;
  }
  for (let k = 0; k < n; k++) {
    seed = (seed * 48271) % MODULUS;
    days.push((seed % (2 * spread + 1)) - spread);
  }
  return null;
}

function stretch(s: [number, number] | null): string {
  if (s === null) {
    return "none";
  }
  const [start, end] = s;
  return start === end
    ? `day ${start}, 1 day`
    : `days ${start} to ${end}, ${end - start + 1} days`;
}

function main(): number {
  const lines = readFileSync(0, "utf8").split("\n");
  if (lines.at(-1) === "") {
    lines.pop(); // the input ended with a newline, or was empty
  }
  const m = lines.length > 0 ? TARGET.exec(lines[0].replace(/\r$/, "")) : null;
  const target = m === null ? Infinity : Number(m[1]);
  if (Math.abs(target) > TARGET_LIMIT) {
    console.error(
      "stretches: line 1: expected a net change from -1000000000000000 to 1000000000000000",
    );
    return 1;
  }
  const days: number[] = [];
  for (let number = 2; number <= lines.length; number++) {
    const error = addDays(lines[number - 1].replace(/\r$/, ""), days);
    if (error !== null) {
      console.error(`stretches: line ${number}: ${error}`);
      return 1;
    }
  }

  // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
  // of the first j days. So a stretch that ends on day j and adds up to target starts
  // just after a day i whose total is total(j) - target. The map, keyed by total, says
  // how many days so far have had each total, and the first and the last of them.
  // Day 0, before the first, has a total of 0.
  const seen = new Map<number, Seen>([[0, { count: 1, first: 0, last: 0 }]]);
  let total = 0;
  let stretches = 0;
  let longest: [number, number] | null = null;
  let shortest: [number, number] | null = null;
  for (let j = 1; j <= days.length; j++) {
    total += days[j - 1];
    const want = seen.get(total - target);
    if (want !== undefined) {
      stretches += want.count;
      // The longest that ends here starts after the first such day, and the shortest
      // after the last. Only a longer or shorter one replaces the one found before, so
      // of those as long, the first is kept.
      if (longest === null || j - want.first > longest[1] - longest[0] + 1) {
        longest = [want.first + 1, j];
      }
      if (shortest === null || j - want.last < shortest[1] - shortest[0] + 1) {
        shortest = [want.last + 1, j];
      }
    }
    const here = seen.get(total);
    if (here === undefined) {
      seen.set(total, { count: 1, first: j, last: j });
    } else {
      here.count++;
      here.last = j;
    }
  }

  process.stdout.write(
    `days: ${days.length}\n` +
      `stretches with a net change of ${target}: ${stretches}\n` +
      `longest: ${stretch(longest)}\n` +
      `shortest: ${stretch(shortest)}\n`,
  );
  return 0;
}

process.exitCode = main();
