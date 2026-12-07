// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
const val FIRST_BUCKETS = 8
const val SHOWN = 5

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A String is
// UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. A UInt
// keeps the low 32 bits of the product. A Byte is from -128 to 127, and b.toUInt()
// would copy its sign bit into the 24 bits above it, so the byte goes through UByte
// first.
fun fnv1a(key: String): UInt {
    var h = 2166136261u
    for (b in key.toByteArray()) {
        h = (h xor b.toUByte().toUInt()) * 16777619u
    }
    return h
}

// A poor hash: words with the same letters, in any order, add up the same.
fun byteSum(key: String): UInt = key.toByteArray().sumOf { it.toUByte().toUInt() }

class Entry(val key: String, val first: Int) { // first: where it appeared, to break ties
    var count = 1
}

// A hash table that counts keys. Each bucket is a list of the entries whose hash picks
// it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable(val hash: (String) -> UInt) {
    var buckets = List(FIRST_BUCKETS) { mutableListOf<Entry>() }
    var size = 0

    // The number of buckets is a power of two, so the hash's low bits pick one:
    // h & (n - 1) is h % n, without a division.
    fun bucket(key: String) = buckets[(hash(key) and (buckets.size - 1).toUInt()).toInt()]

    fun add(key: String, position: Int) {
        val chain = bucket(key)
        val entry = chain.find { it.key == key }
        if (entry != null) {
            entry.count++
            return
        }
        chain.add(Entry(key, position))
        size++
        if (size > buckets.size) grow()
    }

    // Every key's bucket depends on how many buckets there are, so every entry moves.
    // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
    // on average, as with a growing list.
    fun grow() {
        val old = buckets
        buckets = List(2 * old.size) { mutableListOf<Entry>() }
        for (entry in old.flatten()) bucket(entry.key).add(entry)
    }

    fun report(name: String): String {
        val used = buckets.count { it.isNotEmpty() }
        val longest = buckets.maxOf { it.size }
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        val steps = buckets.sumOf { it.size * (it.size + 1) / 2 }
        return "$name: ${buckets.size} buckets, $used in use, longest chain $longest, " +
            "$steps ${if (steps == 1) "step" else "steps"} to find every word"
    }
}

fun main() {
    // The input is UTF-8, and the tables hash the bytes of each word.
    val text = System.`in`.readBytes().toString(Charsets.UTF_8)
    val words = text.split(Regex("[ \t\r\n]+")).filter { it.isNotEmpty() }
    val good = ChainedTable(::fnv1a)
    val poor = ChainedTable(::byteSum)
    for ((position, word) in words.withIndex()) {
        good.add(word, position)
        poor.add(word, position)
    }

    val out = StringBuilder("words: ${words.size}, different: ${good.size}\n")
    // Most common first, and of words as common, the one that appeared first.
    val ranked =
        good.buckets
            .flatten()
            .sortedWith(compareByDescending<Entry> { it.count }.thenBy { it.first })
    if (ranked.isNotEmpty()) {
        val shown = ranked.take(SHOWN).joinToString(", ") { "${it.key} (${it.count})" }
        out.append("most common: $shown\n")
    }
    out.append(good.report("FNV-1a")).append("\n")
    out.append(poor.report("sum of bytes")).append("\n")
    print(out)
}
