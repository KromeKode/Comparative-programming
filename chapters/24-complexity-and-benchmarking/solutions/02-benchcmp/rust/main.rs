// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
use std::collections::HashMap;
use std::process::ExitCode;
use std::{env, fs};

const MOST_RUNS: usize = 20;
const UNITS: [&str; 4] = ["ns", "µs", "ms", "s"];

fn is_digits(field: &str) -> bool {
    !field.is_empty() && field.bytes().all(|b| b.is_ascii_digit())
}

/// Digits, with or without a "." and more digits. Not parse::<f64>() alone, which
/// takes "1e3", "inf", and "+5".
fn is_number(field: &str) -> bool {
    match field.split_once('.') {
        Some((whole, fraction)) => is_digits(whole) && is_digits(fraction),
        None => is_digits(field),
    }
}

/// The ns/op of a result's fields after its name, or None if they aren't a result.
fn time_per_op(fields: &[&str]) -> Option<f64> {
    let [iterations, pairs @ ..] = fields else {
        return None;
    };
    if pairs.is_empty() || pairs.len() % 2 == 1 || !is_digits(iterations) {
        return None;
    }
    let mut times = Vec::new();
    for pair in pairs.chunks(2) {
        if !is_number(pair[0]) {
            return None;
        }
        if pair[1] == "ns/op" {
            times.push(pair[0].parse::<f64>().ok()?);
        }
    }
    match times[..] {
        [time] if time > 0.0 => Some(time),
        _ => None,
    }
}

/// Each benchmark's times, and the names in the order a file first has them, as a
/// HashMap has no order.
struct Results {
    names: Vec<String>,
    times: HashMap<String, Vec<f64>>,
}

fn read(path: &str) -> Result<Results, String> {
    let text = fs::read_to_string(path).map_err(|_| format!("{path}: can't read it"))?;
    let mut found = Results {
        names: Vec::new(),
        times: HashMap::new(),
    };
    for (index, line) in text.split('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        // Spaces and tabs only: split_whitespace would also split at U+00A0, a no-break
        // space.
        let fields: Vec<&str> = line.split([' ', '\t']).filter(|f| !f.is_empty()).collect();
        // Go prints a name on its own before its result when it runs with -v.
        let Some(name) = fields.first().and_then(|f| f.strip_prefix("Benchmark")) else {
            continue;
        };
        if fields.len() < 2 {
            continue;
        }
        let number = index + 1;
        let time =
            time_per_op(&fields[1..]).ok_or(format!("{path}:{number}: not a benchmark result"))?;
        let times = found.times.entry(name.to_string()).or_insert_with(|| {
            found.names.push(name.to_string());
            Vec::new()
        });
        if times.len() == MOST_RUNS {
            return Err(format!(
                "{path}:{number}: more than {MOST_RUNS} results for {name}"
            ));
        }
        times.push(time);
    }
    if found.names.is_empty() {
        return Err(format!("{path}: no benchmark results"));
    }
    Ok(found)
}

fn median(times: &[f64]) -> f64 {
    let mut ordered = times.to_vec();
    ordered.sort_by(f64::total_cmp);
    let middle = ordered.len() / 2;
    if ordered.len() % 2 == 1 {
        ordered[middle]
    } else {
        (ordered[middle - 1] + ordered[middle]) / 2.0
    }
}

/// ns to three significant digits, in the largest unit that it's at least 1 of.
fn duration(ns: f64) -> String {
    let mut exponent = ns.log10().floor() as i32;
    // 100 to 999, or 1000 if it rounded up
    let mut digits = (ns / 10f64.powi(exponent - 2)).round() as u64;
    if digits == 1000 {
        digits = 100;
        exponent += 1;
    }
    let unit = exponent.div_euclid(3).clamp(0, 3);
    let places = 3 * unit + 2 - exponent; // after the "."
    let unit = UNITS[unit as usize];
    if places <= 0 {
        return format!("{}{unit}", digits * 10u64.pow(places.unsigned_abs()));
    }
    let text = format!("{digits:0width$}", width = places as usize + 1);
    let (whole, fraction) = text.split_at(text.len() - places as usize);
    format!("{whole}.{fraction}{unit}")
}

fn summary(times: &[f64]) -> String {
    let middle = median(times);
    let (least, most) = times
        .iter()
        .fold((f64::MAX, 0.0_f64), |(a, b), &t| (a.min(t), b.max(t)));
    let spread = (middle - least).max(most - middle) / middle * 100.0;
    format!("{} ± {spread:.0}%", duration(middle))
}

/// A time's rank among the sorted times, doubled so that the mean of a tie's ranks is
/// a whole number.
fn rank(together: &[f64], time: f64) -> usize {
    let first = together.partition_point(|&t| t < time); // ranks first + 1 to last
    let last = together.partition_point(|&t| t <= time);
    first + 1 + last
}

/// The chance, as ways over all ways, of choosing older.len() of all the times so that
/// their ranks add up to at least as far from the middle as the older times' do.
fn chance(older: &[f64], newer: &[f64]) -> (u64, u64) {
    let mut together = [older, newer].concat();
    together.sort_by(f64::total_cmp);
    let count = together.len();
    let picks = older.len();
    let middle = picks * (count + 1);
    let far = older
        .iter()
        .map(|&t| rank(&together, t))
        .sum::<usize>()
        .abs_diff(middle);
    // ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
    let most = count * (count + 1);
    let mut ways = vec![vec![0u64; most + 1]; picks + 1];
    ways[0][0] = 1;
    for &time in &together {
        let step = rank(&together, time);
        for chosen in (1..=picks).rev() {
            for total in (step..=most).rev() {
                ways[chosen][total] += ways[chosen - 1][total - step];
            }
        }
    }
    let row = &ways[picks];
    let far_enough = row
        .iter()
        .enumerate()
        .filter(|&(total, _)| total.abs_diff(middle) >= far)
        .map(|(_, n)| n);
    (far_enough.sum(), row.iter().sum())
}

/// The delta and the p and n for a benchmark in both files.
fn compare(older: &[f64], newer: &[f64]) -> (String, String) {
    let (ways, all) = chance(older, newer);
    let delta = if 20 * ways <= all {
        // p <= 0.05
        let (was, now) = (median(older), median(newer));
        format!("{:+.2}%", (now - was) / was * 100.0)
    } else {
        "~".to_string()
    };
    let thousandths = (2000 * ways + all) / (2 * all); // p, rounded half up
    let p = format!(
        "(p={}.{:03} n={}+{})",
        thousandths / 1000,
        thousandths % 1000,
        older.len(),
        newer.len()
    );
    (delta, p)
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().collect();
    let [_, old_path, new_path] = &args[..] else {
        eprintln!("usage: benchcmp OLD NEW");
        return ExitCode::from(2);
    };
    let (older, newer) = match read(old_path).and_then(|older| Ok((older, read(new_path)?))) {
        Ok(both) => both,
        Err(problem) => {
            eprintln!("benchcmp: {problem}");
            return ExitCode::FAILURE;
        }
    };

    let mut rows = vec![["name", "old time/op", "new time/op", "delta", ""].map(String::from)];
    for name in &older.names {
        let old_times = &older.times[name];
        rows.push(match newer.times.get(name) {
            Some(new_times) => {
                let (delta, p) = compare(old_times, new_times);
                [
                    name.clone(),
                    summary(old_times),
                    summary(new_times),
                    delta,
                    p,
                ]
            }
            None => [
                name.clone(),
                summary(old_times),
                "-".into(),
                String::new(),
                String::new(),
            ],
        });
    }
    for name in newer
        .names
        .iter()
        .filter(|name| !older.times.contains_key(*name))
    {
        let new_times = &newer.times[name];
        rows.push([
            name.clone(),
            "-".into(),
            summary(new_times),
            String::new(),
            String::new(),
        ]);
    }
    // len() counts bytes, and µ and ± are two each, but {:<width$} pads to a number of
    // chars.
    let mut widths = [0; 4];
    for row in &rows {
        for (width, cell) in widths.iter_mut().zip(row) {
            *width = (*width).max(cell.chars().count() + 2);
        }
    }
    for row in &rows {
        let mut line = String::new();
        for (cell, width) in row.iter().zip(widths) {
            line += &format!("{cell:<width$}");
        }
        line += &row[4];
        println!("{}", line.trim_end_matches(' '));
    }
    ExitCode::SUCCESS
}
