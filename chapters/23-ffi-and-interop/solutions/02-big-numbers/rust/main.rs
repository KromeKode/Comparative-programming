use std::ffi::{CStr, c_int};
use std::io::{self, BufRead, Write};
use std::process::ExitCode;
use std::ptr::NonNull;

mod ffi {
    use std::ffi::{c_char, c_int};

    #[repr(C)]
    pub struct Big {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    pub const BIG_OK: c_int = 0;
    pub const BIG_SYNTAX: c_int = 1;

    #[link(name = "big")]
    unsafe extern "C" {
        pub fn big_parse(
            text: *const c_char,
            length: usize,
            result: *mut *mut Big,
            error_offset: *mut usize,
        ) -> c_int;
        pub fn big_from_u64(value: u64) -> *mut Big;
        pub fn big_add(a: *const Big, b: *const Big) -> *mut Big;
        pub fn big_mul(a: *const Big, b: *const Big) -> *mut Big;
        pub fn big_to_string(big: *const Big) -> *mut c_char;
        pub fn big_free_string(text: *mut c_char);
        pub fn big_free(big: *mut Big);
        pub fn big_live() -> usize;
        pub fn big_error(code: c_int) -> *const c_char;
    }
}

// Owns a Big, and frees it when dropped. Number has no Clone, so each Big is freed once.
struct Number(NonNull<ffi::Big>);

impl Number {
    fn own(big: *mut ffi::Big) -> Number {
        Number(NonNull::new(big).expect("bigsum: out of memory"))
    }

    fn from_u64(value: u64) -> Number {
        // SAFETY: big_from_u64 has no preconditions.
        Number::own(unsafe { ffi::big_from_u64(value) })
    }

    // Err holds the offset of the first byte that isn't a digit.
    fn parse(text: &[u8]) -> Result<Number, usize> {
        let mut big = std::ptr::null_mut();
        let mut offset = 0;
        // SAFETY: text is text.len() bytes, and big and offset are valid to write.
        let code =
            unsafe { ffi::big_parse(text.as_ptr().cast(), text.len(), &mut big, &mut offset) };
        match code {
            ffi::BIG_OK => Ok(Number::own(big)),
            ffi::BIG_SYNTAX => Err(offset),
            _ => panic!("bigsum: out of memory"),
        }
    }

    fn add(&self, other: &Number) -> Number {
        // SAFETY: both are valid Bigs, which big_add only reads.
        Number::own(unsafe { ffi::big_add(self.0.as_ptr(), other.0.as_ptr()) })
    }

    fn mul(&self, other: &Number) -> Number {
        // SAFETY: as in add.
        Number::own(unsafe { ffi::big_mul(self.0.as_ptr(), other.0.as_ptr()) })
    }
}

impl std::fmt::Display for Number {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        // SAFETY: big_to_string returns a C string of ASCII digits, which is the
        // caller's, and is freed here, after it's been written.
        unsafe {
            let text = ffi::big_to_string(self.0.as_ptr());
            assert!(!text.is_null(), "bigsum: out of memory");
            let result = f.write_str(CStr::from_ptr(text).to_str().unwrap_or("?"));
            ffi::big_free_string(text);
            result
        }
    }
}

impl Drop for Number {
    fn drop(&mut self) {
        // SAFETY: the Big is ours, and nothing uses it after this.
        unsafe { ffi::big_free(self.0.as_ptr()) }
    }
}

fn error_message(code: c_int) -> &'static str {
    // SAFETY: big_error returns a static C string.
    let message: &'static CStr = unsafe { CStr::from_ptr(ffi::big_error(code)) };
    message.to_str().unwrap_or("error")
}

fn main() -> ExitCode {
    let mut status = ExitCode::SUCCESS;
    let mut out = io::stdout().lock();
    {
        let mut sum = Number::from_u64(0);
        let mut product = Number::from_u64(1);
        for (number, line) in io::stdin().lock().split(b'\n').enumerate() {
            let mut line = line.expect("bigsum: can't read stdin");
            if line.last() == Some(&b'\r') {
                line.pop();
            }
            if line.is_empty() {
                continue;
            }
            match Number::parse(&line) {
                // Assigning drops the old value, which frees its Big.
                Ok(value) => {
                    sum = sum.add(&value);
                    product = product.mul(&value);
                }
                Err(offset) => {
                    let message = error_message(ffi::BIG_SYNTAX);
                    eprintln!(
                        "bigsum: line {}, column {}: {message}",
                        number + 1,
                        offset + 1
                    );
                    status = ExitCode::FAILURE;
                }
            }
        }
        writeln!(out, "sum: {sum}").unwrap();
        writeln!(out, "product: {product}").unwrap();
    } // sum and product are dropped here, at the end of their block
    // SAFETY: big_live has no preconditions.
    writeln!(out, "live: {}", unsafe { ffi::big_live() }).unwrap();
    status
}
