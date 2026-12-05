# For each line of its input, makes a stream of pseudo-random values and finds its
# repeats: how many there are, the longest run with none, the most common value, and
# how many different values there are in each window of the stream.
import re
import sys

MOST_VALUES = 1_000_000
MODULUS = 2_147_483_647  # 2^31 - 1, a prime


def stream(n: int, m: int, seed: int) -> list[int]:
    """The values that a Park-Miller generator makes from seed, each modulo m."""
    values = [0] * n
    state = seed
    for i in range(n):
        state = state * 48271 % MODULUS
        values[i] = state % m
    return values


def longest_run(values: list[int]) -> tuple[int, int]:
    """Where the first of the longest runs with no repeat starts and ends, counting
    from 0. Each value moves the end of a run on by one, and the start past the last
    time that value came, if that's in the run, so it takes one step for each value."""
    last: dict[int, int] = {}
    start = best_start = best_end = 0
    for end, value in enumerate(values):
        if last.get(value, -1) >= start:
            start = last[value] + 1
        last[value] = end
        if end - start > best_end - best_start:
            best_start, best_end = start, end
    return best_start, best_end


def windows(values: list[int], w: int) -> tuple[int, int]:
    """The fewest and the most different values in w values in a row. As the window
    moves on by one, one value comes in and one goes out, so it keeps a count of
    each."""
    counts: dict[int, int] = {}
    different = 0
    fewest, most = w, 0
    for i, value in enumerate(values):
        counts[value] = counts.get(value, 0) + 1
        different += counts[value] == 1
        if i >= w:
            gone = values[i - w]
            counts[gone] -= 1
            different -= counts[gone] == 0
        if i >= w - 1:
            fewest, most = min(fewest, different), max(most, different)
    return fewest, most


def report(n: int, m: int, w: int, seed: int) -> str:
    values = stream(n, m, seed)
    start, end = longest_run(values)
    counts: dict[int, int] = {}
    for value in values:
        counts[value] = counts.get(value, 0) + 1
    common = min(counts, key=lambda value: (-counts[value], value))
    fewest, most = windows(values, w)
    times = "time" if counts[common] == 1 else "times"
    return (
        f"n={n} m={m} w={w} seed={seed}\n"
        f"  repeats: {n - len(counts)}\n"
        f"  longest run with no repeat: {end - start + 1}, from {start + 1} to {end + 1}\n"
        f"  most common value: {common}, {counts[common]} {times}\n"
        f"  different values in a window: {fewest} to {most}"
    )


def whole(field: str) -> int:
    """The field as a whole number, or -1. Not int(field), which takes "+5", "1_000",
    and "٣"."""
    return int(field) if re.fullmatch(r"[0-9]{1,10}", field) else -1


def main() -> int:
    status = 0
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        # Spaces and tabs only: split() with no argument would also split at U+00A0, a
        # no-break space.
        fields = [
            field for field in re.split(r"[ \t]+", line.removesuffix("\r")) if field
        ]
        if not fields:
            continue
        n, m, w, seed = (
            [whole(field) for field in fields] if len(fields) == 4 else [-1] * 4
        )
        if (
            1 <= n <= MOST_VALUES
            and 1 <= m <= MODULUS
            and 1 <= w <= n
            and 1 <= seed < MODULUS
        ):
            print(report(n, m, w, seed))
        else:
            print(f"repeats: line {number}: expected N M W SEED", file=sys.stderr)
            status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
