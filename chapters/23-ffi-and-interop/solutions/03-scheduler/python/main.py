import ctypes
import re
import sys
from dataclasses import dataclass

lib = ctypes.CDLL("libagenda.dylib" if sys.platform == "darwin" else "libagenda.so")


class Agenda(ctypes.Structure):
    pass


AgendaPointer = ctypes.POINTER(Agenda)
AgendaTask = ctypes.CFUNCTYPE(None, AgendaPointer, ctypes.c_uint64, ctypes.c_void_p)
AGENDA_OK = 0

lib.agenda_new.argtypes = []
lib.agenda_new.restype = AgendaPointer
lib.agenda_free.argtypes = [AgendaPointer]
lib.agenda_free.restype = None
lib.agenda_at.argtypes = [AgendaPointer, ctypes.c_uint64, AgendaTask, ctypes.c_void_p]
lib.agenda_at.restype = ctypes.c_int
lib.agenda_run.argtypes = [AgendaPointer]
lib.agenda_run.restype = ctypes.c_uint64


@dataclass
class Job:
    name: str
    start: int
    every: int
    times: int
    done: int = 0


jobs: list[Job] = []
output: list[str] = []


# The task, for every job. The context is a number, the job's place in jobs plus 1,
# since ctypes passes a NULL void * to Python as None, not 0.
def tick(agenda, now: int, context: int) -> None:
    job = jobs[context - 1]
    job.done += 1
    output.append(f"{now} {job.name} {job.done}/{job.times}")
    if job.done < job.times:
        if lib.agenda_at(agenda, now + job.every, TICK, context) != AGENDA_OK:
            # An exception here would be printed and ignored, since it can't go back
            # through C, so this ends the program.
            print("ticker: out of memory", file=sys.stderr)
            sys.stdout.flush()
            ctypes.CDLL(None).abort()


# The C function pointer, which the agenda keeps after agenda_at returns, so it must
# stay alive until the agenda is done: a global, which it is.
TICK = AgendaTask(tick)

# "NAME START EVERY TIMES", with one space between each. [0-9], not \d, which takes
# other scripts' digits.
LINE = re.compile(r"([^ ]+) ([0-9]{1,9}) ([0-9]{1,9}) ([0-9]{1,4})")


def main() -> int:
    status = 0
    lines = sys.stdin.buffer.read().decode().split("\n")
    if lines[-1] == "":
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if not line:
            continue
        match = LINE.fullmatch(line)
        if match is None or int(match[4]) == 0:
            print(
                f"ticker: line {number}: expected NAME START EVERY TIMES",
                file=sys.stderr,
            )
            status = 1
            continue
        jobs.append(Job(match[1], int(match[2]), int(match[3]), int(match[4])))
    agenda = lib.agenda_new()
    if not agenda:
        raise MemoryError
    try:
        for i, job in enumerate(jobs):
            if lib.agenda_at(agenda, job.start, TICK, i + 1) != AGENDA_OK:
                raise MemoryError
        ran = lib.agenda_run(agenda)
    finally:
        lib.agenda_free(agenda)
    output.append(f"ran {ran} tasks")
    print("\n".join(output))
    return status


if __name__ == "__main__":
    sys.exit(main())
