// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import { readFileSync } from "node:fs";
import koffi from "koffi";

const lib = koffi.load(
  process.platform === "darwin" ? "libtemplate.dylib" : "libtemplate.so",
);

koffi.opaque("TemplateOutput");
koffi.struct("TemplateError", {
  code: "int",
  line: "uint32_t",
  column: "uint32_t",
});
// The callback's type. The name is a pointer to bytes with no '\0' after them, so it's
// a void *, which the callback decodes with its length; a const char * would read on to
// the next '\0'.
koffi.proto(
  "int TemplateLookup(void *context, const void *name, size_t name_length, TemplateOutput *out)",
);
const templateWrite = lib.func(
  "void template_write(TemplateOutput *out, const char *text, size_t length)",
);
// The result is a void *, not a char *, which Koffi would copy into a string, losing the
// pointer that template_free needs.
const templateRender = lib.func(
  "void *template_render(const char *text, size_t length, TemplateLookup *lookup, " +
    "void *context, _Out_ size_t *result_length, _Out_ TemplateError *error)",
);
const templateFree = lib.func("void template_free(void *result)");
const templateError = lib.func("const char *template_error(int code)");

const TEMPLATE_LOOKUP_FAILED = 3;

// What Koffi makes of a TemplateError, which TypeScript takes on trust.
interface TemplateError {
  code: number;
  line: number;
  column: number;
}

// The callback's TypeScript type. Pointers from C are objects that TypeScript can't see
// into, so they're unknown, which can only be passed on, to Koffi.
type Lookup = (
  context: unknown,
  name: unknown,
  length: number | bigint,
  out: unknown,
) => number;

class RenderError extends Error {
  readonly line: number;
  readonly column: number;

  constructor(line: number, column: number, message: string) {
    super(message);
    this.line = line;
    this.column = column;
  }
}

function render(text: Buffer, values: Map<string, Buffer>): Buffer {
  let missing = "";
  // A closure: it reads values, and sets missing, so it needs no context pointer, and
  // the context is null. An exception mustn't go back through C, so a callback that can
  // fail catches its own, and returns 1. This one can't fail.
  const lookup: Lookup = (_context, name, length, out) => {
    const key = Buffer.from(koffi.view(name, Number(length))).toString(
      "latin1",
    );
    const value = values.get(key);
    if (value === undefined) {
      missing = key;
      return 1;
    }
    templateWrite(out, value, value.length);
    return 0;
  };
  const length: [number | bigint] = [0];
  const error: [TemplateError | null] = [null];
  // A JavaScript function passed straight to C is a callback for the length of the call.
  const result: unknown = templateRender(
    text,
    text.length,
    lookup,
    null,
    length,
    error,
  );
  if (result === null) {
    const { code, line, column } = error[0]!;
    const message =
      code === TEMPLATE_LOOKUP_FAILED
        ? `no value for "${missing}"`
        : (templateError(code) as string);
    throw new RenderError(line, column, message);
  }
  try {
    // view sees C's memory, without copying it, as an ArrayBuffer. Buffer.from would see
    // it too, but from a Uint8Array, it copies the bytes into Node's memory, which they
    // need to be in before template_free.
    return Buffer.from(new Uint8Array(koffi.view(result, Number(length[0]))));
  } finally {
    templateFree(result);
  }
}

// Bytes, with the names as latin1 strings, one character to each byte, so that any
// bytes can be a key.
const input = readFileSync(0);
const values = new Map<string, Buffer>();
let at = 0,
  lines = 0,
  status = 0; // lines: the number of lines before the template
while (at < input.length) {
  let end = input.indexOf(0x0a, at);
  if (end === -1) end = input.length;
  let line = input.subarray(at, end);
  at = Math.min(end + 1, input.length);
  lines++;
  if (line.at(-1) === 0x0d) line = line.subarray(0, -1);
  if (line.length === 0) break;
  const equals = line.indexOf(0x3d);
  if (equals === -1) {
    process.stderr.write(`render: line ${lines}: expected name=value\n`);
    status = 1;
    continue;
  }
  values.set(
    line.subarray(0, equals).toString("latin1"),
    line.subarray(equals + 1),
  );
}
if (status === 0) {
  try {
    process.stdout.write(render(input.subarray(at), values));
  } catch (error) {
    if (!(error instanceof RenderError)) throw error;
    process.stderr.write(
      `render: line ${lines + error.line}, column ${error.column}: ${error.message}\n`,
    );
    status = 1;
  }
}
process.exitCode = status;
