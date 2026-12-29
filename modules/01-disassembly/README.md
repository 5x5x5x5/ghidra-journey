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

Navigate to `classify_number` in each. It's a `switch` on `n % 7`. While you're there, find `score_value` too: that one is an `if/else` chain followed by a small loop. Compilers love to transform both, but not in the same way.

**Step 2: Compare the switch statement.**

You might expect `-O0` to turn a switch into a plain list of comparisons. GCC doesn't. Seven consecutive cases are enough for it to build a **jump table** at every level, `-O0` included: one bounds check, then an indirect jump through a table of offsets. Module 8 covers how that works. For other switches, a compiler may also:
- Compare its way to the answer, when the case values are far apart
- Merge cases with identical bodies
- Replace the switch with a lookup into an array of results
- Eliminate cases it can prove are never reached

Open the Function Graph (Window > Function Graph) for `classify_number` at each optimization level and count the basic blocks. Then do the same for `score_value`. With GCC 13, `classify_number` barely moves (12 blocks at `-O0`, 11 above that) while `score_value` drops from 12 to 6 or 7.

**Try a negative number.** The source looks as if it covers every possible remainder, so is the `default` case dead code? Run `./switches_O0 -3` and find out. In C, `%` takes the sign of the left operand, so `-3 % 7` is `-3`. The compiler knows that and keeps the bounds check. When you catch yourself thinking "this branch can never run," check.

**Step 3: Check for inlining.**

When a compiler **inlines** a function, it pastes the body into the caller instead of generating a call. Look for two different outcomes:

- `double_it` is `static`, so nothing outside this file can call it. Search the Symbol Tree for it in each build. It exists at `-O0` and is gone from `-O1` up: once it was inlined, nobody needed the standalone copy.
- `classify_number` is not `static`. Search for it too: it's listed in all four builds. Now look at `main`. At `-O2` it still calls `classify_number`. At `-O3` the call is gone and the logic has been pasted into `main`, but the standalone copy stays, because some other file might have wanted to call it.

So a function you wrote may not exist in the binary at all, or it may exist and never be called. Both are disorienting the first time you meet them.

One more oddity at `-O3`: Ghidra may show part of `main` as a separate `FUN_` function that uses strange variables like `unaff_EBX`. The compiler moved an unlikely path of `main` out of the way, and Ghidra took it for a function. The `unaff_` prefix means "this register was used without being set here," which is a good hint that you're looking at a fragment of something else.

**Step 4: Compare the decompiler output.**

For each binary, read the decompiler output for `classify_number` and `score_value`. How close is each to the original source? `classify_number` stays readable at every level, because Ghidra recognizes jump tables and prints them as a `switch`. `score_value` drifts: at `-O2` the loop has been worked out in advance and replaced with a line of arithmetic. Then read `main` at `-O3`, with everything inlined into it. That one takes work.

### Check Your Understanding

- Why does the same source code produce different disassembly at different optimization levels?

  <details>
  <summary>Answer</summary>

  The C standard says what a program must do, not which instructions must do it. At `-O0`, GCC translates one statement at a time and keeps every variable in memory. At higher levels it may use any instructions that give the same result, so it keeps values in registers, removes repeated work, and merges functions.

  </details>

- If a function you wrote doesn't appear in the Symbol Tree, what might have happened?

  <details>
  <summary>Answer</summary>

  It was probably inlined into its callers, and nothing else needed the standalone copy. That's what happened to `double_it`. Other possibilities: nobody called it and it was dropped, the binary is stripped so it's there under a `FUN_` name, or Ghidra never found it because it's only reached through a pointer.

  </details>

- `score_value` loses about half its basic blocks from `-O0` to `-O2`, but `classify_number` keeps nearly all of them. Why can the compiler simplify one and not the other? (Hint: find the loop in `score_value` at `-O2`, and look for a `CMOV` instruction.)

  <details>
  <summary>Answer</summary>

  The loop in `score_value` adds the same amount on every pass, so the compiler replaces it with one multiplication. One of the `if`s becomes a `CMOV`, which picks a value without jumping. Fewer jumps means fewer blocks. `classify_number` returns a different string for each case, and GCC still gives each case a block of its own. There's nothing to merge.

  </details>

- The decompiler shows C-like code, but it's not your original C. What's different? What information was lost during compilation?

  <details>
  <summary>Answer</summary>

  Comments, macros, and most names are gone. (Function names survive here only because the binary isn't stripped.) Types are guesses based on how values are used. `for` loops may come back as `while` or `do`, and constants show up as plain numbers. The behavior is all there. The author's intent isn't.

  </details>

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

You can see (and control) which analyzers run. Ghidra shows the list when you first open a binary, and Analysis > Auto Analyze brings it back later.

## Key Takeaways

1. **Disassembly is reconstruction, not reversal.** You're building an approximation, not recovering the original source.
2. **The compiler makes choices.** Optimization level, target architecture, and compiler version all affect the output. The same source produces different binaries.
3. **Ghidra traces control flow.** It uses recursive descent from known entry points. Code that's unreachable through static analysis may be missed.
4. **ELF structure matters.** Sections tell tools what bytes mean. Program headers tell the OS how to load the file. Stripping removes the symbol tables and leaves both of those in place.

## Further Reading

- The Ghidra Book, Chapter 1 (disassembly theory, linear sweep vs. recursive descent)
- The Ghidra Book, Chapter 2 (binary classification, ELF and PE formats)
