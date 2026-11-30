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
