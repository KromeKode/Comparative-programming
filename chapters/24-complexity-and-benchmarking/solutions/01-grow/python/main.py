# Works out what a growable list does while n items are pushed onto it, one at a time,
# for each policy and n on a line of its input: how many times it grows, how many items
# it copies, and how much room is left over.
import re
import sys

MAX = 1_000_000


def grown(policy: str, k: int, capacity: int) -> int:
    """The capacity that a full list of this capacity grows to when one more is pushed."""
    needed = capacity + 1
    match policy:
        case "c++":  # libstdc++'s std::vector
            return max(2 * capacity, 1)
        case "rust":  # Vec, of items of 8 bytes
            return max(2 * capacity, 4)
        case "java":  # ArrayList, made empty
            return capacity + capacity // 2 if capacity > 0 else 10
        case "python":  # list
            return (needed + (needed >> 3) + 6) & ~3
        case "v8":  # JavaScript's arrays, in V8
            return needed + (needed >> 1) + 16
        case _:  # add
            return capacity + k


def whole(text: str) -> int | None:
    """The text as a whole number from 1 to MAX, or None. Not int(text), which takes
    "+5", "1_000", and "٣"."""
    if text.isascii() and text.isdigit() and 1 <= int(text) <= MAX:
        return int(text)
    return None


def describe(fields: list[str]) -> str:
    """The line for one policy and n, or raises ValueError with what's wrong."""
    k = 0
    if fields and fields[0] == "add":
        if len(fields) != 3:
            raise ValueError("expected POLICY N, or add K N")
        size = whole(fields[1])
        if size is None:
            raise ValueError(f"K must be a whole number from 1 to {MAX}")
        k = size
        name = f"add {k}"
    elif len(fields) == 2:
        if fields[0] not in ("c++", "rust", "java", "python", "v8"):
            raise ValueError(f'unknown policy "{fields[0]}"')
        name = fields[0]
    else:
        raise ValueError("expected POLICY N, or add K N")
    n = whole(fields[-1])
    if n is None:
        raise ValueError(f"N must be a whole number from 1 to {MAX}")

    # It grows when a push finds it full, and then copies everything it holds.
    capacity = growths = copies = most = 0
    while capacity < n:
        copies += capacity
        most = capacity
        growths += 1
        capacity = grown(fields[0], k, capacity)
    hundredths = (200 * copies + n) // (2 * n)  # copies / n, rounded half up
    return (
        f"{name} {n}: {growths} {'growth' if growths == 1 else 'growths'},"
        f" {copies} {'copy' if copies == 1 else 'copies'}"
        f" ({hundredths // 100}.{hundredths % 100:02} per item, at most {most} in one push),"
        f" {capacity - n} unused"
    )


def main() -> int:
    status = 0
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        # Spaces and tabs only: split() with no argument would also split at U+00A0, a
        # no-break space.
        fields = re.split(r"[ \t]+", line.removesuffix("\r").strip(" \t"))
        if fields == [""]:
            fields = []
        if not fields:
            continue
        try:
            print(describe(fields))
        except ValueError as err:
            print(f"grow: line {number}: {err}", file=sys.stderr)
            status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
