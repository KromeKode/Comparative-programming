package main

/*
#cgo LDFLAGS: -lagenda
#include <stdint.h>
#include <stdlib.h>
#include <agenda.h>

// Written in Go, below, and exported to C.
void tick(Agenda *agenda, uint64_t now, void *context);
*/
import "C"

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"runtime/cgo"
	"strconv"
	"strings"
	"unsafe"
)

type job struct {
	name                      string
	start, every, times, done uint64
	handle                    cgo.Handle
}

var out = bufio.NewWriter(os.Stdout)

// tick, as a C function pointer.
var task = (C.AgendaTask)(C.tick)

// The task, for every job. C can't hold a pointer to Go memory once a call has returned,
// as the agenda does, so each job is known to C by a cgo.Handle, a number that stands
// for it. The context points at the handle, which is in C's memory, from malloc, since
// C keeps the pointer.
//
//export tick
func tick(agenda *C.Agenda, now C.uint64_t, context unsafe.Pointer) {
	j := (*(*cgo.Handle)(context)).Value().(*job)
	j.done++
	fmt.Fprintf(out, "%d %s %d/%d\n", uint64(now), j.name, j.done, j.times)
	if j.done == j.times {
		return
	}
	if C.agenda_at(agenda, now+C.uint64_t(j.every), task, context) != C.AGENDA_OK {
		panic("ticker: out of memory")
	}
}

func number(text string, maxDigits int) (uint64, bool) {
	if text == "" || len(text) > maxDigits || strings.Trim(text, "0123456789") != "" {
		return 0, false
	}
	value, err := strconv.ParseUint(text, 10, 64)
	return value, err == nil
}

// "NAME START EVERY TIMES", with one space between each.
func parse(line string) (*job, bool) {
	fields := strings.Split(line, " ")
	if len(fields) != 4 || fields[0] == "" {
		return nil, false
	}
	start, ok1 := number(fields[1], 9)
	every, ok2 := number(fields[2], 9)
	times, ok3 := number(fields[3], 4)
	if !ok1 || !ok2 || !ok3 || times == 0 {
		return nil, false
	}
	return &job{name: fields[0], start: start, every: every, times: times}, true
}

func main() {
	status := 0
	var jobs []*job
	in := bufio.NewReader(os.Stdin)
	for number := 1; ; number++ {
		line, err := in.ReadString('\n')
		if line == "" && err == io.EOF {
			break
		}
		line = strings.TrimSuffix(strings.TrimSuffix(line, "\n"), "\r")
		if line == "" {
			continue
		}
		if j, ok := parse(line); ok {
			jobs = append(jobs, j)
		} else {
			fmt.Fprintf(os.Stderr, "ticker: line %d: expected NAME START EVERY TIMES\n", number)
			status = 1
		}
	}
	agenda := C.agenda_new()
	if agenda == nil {
		panic("ticker: out of memory")
	}
	// Each job's handle, in C's memory, where C may keep a pointer to it.
	size := C.size_t(len(jobs)+1) * C.size_t(unsafe.Sizeof(cgo.Handle(0)))
	handles := unsafe.Slice((*cgo.Handle)(C.malloc(size)), len(jobs)+1)
	for i, j := range jobs {
		j.handle = cgo.NewHandle(j)
		handles[i] = j.handle
		if C.agenda_at(agenda, C.uint64_t(j.start), task, unsafe.Pointer(&handles[i])) != C.AGENDA_OK {
			panic("ticker: out of memory")
		}
	}
	ran := C.agenda_run(agenda)
	C.agenda_free(agenda)
	// A handle keeps its value alive until it's deleted.
	for _, j := range jobs {
		j.handle.Delete()
	}
	C.free(unsafe.Pointer(&handles[0]))
	fmt.Fprintf(out, "ran %d tasks\n", uint64(ran))
	out.Flush()
	os.Exit(status)
}
