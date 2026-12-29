# Ghidra & Disassembly: A Self-Paced Learning Guide

## Design Principles

**Audience**: Adult self-learners with basic C and assembly familiarity.
**Platform**: Linux x86-64 (simplifies tooling; Windows/ARM introduced later as needed).
**Checked against**: Ghidra 12.2 with JDK 25, GCC 13.3 on Ubuntu 24.04, and Rust 1.100.1 for the Rust track. Exercise instructions that describe assembly depend on the GCC version.
**Goal**: Analyze real malware and obfuscated binaries with confidence.
**Extensions**: Out of scope for now (no custom loaders, processor modules, or SLEIGH).

### Code Example Strategy: The Escalating Patterns

The guide uses five distinct code example patterns, introduced progressively as the learner's skill grows. Each pattern serves a different pedagogical purpose:

| Pattern | Name | When Introduced | Purpose |
|---------|------|-----------------|---------|
| A | Compile-then-Reverse | Modules 1-5 | Build mental model of "what does the compiler do to my code?" |
| B | Progressive Annotation | Modules 6-8 | Learn the core RE workflow: rename, retype, override, iterate |
| C | Script-driven Exploration | Modules 9-10 | Scale analysis beyond what's manually feasible |
| D | Compare and Detect | Module 11 | Identify variants, track changes across versions |
| E | Break the Crackme | Modules 12-15 | Integrate all skills under pressure; build RE intuition |

**Pattern A** dominates early modules because the learner needs a "ground truth" — they wrote the C code, so they know what the disassembly *should* represent. This removes ambiguity and lets them focus on learning Ghidra's interface and reading assembly.

**Pattern B** transitions the learner from "I know the answer" to "I must discover the answer." This is the actual work of reverse engineering. The key insight: providing type information to Ghidra dramatically improves decompiler output, so the RE process is iterative.

**Pattern C** arrives when manual exploration hits its limits. A binary with 500 functions can't be explored one-by-one. Scripts let you ask questions like "which functions call `strcpy`?" or "what writes to this address?"

**Pattern D** teaches the learner to leverage prior analysis. Real-world RE often involves variants of known malware or patched versions of software. Diffing and behavioral comparison save hours.

**Pattern E** is the capstone pattern. Crackmes and CTF challenges have clear success criteria (you either find the flag or you don't) and force the learner to combine reading disassembly, using the decompiler, scripting, patching, and emulation.

### Tooling Recommendation

- **Install Ghidra locally** on a Linux system (Ubuntu/Fedora recommended)
- **Use the built-in Script Manager** for scripting — no Eclipse/IDE setup needed initially
- **GCC** for compiling exercise binaries (`gcc`, `gcc -O2`, `gcc -O0 -g`, `strip`)
- **Standard Linux tools**: `file`, `readelf`, `objdump`, `nm`, `ldd`, `strings`, and `strace` and `gdb` for Module 14
- **Optional VM**: For malware analysis in later modules, a disposable VM (or container) is strongly recommended

### Exercise Binary Strategy

Create purpose-built C programs for each module. Each program is designed to exercise specific concepts at the right difficulty level. The learner compiles them, then analyzes the resulting binaries in Ghidra. This gives precise control over the learning curve.

A self-learner has nobody to ask, so every question and every measurable task result has an answer in the module, hidden until the learner opens it. The answers come from the compiled binaries, not from the source.

For later modules (obfuscation, real-world analysis), supplement with:
- Public malware samples from MalwareBazaar or VirusTotal
- CTF challenge binaries from past competitions (picoCTF, CSAW, etc.)
- The book's own examples where referenced

---

## Module Map

```
Module 0: Setup & Orientation
    |
Module 1: What Disassembly Is
    |
Module 2: Reconnaissance — Before You Open Ghidra
    |
Module 3: First Contact — Ghidra's Interface
    |
Module 4: Reading the Listing — Assembly in Ghidra
    |
Module 5: Data Types, Structs, and Memory Layout
    |
Module 6: Navigation Mastery — XREFs, Graphs, and Search
    |
Module 7: The Decompiler — Your Most Powerful Lens
    |
Module 8: Compiler Fingerprints — What the Compiler Left Behind
    |
Module 9: Scripting Ghidra — Automating Analysis
    |
Module 10: Scaling Up — Headless Mode and Batch Analysis
    |
Module 11: Diffing and Comparison — Leveraging Prior Work
    |
Module 12: Obfuscation, Emulation, and Patching
    |
Module 13: Recognizing Algorithms — Crypto, Hashes, and Encodings
    |
Module 14: Dynamic Analysis — Letting the Program Do the Work
    |
Module 15: Capstone — Real-World Binary Analysis
```

The Rust track branches off after Module 9:

```
Module 9
    |
Module R1: The Rust Runtime — Finding the Program in the Binary
    |
Module R2: Strings and Slices — Text Without an End
    |
Module R3: Enums and Errors — Option, Result, and match
    |
Module R4: Traits and Generics — One Function, Many Copies
    |
Module R5: Rust Capstone — Name the Library, Read the Rest
```

---

## Module 0: Setup & Orientation

**Goal**: Working Ghidra installation, compiled test binary, and familiarity with the project workflow.

**Topics**:
- Cloning the repository and installing a compiler
- Installing Ghidra (JDK 25, download, launch)
- Ghidra's directory structure: `docs/CheatSheet.html`, `docs/GhidraClass/`, `support/analyzeHeadlessREADME.html`
- Creating a Ghidra project (local, non-shared)
- Compiling a trivial C program and importing it
- The import → analyze → explore cycle

**Exercise**: Compile a "hello world" with `gcc -o hello hello.c`, import into Ghidra, accept default analysis, and find `main` in the Symbol Tree. Locate the string "hello" in the Defined Strings window. Verify the decompiler shows something resembling your source code.

**Code Pattern**: None yet — this is orientation.

**Book Reference**: Ch 3 (Ghidra installation), Ch 4 (Project window, importing files)

---

## Module 1: What Disassembly Is

**Goal**: Understand *why* disassembly is hard and what Ghidra is actually doing when it analyzes a binary.

**Topics**:
- Language generations: source → assembly → machine code
- Compilation as a lossy, many-to-many transformation
- Why you can't perfectly "undo" compilation
- Disassembly algorithms: linear sweep vs. recursive descent
- Ghidra uses recursive descent — what that means in practice
- Binary formats: ELF structure (headers, sections, segments)

**Exercise — Compile-then-Reverse (Pattern A)**:
Write a C program with a `switch` (7 cases), an `if/else` chain with a loop, and a small `static` helper. Compile at `-O0`, `-O1`, `-O2`, and `-O3`. Load all four into Ghidra.
- The switch uses a jump table at every level, so it barely changes
- The `if/else` function shrinks to about half its basic blocks
- The `static` helper disappears once it's inlined. The non-static function is inlined at `-O3` too, but its standalone copy stays
- Compare: same source, different disassembly. This is the "many-to-many" problem made concrete

**Key Insight to Internalize**: The disassembly is *not* the source code. It is one possible representation of the machine code, which is one possible compilation of the source code. You are always working with an approximation.

**Book Reference**: Ch 1 (Disassembly Theory — especially linear sweep vs recursive descent comparison)

---

## Module 2: Reconnaissance — Before You Open Ghidra

**Goal**: Learn to gather information about a binary *before* loading it into Ghidra. This is how professional analysts start every engagement.

**Topics**:
- `file` command and magic numbers
- `readelf -h` / `readelf -S` / `readelf -l` for ELF structure
- `nm` for symbol tables (when available)
- `strings` for embedded text
- `ldd` for dynamic library dependencies
- `objdump -d` for quick disassembly glances
- Detect-It-Easy (DiE) for more advanced classification
- Static vs. dynamic linking and what it means for analysis

**Exercise — Compile-then-Reverse (Pattern A)**:
Compile the same program four ways:
1. `gcc -o prog_default prog.c` (dynamic, with symbols)
2. `gcc -static -o prog_static prog.c` (static)
3. `gcc -s -o prog_stripped prog.c` (stripped symbols)
4. `gcc -static -s -o prog_static_stripped prog.c` (static + stripped)

Run `file`, `nm`, `ldd`, `strings`, and `readelf -h` on each. Document the differences. Then load all four into Ghidra and observe:
- How many functions does Ghidra find in each?
- Which has meaningful function names? Which doesn't?
- How does static linking affect the function count?

**Key Insight**: Stripped, statically linked binaries are what you'll face with real malware. Getting comfortable with "no symbols" starts here.

**Book Reference**: Ch 2 (Classification tools, `file`, `nm`, `ldd`, `objdump`), Ch 3 (PE-bear, DiE)

---

## Module 3: First Contact — Ghidra's Interface

**Goal**: Navigate the CodeBrowser fluently. Know where things are without hunting.

**Topics**:
- CodeBrowser layout: Listing, Decompiler, Symbol Tree, Data Type Manager, Program Trees, Console
- The Listing window: addresses, bytes, mnemonics, operands, comments
- Navigation: double-click labels, back/forward buttons, Go To (G)
- The Symbol Tree: Imports, Exports, Functions, Labels, Classes, Namespaces
- The Decompiler window: linked to the Listing, shows one function at a time
- Essential hotkeys: G (go to), L (rename), Ctrl-L (retype), D (disassemble), C (clear), ; (comment)
- Browser Field Formatter: customizing what the Listing shows
- Recommended settings:
  - Enable Cursor Text Highlight (Edit > Tool Options > Listing Fields > Cursor Text Highlight > LEFT mouse)
  - Consider disabling Markup Register Variable References for clearer assembly

**Exercise — Compile-then-Reverse (Pattern A)**:
Write a C program where `main` runs a pipeline of 5 small functions, one after the other: `validate_input`, `parse_data`, `transform`, `output_result`, `cleanup`. Each function should do something simple but distinct (string operations, arithmetic, a loop, a conditional).

Import and analyze. Then complete these tasks using only the Ghidra UI:
1. Find `main` in the Symbol Tree and navigate to it
2. Follow each function call by double-clicking the label in the Listing
3. Use the back button to retrace your steps
4. Open the Function Graph for `transform` — identify the basic blocks
5. Find a specific string in the Defined Strings window and follow its XREF back to the function that uses it
6. Add a comment to one of the functions using `;`, and a plate comment from the right-click menu

**Book Reference**: Ch 4 (Project window), Ch 5 (CodeBrowser, Listing, Symbol Tree, Data Type Manager)

---

## Module 4: Reading the Listing — Assembly in Ghidra

**Goal**: Read x86-64 disassembly in Ghidra's listing and understand common instruction patterns.

**Topics**:
- Ghidra uses Intel syntax by default
- Function prologue/epilogue: `endbr64; push rbp; mov rbp,rsp; sub rsp,N; ... leave; ret`, and the shorter version in leaf functions (red zone)
- Stack frame layout: local variables at negative offsets from RBP, parameters in registers (System V AMD64: RDI, RSI, RDX, RCX, R8, R9)
- Common patterns:
  - Function calls: `call` + return value in RAX
  - Conditionals: `cmp`/`test` → `jz`/`jnz`/`js`/`jns`/`jl`/`jg` (often the opposite of the C condition)
  - Loops: backward jumps
  - Array access: base + index * scale
  - String operations: `lea` to load addresses
- Flow arrows in the Listing (solid = unconditional, dashed = conditional)
- Ghidra's automatic stack variable naming (`local_XX`, `param_X`), counted from RSP at function entry

**Exercise — Compile-then-Reverse (Pattern A)**:
Write a C program with these specific constructs, each in its own function:
1. `if/else` branching
2. `for` loop with array access
3. `while` loop with pointer arithmetic
4. Nested `if` with `&&` and `||`
5. A function that takes 7+ parameters (forces stack passing in x86-64)
6. A function that returns a struct by value

Compile with `-O0 -g` (for debug info) and `-O0` (no debug info). Load both. Compare:
- With debug info: local variable names match your source
- Without: Ghidra assigns `local_XX` names — you must figure out what each variable does
- Practice matching each assembly pattern back to the C construct that generated it

**Book Reference**: Ch 5 (Listing window details), Ch 6 (Stack frames, calling conventions), Ch 7 (Navigation)

---

## Module 5: Data Types, Structs, and Memory Layout

**Goal**: Understand how C data types appear in disassembly and how to help Ghidra recover them.

**Topics**:
- Global vs. stack vs. heap-allocated data
- Arrays: constant indices vs. variable indices, how `base + offset` works
- Structures: field access patterns, alignment and padding
- How `malloc` + field offsets reveal heap-allocated structs
- Ghidra's Structure Editor: creating and applying struct definitions, and turning on packing so padding matches the compiler's
- The Auto Create Structure feature in the decompiler
- Data Type Manager: BuiltInTypes, program-specific types, archives

**Exercise — Compile-then-Reverse (Pattern A)**:
Write a C program that uses:
```c
struct Endpoint {
    uint32_t ip;
    uint16_t port;
};
struct NetworkPacket {
    struct Endpoint src;
    struct Endpoint dst;
    uint8_t  protocol;
    uint8_t  flags;
    uint16_t payload_len;
    char     payload[64];
};
```
Create three functions:
1. One that fills a global `NetworkPacket`
2. One that fills a stack-allocated `NetworkPacket`
3. One that `malloc`s a `NetworkPacket` and fills it via pointer

Compile and load into Ghidra. Without applying struct types, the decompiler shows ugly offset arithmetic. Then:
1. Use the Structure Editor to define `NetworkPacket`
2. Apply it to each of the three variables
3. Watch the decompiler output transform — field names replace numeric offsets

**Key Insight**: Providing type information is the single most impactful thing you can do to improve Ghidra's output. This is the foundation of Pattern B.

**Book Reference**: Ch 8 (Data types, arrays, structs, alignment/padding)

---

## Module 6: Navigation Mastery — XREFs, Graphs, and Search

**Goal**: Use cross-references, graphs, and search to navigate large binaries efficiently.

**Pattern Transition**: This module begins the shift from Pattern A to **Pattern B (Progressive Annotation)**. You'll work with binaries where you *don't* have the source code.

**Topics**:
- Cross-references (XREFs): code and data references
- The References window and XREF annotations in the Listing
- Following XREFs forward (from) and backward (to)
- Function Call Graphs: understanding call chains
- Function Graphs: basic blocks and control flow
- Thunk functions and their role in dynamic linking
- Search: Memory search, String search, For Instruction Patterns, For Direct References (finds pointers Ghidra missed)

**Exercise — Progressive Annotation (Pattern B)**:
Use `mini_server_stripped`, built from this module's `mini_server.c`, without reading the source first. The unstripped build is the answer key. Once you're done, try the same steps on something with no answer key: a small open-source CLI tool, compiled without debug info and stripped.

Your task:
1. Start at `_start`, follow execution to `__libc_start_main`, identify `main`
2. From `main`, enumerate all functions it calls directly
3. For each called function, read the decompiler output and give it a meaningful name (L to rename)
4. Find strings used by the program, follow their XREFs to the functions that use them
5. Build a mental map: draw the Function Call Graph by hand, annotating what each function does
6. For at least one function, retype the parameters based on how they're used (Ctrl-L)

**Key Insight**: Strings are your best friend in unknown binaries. Error messages, format strings, filenames, and URLs all provide semantic context that guides your analysis.

**Book Reference**: Ch 9 (Cross-references), Ch 10 (Graph views), Ch 6 (Search features)

---

## Module 7: The Decompiler — Your Most Powerful Lens

**Goal**: Master the decompiler workflow — the iterative process of feeding Ghidra information to improve its output.

**Topics**:
- How the decompiler works: binary → p-code → C (independent from the Listing)
- Why the Listing and Decompiler sometimes disagree
- Decompiler analysis options (Edit > Tool Options > Decompiler > Analysis):
  - Eliminate unreachable code
  - Simplify predication
  - Recover for-loops
- The iterative improvement workflow:
  1. Read decompiler output
  2. Correct function signatures (Edit Function Signature for the function itself, Override Signature for a single call)
  3. Retype variables (Ctrl-L)
  4. Rename variables (L)
  5. Apply struct types
  6. Repeat — each change propagates and improves other parts
- Highlighting slices: forward slice (what does this variable affect?) and backward slice (what contributes to this value?)
- Non-returning functions and how they affect decompilation

**Exercise — Progressive Annotation (Pattern B)**:
Use the stripped `crypto_tool`, a small block cipher with CBC mode. Starting from the raw decompiler output:

1. Count the `uVar` / `param_` variables in `main` — this is your baseline
2. Look at format strings in `printf`/`puts` calls — they tell you types and names
3. Give the program's own functions correct signatures, starting with the hex printer. Ghidra already knows the library ones
4. Rebuild the cipher's context struct from its offsets and apply it
5. Rename and retype all variables based on what you've learned
6. Compare your final decompiler output to the function's actual behavior

Document the before/after. The transformation should be dramatic — from unreadable type casts and `uVar` soup to clean, almost-source-level C.

**Book Reference**: Ch 19 (The Decompiler — the `do_math` example is the canonical walkthrough)

---

## Module 8: Compiler Fingerprints — What the Compiler Left Behind

**Goal**: Recognize how different compilers and optimization levels transform code, so you aren't confused by compiler artifacts.

**Topics**:
- Optimization effects: `-O0` vs `-O2` (function inlining, constant propagation, dead code elimination)
- GCC vs. Clang differences in code generation
- The `_start` → `__libc_start_main` → `main` chain in GCC Linux binaries
- Finding `main` in a stripped binary (first argument to `__libc_start_main`)
- C++ artifacts: name mangling (Intel/Itanium scheme: `_ZN8SubClass6vfunc1Ev`), vtables, RTTI
- Using `c++filt` to demangle names, and Ghidra's built-in demangling
- Reading the compiler version from the `.comment` section
- Recognizing common patterns: switch tables vs. compare trees, conditional moves, modulo via multiplication. Several of these show up at `-O0` too
- Function ID (FidDb): how Ghidra identifies library functions by fingerprint, and why it doesn't help with glibc until you build a database

**Exercise — Compile-then-Reverse (Pattern A), escalating to Pattern B**:
Part 1 (Pattern A): Write a C program with a dense and a sparse switch, a ternary and an equivalent `if`, and a modulo by a constant and by a variable. Compile with GCC at `-O0`, `-O1`, `-O2`, `-O3`. Load all four into Ghidra. Document how each construct is compiled at each level.

Part 2 (Pattern B, optional; not in the module text): Download a small, stripped, real-world ELF binary (e.g., a statically compiled Go binary, or a Rust CLI tool). Can you identify what compiler produced it? Clues:
- Mangled symbol names → C++ (GCC/Clang)
- `.gopclntab` section → Go
- Rust-style panic strings → Rust
- Identify `main` using the `_start` technique

**Book Reference**: Ch 20 (Compiler variations, function inlining, C++ name mangling, RTTI, finding `main`), Ch 13 (Function ID)

---

## Module 9: Scripting Ghidra — Automating Analysis

**Goal**: Write Ghidra scripts that automate repetitive analysis tasks.

**Pattern Transition**: This module introduces **Pattern C (Script-driven Exploration)**. Manual analysis doesn't scale to binaries with hundreds of functions.

**Topics**:
- The Script Manager window and script directories
- GhidraScript base class: `currentProgram`, `currentAddress`, `currentLocation`, `monitor`
- Flat API (FlatProgramAPI) vs. Program API
- Key APIs:
  - Navigation: `toAddr()`, `goTo()`
  - Functions: `getFirstFunction()`, `getFunctionAfter()`, `getGlobalFunctions()`, `getFunctionAt()`
  - Instructions: `getFirstInstruction()`, `getInstructionAfter()`, `getMnemonicString()`
  - Cross-references: `getReferencesFrom()`, `getReferencesTo()`
  - Memory: `getByte()`, `getBytes()`, `getInt()`
  - Search: `find()`, `findBytes()`
  - Labels: `createLabel()`, `getSymbolAt()`
  - UI: `println()`, `popup()`, `askString()`, `askYesNo()`
- PyGhidra (`# @runtime PyGhidra`): writing scripts in Python 3, started with `support/pyghidraRun`
- Thunks: why looking up an imported function by name finds no callers
- Java vs. Python trade-offs for Ghidra scripting

**Exercise — Script-driven Exploration (Pattern C)**:
Study, run, and modify three scripts, each building on concepts from the previous. `script_target.c` contains something for each of them to find:

**Script 1 — Function Census** (Java):
Enumerate all functions, print name + address + instruction count + whether it has any callers. This reveals "orphan" functions that nothing calls (possibly dead code or callbacks).

**Script 2 — Dangerous Function Finder** (Java):
Search for all calls to known-dangerous functions (`strcpy`, `sprintf`, `gets`, `strcat`). For each call site, print the calling function name, address, and a note about the vulnerability risk. The calls go to thunks, not to the library functions, so the script has to look there.

**Script 3 — String Decoder** (Python/PyGhidra):
Given a binary that XOR-encodes its strings with a single byte key, write a script that:
1. Reads the program's data sections and splits them at zero bytes
2. Tries every single-byte XOR key
3. Scores the results by how much they look like text, because checking for printable characters alone gives hundreds of false positives

**Book Reference**: Ch 14 (Scripting — all 5 progressive examples), Ch 13 (PyGhidra CVE lookup example)

---

## Module 10: Scaling Up — Headless Mode and Batch Analysis

**Goal**: Use Ghidra's headless analyzer for automated, large-scale binary analysis.

**Topics**:
- `analyzeHeadless` command syntax: project, import vs. process mode
- Key options: `-import`, `-process`, `-recursive`, `-preScript`, `-postScript`
- Processor and compiler spec options: `-processor`, `-cspec`, `-loader`
- Batch processing: analyzing a directory of binaries
- Practical use case: building a FidDb from a library (e.g., `libc.a`)
- Script arguments and how `askXxx()` uses them
- Python scripts: `pyghidraRun -H` instead of `analyzeHeadless`
- Combining headless mode with scripts from Module 9

**Exercise — Script-driven Exploration (Pattern C)**:
Batch analysis project:
1. Collect 5-10 small ELF binaries (mix of stripped and unstripped). The module's Makefile gathers six from earlier modules
2. Run a headless postScript (`batch_audit.java`) that counts functions, dangerous calls, and interesting strings in each binary
3. Run `analyzeHeadless` in import mode with `-recursive` on the directory
4. Aggregate the results: which binaries have the most dangerous function calls?
5. Prioritize: if you had limited time, which binary would you analyze first?

**Book Reference**: Ch 16 (Headless Ghidra — the HeadlessSimpleROP example, batch FidDb creation)

---

## Module 11: Diffing and Comparison — Leveraging Prior Work

**Goal**: Compare binaries and functions to identify changes, reuse prior analysis, and detect known code in unknown binaries.

**Pattern Transition**: This module introduces **Pattern D (Compare and Detect)**.

**Topics**:
- Program Diff: comparing two binaries with the same layout, address by address
  - Diff details: function diffs, label diffs, comment diffs
  - Apply Selection (F3), and why to set Bytes to Ignore first
- Version Tracking: matching functions between releases when addresses have moved
  - Correlators, matches, and markup
  - Automatic Version Tracking, and why the unmatched functions are the interesting ones
- Function Comparison: side-by-side function analysis
  - Listing view vs. Decompiler view
  - Ignoring byte, constant, and register differences
  - Applying names and signatures from one function to another
- BSim: behavioral similarity analysis
  - How it works: behavioral signatures based on control flow and data usage (not raw bytes)
  - When byte-level comparison fails (recompilation, optimization changes, obfuscation)
  - Setting up a BSim database and querying it

**Exercise — Compare and Detect (Pattern D)**:
Write a C program with a crypto function (an XOR cipher). Build three stripped binaries:
1. Version 1: original
2. Version 1 rekeyed: the same source with a different key, so every address stays the same
3. Version 2: a new release with a different key, an extra function, and small fixes, so most addresses move

Then:
1. Annotate Version 1
2. Use Program Diff on the rekeyed build: find the changed key bytes, and copy your names across without copying the old key
3. Try Program Diff on Version 2 and see why it's no use there
4. Use Version Tracking to carry your names to Version 2
5. Use Function Comparison to read the functions it couldn't match, and identify what changed

Bonus: If BSim is available, generate behavioral signatures for both crypto functions and query one against the other. Observe that BSim finds the match even though the raw bytes differ.

**Book Reference**: Ch 23 (Program Diff walkthrough, Function Comparison, BSim)

---

## Module 12: Obfuscation, Emulation, and Patching

**Goal**: Analyze binaries that actively resist reverse engineering. Use emulation and patching to defeat anti-analysis techniques.

**Pattern Transition**: This module introduces **Pattern E (Break the Crackme)**.

**Topics**:
- Anti-static analysis techniques:
  - Packing (compressed/encrypted binaries with a stub)
  - Control-flow obfuscation (opaque predicates, dispatcher loops, computed jumps)
  - Junk code insertion
  - Instruction substitution (`MOV EAX, 0` → `XOR EAX, EAX`)
  - String obfuscation (XOR encoding, Base64, custom ciphers)
  - API hashing and indirection
  - Symbol stripping
- Static deobfuscation in Ghidra:
  - Unpacking: recognizing packed binaries, extracting the real code
  - Navigating obfuscated control flow
  - Using scripts to decode strings at scale
- Ghidra's emulator:
  - `PcodeEmulator` for running code snippets within Ghidra (`EmulatorHelper`, used in older material, is deprecated since 12.1)
  - Emulating a function to extract its output without running the binary
  - The DEF CON CTF XOR-decode example from Ch 14
- Binary patching:
  - Planning a patch: determine what to change, where, and how
  - Byte Viewer (Window > Bytes): hex editing with Edit Mode
  - The built-in assembler: right-click → Patch Instruction
  - Handling size mismatches: NOP padding for shorter replacements, code caves for longer ones
  - Exporting: File > Export Program → Original File format (Raw Bytes doesn't give you a runnable ELF)
  - Scripted patching: `clearListing()` + `setBytes()`

**Exercise — Break the Crackme (Pattern E)**:
Build a crackme binary (or use one from crackmes.one):

**Crackme design** (if building your own):
```
1. Program checks if a debugger is attached (anti-debug)
2. XOR-decodes a key string at runtime
3. Validates user input against the decoded key
4. Uses an opaque predicate (always-true condition) to confuse the graph
5. On success, prints a flag
```

Your task:
1. Load into Ghidra. The Function Graph will look confusing — identify the opaque predicate
2. Find the XOR-decode routine. Use emulation or a script to extract the key without running the binary
3. Identify the anti-debug check. Patch the branch after it (`JZ` → `JMP`), or make the check return 0
4. Export the patched binary and verify it under a debugger, where the original refuses to run
5. Write up your analysis: how long did it take? What was your process?

**Book Reference**: Ch 21 (Obfuscation — anti-static techniques, static deobfuscation, emulation), Ch 22 (Patching — Byte Viewer, assembler, oversized patches, exporting)

---

## Module 13: Recognizing Algorithms — Crypto, Hashes, and Encodings

**Goal**: Identify standard algorithms at a glance, so that you can look them up instead of analyzing them.

**Topics**:
- Three kinds of evidence: magic constants, tables, and the shape of the code
- Constants for CRC-32, FNV-1a, MD5, SHA-1, SHA-256, TEA, AES, and ChaCha20
- Shapes: table-driven CRC, multiplicative hashes, Base64, RC4
- Encoding, checksum, hash, or encryption? Telling the role from the inputs and outputs
- Hashed names (the idea behind API hashing) and how to reverse them with a wordlist
- Verifying a guess by reimplementing it
- Functions Ghidra didn't create: `LAB_` instead of `FUN_`, and the F key

**Exercise — The Algorithm Box**:
A stripped, optimized program (`algo_box`) with four algorithms, each recognizable in a different way:
1. Find `main` and create the function
2. Run `FindConstants.java`. It finds FNV-1a and CRC-32, and misses the rest
3. Identify RC4 by its shape, and Base64 in spite of its modified alphabet
4. Recover the three hidden command names from their hashes, with a wordlist
5. Decrypt the built-in message in Python

**Book Reference**: Ch 14 (Scripting). The book has no chapter on this topic.

---

## Module 14: Dynamic Analysis — Letting the Program Do the Work

**Goal**: Use `strace` and GDB to answer the questions that reading can't, and bring the answers back into Ghidra.

**Topics**:
- Safety: disposable VM, no network, and why tracing tools don't contain anything
- What static and dynamic analysis each miss
- `strace` for a first overview
- Ten GDB commands
- Converting between Ghidra's addresses and runtime addresses
- Where to put breakpoints: library calls, returns, indirect calls
- Paths that don't run, and programs that notice a debugger
- Ghidra's own Debugger tool (pointer to its built-in course)

**Exercise — Runtime Only**:
A stripped program (`runtime_target`) whose key comes from a 5000-round loop:
1. Read it first, and list what can't be worked out by reading. Fix a signature that makes the decompiler drop the whole calculation
2. Use `strace` to find the file it opens
3. Use GDB to read the key, a decoded string, and the target of an indirect call
4. Force the path that a normal run doesn't take, in two ways
5. Write the results back into Ghidra

**Book Reference**: Ch 21 (emulation, as the alternative to running the code)

---

## Module 15: Capstone — Real-World Binary Analysis

**Goal**: Apply everything to analyze a real binary that you have never seen before.

**All Patterns Combined**: This module uses every pattern as needed. You choose the right technique for each situation.

**Topics**:
- The professional analysis workflow:
  1. Reconnaissance (Module 2): `file`, `strings`, `readelf`, classification
  2. Initial Ghidra analysis: import, accept defaults, orient yourself
  3. Find `main` (Module 8): `_start` chain or symbol lookup
  4. Triage: read `main` and its immediate callees in the decompiler
  5. String-guided exploration: find interesting strings, follow XREFs
  6. Deep analysis: annotate key functions (rename, retype, comment)
  7. Scripted analysis: run dangerous-function finder, string decoder
  8. If obfuscated: deobfuscate, emulate, patch as needed
  9. Confirm in a VM what you worked out by reading (Module 14)
  10. Document findings

**Exercise — The Practice Sample**:
A harmless, purpose-built program (`field_sample`) with the parts of a small backdoor and none of its abilities. It comes with a full answer key and an example report:
1. Decode a configuration protected with a 4-byte XOR key, and rebuild its struct
2. Find a timing check that silently damages the key
3. Document the format of its task files, and map its command table
4. Find a stack buffer overflow that the scripts from Module 9 don't report
5. Prove the analysis by writing a script that creates valid task files

**Exercise Options** (choose based on interest, after the practice sample):

**Option A — Malware Analysis** (recommended for the stated goal):
Download a known malware sample from MalwareBazaar (in a VM/container!). Choose something classified as a simple backdoor or RAT with available write-ups you can check your work against.
1. Perform full reconnaissance
2. Identify anti-analysis techniques used
3. Map the malware's capabilities (C2 communication, persistence, data exfiltration)
4. Write a brief analysis report: IOCs, behavioral summary, network indicators

**Option B — CTF Challenge**:
Pick an RE challenge from a past CTF (picoCTF, CSAW, OverTheWire). Solve it using only Ghidra and the techniques from this guide.

**Option C — Patch Analysis**:
Download two versions of an open-source binary (e.g., before and after a security fix). Use Version Tracking and Function Comparison to find the patched vulnerability. Write up what was vulnerable and how it was fixed.

**Book Reference**: All chapters. This is the integration point.

---

## The Rust Track (Modules R1 to R5)

**Goal**: Transfer the skills from C to Rust, which is increasingly common in malware. No knowledge of the language is required.

**Why Rust first**: Its binaries differ from C in every respect that matters to an analyst (startup, text, error handling, dispatch, library code), and the compiler is free and easy to pin to one version. Go and C++ would be the next candidates.

**Design decisions**:
- One pinned compiler version. Rust doesn't guarantee its memory layout, so the lessons say which facts are stable ideas and which belong to version 1.100
- `opt-level=s` instead of the usual 3, so that loops stay readable. Module R4 shows what 3 does to them
- Functions are marked `#[inline(never)]`, so there's something to find. The lessons say so, because real programs don't do that
- Every exercise has a stripped build to work on, and a named one to check against. The named builds become the Function ID library for the capstone
- The scripts are part of the lessons. Each one automates a method that the lesson explains

| Module | Topics | Exercise | Scripts |
|--------|--------|----------|---------|
| R1 | Static standard library, `lang_start`, panic locations, calls through pointers, functions that run together | `ledger`: find the real `main` and five functions | `FindRustSource.java` |
| R2 | `&str` and slices, format templates, comparisons as integers, `String` | `phrasebook`: recover five hidden commands | `FindRustText.java` |
| R3 | Tags and niches, `Option`, `Result`, `?`, jump tables, names from `Debug`, field order | `telegram`: document a message format and its errors | `ApplyJumpTable.java` |
| R4 | Trait objects and vtables, monomorphization, closures, iterators, vectorized loops | `workshop`: resolve every indirect call | `FindVtables.java` |
| R5 | Function ID for the standard library, weighing clues, `panic=abort` | `courier`: a harmless practice sample with a full answer key | All of the above |

**Book Reference**: Ch 8 (data types), Ch 13 (Function ID), Ch 19 (decompiler), Ch 20 (compiler variations)

---

## Appendix: Key Ghidra Hotkeys

| Hotkey | Action |
|--------|--------|
| G | Go to address/label |
| L | Rename (label/variable/function) |
| Ctrl-L | Retype (change data type) |
| ; | Set comment (opens on the EOL tab) |
| *(no default)* | Set plate comment: right-click > Comments > Set Plate Comment |
| D | Disassemble |
| C | Clear code bytes |
| F | Create function |
| T | Choose data type |
| [ | Create array |
| Shift-[ | Create structure |
| S | Search memory |
| *(no default)* | Search for scalar: Search > For Scalars |
| Ctrl-Shift-G | Patch instruction |
| 2 | View Program Differences |
| F3 | Apply selected differences |
| Alt-Left / Alt-Right | Navigate back / forward |

## Appendix: Recommended Reading Order in "The Ghidra Book"

The book is 23 chapters across 5 parts. For this guide's goals, prioritize in this order:

**Read first** (foundations):
- Ch 1: Disassembly Theory
- Ch 2-3: Binary Classification
- Ch 4-5: Ghidra Projects and CodeBrowser
- Ch 6-7: Disassembly Navigation

**Read second** (core RE skills):
- Ch 8: Data Types and Structures
- Ch 9: Cross-References
- Ch 10: Graphs
- Ch 19: The Decompiler
- Ch 20: Compiler Variations

**Read third** (automation and scaling):
- Ch 13: Extending Ghidra's Worldview (FidDb, data type archives)
- Ch 14: Scripting
- Ch 16: Headless Analysis

**Read fourth** (advanced):
- Ch 21: Obfuscation and Emulation
- Ch 22: Patching
- Ch 23: Diffing, Function Comparison, BSim

**Skip for now** (extension development):
- Ch 11-12: Collaboration, Ghidra Server
- Ch 15: Eclipse/IDE integration
- Ch 17: Custom Loaders
- Ch 18: Processor Modules / SLEIGH
