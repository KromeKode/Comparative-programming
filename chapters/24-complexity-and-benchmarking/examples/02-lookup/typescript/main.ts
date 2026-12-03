// Times looking numbers up in an array and in a Set, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import { readFileSync } from "node:fs";

const MAX_N = 1_000_000;
const PROBES = 1000;
const WARM_UP_MS = 100; // runs first, so that V8 compiles the code that's run most
const SAMPLE_MS = 10; // each sample at least this, far above the clock's resolution
const SAMPLES = 7;

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2.
function numbers(n: number): number[] {
  const out: number[] = [];
  let state = 1;
  for (let i = 0; i < n; i++) {
    state = (state * 48271) % 2147483647;
    out.push(state);
  }
  return out;
}

// Times run(), which does one batch of work and returns what it found, and checks what
// it found each time. performance.now() is in milliseconds, with a fraction, and never
// goes back, unlike Date.now().
interface Measured {
  medianNs: number;
  spread: number;
  found: number;
}

function measure(run: () => number): Measured {
  const expected = run();
  const runOnce = () => {
    const got = run();
    if (got !== expected) throw new Error(`found ${expected}, then ${got}`);
  };
  let start = performance.now();
  while (performance.now() - start < WARM_UP_MS) runOnce();
  let reps = 1;
  for (;;) {
    // double the runs in a sample until it takes long enough
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    if (performance.now() - start >= SAMPLE_MS) break;
    reps *= 2;
  }
  const samples: number[] = [];
  for (let s = 0; s < SAMPLES; s++) {
    start = performance.now();
    for (let r = 0; r < reps; r++) runOnce();
    samples.push(((performance.now() - start) * 1e6) / reps);
  }
  samples.sort((x, y) => x - y);
  const median = samples[Math.floor(SAMPLES / 2)];
  return {
    medianNs: median, // per batch
    spread: (samples[SAMPLES - 1] - samples[0]) / 2 / median, // as a fraction of the median
    found: expected,
  };
}

function report(n: number): void {
  const items = numbers(n);
  const itemSet = new Set(items);
  // Every other one is in items, and the rest are larger than any of them.
  const wanted = Array.from({ length: PROBES }, (_, i) =>
    i % 2 === 0 ? items[(i * 7919) % n] : 2 ** 31 + i,
  );
  const inList = measure(() => wanted.filter((x) => items.includes(x)).length);
  const inSet = measure(() => wanted.filter((x) => itemSet.has(x)).length);
  console.log(`n=${n}: list found ${inList.found}, set found ${inSet.found}`);
  const show = (m: Measured): string =>
    `${(m.medianNs / PROBES).toFixed(1)} ns ±${(m.spread * 100).toFixed(0)}%`;
  console.error(`n=${n}: list ${show(inList)}, set ${show(inSet)} per lookup`);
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
    console.error(`lookup: line ${index + 1}: not a size from 1 to ${MAX_N}`);
    status = 1;
    continue;
  }
  report(n);
}
process.exitCode = status;
