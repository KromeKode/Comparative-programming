// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
import kotlin.system.exitProcess

const val MAX = 1_000_000L
val POLICIES = listOf("c++", "rust", "java", "python", "v8")

// The capacity that a full list of this capacity grows to when one more is pushed.
fun grown(policy: String, k: Long, capacity: Long): Long {
    val needed = capacity + 1
    return when (policy) {
        "c++" -> maxOf(2 * capacity, 1) // libstdc++'s std::vector
        "rust" -> maxOf(2 * capacity, 4) // Vec, of items of 8 bytes
        "java" -> if (capacity > 0) capacity + capacity / 2 else 10 // ArrayList, made empty
        "python" -> (needed + (needed shr 3) + 6) and 3L.inv() // list
        "v8" -> needed + (needed shr 1) + 16 // JavaScript's arrays, in V8
        else -> capacity + k // add
    }
}

// The field as a whole number from 1 to MAX, or 0. Not toLong(), which takes "+5" and
// "٣".
fun whole(field: String): Long {
    if (field.length > 7 || !field.all { it in '0'..'9' }) return 0
    val n = field.toLong()
    return if (n <= MAX) n else 0
}

// The line for one policy and n, or throws an IllegalArgumentException with what's wrong.
fun describe(fields: List<String>): String {
    val shape = "expected POLICY N, or add K N"
    var k = 0L
    var name = fields[0]
    if (fields[0] == "add") {
        require(fields.size == 3) { shape }
        k = whole(fields[1])
        require(k > 0) { "K must be a whole number from 1 to $MAX" }
        name = "add $k"
    } else {
        require(fields.size == 2) { shape }
        require(fields[0] in POLICIES) { "unknown policy \"${fields[0]}\"" }
    }
    val n = whole(fields.last())
    require(n > 0) { "N must be a whole number from 1 to $MAX" }

    // It grows when a push finds it full, and then copies everything it holds.
    var capacity = 0L
    var growths = 0L
    var copies = 0L
    var most = 0L
    while (capacity < n) {
        copies += capacity
        most = capacity
        growths++
        capacity = grown(fields[0], k, capacity)
    }
    val hundredths = (200 * copies + n) / (2 * n) // copies / n, rounded half up
    val cents = (hundredths % 100).toString().padStart(2, '0')
    return "$name $n: $growths ${if (growths == 1L) "growth" else "growths"}, " +
        "$copies ${if (copies == 1L) "copy" else "copies"} " +
        "(${hundredths / 100}.$cents per item, at most $most in one push), " +
        "${capacity - n} unused"
}

fun main() {
    val lines = System.`in`.bufferedReader().readText().split("\n").toMutableList()
    // The last is empty when the input ended with a newline, or was empty.
    if (lines.last() == "") lines.removeLast()
    var status = 0
    for ((index, text) in lines.withIndex()) {
        // Spaces and tabs only. Kotlin's isWhitespace() is true for U+00A0, a no-break
        // space, though Regex("\\s") matches only ASCII's.
        val fields = text.removeSuffix("\r").split(' ', '\t').filter { it.isNotEmpty() }
        if (fields.isEmpty()) continue
        try {
            println(describe(fields))
        } catch (err: IllegalArgumentException) {
            System.err.println("grow: line ${index + 1}: ${err.message}")
            status = 1
        }
    }
    exitProcess(status)
}
