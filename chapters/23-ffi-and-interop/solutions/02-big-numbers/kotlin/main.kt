import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemorySegment
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()
val bigLib: SymbolLookup = SymbolLookup.libraryLookup(System.mapLibraryName("big"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(bigLib.find(name).orElseThrow(), descriptor)

val bigParse =
    function("big_parse", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS))
val bigFromU64 = function("big_from_u64", FunctionDescriptor.of(ADDRESS, JAVA_LONG))
val bigAdd = function("big_add", FunctionDescriptor.of(ADDRESS, ADDRESS, ADDRESS))
val bigMul = function("big_mul", FunctionDescriptor.of(ADDRESS, ADDRESS, ADDRESS))
val bigToString = function("big_to_string", FunctionDescriptor.of(ADDRESS, ADDRESS))
val bigFreeString = function("big_free_string", FunctionDescriptor.ofVoid(ADDRESS))
val bigFree = function("big_free", FunctionDescriptor.ofVoid(ADDRESS))
val bigLive = function("big_live", FunctionDescriptor.of(JAVA_LONG))
val bigError = function("big_error", FunctionDescriptor.of(ADDRESS, JAVA_INT))

const val BIG_OK = 0
const val BIG_SYNTAX = 1

fun MemorySegment.cString(): String {
    val all = reinterpret(Long.MAX_VALUE)
    var length = 0L
    while (all.get(JAVA_BYTE, length) != 0.toByte()) length++
    return String(all.asSlice(0, length).toArray(JAVA_BYTE), Charsets.UTF_8)
}

class ParseError(val offset: Long) :
    Exception((bigError.invoke(BIG_SYNTAX) as MemorySegment).cString())

// Owns a Big, which close gives back to C. A java.lang.ref.Cleaner could free it when
// the BigNumber is garbage, but the collector may never run, so this frees it by hand,
// with use.
class BigNumber(private val big: MemorySegment) : AutoCloseable {
    init {
        if (big == MemorySegment.NULL) throw OutOfMemoryError("bigsum")
    }

    operator fun plus(other: BigNumber) = BigNumber(bigAdd.invoke(big, other.big) as MemorySegment)

    operator fun times(other: BigNumber) = BigNumber(bigMul.invoke(big, other.big) as MemorySegment)

    override fun toString(): String {
        val text = bigToString.invoke(big) as MemorySegment
        if (text == MemorySegment.NULL) throw OutOfMemoryError("bigsum")
        try {
            return text.cString()
        } finally {
            bigFreeString.invoke(text)
        }
    }

    override fun close() = bigFree.invoke(big) as Unit

    companion object {
        fun parse(text: ByteArray): BigNumber =
            Arena.ofConfined().use { arena ->
                val copy = arena.allocate(text.size.toLong().coerceAtLeast(1))
                MemorySegment.copy(text, 0, copy, JAVA_BYTE, 0, text.size)
                val result = arena.allocate(ADDRESS)
                val offset = arena.allocate(JAVA_LONG)
                when (bigParse.invoke(copy, text.size.toLong(), result, offset) as Int) {
                    BIG_OK -> BigNumber(result.get(ADDRESS, 0))
                    BIG_SYNTAX -> throw ParseError(offset.get(JAVA_LONG, 0))
                    else -> throw OutOfMemoryError("bigsum")
                }
            }
    }
}

fun main() {
    val input = System.`in`.readBytes()
    val out = StringBuilder()
    var status = 0
    var sum = BigNumber(bigFromU64.invoke(0L) as MemorySegment)
    var product = BigNumber(bigFromU64.invoke(1L) as MemorySegment)
    try {
        var start = 0
        var number = 0
        while (start < input.size) {
            val end =
                (start until input.size).firstOrNull { input[it] == '\n'.code.toByte() }
                    ?: input.size
            number++
            var line = input.copyOfRange(start, end)
            start = end + 1
            if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
            if (line.isEmpty()) continue
            val value =
                try {
                    BigNumber.parse(line)
                } catch (error: ParseError) {
                    System.err.println(
                        "bigsum: line $number, column ${error.offset + 1}: ${error.message}"
                    )
                    status = 1
                    continue
                }
            // Each operation makes a new Big, so the old ones are freed once the new are.
            value.use {
                val newSum = sum + value
                val newProduct = product * value
                sum.close()
                product.close()
                sum = newSum
                product = newProduct
            }
        }
        out.append("sum: $sum\nproduct: $product\n")
    } finally {
        sum.close()
        product.close()
    }
    out.append("live: ${bigLive.invoke() as Long}\n")
    print(out)
    exitProcess(status)
}
