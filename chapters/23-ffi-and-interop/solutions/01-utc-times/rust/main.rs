use std::ffi::{CString, c_char, c_int, c_long};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;

// struct tm, as glibc and macOS lay it out: nine ints, then two fields that POSIX
// doesn't name but both have. gmtime_r writes all of it, so it must all be here.
#[repr(C)]
struct Tm {
    tm_sec: c_int,
    tm_min: c_int,
    tm_hour: c_int,
    tm_mday: c_int,
    tm_mon: c_int,
    tm_year: c_int,
    tm_wday: c_int,
    tm_yday: c_int,
    tm_isdst: c_int,
    tm_gmtoff: c_long,
    tm_zone: *const c_char,
}

// time_t is 64 bits on 64-bit Linux and macOS.
type TimeT = i64;

unsafe extern "C" {
    fn gmtime_r(time: *const TimeT, result: *mut Tm) -> *mut Tm;
    fn strftime(buffer: *mut c_char, size: usize, format: *const c_char, tm: *const Tm) -> usize;
}

fn parse(line: &[u8]) -> Option<(i64, &[u8])> {
    let space = line.iter().position(|&b| b == b' ')?;
    let number = std::str::from_utf8(&line[..space]).ok()?;
    // parse takes a '+' too, which isn't wanted here.
    if number.starts_with('+') {
        return None;
    }
    Some((number.parse().ok()?, &line[space + 1..]))
}

enum Problem {
    NotALine,
    OutOfRange,
}

fn format_time(seconds: i64, format: &[u8]) -> Result<Vec<u8>, Problem> {
    // strftime returns 0 both when the result doesn't fit and when it's empty, so the
    // format gets an "x" in front, which makes it never empty, and the result loses it.
    let mut marked = b"x".to_vec();
    marked.extend_from_slice(format);
    // A '\0' in the format would end it early; it can't come from a line of text.
    let marked = CString::new(marked).map_err(|_| Problem::NotALine)?;
    let mut tm = std::mem::MaybeUninit::<Tm>::uninit();
    // SAFETY: gmtime_r reads the time and fills in tm, or returns NULL.
    let tm = unsafe {
        if gmtime_r(&seconds, tm.as_mut_ptr()).is_null() {
            return Err(Problem::OutOfRange);
        }
        tm.assume_init()
    };
    let mut buffer = vec![0u8; 64];
    loop {
        // SAFETY: buffer has buffer.len() bytes, and marked is a C string.
        let n = unsafe {
            strftime(
                buffer.as_mut_ptr().cast(),
                buffer.len(),
                marked.as_ptr(),
                &tm,
            )
        };
        if n > 0 {
            buffer.truncate(n);
            buffer.remove(0);
            return Ok(buffer);
        }
        buffer.resize(buffer.len() * 2, 0);
    }
}

fn main() -> ExitCode {
    let mut status = ExitCode::SUCCESS;
    let mut out = io::stdout().lock();
    for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
        let mut line = line.expect("utctime: can't read stdin");
        if line.last() == Some(&b'\r') {
            line.pop();
        }
        if line.is_empty() {
            continue;
        }
        let result = parse(&line)
            .ok_or(Problem::NotALine)
            .and_then(|(s, f)| format_time(s, f));
        match result {
            Ok(text) => {
                out.write_all(&text).unwrap();
                out.write_all(b"\n").unwrap();
            }
            Err(problem) => {
                let message = match problem {
                    Problem::NotALine => "expected SECONDS FORMAT",
                    Problem::OutOfRange => "out of range",
                };
                out.flush().unwrap();
                eprintln!("utctime: line {}: {message}", number + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    status
}
