// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
use std::collections::HashMap;
use std::io::{self, Read};
use std::process::ExitCode;

const MAX_DAYS: usize = 1_000_000;
const LIMIT: i64 = 1_000_000_000; // the largest change, either way
const TARGET_LIMIT: i64 = 1_000_000_000_000_000; // the largest target, either way
const MODULUS: i64 = 2_147_483_647; // 2^31 - 1, for Park-Miller

/// What the hash table keeps for each running total: how many days so far have had it,
/// and the first and the last of them.
struct Seen {
    count: i64,
    first: usize,
    last: usize,
}

/// A whole number of at most max_digits digits, with a - before them if it's below 0.
fn whole(word: &str, max_digits: usize) -> Option<i64> {
    let digits = word.strip_prefix('-').unwrap_or(word);
    let ok = (1..=max_digits).contains(&digits.len()) && digits.bytes().all(|b| b.is_ascii_digit());
    ok.then(|| word.parse().ok()).flatten()
}

/// Adds the days that a line gives to days, or returns the error.
fn add_days(line: &str, days: &mut Vec<i64>) -> Result<(), &'static str> {
    const EXPECTED: &str =
        "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD";
    const TOO_MANY: &str = "more than 1000000 days";
    let line = line.trim_matches([' ', '\t']);
    if let Some(change) = whole(line, 10) {
        if change.abs() > LIMIT {
            return Err(EXPECTED);
        }
        if days.len() == MAX_DAYS {
            return Err(TOO_MANY);
        }
        days.push(change);
        return Ok(());
    }
    let words: Vec<&str> = line.split([' ', '\t']).filter(|w| !w.is_empty()).collect();
    let numbers: Option<Vec<i64>> = match words[..] {
        ["random", n, seed, spread] if [n, seed, spread].iter().all(|w| !w.starts_with('-')) => {
            [n, seed, spread].iter().map(|w| whole(w, 10)).collect()
        }
        _ => None,
    };
    let Some(&[n, mut seed, spread]) = numbers.as_deref() else {
        return Err(EXPECTED);
    };
    if !(1..=MAX_DAYS as i64).contains(&n) || !(1..MODULUS).contains(&seed) || spread > LIMIT {
        return Err(EXPECTED);
    }
    if days.len() + n as usize > MAX_DAYS {
        return Err(TOO_MANY);
    }
    for _ in 0..n {
        seed = seed * 48271 % MODULUS;
        days.push(seed % (2 * spread + 1) - spread);
    }
    Ok(())
}

fn stretch(s: Option<(usize, usize)>) -> String {
    match s {
        None => "none".to_string(),
        Some((start, end)) if start == end => format!("day {start}, 1 day"),
        Some((start, end)) => format!("days {start} to {end}, {} days", end - start + 1),
    }
}

fn main() -> ExitCode {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        eprintln!("stretches: the input isn't UTF-8 text");
        return ExitCode::FAILURE;
    }
    let mut lines = input.lines();
    let target = lines
        .next()
        .and_then(|line| whole(line.trim_matches([' ', '\t']), 16))
        .filter(|target| target.abs() <= TARGET_LIMIT);
    let Some(target) = target else {
        eprintln!(
            "stretches: line 1: expected a net change from -1000000000000000 to \
             1000000000000000"
        );
        return ExitCode::FAILURE;
    };
    let mut days = Vec::new();
    for (number, line) in lines.enumerate() {
        if let Err(error) = add_days(line, &mut days) {
            eprintln!("stretches: line {}: {error}", number + 2);
            return ExitCode::FAILURE;
        }
    }

    // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
    // of the first j days. So a stretch that ends on day j and adds up to target starts
    // just after a day i whose total is total(j) - target. The table, keyed by total,
    // says how many days so far have had each total, and the first and the last of
    // them; day 0, before the first, has a total of 0. with_capacity makes room for
    // every total at the start, so the table never has to grow.
    let mut seen: HashMap<i64, Seen> = HashMap::with_capacity(days.len() + 1);
    seen.insert(
        0,
        Seen {
            count: 1,
            first: 0,
            last: 0,
        },
    );
    let (mut total, mut stretches) = (0, 0);
    let mut longest: Option<(usize, usize)> = None;
    let mut shortest: Option<(usize, usize)> = None;
    for (j, change) in days.iter().enumerate().map(|(i, &c)| (i + 1, c)) {
        total += change;
        if let Some(want) = seen.get(&(total - target)) {
            stretches += want.count;
            // The longest that ends here starts after the first such day, and the
            // shortest after the last. Only a longer or shorter one replaces the one
            // found before, so of those as long, the first is kept.
            if longest.is_none_or(|(start, end)| j - want.first > end - start + 1) {
                longest = Some((want.first + 1, j));
            }
            if shortest.is_none_or(|(start, end)| j - want.last < end - start + 1) {
                shortest = Some((want.last + 1, j));
            }
        }
        // The entry API finds the total's entry, adding it if it's new, with one
        // lookup.
        let here = seen.entry(total).or_insert(Seen {
            count: 0,
            first: j,
            last: j,
        });
        here.count += 1;
        here.last = j;
    }

    println!("days: {}", days.len());
    println!("stretches with a net change of {target}: {stretches}");
    println!("longest: {}", stretch(longest));
    println!("shortest: {}", stretch(shortest));
    ExitCode::SUCCESS
}
