//! ledger.rs — Module R1: What Rust Adds to a Binary
//!
//! What this program teaches in a disassembler:
//!   - A few lines of Rust come with hundreds of library functions.
//!   - The C-style `main` is only a stub. It hands the real main to the
//!     Rust runtime as a function pointer.
//!   - Every operation that can panic leaves the source file name, the line,
//!     and the column in the binary, even after stripping.
//!
//! The functions are marked #[inline(never)] so that you can find each of
//! them. Without that, the optimizer would merge most of them into main.
//! Real programs don't do you that favor.

use std::env;

/// `expect` stores its message and the source location in the binary.
#[inline(never)]
fn parse_entry(text: &str) -> i64 {
    text.parse::<i64>().expect("entry is not a whole number")
}

/// A plain loop. It can't panic with these flags, because release builds
/// don't check additions for overflow. So it leaves no source location.
#[inline(never)]
fn balance(entries: &[i64]) -> i64 {
    let mut total = 0;
    for entry in entries {
        total += entry;
    }
    total
}

/// `entries[0]` needs a bounds check, because the slice may be empty.
#[inline(never)]
fn largest(entries: &[i64]) -> i64 {
    let mut best = entries[0];
    for &entry in entries {
        if entry > best {
            best = entry;
        }
    }
    best
}

/// Integer division checks for zero, and that check can panic too.
#[inline(never)]
fn average(entries: &[i64]) -> i64 {
    balance(entries) / entries.len() as i64
}

#[inline(never)]
fn report(entries: &[i64]) {
    println!("entries: {}", entries.len());
    println!("largest: {}", largest(entries));
    println!("average: {}", average(entries));
    println!("balance: {}", balance(entries));
}

fn main() {
    let mut entries = Vec::new();
    for argument in env::args().skip(1) {
        entries.push(parse_entry(&argument));
    }
    report(&entries);
}
