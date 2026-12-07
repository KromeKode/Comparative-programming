// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strings"
)

const (
	firstCapacity = 8
	expected      = "expected set KEY VALUE, get KEY, del KEY, stats, or dump"
)

type state uint8

const (
	empty state = iota // the zero value, so a new slice of slots is all empty
	full
	tombstone // what a deleted key leaves in its slot
)

type slot struct {
	state      state
	key, value string
}

type table struct {
	slots      []slot
	size       int // how many keys are set
	tombstones int
}

// fnv1a is the 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. Indexing a
// string gives its bytes, and uint32 arithmetic wraps around at 2^32.
func fnv1a(key string) uint32 {
	h := uint32(2166136261)
	for i := 0; i < len(key); i++ {
		h = (h ^ uint32(key[i])) * 16777619
	}
	return h
}

// start is the slot to look in first. The capacity is a power of two, so the hash's
// low bits pick it.
func (t *table) start(key string) int {
	return int(fnv1a(key) & uint32(len(t.slots)-1))
}

// find looks at the slots from the key's start, one after another, around to slot 0
// after the last, until the key or an empty slot. It returns where it stopped, and the
// first tombstone on the way, or -1 if there was none.
func (t *table) find(key string) (int, int) {
	mask := len(t.slots) - 1
	s, first := t.start(key), -1
	for t.slots[s].state != empty {
		if t.slots[s].state == tombstone {
			if first < 0 {
				first = s
			}
		} else if t.slots[s].key == key {
			break
		}
		s = (s + 1) & mask
	}
	return s, first
}

func (t *table) get(key string) (string, bool) {
	s, _ := t.find(key)
	return t.slots[s].value, t.slots[s].state == full
}

func (t *table) set(key, value string) {
	s, first := t.find(key)
	if t.slots[s].state == full { // the key is set: change its value where it is
		t.slots[s].value = value
		return
	}
	t.size++
	if first >= 0 { // take the first tombstone on the way
		t.slots[first] = slot{full, key, value}
		t.tombstones--
		return
	}
	t.slots[s] = slot{full, key, value}
	// Tombstones count: a table full of them has no empty slot to stop a search.
	capacity := len(t.slots)
	if (t.size+t.tombstones)*4 > capacity*3 {
		if t.size*2 > capacity {
			capacity *= 2
		}
		t.rebuild(capacity)
	}
}

// rebuild puts every key in a new slice of slots, in the order of the old slots, and
// leaves the tombstones behind.
func (t *table) rebuild(capacity int) {
	old := t.slots
	t.slots = make([]slot, capacity)
	t.tombstones = 0
	for _, o := range old {
		if o.state == full {
			s := t.start(o.key)
			for t.slots[s].state != empty {
				s = (s + 1) & (capacity - 1)
			}
			t.slots[s] = o
		}
	}
}

func (t *table) remove(key string) bool {
	s, _ := t.find(key)
	if t.slots[s].state != full {
		return false
	}
	t.slots[s] = slot{state: tombstone} // an empty slot would cut off the keys after it
	t.size--
	t.tombstones++
	return true
}

// longestProbe is how many slots a get looks at for the key furthest from its start.
func (t *table) longestProbe() int {
	mask, longest := len(t.slots)-1, 0
	for s, o := range t.slots {
		if o.state == full {
			longest = max(longest, (s-t.start(o.key))&mask+1)
		}
	}
	return longest
}

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "table: can't read the input")
		os.Exit(1)
	}
	lines := strings.Split(string(input), "\n")
	if lines[len(lines)-1] == "" {
		lines = lines[:len(lines)-1] // the input ended with a newline, or was empty
	}
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	t := &table{slots: make([]slot, firstCapacity)}
	status := 0
	for i, line := range lines {
		// strings.Fields would split at any Unicode space, such as U+00A0, and the
		// words are separated only by spaces and tabs.
		words := strings.FieldsFunc(strings.TrimSuffix(line, "\r"), func(r rune) bool {
			return r == ' ' || r == '\t'
		})
		switch {
		case len(words) == 0: // a blank line
		case len(words) == 3 && words[0] == "set":
			t.set(words[1], words[2])
		case len(words) == 2 && words[0] == "get":
			if value, ok := t.get(words[1]); ok {
				fmt.Fprintf(out, "%s = %s\n", words[1], value)
			} else {
				fmt.Fprintf(out, "%s is not set\n", words[1])
			}
		case len(words) == 2 && words[0] == "del":
			if !t.remove(words[1]) {
				fmt.Fprintf(out, "%s is not set\n", words[1])
			}
		case len(words) == 1 && words[0] == "stats":
			fmt.Fprintf(out, "size %d, capacity %d, tombstones %d, longest probe %d\n",
				t.size, len(t.slots), t.tombstones, t.longestProbe())
		case len(words) == 1 && words[0] == "dump":
			for s, o := range t.slots {
				switch o.state {
				case full:
					fmt.Fprintf(out, "%d: %s = %s\n", s, o.key, o.value)
				case tombstone:
					fmt.Fprintf(out, "%d: (tombstone)\n", s)
				}
			}
		default:
			fmt.Fprintf(os.Stderr, "table: line %d: %s\n", i+1, expected)
			status = 1
		}
	}
	if status != 0 {
		out.Flush()
		os.Exit(status)
	}
}
