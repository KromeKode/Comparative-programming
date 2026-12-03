// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import { readFileSync } from "node:fs";

const MAX_N = 100_000; // insertion sort takes 2.5 billion comparisons at this size

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2. The product
// is below 2**53, so a Number holds it exactly.
function numbers(n: number): number[] {
  const out: number[] = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

function linearSearch(a: number[], target: number): number {
  let steps = 0;
  for (const x of a) {
    steps++;
    if (x === target) break;
  }
  return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
function binarySearch(a: number[], target: number): number {
  let steps = 0;
  let lo = 0;
  let hi = a.length;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    steps++;
    if (a[mid] < target) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
function insertionSort(a: number[]): number {
  let steps = 0;
  for (let i = 1; i < a.length; i++) {
    const key = a[i];
    let j = i;
    while (j > 0) {
      steps++;
      if (a[j - 1] <= key) break;
      a[j] = a[j - 1];
      j--;
    }
    a[j] = key;
  }
  return steps;
}

// Sorts a in place: sorts each half, then merges the halves.
function mergeSort(a: number[]): number {
  if (a.length < 2) return 0;
  const mid = Math.floor(a.length / 2);
  const left = a.slice(0, mid);
  const right = a.slice(mid);
  let steps = mergeSort(left) + mergeSort(right);
  let i = 0;
  let j = 0;
  while (i < left.length && j < right.length) {
    steps++;
    if (left[i] <= right[j]) {
      a[i + j] = left[i++];
    } else {
      a[i + j] = right[j++];
    }
  }
  while (i < left.length) a[i + j] = left[i++];
  while (j < right.length) a[i + j] = right[j++];
  return steps;
}

// now / before, to two decimal places, rounded half up in whole numbers, so that every
// language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
function ratio(now: number, before: number): string {
  const hundredths = Math.floor((200 * now + before) / (2 * before));
  const cents = String(hundredths % 100).padStart(2, "0");
  return `x${Math.floor(hundredths / 100)}.${cents}`;
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let previous: number[] | null = null;
let status = 0;
const names = ["linear", "binary", "insertion", "merge"];
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 2 || n > MAX_N) {
    console.error(`steps: line ${index + 1}: not a size from 2 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const a = numbers(n);
  // sort() with no function compares numbers as strings, so 10 would come before 9.
  const ordered = a.toSorted((x, y) => x - y);
  const counts = [
    linearSearch(a, 0), // 0 is never one of the numbers
    binarySearch(ordered, 2 ** 31), // larger than them all
    insertionSort([...a]),
    mergeSort([...a]),
  ];
  const parts = counts.map((count, i) =>
    previous === null
      ? `${names[i]} ${count}`
      : `${names[i]} ${count} (${ratio(count, previous[i])})`,
  );
  console.log(`n=${n}: ${parts.join(", ")}`);
  previous = counts;
}
process.exitCode = status;
