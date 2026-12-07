// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat typed
// list, so that each answer takes four lookups however big the rectangle is.
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

const maxCells = 1000000;
const limit = 1000000000; // the largest a cell can be, either way
final wholeNumber = RegExp(r'^-?[0-9]{1,10}$');
final space = RegExp(r'[ \t\r]+');

/// The whole numbers on a line, or null if a word isn't one from -limit to limit.
List<int>? numbers(String line) {
  final out = <int>[];
  for (final word in line.split(space)) {
    if (word.isEmpty) continue;
    if (!wholeNumber.hasMatch(word)) return null;
    final n = int.parse(word);
    if (n.abs() > limit) return null;
    out.add(n);
  }
  return out;
}

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last.isEmpty) {
    lines.removeLast(); // the input ended with a newline, or was empty
  }

  final size = lines.isNotEmpty ? numbers(lines[0]) : null;
  if (size == null || size.length != 2) {
    stderr.writeln('grid: line 1: expected ROWS COLUMNS');
    exitCode = 1;
    return;
  }
  final [rows, cols] = size;
  if (rows < 1 || cols < 1 || rows * cols > maxCells) {
    stderr.writeln('grid: line 1: expected 1 to $maxCells cells');
    exitCode = 1;
    return;
  }

  // sums[r * width + c] is the sum of the cells above row r and left of column c,
  // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
  // special case at the edge. One flat list, row after row, is a two-dimensional array:
  // the cell in row r and column c is r * width + c from the start. An Int64List holds
  // the 64-bit numbers themselves side by side, as a C array does.
  final width = cols + 1;
  final sums = Int64List((rows + 1) * width);
  for (var r = 0; r < rows; r++) {
    final cells = r + 1 < lines.length ? numbers(lines[r + 1]) : null;
    if (cells == null || cells.length != cols) {
      final plural = cols == 1 ? '' : 's';
      stderr.writeln('grid: line ${r + 2}: expected $cols whole number$plural');
      exitCode = 1;
      return;
    }
    final above = r * width, here = (r + 1) * width;
    for (var c = 0; c < cols; c++) {
      sums[here + c + 1] =
          cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c];
    }
  }
  final out = StringBuffer('grid: $rows rows, $cols columns\n');

  var status = 0;
  for (var number = rows + 2; number <= lines.length; number++) {
    final line = lines[number - 1];
    if (line.trim().isEmpty) continue;
    var corners = numbers(line);
    if (corners == null || corners.length != 4) {
      corners = [0, 0, 0, 0]; // which is never inside the grid
    }
    final [r1, c1, r2, c2] = corners;
    if (!(1 <= r1 &&
        r1 <= r2 &&
        r2 <= rows &&
        1 <= c1 &&
        c1 <= c2 &&
        c2 <= cols)) {
      stderr.writeln(
        'grid: line $number: expected ROW COLUMN ROW COLUMN, the top left and bottom '
        'right corners of a rectangle in the grid',
      );
      status = 1;
      continue;
    }
    // Everything above and left of the bottom right corner, less what's above the
    // rectangle and what's left of it, plus what's above and left of it, which those
    // two both took away.
    final total =
        sums[r2 * width + c2] -
        sums[(r1 - 1) * width + c2] -
        sums[r2 * width + c1 - 1] +
        sums[(r1 - 1) * width + c1 - 1];
    out.writeln('rows $r1 to $r2, columns $c1 to $c2: $total');
  }
  stdout.write(out);
  exitCode = status;
}
