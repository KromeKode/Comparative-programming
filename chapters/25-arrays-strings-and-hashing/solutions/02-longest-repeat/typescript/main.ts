// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
import { readFileSync } from "node:fs";

const BASE = 0x110000; // one more than the largest code point
// 2^31 - 1. A hash below it times BASE, or a code point times BASE^(L-1) below it, is
// below 2^53, so every product is exact in a JavaScript number.
const PRIME = 2147483647;

// A passage: where it first starts, and how many times it comes.
interface Passage {
  first: number;
  count: number;
}

// The rolling hashes of every window of a given length.
function hashes(codes: Int32Array, length: number): number[] {
  let top = 1;
  let h = 0;
  for (let k = 0; k < length; k++) {
    if (k > 0) {
      top = (top * BASE) % PRIME;
    }
    h = (h * BASE + codes[k]) % PRIME;
  }
  const out = [h];
  for (let i = 1; i + length <= codes.length; i++) {
    // Roll the window one character right, as example 02 rolls it one byte.
    h = (h + PRIME - ((codes[i - 1] * top) % PRIME)) % PRIME;
    h = (h * BASE + codes[i + length - 1]) % PRIME;
    out.push(h);
  }
  return out;
}

// Whether the windows of a length at i and j have the same characters, which equal
// hashes make likely but don't promise.
function same(
  codes: Int32Array,
  length: number,
  i: number,
  j: number,
): boolean {
  for (let k = 0; k < length; k++) {
    if (codes[i + k] !== codes[j + k]) {
      return false;
    }
  }
  return true;
}

// Whether some passage of this length comes twice.
function repeats(codes: Int32Array, length: number): boolean {
  const seen = new Map<number, number[]>(); // hash -> starts
  const all = hashes(codes, length);
  for (let i = 0; i < all.length; i++) {
    const starts = seen.get(all[i]);
    if (starts === undefined) {
      seen.set(all[i], [i]);
    } else if (starts.some((j) => same(codes, length, i, j))) {
      return true;
    } else {
      starts.push(i);
    }
  }
  return false;
}

// Of the passages of this length that come more than once, the one that comes first.
function longest(codes: Int32Array, length: number): Passage {
  const groups = new Map<number, Passage[]>(); // hash -> the passages with it
  const all = hashes(codes, length);
  for (let i = 0; i < all.length; i++) {
    const group = groups.get(all[i]) ?? [];
    const passage = group.find((p) => same(codes, length, i, p.first));
    if (passage !== undefined) {
      passage.count++;
    } else {
      group.push({ first: i, count: 1 });
      groups.set(all[i], group);
    }
  }
  let best: Passage = { first: codes.length, count: 0 };
  for (const group of groups.values()) {
    for (const p of group) {
      if (p.count > 1 && p.first < best.first) {
        best = p;
      }
    }
  }
  return best;
}

const ESCAPES: Record<string, string> = {
  "\\": "\\\\",
  '"': '\\"',
  "\n": "\\n",
  "\r": "\\r",
  "\t": "\\t",
};

function escape(passage: string): string {
  return passage.replace(/[\\"\n\r\t]/g, (c) => ESCAPES[c]);
}

function main(): number {
  // readFileSync(0, "utf8") would turn bad bytes into U+FFFD without a word; a
  // TextDecoder with fatal: true throws instead. A TextDecoder would also drop a byte
  // order mark at the start, which ignoreBOM: true keeps, as the other solutions do.
  let text: string;
  try {
    text = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true }).decode(
      readFileSync(0),
    );
  } catch {
    console.error("longest: the input isn't valid UTF-8");
    return 1;
  }
  // A \n or \r\n at the very end isn't part of the text.
  if (text.endsWith("\n")) {
    text = text.slice(0, -1).replace(/\r$/, "");
  }
  // A string's length and [i] count UTF-16 code units, and Array.from goes by code
  // points, so each item of chars is one character, of one or two code units.
  const chars = Array.from(text);
  const codes = Int32Array.from(chars, (c) => c.codePointAt(0) ?? 0);
  const n = codes.length;
  const out = [`text: ${n} ${n === 1 ? "character" : "characters"}`];

  // If a passage of length L comes twice, so do its first L - 1 characters, so the
  // lengths that repeat are 0 to some best. A binary search finds the best with about
  // log2(n) tests, each a pass over the text.
  let low = 0; // a length that repeats
  let high = Math.max(n - 1, 0); // nothing longer than this can
  while (low < high) {
    const mid = Math.floor((low + high + 1) / 2);
    if (repeats(codes, mid)) {
      low = mid;
    } else {
      high = mid - 1;
    }
  }
  if (low === 0) {
    out.push("longest repeat: none");
  } else {
    const { first, count } = longest(codes, low);
    const word = low === 1 ? "character" : "characters";
    out.push(
      `longest repeat: ${low} ${word}, ${count} times, first at ${first + 1}`,
    );
    out.push(`"${escape(chars.slice(first, first + low).join(""))}"`);
  }
  process.stdout.write(out.join("\n") + "\n");
  return 0;
}

process.exitCode = main();
