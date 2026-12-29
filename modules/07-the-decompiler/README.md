# Module 7: The Decompiler — Your Most Powerful Lens

## Why This Matters

The Decompiler is the feature most people use Ghidra for. A plain disassembler shows you assembly; Ghidra also shows you something resembling the original C code. But "resembling" is the key word — the raw decompiler output is often full of casts, unnamed variables, and confusing type widths. It's technically correct but hard to read.

The skill isn't reading the decompiler. The skill is **improving it**. Every time you rename a variable, retype a parameter, or apply a struct definition, the decompiler re-analyzes the function and produces better output. Analysis is an iterative dialogue between you and the decompiler: you provide information, it provides better code, which helps you provide more information. Professional analysts spend most of their time in this loop.

## How the Decompiler Works

The Decompiler doesn't just reverse the assembly back to C. It operates through an independent pipeline:

1. **Lift** the architecture-specific instructions into **p-code** — Ghidra's intermediate representation that's independent of any specific CPU
2. **Analyze** the p-code: propagate types, eliminate dead code, recover loops and conditionals, simplify expressions
3. **Emit** C-like output from the analyzed p-code

This is why the Decompiler sometimes disagrees with what you see in the Listing. The Listing shows the raw instructions; the Decompiler shows an interpretation after optimization and simplification. When they disagree, the Listing is ground truth.

### P-Code

You rarely need to look at p-code directly, but understanding it exists explains some Ghidra behavior. P-code is a register-transfer language with operations like `COPY`, `INT_ADD`, `LOAD`, `STORE`, `BRANCH`, `CALL`. It abstracts away register names and instruction encodings, letting Ghidra's analysis work the same way on x86, ARM, MIPS, or any other supported architecture.

To see it, turn on the Listing's PCode field: click the **Edit the Listing fields** button in the Listing toolbar, choose the **Instruction/Data** tab, right-click the **PCode** field, and select Enable Field. Every instruction now shows its p-code underneath. Look at a `CMP` once and you'll see why the decompiler has so much to clean up. Then disable it again, because it makes the Listing very long.

## The Iterative Improvement Workflow

This is the core of professional Ghidra analysis. Each step feeds information to the decompiler, which improves subsequent output.

### Step 1: Read the Raw Output

Start by reading the decompiler's initial attempt. It will have:
- `param_1`, `param_2`, ... for function parameters
- `uVar1`, `local_28`, etc. for local variables
- Casts everywhere: `*(uint32_t *)((long)param_1 + 4)`
- Generic types: `undefined8`, `undefined4`

This is your baseline. Note how many unnamed variables exist and where the output is hardest to read.

### Step 2: Correct Function Signatures

The highest-impact change is often correcting a function's signature. If Ghidra knows that a function takes a `const char *` and returns a `struct CryptoContext *`, that information flows into every place it's called.

Ghidra already knows the signatures of common library functions like `printf` and `malloc`. The ones that need you are the program's own. There are two commands, and they do different things:

- **Edit Function Signature** (right-click the function's name) changes the function itself. Every caller benefits. This is the one you want nearly all the time.
- **Override Signature** (right-click a call) changes how *one call site* is decompiled. Use it when a single call needs special treatment: an indirect call through a pointer, or a variadic function where Ghidra guessed the arguments wrong.

After you edit a signature, look at the callers again. Casts disappear, and types propagate to variables you haven't touched.

### Step 3: Retype Variables

Once you understand what a variable holds, change its type (Ctrl-L in the Decompiler). Common scenarios:
- A `long` that's actually a `char *` — retype it and string operations become clear
- A `void *` from `malloc` that's actually a `struct NetworkPacket *` — apply the struct
- An `int` that's actually a `uint8_t` — retype it and bitwise operations simplify

### Step 4: Rename Variables

After retyping, rename variables (L) to reflect their purpose. `param_1` → `password`, `local_28` → `key_buffer`, `uVar3` → `block_count`. This doesn't change the analysis but makes the code readable.

### Step 5: Apply Struct Types

As you learned in Module 5, applying struct definitions transforms offset arithmetic into field accesses. This often has cascading effects — once Ghidra knows a parameter is a `CryptoContext *`, it can type all the fields accessed through it.

### Step 6: Repeat

After each round of changes, re-read the decompiler output. Previous improvements often reveal new information — a variable's purpose becomes clear only after you've typed the function it's passed to. Keep iterating until the output reads like source code.

## Decompiler Analysis Options

The Decompiler has configurable analysis passes, accessible via Edit > Tool Options > Decompiler > Analysis. The important ones:

**Eliminate unreachable code**: Removes code paths that can never execute. Usually helpful, but sometimes hides intentional dead code (common in obfuscated malware).

**Simplify predication**: Collapses conditional moves and predicated instructions. Leave enabled.

**Recover for-loops**: Converts while-loop patterns back to for-loops when it can. Makes the output more idiomatic.

**Simplify extended integer operations**: Handles compiler-generated patterns for 64-bit operations on 32-bit code. Leave enabled for x86-64.

You rarely need to change these defaults. If the decompiler is producing strange output for a specific function, toggling these options may help.

## Highlighting Slices

Right-click a variable in the Decompiler and open the **Highlight** submenu:

**Forward Slice**: Highlights all code that this variable's value flows into — "what does this value affect?" Useful for tracing how user input propagates through a function.

**Backward Slice**: Highlights all code that contributes to this variable's value — "where does this value come from?" Useful for understanding how a result is computed.

Slicing is particularly valuable in large functions where scrolling through the entire decompiler output is impractical.

## Non-Returning Functions

Some functions never return (`exit`, `abort`, `__assert_fail`). If Ghidra doesn't know a function is non-returning, it may include unreachable code in the decompiler output after the call, making the logic confusing.

To fix this: right-click the function → Edit Function → check "No Return." The decompiler will remove the dead code after calls to this function.

## Exercise: Decompiler-Driven Crypto Analysis

### What to Build

```bash
cd modules/07-the-decompiler/exercises/
make
```

This compiles and strips `crypto_tool.c` — a program that implements a simple Feistel-like block cipher with CBC mode. The stripped binary has no function names, no variable names, nothing but code and strings.

### What to Do in Ghidra

Import `crypto_tool` (the stripped binary) and analyze with defaults. Your goal: transform the decompiler output from unreadable to source-level quality through iterative annotation.

**Task 1 — Establish a Baseline**:
1. Find `main` using the `_start` → `__libc_start_main` technique from Module 6
2. Read `main`'s decompiler output. Count the number of `uVar`, `local_`, and `param_` variables. Write down this number — it's your "before" metric
3. Identify the major function calls from `main`. Don't rename them yet — just note which addresses are called

**Task 2 — Start with Strings**:
1. Find `"Usage: %s <password> [message]\n"` in Defined Strings. Follow its XREF — this should confirm your identification of `main`
2. Find `"Ciphertext"` — it's a label passed to a hex-printing function. Follow the XREF to identify and rename that function. It's also called with the labels `"Key"` and `"IV"`, but you won't find those in Defined Strings: they're shorter than the minimum length Ghidra uses, so they show up as `DAT_` addresses. Go to one of them and use Data > string on it, and the call becomes readable
3. Find `"Error: data length %zu is not a multiple of %d"` — this is in an encryption or decryption function. Which one?
4. Find `"Verification: PASS"` / `"Verification: FAIL"` — these are in `main`. Use them as landmarks

**Task 3 — Correct the Program's Signatures**:
1. In `main`, look at the calls to `printf`, `calloc`, `memcmp`, and `strlen`. Hover over each name. Ghidra already has the right signatures, and that's where the few good types in `main` come from
2. Now do the same job for the program's own functions. Start with the hex-printing function from Task 2: use Edit Function Signature to give it a label (`char *`), a data pointer (`uchar *`), and a length (`size_t`), returning `void`
3. Do the encryption and decryption functions next. Work out what each parameter is from how `main` uses it
4. Re-read `main` after each change. Which one helped the most?

**Task 4 — Identify and Type the Crypto Context**:
1. Find the function that allocates and initializes a context (it calls `malloc`, then writes to offsets from the result)
2. Note the offsets used: they tell you the struct layout. Check your total against the size passed to `malloc` (0x20)
3. Create a `CryptoContext` struct in the Data Type Manager based on the offsets
4. Apply the struct to the relevant variables
5. Watch the decompiler transform — offset arithmetic becomes field names

**Task 5 — Annotate the Crypto Functions**:
1. Find the block encrypt function (called from a loop that processes BLOCK_SIZE bytes at a time)
2. Inside it, find the Feistel round function (called repeatedly with XOR operations)
3. Retype and rename all variables in these functions
4. Apply `const CryptoContext *` to the context parameter

**Task 6 — Measure Improvement**:
1. Go back to `main`. Count the unnamed variables again. How many remain?
2. Read the decompiler output for `main` now — can you follow the encrypt/decrypt workflow?
3. Pick the most complex function (the CBC encrypt or decrypt). Compare your annotated version to the raw output. The transformation should be dramatic

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

Addresses are from GCC 13. The names are the ones in the source.

- **Task 1**: `main` is `FUN_00101a7f`
- **Task 2**: `print_hex` is `001018e9`. The message with "data length" is in the encryption function (`00101672`), and the one with "ciphertext length" is in the decryption function (`001017ac`)
- **Task 3**: both take a context, an input buffer, a length, and an output buffer, and return 0 on success
- **Task 4**: `init_context` is `001019b9`. The struct is `key` (uchar[16], 0), `rounds` (uint, 0x10), `block_count` (uint, 0x14), and `iv` (uchar[8], 0x18). Total 0x20
- **Task 5**: block encrypt is `001014e5`, block decrypt is `001015a2`, and both call the round function at `001014a7`

</details>

### Check Your Understanding

- What was the single change that most improved the decompiler output? Was it function signatures, struct types, or variable renaming?

  <details>
  <summary>Answer</summary>

  For most people it's the struct. It turns every `*(undefined4 *)((long)pvVar1 + 0x10)` in several functions into a named field at once. Signatures come second and make the struct spread, because they carry its type into the callees. Renaming doesn't change what the decompiler understands, only what you do.

  </details>

- The Feistel round function uses bit rotations (`(x << 7) | (x >> 25)`). How did the decompiler show this before and after you applied the correct types?

  <details>
  <summary>Answer</summary>

  As `x << 7 | x >> 0x19`, before and after. C has no rotate operator, so that's how a rotation looks in C. 0x19 is 25, and 7 + 25 = 32: when the two shifts add up to the size of the value, it's a rotation. Several of them mixed with XOR and addition is a strong hint that you're looking at a cipher or a hash.

  </details>

- When you typed the context parameter as `CryptoContext *`, did the decompiler automatically figure out that fields like `ctx->rounds` are `uint32_t`? Or did you need to define the struct first?

  <details>
  <summary>Answer</summary>

  You have to define the struct first. Ghidra can't invent a field name. It can guess part of the layout, though: right-click the variable and choose Auto Create Structure, and Ghidra builds one from the offsets this function uses. You then fix the types and names.

  </details>

- If you give a function the wrong signature (wrong number or types of parameters), what happens to the decompiler output? (Try it — you can always undo with Ctrl-Z)

  <details>
  <summary>Answer</summary>

  With too few parameters, values the function uses seem to come from nowhere and show up as `in_RSI` or `in_EDX`. With too many, callers pass leftover register contents that make no sense. With a wrong return type, a result disappears or a meaningless one appears. Those are also the signs that Ghidra's *own* guess is wrong.

  </details>

- Why does iterative annotation work? What information does each step give the decompiler that it couldn't figure out on its own?

  <details>
  <summary>Answer</summary>

  The decompiler can only use what's in the binary, and types and names aren't. Every fact you add is one it couldn't know, and it applies that fact everywhere at once. That exposes the next thing worth fixing. A signature gives types to variables, the types show you field accesses, and the fields tell you what the function is for.

  </details>

## Further Reading

- The Ghidra Book, Chapter 19 (The Decompiler — the `do_math` example walkthrough, p-code, analysis options)
- The Ghidra Book, Chapter 8 (Data types — how type information drives decompilation quality)
