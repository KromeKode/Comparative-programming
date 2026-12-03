// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and with buildString, which appends to a StringBuilder. It prints the
// length on stdout, and how long each way took on stderr. Each way runs once: a run that
// takes milliseconds is far above the clock's resolution, and doubling n shows the
// growth.
import java.util.Locale
import kotlin.system.exitProcess

const val MAX_N = 1_000_000

// A String can't change, so s += piece makes a new one, with a copy of all of s.
fun byAdding(n: Int): String {
    var s = ""
    for (i in 0 until n) s += "$i,"
    return s
}

// A StringBuilder grows its array as it needs to, and toString() copies it once.
fun byBuilding(n: Int): String = buildString { for (i in 0 until n) append(i).append(',') }

// What build(n) gives, and how long it took, in milliseconds. System.nanoTime() never
// goes back, unlike currentTimeMillis().
fun timed(build: (Int) -> String, n: Int): Pair<String, Double> {
    val start = System.nanoTime()
    val text = build(n)
    return text to (System.nanoTime() - start) / 1e6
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
            System.err.println("strings: line ${index + 1}: not a size from 1 to $MAX_N")
            status = 1
            continue
        }
        val (added, addingMs) = timed(::byAdding, n)
        val (built, buildingMs) = timed(::byBuilding, n)
        check(added == built) { "n=$n: the two ways differ" }
        println("n=$n: ${added.length} characters, the same both ways")
        // Locale.ROOT, so that the decimal point is a point wherever the program runs.
        System.err.println(
            "n=$n: adding %.1f ms, building %.1f ms".format(Locale.ROOT, addingMs, buildingMs)
        )
    }
    exitProcess(status)
}
