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
PUSH RBP            ; save the caller's frame pointer
MOV  RBP, RSP       ; establish this function's frame
SUB  RSP, 0x30      ; allocate space for local variables
...                  ; function body
LEAVE               ; restore RSP and RBP (equivalent to MOV RSP,RBP + POP RBP)
RET                  ; return to caller
```

The `SUB RSP, 0x30` line tells you how much stack space the function uses for local variables. Ghidra automatically parses this and creates named stack variables at negative offsets from RBP (like `local_28`, `local_10`, etc.).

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

Ghidra knows this convention and labels parameters accordingly: `param_1` maps to RDI, `param_2` to RSI, and so on. When you see a function with a `param_7`, you know it's reading from the stack — the calling code pushed it there.

## Six Patterns to Recognize

### 1. Conditionals: CMP + Conditional Jump

An `if/else` in C becomes a comparison followed by a conditional jump:

```
CMP  dword ptr [RBP + local_var], 0x0
JL   label_negative     ; jump if less than (signed)
; ... "else" or "else if" code ...
```

The common conditional jumps:
- `JZ` / `JE` — jump if zero / jump if equal
- `JNZ` / `JNE` — jump if not zero / not equal
- `JL` / `JG` — jump if less / greater (signed)
- `JB` / `JA` — jump if below / above (unsigned)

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
MOV  EAX, dword ptr [RBP + i_offset]    ; load i
CDQE                                      ; sign-extend EAX to RAX
MOV  EDX, dword ptr [RBP + RAX*4 + arr_offset]  ; arr[i] (4 bytes per int)
```

The `*4` is the **scale factor** — it tells you the element size. `*1` means bytes/chars, `*4` means ints/floats, `*8` means pointers/longs/doubles.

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
JL   skip_second_check     ; x < 0? don't even check x < max_x
MOV  EAX, dword ptr [RBP + x_offset]
CMP  EAX, dword ptr [RBP + max_x_offset]
JGE  skip_second_check     ; x >= max_x? fail
; ... both conditions passed ...
```

For `||`, the pattern is similar but the jumps go to the *success* path instead of the failure path.

### 6. Stack-Passed Parameters

When a function call has more than 6 arguments, you'll see the extra arguments pushed or moved to the stack before the `CALL`:

```
MOV  dword ptr [RSP + 0x8], 0x8   ; 8th argument on stack
MOV  dword ptr [RSP], 0x7         ; 7th argument on stack
MOV  R9D, 0x6                     ; 6th in R9
MOV  R8D, 0x5                     ; 5th in R8
MOV  ECX, 0x4                     ; 4th in RCX
MOV  EDX, 0x3                     ; 3rd in RDX
MOV  ESI, 0x2                     ; 2nd in RSI
MOV  EDI, 0x1                     ; 1st in RDI
CALL compute_weighted
```

When you see `MOV [RSP + ...]` before a `CALL`, you're looking at stack-passed arguments — which means the function takes more than 6 parameters.

### Hidden First Parameters: Struct Return

When a function returns a struct that's too large to fit in registers, the caller allocates stack space and passes a hidden pointer as the first argument (in RDI). The function fills in the struct through that pointer. In Ghidra, you'll see the function taking one more parameter than the source code shows — that extra first parameter is the return buffer.

## Ghidra's Stack Variable Names

Ghidra automatically names stack variables based on their offset from RBP:

- `local_28` = at RBP - 0x28
- `local_10` = at RBP - 0x10
- `param_1` = first function parameter (in RDI at entry, may be spilled to stack)

These names are placeholders. Part of analysis is figuring out what each variable actually represents and renaming it (L). The offset numbers give you a clue about the stack layout — variables with adjacent offsets that add up to a struct's expected size might be fields of the same structure.

## Flow Arrows

The Listing draws colored arrows on the left margin to show control flow:

- **Green arrows**: unconditional jumps
- **Colored conditional arrows**: conditional branches (the colors vary by configuration)
- **Upward arrows**: backward jumps — these indicate loops
- **Downward arrows**: forward jumps — these skip over code (if/else, early returns)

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
2. Identify the prologue: `PUSH RBP`, `MOV RBP, RSP`, `SUB RSP, ...`
3. How much stack space does the function allocate?
4. Find the `LEAVE` + `RET` at the end

**Task 2 — Branching**:
1. Still in `classify_temp`, find the `CMP` instructions
2. What values is it comparing against? (Hint: 0, 20, 35)
3. Trace each conditional jump — which branch leads to "freezing", which to "cold", etc.?
4. Count the basic blocks in the Function Graph — does the count match the number of if/else branches plus the entry and exit?

**Task 3 — Array Loop**:
1. Navigate to `sum_above_threshold`
2. Find the loop variable (the counter). What's its initial value? What's the comparison?
3. Find the array access — look for `[RBP + RAX*4 + ...]`. What's the scale factor?
4. Find the backward jump that creates the loop

**Task 4 — Pointer Loop**:
1. Navigate to `count_char`
2. Find where the pointer is dereferenced (a `MOVZX` from a byte)
3. Find where the pointer is incremented (an `ADD` or `LEA` that adds 1)
4. Compare the assembly pattern to Task 3's array access — how does the compiler treat arrays differently from pointers?

**Task 5 — Short-Circuit**:
1. Navigate to `is_valid_coordinate`
2. Find the chain of conditional jumps for the `&&` condition
3. How many jumps does the compiler use for `(x >= 0 && x < max_x) && (y >= 0 && y < max_y)`?
4. Now find the `||` check for the sentinel values — how does the jump pattern differ?

**Task 6 — Stack Parameters**:
1. In `main`, find the `CALL` to `compute_weighted`
2. Look at the setup code before the call. Which arguments go in registers? Which go on the stack?
3. Navigate into `compute_weighted`. Find where it reads the 7th and 8th parameters — they come from `[RBP + positive_offset]` (above the frame pointer, in the caller's frame)
4. Compare this to a call with fewer arguments (like `classify_temp`) — notice how that call only uses RDI

**Task 7 — Struct Return**:
1. In `main`, find the `CALL` to `make_point`
2. Look at the arguments. How many does the source show? (3: x, y, z) How many does the assembly show? (4: hidden return pointer + x, y, z)
3. Navigate into `make_point`. The first parameter (RDI) is the return buffer — does the Decompiler show it or hide it?

**Task 8 — Debug vs. No Debug**:
1. Switch to the `asm_patterns` binary (no debug info)
2. Navigate to the same functions — they're at different addresses but have the same code
3. What variable names does Ghidra assign? (`local_XX` instead of the source names)
4. Are there any differences in the assembly itself, or only in the labels?

### Check Your Understanding

- What's the difference between `CMP` and `TEST`? When does the compiler use each?
- When you see `[RBP + RAX*4 + offset]`, what does the `*4` tell you about the data type?
- How can you tell a loop from an if/else by looking at jump directions in the Listing?
- Why does `make_point` have a hidden first parameter? Where does that parameter come from?
- A function has `SUB RSP, 0x80` in its prologue. Roughly how many local variables might it have?
- In the non-debug build, Ghidra still correctly identifies all six functions. Why? (Hint: the binary isn't stripped — symbols are still present. What would change if you stripped it?)

## Further Reading

- The Ghidra Book, Chapter 5 (Listing window, field formatters)
- The Ghidra Book, Chapter 6 (Stack frames, calling conventions, parameter identification)
- The Ghidra Book, Chapter 7 (Navigation and cross-references in the Listing)
