// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s = s + &piece, and with write! into one String. It prints the length on stdout,
// and how long each way took on stderr. Each way runs once: a run that takes
// milliseconds is far above the clock's resolution, and doubling n shows the growth.
use std::fmt::Write;
use std::io::{self, Read};
use std::process::ExitCode;
use std::time::Instant;

const MAX_N: usize = 1_000_000;

/// The + operator takes s by value, so it can append to s's own buffer and hand it
/// back: no copy of s, unlike + in most languages.
fn by_adding(n: usize) -> String {
    let mut s = String::new();
    for i in 0..n {
        s = s + &format!("{i},");
    }
    s
}

/// write! formats each number straight into s, without a String for each piece.
fn by_building(n: usize) -> String {
    let mut s = String::new();
    for i in 0..n {
        write!(s, "{i},").expect("writing to a String can't fail");
    }
    s
}

/// What build(n) gives, and how long it took, in milliseconds.
fn timed(build: fn(usize) -> String, n: usize) -> (String, f64) {
    let start = Instant::now(); // Instant never goes back, unlike SystemTime
    let text = build(n);
    (text, start.elapsed().as_secs_f64() * 1e3)
}

/// The line as a size: only ASCII digits, as parse would also take "+5".
fn parse_size(line: &str) -> Option<usize> {
    if line.is_empty() || line.len() > 7 || !line.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n: usize = line.parse().ok()?;
    (1..=MAX_N).contains(&n).then_some(n)
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("strings: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        let Some(n) = parse_size(line) else {
            eprintln!("strings: line {}: not a size from 1 to {MAX_N}", index + 1);
            status = ExitCode::FAILURE;
            continue;
        };
        let (added, adding_ms) = timed(by_adding, n);
        let (built, building_ms) = timed(by_building, n);
        assert_eq!(added, built, "n={n}: the two ways differ");
        println!("n={n}: {} characters, the same both ways", added.len());
        eprintln!("n={n}: adding {adding_ms:.1} ms, building {building_ms:.1} ms");
    }
    status
}
