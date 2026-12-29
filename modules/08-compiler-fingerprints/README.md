# Module 8: Compiler Fingerprints — What the Compiler Left Behind

## Why This Matters

When you stare at a disassembly and think "this code makes no sense," the problem often isn't the programmer's logic — it's the compiler's transformation of that logic. Compilers produce code that looks nothing like the source, sometimes even with optimization off. A simple `n % 7` becomes a multiplication by `0x92492493` followed by shifts. A one-line function vanishes entirely, its body inlined into every caller. A switch statement turns into a computed jump through a table.

None of this is malicious obfuscation. It's just the compiler doing its job — making code faster. But if you don't recognize these patterns, you'll spend hours reverse engineering the compiler's work instead of the author's logic.

This module teaches you to see through the compiler's transformations to the original intent.

## Finding main in Stripped Binaries

This is a fundamental skill. Every stripped Linux ELF binary follows the same startup sequence:

1. The ELF entry point (`_start`) is the first code to execute
2. `_start` calls `__libc_start_main`, passing `main` as the first argument
3. `__libc_start_main` sets up the C runtime, then calls `main`

In the disassembly of `_start`:
```
LEA  RDI, [FUN_00101515]                ; first argument = pointer to main
CALL qword ptr [->__libc_start_main]
```

Ghidra labels the entry point as `entry` (or `_start`, if the symbols are still there). Navigate there, look at the first `LEA` before the `CALL __libc_start_main`, and the address loaded into RDI is `main`. Navigate to it and rename it.

If the operand says `LAB_` instead of `FUN_`, Ghidra disassembled the code but didn't make a function of it. That's common in optimized binaries, because nothing calls `main` directly. Go to the label, press F (Create Function), and carry on.

This technique works for any ELF binary compiled with GCC or Clang against glibc. It can fail for:
- Stripped static binaries, where the call goes to an unnamed `FUN_` instead of `__libc_start_main`. The shape is the same, though, so look for the first argument (RDI) of the one call `entry` makes
- Go, Rust, or other language runtimes with different startup sequences. Module R1 shows you how to get to the real `main` of a Rust program
- Binaries that use a custom entry point

## Which Compiler Was It?

Before you start guessing from code patterns, ask the binary. GCC and Clang both write their version into a `.comment` section, and plain `strip` leaves it there:

```bash
readelf -p .comment artifacts_O2
# GCC: (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0
```

A Clang build on Ubuntu shows two lines, one for Clang and one for GCC, because the startup files it links in were compiled by GCC. The section is easy to remove or fake, so treat it as a lead, not as proof. Other quick tells: a `.gopclntab` section means Go, and `.rs` file paths in the strings mean Rust.

Knowing the compiler pays off directly. You can compile a small test with the same version and flags, and compare the result with what you're looking at.

## Optimization Level Effects

It's tempting to think that `-O0` is a literal translation of the source and that the strange patterns only show up at `-O2`. That's not how GCC works. Several of its tricks are cheaper to always do than to turn off, so you'll meet them at every level.

### Switch Statements

What a switch turns into depends more on its case values than on the optimization level.

**Dense cases** (0, 1, 2, 3, ...) become a **jump table**. The compiler stores one table entry per case and uses the switch value as an index. GCC does this even at `-O0`. In a position-independent executable, which is the default on current Linux distributions, the entries are 4-byte *offsets* that get added to the table's own address:

```
CMP    dword ptr [RBP + local_c], 0x6      ; bounds check: 7 cases, 0 to 6
JA     default
...
LEA    RDX, [RAX*0x4]                      ; index * 4
LEA    RAX, [switchdataD_00102048]         ; address of the table
MOV    EAX, dword ptr [RDX + RAX*0x1]      ; load the offset for this case
CDQE
LEA    RDX, [switchdataD_00102048]
ADD    RAX, RDX                            ; table address + offset = target
JMP    RAX
```

In a non-PIE binary the table holds full 8-byte addresses, and the whole thing shrinks to one instruction: `JMP qword ptr [RAX*0x8 + table]`. In both cases, Ghidra recognizes the pattern, labels the pieces `switchD_...` and `switchdataD_...`, and prints a normal `switch` in the decompiler.

**Sparse cases** (200, 301, 404, ...) would make a table that's mostly holes, so the compiler uses comparisons instead. With optimization on, they form a **compare tree**: test a middle value, go left or right, repeat. It's a binary search written out as jumps. At `-O0`, GCC is less clever and works through the values in order, starting from the largest. The decompiler shows this one as nested `if` statements, because the original `switch` can't be told apart from hand-written comparisons.

**Cases that only pick a value** can lose their jumps altogether. If every case just returns a constant, GCC at `-O2` may store the results in an array (named `CSWTCH` if symbols are present) and index into it.

### Ternary and Conditional Moves

A simple choice between two values can compile to a branch or to a **conditional move** (`CMOV`), which picks a value without jumping. Here's `result = (value < lo) ? lo : value`:

```
MOV    EDX, dword ptr [RBP + value]
MOV    EAX, dword ptr [RBP + lo]
CMP    EDX, EAX
CMOVGE EAX, EDX      ; if value >= lo, take value; otherwise keep lo
```

And here's the same thing written as `if (value < lo) value = lo;` at `-O0`:

```
MOV    EAX, dword ptr [RBP + value]
CMP    EAX, dword ptr [RBP + lo]
JGE    skip          ; if value >= lo, leave it alone
MOV    EAX, dword ptr [RBP + lo]
MOV    dword ptr [RBP + value], EAX
skip:
```

GCC uses `CMOV` for simple ternaries even at `-O0`. The `if` version gets a real branch at `-O0` and turns into `CMOV` from `-O1` up. In the decompiler, both appear as an `if`, so you can't tell from the decompiler alone whether the code really branches.

### Modulo by Constant: The Magic Multiply

This is one of the most confusing patterns for beginners. You'd expect `n % 7` to use the `IDIV` instruction. But division is slow, and when the divisor is a constant the compiler can multiply by a precomputed **magic constant** and shift instead. GCC does this at every level, `-O0` included:

```
MOVSXD RDX, EAX                  ; n
IMUL   RDX, RDX, -0x6db6db6d     ; magic constant for divide-by-7
SHR    RDX, 0x20                 ; keep the high half
ADD    EDX, EAX
MOV    ECX, EDX
SAR    ECX, 0x2                  ; ...and after a sign correction, n / 7
```

After that comes the modulo part: multiply the quotient by 7 (as `x*8 - x`, using `SHL` and `SUB`) and subtract it from `n`.

The constant is roughly 2^34 / 7, scaled so that the multiplication and shift come out to a division. Most references write it as `0x92492493`. Ghidra shows `-0x6db6db6d`, which is the same 32 bits read as a signed number. Keep that in mind when you search the web for a constant from the Listing.

You don't need to derive the constant yourself. Just recognize the pattern: `IMUL` with a large, odd-looking constant followed by shifts = division or modulo by a constant. The decompiler usually undoes it for you and prints `% 7`. When it doesn't, compile the same operation yourself and compare.

If the divisor is a **variable**, there's nothing to precompute, and you'll see a real `IDIV` at every level.

### Function Inlining

At `-O0`, every function call produces a `CALL` instruction. At `-O1` and above, the compiler may **inline** small functions — copying their body directly into the caller instead of generating a call.

In the exercise, `square(x)` is a one-line function. At `-O0`, `sum_of_squares` makes three `CALL square` instructions. From `-O1` up, the calls disappear and the multiplications are done inline. Because `square` is `static`, no other file can need it, so the compiler drops the standalone copy as well. (Without `static`, the copy would stay in the binary with nobody calling it. You saw both cases in Module 1.)

This means: a function you expected to find might not be there. Check the callers — the function's body will be embedded directly.

### Loop Invariant Hoisting

Code that computes the same value every loop iteration is called a **loop invariant**. At `-O1+`, the compiler moves it outside the loop:

Before optimization (conceptually):
```
for (i = 0; i < count; i++)
    total += arr[i] * (multiplier * base);  // multiplier * base is constant
```

After optimization:
```
temp = multiplier * base;
for (i = 0; i < count; i++)
    total += arr[i] * temp;
```

In the disassembly, you'll see the multiply happen once before the loop, with the result stored in a register that the loop body uses. The decompiler may show the original form anyway, `arr[i] * multiplier * base`, because it simplifies expressions back together. The Listing is where you can see what really happens on each pass.

## C++ Artifacts

C++ binaries contain additional structures that C binaries don't:

### Name Mangling

C++ function names are **mangled** to encode the class, namespace, and parameter types. For example:
```
SubClass::vfunc1()  →  _ZN8SubClass6vfunc1Ev
```

The `_Z` prefix marks a mangled name. Ghidra automatically demangles these in the Symbol Tree and decompiler. The `c++filt` command-line tool does the same:
```bash
echo "_ZN8SubClass6vfunc1Ev" | c++filt
# SubClass::vfunc1()
```

### Virtual Tables (vtables)

C++ classes with virtual functions have a **vtable** — an array of function pointers. Each instance of the class contains a hidden pointer to the vtable. Virtual function calls go through the vtable:
```
MOV  RAX, qword ptr [RDI]        ; load vtable pointer from object
CALL qword ptr [RAX + 0x10]       ; call third virtual function
```

This indirect call pattern (`CALL [register + offset]`) through an object's first field is a strong indicator of C++ virtual dispatch.

### RTTI (Run-Time Type Information)

C++ binaries with RTTI enabled contain type descriptor structures that Ghidra can parse. These structures include class names and inheritance hierarchies — valuable metadata for understanding C++ binaries.

## Function ID (FidDb)

When you load a stripped, statically linked binary, Ghidra shows hundreds of functions with generic names (`FUN_00401000`, etc.). Most of these are standard library functions. Ghidra's **Function ID** system identifies them by hashing their instructions and looking the hash up in a database of known functions.

Function ID runs automatically during analysis, and when it finds a match, it assigns the library name. The catch is in the databases. The ones that ship with Ghidra cover Microsoft's Visual Studio libraries. For a Windows program that's a big help. For `target_bare` from Module 2, it names nothing: Ghidra finds about 700 functions, and nearly all of them stay `FUN_`.

To get library names on Linux, you build a database yourself, from the same version of glibc the target was linked against. The `.comment` section is a good clue here too: `Ubuntu 13.3.0-6ubuntu2~24.04.2` points to Ubuntu 24.04, and each Ubuntu release ships one glibc version. Module 10 outlines the steps.

## Exercise: Optimization Archaeology

### What to Build

```bash
cd modules/08-compiler-fingerprints/exercises/
make
```

This compiles `compiler_artifacts.c` at four optimization levels: `-O0`, `-O1`, `-O2`, `-O3`. The tasks below describe what GCC 13 does. If your compiler disagrees, that's a finding, not a mistake.

### What to Do in Ghidra

Import all four binaries and analyze with defaults. For each construct, compare the disassembly across optimization levels.

**Task 1 — Switch Statements**:
1. Find `day_name` at `-O0`. Find the bounds check, the table lookup, and the `JMP RAX`
2. Go to the table (`switchdataD_...`). Take the first entry, add it to the table's address, and check that you land on the code for `"Sunday"`. The entries are signed, and here they're negative, because the table comes after the code
3. Find `status_text` at `-O0`. There's no table. Which value is compared first?
4. Find `status_text` at `-O2`. A different value is compared first. Why is it a better choice?

**Task 2 — Conditional Move**:
1. Find `clamp` and `clamp_if` at `-O0`. They compute the same thing. Count the conditional jumps and the `CMOV` instructions in each
2. Compare their Function Graphs. One of them is a single block
3. Find both at `-O2`. Can you still tell which one was written with `if`?
4. Look at both in the decompiler at `-O0`. Could you have answered question 1 from there?

**Task 3 — Magic Multiply**:
1. Find `classify_by_remainder` at `-O0`. Find the `IMUL` with the magic constant
2. Find `remainder_by`. It also computes a remainder. Which instruction does it use, and why can't it use the trick?
3. What does the decompiler show for `classify_by_remainder`? Do you see `% 7` or the multiplication?
4. Look at `classify_by_remainder` at `-O2`. The comparisons are gone. Find the `CSWTCH` array and read the four values you know from the `-O0` version out of it

**Task 4 — Inlining**:
1. At `-O0`: find `square` in the Symbol Tree. Find `sum_of_squares` and verify it calls `square` three times
2. At `-O2`: search for `square` in the Symbol Tree. Is it still there?
3. Look at `sum_of_squares` at `-O2`. Are the multiplications done inline?

**Task 5 — Loop Invariant Hoisting**:
1. Find `accumulate_scaled` at `-O0`. Inside the loop body, how many multiply instructions are there?
2. At `-O2`: how many multiplies are inside the loop versus before it? Use the Listing, not the decompiler
3. At `-O3` the loop looks completely different. The compiler processes several elements at once with vector instructions (the ones that use XMM registers). Find the vector loop and the plain loop that handles the leftovers

**Task 6 — Function Count Comparison**:
1. Open Window > Functions in each binary and compare the counts
2. Which function is missing from the optimized builds? (Only one of ours is gone.) Any other differences come from the library: the optimized builds call `__printf_chk` instead of `printf`, a hardened version that Ubuntu's GCC switches to when optimization is on

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Task 1**: at `-O0`, `status_text` compares 503 first and works from there. At `-O2` it starts with 418, in the middle of the values, so each comparison rules out about half of them
- **Task 2**: at `-O0`, `clamp` has no conditional jumps and two `CMOV`s, and `clamp_if` has two jumps and no `CMOV`. At `-O2` both have two `CMOV`s, and you can't tell them apart
- **Task 3**: `remainder_by` uses `IDIV`. Its divisor is only known at runtime, so there's no constant to precompute. The decompiler shows `% 7`. The `CSWTCH` array starts with 100, 50, 25, 10
- **Task 4**: `square` is `static`, so at `-O2` it's gone
- **Task 5**: two multiplications inside the loop at `-O0`. At `-O2`, one before the loop and one inside
- **Task 6**: `square`

</details>

### Check Your Understanding

- You see `IMUL RDX, RDX, 0x66666667` followed by shifts. What operation is this likely performing? How would you find out the divisor without doing the math?

  <details>
  <summary>Answer</summary>

  A signed division by 5 or by a multiple of 5. The shift afterward decides which: with this constant, one extra bit means 5, two mean 10, three mean 20. The easy way is to look at the decompiler, which works it out and shows `/ 10`. Or try it: run the arithmetic on a number like 1000 and see what comes back.

  </details>

- A function you expected to find doesn't exist in the Symbol Tree. What happened to it?

  <details>
  <summary>Answer</summary>

  It was inlined, or removed because nothing used it. If the binary is stripped, it may also be there under a `FUN_` name. Search for a constant or a string you know the function uses. If it was inlined, you'll find that inside its caller.

  </details>

- You see `JMP qword ptr [RAX*0x8 + 0x402000]` — what C construct likely generated this? What does it tell you about whether the binary is position-independent?

  <details>
  <summary>Answer</summary>

  A `switch` with a jump table: RAX is the case number, and each entry is 8 bytes. The table holds complete addresses and has a fixed address itself (`0x402000`), so the binary is **not** position-independent. A PIE binary usually stores offsets from the table instead.

  </details>

- In a stripped, statically linked binary, how would you distinguish the programmer's functions from the hundreds of library functions? What clues would you use?

  <details>
  <summary>Answer</summary>

  Follow `main` and the interesting strings. Use addresses: the author's functions tend to sit together near the start of `.text`. Use style: libc is compiled with high optimization and has hand-written assembly with vector instructions, and the author's code often looks simpler. And build a Function ID database from the same libc version, so that Ghidra can name the library functions for you.

  </details>

## Further Reading

- The Ghidra Book, Chapter 20 (Compiler variations — optimization, inlining, C++ name mangling, RTTI)
- The Ghidra Book, Chapter 13 (Function ID — how Ghidra identifies library functions)
