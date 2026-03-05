# Module 8: Compiler Fingerprints — What the Compiler Left Behind

## Why This Matters

When you stare at a disassembly and think "this code makes no sense," the problem often isn't the programmer's logic — it's the compiler's transformation of that logic. Compilers at higher optimization levels produce code that looks nothing like the source. A simple `n % 7` becomes a multiplication by `0x2492492492492493` followed by shifts. A three-line function vanishes entirely, its body inlined into every caller. A switch statement turns into a computed jump through a table of addresses.

None of this is malicious obfuscation. It's just the compiler doing its job — making code faster. But if you don't recognize these patterns, you'll spend hours reverse engineering what is actually `standard library code` or `compiler optimization artifacts` rather than the author's logic.

This module teaches you to see through the compiler's transformations to the original intent.

## Finding main in Stripped Binaries

This is a fundamental skill. Every stripped Linux ELF binary follows the same startup sequence:

1. The ELF entry point (`_start`) is the first code to execute
2. `_start` calls `__libc_start_main`, passing `main` as the first argument
3. `__libc_start_main` sets up the C runtime, then calls `main`

In the disassembly of `_start`:
```
LEA  RDI, [main_address]    ; first argument = pointer to main
CALL __libc_start_main
```

Ghidra labels the entry point as `entry`. Navigate there, look at the first `LEA` before the `CALL __libc_start_main`, and the address loaded into RDI is `main`. Navigate to it and rename it.

This technique works for any ELF binary compiled with GCC or Clang against glibc. It can fail for:
- Statically linked binaries where `__libc_start_main` is inlined
- Go, Rust, or other language runtimes with different startup sequences
- Binaries that use a custom entry point

## Optimization Level Effects

### Switch Statements

The same switch compiles differently at each level:

**-O0**: A series of `CMP` + `JE` comparisons — checking each case one by one. Simple to read but slow.

**-O1**: A **jump table** — the compiler creates an array of addresses, one per case, and uses the switch value as an index: `JMP [table + value * 8]`. Fast for dense, consecutive cases. In Ghidra, you'll see the table in the Listing as a sequence of address values.

**-O2/-O3**: Sometimes a **binary search** pattern for sparse cases, or the same jump table with additional bounds checking optimized away.

When you see `JMP` through a computed address (like `JMP qword ptr [RAX*8 + table_address]`), you're almost certainly looking at a switch statement.

### Ternary and Conditional Moves

At `-O0`, a ternary (`result = (x < 0) ? -x : x`) compiles as a branch:
```
CMP  EDI, 0
JGE  positive
NEG  EAX
JMP  done
positive:
...
```

At `-O1` and above, the compiler often uses a **conditional move** (`CMOV`) instead:
```
MOV  EAX, EDI
NEG  ECX         ; compute the alternative
CMOVL EAX, ECX  ; select based on condition, no branch
```

`CMOV` avoids branch misprediction and produces straight-line code. In the decompiler, both versions look similar, but in the Listing the `-O1` version has no jumps.

### Modulo by Constant: The Magic Multiply

This is one of the most confusing patterns for beginners. At `-O0`, `n % 7` uses a `DIV` or `IDIV` instruction — straightforward but slow.

At `-O1` and above, the compiler replaces division with multiplication by a **magic constant** followed by shifts:
```
MOV    EAX, EDI
IMUL   RAX, RAX, 0x92492493   ; magic constant for divide-by-7
SHR    RAX, 32
ADD    EAX, EDI
SHR    EAX, 2
```

This is mathematically equivalent to dividing by 7 but uses the CPU's fast multiply unit instead of the slow divide unit. The magic constant is derived from the formula `(2^N + d - 1) / d` where `d` is the divisor.

You don't need to derive the constant yourself. Just recognize the pattern: `IMUL` with a large constant followed by shifts = division or modulo by a constant. The constant tells you the divisor, but the exact math is complex. In practice, compile the same operation yourself and compare.

### Function Inlining

At `-O0`, every function call produces a `CALL` instruction. At `-O1` and above, the compiler may **inline** small functions — copying their body directly into the caller instead of generating a call.

In the exercise, `square(x)` is a one-line function. At `-O0`, `sum_of_squares` makes three `CALL square` instructions. At `-O2`, the calls disappear entirely — the multiplications are done inline. The function `square` may not even exist in the binary anymore.

This means: a function you expected to find might not be there. If you wrote `square` and can't find it in the Symbol Tree, it was probably inlined. Check the callers — the function's body will be embedded directly.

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

In the disassembly, you'll see the multiply happen once before the loop, with the result stored in a register that the loop body uses. This is harmless but can make the loop body look simpler than expected.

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

When you load a statically linked binary, Ghidra shows hundreds of functions with generic names (`FUN_00401000`, etc.). Many of these are standard library functions. Ghidra's **Function ID** system identifies library functions by matching their instruction patterns against a database of known function signatures.

Function ID runs automatically during analysis. When it matches a function, it assigns the library name. You can check the results in the Symbol Tree — functions labeled with standard names (`printf`, `malloc`, `strlen`) were identified by FidDb.

For statically linked binaries where FidDb doesn't match everything, you can:
1. Build a custom FidDb from the specific libc version used
2. Use the headless analyzer (Module 10) to create and apply the database

## Exercise: Optimization Archaeology

### What to Build

```bash
cd modules/08-compiler-fingerprints/exercises/
make
```

This compiles `compiler_artifacts.c` at four optimization levels: `-O0`, `-O1`, `-O2`, `-O3`.

### What to Do in Ghidra

Import all four binaries and analyze with defaults. For each construct, compare the disassembly across optimization levels.

**Task 1 — Switch Statement**:
1. Find `day_name` in each binary
2. At `-O0`: count the `CMP` + `JE` pairs. How many comparisons for 7 cases?
3. At `-O1` or `-O2`: find the jump table. Look for `JMP [base + reg*8]`. Can you find the table data in the Listing?
4. Does the `-O3` version differ from `-O2`?

**Task 2 — Conditional Move**:
1. Find `clamp` at `-O0`. Count the branches (CMP + conditional jump pairs)
2. Find `clamp` at `-O2`. Look for `CMOV` instructions. How many branches remain?
3. Compare the Function Graphs: `-O0` has multiple basic blocks, `-O2` may have fewer or even one

**Task 3 — Magic Multiply**:
1. Find `classify_by_remainder` at `-O0`. Find the `IDIV` instruction
2. Find the same function at `-O2`. Find the `IMUL` with the magic constant. What is the constant?
3. Does the decompiler at `-O2` show `% 7` or does it show the magic multiplication? (The answer reveals how well Ghidra's decompiler recognizes this pattern)

**Task 4 — Inlining**:
1. At `-O0`: find `square` in the Symbol Tree. Find `sum_of_squares` and verify it calls `square` three times
2. At `-O2`: search for `square` in the Symbol Tree. Is it still there?
3. Look at `sum_of_squares` at `-O2`. Are the multiplications done inline?

**Task 5 — Loop Invariant Hoisting**:
1. Find `accumulate_scaled` at `-O0`. Inside the loop body, how many multiply instructions are there?
2. At `-O2`: how many multiplies are inside the loop versus before it?

**Task 6 — Function Count Comparison**:
1. Count the total functions in each binary (check the Functions folder in the Symbol Tree)
2. Which optimization level has the fewest functions? Why?

### Check Your Understanding

- You see `IMUL RAX, RCX, 0x24924925` in a binary you're analyzing. What operation is this likely performing?
- A function you expected to find doesn't exist in the Symbol Tree. What happened to it?
- You see `JMP [RAX*8 + 0x402000]` — what C construct likely generated this?
- Why does the `-O2` binary have fewer functions than the `-O0` binary, even though the source code is identical?
- In a stripped, statically linked binary, how would you distinguish the programmer's functions from the hundreds of library functions? What clues would you use?

## Further Reading

- The Ghidra Book, Chapter 20 (Compiler variations — optimization, inlining, C++ name mangling, RTTI)
- The Ghidra Book, Chapter 13 (Function ID — how Ghidra identifies library functions)
