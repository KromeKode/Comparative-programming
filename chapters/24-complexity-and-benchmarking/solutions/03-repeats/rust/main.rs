// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
use std::cmp::Reverse;
use std::collections::HashMap;
use std::io::{self, BufWriter, Read, Write};
use std::process::ExitCode;

const MOST_VALUES: u64 = 1_000_000;
const MODULUS: u64 = 2_147_483_647; // 2^31 - 1, a prime

/// The values that a Park–Miller generator makes from seed, each modulo m.
fn stream(n: usize, m: u64, seed: u64) -> Vec<u64> {
    let mut state = seed;
    (0..n)
        .map(|_| {
            state = state * 48271 % MODULUS;
            state % m
        })
        .collect()
}

/// Where the first of the longest runs with no repeat starts and ends, counting from 0.
/// Each value moves the end of a run on by one, and the start past the last time that
/// value came, if that's in the run, so it takes one step for each value.
fn longest_run(values: &[u64]) -> (usize, usize) {
    let mut last = HashMap::new();
    let (mut start, mut best_start, mut best_end) = (0, 0, 0);
    for (end, &value) in values.iter().enumerate() {
        // insert gives back the place the value had before, if it had one.
        if let Some(before) = last.insert(value, end)
            && before >= start
        {
            start = before + 1;
        }
        if end - start > best_end - best_start {
            (best_start, best_end) = (start, end);
        }
    }
    (best_start, best_end)
}

/// The fewest and the most different values in w values in a row. As the window moves
/// on by one, one value comes in and one goes out, so it keeps a count of each.
fn windows(values: &[u64], w: usize) -> (usize, usize) {
    let mut counts: HashMap<u64, usize> = HashMap::new();
    let (mut different, mut fewest, mut most) = (0, w, 0);
    for (i, &value) in values.iter().enumerate() {
        let count = counts.entry(value).or_insert(0);
        *count += 1;
        if *count == 1 {
            different += 1;
        }
        if i >= w
            && let Some(gone) = counts.get_mut(&values[i - w])
        {
            *gone -= 1;
            if *gone == 0 {
                different -= 1;
            }
        }
        if i + 1 >= w {
            (fewest, most) = (fewest.min(different), most.max(different));
        }
    }
    (fewest, most)
}

fn report(n: u64, m: u64, w: u64, seed: u64) -> String {
    let values = stream(n as usize, m, seed);
    let (start, end) = longest_run(&values);
    let mut counts: HashMap<u64, usize> = HashMap::new();
    for &value in &values {
        *counts.entry(value).or_insert(0) += 1;
    }
    // The most times, and then the smallest value.
    let (common, times) = counts
        .iter()
        .max_by_key(|&(&value, &count)| (count, Reverse(value)))
        .map(|(&value, &count)| (value, count))
        .unwrap_or_default();
    let (fewest, most) = windows(&values, w as usize);
    format!(
        "n={n} m={m} w={w} seed={seed}\n  repeats: {}\n  longest run with no repeat: {}, from {} \
         to {}\n  most common value: {common}, {times} {}\n  different values in a window: \
         {fewest} to {most}",
        values.len() - counts.len(),
        end - start + 1,
        start + 1,
        end + 1,
        if times == 1 { "time" } else { "times" },
    )
}

/// The field as a whole number, or None: only ASCII digits, as parse would also take
/// "+5".
fn whole(field: &str) -> Option<u64> {
    if field.is_empty() || field.len() > 10 || !field.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    field.parse().ok()
}

/// N, M, W, and SEED, if the fields are four of them, each in its range.
fn parse(fields: &[&str]) -> Option<(u64, u64, u64, u64)> {
    let [n, m, w, seed] = fields else {
        return None;
    };
    let (n, m, w, seed) = (whole(n)?, whole(m)?, whole(w)?, whole(seed)?);
    let fits = (1..=MOST_VALUES).contains(&n)
        && (1..=MODULUS).contains(&m)
        && (1..=n).contains(&w)
        && (1..MODULUS).contains(&seed);
    fits.then_some((n, m, w, seed))
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("repeats: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut out = BufWriter::new(io::stdout().lock());
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        // Spaces and tabs only: split_whitespace would also split at U+00A0, a no-break
        // space.
        let fields: Vec<&str> = line.split([' ', '\t']).filter(|f| !f.is_empty()).collect();
        if fields.is_empty() {
            continue;
        }
        match parse(&fields) {
            Some((n, m, w, seed)) => writeln!(out, "{}", report(n, m, w, seed)).unwrap(),
            None => {
                eprintln!("repeats: line {}: expected N M W SEED", index + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    out.flush().unwrap();
    status
}
