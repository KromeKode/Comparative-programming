// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
import { readFileSync } from "node:fs";

const FIRST_BUCKETS = 8;
const SHOWN = 5;
const encoder = new TextEncoder();

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A string is
// UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. Math.imul
// multiplies as 32-bit integers, keeping the low 32 bits, and >>> 0 reads them as a
// number from 0 to 2^32 - 1.
function fnv1a(key: string): number {
  let h = 2166136261;
  for (const b of encoder.encode(key)) {
    h = Math.imul(h ^ b, 16777619) >>> 0;
  }
  return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
function byteSum(key: string): number {
  let h = 0;
  for (const b of encoder.encode(key)) {
    h += b;
  }
  return h;
}

// A hash table that counts keys. Each bucket is an array of the entries whose hash
// picks it, and the table doubles its buckets when there are more keys than buckets.
interface Entry {
  key: string;
  count: number;
  first: number; // where the word first appeared, to break ties
}

class ChainedTable {
  hash: (key: string) => number;
  buckets: Entry[][];
  size: number;

  constructor(hash: (key: string) => number) {
    this.hash = hash;
    this.buckets = Array.from({ length: FIRST_BUCKETS }, (): Entry[] => []);
    this.size = 0;
  }

  // The number of buckets is a power of two, so the hash's low bits pick one:
  // h & (n - 1) is h % n, without a division.
  bucket(key: string): Entry[] {
    return this.buckets[this.hash(key) & (this.buckets.length - 1)];
  }

  add(key: string, position: number): void {
    const chain = this.bucket(key);
    const entry = chain.find((e) => e.key === key);
    if (entry !== undefined) {
      entry.count++;
      return;
    }
    chain.push({ key, count: 1, first: position });
    this.size++;
    if (this.size > this.buckets.length) {
      this.grow();
    }
  }

  // Every key's bucket depends on how many buckets there are, so every entry moves.
  // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
  // on average, as with a growing array.
  grow(): void {
    const old = this.buckets;
    this.buckets = Array.from({ length: 2 * old.length }, (): Entry[] => []);
    for (const entry of old.flat()) {
      this.bucket(entry.key).push(entry);
    }
  }

  report(name: string): string {
    let used = 0;
    let longest = 0;
    let steps = 0;
    for (const chain of this.buckets) {
      used += chain.length > 0 ? 1 : 0;
      longest = Math.max(longest, chain.length);
      // Finding the k-th key of a chain looks at k entries, so finding all the keys in
      // a chain of n takes 1 + 2 + ... + n steps.
      steps += (chain.length * (chain.length + 1)) / 2;
    }
    return (
      `${name}: ${this.buckets.length} buckets, ${used} in use, longest chain ${longest}, ` +
      `${steps} ${steps === 1 ? "step" : "steps"} to find every word`
    );
  }
}

function main(): void {
  // The input is UTF-8, and the tables hash the bytes of each word.
  const words = readFileSync(0, "utf8")
    .split(/[ \t\r\n]+/)
    .filter((word) => word !== "");
  const good = new ChainedTable(fnv1a);
  const poor = new ChainedTable(byteSum);
  words.forEach((word, position) => {
    good.add(word, position);
    poor.add(word, position);
  });

  const out = [`words: ${words.length}, different: ${good.size}`];
  // Most common first, and of words as common, the one that appeared first.
  const ranked = good.buckets
    .flat()
    .sort((a, b) => b.count - a.count || a.first - b.first);
  if (ranked.length > 0) {
    const shown = ranked.slice(0, SHOWN).map((e) => `${e.key} (${e.count})`);
    out.push(`most common: ${shown.join(", ")}`);
  }
  out.push(good.report("FNV-1a"), poor.report("sum of bytes"));
  process.stdout.write(out.join("\n") + "\n");
}

main();
