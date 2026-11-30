package main

/*
#cgo LDFLAGS: -lbig
#include <big.h>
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

// Number owns a Big, which Free gives back to C. The garbage collector doesn't know
// about C's memory, so nothing frees it otherwise.
type Number struct {
	big *C.Big
}

func own(big *C.Big) Number {
	if big == nil {
		panic("bigsum: out of memory")
	}
	return Number{big}
}

// parse returns the offset of the first byte that isn't a digit, if there is one.
func parse(text []byte) (Number, int, bool) {
	var big *C.Big
	var offset C.size_t
	var p *C.char
	if len(text) > 0 {
		p = (*C.char)(unsafe.Pointer(&text[0]))
	}
	switch C.big_parse(p, C.size_t(len(text)), &big, &offset) {
	case C.BIG_OK:
		return own(big), 0, true
	case C.BIG_SYNTAX:
		return Number{}, int(offset), false
	}
	panic("bigsum: out of memory")
}

func (n Number) Add(m Number) Number { return own(C.big_add(n.big, m.big)) }
func (n Number) Mul(m Number) Number { return own(C.big_mul(n.big, m.big)) }
func (n Number) Free()               { C.big_free(n.big) }

func (n Number) String() string {
	text := C.big_to_string(n.big)
	if text == nil {
		panic("bigsum: out of memory")
	}
	defer C.big_free_string(text)
	return C.GoString(text)
}

func run(out io.Writer) int {
	sum, product := own(C.big_from_u64(0)), own(C.big_from_u64(1))
	// Deferred calls see sum and product as they are when run returns, not as they are
	// now, since the closure reads the variables.
	defer func() {
		sum.Free()
		product.Free()
	}()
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
		value, offset, ok := parse(line)
		if !ok {
			message := C.GoString(C.big_error(C.BIG_SYNTAX))
			fmt.Fprintf(os.Stderr, "bigsum: line %d, column %d: %s\n", number, offset+1, message)
			status = 1
			continue
		}
		// Each operation makes a new Big, so the old ones are freed once the new are made.
		newSum, newProduct := sum.Add(value), product.Mul(value)
		sum.Free()
		product.Free()
		value.Free()
		sum, product = newSum, newProduct
	}
	fmt.Fprintf(out, "sum: %v\nproduct: %v\n", sum, product)
	return status
}

func main() {
	out := bufio.NewWriter(os.Stdout)
	status := run(out)
	fmt.Fprintf(out, "live: %d\n", C.big_live())
	out.Flush()
	os.Exit(status)
}
