// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
import java.io.File
import java.io.IOException
import java.util.Locale
import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.log10
import kotlin.math.pow
import kotlin.math.roundToLong
import kotlin.system.exitProcess

const val MOST_RUNS = 20
val UNITS = listOf("ns", "µs", "ms", "s")

// A problem with a file, which stops the program.
class Problem(message: String) : Exception(message)

val DIGITS = Regex("[0-9]+")

// Not toDouble() alone, which takes "1e3", "NaN", and "1d".
val NUMBER = Regex("[0-9]+(\\.[0-9]+)?")

// The ns/op of a result's fields after its name, or null if they aren't a result.
fun timePerOp(fields: List<String>): Double? {
    if (fields.size < 3 || fields.size % 2 == 0 || !DIGITS.matches(fields[0])) return null
    val pairs = fields.drop(1).chunked(2)
    if (!pairs.all { NUMBER.matches(it[0]) }) return null
    val times = pairs.filter { it[1] == "ns/op" }.map { it[0].toDouble() }
    return times.singleOrNull()?.takeIf { it > 0 }
}

// Each benchmark's times, in the order the file first has them, which a
// mutableMapOf() keeps.
fun read(path: String): Map<String, List<Double>> {
    val text =
        try {
            File(path).readText()
        } catch (err: IOException) {
            throw Problem("$path: can't read it")
        }
    val results = mutableMapOf<String, MutableList<Double>>()
    for ((index, line) in text.split("\n").withIndex()) {
        // Spaces and tabs only. Kotlin's isWhitespace() is true for U+00A0, a no-break
        // space.
        val fields = line.removeSuffix("\r").split(' ', '\t').filter { it.isNotEmpty() }
        // Go prints a name on its own before its result when it runs with -v.
        if (fields.size < 2 || !fields[0].startsWith("Benchmark")) continue
        val time =
            timePerOp(fields.drop(1)) ?: throw Problem("$path:${index + 1}: not a benchmark result")
        val name = fields[0].removePrefix("Benchmark")
        val times = results.getOrPut(name) { mutableListOf() }
        if (times.size == MOST_RUNS) {
            throw Problem("$path:${index + 1}: more than $MOST_RUNS results for $name")
        }
        times.add(time)
    }
    if (results.isEmpty()) throw Problem("$path: no benchmark results")
    return results
}

fun median(times: List<Double>): Double {
    val ordered = times.sorted()
    val middle = ordered.size / 2
    return if (ordered.size % 2 == 1) ordered[middle]
    else (ordered[middle - 1] + ordered[middle]) / 2
}

// ns to three significant digits, in the largest unit that it's at least 1 of.
fun duration(ns: Double): String {
    var exponent = floor(log10(ns)).toInt()
    // 100 to 999, or 1000 if it rounded up
    var digits = (ns / 10.0.pow(exponent - 2)).roundToLong()
    if (digits == 1000L) {
        digits = 100
        exponent++
    }
    val unit = Math.floorDiv(exponent, 3).coerceIn(0, UNITS.size - 1)
    val places = 3 * unit + 2 - exponent // after the "."
    if (places <= 0) return "${digits * 10.0.pow(-places).toLong()}${UNITS[unit]}"
    val text = digits.toString().padStart(places + 1, '0')
    return "${text.dropLast(places)}.${text.takeLast(places)}${UNITS[unit]}"
}

fun summary(times: List<Double>): String {
    val middle = median(times)
    val spread = maxOf(middle - times.min(), times.max() - middle) / middle * 100
    return "${duration(middle)} ± ${String.format(Locale.ROOT, "%.0f", spread)}%"
}

// The chance, as ways over all ways, of choosing older.size of all the times so that
// their ranks add up to at least as far from the middle as the older times' do.
fun chance(older: List<Double>, newer: List<Double>): Pair<Long, Long> {
    val together = (older + newer).sorted()
    val count = together.size
    // Each time's rank, doubled so that the mean of a tie's ranks is a whole number.
    val rank = mutableMapOf<Double, Int>()
    var index = 0
    while (index < count) {
        var last = index // ranks index + 1 to last
        while (last < count && together[last] == together[index]) last++
        rank[together[index]] = index + 1 + last
        index = last
    }
    val picks = older.size
    val middle = picks * (count + 1)
    val far = abs(older.sumOf { rank.getValue(it) } - middle)
    // ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
    val most = count * (count + 1)
    val ways = Array(picks + 1) { LongArray(most + 1) }
    ways[0][0] = 1
    for (time in together) {
        val step = rank.getValue(time)
        for (chosen in picks downTo 1) {
            val (below, row) = ways[chosen - 1] to ways[chosen]
            for (total in most downTo step) row[total] += below[total - step]
        }
    }
    val farEnough = ways[picks].withIndex().filter { abs(it.index - middle) >= far }
    return farEnough.sumOf { it.value } to ways[picks].sum()
}

// The delta and the p and n for a benchmark in both files.
fun compare(older: List<Double>, newer: List<Double>): Pair<String, String> {
    val (ways, all) = chance(older, newer)
    var delta = "~"
    if (20 * ways <= all) { // p <= 0.05
        val was = median(older)
        delta = String.format(Locale.ROOT, "%+.2f%%", (median(newer) - was) / was * 100)
    }
    val thousandths = (2000 * ways + all) / (2 * all) // p, rounded half up
    val p = "${thousandths / 1000}.${(thousandths % 1000).toString().padStart(3, '0')}"
    return delta to "(p=$p n=${older.size}+${newer.size})"
}

// length counts UTF-16 code units, and an emoji is two. codePointCount counts code
// points.
fun characters(text: String): Int = text.codePointCount(0, text.length)

fun main(args: Array<String>) {
    if (args.size != 2) {
        System.err.println("usage: benchcmp OLD NEW")
        exitProcess(2)
    }
    val (older, newer) =
        try {
            read(args[0]) to read(args[1])
        } catch (problem: Problem) {
            System.err.println("benchcmp: ${problem.message}")
            exitProcess(1)
        }

    val rows = mutableListOf(listOf("name", "old time/op", "new time/op", "delta", ""))
    for ((name, times) in older) {
        val same = newer[name]
        if (same != null) {
            val (delta, p) = compare(times, same)
            rows.add(listOf(name, summary(times), summary(same), delta, p))
        } else {
            rows.add(listOf(name, summary(times), "-", "", ""))
        }
    }
    for ((name, times) in newer) {
        if (name !in older) rows.add(listOf(name, "-", summary(times), "", ""))
    }
    val widths = (0..3).map { column -> rows.maxOf { characters(it[column]) + 2 } }
    for (row in rows) {
        // padEnd() pads to a number of code units.
        val line = buildString {
            for ((column, width) in widths.withIndex()) {
                append(row[column])
                append(" ".repeat(width - characters(row[column])))
            }
            append(row[4])
        }
        println(line.trimEnd(' '))
    }
}
