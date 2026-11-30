import java.io.ByteArrayOutputStream
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()
val libc = linker.defaultLookup()

// struct tm, as glibc and macOS lay it out: nine ints, then two fields that POSIX
// doesn't name but both have, after 4 bytes of padding that put the long at a multiple
// of 8. gmtime_r writes all of it, so it must all be here.
val TM =
    MemoryLayout.structLayout(
        JAVA_INT.withName("tm_sec"),
        JAVA_INT.withName("tm_min"),
        JAVA_INT.withName("tm_hour"),
        JAVA_INT.withName("tm_mday"),
        JAVA_INT.withName("tm_mon"),
        JAVA_INT.withName("tm_year"),
        JAVA_INT.withName("tm_wday"),
        JAVA_INT.withName("tm_yday"),
        JAVA_INT.withName("tm_isdst"),
        MemoryLayout.paddingLayout(4),
        JAVA_LONG.withName("tm_gmtoff"),
        ADDRESS.withName("tm_zone"),
    )

// time_t is 64 bits on 64-bit Linux and macOS.
val gmtimeR =
    linker.downcallHandle(
        libc.find("gmtime_r").orElseThrow(),
        FunctionDescriptor.of(ADDRESS, ADDRESS, ADDRESS),
    )
val strftime =
    linker.downcallHandle(
        libc.find("strftime").orElseThrow(),
        FunctionDescriptor.of(JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS),
    )

class Problem(message: String) : Exception(message)

val NUMBER = Regex("-?[0-9]+")

fun formatTime(line: ByteArray): ByteArray {
    val space = line.indexOf(' '.code.toByte())
    val text = if (space == -1) "" else String(line, 0, space, Charsets.ISO_8859_1)
    // toLongOrNull gives null for a number that doesn't fit in 64 bits.
    val seconds = if (NUMBER.matches(text)) text.toLongOrNull() else null
    seconds ?: throw Problem("expected SECONDS FORMAT")
    Arena.ofConfined().use { arena ->
        val time = arena.allocate(JAVA_LONG)
        time.set(JAVA_LONG, 0, seconds)
        val tm = arena.allocate(TM)
        if (gmtimeR.invoke(time, tm) as MemorySegment == MemorySegment.NULL)
            throw Problem("out of range")
        // strftime returns 0 both when the result doesn't fit and when it's empty, so the
        // format gets an "x" in front, which makes it never empty, and the result loses it.
        val format = line.copyOfRange(space + 1, line.size)
        val marked = arena.allocate(format.size + 2L)
        marked.set(JAVA_BYTE, 0, 'x'.code.toByte())
        MemorySegment.copy(format, 0, marked, JAVA_BYTE, 1, format.size)
        marked.set(JAVA_BYTE, format.size + 1L, 0)
        var size = 64L
        while (true) {
            val buffer = arena.allocate(size)
            val n = strftime.invoke(buffer, size, marked, tm) as Long
            if (n > 0) return buffer.asSlice(1, n - 1).toArray(JAVA_BYTE)
            size *= 2
        }
    }
}

fun main() {
    val input = System.`in`.readBytes()
    val output = ByteArrayOutputStream()
    var status = 0
    var start = 0
    var number = 0
    while (start < input.size) {
        val end =
            (start until input.size).firstOrNull { input[it] == '\n'.code.toByte() } ?: input.size
        number++
        var line = input.copyOfRange(start, end)
        start = end + 1
        if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
        if (line.isEmpty()) continue
        try {
            output.write(formatTime(line))
            output.write('\n'.code)
        } catch (problem: Problem) {
            System.err.println("utctime: line $number: ${problem.message}")
            status = 1
        }
    }
    System.out.write(output.toByteArray())
    System.out.flush()
    exitProcess(status)
}
