# Ghidra Journey — Project Instructions

## What This Is
A modular, self-paced learning guide for Ghidra and binary reverse engineering.
Target: adult self-learners with basic C and assembly familiarity.
Goal: real malware and obfuscated binary analysis on Linux x86-64.

## Content Guidelines
- All explanations must be original. Do not copy or closely paraphrase from "The Ghidra Book" or other sources.
- Reference the book by chapter number for further reading, never reproduce its text.
- Explain concepts in your own framing — use different examples, different metaphors, different ordering.
- Exercise binaries are original programs purpose-built for each module: C in Modules 0 to 15, Rust in the Rust track (R1 to R5).

## File Structure
```
modules/
  00-setup/
    README.md          # Module content
    exercises/         # C source files for exercises
  01-disassembly/
    README.md
    exercises/
  ...
  R1-rust-runtime/     # Rust track, R1 to R5. Builds on Module 9
    README.md
    exercises/         # Rust source files
  ...
rust-toolchain.toml    # Pins the Rust version that the R modules describe
PLAN.md                # Curriculum overview
CLAUDE.md              # This file
```

## Writing Style
- Direct, conversational tone. No academic formality.
- Lead with "why this matters" before "how it works."
- Every concept gets a concrete exercise — no theory-only sections.
- Use fenced code blocks for all commands, assembly, and C code.
- Mark Ghidra UI paths with arrows: Edit > Tool Options > Listing Fields
- Hotkeys in parentheses on first mention: rename (L), retype (Ctrl-L)

## Code Conventions
- All exercise C files compile with GCC on Linux x86-64
- Include a Makefile in each exercises/ directory
- Compilation flags must be explicit — never rely on defaults
- Comments in C files explain what concept the code is designed to teach
- No external dependencies — libc only

### Rust Track (R1 to R5)
- Call `rustc` directly from the Makefile. No Cargo, no crates, standard library only
- The compiler version is pinned in `rust-toolchain.toml`. After changing it, collect every address and every decompiler excerpt in the R modules again. The memory layout and the format templates can change with each version
- Each exercise builds a stripped program to analyze, and a `_named` one with the same code to check against

## Module README Format
```markdown
# Module N: Title          (Rust track: # Module RN: Title)

## Why This Matters
[1-2 paragraphs connecting to the goal of malware analysis]

## Concepts
[Explanations with inline examples]

## Exercise: [Name]
[Step-by-step instructions]

### What to Build
[C source code or description]

### What to Do in Ghidra
[Numbered steps]

### Check Your Understanding
[Questions or expected observations]

## Further Reading
- The Ghidra Book, Chapter X
```

## Git
- Default branch: main
- Commit messages: concise, imperative mood, focus on "why"
- Never commit the source PDF
- .gitignore: *.pdf, *.o, exercise binaries, Ghidra project files
