// Times looking numbers up in a List and in a Set, for each n on a line of its input: n
// numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import java.util.Locale
import kotlin.system.exitProcess

const val MAX_N = 1_000_000
const val PROBES = 1000
const val WARM_UP_NS = 100_000_000L // runs first, so that the JIT compiles what's run most
const val SAMPLE_NS = 10_000_000L // each sample at least this, far above the resolution
const val SAMPLES = 7

/** n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2. */
fun numbers(n: Int): List<Long> {
    var state = 1L
    return List(n) {
        state = state * 48271 % 2147483647
        state
    }
}

/**
 * The median time of a batch, the spread of the samples as a fraction of it, and what every batch
 * found.
 */
data class Measured(val medianNs: Double, val spread: Double, val found: Int)

/**
 * Times run(), which does one batch of work and returns what it found, and checks what it found
 * each time. System.nanoTime() never goes back, unlike currentTimeMillis().
 */
fun measure(run: () -> Int): Measured {
    val expected = run()
    fun runOnce() {
        val got = run()
        check(got == expected) { "found $expected, then $got" }
    }
    var start = System.nanoTime()
    while (System.nanoTime() - start < WARM_UP_NS) runOnce()
    var reps = 1
    while (true) { // double the runs in a sample until it takes long enough
        start = System.nanoTime()
        repeat(reps) { runOnce() }
        if (System.nanoTime() - start >= SAMPLE_NS) break
        reps *= 2
    }
    val times =
        List(SAMPLES) {
                start = System.nanoTime()
                repeat(reps) { runOnce() }
                (System.nanoTime() - start).toDouble() / reps
            }
            .sorted()
    val median = times[SAMPLES / 2]
    return Measured(median, (times.last() - times.first()) / 2 / median, expected)
}

fun report(n: Int) {
    val items = numbers(n)
    val itemSet = items.toHashSet()
    // Every other one is in items, and the rest are larger than any of them.
    val wanted = List(PROBES) { i -> if (i % 2 == 0) items[i * 7919 % n] else (1L shl 31) + i }
    val inList = measure { wanted.count { it in items } }
    val inSet = measure { wanted.count { it in itemSet } }
    println("n=$n: list found ${inList.found}, set found ${inSet.found}")
    // Locale.ROOT, so that the decimal point is a point wherever the program runs.
    fun show(m: Measured) =
        "%.1f ns ±%.0f%%".format(Locale.ROOT, m.medianNs / PROBES, m.spread * 100)
    System.err.println("n=$n: list ${show(inList)}, set ${show(inSet)} per lookup")
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var status = 0
    for ((index, text) in lines.withIndex()) {
        val line = text.removeSuffix("\r")
        if (line.isEmpty()) continue
        // Not toInt(), which takes "+5" and "٣".
        val n = if (line.length <= 7 && line.all { it in '0'..'9' }) line.toInt() else 0
        if (n < 1 || n > MAX_N) {
            System.err.println("lookup: line ${index + 1}: not a size from 1 to $MAX_N")
            status = 1
            continue
        }
        report(n)
    }
    exitProcess(status)
}
