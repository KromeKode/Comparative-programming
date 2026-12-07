# Finds the longest passage that comes more than once in its input: how long it is, how
# many times it comes, and where it first does. It works on characters, not bytes, and
# finds the length with a binary search, testing each length with a rolling hash.
import sys

BASE = 0x110000  # one more than the largest code point
PRIME = 2_147_483_647  # 2^31 - 1: BASE * PRIME is below 2^53, for JavaScript's sake


class Windows:
    """The rolling hashes of every window of a given length in a list of characters."""

    def __init__(self, text: list[int], length: int) -> None:
        self.text = text
        self.length = length
        # What the window's first character is worth, as a digit in base BASE.
        self.top = pow(BASE, length - 1, PRIME)

    def hashes(self) -> list[int]:
        text, m = self.text, self.length
        h = 0
        for c in text[:m]:
            h = (h * BASE + c) % PRIME
        out = [h]
        for i in range(1, len(text) - m + 1):
            h = ((h - text[i - 1] * self.top) * BASE + text[i + m - 1]) % PRIME
            out.append(h)
        return out

    def same(self, i: int, j: int) -> bool:
        """Whether the windows at i and j have the same characters, which equal hashes
        make likely but don't promise."""
        return self.text[i : i + self.length] == self.text[j : j + self.length]


def repeats(text: list[int], length: int) -> bool:
    """Whether some passage of this length comes twice."""
    windows = Windows(text, length)
    seen: dict[int, list[int]] = {}  # hash -> where the windows with it start
    for i, h in enumerate(windows.hashes()):
        starts = seen.setdefault(h, [])
        if any(windows.same(i, j) for j in starts):
            return True
        starts.append(i)
    return False


def longest(text: list[int], length: int) -> tuple[int, int]:
    """Of the passages of this length that come more than once, the one that comes
    first: where it starts, and how many times it comes."""
    windows = Windows(text, length)
    # hash -> [first start, count] for each passage with that hash
    groups: dict[int, list[list[int]]] = {}
    for i, h in enumerate(windows.hashes()):
        group = groups.setdefault(h, [])
        for passage in group:
            if windows.same(i, passage[0]):
                passage[1] += 1
                break
        else:
            group.append([i, 1])
    return min(
        (first, count)
        for group in groups.values()
        for first, count in group
        if count > 1
    )


ESCAPES = str.maketrans(
    {"\\": "\\\\", '"': '\\"', "\n": "\\n", "\r": "\\r", "\t": "\\t"}
)


def escape(passage: str) -> str:
    return passage.translate(ESCAPES)


def main() -> int:
    data = sys.stdin.buffer.read()
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        print("longest: the input isn't valid UTF-8", file=sys.stderr)
        return 1
    text = text.removesuffix("\n").removesuffix("\r") if text.endswith("\n") else text
    chars = [ord(c) for c in text]
    n = len(chars)
    print(f"text: {n} {'character' if n == 1 else 'characters'}")

    # If a passage of length L comes twice, so do its first L - 1 characters, so the
    # lengths that repeat are 0 to some best. A binary search finds the best with about
    # log2(n) tests, each a pass over the text.
    low, high = 0, n - 1  # low repeats, and nothing longer than high can
    while low < high:
        mid = (low + high + 1) // 2
        if repeats(chars, mid):
            low = mid
        else:
            high = mid - 1
    if low == 0:
        print("longest repeat: none")
        return 0
    first, count = longest(chars, low)
    print(
        f"longest repeat: {low} {'character' if low == 1 else 'characters'}, "
        f"{count} times, first at {first + 1}"
    )
    print(f'"{escape(text[first : first + low])}"')
    return 0


if __name__ == "__main__":
    sys.exit(main())
