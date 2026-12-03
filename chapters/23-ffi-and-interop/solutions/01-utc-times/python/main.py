import ctypes
import re
import sys

libc = ctypes.CDLL(None)


# struct tm, as glibc and macOS lay it out: nine ints, then two fields that POSIX
# doesn't name but both have. gmtime_r writes all of it, so it must all be here.
class Tm(ctypes.Structure):
    _fields_ = [
        ("tm_sec", ctypes.c_int),
        ("tm_min", ctypes.c_int),
        ("tm_hour", ctypes.c_int),
        ("tm_mday", ctypes.c_int),
        ("tm_mon", ctypes.c_int),
        ("tm_year", ctypes.c_int),
        ("tm_wday", ctypes.c_int),
        ("tm_yday", ctypes.c_int),
        ("tm_isdst", ctypes.c_int),
        ("tm_gmtoff", ctypes.c_long),
        ("tm_zone", ctypes.c_char_p),
    ]


# time_t is 64 bits on 64-bit Linux and macOS.
time_t = ctypes.c_int64

gmtime_r = libc.gmtime_r
gmtime_r.argtypes = [ctypes.POINTER(time_t), ctypes.POINTER(Tm)]
gmtime_r.restype = ctypes.POINTER(Tm)
strftime = libc.strftime
strftime.argtypes = [
    ctypes.c_char_p,
    ctypes.c_size_t,
    ctypes.c_char_p,
    ctypes.POINTER(Tm),
]
strftime.restype = ctypes.c_size_t

# An optional '-' and ASCII digits, a space, and the format. int() alone would take
# spaces, '+', '_', and other scripts' digits.
LINE = re.compile(rb"(-?[0-9]+) (.*)", re.DOTALL)


class Problem(Exception):
    pass


def format_time(line: bytes) -> bytes:
    match = LINE.fullmatch(line)
    if match is None:
        raise Problem("expected SECONDS FORMAT")
    seconds = int(match[1])
    if not -(2**63) <= seconds < 2**63:
        raise Problem("expected SECONDS FORMAT")
    tm = Tm()
    if not gmtime_r(ctypes.byref(time_t(seconds)), ctypes.byref(tm)):
        raise Problem("out of range")
    # strftime returns 0 both when the result doesn't fit and when it's empty, so the
    # format gets an "x" in front, which makes it never empty, and the result loses it.
    marked = b"x" + match[2]
    size = 64
    while True:
        buffer = ctypes.create_string_buffer(size)
        n = strftime(buffer, size, marked, ctypes.byref(tm))
        if n > 0:
            return buffer.raw[1:n]
        size *= 2


def main() -> int:
    status = 0
    lines = sys.stdin.buffer.read().split(b"\n")
    if lines[-1] == b"":
        lines.pop()
    for number, line in enumerate(lines, 1):
        line = line.removesuffix(b"\r")
        if not line:
            continue
        try:
            text = format_time(line)
        except Problem as problem:
            sys.stdout.flush()
            print(f"utctime: line {number}: {problem}", file=sys.stderr)
            status = 1
            continue
        sys.stdout.buffer.write(text + b"\n")
    return status


if __name__ == "__main__":
    sys.exit(main())
