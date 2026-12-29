# Module 2: Reconnaissance — Before You Open Ghidra

## Why This Matters

Professional analysts don't start by opening a binary in a disassembler. They start by asking: *what is this thing?* Is it a Linux executable or a Windows DLL? Is it 32-bit or 64-bit? Is it stripped? Statically linked? Packed? The answers to these questions shape your entire analysis strategy — and you can get them all in seconds from the command line, before Ghidra ever touches the file.

This matters for malware analysis especially. A packed binary needs unpacking before Ghidra can do anything useful. A statically linked binary will have hundreds or thousands of library functions mixed in with the malware's own code. A stripped binary has no function names — you'll need to find `main` yourself. Knowing these things *up front* saves hours of confusion.

## The Reconnaissance Toolkit

`file` and `ldd` are on nearly every Linux system. The rest come from the `binutils` package, which you already have if you installed GCC.

### file — What Am I Looking At?

The `file` command identifies a file's type by examining its contents (not its extension). It reads the first few bytes — the **magic number** — and matches against a database of known formats.

```bash
file target_default
# target_default: ELF 64-bit LSB pie executable, x86-64, version 1 (SYSV),
# dynamically linked, interpreter /lib64/ld-linux-x86-64.so.2, ...
# not stripped
```

Every word in that output is useful:
- **ELF 64-bit**: Linux executable, 64-bit architecture
- **LSB**: Little-endian byte order
- **pie executable**: Position-independent — address space layout randomization (ASLR) is supported
- **dynamically linked**: Uses shared libraries loaded at runtime
- **interpreter /lib64/ld-linux-x86-64.so.2**: The dynamic linker that loads those libraries
- **not stripped**: Symbol table is present — function names are available

Run `file` on every binary you encounter. It takes a fraction of a second and immediately tells you what kind of analysis you're dealing with.

### readelf — Examining ELF Structure

`readelf` parses the ELF format and dumps its internal structures. Three flags you'll use constantly:

```bash
readelf -h target_default   # ELF header: architecture, entry point, type
readelf -S target_default   # Section headers: .text, .data, .rodata, .bss, etc.
readelf -l target_default   # Program headers: how the OS loads segments into memory
```

The **entry point** address in the ELF header is where execution begins — not `main`, but the runtime startup code that eventually calls `main`. Ghidra will label this `entry` or `_start`.

The **section table** shows you what the binary contains. Key sections:
- `.text` — executable code
- `.rodata` — read-only data (strings, constants)
- `.data` / `.bss` — writable data (globals, uninitialized globals)
- `.symtab` / `.strtab` — symbol names (absent if stripped)
- `.dynsym` — dynamic symbols (present even when stripped, needed for linking)
- `.plt` / `.got` — procedure linkage table and global offset table (dynamic call mechanism)

### nm — Listing Symbols

`nm` lists the symbols (function names, global variable names) in a binary:

```bash
nm target_default
```

Each line shows an address, a type code, and a name. Useful type codes:
- `T` — function defined in the text (code) section
- `U` — undefined symbol (imported from a shared library)
- `D` — initialized data (global variable)
- `B` — uninitialized data (BSS section)

On a stripped binary, `nm` will report "no symbols" — this is expected. The symbol table was removed. However, *dynamic* symbols (those needed for shared library linking) survive stripping. You can see them with:

```bash
nm -D target_stripped
```

### strings — Extracting Embedded Text

`strings` finds sequences of printable characters in a binary. For a reverse engineer, strings are gold — they reveal error messages, filenames, URLs, format strings, configuration paths, and protocol keywords.

```bash
strings target_default
```

The default minimum length is 4 characters. For fewer false positives in large binaries:

```bash
strings -n 8 target_default    # only strings of 8+ characters
```

When you find an interesting string in the `strings` output, you can later search for it in Ghidra (Search > Memory, or Defined Strings window) and follow its cross-reference to find the code that uses it. This is one of the most reliable ways to navigate an unfamiliar binary.

### ldd — Library Dependencies

`ldd` lists the shared libraries a dynamically-linked binary depends on:

```bash
ldd target_default
```

This tells you what APIs the program has access to. A binary that links against `libcrypto.so` probably does cryptographic operations. One that links `libpcap.so` likely captures network traffic. One that links `libcurl.so` makes HTTP requests.

**Do not run `ldd` on untrusted binaries.** On some systems, `ldd` actually executes the binary's loader, which could trigger malicious initialization code. For untrusted files, use `readelf -d` instead:

```bash
readelf -d target_default | grep NEEDED
```

This reads the ELF headers directly without executing anything.

### objdump — Quick Disassembly Peek

`objdump -d` produces a disassembly listing without the overhead of a full Ghidra session. It's useful for a quick glance or to check a specific address:

```bash
objdump -d target_default | head -60     # first 60 lines
objdump -d -M intel target_default       # Intel syntax (matches Ghidra)
```

You won't use `objdump` for serious analysis — Ghidra's recursive descent and decompiler are far superior — but it's handy for quick sanity checks.

## Static vs. Dynamic Linking

This distinction has a major impact on what you see in Ghidra.

**Dynamically linked** binaries (the default) reference external libraries that are loaded at runtime. The binary contains a small stub for each external function (in the `.plt` section) that redirects through the `.got` to the actual library code. Ghidra labels these stubs with the library function names, giving you helpful labels like `printf`, `malloc`, `strlen` throughout the disassembly.

**Statically linked** binaries include all library code directly in the executable. The binary is self-contained — no external dependencies. But this means the binary contains the *entire implementation* of `printf`, `malloc`, memory allocation internals, string functions, and everything else from libc. This module's example is about 16KB dynamically linked and about 800KB statically linked, with around a thousand extra functions.

In Ghidra, a statically linked binary is harder to navigate because your program's code is intermixed with library code. Ghidra's Function ID feature can recognize library functions by their fingerprint, but only if it has a database for that library. The databases it ships with cover Microsoft's Visual Studio runtimes, not glibc, so on a stripped static Linux binary you'll see `FUN_` names everywhere until you build your own (Module 10). Recognizing library code versus program code is a skill you'll develop over time.

## What Stripping Removes (and What It Doesn't)

When you `strip` a binary, the tool removes sections that aren't needed for execution — primarily the symbol table (`.symtab`) and its associated string table (`.strtab`). This removes function names, global variable names, and other debugging aids.

What stripping **does not** remove:
- **Dynamic symbols** (`.dynsym`): still needed for runtime linking
- **Strings in `.rodata`**: error messages, format strings, filenames
- **The code itself**: all instructions are intact
- **Program headers**: the OS still needs to know how to load the file
- **Section headers**: technically optional for execution but usually kept

So even a stripped binary leaks information through its strings, its library imports, and its code structure. Stripping raises the difficulty — you lose convenient function names — but the binary's behavior is fully preserved and analyzable.

## Exercise: Four Faces of the Same Program

### What to Build

```bash
cd modules/02-reconnaissance/exercises/
make
```

This compiles `recon_target.c` four ways:

| Binary | Linking | Stripped? | What it simulates |
|--------|---------|-----------|-------------------|
| `target_default` | Dynamic | No | Development build with function names |
| `target_static` | Static | No | Self-contained deployment |
| `target_stripped` | Dynamic | Yes | Release build |
| `target_bare` | Static | Yes | Worst case — like real malware |

### What to Do

Run each reconnaissance tool on all four binaries and record what you see. A table with one row per binary and one column per tool works well.

**Step 1 — file**:
```bash
file target_default target_static target_stripped target_bare
```
Note the differences: which says "statically linked"? Which says "stripped"?

**Step 2 — Size comparison**:
```bash
ls -lh target_*
```
How much bigger is the static build? This size difference is all library code.

**Step 3 — nm**:
```bash
nm target_default | head -20
nm target_stripped 2>&1
nm -D target_stripped | head -20
```
What happens when you run `nm` on a stripped binary? What does `nm -D` still show?

**Step 4 — strings**:
```bash
strings -n 8 target_default > /tmp/strings_default.txt
strings -n 8 target_bare > /tmp/strings_bare.txt
wc -l /tmp/strings_default.txt /tmp/strings_bare.txt
```
How many more strings does the static build have? Can you still find the version string and config path in the stripped build?

**Step 5 — ldd**:
```bash
ldd target_default
ldd target_static 2>&1
readelf -d target_default | grep NEEDED
```
What libraries does the dynamic build depend on? What does `ldd` say about the static build?

**Step 6 — Load all four into Ghidra**:
Import all four into your Ghidra project and analyze with defaults. For each binary, check:
- How many functions did Ghidra identify? (open Window > Functions; expect around 50 for the dynamic builds and hundreds more for the static ones)
- Can you find `main` by name in the Symbol Tree?
- Can you find the version string in Defined Strings (Window > Defined Strings)?
- For the stripped builds: can you still locate the function that prints the banner by following the string's cross-reference?

### Check Your Understanding

- In the stripped-and-static build (`target_bare`), you have no function names and no library labels. What information *do* you have to work with? (Hint: strings and cross-references.)

  <details>
  <summary>Answer</summary>

  Strings, and the code that refers to them. Also the entry point, the section layout, the compiler version in `.comment`, and system calls, which can't be hidden behind a library name. In practice you start from a string that looks like the author's and follow its cross-references.

  </details>

- Why does `nm -D` still show symbols on a stripped dynamically-linked binary, but `nm` shows nothing?

  <details>
  <summary>Answer</summary>

  They read two different tables. `nm` reads `.symtab`, which exists for debugging and linking, and `strip` removes it. `nm -D` reads `.dynsym`, which lists what the program needs from shared libraries. The loader uses it to start the program, so it can't be removed.

  </details>

- If you were triaging 50 unknown binaries, which single recon tool would give you the most information in the least time?

  <details>
  <summary>Answer</summary>

  There's no single right answer, but `strings` is hard to beat: messages, paths, and URLs often tell you what a program is for. Its weakness is that it finds nothing in packed or encoded binaries. So add `file` (static or dynamic, stripped or not), and treat "almost no strings" as a finding too.

  </details>

- A statically linked binary has hundreds of functions. How would you find the ones written by the program's author versus the ones from libc?

  <details>
  <summary>Answer</summary>

  Start at `main` and follow the calls, because the author's code is what `main` calls directly. Follow strings that clearly aren't from libc. Look at addresses as well: the linker usually places the author's object files next to each other, near the start of `.text`, with libc after them. Module 8 adds Function ID, which can recognize library functions if you have a database for that library.

  </details>

## Further Reading

- The Ghidra Book, Chapter 2 (binary classification tools: `file`, `nm`, `ldd`, `objdump`)
- The Ghidra Book, Chapter 3 (deeper classification with Detect-It-Easy, PE format)
- The Ghidra Book, Chapter 13 (Function ID — automatic library function identification)
