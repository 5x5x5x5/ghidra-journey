# Module 6: Navigation Mastery — XREFs, Graphs, and Search

## Why This Matters

So far you've analyzed binaries where you had the source code. You could check your work at any time. That changes now.

Real analysis — malware triage, vulnerability research, CTF challenges — starts with a binary and nothing else. No source, no symbols (usually), no documentation. You need systematic techniques for mapping what a binary does, and those techniques are built on three primitives: **cross-references**, **graphs**, and **search**.

Cross-references answer "who calls this function?" and "who uses this data?" Graphs show the big picture — how functions relate to each other and how control flows within a function. Search finds the needles in the haystack. Together, they let you navigate a binary with thousands of functions and still find the code that matters.

## Cross-References (XREFs)

A cross-reference is Ghidra's record that one address refers to another. There are two directions:

**References FROM** an address: what does this instruction access? A `CALL` instruction references the target function. A `MOV` that loads from a global address references that data.

**References TO** an address: who accesses this? Which functions call this function? Which code reads or writes this global variable?

### XREFs in the Listing

Ghidra annotates the Listing with XREF markers:

```
                    print_banner
XREF[3]:   main:00401234(c), init_server:004013a0(c), ...
```

The `(c)` means "call reference" — this function is called from those addresses. Other codes:
- `(c)` — call reference
- `(j)` — jump reference (branch target)
- `(R)` — data read
- `(W)` — data write
- `(*)` — the address itself is used, without a read or write at that spot. You'll see this when code loads a pointer to a string, or when a table stores a function's address
- `(T)` — thunk reference (a stub that forwards to this function)

Double-click any XREF to jump to the referring location.

### The References Window

For a comprehensive view, right-click any address and select **References > Show References To Address**. This opens a table showing every reference, with columns for the source address, the type, and the referring function. You can sort and filter this table.

For functions with many callers, this table is more practical than reading the XREF annotations in the Listing. Double-click any row to navigate to that reference.

### Why XREFs Matter

XREFs are the connective tissue of binary analysis. They answer questions like:
- "I found a suspicious string. What code uses it?" → Follow the string's XREF
- "I found a crypto function. What calls it?" → Check References To
- "This function takes a config struct. Where is the struct initialized?" → Check References To the struct's address
- "Does any code write to this global variable?" → Check for `(W)` references

Strings and imported function names are the two best starting points for XREF-driven analysis. Start from what you recognize, follow the references, and the binary's structure reveals itself.

## Function Call Graphs

The **Function Call Graph** shows which functions call which other functions. In Ghidra:

- **Window > Function Call Graph**: Shows the call graph centered on the current function
- Nodes are functions, edges are calls
- You can expand nodes to see deeper call chains
- Double-click a node to navigate to that function

The call graph is invaluable for understanding program structure at a high level. In a stripped binary with 200 functions, the call graph quickly shows you which functions are "hubs" (called by many others — likely utility functions) and which are "leaves" (called by one or two functions — likely specific logic).

### Reading the Call Graph

Look for patterns:
- **Star pattern**: one function called by many others → probably a utility (logging, error handling, memory allocation wrapper)
- **Chain pattern**: A → B → C → D → E → ... → a linear pipeline
- **Fan-out pattern**: one function calls many others → probably `main` or a dispatcher/router
- **Isolated cluster**: a group of functions that only call each other → a subsystem

## Function Graphs (Control Flow)

You used the Function Graph briefly in Module 3. Now use it more deliberately.

Each node is a **basic block** — a straight-line sequence of instructions with one entry point and one exit point. The edges show control flow:
- Green → conditional branch taken
- Red → conditional branch not taken (fall through to the next instruction)
- Blue → unconditional jump

### What to Look For

- **Diamond shape**: if/else (one block splits into two, which rejoin)
- **Loop shape**: a backward edge from a block to an earlier block
- **Multi-way branch**: one block with many outgoing edges → switch statement or dispatch table
- **Long chain**: sequential blocks → straight-line code with no interesting control flow

## Thunk Functions

In dynamically linked binaries, Ghidra shows **thunk functions** for each imported library function. A thunk is a tiny wrapper that jumps through the PLT/GOT to the actual library code:

```
printf:
    JMP qword ptr [->printf]    ; jump through the GOT entry
```

A thunk takes the name of the function it forwards to, so the Listing shows a plain `CALL printf`. For analysis purposes, treat thunks as the library functions they wrap. They do matter once you start scripting: the calls point at the thunk, not at the library function, so a script that asks "who calls the real `printf`?" finds only the thunk (Module 9 deals with this).

## Search Techniques

### Search > Memory (S)

Searches for byte patterns, strings, or regular expressions across the binary's address space. Use cases:
- Find a specific string you saw in `strings` output
- Search for a byte sequence like `\x00\x00\x00\x00` (null padding)
- Search for instruction patterns in hex

### Search > For Strings

Specifically searches for ASCII or Unicode strings. More targeted than Memory search when you know you're looking for text.

### Search > For Direct References

Searches memory for bytes that *could* be a pointer to the selected address. This isn't a list of known references: for that, use References > Show References To Address. It's for finding references Ghidra **missed**, such as a table of pointers that nobody has marked as data. Expect some hits that are only coincidences.

### Search > For Instruction Patterns

Search for specific assembly instruction sequences. If you find a suspicious instruction pattern (like `XOR` with a constant followed by `STOSB`), you can search for it throughout the binary to find similar code.

## Exercise: Reverse Engineering a Stripped Server

### What to Build

```bash
cd modules/06-xrefs-and-graphs/exercises/
make
```

This compiles `mini_server.c` twice:
- `mini_server` — with symbols (your answer key — don't look at this first)
- `mini_server_stripped` — stripped (your analysis target)

The program simulates a simple server with connection management, request routing, and logging.

### What to Do in Ghidra

Import **only `mini_server_stripped`** first. Analyze with defaults. Your goal is to figure out what this program does without looking at the source code or the unstripped binary.

**Task 1 — Find main**:
1. Navigate to `entry` (which Ghidra labels as the ELF entry point)
2. The entry point calls `__libc_start_main`. The first argument to that function is the address of `main`. In the decompiler, it appears as the first parameter
3. Follow that address. You've found `main`. Rename it (L)

**Task 2 — Map the call graph from main**:
1. Read `main`'s decompiler output. List every function it calls directly
2. For each called function, give it a temporary name based on what you can see (e.g., `func_prints_banner`, `func_accepts_something`)
3. Open the Function Call Graph (Window > Function Call Graph). How many levels deep does the call tree go from `main`?

**Task 3 — String-guided exploration**:
1. Open Window > Defined Strings
2. Find `"MiniServ/0.4.2"` — follow its XREF. What function uses it?
3. Find `"Connection limit reached"` — follow its XREF. What function produces this warning?
4. Find `"/status"` and `"/echo/"` — follow their XREFs. You should land in a function that dispatches requests based on the path. Name it appropriately
5. Find the format string `"[%s] %s: %s\n"` — what function uses it? This is likely a logging function

**Task 4 — XREF analysis**:
1. Find the logging function from Task 3. Check its References To — how many functions call it?
2. Identify whether there are wrapper functions (functions that call the logger with a fixed first argument like "INFO" or "ERROR")
3. In the function that produces the "Connection limit reached" warning, two global variables are incremented when a connection is accepted. Follow the XREFs of each. One of them also goes down somewhere, and the other never does. What does each one count?

**Task 5 — Function Graph analysis**:
1. Find the request dispatcher (the function with string comparisons for `/status`, `/echo/`). Open its Function Graph
2. How many basic blocks does it have?
3. Identify the if/else chain — each path returns a different function pointer
4. Find the function that processes a request and calls the handler through a pointer. In the Listing, you'll see a `CALL` through a register, such as `CALL R8`, instead of a function name — an indirect call. Can you tell what functions might be called through this pointer?

**Task 6 — Verify your work**:
1. Now import `mini_server` (the unstripped version) into the same project
2. Compare the function names Ghidra shows in the unstripped version to the names you assigned
3. How close were you? Did the strings and XREFs guide you to the right understanding?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

Addresses are from GCC 13. The names are the ones in the source.

- **Task 1**: `main` is `FUN_00101d01`
- **Task 2**: `main` calls `print_banner` (`00101b25`), `log_info` (`0010134a`), `accept_connection` (`00101417`), `process_request` (`0010196b`), `close_connection` (`0010162f`), and `print_stats` (`00101b85`). The deepest path through the program's own code is three levels: `accept_connection`, then `log_warning`, then `log_message`
- **Task 3**: the version string is used by `print_banner` and `handle_status`. The dispatcher, `route_request`, is `00101907`. The logger, `log_message`, is `001012a9`
- **Task 4**: three functions call the logger, and all three are wrappers: `log_info`, `log_warning`, and `log_error`. The global that goes down again in `close_connection` counts open connections. The other one counts all connections ever accepted, and provides their IDs
- **Task 5**: six blocks. The three possible targets are the handlers for `/status`, `/echo/`, and everything else

</details>

### Check Your Understanding

- How did you identify `main` from the stripped binary? Could this technique fail?

  <details>
  <summary>Answer</summary>

  It's the first argument to `__libc_start_main`, which `entry` calls. That works for nearly every C program on Linux. It fails when there's no such call: most Go programs, anything else written without libc, and packed files, where `entry` belongs to the unpacker. In a Rust program you do find a `main`, but it's only a stub that starts the language runtime.

  </details>

- Which single reconnaissance technique (strings, XREFs, or call graphs) was most useful for understanding this binary? Why?

  <details>
  <summary>Answer</summary>

  Usually strings, because this program prints about everything it does. But a string only tells you something once you follow its cross-reference to the code. The call graph helps most afterward, to see how the pieces fit. With malware that hides its strings, the order is often reversed.

  </details>

- The request dispatcher uses function pointers. How did this appear in the disassembly? Could you determine the possible targets of the indirect call?

  <details>
  <summary>Answer</summary>

  As a `CALL` through a register, and as three `LEA` instructions in the dispatcher that load function addresses instead of calling them. Yes, you can list the targets here, because every address the dispatcher can return is right there in the code. You can't tell which one a given request uses without knowing the path.

  </details>

- If this were a real server binary with 500 functions, how would you prioritize which functions to analyze first?

  <details>
  <summary>Answer</summary>

  Start where untrusted data comes in: functions that call `recv` or `read`, and whatever they pass it to. Then functions with telling strings (login, command, update). Then hubs with many callers, because naming one of those improves dozens of others. Leave small functions with one caller and no strings for last.

  </details>

- What's the difference between a "star" pattern and a "fan-out" pattern in the call graph? Which did you see for the logging function versus `main`?

  <details>
  <summary>Answer</summary>

  In a star, many functions call one: that's a utility, like the logger. In a fan-out, one function calls many: that's a coordinator, like `main`. Name the star first, because its name then appears in all of its callers.

  </details>

## Further Reading

- The Ghidra Book, Chapter 9 (Cross-references — types, display, navigation)
- The Ghidra Book, Chapter 10 (Graph views — function graphs, call graphs)
- The Ghidra Book, Chapter 6 (Search features)
