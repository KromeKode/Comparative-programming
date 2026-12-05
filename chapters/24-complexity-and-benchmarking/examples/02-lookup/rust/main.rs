// Times looking numbers up in a Vec and in a HashSet, for each n on a line of its input:
// n numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
use std::collections::HashSet;
use std::hint::black_box;
use std::io::{self, Read};
use std::process::ExitCode;
use std::time::{Duration, Instant};

const MAX_N: usize = 1_000_000;
const PROBES: usize = 1000;
const WARM_UP: Duration = Duration::from_millis(100); // runs first, so that caches settle
const SAMPLE: Duration = Duration::from_millis(10); // far above the clock's resolution
const SAMPLES: usize = 7;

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

struct Measured {
    median_ns: f64, // per batch
    spread: f64,    // as a fraction of the median
    found: usize,
}

/// Times run(), which does one batch of work and returns what it found, and checks what
/// it found each time. black_box hides a value from the optimizer, which then can't
/// work out the result once and reuse it.
fn measure(run: impl Fn() -> usize) -> Measured {
    let expected = run();
    let run_once = || {
        let got = black_box(run());
        assert_eq!(got, expected, "found {expected}, then {got}");
    };
    let start = Instant::now(); // Instant never goes back, unlike SystemTime
    while start.elapsed() < WARM_UP {
        run_once();
    }
    let mut reps = 1;
    loop {
        // double the runs in a sample until it takes long enough
        let start = Instant::now();
        for _ in 0..reps {
            run_once();
        }
        if start.elapsed() >= SAMPLE {
            break;
        }
        reps *= 2;
    }
    let mut samples: Vec<f64> = (0..SAMPLES)
        .map(|_| {
            let start = Instant::now();
            for _ in 0..reps {
                run_once();
            }
            start.elapsed().as_nanos() as f64 / reps as f64
        })
        .collect();
    samples.sort_by(f64::total_cmp);
    let median = samples[SAMPLES / 2];
    Measured {
        median_ns: median,
        spread: (samples[SAMPLES - 1] - samples[0]) / 2.0 / median,
        found: expected,
    }
}

fn report(n: usize) {
    let items = numbers(n);
    let item_set: HashSet<i64> = items.iter().copied().collect();
    // Every other one is in items, and the rest are larger than any of them.
    let wanted: Vec<i64> = (0..PROBES)
        .map(|i| match i % 2 {
            0 => items[i * 7919 % n],
            _ => (1 << 31) + i as i64,
        })
        .collect();
    let in_list = measure(|| {
        let items = black_box(&items);
        wanted.iter().filter(|x| items.contains(x)).count()
    });
    let in_set = measure(|| {
        let item_set = black_box(&item_set);
        wanted.iter().filter(|x| item_set.contains(x)).count()
    });
    println!(
        "n={n}: list found {}, set found {}",
        in_list.found, in_set.found
    );
    eprintln!(
        "n={n}: list {:.1} ns ±{:.0}%, set {:.1} ns ±{:.0}% per lookup",
        in_list.median_ns / PROBES as f64,
        in_list.spread * 100.0,
        in_set.median_ns / PROBES as f64,
        in_set.spread * 100.0
    );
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
        eprintln!("lookup: the input isn't UTF-8");
        return ExitCode::FAILURE;
    }
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final "\n".
    for (index, line) in text.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        if line.is_empty() {
            continue;
        }
        match parse_size(line) {
            Some(n) => report(n),
            None => {
                eprintln!("lookup: line {}: not a size from 1 to {MAX_N}", index + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    status
}
