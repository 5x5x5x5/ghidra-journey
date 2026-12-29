//! courier.rs — Module R5: Rust practice sample
//!
//! STOP: this file is the answer key. Work on the stripped binary first.
//!
//! A harmless stand-in for a small Rust backdoor. It never uses the network,
//! never starts another program, and never writes a file. The host name is
//! under example.com, which is reserved for documentation.
//!
//! What it exercises:
//!   - Finding main, and telling the author's code from the library (R1, R5)
//!   - Source paths that lie: the Makefile disguises this file as a part of
//!     the standard library
//!   - An encoded configuration, split into strings at runtime (R2)
//!   - Result and Option in every signature (R3)
//!   - Commands behind trait objects, one vtable for each (R4)
//!   - A bug that Rust turns into a clean crash, not into a takeover

use std::{env, fs, process};

const CONFIG_SEED: u8 = 0x5D;
const CONFIG_STEP: u8 = 0x1F;

/// "host|port|tag|seconds", encoded with a key that changes at every byte
static CONFIG: [u8; 35] = [
    0x2f, 0x19, 0xf7, 0xdb, 0xa0, 0xd6, 0x72, 0x4e, 0x34, 0x19, 0xe3, 0xde,
    0xb4, 0xde, 0x6c, 0x41, 0x20, 0x10, 0xb2, 0x9e, 0xfd, 0xdb, 0x7b, 0x48,
    0x2c, 0x03, 0xeb, 0xd6, 0xec, 0x8f, 0x88, 0x72, 0x41, 0x68, 0x4e,
];

/// Encoded the same way, but the seed comes from the tag
static PRIZE: [u8; 31] = [
    0x1c, 0x35, 0xd9, 0xf0, 0xad, 0x81, 0x7c, 0x56, 0x0d, 0x07, 0xe4, 0xce,
    0xac, 0x81, 0x69, 0x74, 0x21, 0x07, 0xe7, 0xd0, 0xb5, 0xba, 0x70, 0x4b,
    0x27, 0x3e, 0xf4, 0xe6, 0xce, 0xb8, 0x81,
];

struct Config {
    host: String,
    port: u16,
    tag: String,
    every: u32,
}

enum Fault {
    TooShort(usize),
    NotAParcel,
    Version(u8),
    Checksum { stored: u32, computed: u32 },
    UnknownOrder(u8),
    BadPayload(&'static str),
}

struct State {
    config: Config,
    orders_done: u32,
}

/// Every order implements this. The program only ever sees Box<dyn Order>.
trait Order {
    fn label(&self) -> &'static str;
    fn run(&self, state: &mut State) -> Result<(), Fault>;
}

struct Status;
struct Say {
    text: String,
}
struct Every {
    seconds: u16,
}
struct Unlock {
    word: Vec<u8>,
}

impl Order for Status {
    fn label(&self) -> &'static str {
        "status"
    }
    fn run(&self, state: &mut State) -> Result<(), Fault> {
        let c = &state.config;
        println!("{}:{} every {}s [{}]", c.host, c.port, c.every, c.tag);
        Ok(())
    }
}

impl Order for Say {
    fn label(&self) -> &'static str {
        "say"
    }
    fn run(&self, _state: &mut State) -> Result<(), Fault> {
        println!("{}", self.text);
        Ok(())
    }
}

impl Order for Every {
    fn label(&self) -> &'static str {
        "every"
    }
    fn run(&self, state: &mut State) -> Result<(), Fault> {
        if self.seconds < 5 {
            return Err(Fault::BadPayload("interval below 5"));
        }
        state.config.every = u32::from(self.seconds);
        println!("interval is now {}s", state.config.every);
        Ok(())
    }
}

impl Order for Unlock {
    fn label(&self) -> &'static str {
        "unlock"
    }
    fn run(&self, state: &mut State) -> Result<(), Fault> {
        if self.word != state.config.tag.as_bytes() {
            return Err(Fault::BadPayload("wrong word"));
        }
        let prize = reveal(&PRIZE, fnv1a(&self.word) as u8);
        println!("{}", String::from_utf8_lossy(&prize));
        Ok(())
    }
}

#[inline(never)]
fn reveal(data: &[u8], seed: u8) -> Vec<u8> {
    let mut key = seed;
    let mut out = Vec::with_capacity(data.len());
    for &b in data {
        out.push(b ^ key);
        key = key.wrapping_add(CONFIG_STEP);
    }
    out
}

#[inline(never)]
fn fnv1a(data: &[u8]) -> u32 {
    data.iter().fold(0x811C_9DC5, |hash, &b| (hash ^ u32::from(b)).wrapping_mul(0x0100_0193))
}

/// Adler-32, the checksum from zlib. Its constant is 65521, or 0xFFF1.
#[inline(never)]
fn adler32(data: &[u8]) -> u32 {
    let (mut a, mut b) = (1u32, 0u32);
    for &byte in data {
        a = (a + u32::from(byte)) % 65521;
        b = (b + a) % 65521;
    }
    b << 16 | a
}

#[inline(never)]
fn load_config() -> Option<Config> {
    let text = String::from_utf8(reveal(&CONFIG, CONFIG_SEED)).ok()?;
    let mut fields = text.split('|');
    Some(Config {
        host: fields.next()?.to_string(),
        port: fields.next()?.parse().ok()?,
        tag: fields.next()?.to_string(),
        every: fields.next()?.parse().ok()?,
    })
}

#[inline(never)]
fn make_order(kind: u8, payload: &[u8]) -> Result<Box<dyn Order>, Fault> {
    match kind {
        0x51 => Ok(Box::new(Status)),
        0x52 => Ok(Box::new(Say { text: String::from_utf8_lossy(payload).into_owned() })),
        0x53 => {
            let bytes = payload.first_chunk().ok_or(Fault::BadPayload("need 2 bytes"))?;
            Ok(Box::new(Every { seconds: u16::from_le_bytes(*bytes) }))
        }
        0x54 => Ok(Box::new(Unlock { word: payload.to_vec() })),
        other => Err(Fault::UnknownOrder(other)),
    }
}

/// Header: "PRCL", version, number of orders. Then the orders: kind, length
/// (2 bytes, little-endian), payload. The last 4 bytes are the checksum.
#[inline(never)]
fn open_parcel(data: &[u8]) -> Result<Vec<Box<dyn Order>>, Fault> {
    if data.len() < 10 {
        return Err(Fault::TooShort(data.len()));
    }
    let (body, tail) = data.split_at(data.len() - 4);
    if !body.starts_with(b"PRCL") {
        return Err(Fault::NotAParcel);
    }
    if body[4] != 3 {
        return Err(Fault::Version(body[4]));
    }
    let stored = u32::from_le_bytes([tail[0], tail[1], tail[2], tail[3]]);
    let computed = adler32(body);
    if stored != computed {
        return Err(Fault::Checksum { stored, computed });
    }

    let mut orders = Vec::new();
    let mut rest = &body[6..];
    for _ in 0..body[5] {
        let length = usize::from(u16::from_le_bytes([rest[1], rest[2]]));
        // BUG: the length comes from the file, and nothing compares it with
        // the data that is left. In C, this would read past the buffer. Rust
        // checks the slice and stops the program.
        let payload = &rest[3..3 + length];
        orders.push(make_order(rest[0], payload)?);
        rest = &rest[3 + length..];
    }
    Ok(orders)
}

#[inline(never)]
fn explain(fault: &Fault) {
    match fault {
        Fault::TooShort(n) => println!("parcel too short: {n} bytes"),
        Fault::NotAParcel => println!("not a parcel"),
        Fault::Version(v) => println!("unsupported version {v}"),
        Fault::Checksum { stored, computed } => {
            println!("checksum mismatch: {stored:08x}, expected {computed:08x}")
        }
        Fault::UnknownOrder(k) => println!("unknown order {k:#04x}"),
        Fault::BadPayload(why) => println!("order refused: {why}"),
    }
}

fn deliver(data: &[u8], state: &mut State) -> Result<(), Fault> {
    for order in open_parcel(data)? {
        println!("> {}", order.label());
        order.run(state)?;
        state.orders_done += 1;
    }
    Ok(())
}

fn main() {
    let file = env::args_os().nth(1).and_then(|path| fs::read(path).ok());
    let (Some(data), Some(config)) = (file, load_config()) else {
        println!("nothing to deliver");
        process::exit(1);
    };
    let mut state = State { config, orders_done: 0 };
    let result = deliver(&data, &mut state);
    if let Err(fault) = &result {
        explain(fault);
    }
    println!("{} order(s) done", state.orders_done);
    process::exit(if result.is_ok() { 0 } else { 2 });
}
