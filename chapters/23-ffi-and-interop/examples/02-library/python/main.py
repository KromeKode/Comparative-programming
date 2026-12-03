# Counts the words in its input, with the C library tally, and prints how many there
# were, how many were different, and the ten most common, with how often each came.
# tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
# makes the exit status 1.
import ctypes
import sys

# dlopen, which CDLL calls, looks for a bare file name in the folders that
# LD_LIBRARY_PATH lists (DYLD_LIBRARY_PATH on macOS), and then in the system's.
lib = ctypes.CDLL("libtally.dylib" if sys.platform == "darwin" else "libtally.so")


# An opaque type: Python only ever holds pointers to it.
class Tally(ctypes.Structure):
    pass


# ctypes lays the fields out as C does, with the same padding.
class TallyEntry(ctypes.Structure):
    _fields_ = [
        ("word", ctypes.c_char_p),
        ("length", ctypes.c_uint32),
        ("count", ctypes.c_uint64),
    ]


TALLY_OK, TALLY_INVALID_UTF8, TALLY_NO_MEMORY = 0, 1, 2

# The declarations from tally.h, by hand. Without restype, ctypes would take each
# pointer that a function returns for an int, and cut it to 32 bits.
TallyPointer = ctypes.POINTER(Tally)
lib.tally_new.argtypes = []
lib.tally_new.restype = TallyPointer
lib.tally_free.argtypes = [TallyPointer]
lib.tally_free.restype = None
lib.tally_add.argtypes = [
    TallyPointer,
    ctypes.c_char_p,
    ctypes.c_size_t,
    ctypes.POINTER(ctypes.c_size_t),
]
lib.tally_add.restype = ctypes.c_int
lib.tally_total.argtypes = [TallyPointer]
lib.tally_total.restype = ctypes.c_uint64
lib.tally_distinct.argtypes = [TallyPointer]
lib.tally_distinct.restype = ctypes.c_size_t
lib.tally_top.argtypes = [TallyPointer, ctypes.POINTER(TallyEntry), ctypes.c_size_t]
lib.tally_top.restype = ctypes.c_size_t
lib.tally_error.argtypes = [ctypes.c_int]
lib.tally_error.restype = ctypes.c_char_p


class TallyError(Exception):
    def __init__(self, code: int, offset: int) -> None:
        super().__init__(lib.tally_error(code).decode())
        self.offset = offset


class WordCount:
    """Owns a C Tally, and frees it at the end of a with block, or in close."""

    def __init__(self) -> None:
        self._tally = lib.tally_new()
        if not self._tally:  # a NULL pointer is false
            raise MemoryError

    def __enter__(self) -> "WordCount":
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def close(self) -> None:
        if self._tally:
            lib.tally_free(self._tally)
            self._tally = None

    def add(self, text: bytes) -> None:
        offset = ctypes.c_size_t()
        # ctypes passes a pointer to the bytes object's own memory, with no copy.
        code = lib.tally_add(self._tally, text, len(text), ctypes.byref(offset))
        if code == TALLY_NO_MEMORY:
            raise MemoryError
        if code != TALLY_OK:
            raise TallyError(code, offset.value)

    def total(self) -> int:
        return lib.tally_total(self._tally)

    def distinct(self) -> int:
        return lib.tally_distinct(self._tally)

    def top(self, capacity: int) -> list[tuple[str, int]]:
        entries = (TallyEntry * capacity)()
        n = lib.tally_top(self._tally, entries, capacity)
        # Reading a c_char_p field copies the C string into a bytes object, so the words
        # outlive the Tally.
        return [(e.word.decode(), e.count) for e in entries[:n]]


def main() -> int:
    status = 0
    with WordCount() as words:
        # Bytes, since tally checks the UTF-8 itself.
        lines = sys.stdin.buffer.read().split(b"\n")
        if lines[-1] == b"":
            lines.pop()
        for number, line in enumerate(lines, 1):
            try:
                words.add(line)
            except TallyError as error:
                print(
                    f"tally: line {number}, byte {error.offset + 1}: {error}",
                    file=sys.stderr,
                )
                status = 1
        print(f"words: {words.total()}, different: {words.distinct()}")
        for word, count in words.top(10):
            print(f"{count} {word}")
    return status


if __name__ == "__main__":
    sys.exit(main())
