# Module 3: First Contact — Ghidra's Interface

## Why This Matters

Module 0 gave you the bare minimum: open a binary, find `main`, see the decompiler. That's like learning to steer a car — necessary, but you're not driving yet. Real analysis requires you to move through a binary fluently: jumping between functions, tracing data flow, switching between assembly and decompiler views, and marking up what you find as you go.

Malware analysts spend hours in the CodeBrowser. Every second wasted hunting for a menu or a window is a second not spent understanding the code. This module builds your spatial awareness of Ghidra's interface so that navigation becomes automatic.

## The CodeBrowser Layout

When you double-click a binary in the Project window, Ghidra opens the **CodeBrowser**. It's a single window divided into synchronized panels. The key insight is that these panels are *linked* — selecting something in one panel updates the others.

### The Six Core Panels

**Listing** (center): The disassembly view. Each line shows an address, the raw bytes, the mnemonic, and the operands. Labels appear where Ghidra has identified function entry points, data references, or branch targets. This is the ground truth — everything else in Ghidra is an interpretation of what's in the Listing.

**Decompiler** (right): Ghidra's pseudocode output for whatever function contains the cursor. It tries to produce C-like code from the machine instructions. Click a line in the Decompiler and the Listing highlights the corresponding assembly. Click a variable and the Listing highlights where that register or memory location is used. The Decompiler shows one function at a time.

**Symbol Tree** (left): A hierarchical browser of everything Ghidra knows about the binary's named entities. Expand **Functions** to see all identified functions. Expand **Imports** (dynamically-linked binaries) to see library calls. **Labels** shows named addresses. **Namespaces** and **Classes** become useful with C++ binaries. The filter box at the top does substring matching — type a partial name to narrow the list.

**Data Type Manager** (lower-left): Ghidra's library of data types — structs, enums, typedefs, function signatures. You'll find built-in types here (from Ghidra's knowledge of the C standard library and OS APIs) as well as any types you define during analysis. For now, just know it exists. It becomes essential when you start annotating structures in later modules.

**Program Trees** (left tab, behind Symbol Tree): Shows the binary's structural layout — its sections (`.text`, `.data`, `.rodata`, etc.) and how they're organized. Click a section to jump the Listing to that region. Useful when you want to see what's in `.rodata` (strings and constants) or understand the binary's memory layout.

**Console** (bottom): Text output from scripts, analyzers, and Ghidra's internal messages. When you run a Ghidra script (later modules), output appears here. Error messages from failed operations also show up in the Console.

### The Connection Between Panels

This is worth emphasizing because it's easy to miss early on: **the panels stay synchronized**. When you:
- Click a function in the Symbol Tree → Listing and Decompiler jump to it
- Click an address in the Listing → Decompiler highlights the corresponding source line
- Click a variable in the Decompiler → Listing highlights where that register/memory is used
- Double-click a function call in the Listing → Listing and Decompiler navigate to the called function

This synchronization is what makes Ghidra powerful for understanding program flow. You can trace a chain of function calls in the Listing while watching the Decompiler show you the high-level logic at each step.

## Navigation

Learning to move around a binary efficiently is more valuable than memorizing any single analysis technique. Here are the core navigation methods, ordered by how often you'll use them.

### Double-Click to Follow

Double-clicking a label or function name in the Listing navigates to that target. This is how you trace calls: see a `CALL validate_input` instruction, double-click `validate_input`, and you're there. Same works for data references — double-click a string address and you jump to the string's location.

### Back and Forward

After following a reference, use **Alt-Left** to go back to where you came from and **Alt-Right** to go forward again. This works like a browser's back/forward buttons. You'll use Alt-Left constantly — get it into muscle memory immediately.

### Go To (G)

Press **G** to open the Go To dialog. You can enter:
- A raw address: `0x00401234`
- A symbol name: `main`
- A label: `LAB_00401050`

This is faster than scrolling when you know exactly where you want to be. If you only remember part of a name, use wildcards: `validate*` finds `validate_input`, and `*_input` does too. If several names match, Ghidra lists them.

### The Overview Bar

Ghidra can show a minimap of the whole binary next to the Listing's scroll bar. It's off by default. Open the drop-down on the **Overview** button in the Listing's toolbar and pick one:
- **Show Overview** colors each region by what Ghidra thinks it is: functions, data, undefined bytes
- **Show Entropy** colors by how random the bytes are. Compressed and encrypted data stands out, which is a quick test for packing

Click anywhere on the bar to jump to that part of the binary.

### Search

Two search modes are essential:

**Search > Memory** (S): Searches for bytes, strings, or patterns across the binary's memory. Use this to find a specific string you saw in the `strings` output during recon.

**Search > For Matching Instructions**: Select one or more instructions in the Listing, then use this to find the same sequence elsewhere in the binary. You choose whether the operands have to match too.

## Essential Hotkeys

These are the actions you'll perform hundreds of times per analysis session. Each one is worth practicing until it's automatic.

| Key | Action | When to Use |
|-----|--------|-------------|
| G | Go to address/label | Jump to a known location |
| L | Rename | Give a function or variable a meaningful name |
| ; | Comment | Leave notes as you analyze (opens on the end-of-line tab) |
| Ctrl-L | Retype | Change a variable's data type in the Decompiler |
| T | Set data type | Change the type of a data item in the Listing |
| D | Disassemble | Tell Ghidra to treat bytes as code |
| C | Clear code | Undo a disassembly (revert to undefined bytes) |
| F | Create function | Tell Ghidra "this address is the start of a function" |
| Alt-Left | Navigate back | Return to where you were |
| Alt-Right | Navigate forward | Move forward through navigation history |

Plate comments, the boxed comments above a function, have no hotkey by default. Right-click and choose Comments > Set Plate Comment.

You don't need to memorize all of these now. The ones that matter most for this module are **G**, **L**, **;**, and **Alt-Left**.

## The Defined Strings Window

Open it with Window > Defined Strings. This shows every string that Ghidra has identified in the binary — a more targeted version of running `strings` from the command line, because Ghidra also knows *where each string is referenced*.

Double-click any string in this window, and the Listing jumps to its location in the binary. From there, look at the **XREF** (cross-reference) annotations — these tell you which functions reference this string. Double-click an XREF to jump directly to the referencing code.

This is one of the most effective ways to navigate an unfamiliar binary: find an interesting string ("error", "password", "config"), follow its XREF, and you've found the code that uses it. You practiced this in Module 0. In this module, you'll use it more deliberately.

## The Function Graph

For any function, you can switch from the linear Listing view to a **Function Graph** — a visual flowchart of the function's basic blocks and control flow.

Open it with Window > Function Graph (or click the function graph icon in the toolbar). Each node in the graph is a **basic block** — a straight-line sequence of instructions with one entry and one exit. The edges show branches: green for "taken" (condition true), red for "not taken" (condition false), blue for unconditional jumps.

The Function Graph is particularly useful for:
- Understanding if/else and loop structures at a glance
- Seeing how many paths exist through a function
- Identifying switch statements (many branches from one block)

You can still rename, comment, and retype inside the graph view — all the same hotkeys work.

## Customizing the Listing Display

Two changes are worth making early:

**Enable Cursor Text Highlight**: Go to Edit > Tool Options > Listing Fields > Cursor Text Highlight. Set **Mouse Button To Activate** to **LEFT** (the default is the middle button). Now, when you click on any token in the Listing (a register, an address, a label), all occurrences of that token are highlighted throughout the visible Listing. This makes it easy to track where a register is defined and used.

**Adjust the columns**: If the Listing feels cramped, click the **Edit the Listing fields** button in its toolbar. This opens the **Browser Field Formatter**, a layout strip above the Listing. Drag the edge of a field to resize it, or right-click a field to disable it. A common setup is to disable the Bytes field to give more room to the mnemonics and operands. Click the button again when you're done.

Experiment with the settings — you can always reset to defaults.

## Exercise: Tracing a Data Pipeline

### What to Build

```bash
cd modules/03-first-contact/exercises/
make
```

This compiles `call_chain.c`, a program that processes a list of comma-separated integers through a pipeline of functions. `main` calls each stage in turn:

```
main ─┬─> validate_input
      ├─> parse_data
      ├─> transform
      ├─> output_result
      └─> cleanup
```

Each function has a distinct shape: string validation, number parsing, arithmetic in a loop, conditional output formatting, and resource cleanup. This gives you six different functions to navigate between, each with recognizable decompiler output.

### What to Do in Ghidra

Import `call_chain` into your project and analyze with defaults. Then complete each task below using only the Ghidra interface.

**Task 1 — Follow the pipeline**:
1. Find `main` in the Symbol Tree
2. In the Listing, locate the `CALL` to `validate_input` — double-click the label to navigate there
3. Read the Decompiler output for `validate_input` — can you see the length check and character-by-character loop?
4. Use Alt-Left to return to `main`
5. Do the same for `parse_data`, `transform`, `output_result`, and `cleanup`, coming back to `main` each time
6. At each stop, glance at the Decompiler and note what the function does

**Task 2 — Navigate by string**:
1. Open Window > Defined Strings
2. Find the string `"Data Pipeline v1.0"` (or the banner text)
3. Double-click it — the Listing jumps to the string in the `.rodata` section
4. Look at the XREF annotation. Which function references this string?
5. Double-click the XREF to jump to the code that prints the banner
6. Find another string: `"Parse error near:"` — follow its XREF. You should end up inside `parse_data`

**Task 3 — Function Graph**:
1. Navigate to `transform` (use G and type the name)
2. Open the Function Graph (Window > Function Graph)
3. Count the basic blocks. How many are there?
4. Identify the loop structure — which block is the loop header? Which is the loop body?
5. Find the even/odd branch — one edge should lead to the multiplication path, the other to the subtraction path

**Task 4 — Leave your mark**:
1. Navigate to `validate_input`
2. Press L to rename any Ghidra-generated variable name (like `param_1`) to something meaningful (like `input_str`)
3. Press ; on the line that checks string length and add a comment: "Rejects input longer than 64 chars"
4. Go to the first line of `transform`, right-click, and choose Comments > Set Plate Comment. Describe what the function does
5. Rename a whole function: put the cursor on the name `transform` at the top of the function, press L, and call it `sum_with_rules` or something better. Go back to `main`. The call there already shows the new name, because a function has one name and every reference to it uses that name

**Task 5 — Explore the Symbol Tree**:
1. Expand the **Functions** folder in the Symbol Tree. How many functions does Ghidra show?
2. How many of those are functions *you* wrote versus functions that came from the C runtime (like `_start`, `__libc_start_main`, etc.)?
3. Expand **Labels** — what do you find there?
4. Look in the Symbol Tree for the global variables `g_records_processed` and `g_errors_encountered`. What section are they in?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Task 1**: `validate_input` rejects empty input, input over 64 characters, and anything except digits, commas, spaces, tabs, and minus signs. `parse_data` turns the text into numbers with `strtol`. `transform` adds up the numbers by a rule. `output_result` prints the total, with a different message for negative and zero. `cleanup` frees a buffer and prints two counters
- **Task 2**: `main` prints the banner. The parse error is in `parse_data`
- **Task 3**: seven blocks. The loop header is the one near the end that does `CMP` and `JL`. The function jumps straight to that check first, and only then into the body
- **Task 5**: 41 functions, six of them yours. Most of the rest are library stubs. The two globals are in `.bss`, because they start at zero

</details>

### Check Your Understanding

- You followed five function calls. Without looking at the source code, can you describe what each function does based solely on what you saw in the Decompiler?

  <details>
  <summary>Answer</summary>

  The checkpoints above have a short version. If your description of `transform` was "multiplies even numbers by 7 and adds them, subtracts odd ones," you've read it exactly right.

  </details>

- When you renamed a variable in `validate_input`, did the Decompiler in `main` change? Why or why not? (Hint: variable scope.)

  <details>
  <summary>Answer</summary>

  No. A parameter or local variable belongs to one function. `main` has its own variable holding the same pointer, with its own name. A *function* name is different: there's only one, so renaming it changes every place that calls it.

  </details>

- In the Function Graph for `transform`, how does the graph structure correspond to the loop and the if/else in the source? Can you identify which edge is the "loop back" edge?

  <details>
  <summary>Answer</summary>

  The even/odd test ends in two edges, one to the multiplication and one to the subtraction. They meet again at the block that increments `i`. The loop-back edge goes from the `JL` in the check block **up** to the start of the body. An edge that goes up is almost always a loop.

  </details>

- What is the difference between an **end-of-line comment** and a **plate comment**? When would you use each?

  <details>
  <summary>Answer</summary>

  An end-of-line comment belongs to one instruction. Use it for a detail, like what a constant means. A plate comment is a box above the code. Use it for a whole function: what it does, what its parameters are, and how sure you are.

  </details>

- You found `"Parse error near:"` via Defined Strings and traced it to `parse_data`. How would this technique help with an unknown binary where you have no source code?

  <details>
  <summary>Answer</summary>

  It works the same way, and there it's often your best starting point. An error message tells you what the code around it was trying to do. Follow the cross-reference and you're inside the parser, the network code, or the license check, without reading anything else first.

  </details>

## Further Reading

- The Ghidra Book, Chapter 5 (CodeBrowser layout, Listing, Symbol Tree, navigation)
- The Ghidra Book, Chapter 6 (Listing window details, field formatters)
- The Ghidra Book, Chapter 9 (Cross-references and graph views)
