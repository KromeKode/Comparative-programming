// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
const val BASE = 256L // one digit for each value a byte can have
const val PRIME = 2_147_483_647L // 2^31 - 1, so every product fits in a Long

class Counts {
    var naive = 0L // bytes compared by the naive search
    var windows = 0L // windows whose hash Rabin-Karp compared
    var hits = 0L // windows whose hash was the pattern's
    var falseHits = 0L // hits whose bytes weren't the pattern's
    var checked = 0L // bytes compared by Rabin-Karp, to check its hits
}

fun plural(n: Long, one: String, many: String) = "$n ${if (n == 1L) one else many}"

/** Byte i, from 0 to 255: a Byte is from -128 to 127 in Kotlin, as in Java. */
fun ByteArray.unsigned(i: Int): Long = (this[i].toInt() and 0xFF).toLong()

/** Where pattern starts in text, trying each place from the left. */
fun naive(text: ByteArray, pattern: ByteArray, counts: Counts): List<Int> {
    val found = mutableListOf<Int>()
    for (i in 0..text.size - pattern.size) {
        var j = 0
        while (j < pattern.size) {
            counts.naive++
            if (text[i + j] != pattern[j]) break
            j++
        }
        if (j == pattern.size) found.add(i)
    }
    return found
}

/** Where pattern starts in text, comparing hashes first. */
fun rabinKarp(text: ByteArray, pattern: ByteArray, counts: Counts): List<Int> {
    val m = pattern.size
    if (m > text.size) return emptyList()
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    var top = 1L
    var want = 0L
    var have = 0L
    for (k in 0 until m) {
        if (k > 0) top = top * BASE % PRIME
        want = (want * BASE + pattern.unsigned(k)) % PRIME
        have = (have * BASE + text.unsigned(k)) % PRIME
    }
    val found = mutableListOf<Int>()
    for (i in 0..text.size - m) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Kotlin's % keeps the sign
            // of the left side, as Java's does, but mod gives a remainder from 0 to
            // PRIME - 1.
            have =
                ((have - text.unsigned(i - 1) * top) * BASE + text.unsigned(i + m - 1)).mod(PRIME)
        }
        counts.windows++
        if (have != want) continue
        counts.hits++
        var j = 0
        while (j < m) {
            counts.checked++
            if (text[i + j] != pattern[j]) break
            j++
        }
        if (j == m) found.add(i) else counts.falseHits++
    }
    return found
}

/**
 * How many characters the first end bytes hold: a byte that doesn't start with the bits
 * 10 starts one.
 */
fun characters(bytes: ByteArray, end: Int = bytes.size): Long =
    (0 until end).count { bytes[it].toInt() and 0xC0 != 0x80 }.toLong()

/** The lines of the input, without their \n or \r\n. */
fun lines(input: ByteArray): List<ByteArray> {
    val out = mutableListOf<ByteArray>()
    var start = 0
    while (start < input.size) {
        var end = input.indexOf('\n'.code.toByte(), start)
        if (end == -1) end = input.size
        val last = if (end > start && input[end - 1] == '\r'.code.toByte()) end - 1 else end
        out.add(input.copyOfRange(start, last))
        start = end + 1
    }
    return out
}

/** The index of the first b in this at or after start, or -1. */
fun ByteArray.indexOf(b: Byte, start: Int): Int {
    for (i in start until size) {
        if (this[i] == b) return i
    }
    return -1
}

fun main() {
    val input = lines(System.`in`.readBytes())
    if (input.isEmpty() || input[0].isEmpty()) {
        System.err.println("search: line 1: expected a pattern to search for")
        kotlin.system.exitProcess(1)
    }
    val pattern = input[0]
    val out = StringBuilder()
    out.append("pattern: ${plural(pattern.size.toLong(), "byte", "bytes")}, ")
    out.append("${plural(characters(pattern), "character", "characters")}\n")

    val counts = Counts()
    var matches = 0L
    var linesWith = 0L
    for (number in 1 until input.size) {
        val line = input[number]
        val found = naive(line, pattern, counts)
        check(rabinKarp(line, pattern, counts) == found) {
            "line ${number + 1}: the two searches disagree"
        }
        if (found.isEmpty()) continue
        // The column of a match is one more than the characters before it.
        val columns = found.map { characters(line, it) + 1 }
        out.append("line $number: at ${columns.joinToString(", ")}\n")
        matches += found.size
        linesWith++
    }

    out.append("${plural(matches, "match", "matches")} on ${plural(linesWith, "line", "lines")}\n")
    out.append("naive: ${plural(counts.naive, "byte", "bytes")} compared\n")
    out.append("Rabin-Karp: ${plural(counts.windows, "window", "windows")}, ")
    out.append("${plural(counts.hits, "hash hit", "hash hits")} (${counts.falseHits} false), ")
    out.append("${plural(counts.checked, "byte", "bytes")} compared\n")
    print(out)
}
