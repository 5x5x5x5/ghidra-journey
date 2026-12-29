# Module 0: Setup & Orientation

## Why This Matters

Before you can analyze a single byte of malware, you need a working environment and a feel for the basic rhythm of Ghidra. This module gets you from zero to "I can open a binary and look around." It's intentionally short — the goal is to eliminate setup friction so you can focus on learning in later modules.

Think of this as tuning your instrument before the performance.

## Getting the Exercises

Every module comes with C source you compile yourself. Clone the repository, and run all the commands in this guide from its top-level directory unless a module says otherwise:

```bash
git clone https://github.com/5x5x5x5/ghidra-journey.git
cd ghidra-journey
sudo apt install build-essential    # GCC and make, if you don't have them
```

The assembly shown in this guide came from GCC 13.3 on Ubuntu 24.04. Another compiler version will give you slightly different output. Module 1 explains why that's normal.

## Installing Ghidra

This guide was checked against Ghidra 12.2, which needs a 64-bit JDK (Java Development Kit), version 25 or later. Older Ghidra releases accept older JDKs, so check the release notes if you're staying on one.

### 1. Install Java

Check if you already have it:

```bash
java -version
```

If not, install OpenJDK:

```bash
# Ubuntu/Debian
sudo apt install openjdk-25-jdk

# Fedora
sudo dnf install java-25-openjdk-devel
```

If your distribution doesn't package version 25 yet, Eclipse Temurin (adoptium.net) has builds for every major Linux.

### 2. Download Ghidra

Get the latest release from the NSA's GitHub repository (github.com/NationalSecurityAgency/ghidra). Download the `ghidra_<version>_PUBLIC_<date>.zip` file, not the source code archive. Unzip it somewhere permanent — Ghidra runs directly from the extracted directory, no installer needed.

```bash
mkdir -p ~/tools
unzip ghidra_12.2_PUBLIC_*.zip -d ~/tools/
```

### 3. Launch

```bash
~/tools/ghidra_12.2_PUBLIC/ghidraRun
```

The first launch takes a moment. You'll see the Project window — Ghidra's home screen.

There's a second launcher, `support/pyghidraRun`, which starts the same Ghidra with Python 3 scripting turned on. You won't need it until Module 9.

Later modules refer to the installation directory as `$GHIDRA_HOME`. Set it now and save yourself some typing:

```bash
export GHIDRA_HOME=~/tools/ghidra_12.2_PUBLIC    # add this to ~/.bashrc
```

### Useful files in the Ghidra directory

Poke around before diving in:

- `docs/CheatSheet.html` — one-page hotkey reference, worth printing
- `support/analyzeHeadlessREADME.html` — for batch/automated analysis later
- `docs/GhidraClass/` — NSA's own training materials

## Your First Project

Ghidra organizes work into **projects**. Each project is a directory on disk that holds one or more imported binaries along with all your analysis (comments, renamed functions, type annotations, etc.).

1. File > New Project
2. Choose **Non-Shared Project** (shared projects need a Ghidra Server — not needed yet)
3. Pick a directory and name: e.g., `~/ghidra-projects/learning`
4. Click Finish

You'll use this project throughout the guide. You can always create more later.

## The Import-Analyze-Explore Cycle

Every binary analysis in Ghidra follows the same three-step loop:

**Import**: Drag a file into the project window (or File > Import File). Ghidra identifies the format (ELF, PE, Mach-O, raw) and presents import options. The defaults are almost always correct.

**Analyze**: When you double-click the imported file, Ghidra opens the CodeBrowser and asks whether to auto-analyze. Say yes. This runs a pipeline of analyzers that disassemble code, identify functions, resolve cross-references, and more. For a small binary, this takes seconds.

**Explore**: Now you're in the CodeBrowser — Ghidra's main workspace. The Listing window shows disassembly. The Decompiler shows C-like pseudocode. The Symbol Tree lets you browse functions and labels. This is where all analysis happens.

## Exercise: Hello, Ghidra

### What to Build

```bash
cd modules/00-setup/exercises/
make
```

This compiles a small C program called `hello`. Nothing fancy — it prints a message and exits.

### What to Do in Ghidra

1. **Import**: Drag the `hello` binary into your project, or use File > Import File. Accept the default import options.

2. **Analyze**: Double-click the file in the project. When prompted to analyze, click "Yes" and accept the default analyzers. Wait for analysis to complete (watch the progress bar in the bottom-right).

3. **Find main**: In the Symbol Tree (left panel), expand the **Functions** folder. Scroll to find `main`, or type "main" in the filter box. Click it — the Listing and Decompiler both jump to that function.

4. **Read the decompiler output**: The Decompiler window (right panel) should show something resembling your original C code. It won't be identical — variable names will be different, types might be slightly off — but the structure should be recognizable.

5. **Find the string**: Open Window > Defined Strings. Look for the message text and double-click it — the Listing jumps to where that string lives in the binary's read-only data. Notice the **XREF** annotation — it tells you which function references this string. Double-click the XREF to jump back to the code that uses it.

6. **Navigate**: Use the back arrow (Alt-Left) to return to where you were. Try double-clicking function names in the Listing to follow calls. Use Alt-Left to come back.

### Check Your Understanding

After completing the exercise, you should be able to answer:

- Where does Ghidra place you when you first open the CodeBrowser? (Hint: it depends on whether it finds a `main` symbol.)

  <details>
  <summary>Answer</summary>

  On `main`. The first time you open a program, Ghidra looks for a short list of names, and `main` is near the top. `hello` isn't stripped, so the name is there. In a stripped binary there's no `main` to find, and you land on `entry` instead.

  </details>

- How many functions did Ghidra identify in this tiny binary? Why are there more than the one function you wrote?

  <details>
  <summary>Answer</summary>

  18, if you use GCC 13. Seven are real functions, and only `main` is yours. The others (`_start`, `_init`, `_fini`, and a few helpers) are startup code that GCC links into every program. The remaining eleven are thunks: small stubs that forward to library functions such as `printf`.

  </details>

- What's the address of the `main` function? What's the address of the string?

  <details>
  <summary>Answer</summary>

  With GCC 13, `main` is at `00101169` and the first message is at `00102008`. Another compiler version may give you slightly different numbers. The `001` at the start comes from Ghidra, not from the file: this kind of binary has no fixed address, so Ghidra picks `00100000` as a base. Module 14 comes back to that.

  </details>

## The CodeBrowser at a Glance

You'll spend most of your time in the CodeBrowser. Here's what you're looking at:

| Area | What It Shows |
|------|---------------|
| **Listing** (center) | Disassembly: addresses, raw bytes, mnemonics, operands |
| **Decompiler** (right) | C-like pseudocode for the selected function |
| **Symbol Tree** (left) | Browsable tree of all symbols: Imports, Exports, Functions, Labels, Classes |
| **Data Type Manager** (lower-left) | Known data types: structs, enums, typedefs |
| **Program Trees** (left tab) | Sections and segments of the binary |
| **Console** (bottom) | Script output and Ghidra messages |

Everything is linked — click a function in the Symbol Tree and the Listing and Decompiler follow. Click an address in the Listing and the Decompiler highlights the corresponding line. This synchronized navigation is one of Ghidra's best features.

## Essential Hotkeys

You'll internalize these over time. For now, just know they exist:

| Key | Action |
|-----|--------|
| G | Go to address or label |
| L | Rename something (function, variable, label) |
| ; | Add a comment (opens on the end-of-line tab) |
| Ctrl-L | Change data type of a variable |
| D | Disassemble bytes as code |
| Alt-Left | Navigate back |
| Alt-Right | Navigate forward |

## Further Reading

- The Ghidra Book, Chapters 3-4 (installation, projects, the import process)
- The Ghidra Book, Chapter 5 (CodeBrowser introduction)
- `docs/CheatSheet.html` in your Ghidra installation directory
