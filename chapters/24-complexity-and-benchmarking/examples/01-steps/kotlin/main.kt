// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import kotlin.system.exitProcess

const val MAX_N = 100_000 // insertion sort takes 2.5 billion comparisons at this size

/** n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2. */
fun numbers(n: Int): LongArray {
    var state = 1L
    return LongArray(n) {
        state = state * 48271 % 2147483647
        state
    }
}

fun linearSearch(a: LongArray, target: Long): Long {
    var steps = 0L
    for (x in a) {
        steps++
        if (x == target) break
    }
    return steps
}

/** a must be sorted. Finds where target would go, halving the range each step. */
fun binarySearch(a: LongArray, target: Long): Long {
    var steps = 0L
    var lo = 0
    var hi = a.size
    while (lo < hi) {
        val mid = (lo + hi) / 2
        steps++
        if (a[mid] < target) lo = mid + 1 else hi = mid
    }
    return steps
}

/** Sorts a in place. Each number moves left past every larger one before it. */
fun insertionSort(a: LongArray): Long {
    var steps = 0L
    for (i in 1 until a.size) {
        val key = a[i]
        var j = i
        while (j > 0) {
            steps++
            if (a[j - 1] <= key) break
            a[j] = a[j - 1]
            j--
        }
        a[j] = key
    }
    return steps
}

/** Sorts a in place: sorts each half, then merges the halves. */
fun mergeSort(a: LongArray): Long {
    if (a.size < 2) return 0
    val mid = a.size / 2
    val left = a.copyOfRange(0, mid)
    val right = a.copyOfRange(mid, a.size)
    var steps = mergeSort(left) + mergeSort(right)
    var i = 0
    var j = 0
    while (i < left.size && j < right.size) {
        steps++
        a[i + j] = if (left[i] <= right[j]) left[i++] else right[j++]
    }
    while (i < left.size) a[i + j] = left[i++]
    while (j < right.size) a[i + j] = right[j++]
    return steps
}

/**
 * now / before, to two decimal places, rounded half up in whole numbers, so that every language
 * prints the same: 9 / 8 is 1.13, where a Double would give 1.12.
 */
fun ratio(now: Long, before: Long): String {
    val hundredths = (200 * now + before) / (2 * before)
    return "x${hundredths / 100}.${(hundredths % 100).toString().padStart(2, '0')}"
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var previous: LongArray? = null
    var status = 0
    val names = listOf("linear", "binary", "insertion", "merge")
    for ((index, text) in lines.withIndex()) {
        val line = text.removeSuffix("\r")
        if (line.isEmpty()) continue
        // Not toInt(), which takes "+5" and "٣".
        val n = if (line.length <= 6 && line.all { it in '0'..'9' }) line.toInt() else 0
        if (n < 2 || n > MAX_N) {
            System.err.println("steps: line ${index + 1}: not a size from 2 to $MAX_N")
            status = 1
            continue
        }
        val a = numbers(n)
        val ordered = a.sortedArray()
        val counts =
            longArrayOf(
                linearSearch(a, 0), // 0 is never one of the numbers
                binarySearch(ordered, 1L shl 31), // larger than them all
                insertionSort(a.copyOf()),
                mergeSort(a.copyOf()),
            )
        val before = previous
        val parts =
            counts.mapIndexed { i, count ->
                if (before == null) "${names[i]} $count"
                else "${names[i]} $count (${ratio(count, before[i])})"
            }
        println("n=$n: ${parts.joinToString(", ")}")
        previous = counts
    }
    exitProcess(status)
}
