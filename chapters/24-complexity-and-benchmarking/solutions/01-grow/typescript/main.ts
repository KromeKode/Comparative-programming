// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
import { readFileSync } from "node:fs";

const MAX = 1_000_000;
const POLICIES = ["c++", "rust", "java", "python", "v8"];

// The capacity that a full list of this capacity grows to when one more is pushed. The
// shifts and & work on 32-bit integers, which is enough: the most here is 1.5 million.
function grown(policy: string, k: number, capacity: number): number {
  const needed = capacity + 1;
  switch (policy) {
    case "c++": // libstdc++'s std::vector
      return Math.max(2 * capacity, 1);
    case "rust": // Vec, of items of 8 bytes
      return Math.max(2 * capacity, 4);
    case "java": // ArrayList, made empty
      return capacity > 0 ? capacity + Math.floor(capacity / 2) : 10;
    case "python": // list
      return (needed + (needed >> 3) + 6) & ~3;
    case "v8": // JavaScript's arrays, in V8
      return needed + (needed >> 1) + 16;
    default: // add
      return capacity + k;
  }
}

// The field as a whole number from 1 to MAX, or 0. Not Number(field), which takes
// "0x10", "1e3", and " 12".
function whole(field: string): number {
  const n = /^[0-9]+$/.test(field) ? Number(field) : 0;
  return n <= MAX ? n : 0;
}

// The line for one policy and n, or throws an Error with what's wrong.
function describe(fields: string[]): string {
  const shape = "expected POLICY N, or add K N";
  let k = 0;
  let name = fields[0];
  if (fields[0] === "add") {
    if (fields.length !== 3) throw new Error(shape);
    k = whole(fields[1]);
    if (k === 0) throw new Error(`K must be a whole number from 1 to ${MAX}`);
    name = `add ${k}`;
  } else if (fields.length !== 2) {
    throw new Error(shape);
  } else if (!POLICIES.includes(fields[0])) {
    throw new Error(`unknown policy "${fields[0]}"`);
  }
  const n = whole(fields[fields.length - 1]);
  if (n === 0) throw new Error(`N must be a whole number from 1 to ${MAX}`);

  // It grows when a push finds it full, and then copies everything it holds. The most
  // it copies, for add 1 with a million items, is about 5e11, and a Number holds whole
  // numbers exactly up to 2 ** 53, about 9e15.
  let capacity = 0;
  let growths = 0;
  let copies = 0;
  let most = 0;
  while (capacity < n) {
    copies += capacity;
    most = capacity;
    growths++;
    capacity = grown(fields[0], k, capacity);
  }
  const hundredths = Math.floor((200 * copies + n) / (2 * n)); // copies / n, half up
  const cents = String(hundredths % 100).padStart(2, "0");
  return (
    `${name} ${n}: ${growths} ${growths === 1 ? "growth" : "growths"}, ` +
    `${copies} ${copies === 1 ? "copy" : "copies"} ` +
    `(${Math.floor(hundredths / 100)}.${cents} per item, at most ${most} in one push), ` +
    `${capacity - n} unused`
  );
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  // Spaces and tabs only: split(/\s+/) would also split at U+00A0, a no-break space.
  const fields = line.split(/[ \t]+/).filter((field) => field !== "");
  if (fields.length === 0) continue;
  try {
    console.log(describe(fields));
  } catch (err) {
    const message = err instanceof Error ? err.message : String(err);
    console.error(`grow: line ${index + 1}: ${message}`);
    status = 1;
  }
}
process.exitCode = status;
