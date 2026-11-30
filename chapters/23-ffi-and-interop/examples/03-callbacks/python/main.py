# Fills in a template. The input starts with values, one name=value on each line, and
# after the first blank line is the template, in which each {{name}} is replaced with
# its value, by the C library template, which calls back into this program for each
# one. A mistake gets a message on stderr, with its line and column, and the exit
# status is then 1.
import ctypes
import sys

lib = ctypes.CDLL("libtemplate.dylib" if sys.platform == "darwin" else "libtemplate.so")


class TemplateOutput(ctypes.Structure):
    pass


class TemplateError(ctypes.Structure):
    _fields_ = [
        ("code", ctypes.c_int),
        ("line", ctypes.c_uint32),
        ("column", ctypes.c_uint32),
    ]


TEMPLATE_LOOKUP_FAILED = 3

# The type of the callback. The name is a pointer to bytes with no '\0' after them, so
# it's a POINTER(c_char), which string_at can read a given length of; a c_char_p would
# read on to the next '\0'.
TemplateLookup = ctypes.CFUNCTYPE(
    ctypes.c_int,
    ctypes.c_void_p,
    ctypes.POINTER(ctypes.c_char),
    ctypes.c_size_t,
    ctypes.POINTER(TemplateOutput),
)

lib.template_write.argtypes = [
    ctypes.POINTER(TemplateOutput),
    ctypes.c_char_p,
    ctypes.c_size_t,
]
lib.template_write.restype = None
lib.template_render.argtypes = [
    ctypes.c_char_p,
    ctypes.c_size_t,
    TemplateLookup,
    ctypes.c_void_p,
    ctypes.POINTER(ctypes.c_size_t),
    ctypes.POINTER(TemplateError),
]
# A c_void_p, not a c_char_p: ctypes would copy a c_char_p result into bytes, and lose
# the pointer that template_free needs.
lib.template_render.restype = ctypes.c_void_p
lib.template_free.argtypes = [ctypes.c_void_p]
lib.template_free.restype = None
lib.template_error.argtypes = [ctypes.c_int]
lib.template_error.restype = ctypes.c_char_p


class RenderError(Exception):
    def __init__(self, line: int, column: int, message: str) -> None:
        super().__init__(message)
        self.line, self.column = line, column


def render(text: bytes, values: dict[bytes, bytes]) -> bytes:
    missing = b""

    # A closure: it reads values, and sets missing, so it needs no context pointer, and
    # the void * that template_render passes it is None. If a callback raises an
    # exception, ctypes prints it and returns 0 to C, as if all were well, so a callback
    # that can fail catches its own exceptions, and returns 1. This one can't fail.
    def lookup(_context, name, length, out) -> int:
        nonlocal missing
        key = ctypes.string_at(name, length)
        if key not in values:
            missing = key
            return 1
        value = values[key]
        lib.template_write(out, value, len(value))
        return 0

    # The C function pointer, which must stay alive while C can call it: here, until
    # template_render returns, which the variable sees to.
    callback = TemplateLookup(lookup)
    length = ctypes.c_size_t()
    error = TemplateError()
    result = lib.template_render(
        text, len(text), callback, None, ctypes.byref(length), ctypes.byref(error)
    )
    if not result:
        if error.code == TEMPLATE_LOOKUP_FAILED:
            message = f'no value for "{missing.decode(errors="replace")}"'
        else:
            message = lib.template_error(error.code).decode()
        raise RenderError(error.line, error.column, message)
    try:
        return ctypes.string_at(result, length.value)
    finally:
        lib.template_free(result)


def main() -> int:
    data = sys.stdin.buffer.read()
    values: dict[bytes, bytes] = {}
    at = lines = status = 0  # lines: the number of lines before the template
    while at < len(data):
        end = data.find(b"\n", at)
        if end == -1:
            end = len(data)
        line = data[at:end].removesuffix(b"\r")
        at = min(end + 1, len(data))
        lines += 1
        if not line:
            break
        name, equals, value = line.partition(b"=")
        if not equals:
            print(f"render: line {lines}: expected name=value", file=sys.stderr)
            status = 1
            continue
        values[name] = value  # later values win
    if status:
        return status
    try:
        result = render(data[at:], values)
    except RenderError as error:
        print(
            f"render: line {lines + error.line}, column {error.column}: {error}",
            file=sys.stderr,
        )
        return 1
    sys.stdout.buffer.write(result)
    return 0


if __name__ == "__main__":
    sys.exit(main())
