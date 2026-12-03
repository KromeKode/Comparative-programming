use std::ffi::c_void;
use std::io::{self, BufRead, BufWriter, Write};
use std::process::ExitCode;

mod ffi {
    use std::ffi::{c_int, c_void};

    #[repr(C)]
    pub struct Agenda {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    pub type AgendaTask = Option<unsafe extern "C" fn(*mut Agenda, u64, *mut c_void)>;

    pub const AGENDA_OK: c_int = 0;

    #[link(name = "agenda")]
    unsafe extern "C" {
        pub fn agenda_new() -> *mut Agenda;
        pub fn agenda_free(agenda: *mut Agenda);
        pub fn agenda_at(
            agenda: *mut Agenda,
            at: u64,
            task: AgendaTask,
            context: *mut c_void,
        ) -> c_int;
        pub fn agenda_run(agenda: *mut Agenda) -> u64;
    }
}

struct Job {
    name: String,
    start: u64,
    every: u64,
    times: u64,
    done: u64,
}

// The task, for every job: the context is a *mut Job, which says which it is. The output
// goes through a thread-local writer, since a C function pointer can't carry it.
unsafe extern "C" fn tick(agenda: *mut ffi::Agenda, now: u64, context: *mut c_void) {
    // SAFETY: context is one of main's Jobs, which outlive agenda_run, and the agenda
    // calls one task at a time, so nothing else is using this Job.
    let job = unsafe { &mut *context.cast::<Job>() };
    job.done += 1;
    OUT.with_borrow_mut(|out| writeln!(out, "{now} {} {}/{}", job.name, job.done, job.times))
        .expect("ticker: can't write stdout");
    if job.done < job.times {
        // SAFETY: agenda is the one that's calling this task, and a task may schedule.
        let code = unsafe { ffi::agenda_at(agenda, now + job.every, Some(tick), context) };
        // A panic can't unwind through C, so a failure ends the program here.
        if code != ffi::AGENDA_OK {
            eprintln!("ticker: out of memory");
            std::process::abort();
        }
    }
}

thread_local! {
    static OUT: std::cell::RefCell<BufWriter<io::Stdout>> =
        std::cell::RefCell::new(BufWriter::new(io::stdout()));
}

fn number(text: &str, max_digits: usize) -> Option<u64> {
    let digits =
        !text.is_empty() && text.len() <= max_digits && text.bytes().all(|b| b.is_ascii_digit());
    if digits { text.parse().ok() } else { None }
}

// "NAME START EVERY TIMES", with one space between each.
fn parse(line: &str) -> Option<Job> {
    let fields: Vec<&str> = line.split(' ').collect();
    let [name, start, every, times] = fields[..] else {
        return None;
    };
    let (start, every, times) = (number(start, 9)?, number(every, 9)?, number(times, 4)?);
    if name.is_empty() || times == 0 {
        return None;
    }
    Some(Job {
        name: name.to_string(),
        start,
        every,
        times,
        done: 0,
    })
}

fn main() -> ExitCode {
    let mut status = ExitCode::SUCCESS;
    // The agenda keeps pointers to the jobs, so the Vec is filled first, and doesn't
    // grow, and move them, after.
    let mut jobs = Vec::new();
    for (number, line) in io::stdin().lock().lines().enumerate() {
        let line = line.expect("ticker: can't read stdin");
        let line = line.strip_suffix('\r').unwrap_or(&line);
        if line.is_empty() {
            continue;
        }
        match parse(line) {
            Some(job) => jobs.push(job),
            None => {
                eprintln!(
                    "ticker: line {}: expected NAME START EVERY TIMES",
                    number + 1
                );
                status = ExitCode::FAILURE;
            }
        }
    }
    // SAFETY: agenda_new has no preconditions; the agenda is freed below.
    let agenda = unsafe { ffi::agenda_new() };
    assert!(!agenda.is_null(), "ticker: out of memory");
    // One raw pointer to the jobs, from which each job's is made: Rust lets raw pointers
    // alias, but not a &mut, which each job's own &mut would be.
    let base = jobs.as_mut_ptr();
    for (i, job) in jobs.iter().enumerate() {
        // SAFETY: i is in bounds, and the pointer stays valid while jobs isn't touched.
        let code = unsafe { ffi::agenda_at(agenda, job.start, Some(tick), base.add(i).cast()) };
        assert_eq!(code, ffi::AGENDA_OK, "ticker: out of memory");
    }
    // SAFETY: the jobs are still where the agenda's pointers point.
    let ran = unsafe { ffi::agenda_run(agenda) };
    // SAFETY: the agenda is ours, and isn't used after this.
    unsafe { ffi::agenda_free(agenda) };
    OUT.with_borrow_mut(|out| {
        writeln!(out, "ran {ran} tasks")?;
        out.flush()
    })
    .expect("ticker: can't write stdout");
    status
}
