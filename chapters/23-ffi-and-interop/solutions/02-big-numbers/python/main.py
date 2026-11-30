import ctypes
import sys

lib = ctypes.CDLL("libbig.dylib" if sys.platform == "darwin" else "libbig.so")


class Big(ctypes.Structure):
    pass


BigPointer = ctypes.POINTER(Big)
BIG_OK, BIG_SYNTAX = 0, 1

lib.big_parse.argtypes = [
    ctypes.c_char_p,
    ctypes.c_size_t,
    ctypes.POINTER(BigPointer),
    ctypes.POINTER(ctypes.c_size_t),
]
lib.big_parse.restype = ctypes.c_int
lib.big_from_u64.argtypes = [ctypes.c_uint64]
lib.big_from_u64.restype = BigPointer
lib.big_add.argtypes = [BigPointer, BigPointer]
lib.big_add.restype = BigPointer
lib.big_mul.argtypes = [BigPointer, BigPointer]
lib.big_mul.restype = BigPointer
# A c_void_p, not a c_char_p, which ctypes would copy into bytes, losing the pointer that
# big_free_string needs.
lib.big_to_string.argtypes = [BigPointer]
lib.big_to_string.restype = ctypes.c_void_p
lib.big_free_string.argtypes = [ctypes.c_void_p]
lib.big_free_string.restype = None
lib.big_free.argtypes = [BigPointer]
lib.big_free.restype = None
lib.big_live.argtypes = []
lib.big_live.restype = ctypes.c_size_t
lib.big_error.argtypes = [ctypes.c_int]
lib.big_error.restype = ctypes.c_char_p


class Number:
    """Owns a Big, which close frees. Python frees an object when nothing refers to it,
    but only CPython does that at once, and a cycle waits for the collector, so the Big
    is freed by hand, here with a with block."""

    def __init__(self, big) -> None:
        if not big:
            raise MemoryError
        self._big = big

    @staticmethod
    def parse(text: bytes) -> "Number":
        big = BigPointer()
        offset = ctypes.c_size_t()
        code = lib.big_parse(text, len(text), ctypes.byref(big), ctypes.byref(offset))
        if code == BIG_SYNTAX:
            raise ValueError(offset.value)
        if code != BIG_OK:
            raise MemoryError
        return Number(big)

    def __add__(self, other: "Number") -> "Number":
        return Number(lib.big_add(self._big, other._big))

    def __mul__(self, other: "Number") -> "Number":
        return Number(lib.big_mul(self._big, other._big))

    def __str__(self) -> str:
        text = lib.big_to_string(self._big)
        if not text:
            raise MemoryError
        try:
            return ctypes.string_at(text).decode()
        finally:
            lib.big_free_string(text)

    def close(self) -> None:
        lib.big_free(self._big)
        self._big = None

    def __enter__(self) -> "Number":
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()


def main() -> int:
    status = 0
    total = Number(lib.big_from_u64(0))
    product = Number(lib.big_from_u64(1))
    try:
        lines = sys.stdin.buffer.read().split(b"\n")
        if lines[-1] == b"":
            lines.pop()
        for number, line in enumerate(lines, 1):
            line = line.removesuffix(b"\r")
            if not line:
                continue
            try:
                value = Number.parse(line)
            except ValueError as error:
                message = lib.big_error(BIG_SYNTAX).decode()
                column = error.args[0] + 1
                print(
                    f"bigsum: line {number}, column {column}: {message}",
                    file=sys.stderr,
                )
                status = 1
                continue
            # Each operation makes a new Big, so the old ones are freed once the new are.
            with value:
                new_total, new_product = total + value, product * value
            total.close()
            product.close()
            total, product = new_total, new_product
        print(f"sum: {total}")
        print(f"product: {product}")
    finally:
        total.close()
        product.close()
    print(f"live: {lib.big_live()}")
    return status


if __name__ == "__main__":
    sys.exit(main())
