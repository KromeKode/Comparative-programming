package main

// cgo reads time.h, so struct tm comes from the header, as C.struct_tm, laid out as the
// C compiler lays it out: nothing to write by hand.

/*
#include <stdlib.h>
#include <time.h>
*/
import "C"

import (
	"bufio"
	"bytes"
	"errors"
	"fmt"
	"io"
	"os"
	"strconv"
	"unsafe"
)

var (
	errNotALine   = errors.New("expected SECONDS FORMAT")
	errOutOfRange = errors.New("out of range")
)

func parse(line []byte) (int64, []byte, error) {
	number, format, found := bytes.Cut(line, []byte(" "))
	// ParseInt takes a '+' too, which isn't wanted here.
	if !found || bytes.HasPrefix(number, []byte("+")) {
		return 0, nil, errNotALine
	}
	seconds, err := strconv.ParseInt(string(number), 10, 64)
	if err != nil {
		return 0, nil, errNotALine
	}
	return seconds, format, nil
}

func formatTime(seconds int64, format []byte) ([]byte, error) {
	t := C.time_t(seconds)
	var tm C.struct_tm
	if C.gmtime_r(&t, &tm) == nil {
		return nil, errOutOfRange
	}
	// strftime returns 0 both when the result doesn't fit and when it's empty, so the
	// format gets an "x" in front, which makes it never empty, and the result loses it.
	marked := C.CString("x" + string(format))
	defer C.free(unsafe.Pointer(marked))
	buffer := make([]byte, 64)
	for {
		n := C.strftime((*C.char)(unsafe.Pointer(&buffer[0])), C.size_t(len(buffer)), marked, &tm)
		if n > 0 {
			return buffer[1:n], nil
		}
		buffer = make([]byte, 2*len(buffer))
	}
}

func main() {
	status := 0
	in := bufio.NewReader(os.Stdin)
	out := bufio.NewWriter(os.Stdout)
	for number := 1; ; number++ {
		line, err := in.ReadBytes('\n')
		if len(line) == 0 && err == io.EOF {
			break
		}
		line = bytes.TrimSuffix(bytes.TrimSuffix(line, []byte("\n")), []byte("\r"))
		if len(line) == 0 {
			continue
		}
		seconds, format, err := parse(line)
		var text []byte
		if err == nil {
			text, err = formatTime(seconds, format)
		}
		if err != nil {
			out.Flush()
			fmt.Fprintf(os.Stderr, "utctime: line %d: %v\n", number, err)
			status = 1
			continue
		}
		out.Write(text)
		out.WriteByte('\n')
	}
	out.Flush()
	os.Exit(status)
}
