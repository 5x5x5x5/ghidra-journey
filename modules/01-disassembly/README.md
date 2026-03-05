# Module 1: What Disassembly Is

## Why This Matters

When you eventually stare at a malware sample in Ghidra, you're looking at the output of a disassembler. If you don't understand what a disassembler is doing — and, critically, where it can go wrong — you'll mistake tool artifacts for program behavior. This module builds the mental model you need before touching any real analysis.

## The Transformation Chain

Software goes through a series of transformations from something humans write to something a CPU executes:

```
Source Code  →  Assembly  →  Machine Code  →  Execution
  (C, Rust)     (text)       (raw bytes)      (CPU)
```

A **compiler** handles the first two steps. It reads your C code and produces assembly — or more often, jumps straight to machine code (an object file). A **linker** combines object files into a final executable. The result is a binary file: a sequence of bytes that a CPU can execute directly.

**Disassembly** is the attempt to reverse part of this chain: given machine code bytes, produce a human-readable assembly listing. Ghidra's **decompiler** goes further, trying to produce C-like pseudocode.

### Why This Is Hard

The compilation process is **lossy**. Variable names, type information, comments, high-level control flow — most of this is discarded during compilation. You can't recover what was thrown away; you can only infer it from context.

It's also **many-to-many**. The same C code can compile to different assembly depending on the compiler, version, optimization level, and target architecture. And different C code can produce identical assembly. When you look at a disassembly listing, you're seeing *one possible interpretation* of the bytes — not a unique reconstruction of the original source.

## Two Disassembly Strategies

Given a binary file, a disassembler needs to figure out which bytes are instructions and which are data. This is harder than it sounds — on x86, instructions have variable lengths (1 to 15 bytes), so starting disassembly at the wrong offset produces garbage.

There are two fundamental strategies:

### Linear Sweep

Start at the beginning of a code section. Decode the first instruction. Whatever its length, the next instruction starts immediately after. Continue until the section ends.

**Advantage**: Simple. Covers every byte in the section.

**Problem**: If data is embedded in the code section (jump tables, padding, constants), the disassembler will try to decode it as instructions. This produces nonsense, and worse, the wrong-length "instruction" causes every subsequent instruction to be mis-decoded. One patch of embedded data can corrupt the disassembly for the rest of the section.

### Recursive Descent

Start at known entry points (the program's entry point, exported function addresses). Decode instructions, following the control flow: if you hit a conditional jump, recursively disassemble both the taken and not-taken paths. If you hit a `call`, add the target as a new starting point. If you hit a `ret`, stop — that path is done.

**Advantage**: Only disassembles bytes that are actually reachable as code. Avoids decoding data as instructions.

**Problem**: Indirect jumps (`jmp rax`) and computed call targets can't be resolved statically — the disassembler doesn't know where they go. Some code may be missed entirely. Function pointers passed as arguments, callback registrations, and vtable dispatches all create targets that recursive descent might not find.

**Ghidra uses recursive descent**, supplemented by heuristics to find additional code that the control flow analysis missed.

### Why You Should Care

When Ghidra shows you a function, it found that function by tracing control flow from known entry points. If Ghidra *didn't* find a function, it doesn't mean the function doesn't exist — it might just be unreachable through static control flow analysis. Understanding this helps you interpret what Ghidra shows you and, just as importantly, what it might be missing.

## ELF: The Binary Format You'll Be Reading

On Linux, executables use the **ELF** (Executable and Linkable Format). When you load an ELF into Ghidra, Ghidra's ELF loader parses its structure and presents the contents to you. Knowing the format helps you understand what Ghidra is showing.

An ELF file has three layers:

**ELF Header**: A fixed-size structure at the very start of the file. Contains the magic bytes (`\x7fELF`), the architecture (x86-64), endianness (little), and pointers to the other two tables.

**Program Headers** (segments): Tell the OS *how to load the file into memory*. Each segment says "load these bytes at this virtual address with these permissions (read/write/execute)." The OS doesn't care about function names or section labels — it just maps segments into memory and jumps to the entry point.

**Section Headers** (sections): Tell tools like Ghidra *what the bytes mean*. The `.text` section contains code. `.data` and `.rodata` contain initialized data. `.bss` is uninitialized data. `.symtab` and `.strtab` hold symbol names. Stripping a binary removes the symbol tables but leaves the program headers intact — the binary still runs, but tools have less to work with.

You can examine these structures yourself:

```bash
readelf -h hello       # ELF header
readelf -l hello       # Program headers (segments)
readelf -S hello       # Section headers
```

## Exercise: The Compiler's Choices

This exercise demonstrates the many-to-many nature of compilation. You'll compile the same source code at different optimization levels and see how dramatically the disassembly changes.

### What to Build

```bash
cd modules/01-disassembly/exercises/
make
```

This produces four binaries from the same source file, compiled at `-O0`, `-O1`, `-O2`, and `-O3`.

### What to Do in Ghidra

Import all four binaries into your Ghidra project. Analyze each one with default settings.

**Step 1: Find `classify_number` in each binary.**

Navigate to the `classify_number` function in each. This function uses a `switch` statement, an `if/else` chain, and some arithmetic — all constructs that compilers love to transform.

**Step 2: Compare the switch statement.**

In the `-O0` build, the switch likely compiles to a series of comparisons and jumps, or a jump table. In optimized builds, the compiler may:
- Reorder the cases
- Merge cases with identical bodies
- Replace the switch with arithmetic (e.g., turning `case 0: return 10; case 1: return 20;` into `return (x + 1) * 10`)
- Eliminate the switch entirely if it can prove the input range

Open the Function Graph (Window > Function Graph) for `classify_number` at each optimization level. Count the basic blocks. The `-O0` version will have more blocks than `-O2` or `-O3`.

**Step 3: Check for inlining.**

Look at `main` in the `-O2` and `-O3` builds. Has the compiler inlined `classify_number`? If so, you won't find it as a separate function — its code was pasted directly into `main`. This is one of the most disorienting things about optimized binaries: functions you wrote may not exist as functions in the binary.

Check the Symbol Tree: is `classify_number` listed as a function in all four builds?

**Step 4: Compare the decompiler output.**

For each binary, read the decompiler output for `classify_number` (or wherever its logic ended up). How close is it to the original source? The `-O0` version should be quite close. The `-O3` version may look completely different — different variable count, different control flow, possibly no switch at all.

### Check Your Understanding

- Why does the same source code produce different disassembly at different optimization levels?
- If a function you wrote doesn't appear in the Symbol Tree, what might have happened?
- Look at the basic block count in the Function Graph across optimization levels. Why does it decrease with higher optimization?
- The decompiler shows C-like code, but it's not your original C. What's different? What information was lost during compilation?

### Going Further

If you're curious, try one more experiment:

```bash
# Compile with Clang instead of GCC (if installed)
clang -O2 -o switches_clang switches.c
```

Load this into Ghidra alongside the GCC `-O2` build. Same source, same optimization level, different compiler — and likely different assembly. This is the many-to-many problem in action.

## How Ghidra Decides What's Code

When Ghidra analyzes a binary, it doesn't just disassemble everything. It runs a prioritized sequence of **analyzers**, each contributing to the understanding of the binary:

1. **Entry point analysis**: Start at the ELF entry point and follow execution flow.
2. **Function identification**: Look for function prologues (common byte patterns like `push rbp; mov rbp, rsp` on x86-64).
3. **Cross-reference resolution**: When a `call` instruction targets an address, mark that address as a function start.
4. **Switch table analysis**: Identify jump tables and resolve their targets to discover additional code paths.
5. **String analysis**: Find sequences of printable characters and mark them as data (so they aren't misinterpreted as code).

If an analyzer finds new code, it may trigger additional passes of other analyzers. The process is iterative — Ghidra keeps refining its understanding until no new discoveries are made.

You can see (and control) which analyzers run through Analysis > Auto Analyze when you first open a binary, or later through Analysis > Auto Analyze from the CodeBrowser menu.

## Key Takeaways

1. **Disassembly is reconstruction, not reversal.** You're building an approximation, not recovering the original source.
2. **The compiler makes choices.** Optimization level, target architecture, and compiler version all affect the output. The same source produces different binaries.
3. **Ghidra traces control flow.** It uses recursive descent from known entry points. Code that's unreachable through static analysis may be missed.
4. **ELF structure matters.** Sections tell tools what bytes mean. Program headers tell the OS how to load the file. Stripping removes the former but not the latter.

## Further Reading

- The Ghidra Book, Chapter 1 (disassembly theory, linear sweep vs. recursive descent)
- The Ghidra Book, Chapter 2 (binary classification, ELF and PE formats)
