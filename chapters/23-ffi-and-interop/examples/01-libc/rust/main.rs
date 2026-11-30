// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
use std::ffi::{CString, c_char, c_int, c_long, c_void};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;

// The declarations that a C header would give. Rust can't check them against the C
// library, so the block is unsafe: if a type here is wrong, nothing says so, and the
// call goes wrong at run time. Rust links the C library into every program already.
unsafe extern "C" {
    fn strtol(text: *const c_char, end: *mut *mut c_char, base: c_int) -> c_long;
    fn qsort(
        base: *mut c_void,
        count: usize,
        size: usize,
        compare: extern "C" fn(*const c_void, *const c_void) -> c_int,
    );
    // errno is a macro in C, for a variable of each thread's own, and C libraries give a
    // function that returns its address. glibc's and Apple's have different names.
    #[cfg_attr(target_os = "linux", link_name = "__errno_location")]
    #[cfg_attr(target_os = "macos", link_name = "__error")]
    fn errno_location() -> *mut c_int;
}

const ERANGE: c_int = 34; // the same on Linux and macOS

// extern "C" gives the function C's calling convention, so that C can call it. A panic
// mustn't leave it, since C's frames can't be unwound; this one can't panic.
extern "C" fn compare_longs(a: *const c_void, b: *const c_void) -> c_int {
    // SAFETY: qsort passes pointers to two elements of the array of c_long below.
    let (x, y) = unsafe { (*(a as *const c_long), *(b as *const c_long)) };
    x.cmp(&y) as c_int
}

enum Problem {
    NotANumber,
    OutOfRange,
}

fn parse(line: &[u8]) -> Result<c_long, Problem> {
    // CString adds the '\0' that C needs, and refuses text with a '\0' already in it,
    // which strtol would stop at.
    let text = CString::new(line).map_err(|_| Problem::NotANumber)?;
    let start = text.as_ptr();
    let mut end: *mut c_char = std::ptr::null_mut();
    // SAFETY: text is a valid C string, and end and errno are valid to write.
    let (value, errno) = unsafe {
        *errno_location() = 0;
        let value = strtol(start, &mut end, 10);
        (value, *errno_location())
    };
    // offset_from is the distance in elements, here bytes, from start to end.
    // SAFETY: end points into text, as strtol promises.
    let used = unsafe { end.offset_from(start) } as usize;
    if used == 0 || used != line.len() {
        Err(Problem::NotANumber)
    } else if errno == ERANGE {
        Err(Problem::OutOfRange)
    } else {
        Ok(value)
    }
}

fn main() -> ExitCode {
    let mut numbers: Vec<c_long> = Vec::new();
    let mut status = ExitCode::SUCCESS;
    // Lines as bytes, not as Strings, since a C string is bytes.
    for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
        let mut line = line.expect("sortnums: can't read stdin");
        if line.last() == Some(&b'\r') {
            line.pop();
        }
        if line.is_empty() {
            continue;
        }
        match parse(&line) {
            Ok(value) => numbers.push(value),
            Err(problem) => {
                let message = match problem {
                    Problem::NotANumber => "not a whole number",
                    Problem::OutOfRange => "out of range",
                };
                eprintln!("sortnums: line {}: {message}", number + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    // SAFETY: the pointer and count describe the Vec's elements, each of the size given,
    // and compare_longs reads two of them.
    unsafe {
        qsort(
            numbers.as_mut_ptr().cast(),
            numbers.len(),
            size_of::<c_long>(),
            compare_longs,
        );
    }
    let mut out = io::stdout().lock();
    for value in numbers {
        writeln!(out, "{value}").expect("sortnums: can't write stdout");
    }
    status
}
