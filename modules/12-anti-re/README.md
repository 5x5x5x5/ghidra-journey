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

Example: `x*x + x` is always even for any integer `x`. So `if ((x*x + x) % 2 == 0)` always takes the true branch. But the compiler doesn't notice when optimization is off, so it generates the check anyway, and the false branch (which never executes) can contain fake code that misleads the analyst.

In Ghidra's Function Graph, opaque predicates create extra basic blocks and edges that make the graph look more complex than the real logic warrants. The clue: if a branch target contains code that seems disconnected from the function's purpose (like printing "integrity error" in a function that processes data), it might be an opaque predicate's dead path.

### Packing

A packed binary carries its real code as compressed or encrypted data, plus a small **stub** that unpacks it into memory and jumps to it. Ghidra only sees the stub. Signs to look for during recon:
- Very few functions, imports, and readable strings for the file's size
- High **entropy**: packed data looks random. The Listing's Entropy overview (Module 3) shows it as one large block
- Odd or missing section names, or a marker such as `UPX!` in the strings

Some packers are easy to undo. UPX, the most common one on Linux, has its own unpacker: `upx -d packed_file`. Malware authors know that and often damage the UPX headers so it refuses. Then you either repair the headers or let the program unpack itself in a sandbox and dump its memory, which goes beyond this guide.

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

### PcodeEmulator

The emulator runs p-code, the same intermediate representation the decompiler uses (Module 7). From a script, you use the `PcodeEmulator` class. It starts out completely empty: no program, no stack, no registers. You provide only what the code you're running needs:

```java
PcodeEmulator emulator = new PcodeEmulator(language);
PcodeExecutorState<byte[]> memory = emulator.getSharedState();

// 1. Copy the program's bytes in
memory.setVar(block.getStart(), size, false, getBytes(block.getStart(), size));

// 2. Set up a thread: arguments in registers, a stack, and a place to start
PcodeThread<byte[]> thread = emulator.newThread();
thread.getState().setVar(language.getRegister("RDI"),
    Utils.longToBytes(inputAddress, 8, false));
thread.overrideCounter(functionStart);
thread.overrideContextWithDefault();

// 3. Run until the function returns to an address you chose
while (thread.getCounter().getOffset() != RETURN_TO) {
    thread.stepInstruction();
}

// 4. Read the result out of the emulator's memory
byte[] output = memory.getVar(ram, outputAddress, 256, false, Reason.INSPECT);
```

The complete, working version is `exercises/EmulateXorDecode.java`. You'll use it in Task 6.

The trick for running a single function is step 3. You put a made-up return address on the stack, as if somebody had called the function, and stop when execution gets there.

What the emulator *doesn't* give you is an operating system. Library calls and system calls have nowhere to go. Functions that only compute, like decoders and hash functions, work well. Functions that open files don't.

Many older tutorials use a class called `EmulatorHelper` for this. Ghidra deprecated it in version 12.1 and plans to remove it.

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
- **Force a branch**: replace `JZ target` with `JMP target`, so it's always taken
- **Disable a branch**: replace it with `NOP`, so execution always falls through
- **Fake a result**: replace `CALL check_debugger` with `XOR EAX, EAX`, so the caller thinks the check returned 0

Which one you need depends on where the code goes. Always read both sides of the branch first. If the failure code comes right after the jump, disabling the jump sends you straight into it.

Be careful with replacing a `CALL` by nothing but `NOP`s. The caller still tests EAX afterward, and now EAX holds whatever was left there by earlier code.

### The Byte Viewer

Window > Bytes opens the Byte Viewer — a hex editor synchronized with the Listing. Switch to **Edit Mode** (pencil icon) to modify raw bytes. This is more flexible than Patch Instruction but requires you to know the exact byte encodings.

### NOP Padding

When your replacement is shorter than the original instruction(s), fill the remaining bytes with `NOP` (0x90 on x86). For example, a 5-byte `CALL` can become a 2-byte `XOR EAX, EAX` plus 3 bytes of NOP padding. (`MOV EAX, 0` does the same job but takes 5 bytes, so it would fit with no padding at all.)

```
Before:  E8 xx xx xx xx          CALL check_debugger
After:   31 C0 90 90 90          XOR EAX, EAX; NOP; NOP; NOP
```

### Exporting the Patched Binary

After patching, export the modified binary:
File > Export Program → select the **Original File** format → choose output path.

This writes the file you imported, with your changes applied, so it's still a valid ELF. Don't pick **Raw Bytes** (called "Binary" in older versions). That one writes memory as Ghidra has it laid out, not a file the loader understands, and the result crashes.

Then make it executable and run it to verify that the patches work:

```bash
chmod +x crackme_patched
```

### Scripted Patching

For repeatable patches, use a script:
```java
// Clear the existing 5-byte instruction (the end address is included)
clearListing(toAddr(0x401234), toAddr(0x401238));
// XOR EAX,EAX followed by three NOPs
setBytes(toAddr(0x401234), new byte[]{0x31, (byte)0xC0, (byte)0x90, (byte)0x90, (byte)0x90});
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
1. In `main`, find the conditional jump right after the call to the anti-debug function. It's a `JZ`. Where does it go, and what comes right after it if it isn't taken?
2. Before you patch anything, predict what each of these does: (a) replace the `JZ` with `NOP`s, (b) replace it with a `JMP` to the same target, (c) replace the `CALL` with `XOR EAX, EAX` and three `NOP`s. One of them makes things worse
3. Apply (b): right-click the `JZ`, choose Patch Instruction, change the mnemonic to `JMP`, and keep the target. Only one byte changes. Which one?
4. Look at the decompiler output for `main`. What happened to the "environment check failed" branch?

**Task 4 — Identify the Opaque Predicate**:
1. Find the function that computes `x*x + x` and checks if the result is even. In the decompiler, the check looks like `(param_1 + param_1 * param_1 & 1U) != 0`, with the dead path inside the `if`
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
4. Method B (Script): Run the XOR String Decoder from Module 9. How does its answer compare with yours? It doesn't know which key belongs to which string. How did it work that out?
5. Method C (Emulation): Run `EmulateXorDecode.java` from this module's `exercises/` directory. It asks for three things you've already found: the address of the decode function, the address of the encoded bytes, and the key. It runs the crackme's own code to do the decoding
6. Read through the script. Which registers would you change to emulate a function that takes the key as its second argument?

**Task 7 — Find the Indirect Call**:
1. In `main`, find where the password is validated. Look in the Listing for a `CALL` through a register, such as `CALL RCX` — this is the indirect call through a function pointer
2. Trace backward: what value was loaded into the function pointer? Can you determine which function it points to?
3. Now look at the same spot in the decompiler. It already followed the pointer for you. When would it not be able to?

**Task 8 — Extract the Flag**:
1. You now know the password. Run the original (unpatched) binary with it to verify
2. Alternatively, decode the flag string using the same XOR technique — find the flag array and its XOR key

**Task 9 — Export the Patched Binary**:
1. File > Export Program → **Original File** format. Save it as `crackme_patched`, and `chmod +x` it
2. Running it normally proves nothing: with no debugger attached, the unpatched version works too. Run both under a debugger and compare (`sudo apt install gdb` if you don't have it):

```bash
gdb -batch -ex run --args ./crackme openghidra
gdb -batch -ex run --args ./crackme_patched openghidra
```

3. The first one should refuse to run, and the second should print the flag

**Going further — A Packed Binary**:
1. Install UPX (`sudo apt install upx-ucl`) and pack a copy of `target_static` from Module 2: `upx -o target_packed target_static`
2. Repeat your recon from Module 2 on `target_packed`. What's left of the strings? What does `readelf -S` say?
3. Import it into Ghidra. How many functions are there, compared with the original? Turn on the Entropy overview
4. Unpack it with `upx -d` and check that you get the functions back

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Task 2**: if the function returns anything but 0, `main` prints an error and exits
- **Task 3**: the failure code comes right after the `JZ`. So (a) makes things worse: without the jump, *every* run fails. (b) and (c) both work. In (b), the byte `74` becomes `EB`. The failure branch disappears from the decompiler, because no path leads to it anymore
- **Task 5**: `main` calls it with 42 and ignores the result
- **Task 6**: the key is 0x42 and the password is `openghidra`. The decoder script tries all keys and keeps the result that looks most like English. For question 6: arguments go in RDI, RSI, RDX, and RCX, in that order. A key in second place belongs in RSI, and the output pointer moves to RDX
- **Task 7**: it always points to the same function, and it's set a few instructions earlier, so the decompiler can follow it. It couldn't if the pointer came from a table with a runtime index, from user input, or from a calculation
- **Task 8**: the flag is `FLAG{ghidra_m4ster}`, encoded with key 0x77

</details>

### Check Your Understanding

- How did you identify the anti-debug check? What would you look for in a binary you've never seen before?

  <details>
  <summary>Answer</summary>

  Here, by the string `/proc/self/status`. In an unknown binary, look for calls to `ptrace`, for time functions called twice around a piece of code, for reads of `/proc`, and for an early check in `main` that exits without a good reason. If those strings are encoded, look at what the program opens, with `strace`. Module 14 shows how.

  </details>

- The opaque predicate uses `x*x + x`. Can you think of other mathematical facts that could be used as opaque predicates?

  <details>
  <summary>Answer</summary>

  A square divided by 4 never leaves a remainder of 2 or 3, so `(x*x & 3) > 1` is always false. `7*y*y - 1` never equals `x*x`. Watch out for facts that are true in math and false on a computer. The product of three consecutive integers is always divisible by 3, but not after a 32-bit overflow. Parity and remainders by powers of two survive an overflow, which is why most opaque predicates use them.

  </details>

- The junk computation was easy to identify because its result was discarded. What if the malware author had used the result (e.g., as a loop bound that always equals the same value)? How would that change your analysis?

  <details>
  <summary>Answer</summary>

  Then you couldn't dismiss it by looking at the caller. You'd have to show that its result never changes. Emulate it with several inputs, or set a breakpoint and watch. If the value is always the same, replace the call with that constant in your notes, or patch it, and the code after it becomes simple.

  </details>

- You decoded the key using static analysis. What are the advantages of emulation-based decoding versus manual XOR? When would each approach be better?

  <details>
  <summary>Answer</summary>

  By hand is quickest for one short string with a simple cipher, and you learn exactly how it works. Emulation pays off when there are many strings, or when the algorithm is long. You don't have to understand it, and you can't make a mistake copying it. Its weak spot is code that needs libraries, files, or the network.

  </details>

- After patching the binary, you exported it. What might go wrong if the binary had integrity checks (checksums over its own code)?

  <details>
  <summary>Answer</summary>

  The program would notice that its code changed, and exit or behave differently. You'd have to patch that check too, or give it the original value. Changing the running process in a debugger isn't automatically safer: a software breakpoint writes a byte into the code, so a checksum sees that as well. Hardware breakpoints don't.

  </details>

## Further Reading

- The Ghidra Book, Chapter 21 (Obfuscation — anti-static techniques, static deobfuscation, emulation)
- The Ghidra Book, Chapter 22 (Patching — Byte Viewer, assembler, oversized patches, exporting)
