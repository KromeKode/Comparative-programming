// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.StructLayout
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()

// mapLibraryName gives libtally.so on Linux and libtally.dylib on macOS, and dlopen looks
// for it in the folders that LD_LIBRARY_PATH (DYLD_LIBRARY_PATH on macOS) lists. The
// global arena keeps the library loaded for as long as the program runs.
val tallyLib: SymbolLookup =
    SymbolLookup.libraryLookup(System.mapLibraryName("tally"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(tallyLib.find(name).orElseThrow(), descriptor)

// The struct's layout, written out field by field, with C's padding too: 4 bytes after
// length, so that count starts at a multiple of 8. The layout checks that each field is
// aligned, and throws if the padding is missing.
val TALLY_ENTRY: StructLayout =
    MemoryLayout.structLayout(
        ADDRESS.withName("word"),
        JAVA_INT.withName("length"),
        MemoryLayout.paddingLayout(4),
        JAVA_LONG.withName("count"),
    )

fun offsetOf(field: String) = TALLY_ENTRY.byteOffset(MemoryLayout.PathElement.groupElement(field))

val WORD = offsetOf("word")
val LENGTH = offsetOf("length")
val COUNT = offsetOf("count")

// size_t is 64 bits on 64-bit Linux and macOS, and uint64_t is unsigned, which Java's
// long isn't: a count past 2^63 would come out negative.
val tallyNew = function("tally_new", FunctionDescriptor.of(ADDRESS))
val tallyFree = function("tally_free", FunctionDescriptor.ofVoid(ADDRESS))
val tallyAdd =
    function("tally_add", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS))
val tallyTotal = function("tally_total", FunctionDescriptor.of(JAVA_LONG, ADDRESS))
val tallyDistinct = function("tally_distinct", FunctionDescriptor.of(JAVA_LONG, ADDRESS))
val tallyTop = function("tally_top", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG))
val tallyError = function("tally_error", FunctionDescriptor.of(ADDRESS, JAVA_INT))

const val TALLY_OK = 0
const val TALLY_NO_MEMORY = 2

// A pointer that C returns is a segment of length 0, since the JVM can't know what's
// there; reinterpret says how much may be read. These read a C string.
fun MemorySegment.cString(length: Long): String =
    String(reinterpret(length).toArray(JAVA_BYTE), Charsets.UTF_8)

fun MemorySegment.cString(): String {
    val all = reinterpret(Long.MAX_VALUE)
    var length = 0L
    while (all.get(JAVA_BYTE, length) != 0.toByte()) length++
    return cString(length)
}

class TallyError(code: Int, val offset: Long) :
    Exception((tallyError.invoke(code) as MemorySegment).cString())

// Owns a C Tally, which close frees: AutoCloseable, so that use calls it.
class WordCount : AutoCloseable {
    private val tally = tallyNew.invoke() as MemorySegment

    init {
        if (tally == MemorySegment.NULL) throw OutOfMemoryError("tally")
    }

    override fun close() = tallyFree.invoke(tally) as Unit

    fun add(text: ByteArray) {
        // Java's memory can move, so the bytes are copied into C's memory for the call.
        Arena.ofConfined().use { arena ->
            val copy = arena.allocate(text.size.toLong().coerceAtLeast(1))
            MemorySegment.copy(text, 0, copy, JAVA_BYTE, 0, text.size)
            val offset = arena.allocate(JAVA_LONG)
            val code = tallyAdd.invoke(tally, copy, text.size.toLong(), offset) as Int
            if (code == TALLY_NO_MEMORY) throw OutOfMemoryError("tally")
            if (code != TALLY_OK) throw TallyError(code, offset.get(JAVA_LONG, 0))
        }
    }

    val total: Long
        get() = tallyTotal.invoke(tally) as Long

    val distinct: Long
        get() = tallyDistinct.invoke(tally) as Long

    // The words are copied into Java strings, so they outlive the Tally.
    fun top(capacity: Int): List<Pair<String, Long>> =
        Arena.ofConfined().use { arena ->
            val entries =
                arena.allocate(MemoryLayout.sequenceLayout(capacity.toLong(), TALLY_ENTRY))
            val n = tallyTop.invoke(tally, entries, capacity.toLong()) as Long
            (0 until n).map { i ->
                val entry = entries.asSlice(i * TALLY_ENTRY.byteSize(), TALLY_ENTRY)
                val word = entry.get(ADDRESS, WORD).cString(entry.get(JAVA_INT, LENGTH).toLong())
                word to entry.get(JAVA_LONG, COUNT)
            }
        }
}

fun main() {
    var status = 0
    // Bytes, since tally checks the UTF-8 itself.
    val input = System.`in`.readBytes()
    WordCount().use { words ->
        var start = 0
        var number = 0
        while (start < input.size) {
            val end =
                (start until input.size).firstOrNull { input[it] == '\n'.code.toByte() }
                    ?: input.size
            number++
            try {
                words.add(input.copyOfRange(start, end))
            } catch (error: TallyError) {
                System.err.println(
                    "tally: line $number, byte ${error.offset + 1}: ${error.message}"
                )
                status = 1
            }
            start = end + 1
        }
        val out = StringBuilder("words: ${words.total}, different: ${words.distinct}\n")
        for ((word, count) in words.top(10)) out.append("$count $word\n")
        print(out)
    }
    exitProcess(status)
}
