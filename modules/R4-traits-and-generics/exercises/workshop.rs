//! workshop.rs — Module R4: Traits, Generics, Closures, and Iterators
//!
//! What this program teaches in a disassembler:
//!   - Box<dyn Trait> is a data pointer plus a vtable pointer. The vtable
//!     starts with drop, size, and alignment, and the methods follow.
//!   - A generic function is compiled once for every type it's used with.
//!   - A closure is a struct with the captured values plus a function.
//!   - Iterator chains turn into loops, often with vector instructions.

use std::env;

pub trait Tool {
    fn name(&self) -> &str;
    fn apply(&self, value: i64) -> i64;
    /// A method with a default body. Only one tool overrides it.
    fn cost(&self) -> u32 {
        1
    }
}

pub struct Hammer {
    pub factor: i64,
}

pub struct Saw {
    pub cut: i64,
    pub minimum: i64,
}

/// Owns heap memory, so it needs a drop function. The others don't.
pub struct Sticker {
    pub label: String,
}

impl Tool for Hammer {
    fn name(&self) -> &str {
        "hammer"
    }
    fn apply(&self, value: i64) -> i64 {
        value * self.factor
    }
}

impl Tool for Saw {
    fn name(&self) -> &str {
        "saw"
    }
    fn apply(&self, value: i64) -> i64 {
        (value - self.cut).max(self.minimum)
    }
    fn cost(&self) -> u32 {
        3
    }
}

impl Tool for Sticker {
    fn name(&self) -> &str {
        &self.label
    }
    fn apply(&self, value: i64) -> i64 {
        value ^ self.label.len() as i64
    }
}

/// Dynamic dispatch: one copy of the code, calls through the vtable.
#[inline(never)]
fn run_all(tools: &[Box<dyn Tool>], start: i64) -> (i64, u32) {
    let mut value = start;
    let mut cost = 0;
    for tool in tools {
        value = tool.apply(value);
        cost += tool.cost();
        println!("{:>8}: {}", tool.name(), value);
    }
    (value, cost)
}

/// Static dispatch: the compiler makes one copy for each T.
#[inline(never)]
fn largest<T: PartialOrd + Copy>(items: &[T]) -> Option<T> {
    let mut best = *items.first()?;
    for &item in items {
        if item > best {
            best = item;
        }
    }
    Some(best)
}

/// A closure with two captured values, called through a vtable.
#[inline(never)]
fn make_scaler(scale: i64, offset: i64) -> Box<dyn Fn(i64) -> i64> {
    Box::new(move |x| x * scale + offset)
}

/// Four steps in the source, one loop in the binary.
#[inline(never)]
fn sum_of_even_squares(values: &[i32]) -> i32 {
    values
        .iter()
        .filter(|&&v| v % 2 == 0)
        .map(|&v| v.wrapping_mul(v))
        .fold(0, i32::wrapping_add)
}

/// This is where each object meets its vtable. After this function, nothing
/// in the code says which type is behind a Box<dyn Tool>.
#[inline(never)]
fn toolbox() -> Vec<Box<dyn Tool>> {
    vec![
        Box::new(Hammer { factor: 3 }),
        Box::new(Saw { cut: 4, minimum: 1 }),
        Box::new(Sticker { label: String::from("sticker") }),
    ]
}

fn main() {
    let start: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(10);

    let tools = toolbox();
    let (value, cost) = run_all(&tools, start);
    println!("result {value}, cost {cost}");

    let numbers: Vec<i32> = (1..=start.clamp(0, 1000) as i32).collect();
    let halves: Vec<f64> = numbers.iter().map(|&n| n as f64 / 2.0).collect();
    let letters: Vec<u8> = env::args().skip(1).flat_map(|a| a.into_bytes()).collect();
    println!("largest: {:?} {:?} {:?}", largest(&numbers), largest(&halves), largest(&letters));

    let scaler = make_scaler(start, i64::from(cost));
    println!("scaled: {}", scaler(value));
    println!("even squares: {}", sum_of_even_squares(&numbers));
}
