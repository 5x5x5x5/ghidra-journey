//! phrasebook.rs — Module R2: Strings and Slices
//!
//! What this program teaches in a disassembler:
//!   - A &str is two values, a pointer and a length. There's no zero byte at
//!     the end, so neighboring strings run together in the binary.
//!   - Comparing with a short constant doesn't call a function. The compiler
//!     checks the length and compares the text as one or two integers.
//!   - A String is three values: capacity, pointer, and length.

use std::env;

/// `match` on a string: first the length, then the bytes.
#[inline(never)]
fn pick(command: &str) -> u32 {
    match command {
        "count" => 1,
        "shout" => 2,
        "middle" => 3,
        "transmit" => 4,
        "open sesame, please" => 5,
        _ => 0,
    }
}

/// Takes a &str (two registers) and returns a String (three values, written
/// to memory that the caller provides).
#[inline(never)]
fn shout(text: &str) -> String {
    let mut out = String::with_capacity(text.len() + 1);
    out.push_str(text);
    out.make_ascii_uppercase();
    out.push('!');
    out
}

/// Returns a &str that points into its argument. Nothing is copied, only the
/// pointer and the length change. Slicing checks both ends and can panic.
#[inline(never)]
fn middle(text: &str) -> &str {
    let quarter = text.len() / 4;
    &text[quarter..text.len() - quarter]
}

#[inline(never)]
fn count_words(text: &str) -> usize {
    let mut words = 0;
    let mut inside = false;
    for b in text.bytes() {
        if b == b' ' {
            inside = false;
        } else if !inside {
            inside = true;
            words += 1;
        }
    }
    words
}

/// Three constants that end up side by side in the binary.
#[inline(never)]
fn motto(day: usize) -> &'static str {
    const MOTTOS: [&str; 3] = [
        "measure twice, cut once",
        "slow is smooth",
        "read the bytes",
    ];
    MOTTOS[day % MOTTOS.len()]
}

fn main() {
    let mut args = env::args().skip(1);
    let command = args.next().unwrap_or_default();
    let text = args.next().unwrap_or_default();

    match pick(&command) {
        1 => println!("words: {}", count_words(&text)),
        2 => println!("{}", shout(&text)),
        3 => println!("middle: {}", middle(&text)),
        4 => println!("{} bytes ready, nowhere to send them", text.len()),
        5 => println!("the cave says: {}", motto(text.len())),
        _ => println!("usage: phrasebook <command> <text>"),
    }
}
