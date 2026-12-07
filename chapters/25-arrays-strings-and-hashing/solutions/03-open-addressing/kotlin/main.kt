// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
import java.nio.charset.CharacterCodingException
import kotlin.system.exitProcess

const val FIRST_CAPACITY = 8
const val EXPECTED = "expected set KEY VALUE, get KEY, del KEY, stats, or dump"

// A slot is null when it's empty, or one of these.
sealed interface Slot

class Entry(val key: String, var value: String) : Slot

data object Tombstone : Slot // what a deleted key leaves in its slot

// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. A Byte is signed,
// from -128 to 127, and b.toInt() and 0xFF gives it from 0 to 255. UInt arithmetic wraps
// around at 2^32.
fun fnv1a(key: String): UInt {
    var h = 2166136261u
    for (b in key.encodeToByteArray()) {
        h = (h xor (b.toInt() and 0xFF).toUInt()) * 16777619u
    }
    return h
}

class Table {
    var slots = arrayOfNulls<Slot>(FIRST_CAPACITY)
    var size = 0 // how many keys are set
    var tombstones = 0

    // The slot to look in first. The capacity is a power of two, so the hash's low bits
    // pick it.
    fun start(key: String): Int = (fnv1a(key) and (slots.size - 1).toUInt()).toInt()

    // Looks at the slots from the key's start, one after another, around to slot 0
    // after the last, until the key or an empty slot. Returns where it stopped, and the
    // first tombstone on the way, if there was one.
    fun find(key: String): Pair<Int, Int?> {
        val mask = slots.size - 1
        var s = start(key)
        var first: Int? = null
        while (true) {
            when (val slot = slots[s]) {
                null -> return Pair(s, first)
                Tombstone -> first = first ?: s
                is Entry -> if (slot.key == key) return Pair(s, first)
            }
            s = (s + 1) and mask
        }
    }

    fun get(key: String): String? = (slots[find(key).first] as? Entry)?.value

    fun set(key: String, value: String) {
        val (s, first) = find(key)
        val slot = slots[s]
        if (slot is Entry) {
            slot.value = value // the key is set: change its value where it is
            return
        }
        size++
        if (first != null) {
            // Take the first tombstone on the way.
            slots[first] = Entry(key, value)
            tombstones--
            return
        }
        slots[s] = Entry(key, value)
        // Tombstones count: a table full of them has no empty slot to stop a search.
        val capacity = slots.size
        if ((size + tombstones) * 4 > capacity * 3) {
            rebuild(if (size * 2 > capacity) capacity * 2 else capacity)
        }
    }

    // Puts every key in a new array of slots, in the order of the old slots, and leaves
    // the tombstones behind.
    fun rebuild(capacity: Int) {
        val old = slots
        slots = arrayOfNulls(capacity)
        tombstones = 0
        for (slot in old.filterIsInstance<Entry>()) {
            var s = start(slot.key)
            while (slots[s] != null) {
                s = (s + 1) and (capacity - 1)
            }
            slots[s] = slot
        }
    }

    fun delete(key: String): Boolean {
        val (s, _) = find(key)
        if (slots[s] == null) {
            return false
        }
        slots[s] = Tombstone // an empty slot would cut off the keys after it
        size--
        tombstones++
        return true
    }

    // How many slots a get looks at for the key furthest from its start.
    fun longestProbe(): Int {
        val mask = slots.size - 1
        return slots.withIndex().maxOf { (s, slot) ->
            if (slot is Entry) ((s - start(slot.key)) and mask) + 1 else 0
        }
    }
}

fun main() {
    val text =
        try {
            System.`in`.readBytes().decodeToString(throwOnInvalidSequence = true)
        } catch (_: CharacterCodingException) {
            System.err.println("table: the input isn't valid UTF-8")
            exitProcess(1)
        }
    val lines = text.split("\n").toMutableList()
    if (lines.last().isEmpty()) {
        lines.removeLast() // the input ended with a newline, or was empty
    }
    val table = Table()
    val out = StringBuilder()
    var status = 0
    for ((i, line) in lines.withIndex()) {
        val words = line.removeSuffix("\r").split(' ', '\t').filter { it.isNotEmpty() }
        when {
            words.isEmpty() -> {} // a blank line
            words.size == 3 && words[0] == "set" -> table.set(words[1], words[2])
            words.size == 2 && words[0] == "get" -> {
                val value = table.get(words[1])
                out.append(
                    if (value == null) "${words[1]} is not set\n" else "${words[1]} = $value\n"
                )
            }
            words.size == 2 && words[0] == "del" ->
                if (!table.delete(words[1])) {
                    out.append("${words[1]} is not set\n")
                }
            words.size == 1 && words[0] == "stats" ->
                out.append(
                    "size ${table.size}, capacity ${table.slots.size}, " +
                        "tombstones ${table.tombstones}, longest probe ${table.longestProbe()}\n"
                )
            words.size == 1 && words[0] == "dump" ->
                for ((s, slot) in table.slots.withIndex()) {
                    when (slot) {
                        is Entry -> out.append("$s: ${slot.key} = ${slot.value}\n")
                        Tombstone -> out.append("$s: (tombstone)\n")
                        null -> {}
                    }
                }
            else -> {
                System.err.println("table: line ${i + 1}: $EXPECTED")
                status = 1
            }
        }
    }
    print(out)
    exitProcess(status)
}
