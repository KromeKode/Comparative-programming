// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
//
// Java's Foreign Function and Memory API, java.lang.foreign, calls C with no C code and
// no library. It was a preview in Java 21, and final from Java 22, which renamed a few of
// its methods; this program uses only those that kept their names.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import java.lang.invoke.MethodHandles
import java.lang.invoke.MethodType
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()

// The C library that the JVM is linked to.
val libc = linker.defaultLookup()

// A downcall handle calls a C function. Its FunctionDescriptor gives the C types, as
// layouts: JAVA_LONG for a 64-bit long, JAVA_INT for an int, and ADDRESS for a pointer.
fun function(
    name: String,
    descriptor: FunctionDescriptor,
    vararg options: Linker.Option,
): MethodHandle = linker.downcallHandle(libc.find(name).orElseThrow(), descriptor, *options)

// The JVM runs C code of its own between calls, which sets errno, so it can copy errno
// just after a call into memory that the caller passes as an extra first argument.
val captureErrno: Linker.Option = Linker.Option.captureCallState("errno")
val callState = Linker.Option.captureStateLayout()
val errnoOffset = callState.byteOffset(MemoryLayout.PathElement.groupElement("errno"))
val strtol =
    function("strtol", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS, JAVA_INT), captureErrno)
val qsort = function("qsort", FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS))

// It can't set errno to 0 before a call, though, which strtol needs, so that's done
// through the address of errno, from the C library's function for it.
val errnoLocation =
    function(
        if (System.getProperty("os.name") == "Mac OS X") "__error" else "__errno_location",
        FunctionDescriptor.of(ADDRESS.withTargetLayout(JAVA_INT)),
    )
const val ERANGE = 34 // the same on Linux and macOS

// A C function pointer that calls compare, an upcall stub, is made from a MethodHandle,
// which needs a static method: one in an object, marked @JvmStatic. Its arguments are
// pointers to longs, whose target layout lets compare read them.
object Callbacks {
    @JvmStatic
    fun compare(a: MemorySegment, b: MemorySegment): Int =
        a.get(JAVA_LONG, 0).compareTo(b.get(JAVA_LONG, 0))

    val pointerToLong = ADDRESS.withTargetLayout(JAVA_LONG)
    val compareDescriptor: FunctionDescriptor =
        FunctionDescriptor.of(JAVA_INT, pointerToLong, pointerToLong)
    val compareHandle: MethodHandle =
        MethodHandles.lookup()
            .findStatic(
                Callbacks::class.java,
                "compare",
                MethodType.methodType(
                    Int::class.java,
                    MemorySegment::class.java,
                    MemorySegment::class.java,
                ),
            )
}

class ParseError(message: String) : Exception(message)

fun parse(line: ByteArray, arena: Arena): Long {
    // C's memory, from the arena, with a '\0' after the bytes. A '\0' in the line stops
    // strtol early, so the length that strtol used is checked against the line's.
    val text = arena.allocate(line.size + 1L)
    MemorySegment.copy(line, 0, text, JAVA_BYTE, 0, line.size)
    text.set(JAVA_BYTE, line.size.toLong(), 0)
    val end = arena.allocate(ADDRESS)
    val state = arena.allocate(callState)
    (errnoLocation.invoke() as MemorySegment).set(JAVA_INT, 0, 0)
    val value = strtol.invoke(state, text, end, 10) as Long
    val used = end.get(ADDRESS, 0).address() - text.address()
    if (used == 0L || used != line.size.toLong()) throw ParseError("not a whole number")
    if (state.get(JAVA_INT, errnoOffset) == ERANGE) throw ParseError("out of range")
    return value
}

fun main() {
    val numbers = mutableListOf<Long>()
    var status = 0
    // Bytes, not text, since a C string is bytes.
    val input = System.`in`.readBytes()
    // An arena frees all the memory allocated from it when it's closed, at the end of use.
    Arena.ofConfined().use { arena ->
        var start = 0
        var number = 0
        while (start < input.size) {
            var end = input.indexOf('\n'.code.toByte(), start)
            if (end == -1) end = input.size
            number++
            var line = input.copyOfRange(start, end)
            start = end + 1
            if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
            if (line.isEmpty()) continue
            try {
                numbers.add(parse(line, arena))
            } catch (problem: ParseError) {
                System.err.println("sortnums: line $number: ${problem.message}")
                status = 1
            }
        }
        // An array of C longs, which qsort sorts in place. The stub lasts as long as the
        // arena, and C mustn't call it after that.
        val array = arena.allocate(MemoryLayout.sequenceLayout(numbers.size.toLong(), JAVA_LONG))
        numbers.forEachIndexed { i, value -> array.setAtIndex(JAVA_LONG, i.toLong(), value) }
        val compare = linker.upcallStub(Callbacks.compareHandle, Callbacks.compareDescriptor, arena)
        qsort.invoke(array, numbers.size.toLong(), JAVA_LONG.byteSize(), compare)
        val out = StringBuilder()
        for (i in numbers.indices) out.append(array.getAtIndex(JAVA_LONG, i.toLong())).append('\n')
        print(out)
    }
    exitProcess(status)
}

// ByteArray has no indexOf that starts from an index.
fun ByteArray.indexOf(byte: Byte, from: Int): Int {
    for (i in from until size) if (this[i] == byte) return i
    return -1
}
