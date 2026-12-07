// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
use std::io::{self, Read};
use std::process::ExitCode;

const BASE: u64 = 256; // one digit for each value a byte can have
const PRIME: u64 = 2_147_483_647; // 2^31 - 1, so every product fits in 64 bits

#[derive(Default)]
struct Counts {
    naive: u64,      // bytes compared by the naive search
    windows: u64,    // windows whose hash Rabin-Karp compared
    hits: u64,       // windows whose hash was the pattern's
    false_hits: u64, // hits whose bytes weren't the pattern's
    checked: u64,    // bytes compared by Rabin-Karp, to check its hits
}

fn plural(n: u64, one: &str, many: &str) -> String {
    format!("{n} {}", if n == 1 { one } else { many })
}

/// Where pattern starts in text, trying each place from the left.
fn naive(text: &[u8], pattern: &[u8], counts: &mut Counts) -> Vec<usize> {
    let mut found = Vec::new();
    for i in 0..(text.len() + 1).saturating_sub(pattern.len()) {
        let mut j = 0;
        while j < pattern.len() {
            counts.naive += 1;
            if text[i + j] != pattern[j] {
                break;
            }
            j += 1;
        }
        if j == pattern.len() {
            found.push(i);
        }
    }
    found
}

/// Where pattern starts in text, comparing hashes first.
fn rabin_karp(text: &[u8], pattern: &[u8], counts: &mut Counts) -> Vec<usize> {
    let m = pattern.len();
    if m > text.len() {
        return Vec::new();
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    let top = (1..m).fold(1, |top, _| top * BASE % PRIME);
    let hash = |bytes: &[u8]| {
        bytes
            .iter()
            .fold(0, |h, &b| (h * BASE + u64::from(b)) % PRIME)
    };
    let want = hash(pattern);
    let mut have = hash(&text[..m]);
    let mut found = Vec::new();
    for i in 0..=text.len() - m {
        if i > 0 {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which a u64 can't hold: a debug build
            // panics, and a release build wraps around.
            have = (have + PRIME - u64::from(text[i - 1]) * top % PRIME) % PRIME;
            have = (have * BASE + u64::from(text[i + m - 1])) % PRIME;
        }
        counts.windows += 1;
        if have != want {
            continue;
        }
        counts.hits += 1;
        let mut j = 0;
        while j < m {
            counts.checked += 1;
            if text[i + j] != pattern[j] {
                break;
            }
            j += 1;
        }
        if j == m {
            found.push(i);
        } else {
            counts.false_hits += 1;
        }
    }
    found
}

/// How many characters bytes holds: a byte that doesn't start with the bits 10 starts
/// one.
fn characters(bytes: &[u8]) -> u64 {
    bytes.iter().filter(|&&b| b & 0xC0 != 0x80).count() as u64
}

fn main() -> ExitCode {
    let mut input = Vec::new();
    if io::stdin().read_to_end(&mut input).is_err() {
        eprintln!("search: can't read the input");
        return ExitCode::FAILURE;
    }
    let mut lines: Vec<&[u8]> = input.split(|&b| b == b'\n').collect();
    if lines.last().is_some_and(|line| line.is_empty()) {
        lines.pop(); // the input ended with a newline, or was empty
    }
    let lines: Vec<&[u8]> = lines
        .into_iter()
        .map(|line| line.strip_suffix(b"\r").unwrap_or(line))
        .collect();
    let Some(&pattern) = lines.first().filter(|pattern| !pattern.is_empty()) else {
        eprintln!("search: line 1: expected a pattern to search for");
        return ExitCode::FAILURE;
    };
    println!(
        "pattern: {}, {}",
        plural(pattern.len() as u64, "byte", "bytes"),
        plural(characters(pattern), "character", "characters")
    );

    let mut counts = Counts::default();
    let (mut matches, mut lines_with) = (0, 0);
    for (number, line) in lines.iter().enumerate().skip(1) {
        let found = naive(line, pattern, &mut counts);
        assert_eq!(
            rabin_karp(line, pattern, &mut counts),
            found,
            "line {}: the two searches disagree",
            number + 1
        );
        if found.is_empty() {
            continue;
        }
        // The column of a match is one more than the characters before it.
        let columns: Vec<String> = found
            .iter()
            .map(|&i| (characters(&line[..i]) + 1).to_string())
            .collect();
        println!("line {number}: at {}", columns.join(", "));
        matches += found.len() as u64;
        lines_with += 1;
    }

    println!(
        "{} on {}",
        plural(matches, "match", "matches"),
        plural(lines_with, "line", "lines")
    );
    println!("naive: {} compared", plural(counts.naive, "byte", "bytes"));
    println!(
        "Rabin-Karp: {}, {} ({} false), {} compared",
        plural(counts.windows, "window", "windows"),
        plural(counts.hits, "hash hit", "hash hits"),
        counts.false_hits,
        plural(counts.checked, "byte", "bytes")
    );
    ExitCode::SUCCESS
}
