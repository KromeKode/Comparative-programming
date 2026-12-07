# Reads a net change to look for, then a change for each day, and finds the stretches of
# days in a row whose changes add up to it: how many there are, the longest, and the
# shortest. One pass with running totals and a hash table finds them all.
import re
import sys

MAX_DAYS = 1_000_000
LIMIT = 1_000_000_000  # the largest a day's change can be, either way
TARGET_LIMIT = 10**15  # the largest net change to look for, either way
MODULUS = 2_147_483_647  # 2^31 - 1, for the Park-Miller generator
WHOLE = re.compile(r"-?[0-9]{1,10}")
TARGET = re.compile(r"-?[0-9]{1,16}")
RANDOM = re.compile(r"random +([0-9]{1,10}) +([0-9]{1,10}) +([0-9]{1,10})")


def changes(lines: list[str]) -> list[int] | str:
    """The day's changes that lines give, or the error for the first line that's wrong."""
    days: list[int] = []
    for number, line in enumerate(lines, 2):
        line = line.strip(" \t")
        expected = (
            f"stretches: line {number}: expected a change from -{LIMIT} to {LIMIT}, or "
            "random N SEED SPREAD"
        )
        if WHOLE.fullmatch(line):
            if abs(change := int(line)) > LIMIT:
                return expected
            days.append(change)
        elif m := RANDOM.fullmatch(line.replace("\t", " ")):
            n, seed, spread = map(int, m.groups())
            if not (1 <= n <= MAX_DAYS and 1 <= seed < MODULUS and spread <= LIMIT):
                return expected
            if len(days) + n > MAX_DAYS:
                return f"stretches: line {number}: more than {MAX_DAYS} days"
            for _ in range(n):
                seed = seed * 48271 % MODULUS
                days.append(seed % (2 * spread + 1) - spread)
        else:
            return expected
        if len(days) > MAX_DAYS:
            return f"stretches: line {number}: more than {MAX_DAYS} days"
    return days


def stretch(start: int, end: int) -> str:
    """Days start to end, counted from 1, and how many there are."""
    if start == end:
        return f"day {start}, 1 day"
    return f"days {start} to {end}, {end - start + 1} days"


def main() -> int:
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    lines = [line.removesuffix("\r") for line in lines]
    if not lines or not TARGET.fullmatch(lines[0].strip(" \t")):
        target = TARGET_LIMIT + 1
    else:
        target = int(lines[0])
    if abs(target) > TARGET_LIMIT:
        print(
            f"stretches: line 1: expected a net change from -{TARGET_LIMIT} to "
            f"{TARGET_LIMIT}",
            file=sys.stderr,
        )
        return 1
    days = changes(lines[1:])
    if isinstance(days, str):
        print(days, file=sys.stderr)
        return 1

    # The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
    # of the first j days. So a stretch that ends on day j and adds up to target starts
    # just after a day i whose total is total(j) - target. Three tables, keyed by
    # total, say how many days so far have each total, and the first and the last of
    # them; day 0, before the first, has a total of 0.
    count = {0: 1}
    first = {0: 0}
    last = {0: 0}
    total = stretches = 0
    longest: tuple[int, int] | None = None
    shortest: tuple[int, int] | None = None
    for j, change in enumerate(days, 1):
        total += change
        want = total - target
        if want in count:
            stretches += count[want]
            # The longest that ends here starts after the first such day, and the
            # shortest after the last. Only a longer or shorter one replaces the one
            # found before, so of those as long, the first is kept.
            if longest is None or j - first[want] > longest[1] - longest[0] + 1:
                longest = (first[want] + 1, j)
            if shortest is None or j - last[want] < shortest[1] - shortest[0] + 1:
                shortest = (last[want] + 1, j)
        count[total] = count.get(total, 0) + 1
        first.setdefault(total, j)
        last[total] = j

    print(f"days: {len(days)}")
    print(f"stretches with a net change of {target}: {stretches}")
    print(f"longest: {stretch(*longest) if longest else 'none'}")
    print(f"shortest: {stretch(*shortest) if shortest else 'none'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
