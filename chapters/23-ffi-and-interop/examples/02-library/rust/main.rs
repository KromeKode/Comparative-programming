// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
use std::ffi::{CStr, c_int};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;
use std::ptr::NonNull;

// The declarations from tally.h, by hand. A tool, bindgen, can write them from the
// header, which is what crates that wrap a C library, the -sys crates, usually do.
mod ffi {
    use std::ffi::{c_char, c_int};

    // An opaque type: Rust code can hold a *mut Tally, but can't make one or see inside.
    // The marker keeps it from being Send, Sync, or Unpin, which Rust can't know it is.
    #[repr(C)]
    pub struct Tally {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    // repr(C) lays the fields out as C does, with C's padding: 4 bytes after length, so
    // that count starts at a multiple of 8.
    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct TallyEntry {
        pub word: *const c_char,
        pub length: u32,
        pub count: u64,
    }

    pub const TALLY_OK: c_int = 0;
    pub const TALLY_NO_MEMORY: c_int = 2;

    // The linker finds libtally.so with -ltally, which this asks for, on the path that
    // LIBRARY_PATH adds to.
    #[link(name = "tally")]
    unsafe extern "C" {
        pub fn tally_new() -> *mut Tally;
        pub fn tally_free(tally: *mut Tally);
        pub fn tally_add(
            tally: *mut Tally,
            text: *const c_char,
            length: usize,
            error_offset: *mut usize,
        ) -> c_int;
        pub fn tally_total(tally: *const Tally) -> u64;
        pub fn tally_distinct(tally: *const Tally) -> usize;
        pub fn tally_top(tally: *const Tally, entries: *mut TallyEntry, capacity: usize) -> usize;
        pub fn tally_error(code: c_int) -> *const c_char;
    }
}

// A safe wrapper, which owns the Tally and frees it when dropped. Code that uses it
// needs no unsafe: the unsafe is here, where it can be checked once.
struct WordCount {
    tally: NonNull<ffi::Tally>,
}

struct TallyError {
    message: &'static str,
    offset: usize,
}

impl WordCount {
    fn new() -> WordCount {
        // SAFETY: tally_new has no preconditions.
        let tally = NonNull::new(unsafe { ffi::tally_new() }).expect("tally: out of memory");
        WordCount { tally }
    }

    // &mut self, since tally_add changes the Tally: Rust then lets no one else use it.
    fn add(&mut self, text: &[u8]) -> Result<(), TallyError> {
        let mut offset = 0;
        // SAFETY: the pointer and length describe text, which C only reads.
        let code = unsafe {
            ffi::tally_add(
                self.tally.as_ptr(),
                text.as_ptr().cast(),
                text.len(),
                &mut offset,
            )
        };
        match code {
            ffi::TALLY_OK => Ok(()),
            ffi::TALLY_NO_MEMORY => panic!("tally: out of memory"),
            _ => Err(TallyError {
                message: error_message(code),
                offset,
            }),
        }
    }

    fn total(&self) -> u64 {
        // SAFETY: self.tally is a valid Tally until drop.
        unsafe { ffi::tally_total(self.tally.as_ptr()) }
    }

    fn distinct(&self) -> usize {
        // SAFETY: as in total.
        unsafe { ffi::tally_distinct(self.tally.as_ptr()) }
    }

    // The words borrow from self, which the lifetime says: the compiler won't let them
    // outlive the WordCount, whose drop frees them.
    fn top(&self, capacity: usize) -> Vec<(&str, u64)> {
        let mut entries = Vec::with_capacity(capacity);
        // SAFETY: entries has room for capacity entries, and tally_top writes n of them.
        unsafe {
            let n = ffi::tally_top(self.tally.as_ptr(), entries.as_mut_ptr(), capacity);
            entries.set_len(n);
        }
        entries
            .iter()
            .map(|entry: &ffi::TallyEntry| {
                // SAFETY: word points at length bytes of UTF-8, which tally checked.
                let word = unsafe {
                    let bytes =
                        std::slice::from_raw_parts(entry.word.cast(), entry.length as usize);
                    std::str::from_utf8_unchecked(bytes)
                };
                (word, entry.count)
            })
            .collect()
    }
}

impl Drop for WordCount {
    fn drop(&mut self) {
        // SAFETY: the Tally is ours, and nothing uses it after this.
        unsafe { ffi::tally_free(self.tally.as_ptr()) }
    }
}

fn error_message(code: c_int) -> &'static str {
    // SAFETY: tally_error returns a static C string, valid for the whole program.
    let message: &'static CStr = unsafe { CStr::from_ptr(ffi::tally_error(code)) };
    message.to_str().unwrap_or("unknown error")
}

fn main() -> ExitCode {
    let mut words = WordCount::new();
    let mut status = ExitCode::SUCCESS;
    // Lines as bytes, since tally checks the UTF-8 itself.
    for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
        let line = line.expect("tally: can't read stdin");
        if let Err(error) = words.add(&line) {
            eprintln!(
                "tally: line {}, byte {}: {}",
                number + 1,
                error.offset + 1,
                error.message
            );
            status = ExitCode::FAILURE;
        }
    }
    let mut out = io::stdout().lock();
    writeln!(
        out,
        "words: {}, different: {}",
        words.total(),
        words.distinct()
    )
    .unwrap();
    for (word, count) in words.top(10) {
        writeln!(out, "{count} {word}").unwrap();
    }
    status
}
