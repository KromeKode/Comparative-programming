import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemorySegment
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import java.lang.invoke.MethodHandles
import java.lang.invoke.MethodType
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()
val agendaLib: SymbolLookup =
    SymbolLookup.libraryLookup(System.mapLibraryName("agenda"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(agendaLib.find(name).orElseThrow(), descriptor)

val agendaNew = function("agenda_new", FunctionDescriptor.of(ADDRESS))
val agendaFree = function("agenda_free", FunctionDescriptor.ofVoid(ADDRESS))
val agendaAt =
    function("agenda_at", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS))
val agendaRun = function("agenda_run", FunctionDescriptor.of(JAVA_LONG, ADDRESS))

const val AGENDA_OK = 0

class Job(val name: String, val start: Long, val every: Long, val times: Long) {
    var done = 0L
}

// Runs the jobs, with one upcall stub, bound to this object, for all of them. The
// context says which job a call is for: not a real pointer, but the job's place in
// jobs, as an address, which C passes back without looking at it.
class Ticker(private val jobs: List<Job>, arena: Arena) {
    val output = StringBuilder()

    private val task: MemorySegment =
        linker.upcallStub(
            MethodHandles.lookup()
                .findVirtual(
                    Ticker::class.java,
                    "tick",
                    MethodType.methodType(
                        Void.TYPE,
                        MemorySegment::class.java,
                        Long::class.java,
                        MemorySegment::class.java,
                    ),
                )
                .bindTo(this),
            FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG, ADDRESS),
            arena,
        )

    fun tick(agenda: MemorySegment, now: Long, context: MemorySegment) {
        val job = jobs[context.address().toInt()]
        job.done++
        output.append("$now ${job.name} ${job.done}/${job.times}\n")
        if (
            job.done < job.times &&
                agendaAt.invoke(agenda, now + job.every, task, context) as Int != AGENDA_OK
        ) {
            // An exception can't go back through C, and the JVM ends the program if one
            // tries, so this ends it with a message.
            System.err.println("ticker: out of memory")
            exitProcess(1)
        }
    }

    fun run(): Long {
        val agenda = agendaNew.invoke() as MemorySegment
        if (agenda == MemorySegment.NULL) throw OutOfMemoryError("ticker")
        try {
            jobs.forEachIndexed { i, job ->
                val code =
                    agendaAt.invoke(agenda, job.start, task, MemorySegment.ofAddress(i.toLong()))
                        as Int
                if (code != AGENDA_OK) throw OutOfMemoryError("ticker")
            }
            return agendaRun.invoke(agenda) as Long
        } finally {
            agendaFree.invoke(agenda)
        }
    }
}

// "NAME START EVERY TIMES", with one space between each.
val LINE = Regex("([^ ]+) ([0-9]{1,9}) ([0-9]{1,9}) ([0-9]{1,4})")

fun main() {
    var status = 0
    val jobs = mutableListOf<Job>()
    val lines = System.`in`.readBytes().toString(Charsets.UTF_8).split("\n").toMutableList()
    if (lines.last() == "") lines.removeLast()
    lines.forEachIndexed { i, line ->
        val match = LINE.matchEntire(line.removeSuffix("\r"))
        when {
            line.removeSuffix("\r").isEmpty() -> {}
            match == null || match.groupValues[4].toLong() == 0L -> {
                System.err.println("ticker: line ${i + 1}: expected NAME START EVERY TIMES")
                status = 1
            }
            else -> {
                val (name, start, every, times) = match.destructured
                jobs.add(Job(name, start.toLong(), every.toLong(), times.toLong()))
            }
        }
    }
    Arena.ofConfined().use { arena ->
        val ticker = Ticker(jobs, arena)
        val ran = ticker.run()
        ticker.output.append("ran $ran tasks\n")
        print(ticker.output)
    }
    exitProcess(status)
}
