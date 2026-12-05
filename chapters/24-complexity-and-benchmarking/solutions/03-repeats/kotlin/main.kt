// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
import kotlin.system.exitProcess

const val MOST_VALUES = 1_000_000L
const val MODULUS = 2_147_483_647L // 2^31 - 1, a prime

// The values that a Park-Miller generator makes from seed, each modulo m. The state
// needs a Long, as state * 48271 can be as large as about 1.04e14, but the values are
// below 2^31 - 1, so an IntArray holds them.
fun stream(n: Int, m: Long, seed: Long): IntArray {
    var state = seed
    return IntArray(n) {
        state = state * 48271 % MODULUS
        (state % m).toInt()
    }
}

// Where the first of the longest runs with no repeat starts and ends, counting from 0.
// Each value moves the end of a run on by one, and the start past the last time that
// value came, if that's in the run, so it takes one step for each value.
fun longestRun(values: IntArray): Pair<Int, Int> {
    val last = HashMap<Int, Int>()
    var start = 0
    var best = 0 to 0
    for ((end, value) in values.withIndex()) {
        // put gives back the place the value had before, if it had one.
        val before = last.put(value, end) ?: -1
        if (before >= start) start = before + 1
        if (end - start > best.second - best.first) best = start to end
    }
    return best
}

// The fewest and the most different values in w values in a row. As the window moves
// on by one, one value comes in and one goes out, so it keeps a count of each.
fun windows(values: IntArray, w: Int): Pair<Int, Int> {
    val counts = HashMap<Int, Int>()
    var different = 0
    var fewest = w
    var most = 0
    for ((i, value) in values.withIndex()) {
        if (counts.merge(value, 1, Int::plus) == 1) different++
        if (i >= w && counts.merge(values[i - w], -1, Int::plus) == 0) different--
        if (i >= w - 1) {
            fewest = minOf(fewest, different)
            most = maxOf(most, different)
        }
    }
    return fewest to most
}

fun report(n: Long, m: Long, w: Long, seed: Long): String {
    val values = stream(n.toInt(), m, seed)
    val (start, end) = longestRun(values)
    val counts = HashMap<Int, Int>()
    for (value in values) counts.merge(value, 1, Int::plus)
    // The most times, and then the smallest value.
    val (common, times) =
        counts.entries.maxWith(compareBy({ it.value }, { -it.key })).let { it.key to it.value }
    val (fewest, most) = windows(values, w.toInt())
    return """
        |n=$n m=$m w=$w seed=$seed
        |  repeats: ${n - counts.size}
        |  longest run with no repeat: ${end - start + 1}, from ${start + 1} to ${end + 1}
        |  most common value: $common, $times ${if (times == 1) "time" else "times"}
        |  different values in a window: $fewest to $most
        """
        .trimMargin()
}

val DIGITS = Regex("[0-9]{1,10}")

// The field as a whole number, or -1. Not toLong(), which takes "+5" and "٣".
fun whole(field: String): Long = if (DIGITS.matches(field)) field.toLong() else -1

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var status = 0
    val out = StringBuilder()
    for ((index, text) in lines.withIndex()) {
        // Spaces and tabs only. Kotlin's isWhitespace() is true for U+00A0, a no-break
        // space, though Regex("\\s") matches only ASCII's.
        val fields = text.removeSuffix("\r").split(' ', '\t').filter { it.isNotEmpty() }
        if (fields.isEmpty()) continue
        val (n, m, w, seed) = if (fields.size == 4) fields.map(::whole) else List(4) { -1L }
        if (n in 1..MOST_VALUES && m in 1..MODULUS && w in 1..n && seed in 1..<MODULUS) {
            out.appendLine(report(n, m, w, seed))
        } else {
            System.err.println("repeats: line ${index + 1}: expected N M W SEED")
            status = 1
        }
    }
    print(out)
    exitProcess(status)
}
