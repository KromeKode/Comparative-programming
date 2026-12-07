// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat LongArray,
// so that each answer takes four lookups however big the rectangle is.
import kotlin.math.abs
import kotlin.system.exitProcess

const val MAX_CELLS = 1_000_000L
const val LIMIT = 1_000_000_000L // the largest a cell can be, either way
val wholeNumber = Regex("-?[0-9]{1,10}")
val space = Regex("[ \t\r]+")

/** The whole numbers on a line, or null if a word isn't one from -LIMIT to LIMIT. */
fun numbers(line: String): List<Long>? {
    val out = mutableListOf<Long>()
    for (word in line.split(space)) {
        if (word.isEmpty()) continue
        if (!wholeNumber.matches(word)) return null
        val n = word.toLong()
        if (abs(n) > LIMIT) return null
        out.add(n)
    }
    return out
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    if (lines.last().isEmpty()) {
        lines.removeLast() // the input ended with a newline, or was empty
    }

    val size = lines.firstOrNull()?.let(::numbers)
    if (size == null || size.size != 2) {
        System.err.println("grid: line 1: expected ROWS COLUMNS")
        exitProcess(1)
    }
    val (rows, cols) = size
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        System.err.println("grid: line 1: expected 1 to $MAX_CELLS cells")
        exitProcess(1)
    }

    // sums[r * width + c] is the sum of the cells above row r and left of column c,
    // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    // special case at the edge. One flat array, row after row, is a two-dimensional
    // array: the cell in row r and column c is r * width + c from the start. A
    // LongArray holds the numbers themselves side by side, where a List<Long> holds a
    // reference to an object for each.
    val width = (cols + 1).toInt()
    val sums = LongArray((rows.toInt() + 1) * width)
    for (r in 0 until rows.toInt()) {
        val cells = lines.getOrNull(r + 1)?.let(::numbers)
        if (cells == null || cells.size.toLong() != cols) {
            val plural = if (cols == 1L) "" else "s"
            System.err.println("grid: line ${r + 2}: expected $cols whole number$plural")
            exitProcess(1)
        }
        val above = r * width
        val here = (r + 1) * width
        for (c in 0 until width - 1) {
            sums[here + c + 1] = cells[c] + sums[above + c + 1] + sums[here + c] - sums[above + c]
        }
    }
    val out = StringBuilder("grid: $rows rows, $cols columns\n")

    var status = 0
    for (number in rows.toInt() + 2..lines.size) {
        val line = lines[number - 1]
        if (line.isBlank()) continue
        val corners = numbers(line)?.takeIf { it.size == 4 } ?: listOf(0L, 0L, 0L, 0L)
        val (r1, c1, r2, c2) = corners.map { it.toInt() }
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            System.err.println(
                "grid: line $number: expected ROW COLUMN ROW COLUMN, the top left and " +
                    "bottom right corners of a rectangle in the grid"
            )
            status = 1
            continue
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        val total =
            sums[r2 * width + c2] - sums[(r1 - 1) * width + c2] - sums[r2 * width + c1 - 1] +
                sums[(r1 - 1) * width + c1 - 1]
        out.append("rows $r1 to $r2, columns $c1 to $c2: $total\n")
    }
    print(out)
    exitProcess(status)
}
