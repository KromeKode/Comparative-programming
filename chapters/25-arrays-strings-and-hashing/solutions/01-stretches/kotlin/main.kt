// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
import kotlin.math.abs
import kotlin.system.exitProcess

const val MAX_DAYS = 1_000_000
const val LIMIT = 1_000_000_000L // the largest change, either way
const val TARGET_LIMIT = 1_000_000_000_000_000L // the largest target, either way
const val MODULUS = 2_147_483_647L // 2^31 - 1, for Park-Miller
val WHOLE = Regex("[ \t]*(-?[0-9]{1,10})[ \t]*")
val TARGET = Regex("[ \t]*(-?[0-9]{1,16})[ \t]*")
val RANDOM = Regex("[ \t]*random[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]*")
const val EXPECTED = "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD"
const val TOO_MANY = "more than 1000000 days"

// What the map keeps for each running total: how many days so far have had it, and
// the first and the last of them.
class Seen(val first: Int) {
    var count = 1L
    var last = first
}

// Adds the days that a line gives to days, and returns null, or the error.
fun addDays(line: String, days: MutableList<Long>): String? {
    WHOLE.matchEntire(line)?.let {
        val change = it.groupValues[1].toLong()
        if (abs(change) > LIMIT) return EXPECTED
        if (days.size == MAX_DAYS) return TOO_MANY
        days.add(change)
        return null
    }
    val m = RANDOM.matchEntire(line) ?: return EXPECTED
    val (n, start, spread) = m.destructured.toList().map { it.toLong() }
    if (n < 1 || n > MAX_DAYS || start < 1 || start >= MODULUS || spread > LIMIT) {
        return EXPECTED
    }
    if (days.size + n > MAX_DAYS) return TOO_MANY
    var seed = start
    repeat(n.toInt()) {
        seed = seed * 48271 % MODULUS
        days.add(seed % (2 * spread + 1) - spread)
    }
    return null
}

fun stretch(s: Pair<Int, Int>?): String =
    when {
        s == null -> "none"
        s.first == s.second -> "day ${s.first}, 1 day"
        else -> "days ${s.first} to ${s.second}, ${s.second - s.first + 1} days"
    }

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    if (lines.last().isEmpty()) {
        lines.removeLast() // the input ended with a newline, or was empty
    }
    val target =
        lines
            .firstOrNull()
            ?.removeSuffix("\r")
            ?.let { TARGET.matchEntire(it) }
            ?.groupValues
            ?.get(1)
            ?.toLong()
    if (target == null || abs(target) > TARGET_LIMIT) {
        System.err.println(
            "stretches: line 1: expected a net change from -1000000000000000 to 1000000000000000"
        )
        exitProcess(1)
    }
    val days = ArrayList<Long>()
    for (number in 2..lines.size) {
        val error = addDays(lines[number - 1].removeSuffix("\r"), days)
        if (error != null) {
            System.err.println("stretches: line $number: $error")
            exitProcess(1)
        }
    }

    // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
    // of the first j days. So a stretch that ends on day j and adds up to target starts
    // just after a day i whose total is total(j) - target. The map, keyed by total,
    // says how many days so far have had each total, and the first and the last of
    // them. Day 0, before the first, has a total of 0. A HashMap of Long keys boxes
    // each one in an object, which costs memory, but the JVM handles a million of them
    // easily.
    val seen = HashMap<Long, Seen>(2 * (days.size + 1))
    seen[0L] = Seen(0)
    var total = 0L
    var stretches = 0L
    var longest: Pair<Int, Int>? = null
    var shortest: Pair<Int, Int>? = null
    for (j in 1..days.size) {
        total += days[j - 1]
        val want = seen[total - target]
        if (want != null) {
            stretches += want.count
            // The longest that ends here starts after the first such day, and the
            // shortest after the last. Only a longer or shorter one replaces the one
            // found before, so of those as long, the first is kept.
            if (longest == null || j - want.first > longest.second - longest.first + 1) {
                longest = Pair(want.first + 1, j)
            }
            if (shortest == null || j - want.last < shortest.second - shortest.first + 1) {
                shortest = Pair(want.last + 1, j)
            }
        }
        val here = seen[total]
        if (here == null) {
            seen[total] = Seen(j)
        } else {
            here.count++
            here.last = j
        }
    }

    println("days: ${days.size}")
    println("stretches with a net change of $target: $stretches")
    println("longest: ${stretch(longest)}")
    println("shortest: ${stretch(shortest)}")
}
