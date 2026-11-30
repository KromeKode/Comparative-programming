// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import java.lang.invoke.MethodHandles
import java.lang.invoke.MethodType
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()
val templateLib: SymbolLookup =
    SymbolLookup.libraryLookup(System.mapLibraryName("template"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(templateLib.find(name).orElseThrow(), descriptor)

val TEMPLATE_ERROR =
    MemoryLayout.structLayout(
        JAVA_INT.withName("code"),
        JAVA_INT.withName("line"),
        JAVA_INT.withName("column"),
    )

fun offsetOf(field: String) =
    TEMPLATE_ERROR.byteOffset(MemoryLayout.PathElement.groupElement(field))

// The callback's C type: it takes a context, a name and its length, and the output.
val LOOKUP: FunctionDescriptor =
    FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS)

val templateWrite =
    function("template_write", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, JAVA_LONG))
val templateRender =
    function(
        "template_render",
        FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, ADDRESS, ADDRESS),
    )
val templateFree = function("template_free", FunctionDescriptor.ofVoid(ADDRESS))
val templateError = function("template_error", FunctionDescriptor.of(ADDRESS, JAVA_INT))

const val TEMPLATE_LOOKUP_FAILED = 3

fun MemorySegment.cString(): String {
    val all = reinterpret(Long.MAX_VALUE)
    var length = 0L
    while (all.get(JAVA_BYTE, length) != 0.toByte()) length++
    return String(all.asSlice(0, length).toArray(JAVA_BYTE), Charsets.UTF_8)
}

fun Arena.copyOf(bytes: ByteArray): MemorySegment {
    val segment = allocate(bytes.size.toLong().coerceAtLeast(1))
    MemorySegment.copy(bytes, 0, segment, JAVA_BYTE, 0, bytes.size)
    return segment
}

class RenderError(val line: Int, val column: Int, message: String) : Exception(message)

// Renders templates with values from a map. An upcall stub calls a MethodHandle, which
// can be bound to an object, so that it calls the object's lookup, with its fields:
// that's how a C function pointer gets a closure, and the context is left NULL.
class Renderer(private val values: Map<String, ByteArray>, private val arena: Arena) {
    private var missing = ""

    // The JVM can't unwind an exception through C, and ends the program if one tries,
    // so a callback that can fail catches its own, and returns 1. This one can't fail.
    fun lookup(context: MemorySegment, name: MemorySegment, length: Long, out: MemorySegment): Int {
        val key = String(name.reinterpret(length).toArray(JAVA_BYTE), Charsets.ISO_8859_1)
        val value = values[key]
        if (value == null) {
            missing = key
            return 1
        }
        templateWrite.invoke(out, arena.copyOf(value), value.size.toLong())
        return 0
    }

    fun render(text: ByteArray): ByteArray {
        val handle =
            MethodHandles.lookup()
                .findVirtual(
                    Renderer::class.java,
                    "lookup",
                    MethodType.methodType(
                        Int::class.java,
                        MemorySegment::class.java,
                        MemorySegment::class.java,
                        Long::class.java,
                        MemorySegment::class.java,
                    ),
                )
                .bindTo(this)
        // The stub lives as long as the arena, which outlives the call.
        val callback = linker.upcallStub(handle, LOOKUP, arena)
        val length = arena.allocate(JAVA_LONG)
        val error = arena.allocate(TEMPLATE_ERROR)
        val result =
            templateRender.invoke(
                arena.copyOf(text),
                text.size.toLong(),
                callback,
                MemorySegment.NULL,
                length,
                error,
            ) as MemorySegment
        if (result == MemorySegment.NULL) {
            val code = error.get(JAVA_INT, offsetOf("code"))
            val message =
                if (code == TEMPLATE_LOOKUP_FAILED) {
                    "no value for \"$missing\""
                } else {
                    (templateError.invoke(code) as MemorySegment).cString()
                }
            throw RenderError(
                error.get(JAVA_INT, offsetOf("line")),
                error.get(JAVA_INT, offsetOf("column")),
                message,
            )
        }
        try {
            // toArray copies C's memory into a Java array, before it's freed.
            return result.reinterpret(length.get(JAVA_LONG, 0)).toArray(JAVA_BYTE)
        } finally {
            templateFree.invoke(result)
        }
    }
}

fun main() {
    val input = System.`in`.readBytes()
    // The names as ISO-8859-1 strings, one character to each byte, so that any bytes can
    // be a key.
    val values = mutableMapOf<String, ByteArray>()
    var at = 0
    var lines = 0 // the number of lines before the template
    var status = 0
    while (at < input.size) {
        val end =
            (at until input.size).firstOrNull { input[it] == '\n'.code.toByte() } ?: input.size
        var line = input.copyOfRange(at, end)
        at = minOf(end + 1, input.size)
        lines++
        if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
        if (line.isEmpty()) break
        val equals = line.indexOf('='.code.toByte())
        if (equals == -1) {
            System.err.println("render: line $lines: expected name=value")
            status = 1
            continue
        }
        values[String(line, 0, equals, Charsets.ISO_8859_1)] =
            line.copyOfRange(equals + 1, line.size)
    }
    if (status == 0) {
        Arena.ofConfined().use { arena ->
            try {
                System.out.write(Renderer(values, arena).render(input.copyOfRange(at, input.size)))
                System.out.flush()
            } catch (error: RenderError) {
                System.err.println(
                    "render: line ${lines + error.line}, column ${error.column}: ${error.message}"
                )
                status = 1
            }
        }
    }
    exitProcess(status)
}
