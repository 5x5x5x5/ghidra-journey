# Module R1: The Rust Runtime — Finding the Program in the Binary

## Why This Matters

More and more malware is written in Rust. The BlackCat ransomware was, Hive was rewritten in it, and KrustyLoader brought it to Linux servers. Attackers like it for ordinary reasons: it's fast, it runs everywhere, and it crashes less. There's a bonus for them, too. Many analysts open a Rust binary, see hundreds of functions that look nothing like C, and give up.

You don't have to. Rust compiles to the same x86-64 instructions as C, so everything you learned in Modules 0 to 9 still works. What's new is the packaging. A Rust binary carries its standard library inside, starts in an unusual way, and stores text differently. This track covers these differences one at a time, and this module starts with the most urgent question: which of these 500 functions did the author write?

## Before You Start

The five Rust modules build on Module 9. You don't need to know Rust. The programs are short, and the lessons explain the parts of the language that matter.

You do need the compiler. Install it with `rustup`, the official installer:

```bash
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
```

Open a new terminal, go to this repository, and check the version:

```bash
rustc --version
# rustc 1.100.1 (20ddd0171 2026-11-25)
```

The file `rust-toolchain.toml` in the repository asks for exactly this version, and `rustup` downloads it the first time. That matters more than it does for C. Rust makes no promises about how it lays out data in memory, and details change from one version to the next. If you use the `rustc` from your Linux distribution instead, the ideas are the same, but your addresses and some of the details will differ.

## One Small Program, 340 KB

Here's a C program that prints one line, next to this module's exercise. Both are stripped:

| Program | Size | Functions in Ghidra |
|---------|------|---------------------|
| C, one `puts` call | 14 KB | About 15 |
| `ledger`, 60 lines of Rust | 334 KB | About 500 |

A C program borrows `printf` and friends from `libc.so.6`, which is already on the system. Rust can't count on finding its standard library there, so the compiler copies the parts it needs into every program. You met this in Module 2: it's static linking. The binary still uses `libc.so.6` for the basics, so `ldd` calls it dynamically linked. Don't let that fool you.

How do you know it's Rust? Look for any of these:

```bash
readelf -p .comment ledger        # rustc version 1.100.1 (20ddd0171 2026-11-25)
strings ledger | grep '/rustc/'   # /rustc/20ddd01716a87c.../library/std/src/...
strings ledger | grep RUST_BACKTRACE
```

The long number after `/rustc/` is the commit of the Rust compiler. Every release has its own, so it tells you the exact version, even if somebody removed `.comment`. You'll need the version in Module R5.

## Where main Went

You know how to find `main` in a stripped C program: go to `entry`, and take the first argument of `__libc_start_main`. In Rust that gets you here:

```c
void FUN_001156b0(int param_1,undefined8 param_2)
{
  local_8 = FUN_001152dc;
  (*(code *)PTR_FUN_00153908)(&local_8,&DAT_00151b38,(long)param_1,param_2,0);
  return;
}
```

This isn't the author's `main`. The compiler wrote it. It takes the address of the real one, puts it in a local variable, and hands it to a library function called `lang_start_internal`. That one prepares the runtime, such as the handler for stack overflows, and then calls the real `main` through the pointer.

So there are two steps instead of one:

1. `entry` → first argument of `__libc_start_main` → the stub
2. The stub → the function address it stores → the real `main`

Nothing calls either of them directly, so Ghidra often shows both as `LAB_` instead of `FUN_`. Double-click the label, and press F to create the function.

The pattern is easy to spot once you've seen it: a tiny function that stores one code address and makes one call with five arguments, two of which are `argc` and `argv`. (`DAT_00151b38` is a vtable. They're the subject of Module R4.)

## Panics Tell You the Source File

When a Rust program hits a bug that it can detect, such as an array index out of range, it stops with a **panic**:

```
thread 'main' (29797) panicked at ledger.rs:36:20:
index out of bounds: the len is 0 but the index is 0
```

The program knows the file, the line, and the column. That's no debug information. The message has to work in a stripped release build as well, so the compiler stores the location as ordinary data, once for every place in the source that can panic:

```
Offset  Size  Meaning
0       8     pointer to the file name
8       8     length of the file name
16      4     line
20      4     column
```

The function that can panic passes the address of its location to the library. That gives you something C never does: a cross-reference from a stripped function to a line in the author's source code. You learn the names of the source files, which functions came from the same file, and in what order they stood.

There's a second kind of location in every binary: those of the standard library. Their paths start with `/rustc/<commit>/library/`, or with `/cargo/registry/` for the library's own dependencies. In real programs you'll also see paths like `/home/dave/.cargo/registry/src/.../reqwest-0.12.4/src/...`. Those name the packages that the author used, with version numbers, and sometimes the author's user name.

Not every function has a location. If nothing in it can fail, there's nothing to store.

## Yours or Theirs?

Panic locations only cover some functions. Here are two more clues to tell the author's code from the library's:

**Position.** The linker places the author's code at the front of `.text`, and the library's after it. In `ledger`, everything between `entry` and the stub at `001156b0` belongs to the program. The other 480 functions come later.

**The kind of call.** Compare these two:

```
CALL  0x00115535                 ; direct
CALL  qword ptr [0x00153960]     ; through a pointer
```

The library was compiled long before the program, and the program reaches it through a table of pointers. In the decompiler, such calls look like `(*(code *)PTR_FUN_00153960)()`. Direct calls stay within the code that was compiled together with the program.

"Compiled together with the program" isn't quite the same as "written by the author". Some library functions are templates, and the compiler creates them on demand, right next to the author's code. A growing list (`Vec::grow_one`) is the usual example. Module R4 explains where they come from.

Both clues depend on the compiler's settings. An author who turns on link-time optimization mixes everything together. Then you're left with the panic locations, and with the method from Module R5.

## When Functions Run Together

There's a catch when Ghidra meets a panic. The library functions that raise one never return, so the compiler puts nothing after the call. The next bytes belong to the next function. Ghidra doesn't know that at first. It assumes that every call comes back, reads on, and shows you two functions as one.

Two things help:

- **Analyze twice.** Ghidra notices during its first pass that these functions don't return, but by then it has already used the wrong assumption elsewhere. Run Analysis > Auto Analyze again, and it corrects most of them.
- **Fix the rest by hand.** Right-click the call in the Listing, and select Modify Instruction Flow. Choose `CALL_RETURN`, which means "nothing comes after this call."

How do you recognize a call that needs this? It passes the address of a panic location, and the code behind it makes no sense.

## Exercise: The Ledger

### What to Build

```bash
cd modules/R1-rust-runtime/exercises/
make
```

You get two versions of the same program. `ledger` is stripped, and it's the one to analyze. `ledger_named` still has its function names, so you can check your work at the end. The code in both is identical, down to the addresses.

```bash
./ledger 10 -3 5
# entries: 3
# largest: 10
# average: 4
# balance: 12
./ledger 10 x
# thread 'main' (29796) panicked at ledger.rs:19:25:
# entry is not a whole number: ParseIntError { kind: InvalidDigit }
```

The number in parentheses is the thread ID, so yours is different.

### What to Do in Ghidra

Import `ledger` and analyze it with the defaults. When Ghidra is finished, select Analysis > Auto Analyze a second time, and accept the defaults again.

**Task 1 — Recon**:
1. In a terminal, find out which compiler version built the program. Find it in two different places
2. How many functions are in the Functions window? How many have a name that tells you something?

**Task 2 — Find the Real main**:
1. Start at `entry`, and follow the two steps from above. Create functions with F where you need to
2. Rename them (L) to `main_stub` and `main`
3. In the loop, one function receives an argument's pointer and length, and its result goes into a list. Which one is it, and what does it do?

**Task 3 — Follow the Panic Locations**:
1. Add this module's `exercises/` directory in the Script Manager, and run `FindRustSource.java`
2. It lists the locations in the author's own code. How many are there, and which functions use them?
3. Go to one of the addresses it prints. Compare the 24 bytes with the table above. Can you read the line number yourself?

**Task 4 — Name the Rest**:
1. Find the function that `main` calls after its loop. It makes four library calls and three direct ones. What does it do?
2. Read the three direct ones. Rename all of them
3. One of the three ends in code that belongs to another function. Fix it with Modify Instruction Flow, and look at the decompiler again

**Task 5 — Check Your Work**:
1. Import `ledger_named` and analyze it
2. Look at the same addresses there. How many of your names mean the same thing as the author's?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results for Tasks 1 to 3</summary>

- **Task 1**: 1.100.1. It's in `.comment`, and the commit in the `/rustc/20ddd01716a8.../` paths belongs to the same version. Ghidra lists about 500 functions after the second analysis. Apart from a few startup helpers, only the ones imported from shared libraries, such as `memcpy`, have names
- **Task 2**: the stub is at `001156b0`, and the real `main` is at `001152dc`. The function at `00115185` gets a pointer and a length, checks for `+` and `-`, and turns digits into a number. It converts the argument
- **Task 3**: three locations:

```
ledger.rs:19:25  at 00151b68  used by [FUN_00115185]
ledger.rs:48:5  at 00151b80  used by [FUN_00115513]
ledger.rs:36:20  at 00151b98  used by [FUN_00115553]
```

The 24 bytes at `00151b68` are a pointer to `00108ef6`, then `09 00 00 00 00 00 00 00` (9 characters: `ledger.rs`), then `13 00 00 00` (line 19), then `19 00 00 00` (column 25).

</details>

<details>
<summary>Show the results for Tasks 4 and 5</summary>

| Address | Name | How you can tell |
|---------|------|------------------|
| `00115185` | `parse_entry` | Converts text to a number |
| `0011544c` | `report` | Four print calls, called at the end of `main` |
| `00115513` | `average` | Calls `balance`, then divides by the length |
| `00115535` | `balance` | Adds up all 8-byte values |
| `00115553` | `largest` | Keeps the bigger value (`CMOVG`) |

`average` is the one that needs fixing. The call at `0011552f` is the panic for a division by zero. Before the fix, a copy of `balance` seems to follow it. After it, the function is this short:

```c
lVar1 = FUN_00115535();
if (param_2 == 0) {
  lVar1 = (*(code *)PTR_FUN_00153960)(&PTR_s_ledger_rs_00151b80);
  return lVar1;
}
return lVar1 / param_2;
```

`parse_entry` has the same problem in a different form. Its panic call at `001152ce` seems to sit in an endless loop, and the same fix removes it.

In `ledger_named`, Ghidra puts these functions in a namespace called `ledger`, followed by a number in brackets that identifies the exact build of the package. Your names won't match exactly, and they don't have to. What counts is that they describe the same thing.

</details>

### Check Your Understanding

- `parse_entry`, `largest`, and `average` have a panic location. `balance` doesn't. Why?

  <details>
  <summary>Answer</summary>

  Nothing in it can fail. The loop goes over the list itself, so there's no index to check. An addition could overflow, but Rust only checks that in debug builds, unless the author asks for it. Without a check there's no panic, and without a panic there's no location. So a missing location doesn't mean that a function belongs to the library.

  </details>

- You run `./ledger` without arguments. What happens, and which line of the source code is responsible?

  <details>
  <summary>Answer</summary>

  It prints `entries: 0` and then panics at `ledger.rs:36:20` with "index out of bounds". The list is empty, and `largest` starts by reading its first entry. You can predict this from the binary: `FUN_00115553` tests the length for zero, and passes the location of line 36 to the library in that case. A C program would have read memory that isn't there.

  </details>

- A sample contains the path `/home/kay/projects/dropper/src/persist.rs`. What can you put in your report?

  <details>
  <summary>Answer</summary>

  That the binary contains this path, and that it suggests a source file named `persist.rs` in a project named `dropper`, built from the home directory of a user named `kay`. It's a good lead: persistence code is probably near the functions that use it, and the path can link this sample to others. It proves nothing about a person, though. Paths are plain text, and an author can change them, by hand or with a compiler option.

  </details>

- Why does the real `main` get passed as a pointer? The stub could just call it.

  <details>
  <summary>Answer</summary>

  `lang_start_internal` has work to do both before and after `main`: set up the runtime, catch a panic that nobody handled, flush the output, and return the exit code. It's in the library, which was compiled before the program existed, so it can't know the address of `main`. A pointer solves that. C does the same thing one level up, with `__libc_start_main`.

  </details>

## Further Reading

- The Ghidra Book, Chapter 20 (Compiler variations — what changes from one compiler to the next)
- The Ghidra Book, Chapter 13 (Function ID — you'll use it on the standard library in Module R5)
- *The Rust Programming Language*, free at doc.rust-lang.org/book, if you'd like to learn the language itself
