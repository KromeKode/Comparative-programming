// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and by putting the pieces in an array and joining them. It prints the
// length on stdout, and how long each way took on stderr. Each way runs once: a run that
// takes milliseconds is far above the clock's resolution, and doubling n shows the
// growth.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;

// A string can't change, so s += piece makes a new one. V8 makes it a rope: a node that
// points to the two strings, and copies them into one flat string only when something
// reads its characters, here the comparison below.
function byAdding(n: number): string {
  let s = "";
  for (let i = 0; i < n; i++) s += `${i},`;
  return s;
}

function byBuilding(n: number): string {
  const pieces: string[] = [];
  for (let i = 0; i < n; i++) pieces.push(`${i},`);
  return pieces.join("");
}

// What build(n) gives, and how long it took, in milliseconds.
function timed(build: (n: number) => string, n: number): [string, number] {
  const start = performance.now();
  const text = build(n);
  return [text, performance.now() - start];
}

const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop(); // the input ended with a newline, or was empty
let status = 0;
for (const [index, text] of lines.entries()) {
  const line = text.endsWith("\r") ? text.slice(0, -1) : text;
  if (line === "") continue;
  // Not Number(line), which takes " 12", "0x10", and "1e3".
  const n = /^[0-9]+$/.test(line) ? Number(line) : 0;
  if (n < 1 || n > MAX_N) {
    console.error(`strings: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  const [added, addingMs] = timed(byAdding, n);
  const [built, buildingMs] = timed(byBuilding, n);
  if (added !== built) throw new Error(`n=${n}: the two ways differ`);
  console.log(`n=${n}: ${added.length} characters, the same both ways`);
  console.error(
    `n=${n}: adding ${addingMs.toFixed(1)} ms, building ${buildingMs.toFixed(1)} ms`,
  );
}
process.exitCode = status;
