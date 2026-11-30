import { readFileSync } from "node:fs";
import koffi from "koffi";

const lib = koffi.load(
  process.platform === "darwin" ? "libbig.dylib" : "libbig.so",
);

koffi.opaque("Big");
const bigParse = lib.func(
  "int big_parse(const char *text, size_t length, _Out_ Big **result, _Out_ size_t *error_offset)",
);
const bigFromU64 = lib.func("Big *big_from_u64(uint64_t value)");
const bigAdd = lib.func("Big *big_add(const Big *a, const Big *b)");
const bigMul = lib.func("Big *big_mul(const Big *a, const Big *b)");
// void *, not char *, which Koffi would copy into a string, losing the pointer that
// big_free_string needs.
const bigToString = lib.func("void *big_to_string(const Big *big)");
const bigFreeString = lib.func("void big_free_string(void *text)");
const bigFree = lib.func("void big_free(Big *big)");
const bigLive = lib.func("size_t big_live(void)");
const bigError = lib.func("const char *big_error(int code)");

const BIG_OK = 0,
  BIG_SYNTAX = 1;

// A pointer to a Big, which TypeScript can't see into. The brand keeps any other value
// from being passed for one.
type BigPointer = { readonly __brand: "Big" };

class ParseError extends Error {
  readonly offset: number;

  constructor(offset: number) {
    super(bigError(BIG_SYNTAX) as string);
    this.offset = offset;
  }
}

// Owns a Big, which free gives back to C. The garbage collector doesn't know about C's
// memory, and doesn't promise to run a finalizer at all, so the Big is freed by hand.
class BigNumber {
  #big: BigPointer | null;

  constructor(big: BigPointer | null) {
    if (big === null) throw new Error("bigsum: out of memory");
    this.#big = big;
  }

  static parse(text: Buffer): BigNumber {
    const big: [BigPointer | null] = [null];
    const offset: [number | bigint] = [0];
    const code = bigParse(text, text.length, big, offset) as number;
    if (code === BIG_SYNTAX) throw new ParseError(Number(offset[0]));
    if (code !== BIG_OK) throw new Error("bigsum: out of memory");
    return new BigNumber(big[0]);
  }

  add(other: BigNumber): BigNumber {
    return new BigNumber(bigAdd(this.#big, other.#big));
  }
  mul(other: BigNumber): BigNumber {
    return new BigNumber(bigMul(this.#big, other.#big));
  }

  toString(): string {
    const text: unknown = bigToString(this.#big);
    if (text === null) throw new Error("bigsum: out of memory");
    try {
      return koffi.decode.string(text);
    } finally {
      bigFreeString(text);
    }
  }

  free(): void {
    bigFree(this.#big);
    this.#big = null;
  }
}

let status = 0;
let out = "";
let sum = new BigNumber(bigFromU64(0));
let product = new BigNumber(bigFromU64(1));
try {
  const input = readFileSync(0);
  let number = 0;
  for (let start = 0; start < input.length;) {
    let end = input.indexOf(0x0a, start);
    if (end === -1) end = input.length;
    number++;
    let line = input.subarray(start, end);
    start = end + 1;
    if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
    if (line.length === 0) continue;
    let value: BigNumber;
    try {
      value = BigNumber.parse(line);
    } catch (error) {
      if (!(error instanceof ParseError)) throw error;
      process.stderr.write(
        `bigsum: line ${number}, column ${error.offset + 1}: ${error.message}\n`,
      );
      status = 1;
      continue;
    }
    // Each operation makes a new Big, so the old ones are freed once the new are made.
    const newSum = sum.add(value),
      newProduct = product.mul(value);
    sum.free();
    product.free();
    value.free();
    sum = newSum;
    product = newProduct;
  }
  out += `sum: ${sum}\nproduct: ${product}\n`;
} finally {
  sum.free();
  product.free();
}
out += `live: ${bigLive()}\n`;
process.stdout.write(out);
process.exitCode = status;
