// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
use std::io::{self, Read};
use std::process::ExitCode;

const MAX_N: usize = 100_000; // insertion sort takes 2.5 billion comparisons at this size

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
fn numbers(n: usize) -> Vec<i64> {
    let mut state: i64 = 1;
    (0..n)
        .map(|_| {
            state = state * 48271 % 2147483647;
            state
        })
        .collect()
}

fn linear_search(a: &[i64], target: i64) -> u64 {
    let mut steps = 0;
    for &x in a {
        steps += 1;
        if x == target {
            break;
        }
    }
    steps
}

/// a must be sorted. Finds where target would go, halving the range each step.
fn binary_search(a: &[i64], target: i64) -> u64 {
    let mut steps = 0;
    let (mut lo, mut hi) = (0, a.len());
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        steps += 1;
        if a[mid] < target {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    steps
}

/// Sorts a in place. Each number moves left past every larger one before it.
fn insertion_sort(a: &mut [i64]) -> u64 {
    let mut steps = 0;
    for i in 1..a.len() {
        let key = a[i];
        let mut j = i;
        while j > 0 {
            steps += 1;
            if a[j - 1] <= key {
                break;
            }
            a[j] = a[j - 1];
            j -= 1;
        }
        a[j] = key;
    }
    steps
}

/// Sorts a in place: sorts each half, then merges the halves.
fn merge_sort(a: &mut [i64]) -> u64 {
    if a.len() < 2 {
        return 0;
    }
    let mid = a.len() / 2;
    let (mut left, mut right) = (a[..mid].to_vec(), a[mid..].to_vec());
    let mut steps = merge_sort(&mut left) + merge_sort(&mut right);
    let (mut i, mut j) = (0, 0);
    while i < left.len() && j < right.len() {
        steps += 1;
        if left[i] <= right[j] {
            a[i + j] = left[i];
            i += 1;
        } else {
            a[i + j] = right[j];
            j += 1;
        }
    }
    if i < left.len() {
        a[i + j..].copy_from_slice(&left[i..]);
    } else {
        a[i + j..].copy_from_slice(&right[j..]);
    }
    steps
}

/// now / before, to two decimal places, rounded half up in whole numbers, so that every
/// language prints the same: 9 / 8 is 1.13, where a float would give 1.12.
fn ratio(now: u64, before: u64) -> String {
    let hundredths = (200 * now + before) / (2 * before);
    format!("x{}.{:02}", hundredths / 100, hundredths % 100)
}

/// The line as a size: only ASCII digits, as parse would also take "+5".
fn parse_size(line: &str) -> Option<usize> {
    if line.is_empty() || !line.bytes().all(|b| b.is_ascii_digit()) || line.len() > 6 {
        return None;
    }
    let n: usize = line.parse().ok()?;
    (2..=MAX_N).contains(&n).then_some(n)
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("steps: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut previous: Option<[u64; 4]> = None;
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        let Some(n) = parse_size(line) else {
            eprintln!("steps: line {}: not a size from 2 to {MAX_N}", index + 1);
            status = ExitCode::FAILURE;
            continue;
        };
        let a = numbers(n);
        let mut ordered = a.clone();
        ordered.sort();
        let counts = [
            linear_search(&a, 0),             // 0 is never one of the numbers
            binary_search(&ordered, 1 << 31), // larger than them all
            insertion_sort(&mut a.clone()),
            merge_sort(&mut a.clone()),
        ];
        let names = ["linear", "binary", "insertion", "merge"];
        let parts: Vec<String> = (0..4)
            .map(|i| match previous {
                Some(before) => format!(
                    "{} {} ({})",
                    names[i],
                    counts[i],
                    ratio(counts[i], before[i])
                ),
                None => format!("{} {}", names[i], counts[i]),
            })
            .collect();
        println!("n={n}: {}", parts.join(", "));
        previous = Some(counts);
    }
    status
}
