// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
use std::collections::HashMap;
use std::io::{self, Read};
use std::process::ExitCode;

const BASE: u64 = 0x110000; // one more than the largest code point
const PRIME: u64 = 2_147_483_647; // 2^31 - 1

/// The rolling hashes of every window of a given length.
fn hashes(text: &[char], length: usize) -> Vec<u32> {
    let top = (1..length).fold(1, |top, _| top * BASE % PRIME);
    let mut h = text[..length]
        .iter()
        .fold(0, |h, &c| (h * BASE + c as u64) % PRIME);
    let mut out = vec![h as u32];
    for i in 1..=text.len() - length {
        // Roll the window one character right, as example 02 rolls it one byte.
        h = (h + PRIME - text[i - 1] as u64 * top % PRIME) % PRIME;
        h = (h * BASE + text[i + length - 1] as u64) % PRIME;
        out.push(h as u32);
    }
    out
}

/// Whether the windows of a length at i and j have the same characters, which equal
/// hashes make likely but don't promise.
fn same(text: &[char], length: usize, i: usize, j: usize) -> bool {
    text[i..i + length] == text[j..j + length]
}

/// Whether some passage of this length comes twice.
fn repeats(text: &[char], length: usize) -> bool {
    let mut seen: HashMap<u32, Vec<usize>> = HashMap::new(); // hash -> starts
    for (i, h) in hashes(text, length).into_iter().enumerate() {
        let starts = seen.entry(h).or_default();
        if starts.iter().any(|&j| same(text, length, i, j)) {
            return true;
        }
        starts.push(i);
    }
    false
}

/// Of the passages of this length that come more than once, the one that comes first:
/// where it starts, and how many times it comes.
fn longest(text: &[char], length: usize) -> (usize, u64) {
    // hash -> (first start, count) for each passage with that hash
    let mut groups: HashMap<u32, Vec<(usize, u64)>> = HashMap::new();
    for (i, h) in hashes(text, length).into_iter().enumerate() {
        let group = groups.entry(h).or_default();
        match group
            .iter_mut()
            .find(|(first, _)| same(text, length, i, *first))
        {
            Some((_, count)) => *count += 1,
            None => group.push((i, 1)),
        }
    }
    groups
        .into_values()
        .flatten()
        .filter(|&(_, count)| count > 1)
        .min()
        .expect("a passage of this length comes twice")
}

fn escape(passage: &str) -> String {
    let mut out = String::new();
    for c in passage.chars() {
        match c {
            '\\' => out.push_str("\\\\"),
            '"' => out.push_str("\\\""),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            _ => out.push(c),
        }
    }
    out
}

fn main() -> ExitCode {
    let mut bytes = Vec::new();
    if io::stdin().read_to_end(&mut bytes).is_err() {
        eprintln!("longest: can't read the input");
        return ExitCode::FAILURE;
    }
    // String::from_utf8 checks every rule of UTF-8, and gives the bytes back as a
    // String without copying them.
    let Ok(input) = String::from_utf8(bytes) else {
        eprintln!("longest: the input isn't valid UTF-8");
        return ExitCode::FAILURE;
    };
    // A \n or \r\n at the very end isn't part of the text.
    let text = input
        .strip_suffix('\n')
        .map_or(input.as_str(), |t| t.strip_suffix('\r').unwrap_or(t));
    let chars: Vec<char> = text.chars().collect();
    let n = chars.len();
    println!(
        "text: {n} {}",
        if n == 1 { "character" } else { "characters" }
    );

    // If a passage of length L comes twice, so do its first L - 1 characters, so the
    // lengths that repeat are 0 to some best. A binary search finds the best with about
    // log2(n) tests, each a pass over the text.
    let (mut low, mut high) = (0, n.saturating_sub(1)); // low repeats; longer than high can't
    while low < high {
        let mid = (low + high).div_ceil(2);
        if repeats(&chars, mid) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    if low == 0 {
        println!("longest repeat: none");
        return ExitCode::SUCCESS;
    }
    let (first, count) = longest(&chars, low);
    let word = if low == 1 { "character" } else { "characters" };
    println!(
        "longest repeat: {low} {word}, {count} times, first at {}",
        first + 1
    );
    let passage: String = chars[first..first + low].iter().collect();
    println!("\"{}\"", escape(&passage));
    ExitCode::SUCCESS
}
