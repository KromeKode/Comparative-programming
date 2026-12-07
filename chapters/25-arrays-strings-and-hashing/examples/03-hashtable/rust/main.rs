// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
use std::io::{self, Read};
use std::process::ExitCode;

const FIRST_BUCKETS: usize = 8;
const SHOWN: usize = 5;

/// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply, keeping
/// the low 32 bits of the product, which wrapping_mul does without panicking in a debug
/// build.
fn fnv1a(key: &[u8]) -> u32 {
    key.iter().fold(2166136261, |h, &b| {
        (h ^ u32::from(b)).wrapping_mul(16777619)
    })
}

/// A poor hash: words with the same letters, in any order, add up the same.
fn byte_sum(key: &[u8]) -> u32 {
    key.iter().map(|&b| u32::from(b)).sum()
}

/// An entry borrows its key from the input, which the 'a says must outlive the table.
struct Entry<'a> {
    key: &'a str,
    count: u64,
    first: usize, // where the word first appeared, to break ties
}

/// A hash table that counts keys. Each bucket is a Vec of the entries whose hash picks
/// it, and the table doubles its buckets when there are more keys than buckets.
struct ChainedTable<'a> {
    hash: fn(&[u8]) -> u32,
    buckets: Vec<Vec<Entry<'a>>>,
    size: usize,
}

impl<'a> ChainedTable<'a> {
    fn new(hash: fn(&[u8]) -> u32) -> ChainedTable<'a> {
        let buckets = (0..FIRST_BUCKETS).map(|_| Vec::new()).collect();
        ChainedTable {
            hash,
            buckets,
            size: 0,
        }
    }

    /// The bucket for a key. The number of buckets is a power of two, so the hash's low
    /// bits pick one: h & (n - 1) is h % n, without a division.
    fn bucket(&self, key: &str) -> usize {
        (self.hash)(key.as_bytes()) as usize & (self.buckets.len() - 1)
    }

    fn add(&mut self, key: &'a str, position: usize) {
        let b = self.bucket(key);
        if let Some(entry) = self.buckets[b].iter_mut().find(|entry| entry.key == key) {
            entry.count += 1;
            return;
        }
        self.buckets[b].push(Entry {
            key,
            count: 1,
            first: position,
        });
        self.size += 1;
        if self.size > self.buckets.len() {
            self.grow();
        }
    }

    /// Every key's bucket depends on how many buckets there are, so every entry moves.
    /// It's O(n), but it happens each time the size doubles, so it adds O(1) to each
    /// add on average, as with a growing Vec.
    fn grow(&mut self) {
        let bigger = (0..2 * self.buckets.len()).map(|_| Vec::new()).collect();
        let old = std::mem::replace(&mut self.buckets, bigger);
        for entry in old.into_iter().flatten() {
            let b = self.bucket(entry.key);
            self.buckets[b].push(entry);
        }
    }

    fn report(&self, name: &str) {
        let used = self
            .buckets
            .iter()
            .filter(|chain| !chain.is_empty())
            .count();
        let longest = self.buckets.iter().map(Vec::len).max().unwrap_or(0);
        // Finding the k-th key of a chain looks at k entries, so finding all the keys
        // in a chain of n takes 1 + 2 + ... + n steps.
        let steps: usize = self
            .buckets
            .iter()
            .map(|c| c.len() * (c.len() + 1) / 2)
            .sum();
        let word = if steps == 1 { "step" } else { "steps" };
        println!(
            "{name}: {} buckets, {used} in use, longest chain {longest}, {steps} {word} to \
             find every word",
            self.buckets.len()
        );
    }
}

fn main() -> ExitCode {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        eprintln!("hashtable: the input isn't UTF-8 text");
        return ExitCode::FAILURE;
    }
    // The tables hash the bytes of each word.
    let words: Vec<&str> = input
        .split([' ', '\t', '\r', '\n'])
        .filter(|word| !word.is_empty())
        .collect();
    let mut good = ChainedTable::new(fnv1a);
    let mut poor = ChainedTable::new(byte_sum);
    for (position, &word) in words.iter().enumerate() {
        good.add(word, position);
        poor.add(word, position);
    }

    println!("words: {}, different: {}", words.len(), good.size);
    let mut ranked: Vec<&Entry> = good.buckets.iter().flatten().collect();
    // Most common first, and of words as common, the one that appeared first.
    ranked.sort_by_key(|entry| (std::cmp::Reverse(entry.count), entry.first));
    if !ranked.is_empty() {
        let shown: Vec<String> = ranked
            .iter()
            .take(SHOWN)
            .map(|entry| format!("{} ({})", entry.key, entry.count))
            .collect();
        println!("most common: {}", shown.join(", "));
    }
    good.report("FNV-1a");
    poor.report("sum of bytes");
    ExitCode::SUCCESS
}
