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
