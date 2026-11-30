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
