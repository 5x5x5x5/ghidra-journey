# Module 9: Scripting Ghidra — Automating Analysis

## Why This Matters

Manual analysis doesn't scale. A small binary has maybe 20 functions — you can read each one. But a real-world binary might have 500, and a statically linked one might have thousands. You can't manually check all of them for dangerous function calls, or rename every `FUN_00401xxx` by hand, or decode 50 obfuscated strings one at a time.

Ghidra scripts let you automate repetitive analysis tasks. You write code that uses Ghidra's APIs to iterate over functions, read memory, follow references, apply labels, and report findings. This is the leap from "I can analyze one function" to "I can systematically triage an entire binary."

In malware analysis, scripting is essential. Malware authors obfuscate strings, hash API names, and use custom encoding. A script that decodes all obfuscated strings in one run saves hours.

## The Script Manager

Open it with Window > Script Manager. The Script Manager:
- Lists all available scripts, organized by category
- Lets you run, edit, and create scripts
- Searches for scripts in several directories (including `~/ghidra_scripts/`)

To run a script: find it in the list (or use the filter box), select it, and click the green play button. Script output appears in the Console window.

To create a new script: click the **Create New Script** button, choose Java or PyGhidra, and the Script Manager opens an editor.

### Script Directories

Ghidra looks for scripts in:
- `~/ghidra_scripts/` — your personal scripts (create this directory)
- The `Ghidra/Features/*/ghidra_scripts/` directories in the Ghidra installation
- Any additional directories you add with the **Manage Script Directories** button in the Script Manager's toolbar

For your own scripts, `~/ghidra_scripts/` is the easiest. For the scripts in this module, add the repository's `modules/09-scripting/exercises/` directory instead of copying files. Your edits then stay in one place, and `git diff` shows what you changed.

## GhidraScript: The Base Class

Every Java script extends `GhidraScript`, which provides:

### Pre-Defined Variables

| Variable | Type | What It Is |
|----------|------|-----------|
| `currentProgram` | `Program` | The binary you're analyzing |
| `currentAddress` | `Address` | Where the cursor is in the Listing |
| `currentLocation` | `ProgramLocation` | More detailed cursor position |
| `monitor` | `TaskMonitor` | For progress reporting and cancellation |

### Flat API — Essential Methods

The Flat API provides convenient methods directly on the `GhidraScript` class:

**Navigation and addresses**:
- `toAddr(String)` — convert `"0x401000"` to an `Address` object
- `goTo(Address)` — move the cursor to an address

**Functions**:
- `getFirstFunction()` / `getFunctionAfter(Function)` — iterate all functions
- `getFunctionAt(Address)` — get the function at a specific address
- `getGlobalFunctions(String)` — find functions by name

**Instructions**:
- `getFirstInstruction()` / `getInstructionAfter(Instruction)` — iterate instructions
- `getInstructionAt(Address)` — get instruction at address

**Memory**:
- `getByte(Address)` / `getBytes(Address, int)` — read raw bytes
- `getInt(Address)` — read 4 bytes as int

**Cross-references**:
- `getReferencesFrom(Address)` — what does this address reference?
- `getReferencesTo(Address)` — what references this address?

**User interaction**:
- `println(String)` — print to Console
- `askString(title, prompt)` — prompt user for text input
- `askInt(title, prompt)` — prompt user for a number
- `popup(String)` — show a dialog box

### Program API

For more control, use the Program API through `currentProgram`:

```java
// Get all functions
FunctionManager fm = currentProgram.getFunctionManager();
FunctionIterator iter = fm.getFunctions(true);

// Get memory
Memory mem = currentProgram.getMemory();

// Get symbol table
SymbolTable st = currentProgram.getSymbolTable();

// Get reference manager
ReferenceManager rm = currentProgram.getReferenceManager();
```

The Flat API methods are convenience wrappers around the Program API. For simple tasks, use the Flat API. For complex queries, use the Program API directly.

## Python Scripting with PyGhidra

Ghidra supports Python 3 scripts via PyGhidra. It's only available if you start Ghidra with the other launcher:

```bash
$GHIDRA_HOME/support/pyghidraRun
```

You need Python 3.9 or later. The first time, it offers to install the PyGhidra package for you. If you start Ghidra with plain `ghidraRun`, Python scripts fail with "Ghidra was not started with PyGhidra."

Add this comment at the top of your `.py` script:

```python
# @runtime PyGhidra
```

The same pre-defined variables (`currentProgram`, `currentAddress`, `monitor`) and Flat API methods (`println`, `toAddr`, etc.) are available in Python. You can also import and use Ghidra's Java classes directly:

```python
from ghidra.program.model.listing import Function
```

Python is often more convenient for string manipulation and quick prototyping. Java is faster for scripts that iterate over large binaries.

**Watch out for bytes.** Java's `byte` type is signed, so `getBytes()` gives you values from -128 to 127, and Python's `bytes()` rejects the negative ones. Mask each value first:

```python
data = bytes(b & 0xFF for b in getBytes(addr, 16))
```

A related trap: if you use the lower-level `memory.getBytes(addr, buffer)` and pass it a Python `bytearray`, there's no error. Java fills in a copy, and your `bytearray` stays all zeros.

## Writing Your First Script

Here's the minimal structure:

### Java

```java
// @category MyScripts
import ghidra.app.script.GhidraScript;

public class MyScript extends GhidraScript {
    @Override
    protected void run() throws Exception {
        println("Program: " + currentProgram.getName());
        println("Functions: " +
            currentProgram.getFunctionManager().getFunctionCount());
    }
}
```

### Python

```python
# @category MyScripts
# @runtime PyGhidra

println("Program: " + currentProgram.getName())
fm = currentProgram.getFunctionManager()
println("Functions: %d" % fm.getFunctionCount())
```

Save either file in `~/ghidra_scripts/`, refresh the Script Manager, and run it.

## Thunks: Why Your Script Finds Nothing

Here's a mistake nearly everyone makes once. You want every call to `strcpy`, so you look the name up in the symbol table and list the references to it. The script runs without errors and reports nothing, on a binary you *know* calls `strcpy`.

In a dynamically linked program, there are two things called `strcpy`: the real function, which lives in an external library, and the **thunk**, a stub inside your binary that jumps to it. All the calls go to the thunk. `SymbolTable.getSymbols("strcpy")` skips the thunk, because its name is only borrowed, and hands you the external function. That has no callers except the thunk itself.

Iterating over functions avoids the problem, because `getFunctions(true)` includes thunks and each one reports the name of its target:

```java
for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
    if (f.getName().equals("strcpy")) {
        for (Reference ref : getReferencesTo(f.getEntryPoint())) {
            // ref.getFromAddress() is a call site
        }
    }
}
```

The lesson goes beyond thunks. For a script that hunts for problems, "found nothing" and "looked in the wrong place" print the same output. Test it on a binary where you know the answer before you trust it on one where you don't.

## Cancellation and Progress

Long-running scripts should check for cancellation and set progress:

```java
monitor.setMaximum(totalItems);
for (int i = 0; i < totalItems; i++) {
    monitor.checkCancelled();   // stops the script if the user hit Cancel
    monitor.setProgress(i);
    // ... work ...
}
```

This lets users cancel the script from the progress bar, and shows a progress indicator for long operations. If you need to clean up before stopping, test `monitor.isCancelled()` and break out of the loop yourself.

## Exercise: Three Scripts, Escalating Complexity

This module includes three pre-written scripts. Your task is to understand how they work, run them, and then modify them.

### What to Build

```bash
cd modules/09-scripting/exercises/
make
```

This compiles `script_target`, a small command-line tool with something in it for each script: functions that are only called through a table of pointers, a function nobody calls, four unsafe library calls, and three XOR-encoded strings. Import it and analyze with defaults. Add this directory in the Script Manager (see Script Directories above).

You know from the source what each script *should* find. That makes this binary the test for the scripts, before you point them at anything else.

### Script 1 — Function Census (Java)

**File**: `exercises/FunctionCensus.java`

This script enumerates every function in the binary, printing:
- Function name and address
- Instruction count
- Number of call sites that reach it
- A flag for functions nobody calls directly

Import stubs (thunks) are counted but not listed.

**Tasks**:
- Run it on `script_target` and check the Console. The flag comes in two forms. `NO CALLERS` means nothing in the program refers to the function. `address is referenced` means something holds a pointer to it. Which of the two is dead code? Which are the `cmd_` functions, and why?
- `main` is flagged as well. Who calls it? (Module 6 has the answer)
- Run it on `mini_server` from Module 6. Which functions have the most callers? (These are likely utility functions)
- Run it on `mini_server_stripped`. The function names are gone — but the census still works. Does the output change in any other way?
- Modify the script to also print each function's size in bytes (hint: use `func.getBody().getNumAddresses()`)

### Script 2 — Dangerous Function Finder (Java)

**File**: `exercises/DangerousFunctionFinder.java`

This script searches for calls to dangerous C functions (`strcpy`, `sprintf`, `gets`, `strcat`, `scanf`, `vsprintf`) and reports each call site.

**Tasks**:
- Run it on `script_target`. It should report four call sites: `strcpy`, `strcat`, `sprintf`, and `scanf`. Compare with the source. Which of the four can a user overflow, and with what input?
- `scanf` shows up as `__isoc99_scanf` or `__isoc23_scanf`. glibc's headers redirect the call to a versioned name. How does the script deal with that?
- Run it on `call_chain` from Module 3. It finds one call. Go to it: is it exploitable? What would you have to check?
- Run it on `network_structs` from Module 5. It finds nothing. Is that because the program is safe, or because of what the script looks for? (`strncpy` isn't in the list — should it be?)
- Modify the script to also flag `strncpy` as "low risk" (it's safer but not immune to issues)
- Compile `script_target.c` with `-O2` and run the script again. Fewer findings, although the source is just as unsafe. Look up `__sprintf_chk` and friends, then extend the script to recognize them

### Script 3 — XOR String Decoder (Python)

**File**: `exercises/xor_string_decoder.py`

This script demonstrates a practical malware analysis technique: brute-forcing single-byte XOR-encoded strings. It reads the binary's data, tries every key, and keeps whatever looks like text.

"Looks like text" is the hard part. With 255 keys to choose from, almost any run of bytes turns into printable characters under one of them. If you only check for printable characters, `script_target` gives you 775 hits, and three of them are real. So this script scores each candidate by how common its letters are, and skips anything that already reads as plain text.

**How to use**:
1. Start Ghidra with `support/pyghidraRun`
2. Run the script on `script_target`
3. When prompted, enter a minimum string length (8 is a good starting point)

**Tasks**:
- It should find three strings with two different keys. Follow one of the addresses, find the code that uses it, and confirm the key in the Listing
- Lower the minimum length to 5, then 4. What happens to the false positives, and why are short strings harder?
- Put the length back to 8 and set `MIN_PLAINTEXT` to 2, a score nothing can reach. The script can no longer tell that some bytes were readable to begin with. Look at the new "findings" and work out what they really are
- Run it on `target_default` from Module 2. It should find nothing, because that program doesn't encode anything. Why is this test as useful as the first one?
- The script skips executable memory. Malware often builds encoded strings on the stack, with the bytes sitting inside `MOV` instructions. Why would this script miss those even if it did search the code?
- Modify the script to try multi-byte XOR keys (e.g., 2-byte keys: try all 65,535 combinations). Where would you limit the search to keep runtime reasonable?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Script 1**: `legacy_report` is the dead code. The `cmd_` functions are called through the `g_commands` table, so the program holds pointers to them but has no direct call. `main` is called by `__libc_start_main`, inside libc
- **Script 2**: `cmd_greet` overflows its 32-byte buffer when the argument is longer than 24 characters. The `strcat` does that, not the `strcpy`, which copies a fixed text. `cmd_config` overflows 96 bytes with an argument over 52 characters. `cmd_ask` overflows 16 bytes with an answer over 15. The `strcpy` in `call_chain` is safe: the buffer comes from `malloc(strlen(raw_input) + 1)`
- **Script 3**: `/var/lib/script_target/session.key` and `maintenance mode enabled` with key 0x5C, and `telemetry.example.invalid` with key 0xA7
- **Script 3, last question on strings in code**: the bytes aren't next to each other. Each `MOV` holds a few of them, with opcodes in between

</details>

### Check Your Understanding

- What's the difference between the Flat API (`getFirstFunction()`) and the Program API (`currentProgram.getFunctionManager().getFunctions(true)`)? When would you use each?

  <details>
  <summary>Answer</summary>

  The Flat API is a set of shortcuts for scripts, such as `getFirstFunction()` and `getBytes()`. It stays stable between Ghidra versions and is enough for most jobs. The Program API is what Ghidra itself uses. It's larger and changes more often, but it gives you what the shortcuts leave out: iterators over a range, managers for symbols and types, and more options. Start with the first, and use the second when you run into its limits.

  </details>

- The Function Census script calls `monitor.checkCancelled()` in the loop. What happens if you remove this check?

  <details>
  <summary>Answer</summary>

  The script still works, but the Cancel button doesn't. On a binary with 50,000 functions, you'd have to wait until it finishes. The check costs almost nothing, so put it in every loop that can run for a while.

  </details>

- The Dangerous Function Finder matches functions by name. What happens in a statically linked binary where `strcpy` is just another function without a symbol? How would you find it then?

  <details>
  <summary>Answer</summary>

  It finds nothing, and that looks exactly like "no problems." To find `strcpy` without its name, let Function ID identify it from a database for that libc. Or recognize it by behavior: a function with two pointer arguments, copying until it reaches a zero byte, and called from many places. Name it, and the script works again.

  </details>

- The XOR decoder is a brute-force approach. What are its limitations? (Hint: what about multi-byte keys, or encoding schemes more complex than XOR?)

  <details>
  <summary>Answer</summary>

  It assumes one key byte for the whole string. It misses longer keys, keys that change with the position, and any other cipher. It also relies on English letter statistics, so it's weak on short strings, other languages, and binary data. And it only reads data sections, so strings built up on the stack are out of reach.

  </details>

- You want to write a script that renames all functions matching a pattern. Which API would you use to rename a function?

  <details>
  <summary>Answer</summary>

  `function.setName(newName, SourceType.USER_DEFINED)`, inside a loop over `currentProgram.getFunctionManager().getFunctions(true)`. The second argument records that a person chose the name, so later analysis won't replace it.

  </details>

## Where to Go Next

Carry on with Module 10. If you're here because of Rust malware, you now have what you need for the Rust track as well. It starts with [Module R1](../R1-rust-runtime/README.md).

## Further Reading

- The Ghidra Book, Chapter 14 (Scripting — five progressively complex examples)
- The Ghidra Book, Chapter 13 (PyGhidra, CVE lookup script example)
- Ghidra's built-in script examples in `Ghidra/Features/Base/ghidra_scripts/`
