# Module 12: Obfuscation, Emulation, and Patching

## Why This Matters

Everything you've learned so far assumes a cooperating binary — one that compiles normally and doesn't actively resist analysis. Real malware doesn't cooperate. It encrypts its strings so `strings` finds nothing useful. It detects debuggers and terminates. It uses opaque predicates to confuse the control flow graph. It packs its real code inside a compressed or encrypted wrapper.

This module teaches you to recognize and defeat these techniques. The tools are the same — Ghidra's Listing, Decompiler, scripting, and (now) its emulator and patching capabilities. The difference is the adversarial context: the binary's author is working against you.

## Anti-Static Analysis Techniques

### String Obfuscation

Plain strings are the analyst's best friend (Module 6 demonstrated this). So malware authors hide them.

**XOR encoding**: Each byte of the string is XOR'd with a key (single-byte or multi-byte). At runtime, the malware decodes the string before using it. In the disassembly, you'll see a loop that XORs bytes from a data section into a buffer, followed by a call to `printf`, `strcmp`, or similar.

The XOR String Decoder script from Module 9 handles single-byte XOR. For multi-byte keys or more complex encodings, you need custom scripts or Ghidra's emulator.

**Base64 encoding**: Strings are stored as Base64 and decoded at runtime. Look for the Base64 character set (`A-Za-z0-9+/=`) in the binary's data.

**Custom ciphers**: Some malware uses its own encryption. The key is to find the decode function, understand its algorithm, and either emulate it or write a script to replicate it.

### Anti-Debug Checks

Malware detects debuggers and alters its behavior — either crashing, exiting, or taking a different (benign) code path.

Common techniques on Linux:
- **`/proc/self/status` TracerPid check**: reads the `TracerPid` field from the process's status file. Non-zero means a debugger is attached
- **`ptrace(PTRACE_TRACEME)`**: a process can only be traced once. If a debugger is already attached, this call fails
- **Timing checks**: measures execution time between two points. Debugger single-stepping is much slower than normal execution

In Ghidra, you can identify these checks by searching for strings like `"/proc/self/status"`, `"TracerPid"`, or calls to `ptrace`. Once found, you can **patch** the check to always pass.

### Opaque Predicates

An opaque predicate is a conditional branch where the outcome is always the same (always true or always false), but this fact isn't obvious from the code. The purpose is to add fake control flow paths that confuse analysis tools and human analysts.

Example: `x*x + x` is always even for any integer `x`. So `if ((x*x + x) % 2 == 0)` always takes the true branch. But the compiler generates the conditional check anyway, and the false branch (which never executes) can contain fake code that misleads the analyst.

In Ghidra's Function Graph, opaque predicates create extra basic blocks and edges that make the graph look more complex than the real logic warrants. The clue: if a branch target contains code that seems disconnected from the function's purpose (like printing "integrity error" in a function that processes data), it might be an opaque predicate's dead path.

### Junk Code

Dead code inserted to waste the analyst's time. It computes values that are never used, calls functions whose results are discarded, or performs complex operations that have no effect on the program's output.

The defense: don't try to understand every function before identifying the important ones. Use strings, XREFs, and call graphs to find the code that actually matters. Junk code has few (or no) meaningful XREFs connecting it to the program's core logic.

### Control Flow Obfuscation

More advanced techniques include:
- **Dispatcher loops**: all basic blocks are cases in a giant switch, with a state variable controlling which block runs next. The real control flow is hidden inside the state transitions
- **Computed jumps**: jump targets are calculated at runtime instead of being static addresses. Ghidra can't follow these automatically
- **Exception-based flow**: using exception handlers as the real control flow mechanism

These are harder to defeat and may require custom Ghidra scripts or manual analysis.

## Ghidra's Emulator

Ghidra includes an emulator that can execute instructions within the Ghidra environment, without running the actual binary. This is invaluable for:

- **Decoding obfuscated strings**: emulate the decode function to get the plaintext without writing a separate decoder
- **Resolving computed values**: let the emulator calculate addresses, keys, or other runtime-computed values
- **Understanding complex transformations**: step through code that's too convoluted to read statically

### EmulatorHelper

The `EmulatorHelper` class (usable from scripts) lets you:
1. Set up the emulator with the current program's memory
2. Set register values
3. Execute instructions for a specified number of steps
4. Read the resulting memory and register state

```java
EmulatorHelper emu = new EmulatorHelper(currentProgram);
emu.writeRegister("RDI", inputAddress.getOffset());
emu.setBreakpoint(stopAddress);
emu.run(startAddress, null, monitor);
long result = emu.readRegister("RAX");
```

This is Pattern C meets Pattern E: script-driven analysis of obfuscated code.

## Binary Patching

Sometimes the fastest way to defeat an anti-analysis check is to patch it out — modify the binary's instructions so the check always passes (or is skipped entirely).

### Planning a Patch

Before patching, understand what you're changing:
1. **Identify the target**: which instruction(s) need to change?
2. **Determine the replacement**: NOP out the check? Invert a condition? Replace a `JNZ` with `JMP`?
3. **Handle size mismatches**: the replacement must fit in the same number of bytes

### Patch Instruction (Built-in Assembler)

Right-click an instruction in the Listing → **Patch Instruction**. Ghidra opens a small assembler where you can type a new instruction. The new instruction must fit in the same bytes (or you'll need to pad with NOPs).

Common patches:
- **NOP out a check**: replace `CALL check_debugger` with `NOP` instructions (pad to fill the same byte count)
- **Force a branch**: replace `JNZ target` with `JMP target` (unconditional) or `NOP` (fall through)
- **Invert a condition**: replace `JZ` with `JNZ` (or vice versa)

### The Byte Viewer

Window > Bytes opens the Byte Viewer — a hex editor synchronized with the Listing. Switch to **Edit Mode** (pencil icon) to modify raw bytes. This is more flexible than Patch Instruction but requires you to know the exact byte encodings.

### NOP Padding

When your replacement is shorter than the original instruction(s), fill the remaining bytes with `NOP` (0x90 on x86). For example, a 5-byte `CALL` instruction replaced with a 2-byte `MOV EAX, 0` needs 3 bytes of NOP padding:

```
Before:  E8 xx xx xx xx          CALL check_debugger
After:   31 C0 90 90 90          XOR EAX, EAX; NOP; NOP; NOP
```

### Exporting the Patched Binary

After patching, export the modified binary:
File > Export Program → select **Binary** format → choose output path.

The exported file is a new binary with your patches applied. Run it to verify the patches work.

### Scripted Patching

For repeatable patches, use a script:
```java
// Clear the existing instruction
clearListing(toAddr(0x401234), toAddr(0x401239));
// Write NOP bytes
setBytes(toAddr(0x401234), new byte[]{(byte)0x90, (byte)0x90, (byte)0x90, (byte)0x90, (byte)0x90});
// Re-disassemble
disassemble(toAddr(0x401234));
```

## Exercise: Break the Crackme

### What to Build

```bash
cd modules/12-anti-re/exercises/
make
```

This compiles and strips `crackme` — a binary that checks a password and prints a flag if correct. But it uses five anti-RE techniques to make analysis harder.

Try running it:
```bash
./crackme test
# Wrong password. Try again.
```

Your goal: find the correct password and extract the flag using only Ghidra.

### What to Do in Ghidra

Import `crackme` and analyze with defaults.

**Task 1 — Find main and Map the Logic**:
1. Find `main` using the `_start` → `__libc_start_main` technique
2. Read `main`'s decompiler output. Identify all the function calls
3. Draw a rough map of the program's flow: what happens before the password check? What happens after?

**Task 2 — Identify the Anti-Debug Check**:
1. Search for the string `"/proc/self/status"` in Defined Strings
2. Follow its XREF to find the anti-debug function
3. Read the decompiler output — it opens a file, reads lines, and looks for `"TracerPid"`
4. In `main`, find where this function is called. What happens if it returns non-zero?

**Task 3 — Patch the Anti-Debug Check**:
1. In `main`, find the conditional branch that exits on debugger detection
2. Option A: NOP out the entire `CALL` to the anti-debug function and the subsequent conditional jump
3. Option B: Change the `JNZ` (jump if debugger detected) to `JMP` past the exit, or to `NOP`
4. Verify in the Listing that your patch looks correct

**Task 4 — Identify the Opaque Predicate**:
1. Find the function that computes `x*x + x` and checks if the result is even
2. Look at its Function Graph. How many paths are there? Which one always executes?
3. The "integrity check failed" path never executes — it's dead code. You can ignore it (or NOP it out for cleanliness)

**Task 5 — Identify and Ignore Junk Code**:
1. Find the function with `0xDEADBEEF` and complex arithmetic
2. Check its callers in `main` — is the result used for anything?
3. Confirm it's junk and move on. Don't waste time understanding it

**Task 6 — Decode the XOR-Encoded Key**:
1. Find the XOR decode function — look for a loop that XORs bytes from a global array
2. Identify the encoded key array (a global byte sequence) and the XOR key byte
3. Method A (Manual): Read the encoded bytes from the Listing, XOR each with the key byte, and decode the string yourself
4. Method B (Script): Modify the XOR String Decoder from Module 9 to decode specifically this sequence
5. Method C (Emulation): Use Ghidra's emulator to run the decode function and read the result from memory

**Task 7 — Find the Indirect Call**:
1. In `main`, find where the password is validated. Look for a `CALL` through a register (like `CALL RAX`) — this is the indirect call through a function pointer
2. Trace backward: what value was loaded into the function pointer? Can you determine which function it points to?

**Task 8 — Extract the Flag**:
1. You now know the password. Run the original (unpatched) binary with it to verify
2. Alternatively, decode the flag string using the same XOR technique — find the flag array and its XOR key

**Task 9 — Export the Patched Binary**:
1. File > Export Program → Binary format
2. Save the patched binary
3. Run it — does it work without the anti-debug check blocking you?

### Check Your Understanding

- How did you identify the anti-debug check? What would you look for in a binary you've never seen before?
- The opaque predicate uses `x*x + x`. Can you think of other mathematical facts that could be used as opaque predicates?
- The junk computation was easy to identify because its result was discarded. What if the malware author had used the result (e.g., as a loop bound that always equals the same value)? How would that change your analysis?
- You decoded the key using static analysis. What are the advantages of emulation-based decoding versus manual XOR? When would each approach be better?
- After patching the binary, you exported it. What might go wrong if the binary had integrity checks (checksums over its own code)?

## Further Reading

- The Ghidra Book, Chapter 21 (Obfuscation — anti-static techniques, static deobfuscation, emulation)
- The Ghidra Book, Chapter 22 (Patching — Byte Viewer, assembler, oversized patches, exporting)
