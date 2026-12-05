# Compares two files of Go benchmark results: for each benchmark, the median time in
# each, how far the times spread, and whether the change is more than noise.
import math
import re
import sys

MOST_RUNS = 20
UNITS = ["ns", "µs", "ms", "s"]


class Problem(Exception):
    pass


def is_number(field: str) -> bool:
    """Digits, with or without a "." and more digits. Not float(field), which takes
    "1e3", "inf", and " 5"."""
    return re.fullmatch(r"[0-9]+(\.[0-9]+)?", field) is not None


def time_per_op(fields: list[str]) -> float | None:
    """The ns/op of a result's fields after its name, or None if they aren't a result."""
    if (
        len(fields) < 3
        or len(fields) % 2 == 0
        or not re.fullmatch(r"[0-9]+", fields[0])
    ):
        return None
    pairs = list(zip(fields[1::2], fields[2::2]))
    times = [float(value) for value, unit in pairs if unit == "ns/op"]
    if (
        not all(is_number(value) for value, _ in pairs)
        or len(times) != 1
        or times[0] <= 0
    ):
        return None
    return times[0]


def read(path: str) -> dict[str, list[float]]:
    """Each benchmark's times, in the order the file first has them."""
    try:
        with open(path, encoding="utf-8") as file:
            text = file.read()
    except OSError:
        raise Problem(f"{path}: can't read it") from None
    results: dict[str, list[float]] = {}
    for number, line in enumerate(text.split("\n"), 1):
        # Spaces and tabs only: split() would also split at U+00A0, a no-break space.
        fields = [
            field for field in re.split(r"[ \t]+", line.removesuffix("\r")) if field
        ]
        # Go prints a name on its own before its result when it runs with -v.
        if len(fields) < 2 or not fields[0].startswith("Benchmark"):
            continue
        time = time_per_op(fields[1:])
        if time is None:
            raise Problem(f"{path}:{number}: not a benchmark result")
        name = fields[0].removeprefix("Benchmark")
        times = results.setdefault(name, [])
        if len(times) == MOST_RUNS:
            raise Problem(f"{path}:{number}: more than {MOST_RUNS} results for {name}")
        times.append(time)
    if not results:
        raise Problem(f"{path}: no benchmark results")
    return results


def median(times: list[float]) -> float:
    ordered = sorted(times)
    middle = len(ordered) // 2
    if len(ordered) % 2 == 1:
        return ordered[middle]
    return (ordered[middle - 1] + ordered[middle]) / 2


def duration(ns: float) -> str:
    """ns to three significant digits, in the largest unit that it's at least 1 of."""
    exponent = math.floor(math.log10(ns))
    digits = round(ns / 10 ** (exponent - 2))  # 100 to 999, or 1000 if it rounded up
    if digits == 1000:
        digits, exponent = 100, exponent + 1
    unit = min(max(exponent // 3, 0), len(UNITS) - 1)
    places = 3 * unit + 2 - exponent  # after the "."
    if places <= 0:
        return f"{digits * 10**-places}{UNITS[unit]}"
    text = str(digits).rjust(places + 1, "0")
    return f"{text[:-places]}.{text[-places:]}{UNITS[unit]}"


def summary(times: list[float]) -> str:
    middle = median(times)
    spread = max(middle - min(times), max(times) - middle) / middle * 100
    return f"{duration(middle)} ± {spread:.0f}%"


def chance(old: list[float], new: list[float]) -> tuple[int, int]:
    """The chance, as ways over all ways, of choosing len(old) of all the times so that
    their ranks add up to at least as far from the middle as the old times' do."""
    together = sorted(old + new)
    count = len(together)
    # Each time's rank, doubled so that the mean of a tie's ranks is a whole number.
    rank: dict[float, int] = {}
    for index, time in enumerate(together):
        if time not in rank:
            last = index + together.count(time)  # ranks index + 1 to last
            rank[time] = index + 1 + last
    picks = len(old)
    middle = picks * (count + 1)
    far = abs(sum(rank[time] for time in old) - middle)
    # ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
    most = count * (count + 1)
    ways = [[0] * (most + 1) for _ in range(picks + 1)]
    ways[0][0] = 1
    for time in together:
        step = rank[time]
        for chosen in range(picks, 0, -1):
            below, row = ways[chosen - 1], ways[chosen]
            for total in range(most, step - 1, -1):
                row[total] += below[total - step]
    far_enough = sum(
        n for total, n in enumerate(ways[picks]) if abs(total - middle) >= far
    )
    return far_enough, math.comb(count, picks)


def compare(old: list[float], new: list[float]) -> tuple[str, str]:
    """The delta and the p and n for a benchmark in both files."""
    ways, all_ways = chance(old, new)
    if 20 * ways <= all_ways:  # p <= 0.05
        before, after = median(old), median(new)
        delta = f"{(after - before) / before * 100:+.2f}%"
    else:
        delta = "~"
    thousandths = (2000 * ways + all_ways) // (2 * all_ways)  # p, rounded half up
    return (
        delta,
        f"(p={thousandths // 1000}.{thousandths % 1000:03} n={len(old)}+{len(new)})",
    )


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: benchcmp OLD NEW", file=sys.stderr)
        return 2
    try:
        old, new = read(sys.argv[1]), read(sys.argv[2])
    except Problem as problem:
        print(f"benchcmp: {problem}", file=sys.stderr)
        return 1

    rows = [["name", "old time/op", "new time/op", "delta", ""]]
    for name in old | new:
        if name not in new:
            rows.append([name, summary(old[name]), "-", "", ""])
        elif name not in old:
            rows.append([name, "-", summary(new[name]), "", ""])
        else:
            rows.append(
                [
                    name,
                    summary(old[name]),
                    summary(new[name]),
                    *compare(old[name], new[name]),
                ]
            )
    widths = [max(len(row[column]) for row in rows) + 2 for column in range(4)]
    for row in rows:
        line = "".join(cell.ljust(width) for cell, width in zip(row, widths)) + row[4]
        print(line.rstrip(" "))
    return 0


if __name__ == "__main__":
    sys.exit(main())
