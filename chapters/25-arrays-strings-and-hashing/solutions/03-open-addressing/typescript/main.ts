// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
import { readFileSync } from "node:fs";

const FIRST_CAPACITY = 8;
const EXPECTED = "expected set KEY VALUE, get KEY, del KEY, stats, or dump";
const TOMBSTONE = Symbol("tombstone"); // what a deleted key leaves in its slot
const encoder = new TextEncoder();

// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. Math.imul multiplies
// as 32-bit integers do, and >>> 0 reads the result as unsigned.
function fnv1a(key: string): number {
  let h = 2166136261;
  for (const b of encoder.encode(key)) {
    h = Math.imul(h ^ b, 16777619) >>> 0;
  }
  return h;
}

interface Entry {
  key: string;
  value: string;
}

// A slot is null when it's empty, TOMBSTONE, or an entry.
type Slot = Entry | typeof TOMBSTONE | null;

class Table {
  slots: Slot[] = new Array<Slot>(FIRST_CAPACITY).fill(null);
  size = 0; // how many keys are set
  tombstones = 0;

  // The slot to look in first. The capacity is a power of two, so the hash's low bits
  // pick it.
  start(key: string): number {
    return fnv1a(key) & (this.slots.length - 1);
  }

  // Looks at the slots from the key's start, one after another, around to slot 0 after
  // the last, until the key or an empty slot. Returns where it stopped, and the first
  // tombstone on the way, or -1 if there was none.
  find(key: string): [number, number] {
    const mask = this.slots.length - 1;
    let s = this.start(key);
    let first = -1;
    for (let slot: Slot; (slot = this.slots[s]) !== null; s = (s + 1) & mask) {
      if (slot === TOMBSTONE) {
        if (first < 0) {
          first = s;
        }
      } else if (slot.key === key) {
        break;
      }
    }
    return [s, first];
  }

  get(key: string): string | undefined {
    const slot = this.slots[this.find(key)[0]];
    return slot === null || slot === TOMBSTONE ? undefined : slot.value;
  }

  set(key: string, value: string): void {
    const [s, first] = this.find(key);
    const slot = this.slots[s];
    if (slot !== null && slot !== TOMBSTONE) {
      slot.value = value; // the key is set: change its value where it is
      return;
    }
    this.size++;
    if (first >= 0) {
      // Take the first tombstone on the way.
      this.slots[first] = { key, value };
      this.tombstones--;
      return;
    }
    this.slots[s] = { key, value };
    // Tombstones count: a table full of them has no empty slot to stop a search.
    const capacity = this.slots.length;
    if ((this.size + this.tombstones) * 4 > capacity * 3) {
      this.rebuild(this.size * 2 > capacity ? capacity * 2 : capacity);
    }
  }

  // Puts every key in a new array of slots, in the order of the old slots, and leaves
  // the tombstones behind.
  rebuild(capacity: number): void {
    const old = this.slots;
    this.slots = new Array<Slot>(capacity).fill(null);
    this.tombstones = 0;
    for (const slot of old) {
      if (slot !== null && slot !== TOMBSTONE) {
        let s = this.start(slot.key);
        while (this.slots[s] !== null) {
          s = (s + 1) & (capacity - 1);
        }
        this.slots[s] = slot;
      }
    }
  }

  delete(key: string): boolean {
    const [s] = this.find(key);
    if (this.slots[s] === null) {
      return false;
    }
    this.slots[s] = TOMBSTONE; // an empty slot would cut off the keys after it
    this.size--;
    this.tombstones++;
    return true;
  }

  // How many slots a get looks at for the key furthest from its start.
  longestProbe(): number {
    const mask = this.slots.length - 1;
    let longest = 0;
    this.slots.forEach((slot, s) => {
      if (slot !== null && slot !== TOMBSTONE) {
        longest = Math.max(longest, ((s - this.start(slot.key)) & mask) + 1);
      }
    });
    return longest;
  }
}

function main(): number {
  const lines = readFileSync(0, "utf8").split("\n");
  if (lines.at(-1) === "") {
    lines.pop(); // the input ended with a newline, or was empty
  }
  const table = new Table();
  const out: string[] = [];
  let status = 0;
  lines.forEach((line, i) => {
    // The words are separated only by spaces and tabs, where trim() and \s would also
    // take U+00A0 and the other Unicode spaces.
    const words = line
      .replace(/\r$/, "")
      .split(/[ \t]+/)
      .filter((w) => w !== "");
    const [command, key, value] = words;
    if (words.length === 0) {
      // a blank line
    } else if (words.length === 3 && command === "set") {
      table.set(key, value);
    } else if (words.length === 2 && command === "get") {
      const found = table.get(key);
      out.push(found === undefined ? `${key} is not set` : `${key} = ${found}`);
    } else if (words.length === 2 && command === "del") {
      if (!table.delete(key)) {
        out.push(`${key} is not set`);
      }
    } else if (words.length === 1 && command === "stats") {
      out.push(
        `size ${table.size}, capacity ${table.slots.length}, ` +
          `tombstones ${table.tombstones}, longest probe ${table.longestProbe()}`,
      );
    } else if (words.length === 1 && command === "dump") {
      table.slots.forEach((slot, s) => {
        if (slot === TOMBSTONE) {
          out.push(`${s}: (tombstone)`);
        } else if (slot !== null) {
          out.push(`${s}: ${slot.key} = ${slot.value}`);
        }
      });
    } else {
      console.error(`table: line ${i + 1}: ${EXPECTED}`);
      status = 1;
    }
  });
  process.stdout.write(out.map((l) => l + "\n").join(""));
  return status;
}

process.exitCode = main();
