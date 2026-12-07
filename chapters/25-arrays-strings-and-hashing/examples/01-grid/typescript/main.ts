// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat typed
// array, so that each answer takes four lookups however big the rectangle is.
import { readFileSync } from "node:fs";

const MAX_CELLS = 1_000_000;
const LIMIT = 1_000_000_000; // the largest a cell can be, either way

// The whole numbers on a line, or null if a word isn't one from -LIMIT to LIMIT.
function numbers(line: string): number[] | null {
  const out: number[] = [];
  for (const word of line.split(/[ \t\r]+/)) {
    if (word === "") {
      continue;
    }
    if (!/^-?[0-9]{1,10}$/.test(word) || Math.abs(Number(word)) > LIMIT) {
      return null;
    }
    out.push(Number(word));
  }
  return out;
}

function main(): number {
  const lines = readFileSync(0, "utf8").split("\n");
  if (lines.at(-1) === "") {
    lines.pop(); // the input ended with a newline, or was empty
  }

  const size = lines.length > 0 ? numbers(lines[0]) : null;
  if (size === null || size.length !== 2) {
    console.error("grid: line 1: expected ROWS COLUMNS");
    return 1;
  }
  const [rows, cols] = size;
  if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
    console.error(`grid: line 1: expected 1 to ${MAX_CELLS} cells`);
    return 1;
  }

  // sums[r * width + c] is the sum of the cells above row r and left of column c,
  // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
  // special case at the edge. One flat array, row after row, is a two-dimensional
  // array: the cell in row r and column c is r * width + c from the start. A
  // Float64Array holds plain numbers side by side, and whole numbers are exact in it up
  // to 2^53, far more than a million cells of a billion each can add up to.
  const width = cols + 1;
  const sums = new Float64Array((rows + 1) * width);
  for (let r = 0; r < rows; r++) {
    const cells = r + 1 < lines.length ? numbers(lines[r + 1]) : null;
    if (cells === null || cells.length !== cols) {
      const plural = cols === 1 ? "" : "s";
      console.error(
        `grid: line ${r + 2}: expected ${cols} whole number${plural}`,
      );
      return 1;
    }
    const above = r * width;
    const here = (r + 1) * width;
    for (let c = 0; c < cols; c++) {
      sums[here + c + 1] =
        cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c];
    }
  }
  const out = [`grid: ${rows} rows, ${cols} columns`];

  let status = 0;
  for (let number = rows + 2; number <= lines.length; number++) {
    const line = lines[number - 1];
    if (line.trim() === "") {
      continue;
    }
    let corners = numbers(line);
    if (corners === null || corners.length !== 4) {
      corners = [0, 0, 0, 0]; // which is never inside the grid
    }
    const [r1, c1, r2, c2] = corners;
    if (
      !(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)
    ) {
      console.error(
        `grid: line ${number}: expected ROW COLUMN ROW COLUMN, the top left and bottom ` +
          "right corners of a rectangle in the grid",
      );
      status = 1;
      continue;
    }
    // Everything above and left of the bottom right corner, less what's above the
    // rectangle and what's left of it, plus what's above and left of it, which those
    // two both took away.
    const total =
      sums[r2 * width + c2] -
      sums[(r1 - 1) * width + c2] -
      sums[r2 * width + c1 - 1] +
      sums[(r1 - 1) * width + c1 - 1];
    out.push(`rows ${r1} to ${r2}, columns ${c1} to ${c2}: ${total}`);
  }
  process.stdout.write(out.join("\n") + "\n");
  return status;
}

process.exitCode = main();
