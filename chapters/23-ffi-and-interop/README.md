# Chapter 23: FFI and interop

Chapter 22 parsed text with nothing but each language's own library. Most of the code
that a program runs isn't in its own language, though: the operating system, the C
library, SQLite, zlib, OpenSSL, and the drivers under most database clients are written
in C, or present themselves as C. This chapter is about the boundary, and calling a
function written in another language through a **foreign function interface**, or FFI.
Every language here can call C, and C is the one language that they can all call, so C's
rules for calling a function are how languages talk to each other. The chapter writes
three programs in all nine languages: a sorter that calls the C library's `strtol` and
`qsort`; a word counter that uses `tally`, a small C library of the chapter's own; and a
template filler that uses another, which calls back into the program for each value.
What they show is what changes at the boundary: types that have to be written out by
hand, because nothing checks them; strings that have to become bytes with a `'\0'` after
them; memory that the garbage collector can't see; errors that travel as numbers and
through `errno`; and exceptions, which mustn't cross at all.

**Languages:** all nine · **Time:** about 3 hours

| You will learn | Why it matters later |
| --- | --- |
| What the C ABI is, and what can and can't cross it | SQLite from code (chapter 34), where most languages' drivers are wrappers around SQLite's C library |
| Declaring C functions and types, from headers or by hand | Game loop and rendering with raylib (chapter 45), a C library that C, Go, Python, and Rust call |
| Strings, structs, arrays, and pointers across the boundary, and who frees what | Linked lists, stacks, queues (chapter 26), where pointers and who owns them come back |
| Errors as return codes, out-parameters, and `errno` | HTTP from sockets (chapter 36), whose system calls report errors through `errno` |
| Callbacks, contexts, and closures that C can call | GUI and desktop apps (chapter 49), whose toolkits call back into the program for every event |
| Building a shared library, and how a program finds it | Game engines and ECS (chapter 47), whose engines are libraries that the game links to |

---

## 23.1 The concept: a common way to call

A compiled function is machine code at an address, and a call is a jump to it. For the
call to work, the caller and the function have to agree on things that the source code
doesn't say: which registers or stack slots hold the arguments, where the result comes
back, which registers the function may change, how big an `int` is, and where each field
of a struct sits. Those agreements are an **application binary interface**, or ABI, and
the part about calls is the **calling convention**. On 64-bit Linux and macOS, it's the
System V AMD64 ABI on x86, and AAPCS64 on ARM: in the first, the first six whole-number
or pointer arguments go in the registers `rdi`, `rsi`, `rdx`, `rcx`, `r8`, and `r9`, and
the result comes back in `rax`.

Each language has an ABI of its own for calls between its own functions, and most don't
promise to keep it: Rust's changes between compiler versions, C++'s differs between GCC
and MSVC, and Go's passes arguments in its own registers. C's is different. It's written
down for each platform, it hasn't changed in decades, and the operating system's own
libraries use it, so every language's compiler or runtime knows how to make a C call.
That makes C the common language of calls: a library that offers C functions can be used
from anywhere, and a language that wants to offer its functions to others offers them as
C functions.

Calling C from another language takes three things:

- **The function's address.** A library is a file of compiled code, and its **symbol
  table** maps names, such as `strtol`, to addresses. A **linker** looks names up when
  the program is built, and the **dynamic loader** fills in the addresses of shared
  libraries when it starts. A program can also load a library while it runs, with
  `dlopen`, and look a name up with `dlsym`.
- **Its type.** The address says nothing about the arguments, so the caller has to know
  that `strtol` takes a pointer, a pointer to a pointer, and an `int`, and returns a
  `long`. C gets that from a header. Other languages get it from a header too, by
  reading it with a C compiler, or from a declaration written in their own syntax, which
  nothing checks against the library.
- **A conversion for each value.** A Python `int`, a JavaScript string, and a Kotlin
  `ByteArray` aren't C values, so each argument has to be turned into one, and each
  result back.

The languages here do it in two ways. **At compile time**, C++, Rust, and Go compile the
call as C would: the compiler knows the C types, emits the call with C's convention, and
the linker finds the function. **At run time**, Python's ctypes, JavaScript's Koffi,
Dart's `dart:ffi`, and Java's `java.lang.foreign`, which Kotlin uses, load the library
with `dlopen`, look up the function with `dlsym`, and build the call from a description
of its types, either with a library such as libffi or by generating a small piece of
machine code for it.

What can cross is what C has: integers, floating-point numbers, pointers, and structs of
those. What can't cross is everything that C doesn't have:

- **Garbage-collected objects.** C can't hold a reference to a Python object, a Dart
  list, or a Java array, since the collector doesn't know about C's copy, and in Dart
  and Java may move the object. So values are copied into memory that C can use, or
  passed as a handle, a number that stands for an object on one side.
- **Strings with lengths.** A C string is bytes ending with `'\0'`, so every string is
  encoded, usually as UTF-8, and given a `'\0'`, or passed as a pointer and a length.
- **Ownership.** A C pointer doesn't say who frees what it points at, so the header's
  comments do, and each language has to follow them by hand.
- **Exceptions and panics.** C's frames have no way to be unwound, so an exception that
  reaches C crashes the program, or worse, as section 23.8 shows.
- **Closures.** A C function pointer is an address and nothing else, so a function that
  needs data takes it as an extra argument, a `void *` **context**, which C passes back.

FFI isn't the only way for languages to work together. Two programs can talk through a
pipe or a socket, in JSON or another format, as chapter 21's programs did, and as
chapter 36's server does with its clients; that's slower, but each side keeps its own
memory and can crash on its own. WebAssembly runs C, Rust, or Go compiled into a sandbox
that JavaScript calls into, which is how a browser runs C safely. And the boundary can
be crossed the other way: section 23.9 shows how Rust, Go, and C++ offer functions as C
functions, so that C, or any language here, can call them.

---

## 23.2 What each language gives you

| Language | How it calls C | Where the C types come from | A string for C | Marked unsafe by |
| --- | --- | --- | --- | --- |
| C | It's C | Headers | `char *`, ending with `'\0'` | Nothing: all of C is |
| C++ | Directly, with the same headers, inside `extern "C"` | Headers | `std::string::c_str()` | Nothing, as in C |
| Rust | An `unsafe extern "C"` block, linked by `rustc` | Written by hand, or by bindgen from headers | `CString` to C, `CStr` from it | `unsafe` blocks, around every call |
| Go | cgo, which compiles C in a comment above `import "C"` | Headers, which cgo reads | `C.CString`, a copy in C's memory | `import "C"` and `unsafe.Pointer` |
| Python | ctypes, in the standard library, at run time | `argtypes` and `restype`, by hand | `bytes`, as a `c_char_p` | Nothing: a wrong type crashes the interpreter |
| JavaScript | Koffi, an npm package, at run time | C declarations, as strings | A `Buffer`, or a string, which Koffi encodes | Nothing |
| TypeScript | Koffi | The same strings, which TypeScript can't read | As JavaScript | Nothing |
| Dart | `dart:ffi`, in the SDK, at run time, and `package:ffi` | Classes and typedefs, by hand, or by ffigen from headers | `Pointer<Utf8>`, from `toNativeUtf8` | Nothing, though `Pointer` is typed |
| Kotlin | Java's `java.lang.foreign`, at run time | `FunctionDescriptor`s and layouts, by hand, or by jextract from headers | A `MemorySegment` of bytes | "Restricted" methods, which warn unless allowed |

Each language's FFI comes from its own makers, except JavaScript's. Node has no FFI of
its own: its way of calling C is a **native addon**, a library written in C or C++
against Node-API and compiled for each platform, and Koffi is such an addon, from npm,
with copies built for each platform, which calls any C function that it's given a
declaration for. Deno and Bun, two other JavaScript runtimes, have an FFI built in.
Java's FFI, the Foreign Function and Memory API, was a preview in Java 21, the version
this book uses, and is final from Java 22, which renamed a few of its methods, so the
Kotlin programs here use only the ones that kept their names. Kotlin/Native, which
compiles Kotlin to machine code rather than for the JVM, has an FFI of its own,
cinterop, which reads headers as cgo does.

The tools in the third column that write declarations from headers, bindgen for Rust,
ffigen for Dart, and jextract for Java, are what large bindings use, since a header such
as SQLite's has hundreds of functions. This chapter writes the declarations by hand, as
small bindings do, so that each one shows what the tool would have written.

---

## 23.3 Calling the C library

Example 01 reads whole numbers, one on each line, and prints them in order, as `sort -n`
would. It reads each one with the C library's `strtol`, and sorts them with its `qsort`,
which calls back into the program to compare two numbers. So each version declares two C
functions, turns a function of its own into a C function pointer, and gives C an array,
which C sorts in place. A line that `strtol` doesn't take whole gets a message on
standard error, and so does a number that doesn't fit in a C `long`:

```text
$ printf '42\n-7\n12abc\n99999999999999999999\n 3\n' | sortnums
sortnums: line 3: not a whole number
sortnums: line 4: out of range
-7
3
42
```

The last line, ` 3`, is a number, because `strtol` skips spaces before one. That's the C
library's rule, not the program's, and since every version calls the same function, all
nine agree on it.

**C**

```c
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
#define _POSIX_C_SOURCE 200809L  // for getline, from POSIX
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// qsort calls this with pointers to two elements of the array, as void *, and wants a
// number below, at, or above 0. (x > y) - (x < y) can't overflow, as x - y can.
static int compare_longs(const void *a, const void *b) {
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

int main(void) {
    long *numbers = NULL;
    size_t count = 0, capacity = 0;
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        // strtol says where it stopped in end, and sets errno to ERANGE when the number
        // doesn't fit, but never sets it to 0, so that's done first.
        char *end;
        errno = 0;
        long value = strtol(line, &end, 10);
        // A line with a '\0' in it stops strtol early, so end is checked against the
        // length that getline read, not against the first '\0'.
        if (end == line || end != line + length) {
            fprintf(stderr, "sortnums: line %ld: not a whole number\n", number);
            status = 1;
            continue;
        }
        if (errno == ERANGE) {
            fprintf(stderr, "sortnums: line %ld: out of range\n", number);
            status = 1;
            continue;
        }
        if (count == capacity) {
            capacity = capacity ? 2 * capacity : 16;
            long *grown = realloc(numbers, capacity * sizeof *numbers);
            if (grown == NULL) {
                fputs("sortnums: out of memory\n", stderr);
                return 1;
            }
            numbers = grown;
        }
        numbers[count++] = value;
    }
    free(line);
    if (count > 0) qsort(numbers, count, sizeof *numbers, compare_longs);
    for (size_t i = 0; i < count; i++) printf("%ld\n", numbers[i]);
    free(numbers);
    return status;
}
```

**C++**

```cpp
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

// C++ calls C with nothing in between: <cstdlib> declares strtol and qsort inside
// extern "C" { ... }, which tells the compiler to use C's names and C's calling
// convention for them. Both are also in namespace std.
namespace {

// qsort wants a pointer to a function. Strictly, the function should have C's language
// linkage, extern "C", but GCC, Clang, and MSVC call C++ functions the same way, so a
// plain function, or a lambda that captures nothing, works.
int compare_longs(const void *a, const void *b) {
    long x = *static_cast<const long *>(a), y = *static_cast<const long *>(b);
    return (x > y) - (x < y);
}

}  // namespace

int main() {
    std::vector<long> numbers;
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        // c_str() gives a pointer to the characters followed by a '\0', which is what C
        // means by a string. It lives as long as line does and line doesn't change.
        const char *text = line.c_str();
        char *end = nullptr;
        errno = 0;
        long value = std::strtol(text, &end, 10);
        // A std::string can hold a '\0', which stops strtol early, so end is checked
        // against the string's own length.
        if (end == text || end != text + line.size()) {
            std::cerr << "sortnums: line " << number << ": not a whole number\n";
            status = 1;
            continue;
        }
        if (errno == ERANGE) {
            std::cerr << "sortnums: line " << number << ": out of range\n";
            status = 1;
            continue;
        }
        numbers.push_back(value);
    }
    // A vector's elements are one array, as C's are, and data() points at the first.
    std::qsort(numbers.data(), numbers.size(), sizeof(long), compare_longs);
    for (long value : numbers) std::cout << value << '\n';
    return status;
}
```

**Rust**

```rust
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
use std::ffi::{CString, c_char, c_int, c_long, c_void};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;

// The declarations that a C header would give. Rust can't check them against the C
// library, so the block is unsafe: if a type here is wrong, nothing says so, and the
// call goes wrong at run time. Rust links the C library into every program already.
unsafe extern "C" {
    fn strtol(text: *const c_char, end: *mut *mut c_char, base: c_int) -> c_long;
    fn qsort(
        base: *mut c_void,
        count: usize,
        size: usize,
        compare: extern "C" fn(*const c_void, *const c_void) -> c_int,
    );
    // errno is a macro in C, for a variable of each thread's own, and C libraries give a
    // function that returns its address. glibc's and Apple's have different names.
    #[cfg_attr(target_os = "linux", link_name = "__errno_location")]
    #[cfg_attr(target_os = "macos", link_name = "__error")]
    fn errno_location() -> *mut c_int;
}

const ERANGE: c_int = 34; // the same on Linux and macOS

// extern "C" gives the function C's calling convention, so that C can call it. A panic
// mustn't leave it, since C's frames can't be unwound; this one can't panic.
extern "C" fn compare_longs(a: *const c_void, b: *const c_void) -> c_int {
    // SAFETY: qsort passes pointers to two elements of the array of c_long below.
    let (x, y) = unsafe { (*(a as *const c_long), *(b as *const c_long)) };
    x.cmp(&y) as c_int
}

enum Problem {
    NotANumber,
    OutOfRange,
}

fn parse(line: &[u8]) -> Result<c_long, Problem> {
    // CString adds the '\0' that C needs, and refuses text with a '\0' already in it,
    // which strtol would stop at.
    let text = CString::new(line).map_err(|_| Problem::NotANumber)?;
    let start = text.as_ptr();
    let mut end: *mut c_char = std::ptr::null_mut();
    // SAFETY: text is a valid C string, and end and errno are valid to write.
    let (value, errno) = unsafe {
        *errno_location() = 0;
        let value = strtol(start, &mut end, 10);
        (value, *errno_location())
    };
    // offset_from is the distance in elements, here bytes, from start to end.
    // SAFETY: end points into text, as strtol promises.
    let used = unsafe { end.offset_from(start) } as usize;
    if used == 0 || used != line.len() {
        Err(Problem::NotANumber)
    } else if errno == ERANGE {
        Err(Problem::OutOfRange)
    } else {
        Ok(value)
    }
}

fn main() -> ExitCode {
    let mut numbers: Vec<c_long> = Vec::new();
    let mut status = ExitCode::SUCCESS;
    // Lines as bytes, not as Strings, since a C string is bytes.
    for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
        let mut line = line.expect("sortnums: can't read stdin");
        if line.last() == Some(&b'\r') {
            line.pop();
        }
        if line.is_empty() {
            continue;
        }
        match parse(&line) {
            Ok(value) => numbers.push(value),
            Err(problem) => {
                let message = match problem {
                    Problem::NotANumber => "not a whole number",
                    Problem::OutOfRange => "out of range",
                };
                eprintln!("sortnums: line {}: {message}", number + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    // SAFETY: the pointer and count describe the Vec's elements, each of the size given,
    // and compare_longs reads two of them.
    unsafe {
        qsort(
            numbers.as_mut_ptr().cast(),
            numbers.len(),
            size_of::<c_long>(),
            compare_longs,
        );
    }
    let mut out = io::stdout().lock();
    for value in numbers {
        writeln!(out, "{value}").expect("sortnums: can't write stdout");
    }
    status
}
```

**Go**

```go
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
package main

// The comment just above `import "C"` is C, which cgo compiles, and whose declarations
// Go can then use as C.name. A file that exports Go functions to C may only declare
// things there, not define them.

/*
#include <stdlib.h>

// Written in Go, below, and exported to C by its //export comment.
int compareLongs(void *a, void *b);
*/
import "C"

import (
	"bufio"
	"bytes"
	"errors"
	"fmt"
	"io"
	"os"
	"syscall"
	"unsafe"
)

// qsort can't call a Go function value, only a C function, so cgo writes one, with
// this name, that calls into Go. It has to be a top-level function.
//
//export compareLongs
func compareLongs(a, b unsafe.Pointer) C.int {
	x, y := *(*C.long)(a), *(*C.long)(b)
	switch {
	case x < y:
		return -1
	case x > y:
		return 1
	}
	return 0
}

var (
	errNotANumber = errors.New("not a whole number")
	errOutOfRange = errors.New("out of range")
)

func parse(line []byte) (int64, error) {
	// A Go string isn't followed by a '\0', and C mustn't keep a pointer into Go's
	// memory, so C.CString copies it into memory from C's malloc, with a '\0' after it.
	// That memory is C's, and the garbage collector doesn't free it.
	text := C.CString(string(line))
	defer C.free(unsafe.Pointer(text))
	var end *C.char
	// Called with two results, a C function also returns errno, as an error. cgo sets
	// errno to 0 before the call, so a value is from this call.
	value, err := C.strtol(text, &end, 10)
	used := uintptr(unsafe.Pointer(end)) - uintptr(unsafe.Pointer(text))
	// A '\0' in the line stops strtol early, so used is checked against the length.
	if used == 0 || used != uintptr(len(line)) {
		return 0, errNotANumber
	}
	if errors.Is(err, syscall.ERANGE) {
		return 0, errOutOfRange
	}
	return int64(value), nil
}

func main() {
	var numbers []C.long
	status := 0
	in := bufio.NewReader(os.Stdin)
	for number := 1; ; number++ {
		line, err := in.ReadBytes('\n')
		if len(line) == 0 && err == io.EOF {
			break
		}
		line = bytes.TrimSuffix(bytes.TrimSuffix(line, []byte("\n")), []byte("\r"))
		if len(line) == 0 {
			continue
		}
		value, err := parse(line)
		if err != nil {
			fmt.Fprintf(os.Stderr, "sortnums: line %d: %v\n", number, err)
			status = 1
			continue
		}
		numbers = append(numbers, C.long(value))
	}
	if len(numbers) > 0 {
		// Go may pass C a pointer to Go memory for the length of a call, as long as
		// that memory holds no Go pointers. A slice's elements are one array, as C's are.
		C.qsort(unsafe.Pointer(&numbers[0]), C.size_t(len(numbers)),
			C.size_t(unsafe.Sizeof(numbers[0])), (*[0]byte)(C.compareLongs))
	}
	out := bufio.NewWriter(os.Stdout)
	for _, value := range numbers {
		fmt.Fprintln(out, value)
	}
	out.Flush()
	os.Exit(status)
}
```

**Python**

```python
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
```

**JavaScript**

```js
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
import { readFileSync } from "node:fs";
// Node can't call C on its own. Koffi, from npm, is a native addon that can: it reads
// each function's C declaration, from a string, and converts the arguments both ways.
import koffi from "koffi";

// load(null) is the program itself, Node, with the C library it's linked to.
const libc = koffi.load(null);
// _Out_ marks a pointer that C writes through: Koffi passes the address of a slot, and
// afterwards copies what C put there into the array that's passed for it.
const strtol = libc.func(
  "long strtol(const char *text, _Out_ void **end, int base)",
);
// The type of a function that C calls back, and of qsort, which takes a pointer to one.
const Compare = koffi.proto("int Compare(const void *a, const void *b)");
const qsort = libc.func(
  "void qsort(void *base, size_t count, size_t size, Compare *compare)",
);

const ERANGE = koffi.os.errno.ERANGE;

// C's long can hold more than a JavaScript number can exactly, so Koffi returns a BigInt
// for a long beyond 2 ** 53. This keeps every value a BigInt.
function parse(line) {
  // A Buffer is bytes, and C reads its bytes in place, so it needs a '\0' at the end.
  const text = Buffer.concat([line, Buffer.from([0])]);
  const end = [null];
  koffi.errno(0);
  const value = BigInt(strtol(text, end, 10));
  const errno = koffi.errno();
  // A '\0' in the line stops strtol early, so the length it used is checked.
  const used = Number(koffi.address(end[0]) - koffi.address(text));
  if (used === 0 || used !== line.length) throw new Error("not a whole number");
  if (errno === ERANGE) throw new Error("out of range");
  return value;
}

// Koffi turns a JavaScript function into a C function pointer for the length of the call
// that it's passed to. a and b are pointers, which decode reads as 64-bit integers.
function compareLongs(a, b) {
  const x = koffi.decode(a, "long"),
    y = koffi.decode(b, "long");
  return x < y ? -1 : x > y ? 1 : 0;
}

const numbers = [];
let status = 0;
// Bytes, not text, since a C string is bytes.
const input = readFileSync(0);
const lines = [];
for (let start = 0; start < input.length;) {
  let end = input.indexOf(0x0a, start);
  if (end === -1) end = input.length;
  lines.push(input.subarray(start, end));
  start = end + 1;
}
lines.forEach((line, i) => {
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) return;
  try {
    numbers.push(parse(line));
  } catch (problem) {
    process.stderr.write(`sortnums: line ${i + 1}: ${problem.message}\n`);
    status = 1;
  }
});
// A BigInt64Array is an array of 64-bit integers, laid out as C's array of long is on
// Linux and macOS, and Koffi passes C a pointer to its elements, which qsort sorts in place.
const array = BigInt64Array.from(numbers);
qsort(array, array.length, koffi.sizeof("long"), compareLongs);
process.stdout.write(array.join("\n") + (array.length ? "\n" : ""));
process.exitCode = status;
```

**TypeScript**

```ts
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
import { readFileSync } from "node:fs";
// Node can't call C on its own. Koffi, from npm, is a native addon that can: it reads
// each function's C declaration, from a string, and converts the arguments both ways.
import koffi from "koffi";

// load(null) is the program itself, Node, with the C library it's linked to.
const libc = koffi.load(null);
// TypeScript can't see the types in these strings: every function that Koffi makes is a
// KoffiFunction, which takes any arguments and returns any. The types are given below,
// in the functions that wrap the calls.
const strtol = libc.func(
  "long strtol(const char *text, _Out_ void **end, int base)",
);
const Compare = koffi.proto("int Compare(const void *a, const void *b)");
const qsort = libc.func(
  "void qsort(void *base, size_t count, size_t size, Compare *compare)",
);

const ERANGE = koffi.os.errno.ERANGE;

class ParseError extends Error {}

function parse(line: Buffer): bigint {
  // A Buffer is bytes, and C reads its bytes in place, so it needs a '\0' at the end.
  const text = Buffer.concat([line, Buffer.from([0])]);
  const end: [unknown] = [null];
  koffi.errno(0);
  const value = BigInt(strtol(text, end, 10) as number | bigint);
  const errno = koffi.errno();
  // A '\0' in the line stops strtol early, so the length it used is checked.
  const used = Number(koffi.address(end[0]) - koffi.address(text));
  if (used === 0 || used !== line.length)
    throw new ParseError("not a whole number");
  if (errno === ERANGE) throw new ParseError("out of range");
  return value;
}

// a and b are pointers, opaque to TypeScript, which decode reads as C longs.
function compareLongs(a: unknown, b: unknown): number {
  const x = koffi.decode.long(a),
    y = koffi.decode.long(b);
  return x < y ? -1 : x > y ? 1 : 0;
}

function lines(input: Buffer): Buffer[] {
  const result: Buffer[] = [];
  for (let start = 0; start < input.length;) {
    let end = input.indexOf(0x0a, start);
    if (end === -1) end = input.length;
    result.push(input.subarray(start, end));
    start = end + 1;
  }
  return result;
}

const numbers: bigint[] = [];
let status = 0;
// Bytes, not text, since a C string is bytes.
lines(readFileSync(0)).forEach((line, i) => {
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) return;
  try {
    numbers.push(parse(line));
  } catch (problem) {
    if (!(problem instanceof ParseError)) throw problem;
    process.stderr.write(`sortnums: line ${i + 1}: ${problem.message}\n`);
    status = 1;
  }
});
// A BigInt64Array is laid out as C's array of long is on Linux and macOS, and Koffi
// passes C a pointer to its elements, which qsort sorts in place.
const array = BigInt64Array.from(numbers);
qsort(array, array.length, koffi.sizeof("long"), compareLongs);
process.stdout.write(array.join("\n") + (array.length ? "\n" : ""));
process.exitCode = status;
```

**Dart**

```dart
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

// Each C function has two types: its C type, made of dart:ffi's Long, Int, and Pointer,
// and the Dart type that calls it, made of int and Pointer.
typedef StrtolC = Long Function(Pointer<Char>, Pointer<Pointer<Char>>, Int);
typedef StrtolDart = int Function(Pointer<Char>, Pointer<Pointer<Char>>, int);
typedef CompareC = Int Function(Pointer<Long>, Pointer<Long>);
typedef QsortC =
    Void Function(Pointer<Void>, Size, Size, Pointer<NativeFunction<CompareC>>);
typedef QsortDart =
    void Function(Pointer<Void>, int, int, Pointer<NativeFunction<CompareC>>);
typedef ErrnoC = Pointer<Int> Function();

// The program itself, with the C library it's linked to.
final libc = DynamicLibrary.process();
final strtol = libc.lookupFunction<StrtolC, StrtolDart>('strtol');
final qsort = libc.lookupFunction<QsortC, QsortDart>('qsort');
// errno is a macro in C, for a variable of each thread's own, and C libraries give a
// function that returns its address. glibc's and Apple's have different names.
final errnoLocation = libc.lookupFunction<ErrnoC, ErrnoC>(
  Platform.isMacOS ? '__error' : '__errno_location',
);
const erange = 34; // the same on Linux and macOS

class ParseError implements Exception {
  final String message;
  ParseError(this.message);
}

// fromFunction needs a top-level or static function, and a value to return to C if it
// throws, since an exception can't go through C's frames.
int compareLongs(Pointer<Long> a, Pointer<Long> b) =>
    a.value.compareTo(b.value);
final compareLongsPointer = Pointer.fromFunction<CompareC>(compareLongs, 0);

int parse(List<int> line) {
  // using frees everything allocated from its arena when the function returns.
  return using((arena) {
    // C's memory, with a '\0' after the bytes. A '\0' in the line stops strtol early,
    // so the length that strtol used is checked against the line's.
    final text = arena<Uint8>(line.length + 1);
    text.asTypedList(line.length + 1)
      ..setAll(0, line)
      ..[line.length] = 0;
    final end = arena<Pointer<Char>>();
    // The VM promises nothing about errno between two calls, since it may call C itself
    // in between. In practice, nothing runs between these.
    errnoLocation().value = 0;
    final value = strtol(text.cast(), end, 10);
    final errno = errnoLocation().value;
    final used = end.value.address - text.address;
    if (used == 0 || used != line.length)
      throw ParseError('not a whole number');
    if (errno == erange) throw ParseError('out of range');
    return value;
  });
}

Future<void> main() async {
  final numbers = <int>[];
  var status = 0;
  // Bytes, not text, since a C string is bytes.
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  var number = 0;
  for (var start = 0; start < bytes.length;) {
    var end = bytes.indexOf(0x0a, start);
    if (end == -1) end = bytes.length;
    number++;
    var line = Uint8List.sublistView(bytes, start, end);
    start = end + 1;
    if (line.isNotEmpty && line.last == 0x0d) {
      line = Uint8List.sublistView(line, 0, line.length - 1);
    }
    if (line.isEmpty) continue;
    try {
      numbers.add(parse(line));
    } on ParseError catch (problem) {
      stderr.writeln('sortnums: line $number: ${problem.message}');
      status = 1;
    }
  }
  // An array of C longs, in C's memory, which qsort sorts in place.
  final array = calloc<Long>(numbers.length);
  for (var i = 0; i < numbers.length; i++) {
    array[i] = numbers[i];
  }
  qsort(array.cast(), numbers.length, sizeOf<Long>(), compareLongsPointer);
  final out = StringBuffer();
  for (var i = 0; i < numbers.length; i++) {
    out.writeln(array[i]);
  }
  calloc.free(array);
  stdout.write(out);
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
//
// Java's Foreign Function and Memory API, java.lang.foreign, calls C with no C code and
// no library. It was a preview in Java 21, and final from Java 22, which renamed a few of
// its methods; this program uses only those that kept their names.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import java.lang.invoke.MethodHandles
import java.lang.invoke.MethodType
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()

// The C library that the JVM is linked to.
val libc = linker.defaultLookup()

// A downcall handle calls a C function. Its FunctionDescriptor gives the C types, as
// layouts: JAVA_LONG for a 64-bit long, JAVA_INT for an int, and ADDRESS for a pointer.
fun function(
    name: String,
    descriptor: FunctionDescriptor,
    vararg options: Linker.Option,
): MethodHandle = linker.downcallHandle(libc.find(name).orElseThrow(), descriptor, *options)

// The JVM runs C code of its own between calls, which sets errno, so it can copy errno
// just after a call into memory that the caller passes as an extra first argument.
val captureErrno: Linker.Option = Linker.Option.captureCallState("errno")
val callState = Linker.Option.captureStateLayout()
val errnoOffset = callState.byteOffset(MemoryLayout.PathElement.groupElement("errno"))
val strtol =
    function("strtol", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS, JAVA_INT), captureErrno)
val qsort = function("qsort", FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS))

// It can't set errno to 0 before a call, though, which strtol needs, so that's done
// through the address of errno, from the C library's function for it.
val errnoLocation =
    function(
        if (System.getProperty("os.name") == "Mac OS X") "__error" else "__errno_location",
        FunctionDescriptor.of(ADDRESS.withTargetLayout(JAVA_INT)),
    )
const val ERANGE = 34 // the same on Linux and macOS

// A C function pointer that calls compare, an upcall stub, is made from a MethodHandle,
// which needs a static method: one in an object, marked @JvmStatic. Its arguments are
// pointers to longs, whose target layout lets compare read them.
object Callbacks {
    @JvmStatic
    fun compare(a: MemorySegment, b: MemorySegment): Int =
        a.get(JAVA_LONG, 0).compareTo(b.get(JAVA_LONG, 0))

    val pointerToLong = ADDRESS.withTargetLayout(JAVA_LONG)
    val compareDescriptor: FunctionDescriptor =
        FunctionDescriptor.of(JAVA_INT, pointerToLong, pointerToLong)
    val compareHandle: MethodHandle =
        MethodHandles.lookup()
            .findStatic(
                Callbacks::class.java,
                "compare",
                MethodType.methodType(
                    Int::class.java,
                    MemorySegment::class.java,
                    MemorySegment::class.java,
                ),
            )
}

class ParseError(message: String) : Exception(message)

fun parse(line: ByteArray, arena: Arena): Long {
    // C's memory, from the arena, with a '\0' after the bytes. A '\0' in the line stops
    // strtol early, so the length that strtol used is checked against the line's.
    val text = arena.allocate(line.size + 1L)
    MemorySegment.copy(line, 0, text, JAVA_BYTE, 0, line.size)
    text.set(JAVA_BYTE, line.size.toLong(), 0)
    val end = arena.allocate(ADDRESS)
    val state = arena.allocate(callState)
    (errnoLocation.invoke() as MemorySegment).set(JAVA_INT, 0, 0)
    val value = strtol.invoke(state, text, end, 10) as Long
    val used = end.get(ADDRESS, 0).address() - text.address()
    if (used == 0L || used != line.size.toLong()) throw ParseError("not a whole number")
    if (state.get(JAVA_INT, errnoOffset) == ERANGE) throw ParseError("out of range")
    return value
}

fun main() {
    val numbers = mutableListOf<Long>()
    var status = 0
    // Bytes, not text, since a C string is bytes.
    val input = System.`in`.readBytes()
    // An arena frees all the memory allocated from it when it's closed, at the end of use.
    Arena.ofConfined().use { arena ->
        var start = 0
        var number = 0
        while (start < input.size) {
            var end = input.indexOf('\n'.code.toByte(), start)
            if (end == -1) end = input.size
            number++
            var line = input.copyOfRange(start, end)
            start = end + 1
            if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
            if (line.isEmpty()) continue
            try {
                numbers.add(parse(line, arena))
            } catch (problem: ParseError) {
                System.err.println("sortnums: line $number: ${problem.message}")
                status = 1
            }
        }
        // An array of C longs, which qsort sorts in place. The stub lasts as long as the
        // arena, and C mustn't call it after that.
        val array = arena.allocate(MemoryLayout.sequenceLayout(numbers.size.toLong(), JAVA_LONG))
        numbers.forEachIndexed { i, value -> array.setAtIndex(JAVA_LONG, i.toLong(), value) }
        val compare = linker.upcallStub(Callbacks.compareHandle, Callbacks.compareDescriptor, arena)
        qsort.invoke(array, numbers.size.toLong(), JAVA_LONG.byteSize(), compare)
        val out = StringBuilder()
        for (i in numbers.indices) out.append(array.getAtIndex(JAVA_LONG, i.toLong())).append('\n')
        print(out)
    }
    exitProcess(status)
}

// ByteArray has no indexOf that starts from an index.
fun ByteArray.indexOf(byte: Byte, from: Int): Int {
    for (i in from until size) if (this[i] == byte) return i
    return -1
}
```

- **The declarations.** C, C++, and Go read the C library's own header, `<stdlib.h>`, so
  the compiler checks each call against it. The other five write the declarations out:
  Rust in an `unsafe extern "C"` block, Python as `argtypes` and `restype`, JavaScript
  as a C prototype in a string, Dart as two typedefs, one in C's types and one in
  Dart's, and Kotlin as a `FunctionDescriptor`. All of them say that `strtol` takes two
  pointers and an `int` and returns a `long`, and nothing compares that with the
  library. A mistake, such as an `int` for the result, compiles and runs, and gives
  wrong numbers. ctypes without a `restype` assumes `int`, so `strtol` would return
  4294967297 as 1.
- **`long`.** C doesn't fix the size of a `long`. It's 64 bits on 64-bit Linux and
  macOS, and 32 on 64-bit Windows. Rust's `c_long`, Go's `C.long`, ctypes' `c_long`,
  Koffi's `long`, and Dart's `Long` follow the platform, but Kotlin's `JAVA_LONG` is 64
  bits everywhere, which is right only where `long` is. A JavaScript number holds
  integers exactly only up to 2<sup>53</sup>, so Koffi returns a `long` beyond that as a
  `BigInt`, and the JavaScript version makes every value one.
- **`errno`.** `strtol` reports a number that doesn't fit by setting `errno` to
  `ERANGE`, and never sets it to 0, so the caller does that first. `errno` is each
  thread's own variable, which C reaches through a function, `__errno_location` in glibc
  and `__error` on macOS. A runtime that runs C code of its own between two calls may
  change it, so most FFIs save a copy just after each call: ctypes with
  `use_errno=True`, Go, which returns it as an error from a call with two results,
  Koffi, with `koffi.errno()`, and Java, with `captureCallState("errno")`, which copies
  it into memory that the caller passes as an extra first argument. Rust, Dart, and
  Kotlin set it to 0 through the C library's function. Test 04 has the largest `long`
  after a number that's one too big, which a version that forgot to set `errno` to 0
  would call out of range too.
- **Strings.** `strtol` reads up to a `'\0'`, so each version gives it one: C's
  `getline` leaves one after the line, C++'s `c_str()` has one, Rust's `CString` and
  Go's `C.CString` add one, ctypes' `create_string_buffer` and the JavaScript version's
  `Buffer.concat` add one, and Dart and Kotlin write one after the bytes in C's memory.
  A line with a `'\0'` in it, as in test 06, would stop `strtol` early, at a number, so
  each version checks that `strtol` used the whole line, by its length, not up to its
  first `'\0'`. Rust's `CString::new` refuses such a line outright.
- **The callback.** `qsort` takes a pointer to a C function. C and C++ pass one of their
  own, and Rust's `extern "C" fn` is one. The others need a piece of machine code that C
  can call, which converts the arguments and calls into the language: Go writes it for
  each function marked `//export`, which the preamble declares, ctypes and Koffi make
  one at run time from a `CFUNCTYPE` or a `koffi.proto`, Dart's `Pointer.fromFunction`
  makes one for a top-level function, and Kotlin's `upcallStub` makes one for a
  `MethodHandle`. Such a piece of code is a **trampoline**, and section 23.7 shows what
  it can carry.
- **The array.** `qsort` sorts in place, so C gets a pointer to the elements themselves.
  A C++ `vector`, a Rust `Vec`, and a Go slice are one array, laid out as C's is, so
  they're passed as they are. Python makes a ctypes array, `(c_long * n)`, and
  JavaScript a `BigInt64Array`, each laid out as C's array is, which C sorts in place.
  Dart and Kotlin copy the numbers into C's memory and back, since their collectors may
  move their own arrays while C is using them.

Test 05 is fourteen lines that only some programs would call numbers. `strtol` takes `
12`, a tab and `3`, `+7`, `-0`, and `007`, and refuses `12 ` with a space after it,
`0x1F` in base 10, `1_000`, Arabic-Indic and full-width digits, and `--5`. Chapter 22
wrote a strict conversion in each language; here, every version gets C's rules, which is
what calling the same function means.

---

## 23.4 Types at the boundary

Each FFI has its own name for each C type. The table gives them for 64-bit Linux and
macOS, where these examples run.

| C type | Bytes | Rust | Go (cgo) | Python (ctypes) | JavaScript (Koffi) | Dart | Kotlin (Java's FFM) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `int` | 4 | `c_int`, an `i32` | `C.int` | `c_int` | `int` | `Int`, as `int` | `JAVA_INT`, as `Int` |
| `long` | 8 | `c_long`, an `i64` | `C.long` | `c_long` | `long` | `Long`, as `int` | `JAVA_LONG`, as `Long` |
| `size_t` | 8 | `usize` | `C.size_t` | `c_size_t` | `size_t` | `Size`, as `int` | `JAVA_LONG`, as `Long` |
| `uint32_t` | 4 | `u32` | `C.uint32_t` | `c_uint32` | `uint32_t` | `Uint32`, as `int` | `JAVA_INT`, as a signed `Int` |
| `uint64_t` | 8 | `u64` | `C.uint64_t` | `c_uint64` | `uint64_t` | `Uint64`, as a signed `int` | `JAVA_LONG`, as a signed `Long` |
| `double` | 8 | `f64` | `C.double` | `c_double` | `double` | `Double`, as `double` | `JAVA_DOUBLE`, as `Double` |
| `const char *` | 8 | `*const c_char` | `*C.char` | `c_char_p` | `const char *`, as a string | `Pointer<Char>` or `Pointer<Utf8>` | `ADDRESS`, as a `MemorySegment` |
| `void *` | 8 | `*mut c_void` | `unsafe.Pointer` | `c_void_p` | `void *` | `Pointer<Void>` | `ADDRESS`, as a `MemorySegment` |
| A struct | | A `#[repr(C)]` struct | `C.Name`, from the header | A `Structure` | `koffi.struct` | A class that extends `Struct` | A `StructLayout` |
| A function pointer | 8 | `extern "C" fn`, in an `Option` if it may be `NULL` | `*[0]byte` | A `CFUNCTYPE` | A pointer to a `koffi.proto` | `Pointer<NativeFunction<...>>` | `ADDRESS`, from `upcallStub` |

C++ uses C's types themselves. A few things in the table are worth a second look:

- **Sizes are the platform's.** C promises only that an `int` has at least 16 bits and a
  `long` at least 32. Linux and macOS are **LP64**, where `long` and pointers are 64
  bits, and Windows is **LLP64**, where `long` is 32. A header of your own should use
  `<stdint.h>`'s fixed sizes, as `tally.h` does, and `size_t` for sizes.
- **Unsigned numbers.** Java has no unsigned types, so a `uint64_t` comes into Kotlin as
  a `Long`, and a count past 2<sup>63</sup> comes out negative, unless it's read with
  `toULong()`. Dart's `int` is a signed 64-bit integer too, so a `Uint64` past
  2<sup>63</sup> wraps the same way. Koffi returns a 64-bit integer as a number up to
  2<sup>53</sup>, and as a `BigInt` beyond.
- **Structs.** C puts each field at an offset that's a multiple of its size, so
  `tally.h`'s `TallyEntry`, a pointer, a `uint32_t`, and a `uint64_t`, takes 24 bytes,
  not 20: 4 bytes of padding come after the `uint32_t`. Rust's `#[repr(C)]`, ctypes'
  `Structure`, `koffi.struct`, and Dart's `Struct` work the padding out as C does, and a
  Rust struct without `#[repr(C)]` may put its fields in any order. Java's layouts list
  the padding as a field, and throw if it's missing, so the Kotlin version writes it
  out.
- **Enums and `bool`.** A C `enum` is an `int`, and a `bool` is a byte, so a header's
  `enum { TALLY_OK = 0, ... }` becomes integer constants in each language.
- **Variadic functions.** `printf` takes `...`, and on some platforms, such as macOS on
  ARM, the arguments in the `...` go on the stack rather than in registers. An FFI has
  to know which arguments are which: Rust's and Koffi's declarations can end with `...`,
  Dart has `VarArgs`, and Java has `Linker.Option.firstVariadicArg`. ctypes takes extra
  arguments without a declaration, and on ARM64 macOS, it needs `argtypes` for the fixed
  ones, so that it can tell which arguments are extra.
- **Two buffers.** C's `printf` and a language's own `print` write through different
  buffers, so if both are used, their output can come out in the wrong order. None of
  these examples prints from C.

---

## 23.5 A library of our own

Example 02 counts the words in its input with `tally`, a C library in the example's
`lib/` folder, and prints how many there were, how many were different, and the ten most
common. A library is two things: a header, which says what it offers, and compiled code,
which the checker builds from `tally.c` into a shared library, `libtally.so`, as section
23.9 describes. This is the header, which every version follows, whether a compiler
reads it or not:

```c
// tally: counts the words in UTF-8 text, a library with a C interface that any language
// can call. A word is a run of ASCII letters and digits and of characters from outside
// ASCII, with an apostrophe inside it, between two of those, as part of it, as in
// "don't". ASCII letters are counted as small letters, so "The" and "the" are one word.
#ifndef TALLY_H
#define TALLY_H

#include <stddef.h>
#include <stdint.h>

// A C++ compiler gives each function a name that includes its types, so that functions
// can share a name. This tells it that these are C functions, with C's plain names.
#ifdef __cplusplus
extern "C" {
#endif

// A Tally is opaque: callers have only pointers to one, and its fields are the library's
// business, so they can change without breaking a program that uses it.
typedef struct Tally Tally;

// One word and how often it came, as tally_top gives them.
typedef struct {
    const char *word;  // UTF-8, ending with '\0', owned by the Tally: valid until tally_free
    uint32_t length;   // in bytes, without the '\0'
    uint64_t count;
} TallyEntry;

enum {
    TALLY_OK = 0,
    TALLY_INVALID_UTF8 = 1,  // the text isn't UTF-8, and nothing in it was counted
    TALLY_NO_MEMORY = 2,
};

// Returns a new, empty Tally, or NULL if there's no memory for one. The caller owns it,
// and must give it to tally_free.
Tally *tally_new(void);

// Frees the Tally and its words. tally_free(NULL) does nothing.
void tally_free(Tally *tally);

// Counts the words in text, which is length bytes long and needn't end with '\0'.
// Returns TALLY_OK, or an error, and then, if error_offset isn't NULL, sets
// *error_offset to the offset of the first byte that's wrong.
int tally_add(Tally *tally, const char *text, size_t length, size_t *error_offset);

// The number of words counted, and the number of different words.
uint64_t tally_total(const Tally *tally);
size_t tally_distinct(const Tally *tally);

// Writes the most common words to entries, which has room for capacity of them, most
// common first, and words that came as often in the order of their bytes. Returns how
// many it wrote, which is the smaller of capacity and tally_distinct.
size_t tally_top(const Tally *tally, TallyEntry *entries, size_t capacity);

// A message for an error code, such as "invalid UTF-8". The string is static: the
// caller mustn't free it.
const char *tally_error(int code);

#ifdef __cplusplus
}
#endif

#endif
```

For the opening of *A Tale of Two Cities*, it prints

```text
$ tally < tests/01-example.in
words: 48, different: 16
8 it
8 of
8 the
8 was
2 age
2 epoch
2 season
2 times
1 belief
1 best
```

and for text that isn't UTF-8, such as a line with a byte `0x80` on its own, `tally:
line 2, byte 6: invalid UTF-8` on standard error, with the message from `tally_error`.

**C**

```c
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
#define _POSIX_C_SOURCE 200809L  // for getline, from POSIX
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

// The compiler finds tally.h on its search path for headers, which CPATH adds to, and
// the linker finds libtally.so with -ltally, on the path that LIBRARY_PATH adds to.
#include <tally.h>

enum { TOP = 10 };

int main(void) {
    Tally *tally = tally_new();
    if (tally == NULL) {
        fputs("tally: out of memory\n", stderr);
        return 1;
    }
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        size_t offset;
        int error = tally_add(tally, line, (size_t)length, &offset);
        if (error == TALLY_INVALID_UTF8) {
            fprintf(stderr, "tally: line %ld, byte %zu: %s\n", number, offset + 1,
                    tally_error(error));
            status = 1;
        } else if (error != TALLY_OK) {
            fprintf(stderr, "tally: %s\n", tally_error(error));
            return 1;
        }
    }
    free(line);
    printf("words: %" PRIu64 ", different: %zu\n", tally_total(tally), tally_distinct(tally));
    // The array is the caller's, and tally_top fills it in. The words it points at are
    // the Tally's, so they're printed before the Tally is freed.
    TallyEntry top[TOP];
    size_t n = tally_top(tally, top, TOP);
    for (size_t i = 0; i < n; i++) printf("%" PRIu64 " %s\n", top[i].count, top[i].word);
    tally_free(tally);
    return status;
}
```

**C++**

```cpp
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
#include <array>
#include <cstddef>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// tally.h wraps its declarations in extern "C" when a C++ compiler reads it, so these
// are C functions, called by their C names.
#include <tally.h>

namespace {

// The error from tally_add, with the offset of the first byte that's wrong.
struct TallyError : std::runtime_error {
    std::size_t offset;
    TallyError(int code, std::size_t offset)
        : std::runtime_error(tally_error(code)), offset(offset) {}
};

// A C++ class around the C library, which owns a Tally and frees it in its destructor.
// A unique_ptr with tally_free as its deleter does the owning, so that WordCount can be
// moved, but not copied, which would free the Tally twice.
class WordCount {
  public:
    WordCount() : tally_(tally_new(), tally_free) {
        if (!tally_) throw std::bad_alloc();
    }

    void add(std::string_view text) {
        std::size_t offset = 0;
        int code = tally_add(tally_.get(), text.data(), text.size(), &offset);
        if (code == TALLY_NO_MEMORY) throw std::bad_alloc();
        if (code != TALLY_OK) throw TallyError(code, offset);
    }

    std::uint64_t total() const { return tally_total(tally_.get()); }
    std::size_t distinct() const { return tally_distinct(tally_.get()); }

    // The words in the entries are the Tally's: they're valid as long as this object.
    template <std::size_t N>
    std::vector<TallyEntry> top() const {
        std::array<TallyEntry, N> entries{};
        std::size_t n = tally_top(tally_.get(), entries.data(), N);
        return {entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(n)};
    }

  private:
    std::unique_ptr<Tally, decltype(&tally_free)> tally_;
};

}  // namespace

int main() {
    WordCount words;
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        try {
            words.add(line);
        } catch (const TallyError &error) {
            std::cerr << "tally: line " << number << ", byte " << error.offset + 1 << ": "
                      << error.what() << '\n';
            status = 1;
        }
    }
    std::cout << "words: " << words.total() << ", different: " << words.distinct() << '\n';
    for (const TallyEntry &entry : words.top<10>()) {
        std::cout << entry.count << ' ' << entry.word << '\n';
    }
    return status;
}
```

**Rust**

```rust
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
use std::ffi::{CStr, c_int};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;
use std::ptr::NonNull;

// The declarations from tally.h, by hand. A tool, bindgen, can write them from the
// header, which is what crates that wrap a C library, the -sys crates, usually do.
mod ffi {
    use std::ffi::{c_char, c_int};

    // An opaque type: Rust code can hold a *mut Tally, but can't make one or see inside.
    // The marker keeps it from being Send, Sync, or Unpin, which Rust can't know it is.
    #[repr(C)]
    pub struct Tally {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    // repr(C) lays the fields out as C does, with C's padding: 4 bytes after length, so
    // that count starts at a multiple of 8.
    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct TallyEntry {
        pub word: *const c_char,
        pub length: u32,
        pub count: u64,
    }

    pub const TALLY_OK: c_int = 0;
    pub const TALLY_NO_MEMORY: c_int = 2;

    // The linker finds libtally.so with -ltally, which this asks for, on the path that
    // LIBRARY_PATH adds to.
    #[link(name = "tally")]
    unsafe extern "C" {
        pub fn tally_new() -> *mut Tally;
        pub fn tally_free(tally: *mut Tally);
        pub fn tally_add(
            tally: *mut Tally,
            text: *const c_char,
            length: usize,
            error_offset: *mut usize,
        ) -> c_int;
        pub fn tally_total(tally: *const Tally) -> u64;
        pub fn tally_distinct(tally: *const Tally) -> usize;
        pub fn tally_top(tally: *const Tally, entries: *mut TallyEntry, capacity: usize) -> usize;
        pub fn tally_error(code: c_int) -> *const c_char;
    }
}

// A safe wrapper, which owns the Tally and frees it when dropped. Code that uses it
// needs no unsafe: the unsafe is here, where it can be checked once.
struct WordCount {
    tally: NonNull<ffi::Tally>,
}

struct TallyError {
    message: &'static str,
    offset: usize,
}

impl WordCount {
    fn new() -> WordCount {
        // SAFETY: tally_new has no preconditions.
        let tally = NonNull::new(unsafe { ffi::tally_new() }).expect("tally: out of memory");
        WordCount { tally }
    }

    // &mut self, since tally_add changes the Tally: Rust then lets no one else use it.
    fn add(&mut self, text: &[u8]) -> Result<(), TallyError> {
        let mut offset = 0;
        // SAFETY: the pointer and length describe text, which C only reads.
        let code = unsafe {
            ffi::tally_add(
                self.tally.as_ptr(),
                text.as_ptr().cast(),
                text.len(),
                &mut offset,
            )
        };
        match code {
            ffi::TALLY_OK => Ok(()),
            ffi::TALLY_NO_MEMORY => panic!("tally: out of memory"),
            _ => Err(TallyError {
                message: error_message(code),
                offset,
            }),
        }
    }

    fn total(&self) -> u64 {
        // SAFETY: self.tally is a valid Tally until drop.
        unsafe { ffi::tally_total(self.tally.as_ptr()) }
    }

    fn distinct(&self) -> usize {
        // SAFETY: as in total.
        unsafe { ffi::tally_distinct(self.tally.as_ptr()) }
    }

    // The words borrow from self, which the lifetime says: the compiler won't let them
    // outlive the WordCount, whose drop frees them.
    fn top(&self, capacity: usize) -> Vec<(&str, u64)> {
        let mut entries = Vec::with_capacity(capacity);
        // SAFETY: entries has room for capacity entries, and tally_top writes n of them.
        unsafe {
            let n = ffi::tally_top(self.tally.as_ptr(), entries.as_mut_ptr(), capacity);
            entries.set_len(n);
        }
        entries
            .iter()
            .map(|entry: &ffi::TallyEntry| {
                // SAFETY: word points at length bytes of UTF-8, which tally checked.
                let word = unsafe {
                    let bytes =
                        std::slice::from_raw_parts(entry.word.cast(), entry.length as usize);
                    std::str::from_utf8_unchecked(bytes)
                };
                (word, entry.count)
            })
            .collect()
    }
}

impl Drop for WordCount {
    fn drop(&mut self) {
        // SAFETY: the Tally is ours, and nothing uses it after this.
        unsafe { ffi::tally_free(self.tally.as_ptr()) }
    }
}

fn error_message(code: c_int) -> &'static str {
    // SAFETY: tally_error returns a static C string, valid for the whole program.
    let message: &'static CStr = unsafe { CStr::from_ptr(ffi::tally_error(code)) };
    message.to_str().unwrap_or("unknown error")
}

fn main() -> ExitCode {
    let mut words = WordCount::new();
    let mut status = ExitCode::SUCCESS;
    // Lines as bytes, since tally checks the UTF-8 itself.
    for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
        let line = line.expect("tally: can't read stdin");
        if let Err(error) = words.add(&line) {
            eprintln!(
                "tally: line {}, byte {}: {}",
                number + 1,
                error.offset + 1,
                error.message
            );
            status = ExitCode::FAILURE;
        }
    }
    let mut out = io::stdout().lock();
    writeln!(
        out,
        "words: {}, different: {}",
        words.total(),
        words.distinct()
    )
    .unwrap();
    for (word, count) in words.top(10) {
        writeln!(out, "{count} {word}").unwrap();
    }
    status
}
```

**Go**

```go
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
package main

// cgo compiles this C with the C compiler, which finds tally.h on the path that CPATH
// adds to, and the #cgo line asks the linker for libtally.so.

/*
#cgo LDFLAGS: -ltally
#include <tally.h>
*/
import "C"

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"os"
	"unsafe"
)

// WordCount owns a C Tally. Go's garbage collector knows nothing of C's memory, so the
// Tally is freed by Close, which the caller defers.
type WordCount struct {
	tally *C.Tally
}

type TallyError struct {
	Message string
	Offset  int
}

func (e *TallyError) Error() string { return e.Message }

func NewWordCount() *WordCount {
	tally := C.tally_new()
	if tally == nil {
		panic("tally: out of memory")
	}
	return &WordCount{tally}
}

func (w *WordCount) Close() {
	C.tally_free(w.tally)
}

func (w *WordCount) Add(text []byte) error {
	var offset C.size_t
	// C may read Go's memory for the length of the call, so text needs no copy. An empty
	// slice has no first element to point at, so it's passed as nil.
	var p *C.char
	if len(text) > 0 {
		p = (*C.char)(unsafe.Pointer(&text[0]))
	}
	code := C.tally_add(w.tally, p, C.size_t(len(text)), &offset)
	switch code {
	case C.TALLY_OK:
		return nil
	case C.TALLY_NO_MEMORY:
		panic("tally: out of memory")
	}
	return &TallyError{C.GoString(C.tally_error(code)), int(offset)}
}

func (w *WordCount) Total() uint64 { return uint64(C.tally_total(w.tally)) }
func (w *WordCount) Distinct() int { return int(C.tally_distinct(w.tally)) }

type Entry struct {
	Word  string
	Count uint64
}

// Top copies the words into Go strings, so that they outlive the Tally.
func (w *WordCount) Top(capacity int) []Entry {
	// cgo knows the C struct, as C.TallyEntry, with C's layout.
	entries := make([]C.TallyEntry, capacity)
	n := int(C.tally_top(w.tally, &entries[0], C.size_t(capacity)))
	top := make([]Entry, n)
	for i, entry := range entries[:n] {
		top[i] = Entry{C.GoStringN(entry.word, C.int(entry.length)), uint64(entry.count)}
	}
	return top
}

func run() int {
	words := NewWordCount()
	defer words.Close()
	status := 0
	in := bufio.NewReader(os.Stdin)
	for number := 1; ; number++ {
		line, err := in.ReadBytes('\n')
		if len(line) == 0 && err == io.EOF {
			break
		}
		if err := words.Add(bytes.TrimSuffix(line, []byte("\n"))); err != nil {
			e := err.(*TallyError)
			fmt.Fprintf(os.Stderr, "tally: line %d, byte %d: %s\n", number, e.Offset+1, e.Message)
			status = 1
		}
	}
	out := bufio.NewWriter(os.Stdout)
	fmt.Fprintf(out, "words: %d, different: %d\n", words.Total(), words.Distinct())
	for _, entry := range words.Top(10) {
		fmt.Fprintf(out, "%d %s\n", entry.Count, entry.Word)
	}
	out.Flush()
	return status
}

// os.Exit doesn't run deferred calls, so it's called after run has returned.
func main() {
	os.Exit(run())
}
```

**Python**

```python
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
```

**JavaScript**

```js
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import { readFileSync } from "node:fs";
import koffi from "koffi";

// dlopen, which load calls, looks for a bare file name in the folders that
// LD_LIBRARY_PATH lists (DYLD_LIBRARY_PATH on macOS), and then in the system's.
const lib = koffi.load(
  process.platform === "darwin" ? "libtally.dylib" : "libtally.so",
);

// The declarations from tally.h, as Koffi reads them. An opaque type can only be pointed
// at, and Koffi lays out a struct's fields as C does, with the same padding.
koffi.opaque("Tally");
koffi.struct("TallyEntry", {
  word: "const char *",
  length: "uint32_t",
  count: "uint64_t",
});
const tallyNew = lib.func("Tally *tally_new(void)");
const tallyFree = lib.func("void tally_free(Tally *tally)");
const tallyAdd = lib.func(
  "int tally_add(Tally *tally, const char *text, size_t length, _Out_ size_t *error_offset)",
);
const tallyTotal = lib.func("uint64_t tally_total(const Tally *tally)");
const tallyDistinct = lib.func("size_t tally_distinct(const Tally *tally)");
const tallyTop = lib.func(
  "size_t tally_top(const Tally *tally, _Out_ TallyEntry *entries, size_t capacity)",
);
const tallyError = lib.func("const char *tally_error(int code)");

const TALLY_OK = 0,
  TALLY_NO_MEMORY = 2;

class TallyError extends Error {
  constructor(code, offset) {
    super(tallyError(code));
    this.offset = offset;
  }
}

// Owns a C Tally. JavaScript's garbage collector knows nothing of C's memory, so the
// Tally is freed by close, which the caller calls in a finally.
class WordCount {
  #tally = tallyNew();

  constructor() {
    if (this.#tally === null) throw new Error("tally: out of memory");
  }

  close() {
    tallyFree(this.#tally);
    this.#tally = null;
  }

  add(text) {
    const offset = [0];
    // A Buffer's bytes go to C in place, with no copy.
    const code = tallyAdd(this.#tally, text, text.length, offset);
    if (code === TALLY_NO_MEMORY) throw new Error("tally: out of memory");
    if (code !== TALLY_OK) throw new TallyError(code, Number(offset[0]));
  }

  total() {
    return tallyTotal(this.#tally);
  }
  distinct() {
    return tallyDistinct(this.#tally);
  }

  top(capacity) {
    // An _Out_ array: Koffi passes C room for capacity entries, and then fills in the
    // array's elements, as objects, with each word copied into a JavaScript string.
    const entries = new Array(capacity).fill(null);
    const n = tallyTop(this.#tally, entries, capacity);
    return entries.slice(0, n);
  }
}

let status = 0;
const words = new WordCount();
try {
  // Bytes, since tally checks the UTF-8 itself.
  const input = readFileSync(0);
  let number = 0;
  for (let start = 0; start < input.length;) {
    let end = input.indexOf(0x0a, start);
    if (end === -1) end = input.length;
    number++;
    try {
      words.add(input.subarray(start, end));
    } catch (error) {
      if (!(error instanceof TallyError)) throw error;
      process.stderr.write(
        `tally: line ${number}, byte ${error.offset + 1}: ${error.message}\n`,
      );
      status = 1;
    }
    start = end + 1;
  }
  let out = `words: ${words.total()}, different: ${words.distinct()}\n`;
  for (const entry of words.top(10)) out += `${entry.count} ${entry.word}\n`;
  process.stdout.write(out);
} finally {
  words.close();
}
process.exitCode = status;
```

**TypeScript**

```ts
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import { readFileSync } from "node:fs";
import koffi from "koffi";

// dlopen, which load calls, looks for a bare file name in the folders that
// LD_LIBRARY_PATH lists (DYLD_LIBRARY_PATH on macOS), and then in the system's.
const lib = koffi.load(
  process.platform === "darwin" ? "libtally.dylib" : "libtally.so",
);

// The declarations from tally.h, as Koffi reads them. An opaque type can only be pointed
// at, and Koffi lays out a struct's fields as C does, with the same padding.
koffi.opaque("Tally");
koffi.struct("TallyEntry", {
  word: "const char *",
  length: "uint32_t",
  count: "uint64_t",
});
const tallyNew = lib.func("Tally *tally_new(void)");
const tallyFree = lib.func("void tally_free(Tally *tally)");
const tallyAdd = lib.func(
  "int tally_add(Tally *tally, const char *text, size_t length, _Out_ size_t *error_offset)",
);
const tallyTotal = lib.func("uint64_t tally_total(const Tally *tally)");
const tallyDistinct = lib.func("size_t tally_distinct(const Tally *tally)");
const tallyTop = lib.func(
  "size_t tally_top(const Tally *tally, _Out_ TallyEntry *entries, size_t capacity)",
);
const tallyError = lib.func("const char *tally_error(int code)");

const TALLY_OK = 0,
  TALLY_NO_MEMORY = 2;

// What Koffi makes of a TallyEntry. TypeScript can't check this against the struct
// above: it's a promise, which the code that reads it relies on.
interface TallyEntry {
  word: string;
  length: number;
  count: number | bigint;
}

// A pointer to a Tally, which Koffi gives as an object that TypeScript can't see into.
// The brand keeps any other value from being passed for one.
type TallyPointer = { readonly __brand: "Tally" };

class TallyError extends Error {
  readonly offset: number;

  constructor(code: number, offset: number) {
    super(tallyError(code) as string);
    this.offset = offset;
  }
}

// Owns a C Tally. JavaScript's garbage collector knows nothing of C's memory, so the
// Tally is freed by close, which the caller calls in a finally.
class WordCount {
  #tally: TallyPointer | null = tallyNew() as TallyPointer | null;

  constructor() {
    if (this.#tally === null) throw new Error("tally: out of memory");
  }

  close(): void {
    tallyFree(this.#tally);
    this.#tally = null;
  }

  add(text: Buffer): void {
    const offset: [number | bigint] = [0];
    // A Buffer's bytes go to C in place, with no copy.
    const code = tallyAdd(this.#tally, text, text.length, offset) as number;
    if (code === TALLY_NO_MEMORY) throw new Error("tally: out of memory");
    if (code !== TALLY_OK) throw new TallyError(code, Number(offset[0]));
  }

  total(): number | bigint {
    return tallyTotal(this.#tally);
  }
  distinct(): number {
    return tallyDistinct(this.#tally);
  }

  top(capacity: number): TallyEntry[] {
    // An _Out_ array: Koffi passes C room for capacity entries, and then fills in the
    // array's elements, as objects, with each word copied into a JavaScript string.
    const entries: (TallyEntry | null)[] = new Array(capacity).fill(null);
    const n = tallyTop(this.#tally, entries, capacity) as number;
    return entries.slice(0, n) as TallyEntry[];
  }
}

let status = 0;
const words = new WordCount();
try {
  // Bytes, since tally checks the UTF-8 itself.
  const input = readFileSync(0);
  let number = 0;
  for (let start = 0; start < input.length;) {
    let end = input.indexOf(0x0a, start);
    if (end === -1) end = input.length;
    number++;
    try {
      words.add(input.subarray(start, end));
    } catch (error) {
      if (!(error instanceof TallyError)) throw error;
      process.stderr.write(
        `tally: line ${number}, byte ${error.offset + 1}: ${error.message}\n`,
      );
      status = 1;
    }
    start = end + 1;
  }
  let out = `words: ${words.total()}, different: ${words.distinct()}\n`;
  for (const entry of words.top(10)) out += `${entry.count} ${entry.word}\n`;
  process.stdout.write(out);
} finally {
  words.close();
}
process.exitCode = status;
```

**Dart**

```dart
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

// dlopen, which open calls, looks for a bare file name in the folders that
// LD_LIBRARY_PATH lists (DYLD_LIBRARY_PATH on macOS), and then in the system's.
final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libtally.dylib' : 'libtally.so',
);

// An opaque type: Dart only ever holds pointers to it.
final class Tally extends Opaque {}

// A struct, laid out as C lays it out, with the same padding. The annotations give the
// C types of fields that Dart sees as int.
final class TallyEntry extends Struct {
  external Pointer<Utf8> word;
  @Uint32()
  external int length;
  @Uint64()
  external int count;
}

const tallyOk = 0, tallyNoMemory = 2;

// The declarations from tally.h, each with its C type and its Dart type.
final tallyNew = lib
    .lookupFunction<Pointer<Tally> Function(), Pointer<Tally> Function()>(
      'tally_new',
    );
final tallyAdd = lib
    .lookupFunction<
      Int Function(Pointer<Tally>, Pointer<Uint8>, Size, Pointer<Size>),
      int Function(Pointer<Tally>, Pointer<Uint8>, int, Pointer<Size>)
    >('tally_add');
final tallyTotal = lib
    .lookupFunction<
      Uint64 Function(Pointer<Tally>),
      int Function(Pointer<Tally>)
    >('tally_total');
final tallyDistinct = lib
    .lookupFunction<
      Size Function(Pointer<Tally>),
      int Function(Pointer<Tally>)
    >('tally_distinct');
final tallyTop = lib
    .lookupFunction<
      Size Function(Pointer<Tally>, Pointer<TallyEntry>, Size),
      int Function(Pointer<Tally>, Pointer<TallyEntry>, int)
    >('tally_top');
final tallyError = lib
    .lookupFunction<Pointer<Utf8> Function(Int), Pointer<Utf8> Function(int)>(
      'tally_error',
    );
// tally_free as a C function pointer, which the finalizer below calls from C, and as a
// Dart function.
final tallyFreePointer = lib
    .lookup<NativeFunction<Void Function(Pointer<Tally>)>>('tally_free');
final tallyFree = tallyFreePointer.asFunction<void Function(Pointer<Tally>)>();

class TallyError implements Exception {
  final String message;
  final int offset;
  TallyError(int code, this.offset) : message = tallyError(code).toDartString();
}

// Owns a C Tally, and frees it in close. In case close is never called, a NativeFinalizer
// frees it when the WordCount is garbage, and close detaches it so that it can't free
// the Tally twice. Finalizable keeps the WordCount alive until each method that uses
// the pointer has returned.
class WordCount implements Finalizable {
  static final _finalizer = NativeFinalizer(tallyFreePointer.cast());
  Pointer<Tally> _tally;

  WordCount() : _tally = tallyNew() {
    if (_tally == nullptr) throw OutOfMemoryError();
    _finalizer.attach(this, _tally.cast(), detach: this);
  }

  void close() {
    _finalizer.detach(this);
    tallyFree(_tally);
    _tally = nullptr;
  }

  void add(Uint8List text) {
    // Dart's memory can move, so the bytes are copied into C's memory for the call.
    using((arena) {
      final copy = arena<Uint8>(text.length);
      copy.asTypedList(text.length).setAll(0, text);
      final offset = arena<Size>();
      final code = tallyAdd(_tally, copy, text.length, offset);
      if (code == tallyNoMemory) throw OutOfMemoryError();
      if (code != tallyOk) throw TallyError(code, offset.value);
    });
  }

  int get total => tallyTotal(_tally);
  int get distinct => tallyDistinct(_tally);

  // The words are copied into Dart strings, so they outlive the Tally.
  List<(String, int)> top(int capacity) => using((arena) {
    final entries = arena<TallyEntry>(capacity);
    final n = tallyTop(_tally, entries, capacity);
    return [
      for (var i = 0; i < n; i++)
        (
          entries[i].word.toDartString(length: entries[i].length),
          entries[i].count,
        ),
    ];
  });
}

Future<void> main() async {
  var status = 0;
  // Bytes, since tally checks the UTF-8 itself.
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  final words = WordCount();
  try {
    var number = 0;
    for (var start = 0; start < bytes.length;) {
      var end = bytes.indexOf(0x0a, start);
      if (end == -1) end = bytes.length;
      number++;
      try {
        words.add(Uint8List.sublistView(bytes, start, end));
      } on TallyError catch (error) {
        stderr.writeln(
          'tally: line $number, byte ${error.offset + 1}: ${error.message}',
        );
        status = 1;
      }
      start = end + 1;
    }
    final out = StringBuffer(
      'words: ${words.total}, different: ${words.distinct}\n',
    );
    for (final (word, count) in words.top(10)) {
      out.writeln('$count $word');
    }
    stdout.write(out);
  } finally {
    words.close();
  }
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.StructLayout
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()

// mapLibraryName gives libtally.so on Linux and libtally.dylib on macOS, and dlopen looks
// for it in the folders that LD_LIBRARY_PATH (DYLD_LIBRARY_PATH on macOS) lists. The
// global arena keeps the library loaded for as long as the program runs.
val tallyLib: SymbolLookup =
    SymbolLookup.libraryLookup(System.mapLibraryName("tally"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(tallyLib.find(name).orElseThrow(), descriptor)

// The struct's layout, written out field by field, with C's padding too: 4 bytes after
// length, so that count starts at a multiple of 8. The layout checks that each field is
// aligned, and throws if the padding is missing.
val TALLY_ENTRY: StructLayout =
    MemoryLayout.structLayout(
        ADDRESS.withName("word"),
        JAVA_INT.withName("length"),
        MemoryLayout.paddingLayout(4),
        JAVA_LONG.withName("count"),
    )

fun offsetOf(field: String) = TALLY_ENTRY.byteOffset(MemoryLayout.PathElement.groupElement(field))

val WORD = offsetOf("word")
val LENGTH = offsetOf("length")
val COUNT = offsetOf("count")

// size_t is 64 bits on 64-bit Linux and macOS, and uint64_t is unsigned, which Java's
// long isn't: a count past 2^63 would come out negative.
val tallyNew = function("tally_new", FunctionDescriptor.of(ADDRESS))
val tallyFree = function("tally_free", FunctionDescriptor.ofVoid(ADDRESS))
val tallyAdd =
    function("tally_add", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS))
val tallyTotal = function("tally_total", FunctionDescriptor.of(JAVA_LONG, ADDRESS))
val tallyDistinct = function("tally_distinct", FunctionDescriptor.of(JAVA_LONG, ADDRESS))
val tallyTop = function("tally_top", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG))
val tallyError = function("tally_error", FunctionDescriptor.of(ADDRESS, JAVA_INT))

const val TALLY_OK = 0
const val TALLY_NO_MEMORY = 2

// A pointer that C returns is a segment of length 0, since the JVM can't know what's
// there; reinterpret says how much may be read. These read a C string.
fun MemorySegment.cString(length: Long): String =
    String(reinterpret(length).toArray(JAVA_BYTE), Charsets.UTF_8)

fun MemorySegment.cString(): String {
    val all = reinterpret(Long.MAX_VALUE)
    var length = 0L
    while (all.get(JAVA_BYTE, length) != 0.toByte()) length++
    return cString(length)
}

class TallyError(code: Int, val offset: Long) :
    Exception((tallyError.invoke(code) as MemorySegment).cString())

// Owns a C Tally, which close frees: AutoCloseable, so that use calls it.
class WordCount : AutoCloseable {
    private val tally = tallyNew.invoke() as MemorySegment

    init {
        if (tally == MemorySegment.NULL) throw OutOfMemoryError("tally")
    }

    override fun close() = tallyFree.invoke(tally) as Unit

    fun add(text: ByteArray) {
        // Java's memory can move, so the bytes are copied into C's memory for the call.
        Arena.ofConfined().use { arena ->
            val copy = arena.allocate(text.size.toLong().coerceAtLeast(1))
            MemorySegment.copy(text, 0, copy, JAVA_BYTE, 0, text.size)
            val offset = arena.allocate(JAVA_LONG)
            val code = tallyAdd.invoke(tally, copy, text.size.toLong(), offset) as Int
            if (code == TALLY_NO_MEMORY) throw OutOfMemoryError("tally")
            if (code != TALLY_OK) throw TallyError(code, offset.get(JAVA_LONG, 0))
        }
    }

    val total: Long
        get() = tallyTotal.invoke(tally) as Long

    val distinct: Long
        get() = tallyDistinct.invoke(tally) as Long

    // The words are copied into Java strings, so they outlive the Tally.
    fun top(capacity: Int): List<Pair<String, Long>> =
        Arena.ofConfined().use { arena ->
            val entries =
                arena.allocate(MemoryLayout.sequenceLayout(capacity.toLong(), TALLY_ENTRY))
            val n = tallyTop.invoke(tally, entries, capacity.toLong()) as Long
            (0 until n).map { i ->
                val entry = entries.asSlice(i * TALLY_ENTRY.byteSize(), TALLY_ENTRY)
                val word = entry.get(ADDRESS, WORD).cString(entry.get(JAVA_INT, LENGTH).toLong())
                word to entry.get(JAVA_LONG, COUNT)
            }
        }
}

fun main() {
    var status = 0
    // Bytes, since tally checks the UTF-8 itself.
    val input = System.`in`.readBytes()
    WordCount().use { words ->
        var start = 0
        var number = 0
        while (start < input.size) {
            val end =
                (start until input.size).firstOrNull { input[it] == '\n'.code.toByte() }
                    ?: input.size
            number++
            try {
                words.add(input.copyOfRange(start, end))
            } catch (error: TallyError) {
                System.err.println(
                    "tally: line $number, byte ${error.offset + 1}: ${error.message}"
                )
                status = 1
            }
            start = end + 1
        }
        val out = StringBuilder("words: ${words.total}, different: ${words.distinct}\n")
        for ((word, count) in words.top(10)) out.append("$count $word\n")
        print(out)
    }
    exitProcess(status)
}
```

- **An opaque type.** The header names `struct Tally` but never says what's in it, so a
  program can hold a `Tally *` and do nothing else with it. The library can then change
  its fields without breaking a program that's already compiled. Each language has a way
  to say so: Rust a struct with no fields that can be made, and a marker that keeps it
  from being sent between threads, which Rust can't know is safe, ctypes an empty
  `Structure`, Koffi `koffi.opaque`, Dart a class that extends `Opaque`, and Go a
  `*C.Tally` from the header. Kotlin has only `ADDRESS`, so any pointer could be passed
  for a `Tally`, and nothing would say so.
- **A wrapper that owns it.** No version uses the C functions directly in `main`. Each
  wraps them in a type of its own that owns the `Tally`, and frees it once: C++ with a
  `unique_ptr` whose deleter is `tally_free`, so that the wrapper can be moved but not
  copied, Rust with `Drop`, Go with a `Close` that `run` defers, Python with a context
  manager, JavaScript and TypeScript with `close` in a `finally`, Dart with `close` and
  a `NativeFinalizer` in case `close` is never called, and Kotlin with `AutoCloseable`
  and `use`. The unsafe part of the code is then in one place, where it can be checked
  once, and the rest of the program uses a type that can't be used wrongly, or not
  easily.
- **Words that belong to the `Tally`.** `tally_top`'s words point into the `Tally`, and
  are freed with it. C prints them before it calls `tally_free`. Rust's `top` returns
  `&str`s that borrow from the `WordCount`, so the compiler won't let them be used after
  it's dropped. The other versions copy each word into a string of their own: Go with
  `C.GoStringN`, Python by reading a `c_char_p` field, which ctypes copies into `bytes`,
  Koffi as it fills in the objects, Dart with `toDartString`, and Kotlin with its own
  `cString`. C++ returns the `TallyEntry`s as they are, which is safe because `main`
  prints them while the `WordCount` is alive, and nothing in the language would stop a
  version that didn't.
- **Lending bytes to C.** `tally_add` takes a pointer and a length, and reads the bytes
  only during the call. C, C++, Rust, Go, Python, and JavaScript lend C their own
  memory, with no copy: a Rust slice, a Go slice, which may be lent for the length of a
  call if it holds no Go pointers, a Python `bytes` object, whose memory CPython never
  moves, and a Node `Buffer`. Dart and Kotlin copy the bytes into C's memory, since
  their collectors may move their own arrays. Go can't take the address of the first
  element of an empty slice, so it passes `nil`, which is safe, since the library reads
  no bytes when the length is 0.
- **Out-parameters.** `tally_add` reports the offset of a bad byte through a `size_t *`.
  C, C++, Rust, and Go pass the address of a variable, ctypes passes `byref(offset)`,
  Koffi passes a one-element array for a parameter marked `_Out_`, and fills it in after
  the call, and Dart and Kotlin allocate a `size_t` in an arena, and read it.
  `tally_top` fills in an array that the caller gives it, which each version allocates
  in its own way: on the stack in C, as a `Vec` with room for ten in Rust, whose length
  is set to what C wrote, and as a ctypes array, an `_Out_` array of objects in Koffi,
  and C memory in Dart and Kotlin.
- **Strings from C.** `tally_error` returns a `const char *` to a string that the
  library never frees, which each version reads into a string of its own: Rust with
  `CStr::from_ptr`, Go with `C.GoString`, ctypes and Koffi from the return type, Dart
  with `toDartString`, and Kotlin with `reinterpret`, since a pointer that C returns is,
  to Java, a segment of length 0, which it can't read until the program says how long it
  is.

Test 11 has `'\0'` bytes in the text, which `tally` treats as spaces. Since `tally_add`
takes a length, they reach it in every language; a library that took a C string would
never see what came after the first.

---

## 23.6 Memory and ownership

Every pointer that crosses the boundary raises two questions: how long is it valid, and
who frees what it points at? C has no way to say either in its types, so a header says
it in comments, and each program follows them. There are three kinds of memory involved.

**The language's own memory, lent to C.** C can read or write a language's memory during
a call, if the runtime won't move it or free it until the call returns. C++ and Rust
never move anything that isn't moved explicitly. CPython never moves an object, and the
bytes of a Node `Buffer` live outside JavaScript's heap, where they don't move. Go's
collector doesn't move objects today, but Go reserves the right, so cgo's rules say that
C may use a pointer to Go memory only during the call, and only if that memory holds no
Go pointers, and cgo checks the second rule at run time, and panics. Dart's and Java's
collectors do move objects, so a Dart `Uint8List` or a Java array is copied into C's
memory; Java 22 allows an array to be passed to a call marked
`Linker.Option.critical(true)`, during which the collector waits.

**C's memory, owned by the program.** `calloc` in Dart, an `Arena` in Kotlin, ctypes'
arrays and `create_string_buffer`, and `C.CString` in Go all allocate memory that the
collector doesn't move. Some of it is freed for you: a ctypes array when the Python
object is freed, an `Arena` when it's closed, and everything from Dart's `using` when
the function returns. `C.CString`'s and `calloc`'s memory is freed only by `C.free` and
`calloc.free`.

**The library's memory.** What a library allocates, it says how to free. `tally_new`'s
`Tally` goes back to `tally_free`, and `template_render`'s result to `template_free`,
even though both are from `malloc`: the program shouldn't assume that, since the library
could change how it allocates, and on Windows, each DLL can have its own C runtime,
whose `free` doesn't know the others' memory. Nor can a language's own allocator free
it: not Rust's `Box`, not Go's collector, and not Python's memory manager.

Garbage-collected languages can tie C's memory to an object's life, with a **finalizer**
that frees it when the object becomes garbage: Python has `weakref.finalize`, JavaScript
`FinalizationRegistry`, Dart `NativeFinalizer`, and Java `Cleaner`. But a collector runs
when its own memory is short, and a `WordCount` takes a few bytes of it while its
`Tally` may take megabytes of C's. It runs at its own time, so a `Tally` may live long
after its last use, and maybe until the program ends. So the examples free their C
objects explicitly, as a file is closed, and Dart's finalizer is there only for a
`WordCount` that someone forgot to close. Exercise 23.2 counts what's left alive at the
end, which only explicit frees can bring to 0.

The other half of the question is how long C may keep a pointer. Everything in examples
01 and 02 is used by C only during the call that it's passed to, which every FFI
supports. Exercise 23.3's library keeps both a function pointer and a context after the
call returns, and that's where each language's rules differ most: Koffi's callbacks last
for one call unless registered, ctypes' last as long as the Python object, and Go
forbids C to keep a pointer to Go memory at all.

The tools for finding mistakes are C's. Valgrind runs a program, in any language, and
reports memory that was read after it was freed, or never freed, though a runtime's own
memory makes its report long. AddressSanitizer, `-fsanitize=address`, does the same
faster, built into C and C++ programs, into Rust's with the nightly compiler, and into
Go's with `go build -asan`.

---

## 23.7 Callbacks with state

`qsort`'s comparison needed nothing but its two arguments. Most callbacks need more: a
GUI toolkit's button needs to know which window it's in, and a database's row callback
needs somewhere to put the rows. Example 03 fills in a template, with `template`, a C
library that finds each `{{name}}` and calls back into the program for its value. The
input starts with the values, one `name=value` on each line, up to the first blank line,
and the rest is the template. The callback needs the table of values, and it needs
somewhere to say which name had none, so that the error can name it. This is the header:

```c
// template: fills in templates such as "Dear {{name}}," with a C interface that any
// language can call. The library finds each {{name}}, and calls back into the caller's
// code for its value, so the values can come from anywhere: a table, a database, or a
// function. A name is an ASCII letter or "_", then letters, digits, and "_", and can
// have spaces around it inside the braces, as in {{ name }}.
#ifndef TEMPLATE_H
#define TEMPLATE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where a callback writes a value. It's opaque, and valid only during the call.
typedef struct TemplateOutput TemplateOutput;

// Called once for each {{name}}, in order. The name is name_length bytes, without a
// '\0' after it, and context is whatever the caller passed to template_render, which
// the library doesn't look at. The callback writes the value with template_write, and
// returns 0, or returns anything else to stop, and template_render then fails with
// TEMPLATE_LOOKUP_FAILED.
typedef int (*TemplateLookup)(void *context, const char *name, size_t name_length,
                              TemplateOutput *out);

// Appends length bytes of text to the output. The library copies them.
void template_write(TemplateOutput *out, const char *text, size_t length);

enum {
    TEMPLATE_OK = 0,
    TEMPLATE_UNCLOSED = 1,       // "{{" with no "}}" after it on the same line
    TEMPLATE_BAD_NAME = 2,       // what's between the braces isn't a name
    TEMPLATE_LOOKUP_FAILED = 3,  // the callback returned something other than 0
    TEMPLATE_NO_MEMORY = 4,
};

// Where rendering stopped, and why. Lines and columns count from 1, and a column counts
// characters, not bytes. They point at the "{{" of the part that failed.
typedef struct {
    int code;
    uint32_t line;
    uint32_t column;
} TemplateError;

// Renders text, which is length bytes long and needn't end with '\0'. Returns the
// result, ending with '\0', and sets *result_length to its length without the '\0'.
// The result is the caller's, and it must give it to template_free. On a failure,
// returns NULL and fills in *error.
char *template_render(const char *text, size_t length, TemplateLookup lookup, void *context,
                      size_t *result_length, TemplateError *error);

// Frees a result of template_render. template_free(NULL) does nothing.
void template_free(char *result);

// A message for an error code. The string is static: the caller mustn't free it.
const char *template_error(int code);

#ifdef __cplusplus
}
#endif

#endif
```

For the values and template in test 01, it prints

```text
$ render < tests/01-example.in
Dear Ada,

The book you asked for, Notes on the Analytical Engine, is waiting for you at the desk.
Please collect it by Friday.
```

and for a name with no value, the line and column of its `{{`, counted from the start of
the input, and the name, which the program had to keep, since the library knows only
that the callback failed:

```text
$ printf 'name=Ada\n\nDear {{name}},\nWelcome to {{ city }}.\n' | render
render: line 4, column 12: no value for "city"
```

**C**

```c
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <template.h>

typedef struct {
    const char *name, *value;
    size_t name_length, value_length;
} Value;

// What the callback needs, which template_render passes it as a void *: the values,
// and room to say which name had no value.
typedef struct {
    const Value *values;
    size_t count;
    const char *missing;
    size_t missing_length;
} Context;

// The callback. C can't tell what context points at, so it's cast back to the type
// that main passed. Later values win, so the search goes from the end.
static int lookup(void *context, const char *name, size_t name_length, TemplateOutput *out) {
    Context *c = context;
    for (size_t i = c->count; i-- > 0;) {
        const Value *v = &c->values[i];
        if (v->name_length == name_length && memcmp(v->name, name, name_length) == 0) {
            template_write(out, v->value, v->value_length);
            return 0;
        }
    }
    c->missing = name;
    c->missing_length = name_length;
    return 1;
}

static char *read_all(FILE *in, size_t *length) {
    size_t capacity = 4096;
    char *text = malloc(capacity);
    *length = 0;
    for (size_t n; text != NULL && (n = fread(text + *length, 1, capacity - *length, in)) > 0;) {
        *length += n;
        if (*length == capacity) {
            char *grown = realloc(text, capacity *= 2);
            if (grown == NULL) free(text);
            text = grown;
        }
    }
    return text;
}

int main(void) {
    size_t length;
    char *input = read_all(stdin, &length);
    if (input == NULL) {
        fputs("render: out of memory\n", stderr);
        return 1;
    }
    // The values, as pointers into the input, up to the first blank line.
    Value *values = malloc((length / 2 + 1) * sizeof *values);
    size_t count = 0, at = 0;
    uint32_t lines = 0;  // the number of lines before the template
    int status = 0;
    while (at < length && values != NULL) {
        char *newline = memchr(input + at, '\n', length - at);
        size_t end = newline ? (size_t)(newline - input) : length;
        size_t next = newline ? end + 1 : length;
        lines++;
        if (end > at && input[end - 1] == '\r') end--;
        if (end == at) {
            at = next;
            break;
        }
        char *equals = memchr(input + at, '=', end - at);
        if (equals == NULL) {
            fprintf(stderr, "render: line %" PRIu32 ": expected name=value\n", lines);
            status = 1;
        } else {
            values[count++] = (Value){input + at, equals + 1, (size_t)(equals - (input + at)),
                                      (size_t)(input + end - equals - 1)};
        }
        at = next;
    }
    if (values == NULL) {
        fputs("render: out of memory\n", stderr);
        return 1;
    }
    if (status == 0) {
        Context context = {values, count, NULL, 0};
        TemplateError error;
        size_t result_length;
        char *result = template_render(input + at, length - at, lookup, &context,
                                       &result_length, &error);
        if (result != NULL) {
            fwrite(result, 1, result_length, stdout);
            template_free(result);
        } else if (error.code == TEMPLATE_LOOKUP_FAILED) {
            fprintf(stderr,
                    "render: line %" PRIu32 ", column %" PRIu32 ": no value for \"%.*s\"\n",
                    lines + error.line, error.column, (int)context.missing_length,
                    context.missing);
            status = 1;
        } else {
            fprintf(stderr, "render: line %" PRIu32 ", column %" PRIu32 ": %s\n",
                    lines + error.line, error.column, template_error(error.code));
            status = 1;
        }
    }
    free(values);
    free(input);
    return status;
}
```

**C++**

```cpp
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <template.h>

namespace {

// Renders templates with values from a map. C can't call a member function, or a
// lambda that captures anything, so the callback is a static function, and the object
// travels to it as the void * context.
class Renderer {
  public:
    explicit Renderer(std::map<std::string, std::string, std::less<>> values)
        : values_(std::move(values)) {}

    // The result, or nothing, with the error in error.
    bool render(std::string_view text, std::string &result, TemplateError &error) {
        std::size_t length = 0;
        // The result is C's, from malloc, so a unique_ptr gives it back with template_free.
        std::unique_ptr<char, decltype(&template_free)> rendered(
            template_render(text.data(), text.size(), lookup, this, &length, &error),
            template_free);
        if (!rendered) return false;
        result.assign(rendered.get(), length);
        return true;
    }

    const std::string &missing() const { return missing_; }

  private:
    // An exception mustn't go through C's frames, which can't be unwound, so any is
    // caught here, and turned into a return value. noexcept says that none escapes.
    static int lookup(void *context, const char *name, std::size_t name_length,
                      TemplateOutput *out) noexcept {
        auto *self = static_cast<Renderer *>(context);
        try {
            std::string_view key(name, name_length);
            auto found = self->values_.find(key);
            if (found == self->values_.end()) {
                self->missing_ = key;
                return 1;
            }
            template_write(out, found->second.data(), found->second.size());
            return 0;
        } catch (...) {
            return 1;
        }
    }

    std::map<std::string, std::string, std::less<>> values_;
    std::string missing_;
};

}  // namespace

int main() {
    std::string input{std::istreambuf_iterator<char>(std::cin), {}};
    std::map<std::string, std::string, std::less<>> values;
    std::size_t at = 0;
    std::uint32_t lines = 0;  // the number of lines before the template
    int status = 0;
    while (at < input.size()) {
        std::size_t end = input.find('\n', at);
        std::size_t next = end == std::string::npos ? input.size() : end + 1;
        if (end == std::string::npos) end = input.size();
        lines++;
        std::string_view line(input.data() + at, end - at);
        at = next;
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.empty()) break;
        std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) {
            std::cerr << "render: line " << lines << ": expected name=value\n";
            status = 1;
            continue;
        }
        // Later values win.
        values.insert_or_assign(std::string(line.substr(0, equals)),
                                std::string(line.substr(equals + 1)));
    }
    if (status != 0) return status;
    Renderer renderer(std::move(values));
    std::string result;
    TemplateError error{};
    if (renderer.render(std::string_view(input).substr(at), result, error)) {
        std::cout << result;
        return 0;
    }
    std::cerr << "render: line " << lines + error.line << ", column " << error.column << ": ";
    if (error.code == TEMPLATE_LOOKUP_FAILED) {
        std::cerr << "no value for \"" << renderer.missing() << "\"\n";
    } else {
        std::cerr << template_error(error.code) << '\n';
    }
    return 1;
}
```

**Rust**

```rust
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
use std::collections::HashMap;
use std::ffi::{CStr, c_char, c_int, c_void};
use std::io::{self, Read, Write};
use std::process::ExitCode;

mod ffi {
    use std::ffi::{c_char, c_int, c_void};

    #[repr(C)]
    pub struct TemplateOutput {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    // A pointer to a C function. Option, since C may pass NULL, which Rust's fn types
    // can't be: Rust lays out None as NULL.
    pub type TemplateLookup = Option<
        unsafe extern "C" fn(*mut c_void, *const c_char, usize, *mut TemplateOutput) -> c_int,
    >;

    #[repr(C)]
    #[derive(Default)]
    pub struct TemplateError {
        pub code: c_int,
        pub line: u32,
        pub column: u32,
    }

    pub const TEMPLATE_LOOKUP_FAILED: c_int = 3;

    #[link(name = "template")]
    unsafe extern "C" {
        pub fn template_write(out: *mut TemplateOutput, text: *const c_char, length: usize);
        pub fn template_render(
            text: *const c_char,
            length: usize,
            lookup: TemplateLookup,
            context: *mut c_void,
            result_length: *mut usize,
            error: *mut TemplateError,
        ) -> *mut c_char;
        pub fn template_free(result: *mut c_char);
        pub fn template_error(code: c_int) -> *const c_char;
    }
}

// What the callback needs: the values, and room to say which name had no value.
struct Context<'a> {
    values: &'a HashMap<&'a [u8], &'a [u8]>,
    missing: Vec<u8>,
}

// The callback, extern "C" so that C can call it, which gets the Context back from the
// void * that render passed. A panic that reaches C's frames aborts the program, so the
// code here doesn't panic: it returns 1 to stop instead.
unsafe extern "C" fn lookup(
    context: *mut c_void,
    name: *const c_char,
    name_length: usize,
    out: *mut ffi::TemplateOutput,
) -> c_int {
    // SAFETY: context is the &mut Context that render passed, which outlives the call,
    // and name points at name_length bytes.
    let (context, name) = unsafe {
        (
            &mut *context.cast::<Context>(),
            std::slice::from_raw_parts(name.cast(), name_length),
        )
    };
    match context.values.get(name) {
        Some(value) => {
            // SAFETY: out is valid during the call, and value is value.len() bytes.
            unsafe { ffi::template_write(out, value.as_ptr().cast(), value.len()) };
            0
        }
        None => {
            context.missing = name.to_vec();
            1
        }
    }
}

enum RenderError {
    Lookup {
        line: u32,
        column: u32,
        name: Vec<u8>,
    },
    Other {
        line: u32,
        column: u32,
        message: &'static str,
    },
}

fn render(text: &[u8], values: &HashMap<&[u8], &[u8]>) -> Result<Vec<u8>, RenderError> {
    let mut context = Context {
        values,
        missing: Vec::new(),
    };
    let mut length = 0;
    let mut error = ffi::TemplateError::default();
    // SAFETY: text is text.len() bytes, context lives until after the call, and lookup
    // has the type that template.h says.
    let result = unsafe {
        ffi::template_render(
            text.as_ptr().cast(),
            text.len(),
            Some(lookup),
            (&raw mut context).cast(),
            &mut length,
            &mut error,
        )
    };
    if result.is_null() {
        let (line, column) = (error.line, error.column);
        return Err(if error.code == ffi::TEMPLATE_LOOKUP_FAILED {
            RenderError::Lookup {
                line,
                column,
                name: context.missing,
            }
        } else {
            // SAFETY: template_error returns a static C string.
            let message = unsafe { CStr::from_ptr(ffi::template_error(error.code)) };
            RenderError::Other {
                line,
                column,
                message: message.to_str().unwrap_or("error"),
            }
        });
    }
    // Copied into a Vec, whose memory is Rust's, and the C string given back to C: Rust's
    // allocator and C's malloc are different, and each must free only its own.
    // SAFETY: result points at length bytes, and is freed once, here.
    unsafe {
        let rendered = std::slice::from_raw_parts(result.cast::<u8>(), length).to_vec();
        ffi::template_free(result);
        Ok(rendered)
    }
}

fn main() -> ExitCode {
    let mut input = Vec::new();
    io::stdin()
        .read_to_end(&mut input)
        .expect("render: can't read stdin");
    let mut values: HashMap<&[u8], &[u8]> = HashMap::new();
    let mut at = 0;
    let mut lines = 0; // the number of lines before the template
    let mut ok = true;
    while at < input.len() {
        let end = input[at..]
            .iter()
            .position(|&b| b == b'\n')
            .map_or(input.len(), |i| at + i);
        let mut line = &input[at..end];
        at = (end + 1).min(input.len());
        lines += 1;
        if let Some(rest) = line.strip_suffix(b"\r") {
            line = rest;
        }
        if line.is_empty() {
            break;
        }
        match line.iter().position(|&b| b == b'=') {
            // Later values win.
            Some(equals) => _ = values.insert(&line[..equals], &line[equals + 1..]),
            None => {
                eprintln!("render: line {lines}: expected name=value");
                ok = false;
            }
        }
    }
    if !ok {
        return ExitCode::FAILURE;
    }
    match render(&input[at..], &values) {
        Ok(result) => {
            io::stdout()
                .write_all(&result)
                .expect("render: can't write stdout");
            ExitCode::SUCCESS
        }
        Err(RenderError::Lookup { line, column, name }) => {
            let name = String::from_utf8_lossy(&name);
            eprintln!(
                "render: line {}, column {column}: no value for \"{name}\"",
                lines + line
            );
            ExitCode::FAILURE
        }
        Err(RenderError::Other {
            line,
            column,
            message,
        }) => {
            eprintln!("render: line {}, column {column}: {message}", lines + line);
            ExitCode::FAILURE
        }
    }
}
```

**Go**

```go
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
package main

/*
#cgo LDFLAGS: -ltemplate
#include <template.h>

// Written in Go, below, and exported to C.
int goLookup(void *context, char *name, size_t name_length, TemplateOutput *out);
*/
import "C"

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"os"
	"runtime/cgo"
	"unsafe"
)

// What the callback needs: the values, and room to say which name had no value.
type context struct {
	values  map[string][]byte
	missing string
}

// The callback, which C calls through the function that cgo writes for //export. C
// mustn't keep a pointer to Go memory that holds Go pointers, as a map does, so the
// context travels as a cgo.Handle, a number that stands for a Go value, and C gets a
// pointer to that number.
//
//export goLookup
func goLookup(handle unsafe.Pointer, name *C.char, length C.size_t, out *C.TemplateOutput) C.int {
	c := (*(*cgo.Handle)(handle)).Value().(*context)
	key := C.GoStringN(name, C.int(length))
	value, ok := c.values[key]
	if !ok {
		c.missing = key
		return 1
	}
	if len(value) > 0 {
		C.template_write(out, (*C.char)(unsafe.Pointer(&value[0])), C.size_t(len(value)))
	}
	return 0
}

type renderError struct {
	line, column int
	message      string
}

func render(text []byte, values map[string][]byte) ([]byte, *renderError) {
	c := &context{values: values}
	handle := cgo.NewHandle(c)
	// A Handle keeps its value alive until it's deleted.
	defer handle.Delete()
	var length C.size_t
	var e C.TemplateError
	var p *C.char
	if len(text) > 0 {
		p = (*C.char)(unsafe.Pointer(&text[0]))
	}
	result := C.template_render(p, C.size_t(len(text)), (C.TemplateLookup)(C.goLookup),
		unsafe.Pointer(&handle), &length, &e)
	if result == nil {
		message := C.GoString(C.template_error(e.code))
		if e.code == C.TEMPLATE_LOOKUP_FAILED {
			message = fmt.Sprintf("no value for %q", c.missing)
		}
		return nil, &renderError{int(e.line), int(e.column), message}
	}
	// C.GoBytes copies C's memory into Go's, and then C's is given back to C.
	defer C.template_free(result)
	return C.GoBytes(unsafe.Pointer(result), C.int(length)), nil
}

func run() int {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "render:", err)
		return 1
	}
	values := map[string][]byte{}
	at, lines, status := 0, 0, 0 // lines: the number of lines before the template
	for at < len(input) {
		end := len(input)
		if i := bytes.IndexByte(input[at:], '\n'); i >= 0 {
			end = at + i
		}
		line := bytes.TrimSuffix(input[at:end], []byte("\r"))
		at = min(end+1, len(input))
		lines++
		if len(line) == 0 {
			break
		}
		name, value, found := bytes.Cut(line, []byte("="))
		if !found {
			fmt.Fprintf(os.Stderr, "render: line %d: expected name=value\n", lines)
			status = 1
			continue
		}
		values[string(name)] = value // later values win
	}
	if status != 0 {
		return status
	}
	result, e := render(input[at:], values)
	if e != nil {
		fmt.Fprintf(os.Stderr, "render: line %d, column %d: %s\n", lines+e.line, e.column, e.message)
		return 1
	}
	out := bufio.NewWriter(os.Stdout)
	out.Write(result)
	out.Flush()
	return 0
}

func main() {
	os.Exit(run())
}
```

**Python**

```python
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
```

**JavaScript**

```js
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import { readFileSync } from "node:fs";
import koffi from "koffi";

const lib = koffi.load(
  process.platform === "darwin" ? "libtemplate.dylib" : "libtemplate.so",
);

koffi.opaque("TemplateOutput");
koffi.struct("TemplateError", {
  code: "int",
  line: "uint32_t",
  column: "uint32_t",
});
// The callback's type. The name is a pointer to bytes with no '\0' after them, so it's
// a void *, which the callback decodes with its length; a const char * would read on to
// the next '\0'.
const TemplateLookup = koffi.proto(
  "int TemplateLookup(void *context, const void *name, size_t name_length, TemplateOutput *out)",
);
const templateWrite = lib.func(
  "void template_write(TemplateOutput *out, const char *text, size_t length)",
);
// The result is a void *, not a char *, which Koffi would copy into a string, losing the
// pointer that template_free needs.
const templateRender = lib.func(
  "void *template_render(const char *text, size_t length, TemplateLookup *lookup, " +
    "void *context, _Out_ size_t *result_length, _Out_ TemplateError *error)",
);
const templateFree = lib.func("void template_free(void *result)");
const templateError = lib.func("const char *template_error(int code)");

const TEMPLATE_LOOKUP_FAILED = 3;

class RenderError extends Error {
  constructor(line, column, message) {
    super(message);
    this.line = line;
    this.column = column;
  }
}

function render(text, values) {
  let missing = "";
  // A closure: it reads values, and sets missing, so it needs no context pointer, and
  // the context is null. An exception mustn't go back through C, so a callback that can
  // fail catches its own, and returns 1. This one can't fail.
  const lookup = (_context, name, length, out) => {
    const key = Buffer.from(koffi.view(name, Number(length))).toString(
      "latin1",
    );
    const value = values.get(key);
    if (value === undefined) {
      missing = key;
      return 1;
    }
    templateWrite(out, value, value.length);
    return 0;
  };
  const length = [0];
  const error = [null];
  // A JavaScript function passed straight to C is a callback for the length of the call.
  const result = templateRender(text, text.length, lookup, null, length, error);
  if (result === null) {
    const { code, line, column } = error[0];
    const message =
      code === TEMPLATE_LOOKUP_FAILED
        ? `no value for "${missing}"`
        : templateError(code);
    throw new RenderError(line, column, message);
  }
  try {
    // view sees C's memory, without copying it, as an ArrayBuffer. Buffer.from would see
    // it too, but from a Uint8Array, it copies the bytes into Node's memory, which they
    // need to be in before template_free.
    return Buffer.from(new Uint8Array(koffi.view(result, Number(length[0]))));
  } finally {
    templateFree(result);
  }
}

// Bytes, with the names as latin1 strings, one character to each byte, so that any
// bytes can be a key.
const input = readFileSync(0);
const values = new Map();
let at = 0,
  lines = 0,
  status = 0; // lines: the number of lines before the template
while (at < input.length) {
  let end = input.indexOf(0x0a, at);
  if (end === -1) end = input.length;
  let line = input.subarray(at, end);
  at = Math.min(end + 1, input.length);
  lines++;
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) break;
  const equals = line.indexOf(0x3d);
  if (equals === -1) {
    process.stderr.write(`render: line ${lines}: expected name=value\n`);
    status = 1;
    continue;
  }
  values.set(
    line.subarray(0, equals).toString("latin1"),
    line.subarray(equals + 1),
  );
}
if (status === 0) {
  try {
    process.stdout.write(render(input.subarray(at), values));
  } catch (error) {
    if (!(error instanceof RenderError)) throw error;
    process.stderr.write(
      `render: line ${lines + error.line}, column ${error.column}: ${error.message}\n`,
    );
    status = 1;
  }
}
process.exitCode = status;
```

**TypeScript**

```ts
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import { readFileSync } from "node:fs";
import koffi from "koffi";

const lib = koffi.load(
  process.platform === "darwin" ? "libtemplate.dylib" : "libtemplate.so",
);

koffi.opaque("TemplateOutput");
koffi.struct("TemplateError", {
  code: "int",
  line: "uint32_t",
  column: "uint32_t",
});
// The callback's type. The name is a pointer to bytes with no '\0' after them, so it's
// a void *, which the callback decodes with its length; a const char * would read on to
// the next '\0'.
koffi.proto(
  "int TemplateLookup(void *context, const void *name, size_t name_length, TemplateOutput *out)",
);
const templateWrite = lib.func(
  "void template_write(TemplateOutput *out, const char *text, size_t length)",
);
// The result is a void *, not a char *, which Koffi would copy into a string, losing the
// pointer that template_free needs.
const templateRender = lib.func(
  "void *template_render(const char *text, size_t length, TemplateLookup *lookup, " +
    "void *context, _Out_ size_t *result_length, _Out_ TemplateError *error)",
);
const templateFree = lib.func("void template_free(void *result)");
const templateError = lib.func("const char *template_error(int code)");

const TEMPLATE_LOOKUP_FAILED = 3;

// What Koffi makes of a TemplateError, which TypeScript takes on trust.
interface TemplateError {
  code: number;
  line: number;
  column: number;
}

// The callback's TypeScript type. Pointers from C are objects that TypeScript can't see
// into, so they're unknown, which can only be passed on, to Koffi.
type Lookup = (
  context: unknown,
  name: unknown,
  length: number | bigint,
  out: unknown,
) => number;

class RenderError extends Error {
  readonly line: number;
  readonly column: number;

  constructor(line: number, column: number, message: string) {
    super(message);
    this.line = line;
    this.column = column;
  }
}

function render(text: Buffer, values: Map<string, Buffer>): Buffer {
  let missing = "";
  // A closure: it reads values, and sets missing, so it needs no context pointer, and
  // the context is null. An exception mustn't go back through C, so a callback that can
  // fail catches its own, and returns 1. This one can't fail.
  const lookup: Lookup = (_context, name, length, out) => {
    const key = Buffer.from(koffi.view(name, Number(length))).toString(
      "latin1",
    );
    const value = values.get(key);
    if (value === undefined) {
      missing = key;
      return 1;
    }
    templateWrite(out, value, value.length);
    return 0;
  };
  const length: [number | bigint] = [0];
  const error: [TemplateError | null] = [null];
  // A JavaScript function passed straight to C is a callback for the length of the call.
  const result: unknown = templateRender(
    text,
    text.length,
    lookup,
    null,
    length,
    error,
  );
  if (result === null) {
    const { code, line, column } = error[0]!;
    const message =
      code === TEMPLATE_LOOKUP_FAILED
        ? `no value for "${missing}"`
        : (templateError(code) as string);
    throw new RenderError(line, column, message);
  }
  try {
    // view sees C's memory, without copying it, as an ArrayBuffer. Buffer.from would see
    // it too, but from a Uint8Array, it copies the bytes into Node's memory, which they
    // need to be in before template_free.
    return Buffer.from(new Uint8Array(koffi.view(result, Number(length[0]))));
  } finally {
    templateFree(result);
  }
}

// Bytes, with the names as latin1 strings, one character to each byte, so that any
// bytes can be a key.
const input = readFileSync(0);
const values = new Map<string, Buffer>();
let at = 0,
  lines = 0,
  status = 0; // lines: the number of lines before the template
while (at < input.length) {
  let end = input.indexOf(0x0a, at);
  if (end === -1) end = input.length;
  let line = input.subarray(at, end);
  at = Math.min(end + 1, input.length);
  lines++;
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) break;
  const equals = line.indexOf(0x3d);
  if (equals === -1) {
    process.stderr.write(`render: line ${lines}: expected name=value\n`);
    status = 1;
    continue;
  }
  values.set(
    line.subarray(0, equals).toString("latin1"),
    line.subarray(equals + 1),
  );
}
if (status === 0) {
  try {
    process.stdout.write(render(input.subarray(at), values));
  } catch (error) {
    if (!(error instanceof RenderError)) throw error;
    process.stderr.write(
      `render: line ${lines + error.line}, column ${error.column}: ${error.message}\n`,
    );
    status = 1;
  }
}
process.exitCode = status;
```

**Dart**

```dart
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libtemplate.dylib' : 'libtemplate.so',
);

final class TemplateOutput extends Opaque {}

final class TemplateError extends Struct {
  @Int()
  external int code;
  @Uint32()
  external int line;
  @Uint32()
  external int column;
}

const templateLookupFailed = 3;

// The callback's C type.
typedef TemplateLookup =
    Int Function(Pointer<Void>, Pointer<Uint8>, Size, Pointer<TemplateOutput>);

final templateWrite = lib
    .lookupFunction<
      Void Function(Pointer<TemplateOutput>, Pointer<Uint8>, Size),
      void Function(Pointer<TemplateOutput>, Pointer<Uint8>, int)
    >('template_write');
final templateRender = lib
    .lookupFunction<
      Pointer<Uint8> Function(
        Pointer<Uint8>,
        Size,
        Pointer<NativeFunction<TemplateLookup>>,
        Pointer<Void>,
        Pointer<Size>,
        Pointer<TemplateError>,
      ),
      Pointer<Uint8> Function(
        Pointer<Uint8>,
        int,
        Pointer<NativeFunction<TemplateLookup>>,
        Pointer<Void>,
        Pointer<Size>,
        Pointer<TemplateError>,
      )
    >('template_render');
final templateFree = lib
    .lookupFunction<
      Void Function(Pointer<Uint8>),
      void Function(Pointer<Uint8>)
    >('template_free');
final templateError = lib
    .lookupFunction<Pointer<Utf8> Function(Int), Pointer<Utf8> Function(int)>(
      'template_error',
    );

class RenderError implements Exception {
  final int line, column;
  final String message;
  RenderError(this.line, this.column, this.message);
}

// Copies bytes into C's memory, from the arena.
Pointer<Uint8> toNative(Arena arena, List<int> bytes) {
  final p = arena<Uint8>(bytes.isEmpty ? 1 : bytes.length);
  p.asTypedList(bytes.length).setAll(0, bytes);
  return p;
}

Uint8List render(Uint8List text, Map<String, Uint8List> values) {
  var missing = '';
  return using((arena) {
    // A closure: it reads values, and sets missing, so it needs no context pointer.
    // NativeCallable.isolateLocal makes a C function pointer that calls it, on this
    // thread, while C runs; exceptionalReturn is what C gets if it throws.
    final callback = NativeCallable<TemplateLookup>.isolateLocal((
      Pointer<Void> context,
      Pointer<Uint8> name,
      int length,
      Pointer<TemplateOutput> out,
    ) {
      final key = latin1.decode(name.asTypedList(length));
      final value = values[key];
      if (value == null) {
        missing = key;
        return 1;
      }
      templateWrite(out, toNative(arena, value), value.length);
      return 0;
    }, exceptionalReturn: 1);
    final length = arena<Size>();
    final error = arena<TemplateError>();
    final result = templateRender(
      toNative(arena, text),
      text.length,
      callback.nativeFunction,
      nullptr,
      length,
      error,
    );
    // Unlike a pointer from fromFunction, a NativeCallable must be closed, after which
    // C mustn't call it.
    callback.close();
    if (result == nullptr) {
      final message = error.ref.code == templateLookupFailed
          ? 'no value for "$missing"'
          : templateError(error.ref.code).toDartString();
      throw RenderError(error.ref.line, error.ref.column, message);
    }
    // asTypedList sees C's memory; fromList copies it into Dart's, before it's freed.
    final rendered = Uint8List.fromList(result.asTypedList(length.value));
    templateFree(result);
    return rendered;
  });
}

Future<void> main() async {
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  // The names as latin1 strings, one character to each byte, so that any bytes can be
  // a key.
  final values = <String, Uint8List>{};
  var at = 0, status = 0;
  var lines = 0; // the number of lines before the template
  while (at < bytes.length) {
    var end = bytes.indexOf(0x0a, at);
    if (end == -1) end = bytes.length;
    var line = Uint8List.sublistView(bytes, at, end);
    at = end + 1 < bytes.length ? end + 1 : bytes.length;
    lines++;
    if (line.isNotEmpty && line.last == 0x0d) {
      line = Uint8List.sublistView(line, 0, line.length - 1);
    }
    if (line.isEmpty) break;
    final equals = line.indexOf(0x3d);
    if (equals == -1) {
      stderr.writeln('render: line $lines: expected name=value');
      status = 1;
      continue;
    }
    values[latin1.decode(Uint8List.sublistView(line, 0, equals))] =
        Uint8List.sublistView(line, equals + 1); // later values win
  }
  if (status == 0) {
    try {
      stdout.add(render(Uint8List.sublistView(bytes, at), values));
    } on RenderError catch (error) {
      stderr.writeln(
        'render: line ${lines + error.line}, column ${error.column}: '
        '${error.message}',
      );
      status = 1;
    }
  }
  exitCode = status;
}
```

**Kotlin**

```kotlin
// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import java.lang.foreign.Arena
import java.lang.foreign.FunctionDescriptor
import java.lang.foreign.Linker
import java.lang.foreign.MemoryLayout
import java.lang.foreign.MemorySegment
import java.lang.foreign.SymbolLookup
import java.lang.foreign.ValueLayout.ADDRESS
import java.lang.foreign.ValueLayout.JAVA_BYTE
import java.lang.foreign.ValueLayout.JAVA_INT
import java.lang.foreign.ValueLayout.JAVA_LONG
import java.lang.invoke.MethodHandle
import java.lang.invoke.MethodHandles
import java.lang.invoke.MethodType
import kotlin.system.exitProcess

val linker: Linker = Linker.nativeLinker()
val templateLib: SymbolLookup =
    SymbolLookup.libraryLookup(System.mapLibraryName("template"), Arena.global())

fun function(name: String, descriptor: FunctionDescriptor): MethodHandle =
    linker.downcallHandle(templateLib.find(name).orElseThrow(), descriptor)

val TEMPLATE_ERROR =
    MemoryLayout.structLayout(
        JAVA_INT.withName("code"),
        JAVA_INT.withName("line"),
        JAVA_INT.withName("column"),
    )

fun offsetOf(field: String) =
    TEMPLATE_ERROR.byteOffset(MemoryLayout.PathElement.groupElement(field))

// The callback's C type: it takes a context, a name and its length, and the output.
val LOOKUP: FunctionDescriptor =
    FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS)

val templateWrite =
    function("template_write", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, JAVA_LONG))
val templateRender =
    function(
        "template_render",
        FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, ADDRESS, ADDRESS),
    )
val templateFree = function("template_free", FunctionDescriptor.ofVoid(ADDRESS))
val templateError = function("template_error", FunctionDescriptor.of(ADDRESS, JAVA_INT))

const val TEMPLATE_LOOKUP_FAILED = 3

fun MemorySegment.cString(): String {
    val all = reinterpret(Long.MAX_VALUE)
    var length = 0L
    while (all.get(JAVA_BYTE, length) != 0.toByte()) length++
    return String(all.asSlice(0, length).toArray(JAVA_BYTE), Charsets.UTF_8)
}

fun Arena.copyOf(bytes: ByteArray): MemorySegment {
    val segment = allocate(bytes.size.toLong().coerceAtLeast(1))
    MemorySegment.copy(bytes, 0, segment, JAVA_BYTE, 0, bytes.size)
    return segment
}

class RenderError(val line: Int, val column: Int, message: String) : Exception(message)

// Renders templates with values from a map. An upcall stub calls a MethodHandle, which
// can be bound to an object, so that it calls the object's lookup, with its fields:
// that's how a C function pointer gets a closure, and the context is left NULL.
class Renderer(private val values: Map<String, ByteArray>, private val arena: Arena) {
    private var missing = ""

    // The JVM can't unwind an exception through C, and ends the program if one tries,
    // so a callback that can fail catches its own, and returns 1. This one can't fail.
    fun lookup(context: MemorySegment, name: MemorySegment, length: Long, out: MemorySegment): Int {
        val key = String(name.reinterpret(length).toArray(JAVA_BYTE), Charsets.ISO_8859_1)
        val value = values[key]
        if (value == null) {
            missing = key
            return 1
        }
        templateWrite.invoke(out, arena.copyOf(value), value.size.toLong())
        return 0
    }

    fun render(text: ByteArray): ByteArray {
        val handle =
            MethodHandles.lookup()
                .findVirtual(
                    Renderer::class.java,
                    "lookup",
                    MethodType.methodType(
                        Int::class.java,
                        MemorySegment::class.java,
                        MemorySegment::class.java,
                        Long::class.java,
                        MemorySegment::class.java,
                    ),
                )
                .bindTo(this)
        // The stub lives as long as the arena, which outlives the call.
        val callback = linker.upcallStub(handle, LOOKUP, arena)
        val length = arena.allocate(JAVA_LONG)
        val error = arena.allocate(TEMPLATE_ERROR)
        val result =
            templateRender.invoke(
                arena.copyOf(text),
                text.size.toLong(),
                callback,
                MemorySegment.NULL,
                length,
                error,
            ) as MemorySegment
        if (result == MemorySegment.NULL) {
            val code = error.get(JAVA_INT, offsetOf("code"))
            val message =
                if (code == TEMPLATE_LOOKUP_FAILED) {
                    "no value for \"$missing\""
                } else {
                    (templateError.invoke(code) as MemorySegment).cString()
                }
            throw RenderError(
                error.get(JAVA_INT, offsetOf("line")),
                error.get(JAVA_INT, offsetOf("column")),
                message,
            )
        }
        try {
            // toArray copies C's memory into a Java array, before it's freed.
            return result.reinterpret(length.get(JAVA_LONG, 0)).toArray(JAVA_BYTE)
        } finally {
            templateFree.invoke(result)
        }
    }
}

fun main() {
    val input = System.`in`.readBytes()
    // The names as ISO-8859-1 strings, one character to each byte, so that any bytes can
    // be a key.
    val values = mutableMapOf<String, ByteArray>()
    var at = 0
    var lines = 0 // the number of lines before the template
    var status = 0
    while (at < input.size) {
        val end =
            (at until input.size).firstOrNull { input[it] == '\n'.code.toByte() } ?: input.size
        var line = input.copyOfRange(at, end)
        at = minOf(end + 1, input.size)
        lines++
        if (line.lastOrNull() == '\r'.code.toByte()) line = line.copyOf(line.size - 1)
        if (line.isEmpty()) break
        val equals = line.indexOf('='.code.toByte())
        if (equals == -1) {
            System.err.println("render: line $lines: expected name=value")
            status = 1
            continue
        }
        values[String(line, 0, equals, Charsets.ISO_8859_1)] =
            line.copyOfRange(equals + 1, line.size)
    }
    if (status == 0) {
        Arena.ofConfined().use { arena ->
            try {
                System.out.write(Renderer(values, arena).render(input.copyOfRange(at, input.size)))
                System.out.flush()
            } catch (error: RenderError) {
                System.err.println(
                    "render: line ${lines + error.line}, column ${error.column}: ${error.message}"
                )
                status = 1
            }
        }
    }
    exitProcess(status)
}
```

The versions fall into two groups, by how the callback gets its data.

- **Through the context.** A C function pointer is an address and nothing more, so C
  libraries take a `void *` next to it, which they pass back to the callback without
  looking at it. C passes a pointer to a struct, and casts it back. C++ passes `this`,
  and the callback is a static member function, since a pointer to a member function
  isn't a C function pointer. Rust passes `&raw mut context`, a raw pointer to a local
  variable, and turns it back into a `&mut Context` in an `unsafe` block, since the
  compiler can't check what a `*mut c_void` points at. Go may not give C a pointer to
  memory that holds Go pointers, as the map of values does, so it makes a `cgo.Handle`,
  a number that stands for a Go value, and gives C a pointer to the number, which the
  callback turns back into the value.
- **In a closure.** Python, JavaScript, Dart, and Kotlin make the C function pointer
  from a closure, which carries its data with it, so the context is `NULL`. They can
  because they make each trampoline while the program runs, and each one can refer to a
  different closure: ctypes from a `CFUNCTYPE` called with the closure, Koffi from a
  function passed where a callback is expected, Dart with `NativeCallable.isolateLocal`,
  and Kotlin from a `MethodHandle` bound to an object with `bindTo`. Each trampoline is
  a little executable memory, so each has a life: ctypes' lasts as long as the Python
  object, Koffi's as long as the call, Dart's until it's closed, which the program has
  to remember to do, and Kotlin's as long as its arena. Dart's `Pointer.fromFunction`,
  as in example 01, takes only a top-level or static function, which is why it needs no
  closing.

A few things hold for every version:

- **Pointers that the callback gets.** `name` points into the template, and `out` into
  the library's own memory, and both are valid only during the call. Each version that
  keeps the name copies it, and none keeps `out`.
- **A name without a `'\0'`.** The name is `name_length` bytes, with no `'\0'` after it,
  since it's part of the template. Declared as a C string, a `c_char_p` in ctypes or a
  `const char *` in Koffi, it would be read on to the next `'\0'`, the end of the
  template, so Python declares it as a `POINTER(c_char)` and reads it with `string_at`,
  and JavaScript as a `const void *`, read with `koffi.view`.
- **Calling C from the callback.** The callback calls `template_write` while
  `template_render` is running. The header allows that; a library that doesn't say a
  callback may call back into it usually means that it mustn't.
- **The result.** `template_render`'s result is the program's, to give back with
  `template_free`, so each version needs the pointer. C++ puts it in a `unique_ptr` with
  `template_free` as its deleter. Python and JavaScript declare it as a `void *`, since
  ctypes and Koffi copy a `char *` result into a string and drop the pointer, and then
  read it themselves. Koffi's `view` gives C's memory as an `ArrayBuffer` without
  copying it, and `Buffer.from` on an `ArrayBuffer` shares its memory too, so the
  JavaScript version copies it through a `Uint8Array` before `template_free`, or the
  result would be whatever `malloc` put there next.
- **Columns.** Test 08 has `é` and `🦊` before a `{{`, and the column counts them as one
  character each, as the header promises. The library counts, so every version gets the
  same number, which in chapter 22 took care in each language.

---

## 23.8 Exceptions, panics, and threads

An exception unwinds the stack: it leaves each function, running its cleanup, until
something catches it. A callback runs with C's frames under it, the library's, between
the callback and the code that called the library. Those frames were compiled with no
idea that anything would unwind through them. Even where the machine can step through
them, the library's own cleanup, such as freeing the half-built result in
`template_render`, never runs, and a library that held a lock would hold it for ever. So
no exception, panic, or error should leave a callback: each callback should catch what
it can and return a code, as `TemplateLookup` returns 1, and the code that called the
library can then throw.

Each language does something different when one does leave a callback:

| Language | When a callback throws or panics |
| --- | --- |
| C | No exceptions. `longjmp` out of a callback skips C's cleanup in the same way |
| C++ | Undefined. With GCC and Clang on Linux and macOS, C code has unwind tables, so the exception goes through the library to the `catch` around the call, and the library leaks. A `noexcept` callback calls `std::terminate` instead |
| Rust | A panic in an `extern "C" fn` aborts the program. A function declared `extern "C-unwind"` may unwind, for libraries that expect it |
| Go | The panic goes through C's frames, skipping them, to a `recover` in the Go code that called C, or ends the program |
| Python | ctypes prints the traceback, as "Exception ignored on calling ctypes callback function", and returns 0 to C, as if the callback had succeeded |
| JavaScript | Koffi returns 0 to C, and throws the exception again when the call to C returns |
| Dart | C gets the `exceptionalReturn` that was given when the callback was made, and the exception is lost |
| Kotlin | The JVM prints the exception and exits, since Java's FFM API won't unwind through C |

In Python and JavaScript, a failure becomes 0, which for `TemplateLookup` means success,
so the template would be filled in with nothing where the value should be. That's why
every version's callback is written so that nothing escapes it, and why C++ marks its
callback `noexcept`, so that a mistake ends the program at once rather than leaking.

Threads raise a second question: which thread calls the callback? `qsort` and
`template_render` call back on the thread that called them, but a library with threads
of its own, such as an audio library that asks for samples, calls from one of its
threads, which the language's runtime may never have seen.

- **C, C++, and Rust** run the callback on that thread, and it must be safe for it to
  run there, which in Rust means that the data it touches is `Sync`.
- **Go** attaches the thread to its runtime for the call.
- **Python**'s ctypes takes the global interpreter lock for the callback, and lets go of
  it during each call into C made through `CDLL`, so another Python thread can run
  meanwhile.
- **Koffi** can call a registered callback from another thread, by asking Node's main
  thread to run it, which must then not be blocked waiting for the call that made it.
- **Dart**'s `isolateLocal` callbacks may be called only on the isolate's own thread,
  and abort the program otherwise. `NativeCallable.listener` can be called from any
  thread, returns nothing, and runs the Dart function later, on the isolate's thread.
- **Java** attaches the thread to the JVM, so a Kotlin callback can run on any thread,
  and a `MemorySegment` from a confined arena throws if a thread other than its owner
  touches it.

---

## 23.9 Building and loading

A C library reaches a program in two pieces, at two times. The header is read when the
program is compiled, and the compiled code is found when the program is linked, and
again when it starts, or when it calls `dlopen`.

**Building the library.** On Linux, `cc -shared -fPIC -o libtally.so tally.c` compiles
`tally.c` into a **shared library**, one file of code that any number of programs can
load, where `-fPIC` makes code that works at whatever address it's loaded. On macOS, the
flag is `-dynamiclib` and the file is `libtally.dylib`, and on Windows, it's
`tally.dll`, whose functions have to be marked `__declspec(dllexport)` to be seen. A
**static library**, `libtally.a`, made with `ar` from the compiled `.o` files, is copied
into the program when it's linked, so there's nothing to find when it runs, but C, C++,
Rust, and Go are the only languages here that can link one, since the other five load
libraries while they run.

**Finding the header.** The C compiler looks for `<tally.h>` in the folders that `-I`
names, then in those that the `CPATH` environment variable lists, then in the system's,
such as `/usr/include`. C, C++, and Go's cgo use it. The other languages never read it.

**Finding the library to link.** `-ltally` asks the linker for `libtally.so`, or
`libtally.a`, in the folders that `-L` names, then in those that `LIBRARY_PATH` lists,
then in the system's. C and C++ give it on the command line, Rust in `#[link(name =
"tally")]`, or from a build script, `build.rs`, which prints
`cargo::rustc-link-lib=tally`, and Go in a `#cgo LDFLAGS: -ltally` line.

**Finding the library to run.** A program linked with `-ltally` records that it needs
`libtally.so`, and the **dynamic loader**, `ld.so` on Linux and `dyld` on macOS, finds
it each time the program starts: in the folders that the program itself records, its
**rpath**, set with `-Wl,-rpath,...`, which can be `$ORIGIN`, the program's own folder;
then in those that `LD_LIBRARY_PATH` lists; then in the system's. A program that can't
find its library doesn't start: `error while loading shared libraries: libtally.so:
cannot open shared object file`. Python, JavaScript, Dart, and Kotlin call `dlopen`
themselves, with the file's name or its path, which `dlopen` looks for in the same way.
macOS uses an **install name**, recorded in the library, and `DYLD_LIBRARY_PATH`, which
macOS's System Integrity Protection removes from the environment of any program in
`/usr/bin` or `/bin`, such as `/bin/sh`, so setting it in a shell script that runs
another can fail without saying so. Windows looks in the program's folder, then in the
system's, and then in the folders on `PATH`.

The checker does all of this for you. Before it builds a program whose folder has a
`lib/`, it builds the library into a temporary folder, as `libNAME.so` (`libNAME.dylib`
on macOS), and adds the folders to `CPATH`, `LIBRARY_PATH`, and `LD_LIBRARY_PATH`
(`DYLD_LIBRARY_PATH`) for every build and run, which is why every version can name the
library and not its path.

**Symbols.** `nm -D libtally.so` lists the names that a shared library offers, one for
each function:

```text
$ nm -D --defined-only libtally.so
0000000000001924 T tally_add
0000000000001cc9 T tally_distinct
...
```

A C++ compiler would have called `tally_add` `_Z9tally_addP5TallyPKcmPm`, with its
argument types in the name, so that C++ can have two functions called `tally_add` with
different arguments. That's **name mangling**, and it's why `tally.h` puts its
declarations inside `extern "C"` when a C++ compiler reads it: C++ then looks for the
plain name. C has one namespace for every library a program loads, so a C library starts
each name with its own, as `tally_`, `template_`, and `agenda_` do. Exercise 23.3's
library was going to be `sched.h`, until it turned out that `<sched.h>` is the system's
header for scheduling threads, and the compiler found that one first.

**The other way.** A language can also offer its functions to C, and then to every other
language. Rust marks a function `#[unsafe(no_mangle)] pub extern "C"`, and builds the
crate as a `cdylib` or a `staticlib`, and a tool, cbindgen, can write the header:

```rust
#[unsafe(no_mangle)]
pub extern "C" fn add(a: i32, b: i32) -> i32 {
    a + b
}
```

Go marks a function `//export`, as example 01 did for `compareLongs`, and `go build
-buildmode=c-shared -o libadd.so` builds a shared library and writes a header for it.
The library carries Go's whole runtime, with its collector and its threads, which starts
when the library is loaded. C++ declares its functions `extern "C"`, catches every
exception inside them, and offers its classes through opaque pointers, as `tally` does.
Python, JavaScript, and the JVM run inside a program of their own, so C reaches them by
embedding that program, through CPython's C API, Node-API, or the JNI, rather than
through a library. Kotlin/Native and Dart's native assets are newer ways for those two
to build C libraries.

---

## 23.10 Why each language looks the way it does

- **C** needs no FFI, since its calls are the ones that everyone else makes. Its ABI
  isn't in the C standard, which doesn't mention registers, but in documents that each
  platform publishes, such as the System V AMD64 ABI, and the headers on the system are
  its declarations, which is why every other language either reads them or copies them
  by hand.
- **C++** was designed to be C's neighbour: it reads C headers as they are, and calls C
  functions with no conversion and no cost, and `extern "C"` turns off its name
  mangling, in both directions. What it can't take across is what C doesn't have:
  exceptions, classes with destructors, and overloaded names. Its own ABI, the Itanium
  ABI on Linux and macOS and Microsoft's on Windows, differs between compilers, which is
  why C++ libraries meant for others offer C interfaces.
- **Rust** compiles to native code with C's layout available on request, `#[repr(C)]`,
  so it calls C as cheaply as C++ does, but it won't trust what it can't check, so every
  call is `unsafe`, and the idiom is a `-sys` crate of raw declarations, often from
  bindgen, wrapped by a safe crate whose types carry the ownership that C's comments
  described. Since Rust 2024, an `extern` block itself has to be marked `unsafe`, since
  a wrong declaration is the mistake that nothing else catches.
- **Go** has its own calling convention, small stacks that grow, and a collector that
  may run at any time, none of which C expects. So a cgo call switches to a C stack, and
  tells the scheduler that this thread may block, which costs tens of nanoseconds, many
  times a Go call, and the pointer rules keep C from holding Go memory. cgo also needs a
  C compiler for every build, which is why Go programmers prefer libraries written in
  Go, and say that "cgo is not Go".
- **Python**'s ctypes, in the standard library since Python 2.5, in 2006, was built on
  libffi so that Python could call C with no C compiler at all, which is why the
  declarations are Python objects. Before it, and still for most large libraries, the
  way was an extension module, written in C against CPython's API, or generated by
  Cython or by cffi, which can read declarations in C's syntax. Every call through
  ctypes converts each argument, which makes it slow for small functions, and every
  mistake crashes the interpreter, which Python otherwise never does.
- **JavaScript** in a browser can't call C at all, for safety, and Node's way was always
  a native addon, compiled C++ against V8's API, and later Node-API, which stays the
  same between Node versions. Koffi is such an addon, which calls anything with
  libffi-like code of its own, so the same JavaScript runs on every platform that Koffi
  was built for. Deno and Bun added an FFI to the runtime itself, `Deno.dlopen` and
  `bun:ffi`, each with its own way to declare types.
- **TypeScript** can't see into Koffi's strings, so every function that Koffi makes
  takes anything and returns anything, and a binding's types are what its author
  promised. Generated declarations for the C types, or a wrapper that checks values at
  run time, are what bigger bindings use.
- **Dart** added `dart:ffi` to the SDK in 2019, and made it stable in 2021, for Flutter,
  whose apps call platform libraries on every phone and desktop. Its types give each C
  type a Dart class, `Int`, `Pointer<T>`, `Struct`, so that a call can be compiled ahead
  of time into a direct call, and its callbacks split into those for this thread, which
  may return a value, and listeners, which may not, because a Dart isolate runs on one
  thread at a time.
- **Kotlin** on the JVM uses Java's FFI. Java's first, the JNI, from 1997, needs C code
  written against its API for every function, and the Foreign Function and Memory API
  replaced it, from Project Panama, as a preview from Java 19 and final in Java 22. It
  describes C's types as layouts and calls through `MethodHandle`s, which the JIT
  compiler can turn into direct calls, and its arenas give C memory a life that ends at
  a known time. "Restricted" methods, such as `downcallHandle`, warn unless the program
  is run with `--enable-native-access`, because they can crash the JVM, which Java
  otherwise promises can't happen.

---

## 23.11 Pitfalls

| Language | Mistake | What happens |
| --- | --- | --- |
| All | A declaration that doesn't match the library | Nothing checks it: wrong numbers, or a crash in C, with no message about why |
| All | Not setting `errno` to 0 before `strtol` | A number after one that was out of range is out of range too, since nothing clears `errno` |
| All | Passing a string to C without a `'\0'` | C reads on past the end, into whatever comes next |
| All | A string with a `'\0'` in it | C stops there: `"12\0abc"` is `12` to `strtol` |
| All | Freeing C's memory with the wrong function | `free` on `template_render`'s result works until the library changes how it allocates, and on Windows, may crash at once |
| All | An exception or panic out of a callback | A leak, a crash, or a callback that seems to have succeeded, as section 23.8's table shows |
| C | A struct's declaration copied rather than included | When the library adds a field, the copy reads the others at the wrong offsets |
| C++ | A C++ header without `extern "C"`, compiled with a C library | The linker can't find `_Z9tally_add...`, since C called it `tally_add` |
| C++ | `cout << "ran " << agenda_run(a)` | `ran ` is written before the tasks print, since C++17 evaluates `<<` from left to right |
| Rust | A struct without `#[repr(C)]` | Rust may put the fields in any order, and C reads them at C's offsets |
| Rust | `CString::new(text).unwrap().as_ptr()` | The `CString` is dropped at the end of the statement, and the pointer dangles |
| Rust | A `fn` type for a callback that may be `NULL` | Undefined behaviour; use `Option<extern "C" fn(...)>` |
| Go | Giving C a pointer to memory that holds Go pointers | A panic, `cgo argument has Go pointer to unpinned Go pointer`; use a `cgo.Handle` |
| Go | `C.CString` without `C.free` | A leak, since the collector can't see C's memory |
| Go | Defining a C function in the preamble of a file that has `//export` | A link error, `multiple definition`, since cgo includes the preamble twice |
| Python | No `restype` on a function that returns a pointer or a `long` | ctypes assumes `int`, and cuts the result to 32 bits |
| Python | A `CFUNCTYPE` made inside the call, and C keeps it | Python frees it when the call returns, and C calls freed memory later |
| Python | `c_char_p` as the `restype` of a function whose result must be freed | ctypes copies it into `bytes` and drops the pointer; use `c_void_p` |
| JavaScript | A callback passed straight to a function that keeps it | Koffi frees it when the call returns; use `koffi.register` |
| JavaScript | `Buffer.from(koffi.view(...))` before freeing C's memory | The `Buffer` shares the memory, which is then freed; copy it through a `Uint8Array` |
| JavaScript | A `char *` result that must be freed | Koffi copies it into a string and drops the pointer; declare it `void *` |
| TypeScript | Trusting the types of a binding | Koffi's functions return `any`, so a wrong type annotation type-checks |
| Dart | A `NativeCallable` that's never closed | It, and what it captured, are never freed |
| Dart | A `Pointer` into a `Uint8List` | Dart's collector moves it; copy into C's memory, or use `.address` in a leaf call |
| Kotlin | An `Arena.ofConfined()` segment used on another thread | `WrongThreadException` |
| Kotlin | Missing padding in a `structLayout` | An exception, when the layout is made, that the field is misaligned |
| Kotlin | A pointer from C read without `reinterpret` | An `IndexOutOfBoundsException`, since its segment has length 0 |

---

## 23.12 Idiom check

**C: the header is the contract.** Write a library's header for callers: opaque types,
fixed-size integers, a prefix on every name, `extern "C"` for C++, and a comment on each
pointer that says who owns it and how long it lasts. Return error codes, fill in
out-parameters only on success, and offer a function for each thing that the library
allocates and the caller frees.

**C++: C at the edge, RAII inside.** Include C headers as they are, wrap each C object
in a `unique_ptr` with the library's free function as its deleter, or in a class that
can be moved but not copied, and turn error codes into exceptions on the C++ side.
Callbacks are static functions or captureless lambdas, with `this` as the context,
marked `noexcept`.

**Rust: a `-sys` module and a safe wrapper.** Keep the `unsafe extern "C"` declarations
in a module of their own, generated by bindgen for anything large, and wrap them in
types that own what C gave them, with `Drop`, and lifetimes for what they lend. Write a
`// SAFETY:` comment on every `unsafe` block, use `CString` and `CStr` for strings, and
catch panics before they reach C.

**Go: cgo, at arm's length.** Keep the cgo code in one package, behind Go types with
`Close` methods, convert with `C.CString` and `C.GoStringN`, and free what C allocated
with `defer`. Pass Go values to C as a `cgo.Handle`, never as pointers, and prefer a
pure Go library when one exists, since cgo costs build time, portability, and speed.

**Python: declare everything, then wrap.** Set `argtypes` and `restype` for every
function, load with `use_errno=True` when `errno` matters, and wrap each C object in a
class with `__enter__`, `__exit__`, and `close`. Keep `CFUNCTYPE` objects alive as long
as C may call them. For more than a few functions, cffi or a generated binding is easier
to keep right.

**JavaScript: Koffi's declarations, then a class.** Declare functions with C prototypes,
`koffi.opaque` and `koffi.struct` for types, and `_Out_` for out-parameters. Wrap each C
object in a class with a `close` that the caller calls in a `finally`. Register
callbacks that C keeps, and unregister them when C is done.

**TypeScript: types at the wrapper.** Leave Koffi's `any` inside the binding, and give
the wrapper's methods real types, with a branded type for each opaque pointer, so that
the rest of the program is checked.

**Dart: `dart:ffi` classes, and `using`.** Give each C function a C typedef and a Dart
typedef, each struct a `final class` that extends `Struct`, and each opaque type one
that extends `Opaque`. Allocate short-lived memory with `using` and an `Arena`, attach a
`NativeFinalizer` as a safety net, and close every `NativeCallable`. Use ffigen for
anything large.

**Kotlin: layouts, arenas, and `use`.** Describe each function with a
`FunctionDescriptor` and each struct with a `StructLayout` that includes its padding,
allocate from an `Arena` in a `use` block, and wrap each C object in a class that's
`AutoCloseable`. Make callbacks from a `MethodHandle`, bound to an object for a closure,
in an arena that outlives C's use of them. Use jextract for anything large.

---

## 23.13 Exercises

| # | Exercise | Practises |
| --- | --- | --- |
| 1 | [Format times with C](exercises/01-utc-times/) | Declaring C library functions by hand, a C struct filled in through a pointer, and a buffer that C writes into |
| 2 | [Add up big numbers](exercises/02-big-numbers/) | Opaque pointers, freeing every object exactly once, and strings that C allocates and the program must give back |
| 3 | [Run jobs on a schedule](exercises/03-scheduler/) | Callbacks and contexts that C keeps after the call, and callbacks that call back into the library |

```sh
python3 tools/check.py 23                     # your code, every language
python3 tools/check.py 23 --lang go,python    # some languages
python3 tools/check.py 23 --solutions         # the solutions, and the examples
```

Each test gives the program its input on standard input, and checks what it prints on
standard output, its exit status, and for the tests that expect an error, what it prints
on standard error. Exercises 23.2 and 23.3 come with a C library in `lib/`, which the
checker builds before it builds your program, and the paths it sets let your program
find the header and the library by name, as the examples do; exercise 23.1 calls only
the C library. The checker needs a C compiler, `cc`, for every program that comes with a
library, and the JavaScript and TypeScript starters name Koffi, and the Dart starters
`package:ffi`, in their project files. The starters print nothing and exit with 0, so
they fail at once.

**Stretch:** wrap a library you'd use, such as SQLite or zlib, in the language you know
best. Write the declarations by hand for five functions, then generate them with
bindgen, ffigen, jextract, or cgo, and compare: which types did the tool get right that
you didn't, and which did it leave for you to decide, such as who owns a returned
pointer?

---

Previous: [Chapter 22: Text parsing](../22-text-parsing/) ·
Next: [Chapter 24: Complexity and benchmarking](../24-complexity-and-benchmarking/)
