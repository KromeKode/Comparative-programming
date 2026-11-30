# Exercise 23.3: Run jobs on a schedule

Write `ticker`, which reads jobs, one on each line, and runs them on a schedule with
`agenda`, a C library in [`lib/`](lib/) that calls a task of yours at each time, in
order. Each time a job runs, it prints the time, its name, and which run it is, and
schedules its next run:

```text
$ ticker < jobs.txt
0 tea 1/3
0 email 1/2
5 email 2/2
10 tea 2/3
20 tea 3/3
ran 5 tasks
```

where `jobs.txt` was:

```text
tea 0 10 3
email 0 5 2
```

**Jobs.** Each line is `NAME START EVERY TIMES`, with one space between each: a name,
which is one or more characters other than a space, then the time of the first run, the
time between runs, and the number of runs. `START` and `EVERY` are 1 to 9 ASCII digits,
and `TIMES` is 1 to 4, and isn't 0. `EVERY` can be 0, and then the job's runs all come
at one time. A line that isn't in that form, such as `tea 0 10`, `tea  0 10 3`, or
`tea 0 10 0`, gets `ticker: line N: expected NAME START EVERY TIMES` on stderr, and makes
the exit status 1, but the other jobs still run. Skip blank lines, and take a `\r` before
a `\n` off the end of a line.

**The library.** [`agenda.h`](lib/agenda.h) declares it. `agenda_new` makes an agenda,
`agenda_at` schedules a task, which is a C function pointer and a `void *` context, at a
time, and `agenda_run` calls the tasks in order of time, and those at the same time in
the order they were scheduled, until there are none left, and returns how many it ran.
A task gets the agenda, the time, and its context, and can call `agenda_at` to schedule
more. `agenda_free` frees the agenda.

**What to do.** Schedule each job's first run, in the order of the input, and call
`agenda_run`. Each run prints `TIME NAME K/TIMES`, where `K` counts the job's runs from
1, and, if the job has runs left, schedules the next at `TIME + EVERY`. At the end, print
`ran N tasks`, with what `agenda_run` returned.

```sh
python3 tools/check.py 23 --lang python
```

**Things to notice:**

- **C keeps the pointer.** In example 03, the callback was needed only during the call
  that it was passed to. Here, `agenda_at` returns, and the agenda calls the task later,
  from `agenda_run`, so the function pointer has to last until then. Koffi's callbacks
  that are passed straight to a function last only for that call, so a task must be
  made with `koffi.register`, and given back with `koffi.unregister`. ctypes frees a
  `CFUNCTYPE` object's C function when Python frees the object, so it must be kept in a
  variable that outlives the run. Dart's `Pointer.fromFunction` and Kotlin's upcall stubs
  in a long-lived arena last long enough.
- **The context too.** The context must also stay valid until the agenda is done with
  it. In C, C++, and Rust, it's a pointer to the job, so the jobs mustn't move: fill the
  array or vector first, and schedule after. Go forbids C to keep a pointer to Go memory
  after a call returns, so a job travels as a `cgo.Handle`, a number that stands for a Go
  value, and the context points at the handle in memory from `C.malloc`. In Python,
  Dart, and Kotlin, the context can be a number, the job's place in a list, which C
  passes back without ever reading it as a pointer; ctypes gives Python a `NULL`
  `void *` as `None`, so start counting from 1.
- **Calling back into C from a callback.** A task calls `agenda_at` while `agenda_run`
  is running it. The library allows this because it takes each task off its heap before
  calling it. A library that doesn't say a callback may call it back usually means it
  may not.
- **Ties.** Test 2 has jobs whose runs fall at the same time, which run in the order
  they were scheduled, not in the order of the input: a run scheduled from inside
  another task comes after those that were scheduled at the start.
- **Output from inside callbacks.** The tasks print, and so does `main` after
  `agenda_run`. In C++, `std::cout << "ran " << agenda_run(a)` writes `ran ` before it
  calls `agenda_run`, since C++17 evaluates `<<` from left to right, so the tasks' lines
  come after it.

**Stretch:** add `agenda_cancel`, which takes back a task that hasn't run yet, and a
job line `cancel NAME AT`, which stops a job at a time. Then think about what happens to
the cancelled job's callback and context, which the program can now free sooner.
