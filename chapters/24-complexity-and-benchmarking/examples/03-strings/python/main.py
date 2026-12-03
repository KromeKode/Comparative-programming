# Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
# with s += piece, and with str.join. It prints the length on stdout, and how long each
# way took on stderr. Each way runs once: a run that takes milliseconds is far above the
# clock's resolution, and doubling n shows the growth.
import sys
import time
from collections.abc import Callable

MAX_N = 1_000_000


def by_adding(n: int) -> str:
    # A str can't change, so s += piece makes a new one: in general, a copy of all of s.
    # But CPython resizes s in place when nothing else refers to it, as here.
    s = ""
    for i in range(n):
        s += f"{i},"
    return s


def by_building(n: int) -> str:
    # join adds up the lengths first, makes one str of that size, and copies each in.
    return "".join(f"{i}," for i in range(n))


def timed(build: Callable[[int], str], n: int) -> tuple[str, float]:
    """What build(n) gives, and how long it took, in milliseconds."""
    start = time.perf_counter_ns()
    text = build(n)
    return text, (time.perf_counter_ns() - start) / 1e6


def main() -> int:
    status = 0
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if line == "":
            continue
        if not (line.isascii() and line.isdigit() and 1 <= int(line) <= MAX_N):
            print(
                f"strings: line {number}: not a size from 1 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        n = int(line)
        added, adding_ms = timed(by_adding, n)
        built, building_ms = timed(by_building, n)
        if added != built:
            raise AssertionError(f"n={n}: the two ways differ")
        print(f"n={n}: {len(added)} characters, the same both ways")
        print(
            f"n={n}: adding {adding_ms:.1f} ms, building {building_ms:.1f} ms",
            file=sys.stderr,
        )
    return status


if __name__ == "__main__":
    sys.exit(main())
