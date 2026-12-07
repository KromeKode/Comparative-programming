// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat Vec, so
// that each answer takes four lookups however big the rectangle is.
use std::io::{self, Read};
use std::ops::{Index, IndexMut};
use std::process::ExitCode;

const MAX_CELLS: usize = 1_000_000;
const LIMIT: i64 = 1_000_000_000; // the largest a cell can be, either way

/// A two-dimensional table of numbers in one flat Vec, row after row: the number in row
/// r and column c is r * width + c from the start. Index and IndexMut let callers write
/// table[(r, c)] for it.
struct Table {
    width: usize,
    cells: Vec<i64>,
}

impl Table {
    fn new(rows: usize, cols: usize) -> Table {
        Table {
            width: cols,
            cells: vec![0; rows * cols],
        }
    }
}

impl Index<(usize, usize)> for Table {
    type Output = i64;
    fn index(&self, (r, c): (usize, usize)) -> &i64 {
        &self.cells[r * self.width + c]
    }
}

impl IndexMut<(usize, usize)> for Table {
    fn index_mut(&mut self, (r, c): (usize, usize)) -> &mut i64 {
        &mut self.cells[r * self.width + c]
    }
}

/// The whole numbers on a line, or None if a word isn't one from -LIMIT to LIMIT.
fn numbers(line: &str) -> Option<Vec<i64>> {
    line.split_ascii_whitespace()
        .map(|word| {
            let digits = word.strip_prefix('-').unwrap_or(word);
            if digits.is_empty() || digits.len() > 10 || !digits.bytes().all(|b| b.is_ascii_digit())
            {
                return None;
            }
            word.parse::<i64>().ok().filter(|n| n.abs() <= LIMIT)
        })
        .collect()
}

fn main() -> ExitCode {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        eprintln!("grid: the input isn't UTF-8 text");
        return ExitCode::FAILURE;
    }
    let lines: Vec<&str> = input.lines().collect();

    let size = lines.first().and_then(|line| numbers(line));
    let Some(&[rows, cols]) = size.as_deref() else {
        eprintln!("grid: line 1: expected ROWS COLUMNS");
        return ExitCode::FAILURE;
    };
    if rows < 1 || cols < 1 || rows * cols > MAX_CELLS as i64 {
        eprintln!("grid: line 1: expected 1 to {MAX_CELLS} cells");
        return ExitCode::FAILURE;
    }
    let (rows, cols) = (rows as usize, cols as usize);

    // sums[(r, c)] is the sum of the cells above row r and left of column c, counting
    // from 0, so row 0 and column 0 are all zeros, and no rectangle needs a special
    // case at the edge.
    let mut sums = Table::new(rows + 1, cols + 1);
    for r in 0..rows {
        let cells = lines.get(r + 1).and_then(|line| numbers(line));
        let Some(cells) = cells.filter(|cells| cells.len() == cols) else {
            let plural = if cols == 1 { "" } else { "s" };
            eprintln!("grid: line {}: expected {cols} whole number{plural}", r + 2);
            return ExitCode::FAILURE;
        };
        for (c, cell) in cells.into_iter().enumerate() {
            sums[(r + 1, c + 1)] = cell + sums[(r, c + 1)] + sums[(r + 1, c)] - sums[(r, c)];
        }
    }
    println!("grid: {rows} rows, {cols} columns");

    let mut status = ExitCode::SUCCESS;
    for (number, line) in lines.iter().enumerate().skip(rows + 1) {
        if line.trim().is_empty() {
            continue;
        }
        let corners = match numbers(line).as_deref() {
            Some(&[r1, c1, r2, c2])
                if 1 <= r1
                    && r1 <= r2
                    && r2 <= rows as i64
                    && 1 <= c1
                    && c1 <= c2
                    && c2 <= cols as i64 =>
            {
                Some([r1, c1, r2, c2].map(|n| n as usize))
            }
            _ => None,
        };
        let Some([r1, c1, r2, c2]) = corners else {
            eprintln!(
                "grid: line {}: expected ROW COLUMN ROW COLUMN, the top left and bottom \
                 right corners of a rectangle in the grid",
                number + 1
            );
            status = ExitCode::FAILURE;
            continue;
        };
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        let total =
            sums[(r2, c2)] - sums[(r1 - 1, c2)] - sums[(r2, c1 - 1)] + sums[(r1 - 1, c1 - 1)];
        println!("rows {r1} to {r2}, columns {c1} to {c2}: {total}");
    }
    status
}
