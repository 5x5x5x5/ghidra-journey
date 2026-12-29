//! telegram.rs — Module R3: Enums, Option, and Result
//!
//! What this program teaches in a disassembler:
//!   - An enum with data is a tag plus a union. The tag tells you which
//!     fields are valid.
//!   - Result and Option are ordinary enums. The compiler hides the tag in
//!     an impossible value whenever it can.
//!   - The ? operator is a comparison and an early return.
//!   - Rust reorders struct fields, so offsets don't follow the source.
//!
//! Input is a message in hex. Byte 0 is the kind, the rest depends on it.

use std::env;

#[derive(Debug)]
pub enum Message {
    Ping,
    Move { x: i16, y: i16 },
    Text(String),
    Alarm { code: u32, urgent: bool },
}

#[derive(Debug)]
pub enum ParseError {
    Empty,
    OddLength(usize),
    BadDigit(u8),
    TooShort { need: usize, got: usize },
    UnknownKind(u8),
    NotText,
}

/// Declared from small to large. The compiler sorts the fields differently.
pub struct Stats {
    urgent: bool,
    parsed: u16,
    bytes: u64,
    last_kind: u8,
    checksum: u32,
}

/// Option<u8>: no spare value in a u8, so the tag is a separate register.
#[inline(never)]
fn hex_digit(c: u8) -> Option<u8> {
    match c {
        b'0'..=b'9' => Some(c - b'0'),
        b'a'..=b'f' => Some(c - b'a' + 10),
        b'A'..=b'F' => Some(c - b'A' + 10),
        _ => None,
    }
}

/// Result<Vec<u8>, ParseError>: returned through a hidden pointer.
#[inline(never)]
fn unhex(text: &str) -> Result<Vec<u8>, ParseError> {
    let raw = text.as_bytes();
    if raw.is_empty() {
        return Err(ParseError::Empty);
    }
    if raw.len() % 2 != 0 {
        return Err(ParseError::OddLength(raw.len()));
    }
    let mut out = Vec::with_capacity(raw.len() / 2);
    for pair in raw.chunks_exact(2) {
        let high = hex_digit(pair[0]).ok_or(ParseError::BadDigit(pair[0]))?;
        let low = hex_digit(pair[1]).ok_or(ParseError::BadDigit(pair[1]))?;
        out.push(high << 4 | low);
    }
    Ok(out)
}

/// Option<&str>: a reference is never null, so a null pointer means None.
#[inline(never)]
fn kind_name(kind: u8) -> Option<&'static str> {
    match kind {
        0x01 => Some("ping"),
        0x02 => Some("move"),
        0x03 => Some("text"),
        0x07 => Some("alarm"),
        _ => None,
    }
}

/// Result<Message, ParseError>: also returned through a hidden pointer. Look
/// for the two levels of tags, one for the Result and one for its contents.
#[inline(never)]
fn parse(data: &[u8]) -> Result<Message, ParseError> {
    let short = |need| ParseError::TooShort { need, got: data.len() - 1 };
    match data[0] {
        0x01 => Ok(Message::Ping),
        0x02 => {
            let b = data[1..].first_chunk::<4>().ok_or(short(4))?;
            Ok(Message::Move {
                x: i16::from_le_bytes([b[0], b[1]]),
                y: i16::from_le_bytes([b[2], b[3]]),
            })
        }
        0x03 => {
            let text = String::from_utf8(data[1..].to_vec()).map_err(|_| ParseError::NotText)?;
            Ok(Message::Text(text))
        }
        0x07 => {
            let b = data[1..].first_chunk::<5>().ok_or(short(5))?;
            Ok(Message::Alarm {
                code: u32::from_le_bytes([b[0], b[1], b[2], b[3]]),
                urgent: b[4] != 0,
            })
        }
        kind => Err(ParseError::UnknownKind(kind)),
    }
}

/// A match over the enum. Release builds turn this into a jump table.
#[inline(never)]
fn describe(message: &Message) {
    match message {
        Message::Ping => println!("ping"),
        Message::Move { x, y } => println!("move to {x}, {y}"),
        Message::Text(text) => println!("text: {text}"),
        Message::Alarm { code, urgent: true } => println!("ALARM {code:#x}"),
        Message::Alarm { code, .. } => println!("alarm {code:#x}"),
    }
}

/// Uses every field of Stats, so you can work out the layout from here.
#[inline(never)]
fn update(stats: &mut Stats, data: &[u8], message: &Message) {
    stats.parsed += 1;
    stats.bytes += data.len() as u64;
    stats.last_kind = data[0];
    stats.urgent |= matches!(message, Message::Alarm { urgent: true, .. });
    for &b in data {
        stats.checksum = stats.checksum.rotate_left(5) ^ b as u32;
    }
}

/// Two ? operators, one after the other.
#[inline(never)]
fn handle(text: &str, stats: &mut Stats) -> Result<(), ParseError> {
    let data = unhex(text)?;
    let message = parse(&data)?;
    describe(&message);
    update(stats, &data, &message);
    Ok(())
}

fn main() {
    let mut stats = Stats { urgent: false, parsed: 0, bytes: 0, last_kind: 0, checksum: 0 };
    for text in env::args().skip(1) {
        if let Err(error) = handle(&text, &mut stats) {
            println!("rejected: {error:?}");
        }
    }
    println!(
        "{} parsed, {} bytes, last: {}, urgent: {}, checksum {:08x}",
        stats.parsed,
        stats.bytes,
        kind_name(stats.last_kind).unwrap_or("nothing"),
        stats.urgent,
        stats.checksum
    );
}
