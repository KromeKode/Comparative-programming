// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
import java.nio.ByteBuffer
import java.nio.charset.CharacterCodingException
import java.nio.charset.CodingErrorAction
import kotlin.system.exitProcess

const val BASE = 0x110000L // one more than the largest code point
const val PRIME = 2147483647L // 2^31 - 1

// The rolling hashes of every window of a given length.
fun hashes(text: IntArray, length: Int): LongArray {
    var top = 1L
    var h = 0L
    for (k in 0 until length) {
        if (k > 0) {
            top = top * BASE % PRIME
        }
        h = (h * BASE + text[k]) % PRIME
    }
    val out = LongArray(text.size - length + 1)
    out[0] = h
    for (i in 1 until out.size) {
        // Roll the window one character right, as example 02 rolls it one byte.
        h = (h + PRIME - text[i - 1] * top % PRIME) % PRIME
        h = (h * BASE + text[i + length - 1]) % PRIME
        out[i] = h
    }
    return out
}

// Whether the windows of a length at i and j have the same characters, which equal
// hashes make likely but don't promise.
fun same(text: IntArray, length: Int, i: Int, j: Int): Boolean =
    (0 until length).all { text[i + it] == text[j + it] }

// Whether some passage of this length comes twice.
fun repeats(text: IntArray, length: Int): Boolean {
    val seen = HashMap<Long, MutableList<Int>>() // hash -> starts
    for ((i, h) in hashes(text, length).withIndex()) {
        val starts = seen.getOrPut(h) { mutableListOf() }
        if (starts.any { same(text, length, i, it) }) {
            return true
        }
        starts.add(i)
    }
    return false
}

// A passage: where it first starts, and how many times it comes.
class Passage(val first: Int) {
    var count = 1
}

// Of the passages of this length that come more than once, the one that comes first.
fun longest(text: IntArray, length: Int): Passage {
    val groups = HashMap<Long, MutableList<Passage>>() // hash -> the passages with it
    for ((i, h) in hashes(text, length).withIndex()) {
        val group = groups.getOrPut(h) { mutableListOf() }
        val passage = group.find { same(text, length, i, it.first) }
        if (passage != null) {
            passage.count++
        } else {
            group.add(Passage(i))
        }
    }
    return groups.values.flatten().filter { it.count > 1 }.minBy { it.first }
}

fun escape(passage: String): String = buildString {
    for (c in passage) {
        when (c) {
            '\\' -> append("\\\\")
            '"' -> append("\\\"")
            '\n' -> append("\\n")
            '\r' -> append("\\r")
            '\t' -> append("\\t")
            else -> append(c)
        }
    }
}

fun plural(n: Int, one: String, many: String) = if (n == 1) one else many

fun main() {
    // String(bytes) would turn bad bytes into U+FFFD without a word; a decoder told to
    // REPORT them throws instead.
    val decoder =
        Charsets.UTF_8.newDecoder()
            .onMalformedInput(CodingErrorAction.REPORT)
            .onUnmappableCharacter(CodingErrorAction.REPORT)
    var text =
        try {
            decoder.decode(ByteBuffer.wrap(System.`in`.readBytes())).toString()
        } catch (_: CharacterCodingException) {
            System.err.println("longest: the input isn't valid UTF-8")
            exitProcess(1)
        }
    // A \n or \r\n at the very end isn't part of the text.
    if (text.endsWith("\n")) {
        text = text.removeSuffix("\n").removeSuffix("\r")
    }
    // A String's length and [i] count UTF-16 code units, and codePoints goes by code
    // points.
    val chars = text.codePoints().toArray()
    val n = chars.size
    val out = StringBuilder("text: $n ${plural(n, "character", "characters")}\n")

    // If a passage of length L comes twice, so do its first L - 1 characters, so the
    // lengths that repeat are 0 to some best. A binary search finds the best with about
    // log2(n) tests, each a pass over the text.
    var low = 0 // a length that repeats
    var high = maxOf(n - 1, 0) // nothing longer than this can
    while (low < high) {
        val mid = (low + high + 1) / 2
        if (repeats(chars, mid)) {
            low = mid
        } else {
            high = mid - 1
        }
    }
    if (low == 0) {
        out.append("longest repeat: none\n")
    } else {
        val best = longest(chars, low)
        out.append("longest repeat: $low ${plural(low, "character", "characters")}, ")
        out.append("${best.count} times, first at ${best.first + 1}\n")
        out.append("\"${escape(String(chars, best.first, low))}\"\n")
    }
    print(out)
}
