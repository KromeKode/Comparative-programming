# Reads whole numbers, one on each line, and prints them in order. It reads each number
# with C's strtol, and sorts them with C's qsort, so that every version of this program,
# in every language, calls the same two C functions. A line that strtol doesn't take
# whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
# status is then 1. Blank lines are skipped.
import ctypes
import errno
import sys

# CDLL(None) is the program itself, with the C library that it's linked to. use_errno
# gives each call a private copy of errno, which set_errno and get_errno reach.
libc = ctypes.CDLL(None, use_errno=True)

# ctypes can't read C's headers, so each function's types are written out here. Without
# them, ctypes guesses int for everything, which cuts a long in half.
strtol = libc.strtol
strtol.argtypes = [
    ctypes.POINTER(ctypes.c_char),
    ctypes.POINTER(ctypes.POINTER(ctypes.c_char)),
    ctypes.c_int,
]
strtol.restype = ctypes.c_long

# The type of a pointer to a C function that takes two pointers to long and returns int.
Compare = ctypes.CFUNCTYPE(
    ctypes.c_int, ctypes.POINTER(ctypes.c_long), ctypes.POINTER(ctypes.c_long)
)
qsort = libc.qsort
qsort.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_size_t, Compare]
qsort.restype = None


def compare_longs(a, b) -> int:
    # a[0] reads the long that a points at.
    return (a[0] > b[0]) - (a[0] < b[0])


# The C function that calls compare_longs. It must stay alive while C can call it, so it
# is a global, not made anew in the call to qsort.
COMPARE_LONGS = Compare(compare_longs)


def parse(line: bytes) -> int:
    # A buffer of C chars, with a '\0' after the bytes. A '\0' in the line stops strtol
    # early, so the length that strtol used is checked against the line's.
    text = ctypes.create_string_buffer(line)
    end = ctypes.POINTER(ctypes.c_char)()
    ctypes.set_errno(0)
    value = strtol(text, ctypes.byref(end), 10)
    error = ctypes.get_errno()
    # Pointers are addresses, so the distance between two is a subtraction.
    used = ctypes.cast(end, ctypes.c_void_p).value - ctypes.addressof(text)
    if used == 0 or used != len(line):
        raise ValueError("not a whole number")
    if error == errno.ERANGE:
        raise ValueError("out of range")
    return value


def main() -> int:
    numbers: list[int] = []
    status = 0
    # Bytes, not text, since a C string is bytes. split(b"\n") rather than splitlines(),
    # which would also split at "\r" and other characters.
    lines = sys.stdin.buffer.read().split(b"\n")
    if lines[-1] == b"":
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix(b"\r")
        if not line:
            continue
        try:
            numbers.append(parse(line))
        except ValueError as problem:
            print(f"sortnums: line {number}: {problem}", file=sys.stderr)
            status = 1
    # An array of C longs, which C can sort in place, and Python then reads back.
    array = (ctypes.c_long * len(numbers))(*numbers)
    qsort(array, len(array), ctypes.sizeof(ctypes.c_long), COMPARE_LONGS)
    for value in array:
        print(value)
    return status


if __name__ == "__main__":
    sys.exit(main())
