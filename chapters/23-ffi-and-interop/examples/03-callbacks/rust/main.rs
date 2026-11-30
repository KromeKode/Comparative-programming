// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
use std::collections::HashMap;
use std::ffi::{CStr, c_char, c_int, c_void};
use std::io::{self, Read, Write};
use std::process::ExitCode;

mod ffi {
    use std::ffi::{c_char, c_int, c_void};

    #[repr(C)]
    pub struct TemplateOutput {
        _private: [u8; 0],
        _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,
    }

    // A pointer to a C function. Option, since C may pass NULL, which Rust's fn types
    // can't be: Rust lays out None as NULL.
    pub type TemplateLookup = Option<
        unsafe extern "C" fn(*mut c_void, *const c_char, usize, *mut TemplateOutput) -> c_int,
    >;

    #[repr(C)]
    #[derive(Default)]
    pub struct TemplateError {
        pub code: c_int,
        pub line: u32,
        pub column: u32,
    }

    pub const TEMPLATE_LOOKUP_FAILED: c_int = 3;

    #[link(name = "template")]
    unsafe extern "C" {
        pub fn template_write(out: *mut TemplateOutput, text: *const c_char, length: usize);
        pub fn template_render(
            text: *const c_char,
            length: usize,
            lookup: TemplateLookup,
            context: *mut c_void,
            result_length: *mut usize,
            error: *mut TemplateError,
        ) -> *mut c_char;
        pub fn template_free(result: *mut c_char);
        pub fn template_error(code: c_int) -> *const c_char;
    }
}

// What the callback needs: the values, and room to say which name had no value.
struct Context<'a> {
    values: &'a HashMap<&'a [u8], &'a [u8]>,
    missing: Vec<u8>,
}

// The callback, extern "C" so that C can call it, which gets the Context back from the
// void * that render passed. A panic that reaches C's frames aborts the program, so the
// code here doesn't panic: it returns 1 to stop instead.
unsafe extern "C" fn lookup(
    context: *mut c_void,
    name: *const c_char,
    name_length: usize,
    out: *mut ffi::TemplateOutput,
) -> c_int {
    // SAFETY: context is the &mut Context that render passed, which outlives the call,
    // and name points at name_length bytes.
    let (context, name) = unsafe {
        (
            &mut *context.cast::<Context>(),
            std::slice::from_raw_parts(name.cast(), name_length),
        )
    };
    match context.values.get(name) {
        Some(value) => {
            // SAFETY: out is valid during the call, and value is value.len() bytes.
            unsafe { ffi::template_write(out, value.as_ptr().cast(), value.len()) };
            0
        }
        None => {
            context.missing = name.to_vec();
            1
        }
    }
}

enum RenderError {
    Lookup {
        line: u32,
        column: u32,
        name: Vec<u8>,
    },
    Other {
        line: u32,
        column: u32,
        message: &'static str,
    },
}

fn render(text: &[u8], values: &HashMap<&[u8], &[u8]>) -> Result<Vec<u8>, RenderError> {
    let mut context = Context {
        values,
        missing: Vec::new(),
    };
    let mut length = 0;
    let mut error = ffi::TemplateError::default();
    // SAFETY: text is text.len() bytes, context lives until after the call, and lookup
    // has the type that template.h says.
    let result = unsafe {
        ffi::template_render(
            text.as_ptr().cast(),
            text.len(),
            Some(lookup),
            (&raw mut context).cast(),
            &mut length,
            &mut error,
        )
    };
    if result.is_null() {
        let (line, column) = (error.line, error.column);
        return Err(if error.code == ffi::TEMPLATE_LOOKUP_FAILED {
            RenderError::Lookup {
                line,
                column,
                name: context.missing,
            }
        } else {
            // SAFETY: template_error returns a static C string.
            let message = unsafe { CStr::from_ptr(ffi::template_error(error.code)) };
            RenderError::Other {
                line,
                column,
                message: message.to_str().unwrap_or("error"),
            }
        });
    }
    // Copied into a Vec, whose memory is Rust's, and the C string given back to C: Rust's
    // allocator and C's malloc are different, and each must free only its own.
    // SAFETY: result points at length bytes, and is freed once, here.
    unsafe {
        let rendered = std::slice::from_raw_parts(result.cast::<u8>(), length).to_vec();
        ffi::template_free(result);
        Ok(rendered)
    }
}

fn main() -> ExitCode {
    let mut input = Vec::new();
    io::stdin()
        .read_to_end(&mut input)
        .expect("render: can't read stdin");
    let mut values: HashMap<&[u8], &[u8]> = HashMap::new();
    let mut at = 0;
    let mut lines = 0; // the number of lines before the template
    let mut ok = true;
    while at < input.len() {
        let end = input[at..]
            .iter()
            .position(|&b| b == b'\n')
            .map_or(input.len(), |i| at + i);
        let mut line = &input[at..end];
        at = (end + 1).min(input.len());
        lines += 1;
        if let Some(rest) = line.strip_suffix(b"\r") {
            line = rest;
        }
        if line.is_empty() {
            break;
        }
        match line.iter().position(|&b| b == b'=') {
            // Later values win.
            Some(equals) => _ = values.insert(&line[..equals], &line[equals + 1..]),
            None => {
                eprintln!("render: line {lines}: expected name=value");
                ok = false;
            }
        }
    }
    if !ok {
        return ExitCode::FAILURE;
    }
    match render(&input[at..], &values) {
        Ok(result) => {
            io::stdout()
                .write_all(&result)
                .expect("render: can't write stdout");
            ExitCode::SUCCESS
        }
        Err(RenderError::Lookup { line, column, name }) => {
            let name = String::from_utf8_lossy(&name);
            eprintln!(
                "render: line {}, column {column}: no value for \"{name}\"",
                lines + line
            );
            ExitCode::FAILURE
        }
        Err(RenderError::Other {
            line,
            column,
            message,
        }) => {
            eprintln!("render: line {}, column {column}: {message}", lines + line);
            ExitCode::FAILURE
        }
    }
}
