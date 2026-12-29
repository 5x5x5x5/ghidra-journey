# Module 4: Reading the Listing — Assembly in Ghidra

## Why This Matters

The Decompiler gets most of the attention, but the Listing is where the truth lives. The Decompiler is an *interpretation* of the machine code — sometimes it's wrong, sometimes it hides details, sometimes it's outright misleading. The assembly in the Listing is what the CPU actually executes. When the Decompiler's output doesn't make sense, you drop down to the Listing and read the instructions directly.

For malware analysis, attackers design obfuscation that specifically confuses decompilers. The Listing still shows you exactly what's happening, instruction by instruction. You don't need to become fluent in x86-64 overnight — but you need to recognize the common patterns that compilers produce for standard C constructs.

## Intel Syntax in Ghidra

Ghidra displays x86-64 in **Intel syntax** by default, which reads `DESTINATION, SOURCE`:

```
MOV RAX, RBX      ; copy RBX into RAX
ADD RCX, 0x10     ; add 16 to RCX
CMP EDX, 0x0      ; compare EDX with 0
```

This is the opposite of AT&T syntax (used by `objdump` by default and in GCC inline assembly), where source comes first. If you've read assembly in AT&T format before, just remember: Ghidra's operand order is reversed from what you're used to.

## Function Prologue and Epilogue

Almost every function compiled with `-O0` starts and ends the same way:

```
ENDBR64             ; marks a valid indirect-jump target (a CPU security feature)
PUSH RBP            ; save the caller's frame pointer
MOV  RBP, RSP       ; establish this function's frame
SUB  RSP, 0x30      ; allocate space for local variables
...                  ; function body
LEAVE               ; restore RSP and RBP (equivalent to MOV RSP,RBP + POP RBP)
RET                  ; return to caller
```

You can ignore `ENDBR64`. Ubuntu's GCC adds it to the start of every function, and it does nothing to your registers or memory.

The `SUB RSP, 0x30` line tells you how much stack space the function reserves for local variables. Ghidra tracks this and creates named stack variables (like `local_28`, `local_10`, etc.).

**Leaf functions skip a step.** A function that calls nothing else doesn't need to reserve anything. The System V ABI guarantees 128 bytes below RSP that nobody will overwrite, called the **red zone**, and leaf functions put their locals there. So you get no `SUB RSP`, and since RSP never moved, the function ends with `POP RBP` instead of `LEAVE`. All six pattern functions in this module's exercise are leaf functions. Don't conclude that a function has no locals because `SUB RSP` is missing.

At higher optimization levels, the compiler may skip the frame pointer entirely, using RSP-relative addressing instead. This is called **frame pointer omission** — the function runs slightly faster but is harder to read manually.

## The System V AMD64 Calling Convention

On Linux x86-64, functions receive their first six integer/pointer arguments in registers, in this order:

| Argument | Register |
|----------|----------|
| 1st | RDI |
| 2nd | RSI |
| 3rd | RDX |
| 4th | RCX |
| 5th | R8 |
| 6th | R9 |

Arguments beyond the sixth go on the stack. The return value goes in RAX (or RAX:RDX for 128-bit returns). Floating-point arguments use XMM0–XMM7 instead.

Ghidra knows this convention and labels parameters accordingly: `param_1` maps to RDI, `param_2` to RSI, and so on. When you see a function with a `param_7`, it's usually reading from the stack — the calling code pushed it there. (Floating-point arguments use their own registers, so a function with a mix of the two can pass more than six without touching the stack.)

## Six Patterns to Recognize

### 1. Conditionals: CMP + Conditional Jump

An `if/else` in C becomes a comparison followed by a conditional jump:

```
; if (celsius < 0)
CMP  dword ptr [RBP + local_c], 0x0
JNS  not_negative       ; jump if the result is NOT negative
; ... "freezing" code ...
not_negative:
; ... "else" code ...
```

Notice that the jump is the *opposite* of the C condition. The source says "if less than zero, do this." The assembly says "if not less than zero, skip this." Compilers do this constantly, because it lets the `if` body sit right after the test.

They also adjust constants. `celsius < 20` comes out as `CMP ..., 0x13` followed by `JG`: "skip if greater than 19." It's the same condition for integers, but you won't find a 20 anywhere in the listing.

The common conditional jumps:
- `JZ` / `JE` — jump if zero / jump if equal
- `JNZ` / `JNE` — jump if not zero / not equal
- `JL` / `JG` — jump if less / greater (signed)
- `JS` / `JNS` — jump if the result is negative / not negative
- `JC` / `JA` — jump if below / above (unsigned)

Where two mnemonics mean the same instruction, Ghidra picks one. You'll see `JZ`, `JNZ`, `JC`, and `JNC` where `objdump` prints `je`, `jne`, `jb`, and `jae`.

`TEST` is like `CMP` but does a bitwise AND instead of subtraction. `TEST EAX, EAX` is the canonical way to check if a value is zero — cheaper than `CMP EAX, 0`.

### 2. For Loops: Counter + Backward Jump

A `for` loop has three visible parts in assembly:
- **Initialization**: a `MOV` that sets the counter to its starting value
- **Condition check**: a `CMP` + conditional jump at the top (or bottom) of the loop
- **Backward jump**: a `JMP` or conditional jump that goes to a *lower* address — back to the top of the loop

In Ghidra's Listing, backward jumps have flow arrows pointing upward on the left side. When you see an upward arrow, you're looking at a loop.

### 3. Array Access: Base + Index × Scale

When code accesses `arr[i]`, the compiler computes the address as `base_address + i * element_size`. In assembly:

```
MOV  EAX, dword ptr [RBP + local_c]     ; load i
CDQE                                    ; sign-extend EAX to RAX
LEA  RDX, [RAX*0x4]                     ; i * 4 (4 bytes per int)
MOV  RAX, qword ptr [RBP + local_20]    ; load the array's address
ADD  RAX, RDX                           ; arr + i*4
MOV  EAX, dword ptr [RAX]               ; arr[i]
```

That's the `-O0` version when the array came in as a pointer. If the array is a local variable, its address is a fixed distance from RBP and everything folds into one instruction: `MOV EAX, dword ptr [RBP + RAX*0x4 + -0x40]`. Optimized code folds the first form too, into something like `[RDI + RAX*0x4]`.

The `*0x4` is the **scale factor** — it tells you the element size. `*0x1` means bytes/chars, `*0x4` means ints/floats, `*0x8` means pointers/longs/doubles.

### 4. Pointer Arithmetic: Dereference + Increment

A `while (*p)` loop over a string looks different from array indexing:

```
MOV  RAX, qword ptr [RBP + p_offset]   ; load pointer p
MOVZX EAX, byte ptr [RAX]              ; dereference: *p (zero-extended byte)
TEST AL, AL                             ; check if null terminator
JZ   end_of_loop                        ; exit if zero
```

The key difference: with arrays you see `base + index*scale`, with pointers you see a register loaded from memory, then dereferenced.

### 5. Short-Circuit Evaluation (&&, ||)

C's `&&` and `||` operators use short-circuit evaluation — the right side isn't evaluated if the left side determines the result. The compiler turns this into a chain of conditional jumps:

```
; if (x >= 0 && x < max_x)
CMP  dword ptr [RBP + x_offset], 0x0
JS   skip_second_check     ; x < 0? don't even check x < max_x
MOV  EAX, dword ptr [RBP + x_offset]
CMP  EAX, dword ptr [RBP + max_x_offset]
JGE  skip_second_check     ; x >= max_x? fail
; ... both conditions passed ...
```

For `||`, all but the last jump go to the *success* path: as soon as one side is true, there's nothing left to check. The last test works like an ordinary `if` and jumps to the failure path.

### 6. Stack-Passed Parameters

When a function call has more than 6 integer arguments, you'll see the extra ones pushed onto the stack before the `CALL`, last argument first:

```
PUSH 0x8                          ; 8th argument on stack
PUSH 0x7                          ; 7th argument on stack
MOV  R9D, 0x6                     ; 6th in R9
MOV  R8D, 0x5                     ; 5th in R8
MOV  ECX, 0x4                     ; 4th in RCX
MOV  EDX, 0x3                     ; 3rd in RDX
MOV  ESI, 0x2                     ; 2nd in RSI
MOV  EDI, 0x1                     ; 1st in RDI
CALL compute_weighted
```

When you see `PUSH` instructions right before a `CALL`, you're looking at stack-passed arguments. Some compilers and settings write them with `MOV [RSP + ...]` instead, which means the same thing.

### Hidden First Parameters: Struct Return

When a function returns a struct that's too large to fit in registers, the caller allocates stack space and passes a hidden pointer as the first argument (in RDI). The function fills in the struct through that pointer. With debug info, Ghidra knows what's going on and labels it `__return_storage_ptr__`. Without debug info, you'll see one more parameter than the source code shows, and it may not be listed where you'd expect. Trust the register (RDI), not the position in the parameter list.

## Ghidra's Stack Variable Names

Ghidra names stack variables by their distance from where RSP pointed **when the function was entered**, before anything was pushed. In a function that starts with `PUSH RBP; MOV RBP,RSP`, RBP ends up 8 bytes below that point, so the numbers are off by 8 from the offsets encoded in the instructions:

| Actual operand | What the Listing shows |
|----------------|------------------------|
| `[RBP + -0x4]` | `[RBP + local_c]` |
| `[RBP + -0x8]` | `[RBP + local_10]` |
| `[RBP + -0x20]` | `[RBP + local_28]` |

The Listing swaps in the names for you. To see the real offsets, go to Edit > Tool Options > Listing Fields > Operands Field and turn off **Markup Stack Variable References**.

`param_1` is the first function parameter (in RDI at entry, often copied to the stack right away at `-O0`).

These names are placeholders. Part of analysis is figuring out what each variable actually represents and renaming it (L). The offset numbers give you a clue about the stack layout — variables with adjacent offsets that add up to a struct's expected size might be fields of the same structure.

## Flow Arrows

The Listing draws arrows on the left margin to show control flow:

- **Solid arrows**: unconditional jumps
- **Dashed arrows**: conditional branches (they turn solid while your cursor is on them)
- **Upward arrows**: backward jumps — these indicate loops
- **Downward arrows**: forward jumps — these skip over code (if/else, early returns)

Color doesn't tell you the type of jump here. It tells you which arrows belong to the instruction under the cursor and which ones you've clicked. (The Function Graph is the view that colors branches by type.)

When a function has a tangled web of arrows, it's usually a complex conditional or a switch statement. The Function Graph (Module 3) gives a clearer picture in those cases.

## Exercise: Assembly Pattern Recognition

### What to Build

```bash
cd modules/04-reading-the-listing/exercises/
make
```

This compiles `asm_patterns.c` two ways:
- `asm_patterns_debug` — with `-g` (DWARF debug info included)
- `asm_patterns` — without debug info

The source contains six functions, each demonstrating one of the patterns above.

### What to Do in Ghidra

Import **both** binaries. Analyze with defaults. Work through them side by side — the debug build first, then repeat each task on the non-debug build.

**Task 1 — Prologue/Epilogue**:
1. Navigate to `classify_temp` in the debug build
2. Identify the prologue: `ENDBR64`, `PUSH RBP`, `MOV RBP, RSP`. There's no `SUB RSP`. Where does the function keep its copy of `celsius`?
3. Find the `POP RBP` + `RET` at the end
4. Now look at `main`, which does call other functions. How much stack space does it reserve? How does it end?

**Task 2 — Branching**:
1. Still in `classify_temp`, find the `CMP` instructions
2. What values is it comparing against? The source says 0, 20, and 35. Explain the difference, then check what the Decompiler shows
3. Trace each conditional jump — which branch leads to "freezing", which to "cold", etc.?
4. Open the Function Graph. Match each basic block to a line of the source

**Task 3 — Array Loop**:
1. Navigate to `sum_above_threshold`
2. Find the loop variable (the counter). What's its initial value? What's the comparison?
3. Find the array access — look for `LEA RDX, [RAX*0x4]`, then an `ADD`, then a load. What's the scale factor?
4. Find the backward jump that creates the loop
5. In `main`, find a loop that uses the one-instruction form, `[RBP + RAX*0x4 + ...]`. Why can `main` do that when `sum_above_threshold` can't?

**Task 4 — Pointer Loop**:
1. Navigate to `count_char`
2. Find where the pointer is dereferenced (a `MOVZX` from a byte)
3. Find where the pointer is incremented (an `ADD` or `LEA` that adds 1)
4. Compare the assembly pattern to Task 3's array access — how does the compiler treat arrays differently from pointers?

**Task 5 — Short-Circuit**:
1. Navigate to `is_valid_coordinate`
2. Find the chain of conditional jumps for the `&&` condition
3. How many jumps does the compiler use for `(x >= 0 && x < max_x) && (y >= 0 && y < max_y)`?
4. Now find the `||` check for the sentinel values — where does each of its two jumps go?

**Task 6 — Stack Parameters**:
1. In `main`, find the `CALL` to `compute_weighted`
2. Look at the setup code before the call. Which arguments go in registers? Which go on the stack?
3. Navigate into `compute_weighted`. Find where it reads the 7th and 8th parameters — they come from above the frame pointer, in the caller's frame. The Listing shows them as `[RBP + Stack[0x8]]` and `[RBP + Stack[0x10]]`, and the Decompiler as `param_7` and `param_8`
4. Compare this to a call with fewer arguments (like `classify_temp`) — notice how that call only uses RDI

**Task 7 — Struct Return**:
1. In `main`, find the `CALL` to `make_point`
2. Look at the arguments. How many does the source show? (3: x, y, z) How many does the assembly show? (4: the hidden return pointer in RDI, plus x, y, z in XMM0, XMM1, and XMM2)
3. Navigate into `make_point`. In the debug build, the Decompiler names the return buffer `__return_storage_ptr__`. In the non-debug build, find the parameter that every write goes through. Where in the parameter list did Ghidra put it?

**Task 8 — Debug vs. No Debug**:
1. Switch to the `asm_patterns` binary (no debug info)
2. Navigate to the same functions. Compare the addresses with the debug build. They're identical: `-g` adds extra sections that describe the code, and doesn't change the code itself
3. What variable names does Ghidra assign? (`local_XX` instead of the source names)
4. Match three `local_XX` names to the source names in the debug build. Remember the off-by-8 rule

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Task 1**: `classify_temp` stores `celsius` at `[RBP - 0x4]`, below the stack pointer, in the red zone. `main` reserves `0xc0` (192) bytes and ends with `LEAVE` and `RET`
- **Task 2**: 0, `0x13` (19), and `0x22` (34). For whole numbers, `celsius < 20` and `celsius <= 19` are the same thing. The jumps are `JNS`, `JG`, and `JG`, the opposite of the source, because they jump *over* the `return`
- **Task 3**: the counter starts at 0, and the scale factor is 4. The backward jump is a `JL`. `main` can use the one-instruction form because its array sits at a fixed distance from RBP. `sum_above_threshold` gets a pointer, and has to load that first
- **Task 5**: four jumps for the `&&` chain (`JS`, `JGE`, `JS`, `JGE`), all to the same place. In the `||`, the `JZ` goes to `return -1`, and the `JNZ` skips over it to `return 0`
- **Task 6**: six arguments in registers, two pushed. The eighth is pushed first
- **Task 7**: as `param_4`, at the end. The three doubles go in XMM registers, and Ghidra numbered those first, even though the pointer is the first argument in the calling convention

</details>

### Check Your Understanding

- What's the difference between `CMP` and `TEST`? When does the compiler use each?

  <details>
  <summary>Answer</summary>

  `CMP` subtracts and throws the result away. `TEST` does an AND and throws the result away. Both only set flags. `CMP` compares two values. `TEST EAX, EAX` is the usual way to ask "is it zero?" or "is it negative?", and `TEST` with a constant checks single bits.

  </details>

- When you see `[RBP + RAX*0x4 + offset]`, what does the `*0x4` tell you about the data type?

  <details>
  <summary>Answer</summary>

  Each element is 4 bytes, so `int`, `unsigned int`, or `float`. Look at the next instruction to tell them apart: a float is loaded into an XMM register.

  </details>

- How can you tell a loop from an if/else by looking at jump directions in the Listing?

  <details>
  <summary>Answer</summary>

  A loop has a jump to a **lower** address. An if/else only jumps forward. Many loops also start with a forward jump, straight to the check at the bottom, so look for the pair.

  </details>

- Why does `make_point` have a hidden first parameter? Where does that parameter come from?

  <details>
  <summary>Answer</summary>

  `struct Point` is 24 bytes. Structs over 16 bytes don't fit in the return registers, so the caller reserves the space and passes its address as a hidden first argument, in RDI. `make_point` fills it in and returns the same address in RAX.

  </details>

- A function has `SUB RSP, 0x80` in its prologue. Roughly how many local variables might it have?

  <details>
  <summary>Answer</summary>

  That's 128 bytes: up to 32 ints, or 16 pointers, or one large buffer. It's an upper limit, not a count. Padding, the stack canary, and saved arguments take space too. Count the distinct `local_` offsets to get closer.

  </details>

- In the non-debug build, Ghidra still correctly identifies all six functions. Why? (Hint: the binary isn't stripped — symbols are still present. What would change if you stripped it?)

  <details>
  <summary>Answer</summary>

  Debug information (`-g`) and symbols are separate things. Without `-g` you lose variable names and types, but function names are in the symbol table, and that's still there. After `strip` the names would become `FUN_...`. Ghidra would still find the functions themselves, by following the calls from `main`.

  </details>

## Further Reading

- The Ghidra Book, Chapter 5 (Listing window, field formatters)
- The Ghidra Book, Chapter 6 (Stack frames, calling conventions, parameter identification)
- The Ghidra Book, Chapter 7 (Navigation and cross-references in the Listing)
