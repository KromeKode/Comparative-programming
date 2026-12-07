# Finds a pattern, the first line of its input, in each line after it, in two ways: by
# trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
# window of the line with the pattern's hash, and compares bytes only when they agree.
# Both work on the UTF-8 bytes, and the program prints where the matches are, in
# characters, and how much work each way did.
import sys

BASE = 256  # one digit for each value a byte can have
PRIME = 2_147_483_647  # 2^31 - 1, so every product below fits in 64 bits


def plural(n: int, one: str, many: str) -> str:
    return f"{n} {one if n == 1 else many}"


class Counts:
    def __init__(self) -> None:
        self.naive = 0  # bytes compared by the naive search
        self.windows = 0  # windows whose hash Rabin-Karp compared
        self.hits = 0  # windows whose hash was the pattern's
        self.false_hits = 0  # hits whose bytes weren't the pattern's
        self.checked = 0  # bytes compared by Rabin-Karp, to check its hits


def naive(text: bytes, pattern: bytes, counts: Counts) -> list[int]:
    """Where pattern starts in text, trying each place from the left."""
    found = []
    for i in range(len(text) - len(pattern) + 1):
        j = 0
        while j < len(pattern):
            counts.naive += 1
            if text[i + j] != pattern[j]:
                break
            j += 1
        if j == len(pattern):
            found.append(i)
    return found


def rabin_karp(text: bytes, pattern: bytes, counts: Counts) -> list[int]:
    """Where pattern starts in text, comparing hashes first."""
    m = len(pattern)
    if m > len(text):
        return []
    # A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    # what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    top = pow(BASE, m - 1, PRIME)
    want = have = 0
    for k in range(m):
        want = (want * BASE + pattern[k]) % PRIME
        have = (have * BASE + text[k]) % PRIME
    found = []
    for i in range(len(text) - m + 1):
        if i > 0:
            # Roll the window one byte right: take away the byte that leaves, shift the
            # rest up a place, and add the byte that arrives. Python's % gives a
            # remainder from 0 to PRIME - 1 even when the left side is below 0.
            have = ((have - text[i - 1] * top) * BASE + text[i + m - 1]) % PRIME
        counts.windows += 1
        if have != want:
            continue
        counts.hits += 1
        j = 0
        while j < m:
            counts.checked += 1
            if text[i + j] != pattern[j]:
                break
            j += 1
        if j == m:
            found.append(i)
        else:
            counts.false_hits += 1
    return found


def main() -> int:
    lines = sys.stdin.buffer.read().split(b"\n")
    if lines[-1] == b"":  # the input ended with a newline, or was empty
        lines.pop()
    lines = [line.removesuffix(b"\r") for line in lines]
    if not lines or lines[0] == b"":
        print("search: line 1: expected a pattern to search for", file=sys.stderr)
        return 1
    pattern = lines[0]
    # A byte that doesn't start with the bits 10 starts a character.
    characters = sum(1 for b in pattern if b & 0xC0 != 0x80)
    print(
        f"pattern: {plural(len(pattern), 'byte', 'bytes')}, "
        f"{plural(characters, 'character', 'characters')}"
    )

    counts = Counts()
    matches = lines_with = 0
    for number, line in enumerate(lines[1:], 2):
        found = naive(line, pattern, counts)
        if rabin_karp(line, pattern, counts) != found:
            raise AssertionError(f"line {number}: the two searches disagree")
        if not found:
            continue
        # The column of a match is one more than the characters before it.
        columns = [sum(1 for b in line[:i] if b & 0xC0 != 0x80) + 1 for i in found]
        print(f"line {number - 1}: at {', '.join(map(str, columns))}")
        matches += len(found)
        lines_with += 1

    print(
        f"{plural(matches, 'match', 'matches')} on {plural(lines_with, 'line', 'lines')}"
    )
    print(f"naive: {plural(counts.naive, 'byte', 'bytes')} compared")
    print(
        f"Rabin-Karp: {plural(counts.windows, 'window', 'windows')}, "
        f"{plural(counts.hits, 'hash hit', 'hash hits')} "
        f"({counts.false_hits} false), {plural(counts.checked, 'byte', 'bytes')} compared"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
