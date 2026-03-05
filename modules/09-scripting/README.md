# Module 9: Scripting Ghidra — Automating Analysis

## Why This Matters

Manual analysis doesn't scale. A small binary has maybe 20 functions — you can read each one. But a real-world binary might have 500, and a statically linked one might have 2,000+. You can't manually check all of them for dangerous function calls, or rename every `FUN_00401xxx` by hand, or decode 50 obfuscated strings one at a time.

Ghidra scripts let you automate repetitive analysis tasks. You write code that uses Ghidra's APIs to iterate over functions, read memory, follow references, apply labels, and report findings. This is the leap from "I can analyze one function" to "I can systematically triage an entire binary."

In malware analysis, scripting is essential. Malware authors obfuscate strings, hash API names, and use custom encoding. A script that decodes all obfuscated strings in one run saves hours.

## The Script Manager

Open it with Window > Script Manager. The Script Manager:
- Lists all available scripts, organized by category
- Lets you run, edit, and create scripts
- Searches for scripts in several directories (including `~/ghidra_scripts/`)

To run a script: find it in the list (or use the filter box), select it, and click the green play button. Script output appears in the Console window.

To create a new script: click the "New Script" button, choose Java or Python, and the Script Manager opens an editor.

### Script Directories

Ghidra looks for scripts in:
- `~/ghidra_scripts/` — your personal scripts (create this directory)
- The `Ghidra/Features/*/ghidra_scripts/` directories in the Ghidra installation
- Any additional directories you configure in the Script Manager (Edit > Script Directories)

The easiest approach: put your scripts in `~/ghidra_scripts/` and they'll appear in the Script Manager automatically.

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

Ghidra supports Python 3 scripts via PyGhidra. Add this comment at the top of your `.py` script:

```python
# @runtime PyGhidra
```

The same pre-defined variables (`currentProgram`, `currentAddress`, `monitor`) and Flat API methods (`println`, `toAddr`, etc.) are available in Python. You can also import and use Ghidra's Java classes directly:

```python
from ghidra.program.model.listing import Function
```

Python is often more convenient for string manipulation and quick prototyping. Java is faster for scripts that iterate over large binaries.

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

## Cancellation and Progress

Long-running scripts should check `monitor.isCancelled()` periodically and set progress:

```java
monitor.setMaximum(totalItems);
for (int i = 0; i < totalItems; i++) {
    if (monitor.isCancelled()) break;
    monitor.setProgress(i);
    // ... work ...
}
```

This lets users cancel the script from the progress bar, and shows a progress indicator for long operations.

## Exercise: Three Scripts, Escalating Complexity

This module includes three pre-written scripts. Your task is to understand how they work, run them on exercise binaries from previous modules, and then modify them.

### Script 1 — Function Census (Java)

**File**: `exercises/FunctionCensus.java`

This script enumerates every function in the binary, printing:
- Function name and address
- Instruction count
- Number of callers
- A flag for "orphan" functions (no callers)

**How to use**:
1. Copy `FunctionCensus.java` to `~/ghidra_scripts/`
2. Open any exercise binary from a previous module in Ghidra
3. Run the script from the Script Manager
4. Check the Console for output

**Tasks**:
- Run it on `mini_server` from Module 6. Which functions have the most callers? (These are likely utility functions)
- Run it on `mini_server_stripped`. The function names are gone — but the census still works. How many orphan functions do you see?
- Modify the script to also print each function's size in bytes (hint: use `func.getBody().getNumAddresses()`)

### Script 2 — Dangerous Function Finder (Java)

**File**: `exercises/DangerousFunctionFinder.java`

This script searches for calls to dangerous C functions (`strcpy`, `sprintf`, `gets`, `strcat`, `scanf`, `vsprintf`) and reports each call site.

**How to use**:
1. Copy to `~/ghidra_scripts/` and run on any exercise binary
2. Try it on binaries from Modules 4-6

**Tasks**:
- Run it on `network_structs` from Module 5. Does it find any dangerous calls? (`strncpy` is not in the dangerous list — should it be?)
- Run it on `mini_server` from Module 6. What does it find?
- Modify the script to also flag `strncpy` as "low risk" (it's safer but not immune to issues)

### Script 3 — XOR String Decoder (Python)

**File**: `exercises/xor_string_decoder.py`

This script demonstrates a practical malware analysis technique: brute-forcing single-byte XOR-encoded strings. It reads raw bytes from the binary's memory, tries XOR with every key from 0x01 to 0xFF, and reports any results that look like printable ASCII.

**How to use**:
1. Copy to `~/ghidra_scripts/`
2. Run on any binary — it will find regular strings "encoded" with key 0x00 (identity), but more importantly, it demonstrates the technique
3. When prompted, enter a minimum string length (8 is a good starting point)

**Tasks**:
- Run it on any exercise binary. Verify it finds the embedded strings
- Think about performance: this script tries 255 keys across all initialized memory. For a large binary, this could be slow. How would you optimize it?
- Modify the script to try multi-byte XOR keys (e.g., 2-byte keys: try all 65,535 combinations). Where would you limit the search to keep runtime reasonable?

### Check Your Understanding

- What's the difference between the Flat API (`getFirstFunction()`) and the Program API (`currentProgram.getFunctionManager().getFunctions(true)`)? When would you use each?
- The Function Census script checks `monitor.isCancelled()` in the loop. What happens if you remove this check?
- The Dangerous Function Finder searches for symbols by name. What happens in a statically linked binary where `strcpy` is just another function without a symbol? How would you find it then?
- The XOR decoder is a brute-force approach. What are its limitations? (Hint: what about multi-byte keys, or encoding schemes more complex than XOR?)
- You want to write a script that renames all functions matching a pattern. Which API would you use to rename a function?

## Further Reading

- The Ghidra Book, Chapter 14 (Scripting — five progressively complex examples)
- The Ghidra Book, Chapter 13 (PyGhidra, CVE lookup script example)
- Ghidra's built-in script examples in `Ghidra/Features/Base/ghidra_scripts/`
