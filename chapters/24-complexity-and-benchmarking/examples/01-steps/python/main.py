# Counts the steps that four algorithms take on n numbers, for each n on a line of its
# input: comparisons, which don't depend on the machine or the language. The numbers are
# the same in every language, from the Park-Miller generator, and each row says how much
# each count grew since the row before, which is how the growth shows: x2 for a linear
# algorithm when n doubles, and x4 for a quadratic one.
import sys

MAX_N = 100_000  # insertion sort takes 2.5 billion comparisons at this size


def numbers(n: int) -> list[int]:
    """n numbers from the Park-Miller generator, seeded with 1: 1 to 2**31 - 2."""
    state = 1
    out = []
    for _ in range(n):
        state = state * 48271 % 2147483647
        out.append(state)
    return out


def linear_search(a: list[int], target: int) -> int:
    steps = 0
    for x in a:
        steps += 1
        if x == target:
            break
    return steps


def binary_search(a: list[int], target: int) -> int:
    """a must be sorted. Finds where target would go, halving the range each step."""
    steps = 0
    lo, hi = 0, len(a)
    while lo < hi:
        mid = (lo + hi) // 2
        steps += 1
        if a[mid] < target:
            lo = mid + 1
        else:
            hi = mid
    return steps


def insertion_sort(a: list[int]) -> int:
    """Sorts a in place. Each number moves left past every larger one before it."""
    steps = 0
    for i in range(1, len(a)):
        key = a[i]
        j = i
        while j > 0:
            steps += 1
            if a[j - 1] <= key:
                break
            a[j] = a[j - 1]
            j -= 1
        a[j] = key
    return steps


def merge_sort(a: list[int]) -> int:
    """Sorts a in place: sorts each half, then merges the halves."""
    if len(a) < 2:
        return 0
    mid = len(a) // 2
    left, right = a[:mid], a[mid:]
    steps = merge_sort(left) + merge_sort(right)
    i = j = 0
    while i < len(left) and j < len(right):
        steps += 1
        if left[i] <= right[j]:
            a[i + j] = left[i]
            i += 1
        else:
            a[i + j] = right[j]
            j += 1
    a[i + j :] = left[i:] if i < len(left) else right[j:]
    return steps


def ratio(now: int, before: int) -> str:
    """now / before, to two decimal places, rounded half up in whole numbers, so that
    every language prints the same: 9 / 8 is 1.13, where a float would give 1.12."""
    hundredths = (200 * now + before) // (2 * before)
    return f"x{hundredths // 100}.{hundredths % 100:02}"


def main() -> int:
    status = 0
    previous: list[int] | None = None
    lines = sys.stdin.read().split("\n")
    if lines[-1] == "":  # the input ended with a newline, or was empty
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix("\r")
        if line == "":
            continue
        # Not int(line), which takes " 12", "+5", "1_000", and "٣".
        if not (line.isascii() and line.isdigit() and 2 <= int(line) <= MAX_N):
            print(
                f"steps: line {number}: not a size from 2 to {MAX_N}", file=sys.stderr
            )
            status = 1
            continue
        n = int(line)
        a = numbers(n)
        ordered = sorted(a)
        counts = [
            linear_search(a, 0),  # 0 is never one of the numbers, so it reads them all
            binary_search(ordered, 2**31),  # larger than them all
            insertion_sort(a.copy()),
            merge_sort(a.copy()),
        ]
        names = ["linear", "binary", "insertion", "merge"]
        parts = []
        for i, (name, count) in enumerate(zip(names, counts)):
            part = f"{name} {count}"
            if previous is not None:
                part += f" ({ratio(count, previous[i])})"
            parts.append(part)
        print(f"n={n}: " + ", ".join(parts))
        previous = counts
    return status


if __name__ == "__main__":
    sys.exit(main())
