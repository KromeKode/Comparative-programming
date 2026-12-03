# Times looking numbers up in a list and in a set, for each n on a line of its input: n
# numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
# that are there. It prints how many each found on stdout, and the median time per
# lookup on stderr, since the times change from run to run and the counts don't.
#
# measure() is a small benchmark harness: it runs the work for a while before timing
# it, times enough runs at once that the clock's resolution doesn't matter, takes
# several samples, and reports the median.
import sys
import time
from collections.abc import Callable, Container

MAX_N = 1_000_000
PROBES = 1000
WARM_UP_NS = 100_000_000  # 0.1 s of runs first, so that caches, and JITs, settle
SAMPLE_NS = 10_000_000  # each sample at least 10 ms, far above the clock's resolution
SAMPLES = 7


def numbers(n: int) -> list[int]:
    """n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2."""
    state = 1
    out = []
    for _ in range(n):
        state = state * 48271 % 2147483647
        out.append(state)
    return out


def probes(items: list[int]) -> list[int]:
    """PROBES numbers to look up: every other one is in items, and the rest are larger
    than any of them, so a search for one goes through the whole list."""
    n = len(items)
    return [items[i * 7919 % n] if i % 2 == 0 else 2**31 + i for i in range(PROBES)]


def count_found(container: Container[int], wanted: list[int]) -> int:
    found = 0
    for x in wanted:
        if x in container:
            found += 1
    return found


def measure(run: Callable[[], int]) -> tuple[float, float, int]:
    """Times run(), which does one batch of work and returns what it found. Gives the
    median time of a batch in nanoseconds, the spread of the samples as a fraction of
    it, and what every run found, which is checked so that the work has to be done."""
    expected = run()

    def check(got: int) -> None:
        if got != expected:
            raise RuntimeError(f"found {got}, then {expected}")

    start = time.perf_counter_ns()
    while time.perf_counter_ns() - start < WARM_UP_NS:
        check(run())
    reps = 1
    while True:  # double the runs in a sample until it takes long enough
        start = time.perf_counter_ns()
        for _ in range(reps):
            check(run())
        if time.perf_counter_ns() - start >= SAMPLE_NS:
            break
        reps *= 2
    samples = []
    for _ in range(SAMPLES):
        start = time.perf_counter_ns()
        for _ in range(reps):
            check(run())
        samples.append((time.perf_counter_ns() - start) / reps)
    samples.sort()
    median = samples[SAMPLES // 2]
    return median, (samples[-1] - samples[0]) / 2 / median, expected


def report(n: int) -> None:
    items = numbers(n)
    item_set = set(items)
    wanted = probes(items)
    in_list = measure(lambda: count_found(items, wanted))
    in_set = measure(lambda: count_found(item_set, wanted))
    print(f"n={n}: list found {in_list[2]}, set found {in_set[2]}")
    print(
        f"n={n}: list {in_list[0] / PROBES:.1f} ns ±{in_list[1]:.0%},"
        f" set {in_set[0] / PROBES:.1f} ns ±{in_set[1]:.0%} per lookup",
        file=sys.stderr,
    )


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
                f"lookup: line {number}: not a size from 1 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        report(int(line))
    return status


if __name__ == "__main__":
    sys.exit(main())
