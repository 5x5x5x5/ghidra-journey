# Ghidra Journey

A self-paced guide to Ghidra and binary reverse engineering on Linux x86-64. It's for people who know a little C and a little assembly, and it works up to analyzing real malware.

Sixteen modules on C programs, and a track of five more on Rust, each with a lesson and an exercise. Every question has an answer you can open when you're ready for it. You compile the exercise programs yourself, so in the early modules you can always check Ghidra's output against the source.

## Start Here

```bash
git clone https://github.com/5x5x5x5/ghidra-journey.git
cd ghidra-journey
```

Then read [Module 0: Setup & Orientation](modules/00-setup/README.md).

You need:
- **Ghidra 12.2** or later, with JDK 25. The lessons and scripts were checked against 12.2
- **GCC and make** on Linux x86-64. The assembly in the lessons comes from GCC 13.3
- **Python 3.9 or later**, from Module 9 on
- **GDB and strace**, for Module 14
- **Rust**, for Modules R1 to R5 only. `rustup` picks the right version by itself, and Module R1 shows you how to install it

## Modules

| | Module | You'll be able to |
|---|--------|-------------------|
| 0 | [Setup & Orientation](modules/00-setup/README.md) | Install Ghidra and open your first binary |
| 1 | [What Disassembly Is](modules/01-disassembly/README.md) | Explain what the compiler threw away and what Ghidra guesses |
| 2 | [Reconnaissance](modules/02-reconnaissance/README.md) | Size up a binary from the command line |
| 3 | [First Contact](modules/03-first-contact/README.md) | Move around the CodeBrowser without hunting for things |
| 4 | [Reading the Listing](modules/04-reading-the-listing/README.md) | Recognize common C constructs in x86-64 assembly |
| 5 | [Data Types & Structs](modules/05-data-types/README.md) | Rebuild a struct from memory offsets |
| 6 | [XREFs & Graphs](modules/06-xrefs-and-graphs/README.md) | Map a stripped program from its strings and references |
| 7 | [The Decompiler](modules/07-the-decompiler/README.md) | Turn raw decompiler output into readable code |
| 8 | [Compiler Fingerprints](modules/08-compiler-fingerprints/README.md) | Tell the compiler's work from the author's |
| 9 | [Scripting](modules/09-scripting/README.md) | Automate analysis in Java and Python |
| 10 | [Headless Mode](modules/10-headless/README.md) | Triage a folder of binaries with one command |
| 11 | [Diffing & Comparison](modules/11-diffing/README.md) | Find what changed between two versions |
| 12 | [Anti-RE](modules/12-anti-re/README.md) | Get past basic obfuscation and anti-debugging |
| 13 | [Recognizing Algorithms](modules/13-algorithms/README.md) | Spot CRC-32, RC4, Base64, and hashed names |
| 14 | [Dynamic Analysis](modules/14-dynamic-analysis/README.md) | Confirm in GDB what you read in Ghidra |
| 15 | [Capstone](modules/15-capstone/README.md) | Take apart a practice sample, then a real binary |

### The Rust Track

More and more malware is written in Rust, and its binaries look nothing like C at first. These modules build on Module 9. You don't need to know the language.

| | Module | You'll be able to |
|---|--------|-------------------|
| R1 | [The Rust Runtime](modules/R1-rust-runtime/README.md) | Find the author's code among 500 functions |
| R2 | [Strings & Slices](modules/R2-strings-and-slices/README.md) | Read text that has no end marker |
| R3 | [Enums & Errors](modules/R3-enums-and-errors/README.md) | Decode `Option`, `Result`, and `match` |
| R4 | [Traits & Generics](modules/R4-traits-and-generics/README.md) | Resolve calls that go through a vtable |
| R5 | [Rust Capstone](modules/R5-rust-capstone/README.md) | Name the standard library, and take apart a practice sample |

[PLAN.md](PLAN.md) has the full curriculum and the reasoning behind it.

## Reading It as a Website

```bash
python3 -m http.server 8000
```

Run that from the top-level directory and open <http://localhost:8000/site/>.
