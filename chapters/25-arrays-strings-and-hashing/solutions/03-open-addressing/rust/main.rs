// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
use std::fmt::Write as _;
use std::io::{self, Read, Write};
use std::process::ExitCode;

const FIRST_CAPACITY: usize = 8;
const EXPECTED: &str = "expected set KEY VALUE, get KEY, del KEY, stats, or dump";

#[derive(Clone, Default)]
enum Slot {
    #[default]
    Empty,
    Full(String, String), // a key and its value
    Tombstone,            // what a deleted key leaves in its slot
}

/// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. wrapping_mul wraps
/// around at 2^32, where * would panic in a debug build.
fn fnv1a(key: &str) -> u32 {
    key.bytes()
        .fold(2166136261, |h, b| (h ^ b as u32).wrapping_mul(16777619))
}

struct Table {
    slots: Vec<Slot>,
    size: usize, // how many keys are set
    tombstones: usize,
}

impl Table {
    fn new() -> Self {
        Table {
            slots: vec![Slot::Empty; FIRST_CAPACITY],
            size: 0,
            tombstones: 0,
        }
    }

    /// The slot to look in first. The capacity is a power of two, so the hash's low
    /// bits pick it.
    fn start(&self, key: &str) -> usize {
        fnv1a(key) as usize & (self.slots.len() - 1)
    }

    /// Looks at the slots from the key's start, one after another, around to slot 0
    /// after the last, until the key or an empty slot. Returns where it stopped, and
    /// the first tombstone on the way, if there was one.
    fn find(&self, key: &str) -> (usize, Option<usize>) {
        let mask = self.slots.len() - 1;
        let (mut s, mut first) = (self.start(key), None);
        loop {
            match &self.slots[s] {
                Slot::Empty => break,
                Slot::Tombstone => {
                    first = first.or(Some(s));
                }
                Slot::Full(k, _) if k == key => break,
                Slot::Full(..) => {}
            }
            s = (s + 1) & mask;
        }
        (s, first)
    }

    fn get(&self, key: &str) -> Option<&str> {
        match &self.slots[self.find(key).0] {
            Slot::Full(_, value) => Some(value),
            _ => None,
        }
    }

    fn set(&mut self, key: &str, value: &str) {
        let (s, first) = self.find(key);
        if let Slot::Full(_, v) = &mut self.slots[s] {
            // The key is set: change its value where it is.
            *v = value.to_string();
            return;
        }
        let entry = Slot::Full(key.to_string(), value.to_string());
        self.size += 1;
        if let Some(t) = first {
            // Take the first tombstone on the way.
            self.slots[t] = entry;
            self.tombstones -= 1;
            return;
        }
        self.slots[s] = entry;
        // Tombstones count: a table full of them has no empty slot to stop a search.
        let capacity = self.slots.len();
        if (self.size + self.tombstones) * 4 > capacity * 3 {
            let doubled = self.size * 2 > capacity;
            self.rebuild(if doubled { capacity * 2 } else { capacity });
        }
    }

    /// Puts every key in a new array of slots, in the order of the old slots, and
    /// leaves the tombstones behind.
    fn rebuild(&mut self, capacity: usize) {
        let old = std::mem::replace(&mut self.slots, vec![Slot::Empty; capacity]);
        self.tombstones = 0;
        for slot in old {
            if let Slot::Full(key, _) = &slot {
                let mut s = self.start(key);
                while !matches!(self.slots[s], Slot::Empty) {
                    s = (s + 1) & (capacity - 1);
                }
                self.slots[s] = slot;
            }
        }
    }

    fn remove(&mut self, key: &str) -> bool {
        let (s, _) = self.find(key);
        if !matches!(self.slots[s], Slot::Full(..)) {
            return false;
        }
        self.slots[s] = Slot::Tombstone; // an empty slot would cut off the keys after it
        self.size -= 1;
        self.tombstones += 1;
        true
    }

    /// How many slots a get looks at for the key furthest from its start.
    fn longest_probe(&self) -> usize {
        let mask = self.slots.len() - 1;
        let probe = |(s, slot): (usize, &Slot)| match slot {
            Slot::Full(key, _) => Some((s.wrapping_sub(self.start(key)) & mask) + 1),
            _ => None,
        };
        self.slots
            .iter()
            .enumerate()
            .filter_map(probe)
            .max()
            .unwrap_or(0)
    }
}

fn main() -> ExitCode {
    let mut bytes = Vec::new();
    if io::stdin().read_to_end(&mut bytes).is_err() {
        eprintln!("table: can't read the input");
        return ExitCode::FAILURE;
    }
    let Ok(input) = String::from_utf8(bytes) else {
        eprintln!("table: the input isn't valid UTF-8");
        return ExitCode::FAILURE;
    };
    let mut table = Table::new();
    let mut out = String::new();
    let mut status = ExitCode::SUCCESS;
    // split_terminator leaves out the empty piece after a final \n.
    for (i, line) in input.split_terminator('\n').enumerate() {
        let line = line.strip_suffix('\r').unwrap_or(line);
        let words: Vec<&str> = line.split([' ', '\t']).filter(|w| !w.is_empty()).collect();
        match words[..] {
            [] => {} // a blank line
            ["set", key, value] => table.set(key, value),
            ["get", key] => match table.get(key) {
                Some(value) => writeln!(out, "{key} = {value}").unwrap(),
                None => writeln!(out, "{key} is not set").unwrap(),
            },
            ["del", key] => {
                if !table.remove(key) {
                    writeln!(out, "{key} is not set").unwrap();
                }
            }
            ["stats"] => writeln!(
                out,
                "size {}, capacity {}, tombstones {}, longest probe {}",
                table.size,
                table.slots.len(),
                table.tombstones,
                table.longest_probe()
            )
            .unwrap(),
            ["dump"] => {
                for (s, slot) in table.slots.iter().enumerate() {
                    match slot {
                        Slot::Full(key, value) => writeln!(out, "{s}: {key} = {value}"),
                        Slot::Tombstone => writeln!(out, "{s}: (tombstone)"),
                        Slot::Empty => Ok(()),
                    }
                    .unwrap();
                }
            }
            _ => {
                eprintln!("table: line {}: {EXPECTED}", i + 1);
                status = ExitCode::FAILURE;
            }
        }
    }
    io::stdout().write_all(out.as_bytes()).unwrap();
    status
}
