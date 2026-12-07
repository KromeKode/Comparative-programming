# A hash table with open addressing: every key is in the slots array itself, and a key
# whose slot is taken goes in the next free one. It reads commands, one a line, to set,
# get, and delete keys, and to show how full the table is and where each key went.
import re
import sys

FIRST_CAPACITY = 8
EXPECTED = "expected set KEY VALUE, get KEY, del KEY, stats, or dump"


class Tombstone:
    """What a deleted key leaves in its slot."""


TOMBSTONE = Tombstone()
type Slot = tuple[str, str] | Tombstone | None  # a key and its value, or no key


def fnv1a(key: str) -> int:
    """The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03."""
    h = 2166136261
    for b in key.encode():
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


class Table:
    def __init__(self) -> None:
        self.slots: list[Slot] = [None] * FIRST_CAPACITY
        self.size = 0  # how many keys are set
        self.tombstones = 0

    def start(self, key: str) -> int:
        """The slot to look in first. The capacity is a power of two, so the hash's low
        bits pick it."""
        return fnv1a(key) & (len(self.slots) - 1)

    def find(self, key: str) -> tuple[int, int | None]:
        """Looks at the slots from the key's start, one after another, around to slot 0
        after the last, until the key or an empty slot. Returns where it stopped, and
        the first tombstone on the way, if there was one."""
        mask = len(self.slots) - 1
        s = self.start(key)
        tombstone = None
        while (slot := self.slots[s]) is not None:
            if slot is TOMBSTONE:
                if tombstone is None:
                    tombstone = s
            elif isinstance(slot, tuple) and slot[0] == key:
                break
            s = (s + 1) & mask
        return s, tombstone

    def get(self, key: str) -> str | None:
        slot = self.slots[self.find(key)[0]]
        return slot[1] if isinstance(slot, tuple) else None

    def set(self, key: str, value: str) -> None:
        s, tombstone = self.find(key)
        if self.slots[s] is not None:  # the key is set: change its value where it is
            self.slots[s] = (key, value)
            return
        self.size += 1
        if tombstone is not None:  # take the first tombstone on the way
            self.slots[tombstone] = (key, value)
            self.tombstones -= 1
            return
        self.slots[s] = (key, value)
        # Tombstones count: a table full of them has no empty slot to stop a search.
        capacity = len(self.slots)
        if (self.size + self.tombstones) * 4 > capacity * 3:
            self.rebuild(capacity * 2 if self.size * 2 > capacity else capacity)

    def rebuild(self, capacity: int) -> None:
        """Puts every key in a new array of slots, in the order of the old slots, and
        leaves the tombstones behind."""
        old = self.slots
        self.slots = [None] * capacity
        self.tombstones = 0
        for slot in old:
            if isinstance(slot, tuple):
                s = self.start(slot[0])
                while self.slots[s] is not None:
                    s = (s + 1) & (capacity - 1)
                self.slots[s] = slot

    def delete(self, key: str) -> bool:
        s, _ = self.find(key)
        if self.slots[s] is None:
            return False
        self.slots[s] = TOMBSTONE  # an empty slot would cut off the keys after it
        self.size -= 1
        self.tombstones += 1
        return True

    def longest_probe(self) -> int:
        """How many slots a get looks at for the key furthest from its start."""
        mask = len(self.slots) - 1
        return max(
            (
                ((s - self.start(slot[0])) & mask) + 1
                for s, slot in enumerate(self.slots)
                if isinstance(slot, tuple)
            ),
            default=0,
        )


def main() -> int:
    table = Table()
    status = 0
    try:
        text = sys.stdin.buffer.read().decode()
    except UnicodeDecodeError:
        print("table: the input isn't valid UTF-8", file=sys.stderr)
        return 1
    # split("\n") breaks lines only at \n, where splitlines would also break them at a
    # lone \r, and at the likes of U+2028.
    lines = text.split("\n")
    if lines[-1] == "":
        lines.pop()  # the input ended with a newline, or was empty
    for number, line in enumerate(lines, 1):
        words = re.split(r"[ \t]+", line.removesuffix("\r").strip(" \t"))
        match words:
            case [""]:
                pass  # a blank line
            case ["set", key, value]:
                table.set(key, value)
            case ["get", key]:
                value = table.get(key)
                print(f"{key} is not set" if value is None else f"{key} = {value}")
            case ["del", key]:
                if not table.delete(key):
                    print(f"{key} is not set")
            case ["stats"]:
                print(
                    f"size {table.size}, capacity {len(table.slots)}, "
                    f"tombstones {table.tombstones}, "
                    f"longest probe {table.longest_probe()}"
                )
            case ["dump"]:
                for s, slot in enumerate(table.slots):
                    if isinstance(slot, tuple):
                        print(f"{s}: {slot[0]} = {slot[1]}")
                    elif slot is TOMBSTONE:
                        print(f"{s}: (tombstone)")
            case _:
                print(f"table: line {number}: {EXPECTED}", file=sys.stderr)
                status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
