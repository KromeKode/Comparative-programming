// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
use std::io::{self, Read};
use std::process::ExitCode;

const MAX: u64 = 1_000_000;
const POLICIES: [&str; 5] = ["c++", "rust", "java", "python", "v8"];

/// The capacity that a full list of this capacity grows to when one more is pushed.
fn grown(policy: &str, k: u64, capacity: u64) -> u64 {
    let needed = capacity + 1;
    match policy {
        "c++" => (2 * capacity).max(1),  // libstdc++'s std::vector
        "rust" => (2 * capacity).max(4), // Vec, of items of 8 bytes
        "java" if capacity == 0 => 10,   // ArrayList, made empty
        "java" => capacity + capacity / 2,
        "python" => (needed + (needed >> 3) + 6) & !3, // list
        "v8" => needed + (needed >> 1) + 16,           // JavaScript's arrays, in V8
        _ => capacity + k,                             // add
    }
}

/// The field as a whole number from 1 to MAX: only ASCII digits, as parse would also
/// take "+5".
fn whole(field: &str) -> Option<u64> {
    if field.is_empty() || field.len() > 7 || !field.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n: u64 = field.parse().ok()?;
    (1..=MAX).contains(&n).then_some(n)
}

/// The line for one policy and n, or what's wrong.
fn describe(fields: &[&str]) -> Result<String, String> {
    const SHAPE: &str = "expected POLICY N, or add K N";
    let (name, k) = match fields {
        ["add", k, _] => {
            let k = whole(k).ok_or(format!("K must be a whole number from 1 to {MAX}"))?;
            (format!("add {k}"), k)
        }
        ["add", ..] => return Err(SHAPE.to_string()),
        [policy, _] if POLICIES.contains(policy) => (policy.to_string(), 0),
        [policy, _] => return Err(format!("unknown policy \"{policy}\"")),
        _ => return Err(SHAPE.to_string()),
    };
    let n = whole(fields[fields.len() - 1])
        .ok_or(format!("N must be a whole number from 1 to {MAX}"))?;

    // It grows when a push finds it full, and then copies everything it holds.
    let (mut capacity, mut growths, mut copies, mut most) = (0, 0, 0, 0);
    while capacity < n {
        copies += capacity;
        most = capacity;
        growths += 1;
        capacity = grown(fields[0], k, capacity);
    }
    let hundredths = (200 * copies + n) / (2 * n); // copies / n, rounded half up
    Ok(format!(
        "{name} {n}: {growths} {}, {copies} {} ({}.{:02} per item, at most {most} in one \
         push), {} unused",
        if growths == 1 { "growth" } else { "growths" },
        if copies == 1 { "copy" } else { "copies" },
        hundredths / 100,
        hundredths % 100,
        capacity - n
    ))
}

fn main() -> ExitCode {
    let mut text = String::new();
    if io::stdin().read_to_string(&mut text).is_err() {
        eprintln!("grow: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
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
        match describe(&fields) {
            Ok(described) => println!("{described}"),
            Err(wrong) => {
                eprintln!("grow: line {}: {wrong}", index + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    status
}
