// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
import { readFileSync } from "node:fs";

const BASE = 256; // one digit for each value a byte can have
// 2^31 - 1. Every number below stays under 2^53, so a JavaScript number holds it
// exactly, and no BigInt is needed.
const PRIME = 2147483647;

interface Counts {
  naive: number; // bytes compared by the naive search
  windows: number; // windows whose hash Rabin-Karp compared
  hits: number; // windows whose hash was the pattern's
  falseHits: number; // hits whose bytes weren't the pattern's
  checked: number; // bytes compared by Rabin-Karp, to check its hits
}

function plural(n: number, one: string, many: string): string {
  return `${n} ${n === 1 ? one : many}`;
}

// Where pattern starts in text, trying each place from the left.
function naive(
  text: Uint8Array,
  pattern: Uint8Array,
  counts: Counts,
): number[] {
  const found: number[] = [];
  for (let i = 0; i + pattern.length <= text.length; i++) {
    let j = 0;
    while (j < pattern.length) {
      counts.naive++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === pattern.length) {
      found.push(i);
    }
  }
  return found;
}

// Where pattern starts in text, comparing hashes first.
function rabinKarp(
  text: Uint8Array,
  pattern: Uint8Array,
  counts: Counts,
): number[] {
  const m = pattern.length;
  if (m > text.length) {
    return [];
  }
  // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
  // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
  let top = 1;
  let want = 0;
  let have = 0;
  for (let k = 0; k < m; k++) {
    if (k > 0) {
      top = (top * BASE) % PRIME;
    }
    want = (want * BASE + pattern[k]) % PRIME;
    have = (have * BASE + text[k]) % PRIME;
  }
  const found: number[] = [];
  for (let i = 0; i + m <= text.length; i++) {
    if (i > 0) {
      // Roll the window one byte right: take away the byte that leaves, shift the rest
      // up a place, and add the byte that arrives. Adding PRIME first keeps the number
      // from going below 0, where % would give a negative remainder.
      have = (have + PRIME - ((text[i - 1] * top) % PRIME)) % PRIME;
      have = (have * BASE + text[i + m - 1]) % PRIME;
    }
    counts.windows++;
    if (have !== want) {
      continue;
    }
    counts.hits++;
    let j = 0;
    while (j < m) {
      counts.checked++;
      if (text[i + j] !== pattern[j]) {
        break;
      }
      j++;
    }
    if (j === m) {
      found.push(i);
    } else {
      counts.falseHits++;
    }
  }
  return found;
}

// How many characters the bytes hold: a byte that doesn't start with the bits 10 starts
// one.
function characters(bytes: Uint8Array): number {
  let count = 0;
  for (const b of bytes) {
    if ((b & 0xc0) !== 0x80) {
      count++;
    }
  }
  return count;
}

// The lines of the input, as views of its bytes, without their \n or \r\n.
function lines(input: Uint8Array): Uint8Array[] {
  const out: Uint8Array[] = [];
  let start = 0;
  while (start < input.length) {
    let end = input.indexOf(10, start);
    if (end === -1) {
      end = input.length;
    }
    const line = input.subarray(start, end);
    out.push(line.at(-1) === 13 ? line.subarray(0, -1) : line);
    start = end + 1;
  }
  return out;
}

function main(): number {
  // Without an encoding, readFileSync gives the bytes, in a Buffer, a kind of
  // Uint8Array.
  const input = lines(readFileSync(0));
  if (input.length === 0 || input[0].length === 0) {
    console.error("search: line 1: expected a pattern to search for");
    return 1;
  }
  const pattern = input[0];
  const out = [
    `pattern: ${plural(pattern.length, "byte", "bytes")}, ` +
      plural(characters(pattern), "character", "characters"),
  ];

  const counts: Counts = {
    naive: 0,
    windows: 0,
    hits: 0,
    falseHits: 0,
    checked: 0,
  };
  let matches = 0;
  let linesWith = 0;
  for (let number = 1; number < input.length; number++) {
    const line = input[number];
    const found = naive(line, pattern, counts);
    if (rabinKarp(line, pattern, counts).join() !== found.join()) {
      throw new Error(`line ${number + 1}: the two searches disagree`);
    }
    if (found.length === 0) {
      continue;
    }
    // The column of a match is one more than the characters before it.
    const columns = found.map((i) => characters(line.subarray(0, i)) + 1);
    out.push(`line ${number}: at ${columns.join(", ")}`);
    matches += found.length;
    linesWith++;
  }

  out.push(
    `${plural(matches, "match", "matches")} on ${plural(linesWith, "line", "lines")}`,
  );
  out.push(`naive: ${plural(counts.naive, "byte", "bytes")} compared`);
  out.push(
    `Rabin-Karp: ${plural(counts.windows, "window", "windows")}, ` +
      `${plural(counts.hits, "hash hit", "hash hits")} (${counts.falseHits} false), ` +
      `${plural(counts.checked, "byte", "bytes")} compared`,
  );
  process.stdout.write(out.join("\n") + "\n");
  return 0;
}

process.exitCode = main();
