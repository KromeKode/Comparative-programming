import { readFileSync } from "node:fs";
import koffi from "koffi";

const lib = koffi.load(
  process.platform === "darwin" ? "libagenda.dylib" : "libagenda.so",
);

koffi.opaque("Agenda");
const AgendaTask = koffi.proto(
  "void AgendaTask(Agenda *agenda, uint64_t now, void *context)",
);
const agendaNew = lib.func("Agenda *agenda_new(void)");
const agendaFree = lib.func("void agenda_free(Agenda *agenda)");
const agendaAt = lib.func(
  "int agenda_at(Agenda *agenda, uint64_t at, AgendaTask *task, void *context)",
);
const agendaRun = lib.func("uint64_t agenda_run(Agenda *agenda)");

const AGENDA_OK = 0;

interface Job {
  name: string;
  start: number;
  every: number;
  times: number;
  done: number;
}

// "NAME START EVERY TIMES", with one space between each.
const LINE = /^([^ ]+) ([0-9]{1,9}) ([0-9]{1,9}) ([0-9]{1,4})$/u;

let status = 0;
const jobs: Job[] = [];
const lines = readFileSync(0, "utf8").split("\n");
if (lines.at(-1) === "") lines.pop();
lines.forEach((line, i) => {
  if (line.endsWith("\r")) line = line.slice(0, -1);
  if (line === "") return;
  const match = LINE.exec(line);
  if (match === null || Number(match[4]) === 0) {
    process.stderr.write(
      `ticker: line ${i + 1}: expected NAME START EVERY TIMES\n`,
    );
    status = 1;
    return;
  }
  jobs.push({
    name: match[1],
    start: Number(match[2]),
    every: Number(match[3]),
    times: Number(match[4]),
    done: 0,
  });
});

const output: string[] = [];
const agenda: unknown = agendaNew();
if (agenda === null) throw new Error("ticker: out of memory");
// The agenda keeps each task's pointer after agenda_at returns, so a function passed
// straight to it, which lasts only as long as that call, won't do. register makes a C
// function pointer that lasts until it's unregistered, which TypeScript sees as a
// bigint. Each job gets its own, a closure, so the context isn't needed.
const tasks: bigint[] = jobs.map((job, i) =>
  koffi.register(
    (agenda: unknown, now: number | bigint, _context: unknown): void => {
      job.done++;
      output.push(`${now} ${job.name} ${job.done}/${job.times}`);
      if (job.done < job.times) {
        // A uint64_t can be more than a number can hold exactly, so Koffi may give a BigInt.
        const next = Number(now) + job.every;
        if (agendaAt(agenda, next, tasks[i], null) !== AGENDA_OK) {
          // An exception can't go back through C, so this ends the program.
          process.stderr.write("ticker: out of memory\n");
          process.exit(1);
        }
      }
    },
    koffi.pointer(AgendaTask),
  ),
);
let ran: number | bigint;
try {
  jobs.forEach((job, i) => {
    if (agendaAt(agenda, job.start, tasks[i], null) !== AGENDA_OK) {
      throw new Error("ticker: out of memory");
    }
  });
  ran = agendaRun(agenda);
} finally {
  agendaFree(agenda);
  for (const task of tasks) koffi.unregister(task);
}
output.push(`ran ${ran} tasks`);
process.stdout.write(output.join("\n") + "\n");
process.exitCode = status;
