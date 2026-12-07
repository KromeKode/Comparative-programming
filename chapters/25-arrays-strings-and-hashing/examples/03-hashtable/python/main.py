# Counts the words of its input with a hash table of its own: an array of buckets, each
# a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
# and one with a poor hash, the sum of the bytes, and prints the most common words, and
# how long the chains got with each.
import re
import sys
from collections.abc import Callable

FIRST_BUCKETS = 8
SHOWN = 5  # how many of the most common words to print


def fnv1a(key: bytes) -> int:
    """The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply."""
    h = 2166136261
    for b in key:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF  # & keeps the 32 bits that C would
    return h


def byte_sum(key: bytes) -> int:
    """A poor hash: words with the same letters, in any order, add up the same."""
    return sum(key)


class Entry:
    def __init__(self, key: bytes, first: int) -> None:
        self.key = key
        self.count = 0
        self.first = first  # where the word first appeared, to break ties


class ChainedTable:
    """A hash table that counts keys. Each bucket is a list of the entries whose hash
    picks it, and the table doubles its buckets when there are more keys than buckets."""

    def __init__(self, hash: Callable[[bytes], int]) -> None:
        self.hash = hash
        self.buckets: list[list[Entry]] = [[] for _ in range(FIRST_BUCKETS)]
        self.size = 0

    def bucket(self, key: bytes) -> list[Entry]:
        # The number of buckets is a power of two, so the hash's low bits pick one:
        # h & (n - 1) is h % n, without a division.
        return self.buckets[self.hash(key) & (len(self.buckets) - 1)]

    def add(self, key: bytes, position: int) -> None:
        chain = self.bucket(key)
        for entry in chain:
            if entry.key == key:
                entry.count += 1
                return
        entry = Entry(key, position)
        entry.count = 1
        chain.append(entry)
        self.size += 1
        if self.size > len(self.buckets):
            self.grow()

    def grow(self) -> None:
        # Every key's bucket depends on how many buckets there are, so every entry
        # moves. That's O(n), but it happens each time the size doubles, so it adds
        # O(1) to each add on average, as with a growing list.
        old = self.buckets
        self.buckets = [[] for _ in range(2 * len(old))]
        for chain in old:
            for entry in chain:
                self.bucket(entry.key).append(entry)

    def entries(self) -> list[Entry]:
        return [entry for chain in self.buckets for entry in chain]

    def report(self) -> str:
        used = sum(1 for chain in self.buckets if chain)
        longest = max(len(chain) for chain in self.buckets)
        # Finding the k-th key of a chain looks at k entries, so finding all the keys in
        # a chain of n takes 1 + 2 + ... + n steps.
        steps = sum(len(chain) * (len(chain) + 1) // 2 for chain in self.buckets)
        return (
            f"{len(self.buckets)} buckets, {used} in use, longest chain {longest}, "
            f"{steps} {'step' if steps == 1 else 'steps'} to find every word"
        )


def main() -> None:
    # The input is UTF-8, and the tables hash the bytes of each word.
    keys = [word for word in re.split(rb"[ \t\r\n]+", sys.stdin.buffer.read()) if word]
    good, poor = ChainedTable(fnv1a), ChainedTable(byte_sum)
    for position, key in enumerate(keys):
        good.add(key, position)
        poor.add(key, position)

    print(f"words: {len(keys)}, different: {good.size}")
    ranked = sorted(good.entries(), key=lambda e: (-e.count, e.first))
    if ranked:
        shown = [f"{e.key.decode()} ({e.count})" for e in ranked[:SHOWN]]
        print(f"most common: {', '.join(shown)}")
    print(f"FNV-1a: {good.report()}")
    print(f"sum of bytes: {poor.report()}")


if __name__ == "__main__":
    main()
