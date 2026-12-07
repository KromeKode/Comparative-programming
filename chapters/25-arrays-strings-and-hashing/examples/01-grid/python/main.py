# Reads a grid of whole numbers, then answers questions about it: what do the cells of
# this rectangle add up to? It builds a summed-area table first, in one flat list, so
# that each answer takes four lookups however big the rectangle is.
import sys

MAX_CELLS = 1_000_000
LIMIT = 1_000_000_000  # the largest a cell can be, either way


def numbers(line: str) -> list[int] | None:
    """The whole numbers on a line, or None if a word isn't one from -LIMIT to LIMIT."""
    out = []
    for word in line.split():
        digits = word.removeprefix("-")
        if not (digits.isascii() and digits.isdigit() and len(digits) <= 10):
            return None
        if abs(n := int(word)) > LIMIT:
            return None
        out.append(n)
    return out


def main() -> int:
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    lines = [line.removesuffix("\r") for line in lines]

    size = numbers(lines[0]) if lines else None
    if size is None or len(size) != 2:
        print("grid: line 1: expected ROWS COLUMNS", file=sys.stderr)
        return 1
    rows, cols = size
    if rows < 1 or cols < 1 or rows * cols > MAX_CELLS:
        print(f"grid: line 1: expected 1 to {MAX_CELLS} cells", file=sys.stderr)
        return 1

    # sums[r * width + c] is the sum of the cells above row r and left of column c,
    # counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    # special case at the edge. One flat list, row after row, is a two-dimensional
    # array: the cell in row r and column c is r * width + c from the start.
    width = cols + 1
    sums = [0] * ((rows + 1) * width)
    for r in range(rows):
        cells = numbers(lines[r + 1]) if r + 1 < len(lines) else None
        if cells is None or len(cells) != cols:
            plural = "" if cols == 1 else "s"
            print(
                f"grid: line {r + 2}: expected {cols} whole number{plural}",
                file=sys.stderr,
            )
            return 1
        above, here = r * width, (r + 1) * width
        for c, cell in enumerate(cells):
            sums[here + c + 1] = (
                cell + sums[above + c + 1] + sums[here + c] - sums[above + c]
            )
    print(f"grid: {rows} rows, {cols} columns")

    status = 0
    for number in range(rows + 2, len(lines) + 1):
        line = lines[number - 1]
        if line.strip() == "":
            continue
        corners = numbers(line)
        if corners is None or len(corners) != 4:
            corners = [0, 0, 0, 0]
        r1, c1, r2, c2 = corners
        if not (1 <= r1 <= r2 <= rows and 1 <= c1 <= c2 <= cols):
            print(
                f"grid: line {number}: expected ROW COLUMN ROW COLUMN, the top left"
                " and bottom right corners of a rectangle in the grid",
                file=sys.stderr,
            )
            status = 1
            continue
        # Everything above and left of the bottom right corner, less what's above the
        # rectangle and what's left of it, plus what's above and left of it, which
        # those two both took away.
        total = (
            sums[r2 * width + c2]
            - sums[(r1 - 1) * width + c2]
            - sums[r2 * width + c1 - 1]
            + sums[(r1 - 1) * width + c1 - 1]
        )
        print(f"rows {r1} to {r2}, columns {c1} to {c2}: {total}")
    return status


if __name__ == "__main__":
    sys.exit(main())
