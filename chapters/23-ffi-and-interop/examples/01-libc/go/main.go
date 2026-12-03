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
